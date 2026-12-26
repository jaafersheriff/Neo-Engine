#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	struct ObjectData {
		glm::mat4 M; // 64b
		uint32_t mMeshIndex; // 4b, index into the mesh range buffer
		uint32_t mMaterialIndex; // 4b, index into the material buffer
		uint32_t mPassIndex; // 4b, index into PassTypes
		uint32_t mPadding = 0; // 4b, std430 rounds the struct up to the alignment of its mat4
	};
	static_assert(sizeof(ObjectData) == 80, "Must match ObjectData in objectData.glsl");
}
