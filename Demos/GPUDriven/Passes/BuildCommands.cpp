#include "BuildCommands.hpp"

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

	void buildCommands(RenderPasses& renderPasses, const GPUMeshHandles& meshes, const GPUObjectsHandles& objects, const GPUDrawCommandHandles& drawCommands, const glm::mat4& cullPV) {
		renderPasses.computePass([meshes, objects, drawCommands, cullPV](const ResourceManagers& resourceManagers, const ECS&) {
			TRACY_GPUN("Build Commands");
			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Build Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/buildCommands.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(objects.mObjectsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(meshes.mMeshRangesHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mDrawCounts)) {
				return;
			}
			// Resolve these even if the shader isn't ready, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle);
			const ShaderBuffer& meshRangeBuffer = resourceManagers.mShaderBufferManager.resolve(meshes.mMeshRangesHandle);
			const ShaderBuffer& commandBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands);
			const ShaderBuffer& drawCountsBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numObjects", objects.mNumObjects);
			shader.bindUniform("cullPV", cullPV);
			// startIndex is a uvec3 with one component per pass, because bindUniform can't take an array
			static_assert(PassTypes::kCount == 3, "Must match startIndex in buildCommands.compute");
			shader.bindUniform("startIndex", glm::uvec3(drawCommands.mRanges[0].mStartIndex, drawCommands.mRanges[1].mStartIndex, drawCommands.mRanges[2].mStartIndex));

			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Read);
			auto meshRangeBarrier = shader.bindShaderBuffer("MeshRanges", meshRangeBuffer, types::shader::Access::Read);
			auto commandBarrier = shader.bindShaderBuffer("Commands", commandBuffer, types::shader::Access::Write);
			auto drawCountsBarrier = shader.bindShaderBuffer("DrawCounts", drawCountsBuffer, types::shader::Access::ReadWrite);

			shader.dispatch({ (objects.mNumObjects + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up

			// buildCommands.compute only ever adds to mDrawCounts, so zero mDrawCounts for the next frame
			// Queued from the render thread, so it can't hit the hazard in ResourceManagerInterface::transact: this job
			// has already drained its transactions, and the next one drains this before it builds commands
			// glMemoryBarrier makes the clear wait for buildCommands.compute to finish writing mDrawCounts
			// TEMPORARY - raw GL, because neo::ShaderBarrier has no buffer update type
			glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
			resourceManagers.mShaderBufferManager.transact(drawCommands.mDrawCounts, [](ShaderBuffer& buffer) {
				buffer.clear<uint32_t>(PassTypes::kCount * sizeof(uint32_t), 0u);
			});
			
		}, "Build Commands");
	}
}
