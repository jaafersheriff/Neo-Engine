#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	struct ObjectData {
		glm::mat4 M;
		uint32_t mMeshIndex; // Index into GPUMeshHandles::mMeshRangesHandle
		uint32_t mMaterialIndex; // Index into GPUMaterialsHandles::mMaterialsHandle
		uint32_t mBucketIndex; // Index into CommandLayout::mRanges and GPUDrawCommandHandles::mDrawCounts
		uint32_t mCommandStart = 0; // Index into GPUDrawCommandHandles::mCommands where the bucket's range starts. Set by ObjectTable::upload
	};
	static_assert(sizeof(ObjectData) == 80, "Must match ObjectData in objectData.glsl");
}
