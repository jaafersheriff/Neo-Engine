#pragma once

#include "DrawCommands.hpp"
#include "MultiDraw.hpp"
#include "GPUDriven/Scene/GPUScene.hpp"
#include "GPUDriven/Scene/PassTypes.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/LightComponent/MainLightComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// Draws every visible object that has PassComponentT, with one multi-draw
	// The only pass that needs all of the scene's handles. drawCommands comes from buildCommands, for the camera's view
	template<typename PassComponentT>
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands) {
		using namespace neo;

		static constexpr uint32_t passIndex = PassTypes::indexOf<PassComponentT>();
		if (drawCommands.mRanges[passIndex].mCapacity == 0) {
			return;
		}

		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [cameraEntity, scene, drawCommands](const ResourceManagers& resourceManagers, const ECS& ecs) {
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

			// Only alpha tested objects compile object.frag with ALPHA_TEST, because discard keeps the GPU from writing depth before it shades
			ShaderDefines passDefines;
			MakeDefine(ALPHA_TEST);
			if constexpr (std::is_same_v<PassComponentT, AlphaTestComponent>) {
				passDefines.set(ALPHA_TEST);
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, passDefines);
			shader.bind();

			const auto& cameraSpatial = ecs.cGetComponent<SpatialComponent>(cameraEntity);
			shader.bindUniform("P", ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj());
			shader.bindUniform("V", cameraSpatial->getView());

			auto&& [_, __, light, lightSpatial] = *ecs.getSingleView<MainLightComponent, LightComponent, SpatialComponent>();
			shader.bindUniform("lightCol", light.mColor);
			shader.bindUniform("lightDir", -lightSpatial.getLookDir());

			// Per-draw data. The vertex shader finds the object, the fragment shader finds the object's material
			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle), types::shader::Access::Read);
			auto materialBarrier = shader.bindShaderBuffer("Materials", resourceManagers.mShaderBufferManager.resolve(materials.mMaterialsHandle), types::shader::Access::Read);
			auto textureBarrier = shader.bindShaderBuffer("Textures", resourceManagers.mShaderBufferManager.resolve(textures.mTextures), types::shader::Access::Read);

			// The pass's range of the command buffer, and the pass's count
			multiDraw(
				resourceManagers.mMeshManager.resolve(meshes.mMeshHandle),
				resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands),
				resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts),
				drawCommands.mRanges[passIndex],
				passIndex
			);
		}, "Draw Objects");
	}
}
