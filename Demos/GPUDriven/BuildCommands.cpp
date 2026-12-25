#include "BuildCommands.hpp"
#include "GPUDrawCommands.hpp"
#include "GPUMeshes.hpp"
#include "GPUObjects.hpp"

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
			const auto sceneView = ecs.getSingleView<GPUMeshesComponent, GPUObjectsComponent, GPUDrawCommandsComponent>();
			if (!sceneView) {
				return;
			}
			const auto& [sceneEntity, meshes, objects, drawCommands] = *sceneView;

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Build Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/buildCommands.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(objects.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(meshes.mMeshRanges)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mDrawCount)) {
				return;
			}
			// Resolve these even if the shader isn't ready, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mObjects);
			const ShaderBuffer& meshRangeBuffer = resourceManagers.mShaderBufferManager.resolve(meshes.mMeshRanges);
			const ShaderBuffer& commandBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands);
			const ShaderBuffer& drawCountBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCount);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numObjects", objects.mNumObjects);
			shader.bindUniform("cullPV", cullPV);

			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Read);
			auto meshRangeBarrier = shader.bindShaderBuffer("MeshRanges", meshRangeBuffer, types::shader::Access::Read);
			auto commandBarrier = shader.bindShaderBuffer("Commands", commandBuffer, types::shader::Access::Write);
			auto drawCountBarrier = shader.bindShaderBuffer("DrawCount", drawCountBuffer, types::shader::Access::ReadWrite);

			shader.dispatch({ (objects.mNumObjects + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up

			// The count is only ever added to, so reset it for the next frame. It starts at 0 when it's created
			// Queued from the render thread, so it can't hit the hazard in ResourceManagerInterface::transact: this job
			// has already drained its transactions, and the next one drains this before it builds commands
			// The barrier makes the clear wait for the shader's writes
			// TEMPORARY - raw GL, because neo::ShaderBarrier has no buffer update type
			glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
			resourceManagers.mShaderBufferManager.transact(drawCommands.mDrawCount, [](ShaderBuffer& buffer) {
				buffer.clear<uint32_t>(sizeof(uint32_t), 0u);
			});
			
		}, "Build Commands");
	}
}
