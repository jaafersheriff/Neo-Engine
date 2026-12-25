#include "GPUDriven.hpp"

#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/LightComponent/MainLightComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "GLBackend/GLDevice.hpp"
#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

// TEMPORARY - raw GL until we decide between extending Mesh::draw and adding Mesh::drawIndirect
#include <GL/glew.h>

using namespace neo;

namespace GPUDriven {

	// Draws every object from the shared mesh. Still one CPU draw per object, but nothing is bound between draws
	void Demo::_drawObjects(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const {
		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [this, cameraEntity](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Draw Objects");
			if (mObjects.empty()) {
				return;
			}

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Object Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Vertex, "gpudriven/object.vert")
				.setStage(types::shader::Stage::Fragment, "gpudriven/object.frag")
			);

			// Only uploads when the buffer doesn't exist. Shader buffers are evicted after a few unused frames,
			// so asking every frame brings it back when this path is toggled on again
			// TODO - this should move to the upload path, not be done here
			ShaderBufferLoadDetails objectDetails;
			objectDetails.mByteSize = static_cast<uint32_t>(mObjects.size() * sizeof(ObjectData));
			objectDetails.mData = reinterpret_cast<const uint8_t*>(mObjects.data());
			auto objectBufferHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), objectDetails);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(objectBufferHandle)
				|| !resourceManagers.mMeshManager.isValid(mSharedMesh)) {
				return;
			}

			// Per pass state, bound once
			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			const auto& cameraSpatial = ecs.cGetComponent<SpatialComponent>(cameraEntity);
			shader.bindUniform("P", ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj());
			shader.bindUniform("V", cameraSpatial->getView());

			auto&& [_, __, light, lightSpatial] = *ecs.getSingleView<MainLightComponent, LightComponent, SpatialComponent>();
			shader.bindUniform("lightCol", light.mColor);
			shader.bindUniform("lightDir", -lightSpatial.getLookDir());

			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objectBufferHandle), types::shader::Access::Read);

			const Mesh& sharedMesh = resourceManagers.mMeshManager.resolve(mSharedMesh);
			glBindVertexArray(sharedMesh.mVAOID);

			// These arguments are the five DrawCommand fields. 2c writes them to a buffer instead
			for (uint32_t i = 0; i < static_cast<uint32_t>(mObjects.size()); i++) {
				const MeshRange& range = mMeshRanges[mObjectMeshes[i]];
				glDrawElementsInstancedBaseVertexBaseInstance(
					GL_TRIANGLES,
					static_cast<GLsizei>(range.mIndexCount),
					sharedMesh.getIBO().format, // GL enum, set from kPackedIndexFormat at load
					reinterpret_cast<const void*>(static_cast<uintptr_t>(range.mFirstIndex * sizeof(PackedIndex))), // In bytes
					1, // Instance count
					static_cast<GLint>(range.mBaseVertex),
					i // Base instance, which the vertex shader reads as gl_BaseInstance
				);

				// Mesh::draw normally counts these
				GLDevice::stats().mNumDraws++;
				GLDevice::stats().mNumPrimitives += range.mIndexCount / 3;
			}
		}, "Draw Objects");
	}
}
