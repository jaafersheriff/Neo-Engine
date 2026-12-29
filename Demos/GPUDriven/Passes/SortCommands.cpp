#include "SortCommands.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

using namespace neo;

namespace GPUDriven {

	namespace {
		constexpr uint32_t kSortGroupSize = 1024; // Must match local_size_x in sortCommands.compute
		static_assert(kMaxSortedCommands == 2 * kSortGroupSize, "Each invocation of sortCommands.compute owns two entries");
	}

	void sortBucketCommands(RenderPasses& renderPasses, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands, uint32_t bucketIndex, const glm::vec3& camPos, const glm::vec3& camForward) {
		const CommandRange range = scene.mObjects.mLayout.mRanges[bucketIndex];
		if (range.mCapacity == 0) {
			return;
		}
		// sortCommands.compute sorts a bucket in one workgroup's shared memory, and barrier() only syncs one workgroup
		// kMaxSortedCommands is our choice of 2 entries per invocation, 16 KB. GL guarantees 32 KB of shared memory, 4096 entries of 8 bytes
		NEO_ASSERT(range.mCapacity <= kMaxSortedCommands, "Bucket %u has %u objects, sortCommands handles %u. Its commands stay unsorted", bucketIndex, range.mCapacity, kMaxSortedCommands);
		if (range.mCapacity > kMaxSortedCommands) {
			return;
		}

		renderPasses.computePass([scene, drawCommands, bucketIndex, range, camPos, camForward](const ResourceManagers& resourceManagers, const ECS&) {
			TRACY_GPUN("Sort Commands");
			const auto& [meshes, textures, materials, objects] = scene;
			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Sort Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/sortCommands.compute")
			);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(objects.mObjectsHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(meshes.mMeshRangesHandle)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mCommands)
				|| !resourceManagers.mShaderBufferManager.isValid(drawCommands.mDrawCounts)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("rangeStart", range.mStartIndex);
			shader.bindUniform("bucketIndex", bucketIndex);
			shader.bindUniform("camPos", camPos);
			shader.bindUniform("camForward", camForward);

			auto objectBarrier = shader.bindShaderBuffer("Objects", resourceManagers.mShaderBufferManager.resolve(objects.mObjectsHandle), types::shader::Access::Read);
			auto meshRangeBarrier = shader.bindShaderBuffer("MeshRanges", resourceManagers.mShaderBufferManager.resolve(meshes.mMeshRangesHandle), types::shader::Access::Read);
			// ReadWrite, so the barrier makes the sorted commands visible to the next pass. multiDraw adds the command barrier the draw needs
			auto commandBarrier = shader.bindShaderBuffer("Commands", resourceManagers.mShaderBufferManager.resolve(drawCommands.mCommands), types::shader::Access::ReadWrite);
			auto drawCountsBarrier = shader.bindShaderBuffer("DrawCounts", resourceManagers.mShaderBufferManager.resolve(drawCommands.mDrawCounts), types::shader::Access::Read);

			shader.dispatch({ 1, 1, 1 });
		}, "Sort Commands");
	}
}
