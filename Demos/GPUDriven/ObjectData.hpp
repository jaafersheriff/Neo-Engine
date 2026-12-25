#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	struct ObjectData {
		glm::mat4 M; // 64b
		glm::vec4 mAlbedo; // 16b
		uint32_t mMeshIndex; // 4b, index into the mesh range buffer
		uint32_t mPadding[3] = {}; // 12b, std430 rounds the struct up to the alignment of its mat4
	};
	static_assert(sizeof(ObjectData) == 96, "Must match ObjectData in objectData.glsl");
}
