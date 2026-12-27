#include "BuildCommands.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "Util/HashedString.hpp"

#include "HAL/GpuScope.hpp"

#include <GL/glew.h>

#include <string>

using namespace neo;

namespace GPUDriven {

	namespace {
		constexpr uint32_t kGroupSize = 64; // Must match local_size_x in buildCommands.compute
	}

	GPUDrawCommandHandles buildCommands(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const GPUMeshHandles& meshes, const GPUObjectsHandles& objects, const glm::mat4& cullPV, const char* viewName) {
		// Room for the worst case, where every object is visible
		GPUDrawCommandHandles drawCommands;
		const uint32_t numCommands = objects.mLayout.mNumCommands;
		const uint32_t numBuckets = objects.mLayout.mNumBuckets;
		if (numCommands == 0) {
			return drawCommands; // ShaderBufferLoader can't make an empty buffer
		}

		// The sizes are in the name, so a bigger scene never gets back a smaller buffer. Both start as zeroes, which mDrawCounts needs
		const std::string prefix = std::string(viewName) + " " + std::to_string(numCommands) + " " + std::to_string(numBuckets);
		drawCommands.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString((prefix + " Draw Commands").c_str()), ShaderBufferLoadDetails{ numCommands * static_cast<uint32_t>(sizeof(DrawCommand)) });
		drawCommands.mDrawCounts = resourceManagers.mShaderBufferManager.asyncLoad(HashedString((prefix + " Draw Counts").c_str()), ShaderBufferLoadDetails{ numBuckets * static_cast<uint32_t>(sizeof(uint32_t)) });

		renderPasses.computePass([meshes, objects, drawCommands, cullPV, numBuckets](const ResourceManagers& resourceManagers, const ECS&) {
			TRACY_GPUN("Build Commands");
			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Build Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/buildCommands.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(objects.mObjectsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(objects.mBucketStartsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(meshes.mMeshRangesHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mDrawCounts)) {
				return;
			}
			// Resolve these even if the shader isn't ready, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle);
			const ShaderBuffer& meshRangeBuffer = resourceManagers.mShaderBufferManager.resolve(meshes.mMeshRangesHandle);
			const ShaderBuffer& bucketStartsBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mBucketStartsHandle);
			const ShaderBuffer& commandBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands);
			const ShaderBuffer& drawCountsBuffer = resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts);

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
			auto drawCountsBarrier = shader.bindShaderBuffer("DrawCounts", drawCountsBuffer, types::shader::Access::ReadWrite);
			auto bucketStartsBarrier = shader.bindShaderBuffer("BucketStarts", bucketStartsBuffer, types::shader::Access::Read);

			shader.dispatch({ (objects.mNumObjects + kGroupSize - 1) / kGroupSize, 1, 1 });

			// buildCommands.compute only ever adds to mDrawCounts, so zero mDrawCounts for the next frame
			// Queued from the render thread, so the next job drains it before it builds commands
			// glMemoryBarrier makes the clear wait for buildCommands.compute to finish writing mDrawCounts
			// TEMPORARY - raw GL, because neo::ShaderBarrier has no buffer update type
			glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
			resourceManagers.mShaderBufferManager.transact(drawCommands.mDrawCounts, [numBuckets](ShaderBuffer& buffer) {
				buffer.clear<uint32_t>(numBuckets * sizeof(uint32_t), 0u);
			});
			
		}, "Build Commands");

		return drawCommands;
	}
}
