#pragma once

#include "DrawCommands.hpp"
#include "MultiDraw.hpp"
#include "GPUDriven/Scene/GPUScene.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/LightComponent/MainLightComponent.hpp"
#include "ECS/Component/RenderingComponent/AlphaTestComponent.hpp"
#include "ECS/Component/RenderingComponent/DoubleSidedComponent.hpp"
#include "ECS/Component/RenderingComponent/ShadowMapComponents.hpp"
#include "ECS/Component/RenderingComponent/TransparentComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

#include "Renderer/RenderingSystems/CSMShadowRenderer.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// One multi-draw of every visible object in the DrawLayout bucket declared with CompTs. drawCommands must be the camera view's
	// TODO - drawObjects should handle DoubleSidedComponent and SingleSidedComponent internally, with one render pass per cull state
	// Callers would then only name the pass component (drawObjects<OpaqueComponent>), same as the TODO on neo::drawForwardPBR
	template<typename... CompTs>
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands) {
		using namespace neo;

		const std::optional<uint32_t> bucketIndex = scene.mObjects.mLayout.find<CompTs...>();
		NEO_ASSERT(bucketIndex, "No DrawLayout bucket was declared with these components");
		if (!bucketIndex || scene.mObjects.mLayout.mRanges[*bucketIndex].mCapacity == 0) {
			return;
		}

		constexpr bool doubleSided = (std::is_same_v<neo::DoubleSidedComponent, CompTs> || ...);
		constexpr bool transparent = (std::is_same_v<neo::TransparentComponent, CompTs> || ...);
		RenderState renderState; // Same as neo::drawForwardPBR
		if constexpr (doubleSided) {
			renderState.mCullFace = std::nullopt;
		}
		if constexpr (transparent) {
			// Test against opaque depth but don't write it, so a blended triangle never hides another blended triangle drawn after it
			renderState.mDepthState = DepthState{ DepthFunc::Less, false };
			renderState.mBlendState = BlendState{
				BlendEquation::Add,
				BlendFuncSrc::Alpha,
				BlendFuncDst::OneMinusSrcAlpha
			};
		}

		renderPasses.renderPass(outputTargetHandle, viewport, renderState, [cameraEntity, scene, drawCommands, bucketIndex = *bucketIndex](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Draw Objects");
			const auto& [meshes, textures, materials, objects] = scene;

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Object Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Vertex, "gpudriven/object.vert")
				.setStage(types::shader::Stage::Fragment, "gpudriven/object.frag")
			);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(objects.mObjectsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(materials.mMaterialsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(textures.mTextures)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mDrawCounts)
				|| !resourceManagers.mMeshManager.isValid(meshes.mMeshHandle)) {
				return;
			}

			auto&& [lightEntity, _, light, lightSpatial] = *ecs.getSingleView<MainLightComponent, LightComponent, SpatialComponent>();
			// Same receiver inputs as neo::drawForwardPBR
			const CSMShadowInfo csmShadowInfo = extractCSMShadowInfo(ecs, lightEntity, resourceManagers.mTextureManager);

			// Only alpha tested objects compile object.frag with ALPHA_TEST, because discard keeps the GPU from writing depth before it shades
			ShaderDefines passDefines;
			MakeDefine(ALPHA_TEST);
			if constexpr ((std::is_same_v<AlphaTestComponent, CompTs> || ...)) {
				passDefines.set(ALPHA_TEST);
			}
			MakeDefine(DOUBLE_SIDED);
			if constexpr (doubleSided) {
				passDefines.set(DOUBLE_SIDED);
			}
			MakeDefine(TRANSPARENT);
			if constexpr (transparent) {
				passDefines.set(TRANSPARENT);
			}
			MakeDefine(ENABLE_SHADOWS);
			if (csmShadowInfo.mValidCSMShadows) {
				passDefines.set(ENABLE_SHADOWS);
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, passDefines);
			shader.bind();

			const auto& cameraSpatial = ecs.cGetComponent<SpatialComponent>(cameraEntity);
			shader.bindUniform("P", ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj());
			shader.bindUniform("V", cameraSpatial->getView());
			shader.bindUniform("camPos", cameraSpatial->getPosition());

			shader.bindUniform("lightRadiance", glm::vec4(light.mColor, light.mIntensity));
			shader.bindUniform("lightDir", -lightSpatial.getLookDir());

			if (csmShadowInfo.mValidCSMShadows) {
				const Texture& shadowMap = resourceManagers.mTextureManager.resolve(ecs.cGetComponent<CSMShadowMapComponent>(lightEntity)->mShadowMap);
				shader.bindUniform("L0", csmShadowInfo.mLightArrays[0]);
				shader.bindUniform("L1", csmShadowInfo.mLightArrays[1]);
				shader.bindUniform("L2", csmShadowInfo.mLightArrays[2]);
				shader.bindTexture("shadowMap", shadowMap);
				shader.bindUniform("shadowMapResolution", glm::vec2(shadowMap.mWidth, shadowMap.mHeight));
			}

			// Per-draw data. The vertex shader finds the object, the fragment shader finds the object's material
			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle), types::shader::Access::Read);
			auto materialBarrier = shader.bindShaderBuffer("Materials", resourceManagers.mShaderBufferManager.resolve(materials.mMaterialsHandle), types::shader::Access::Read);
			auto textureBarrier = shader.bindShaderBuffer("Textures", resourceManagers.mShaderBufferManager.resolve(textures.mTextures), types::shader::Access::Read);

			multiDraw(
				resourceManagers.mMeshManager.resolve(meshes.mMeshHandle),
				resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands),
				resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts),
				scene.mObjects.mLayout.mRanges[bucketIndex],
				bucketIndex
			);
		}, "Draw Objects");
	}
}
