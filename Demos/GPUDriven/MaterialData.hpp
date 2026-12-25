#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// MaterialData::mAlbedoTexture for materials without an albedo map
	constexpr uint32_t kNoTexture = UINT32_MAX;

	// One per distinct material. Objects that look the same share one, through ObjectData::mMaterialIndex
	//
	// TODO - live edits: these are a snapshot of the MaterialComponents, taken when the GPU scene is created
	// Editing a component afterwards does nothing until the checkbox is toggled. Supporting edits needs:
	// - A way to know what changed. MaterialComponent has public members, so there's no setter to raise a flag from
	// - Material identity. Neo has no shared materials, so an edit to one entity can't change the entry it shares. It has
	//   to move to another entry, which also changes its mMaterialIndex
	struct MaterialData {
		glm::vec4 mAlbedo; // 16b
		uint32_t mAlbedoTexture = kNoTexture; // 4b, index into the texture buffer
		uint32_t mPadding[3] = {}; // 12b, std430 rounds the struct up to the alignment of its vec4
	};
	static_assert(sizeof(MaterialData) == 32, "Must match MaterialData in object.frag");
}
