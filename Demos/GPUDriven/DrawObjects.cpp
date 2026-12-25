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

	// One call draws every object. The GPU reads each draw's arguments from the command buffer
	void Demo::_drawObjects(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const {
		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [this, cameraEntity](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Draw Objects");
			if (mObjects.empty() || mCommands.empty()) {
				return;
			}

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Object Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Vertex, "gpudriven/object.vert")
				.setStage(types::shader::Stage::Fragment, "gpudriven/object.frag")
			);

			// Only uploads when the buffer doesn't exist. Shader buffers are evicted after a few unused frames,
			// so asking every frame brings them back when this path is toggled on again
			// TODO - this should move to the upload path, not be done here
			ShaderBufferLoadDetails objectDetails;
			objectDetails.mByteSize = static_cast<uint32_t>(mObjects.size() * sizeof(ObjectData));
			objectDetails.mData = reinterpret_cast<const uint8_t*>(mObjects.data());
			auto objectBufferHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), objectDetails);

			// A GL buffer has no fixed type, so a ShaderBuffer can hold commands too
			ShaderBufferLoadDetails commandDetails;
			commandDetails.mByteSize = static_cast<uint32_t>(mCommands.size() * sizeof(DrawCommand));
			commandDetails.mData = reinterpret_cast<const uint8_t*>(mCommands.data());
			auto commandBufferHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Commands"), commandDetails);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(objectBufferHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(commandBufferHandle)
				|| !resourceManagers.mMeshManager.isValid(mSharedMesh)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			const auto& cameraSpatial = ecs.cGetComponent<SpatialComponent>(cameraEntity);
			shader.bindUniform("P", ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj());
			shader.bindUniform("V", cameraSpatial->getView());

			auto&& [_, __, light, lightSpatial] = *ecs.getSingleView<MainLightComponent, LightComponent, SpatialComponent>();
			shader.bindUniform("lightCol", light.mColor);
			shader.bindUniform("lightDir", -lightSpatial.getLookDir());

			// Per-draw data
			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objectBufferHandle), types::shader::Access::Read);

			// Single mesh for all draws
			const Mesh& sharedMesh = resourceManagers.mMeshManager.resolve(mSharedMesh);
			glBindVertexArray(sharedMesh.mVAOID);

			// Single GL call, using command buffer for GPU driven draws
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, resourceManagers.mShaderBufferManager.resolve(commandBufferHandle).mBufferID);
			glMultiDrawElementsIndirect(
				GL_TRIANGLES,
				sharedMesh.getIBO().format, // GL buffer type
				nullptr, // offset into command buffer
				static_cast<GLsizei>(mCommands.size()),
				sizeof(DrawCommand) // stride
			);
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);

			// Mesh::draw normally counts these
			GLDevice::stats().mNumDraws++;
			GLDevice::stats().mNumPrimitives += mNumPrimitives;
		}, "Draw Objects");
	}
}
