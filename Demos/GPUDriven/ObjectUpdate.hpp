#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// A moved object's new matrix, and where it goes
	struct ObjectUpdate {
		glm::mat4 M; // 64b
		// TODO - material updates
		uint32_t mSlot; // 4b, index into the object buffer
		uint32_t mPadding[3] = {}; // 12b, std430 rounds the struct up to the alignment of its mat4
	};
	static_assert(sizeof(ObjectUpdate) == 80, "Must match ObjectUpdate in scatter.compute");
}
