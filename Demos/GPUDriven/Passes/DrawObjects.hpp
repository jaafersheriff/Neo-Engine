#pragma once

#include "GPUDriven/Scene/DrawCommand.hpp"
#include "GPUDriven/Scene/GPUScene.hpp"
#include "GPUDriven/Scene/PassTypes.hpp"

#include "ECS/ECS.hpp"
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

namespace GPUDriven {

	// Draws every visible object that has PassComponentT, with one multi-draw
	// The only pass that needs all of the scene's handles
	template<typename PassComponentT>
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity, const GPUSceneHandles& scene) {
		using namespace neo;

		static constexpr uint32_t passIndex = PassTypes::indexOf<PassComponentT>();
		if (scene.mDrawCommands.mRanges[passIndex].mCapacity == 0) {
			return;
		}

		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [cameraEntity, scene](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Draw Objects");
			const auto& [meshes, textures, materials, objects, drawCommands] = scene;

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

			// Single mesh for all draws
			const Mesh& sharedMesh = resourceManagers.mMeshManager.resolve(meshes.mMeshHandle);
			glBindVertexArray(sharedMesh.mVAOID);

			// TEMPORARY - raw GL, because neo::ShaderBarrier has no command barrier type yet. 
			// ShaderBarrier should'n even be extended with command barrier. Put it next to Mesh::drawIndirect or whatever
			glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

			// Reads this pass's range of mCommands, and this pass's count in mDrawCounts
			const CommandRange& range = drawCommands.mRanges[passIndex];
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands).mBufferID);
			glBindBuffer(GL_PARAMETER_BUFFER, resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts).mBufferID);
			glMultiDrawElementsIndirectCount(
				GL_TRIANGLES,
				sharedMesh.getIBO().format, // Index type
				reinterpret_cast<const void*>(static_cast<uintptr_t>(range.mStartIndex * sizeof(DrawCommand))), // indirect: byte offset into mCommands of the first command to read
				static_cast<GLintptr>(passIndex * sizeof(uint32_t)), // drawcount: byte offset into mDrawCounts of the number of draws, not the number itself
				static_cast<GLsizei>(range.mCapacity), // maxdrawcount: the most draws to issue, whatever mDrawCounts says
				sizeof(DrawCommand) // stride: bytes from one command to the next
			);
			glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
			glBindBuffer(GL_PARAMETER_BUFFER, 0);

			// Mesh::draw normally counts these. Triangles are left out, because only the GPU knows what it drew
			GLDevice::stats().mNumDraws++;
		}, "Draw Objects");
	}
}
