#pragma once

#include "TextureTable.hpp"

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// One per distinct material. Objects that look the same share one, through ObjectData::mMaterialIndex
	//
	// DEFERRED - live edits: this is a snapshot of a MaterialComponent, and editing the component does nothing until the
	// next discard. Neo has no shared materials, so an edit to one entity can't change the entry it shares. The object has to
	// move to another entry, which also changes its mMaterialIndex
	struct MaterialData {
		glm::vec4 mAlbedo; // 16b
		uint32_t mAlbedoTextureIndex = kNoTexture; // 4b, index into the texture buffer
		uint32_t mNormalTextureIndex = kNoTexture; // 4b, index into the texture buffer
		float mNormalScale = 1.f; // 4b
		uint32_t mPadding = 0; // 4b, std430 rounds the struct up to the alignment of its vec4
	};
	static_assert(sizeof(MaterialData) == 32, "Must match MaterialData in object.frag");
}
