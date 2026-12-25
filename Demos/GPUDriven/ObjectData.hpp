#pragma once

#include <glm/glm.hpp>

namespace GPUDriven {

	struct ObjectData {
		glm::mat4 M; // 64b
		glm::vec4 mAlbedo; // 16b

	};
	static_assert(sizeof(ObjectData) == 80, "Must match ObjectData in object.vert");
}
