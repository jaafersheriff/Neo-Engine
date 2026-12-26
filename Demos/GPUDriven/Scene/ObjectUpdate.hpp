#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// A moved object's new matrix, and where it goes
	struct ObjectUpdate {
		glm::mat4 M;
		// TODO - material updates
		uint32_t mSlot; // Index into GPUObjectsHandles::mObjectsHandle
		uint32_t mPadding[3] = {}; // std430 rounds the struct up to its mat4's alignment
	};
	static_assert(sizeof(ObjectUpdate) == 80, "Must match ObjectUpdate in scatter.compute");
}
