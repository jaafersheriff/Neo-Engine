#include "DrawObjects.hpp"
#include "DrawCommand.hpp"
#include "GPUSceneComponent.hpp"

#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/LightComponent/MainLightComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "GLBackend/GLDevice.hpp"
#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

// TEMPORARY - raw GL until we decide between extending Mesh::draw and adding Mesh::drawIndirect
#include <GL/glew.h>

using namespace neo;

namespace GPUDriven {

	// One call draws every visible object. The GPU reads each draw's arguments from the command buffer
	void drawObjects(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) {
		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [cameraEntity](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Draw Objects");
			const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
			if (!sceneView) {
				return;
			}
			const auto& scene = std::get<1>(*sceneView);

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Object Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Vertex, "gpudriven/object.vert")
				.setStage(types::shader::Stage::Fragment, "gpudriven/object.frag")
			);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mMaterials)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mTextures)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mDrawCount)
				|| !resourceManagers.mMeshManager.isValid(scene.mMesh)) {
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

			// Per-draw data. The vertex shader finds the object, the fragment shader finds the object's material
			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(scene.mObjects), types::shader::Access::Read);
			auto materialBarrier = shader.bindShaderBuffer("Materials", resourceManagers.mShaderBufferManager.resolve(scene.mMaterials), types::shader::Access::Read);
			auto textureBarrier = shader.bindShaderBuffer("Textures", resourceManagers.mShaderBufferManager.resolve(scene.mTextures), types::shader::Access::Read);

			// Single mesh for all draws
			const Mesh& sharedMesh = resourceManagers.mMeshManager.resolve(scene.mMesh);
			glBindVertexArray(sharedMesh.mVAOID);

			// TEMPORARY - raw GL, because neo::ShaderBarrier has no command barrier type yet. 
			// ShaderBarrier should'n even be extended with command barrier. Put it next to Mesh::drawIndirect or whatever
			glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

			// Single GL call, using command buffer for GPU driven draws
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, resourceManagers.mShaderBufferManager.resolve(scene.mCommands).mBufferID);
			glBindBuffer(GL_PARAMETER_BUFFER, resourceManagers.mShaderBufferManager.resolve(scene.mDrawCount).mBufferID);
			glMultiDrawElementsIndirectCount(
				GL_TRIANGLES,
				sharedMesh.getIBO().format, // GL buffer type
				nullptr, // offset into command buffer
				0, // offset of the count inside the parameter buffer
				static_cast<GLsizei>(scene.mNumObjects),
				sizeof(DrawCommand) // stride
			);
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
			glBindBuffer(GL_PARAMETER_BUFFER, 0);

			// Mesh::draw normally counts these. Triangles are left out, because only the GPU knows what it drew
			GLDevice::stats().mNumDraws++;
		}, "Draw Objects");
	}
}
