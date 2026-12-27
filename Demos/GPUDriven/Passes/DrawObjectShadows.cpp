#include "DrawObjectShadows.hpp"
#include "BuildCommands.hpp"
#include "MultiDraw.hpp"

#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/CameraComponent/CSMCameraComponent.hpp"
#include "ECS/Component/RenderingComponent/AlphaTestComponent.hpp"
#include "ECS/Component/RenderingComponent/DoubleSidedComponent.hpp"
#include "ECS/Component/RenderingComponent/OpaqueComponent.hpp"
#include "ECS/Component/RenderingComponent/ShadowMapComponents.hpp"
#include "ECS/Component/RenderingComponent/SingleSidedComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include "Util/HashedString.hpp"

#include <cstdio>
#include <type_traits>

using namespace neo;

namespace GPUDriven {

	namespace {
		// One multi-draw of the depth of every object in the DrawLayout bucket declared with CompTs that drawCommands kept
		// TODO - _drawCascadePass should handle DoubleSidedComponent and SingleSidedComponent internally, with one render pass per cull state
		// _drawCascade would then only name the pass component, same as the TODO on neo::drawCSMShadows
		template<typename... CompTs>
		void _drawCascadePass(RenderPasses& renderPasses, const FramebufferHandle& cascadeTargetHandle, const glm::uvec2 viewport, const glm::mat4& P, const glm::mat4& V, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands) {
			const std::optional<uint32_t> bucketIndex = scene.mObjects.mLayout.find<CompTs...>();
			NEO_ASSERT(bucketIndex, "No DrawLayout bucket was declared with these components");
			if (!bucketIndex || scene.mObjects.mLayout.mRanges[*bucketIndex].mCapacity == 0) {
				return;
			}

			RenderState renderState; // Same as neo::drawCSMShadows
			renderState.mCullFace = CullFace::Front;
			if constexpr ((std::is_same_v<DoubleSidedComponent, CompTs> || ...)) {
				renderState.mCullFace = std::nullopt;
			}
			renderPasses.renderPass(cascadeTargetHandle, viewport, renderState, [P, V, scene, drawCommands, bucketIndex = *bucketIndex](const ResourceManagers& resourceManagers, const ECS&) {
				TRACY_GPUN("Draw Object Shadows");
				const auto& [meshes, textures, materials, objects] = scene;

				auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Object Shadow Shader", ShaderBuilder{}
					.setStage(types::shader::Stage::Vertex, "gpudriven/object.vert")
					.setStage(types::shader::Stage::Fragment, "gpudriven/objectShadow.frag")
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

				constexpr bool alphaTest = (std::is_same_v<AlphaTestComponent, CompTs> || ...);
				ShaderDefines passDefines;
				MakeDefine(ALPHA_TEST);
				if constexpr (alphaTest) {
					passDefines.set(ALPHA_TEST);
				}

				auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, passDefines);
				shader.bind();
				shader.bindUniform("P", P);
				shader.bindUniform("V", V);

				auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle), types::shader::Access::Read);
				// Only objectShadow.frag with ALPHA_TEST declares these. Binding a name the shader lacks would land on binding 0, over Objects
				if constexpr (alphaTest) {
					auto materialBarrier = shader.bindShaderBuffer("Materials", resourceManagers.mShaderBufferManager.resolve(materials.mMaterialsHandle), types::shader::Access::Read);
					auto textureBarrier = shader.bindShaderBuffer("Textures", resourceManagers.mShaderBufferManager.resolve(textures.mTextures), types::shader::Access::Read);
				}

				multiDraw(
					resourceManagers.mMeshManager.resolve(meshes.mMeshHandle),
					resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands),
					resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts),
					scene.mObjects.mLayout.mRanges[bucketIndex],
					bucketIndex
				);
			}, "Draw Object Shadows");
		}

		template<typename CSMCameraComponentT>
		void _drawCascade(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const TextureHandle& shadowMap, const glm::uvec2 shadowMapSize, const GPUSceneHandles& scene) {
			auto cameraView = ecs.getSingleView<CSMCameraComponentT, CameraComponent, SpatialComponent>();
			NEO_ASSERT(cameraView, "CSM cameras don't exist");
			auto&& [_, csmCamera, camera, spatial] = *cameraView;
			const int lod = csmCamera.getLod();
			const glm::mat4 P = camera.getProj();
			const glm::mat4 V = spatial.getView();

			char name[32];
			snprintf(name, sizeof(name), "CSM %d", lod);
			const GPUDrawCommandHandles drawCommands = buildCommands(renderPasses, resourceManagers, scene.mMeshes, scene.mObjects, P * V, name);

			snprintf(name, sizeof(name), "CSM %d Target", lod);
			const FramebufferHandle cascadeTargetHandle = resourceManagers.mFramebufferManager.asyncLoad(
				HashedString(name),
				FramebufferExternalAttachments{ {
					shadowMap,
					types::framebuffer::AttachmentTarget::Target2D,
					static_cast<uint8_t>(lod)
				} },
				resourceManagers.mTextureManager
			);
			renderPasses.clear(cascadeTargetHandle, types::framebuffer::AttachmentBit::Depth, glm::uvec4(0), "Clear Cascade"); // Same clear as neo::drawCSMShadows

			const glm::uvec2 viewport(shadowMapSize.x >> lod, shadowMapSize.y >> lod);
			_drawCascadePass<OpaqueComponent, SingleSidedComponent>(renderPasses, cascadeTargetHandle, viewport, P, V, scene, drawCommands);
			_drawCascadePass<OpaqueComponent, DoubleSidedComponent>(renderPasses, cascadeTargetHandle, viewport, P, V, scene, drawCommands);
			_drawCascadePass<AlphaTestComponent, SingleSidedComponent>(renderPasses, cascadeTargetHandle, viewport, P, V, scene, drawCommands);
			_drawCascadePass<AlphaTestComponent, DoubleSidedComponent>(renderPasses, cascadeTargetHandle, viewport, P, V, scene, drawCommands);
		}
	}

	void drawObjectShadows(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const ECS::Entity lightEntity, const GPUSceneHandles& scene) {
		const TextureHandle shadowMap = ecs.cGetComponent<CSMShadowMapComponent>(lightEntity)->mShadowMap;
		if (!resourceManagers.mTextureManager.isValid(shadowMap)) {
			return;
		}
		const Texture& shadowTexture = resourceManagers.mTextureManager.resolve(shadowMap);
		const glm::uvec2 shadowMapSize(shadowTexture.mWidth, shadowTexture.mHeight);

		static_assert(CSM_CAMERA_COUNT == 3, "One _drawCascade per CSM camera");
		_drawCascade<CSMCamera0Component>(renderPasses, resourceManagers, ecs, shadowMap, shadowMapSize, scene);
		_drawCascade<CSMCamera1Component>(renderPasses, resourceManagers, ecs, shadowMap, shadowMapSize, scene);
		_drawCascade<CSMCamera2Component>(renderPasses, resourceManagers, ecs, shadowMap, shadowMapSize, scene);
	}
}
