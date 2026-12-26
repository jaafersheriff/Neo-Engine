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
		// The ranges sit back to back, with room for the worst case, where every object is visible
		GPUDrawCommandHandles drawCommands;
		uint32_t maxCommands = 0;
		for (uint32_t i = 0; i < PassTypes::kCount; i++) {
			drawCommands.mRanges[i] = CommandRange{ maxCommands, objects.mCountPerPass[i] };
			maxCommands += objects.mCountPerPass[i];
		}
		if (maxCommands == 0) {
			return drawCommands; // ShaderBufferLoader can't make an empty buffer
		}

		// The size is in the name, so a scene with more objects never gets back a smaller buffer from before
		// asyncLoad hands back the buffer that's already there, so these are only made once. They start as zeroes, which the
		// counts need, because buildCommands.compute adds to them
		const std::string prefix = std::string(viewName) + " " + std::to_string(maxCommands);
		drawCommands.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString((prefix + " Draw Commands").c_str()), ShaderBufferLoadDetails{ maxCommands * static_cast<uint32_t>(sizeof(DrawCommand)) });
		drawCommands.mDrawCounts = resourceManagers.mShaderBufferManager.asyncLoad(HashedString((prefix + " Draw Counts").c_str()), ShaderBufferLoadDetails{ PassTypes::kCount * static_cast<uint32_t>(sizeof(uint32_t)) });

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

		return drawCommands;
	}
}
