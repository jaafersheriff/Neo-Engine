#include "BuildCommands.hpp"
#include "GPUSceneComponent.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

#include <GL/glew.h>

using namespace neo;

namespace GPUDriven {

	namespace {
		constexpr uint32_t kGroupSize = 64; // Must match local_size_x in buildCommands.compute
	}

	void buildCommands(RenderPasses& renderPasses, const glm::mat4& cullPV) {
		renderPasses.computePass([cullPV](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Build Commands");
			const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
			if (!sceneView) {
				return;
			}
			const auto& scene = std::get<1>(*sceneView);

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Build Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/buildCommands.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(scene.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mMeshRanges)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mDrawCount)) {
				return;
			}
			// Resolve these even if the shader isn't ready, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mObjects);
			const ShaderBuffer& meshRangeBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mMeshRanges);
			const ShaderBuffer& commandBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mCommands);
			const ShaderBuffer& drawCountBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mDrawCount);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numObjects", scene.mNumObjects);
			shader.bindUniform("cullPV", cullPV);

			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Read);
			auto meshRangeBarrier = shader.bindShaderBuffer("MeshRanges", meshRangeBuffer, types::shader::Access::Read);
			auto commandBarrier = shader.bindShaderBuffer("Commands", commandBuffer, types::shader::Access::Write);
			auto drawCountBarrier = shader.bindShaderBuffer("DrawCount", drawCountBuffer, types::shader::Access::ReadWrite);

			shader.dispatch({ (scene.mNumObjects + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up

			// The count is only ever added to, so reset it for the next frame. It starts at 0 when it's created
			// Queued from the render thread, so it can't hit the hazard in ResourceManagerInterface::transact: this job
			// has already drained its transactions, and the next one drains this before it builds commands
			// The barrier makes the clear wait for the shader's writes
			// TEMPORARY - raw GL, because neo::ShaderBarrier has no buffer update type
			glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
			resourceManagers.mShaderBufferManager.transact(scene.mDrawCount, [](ShaderBuffer& buffer) {
				buffer.clear<uint32_t>(sizeof(uint32_t), 0u);
			});
			
		}, "Build Commands");
	}
}
