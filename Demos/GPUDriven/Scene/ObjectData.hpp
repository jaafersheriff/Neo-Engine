#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	struct ObjectData {
		glm::mat4 M;
		uint32_t mMeshIndex; // Index into GPUMeshHandles::mMeshRangesHandle
		uint32_t mMaterialIndex; // Index into GPUMaterialsHandles::mMaterialsHandle
		uint32_t mBucketIndex; // Index into CommandLayout::mRanges, GPUObjectsHandles::mBucketStartsHandle and GPUDrawCommandHandles::mDrawCounts
		uint32_t mPadding = 0; // std430 rounds the struct up to its mat4's alignment
	};
	static_assert(sizeof(ObjectData) == 80, "Must match ObjectData in objectData.glsl");
}
