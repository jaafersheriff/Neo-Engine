#pragma once

#include "TextureTable.hpp"

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// One per distinct material. Objects that look the same share one, through ObjectData::mMaterialIndex
	// DEFERRED - live edits: a snapshot of MaterialComponent, so edits do nothing until the next discard
	struct MaterialData {
		glm::vec4 mAlbedo;
		uint32_t mAlbedoTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture
		uint32_t mNormalTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture
		float mNormalScale = 1.f;
		uint32_t mPadding = 0; // std430 rounds the struct up to its vec4's alignment
	};
	static_assert(sizeof(MaterialData) == 32, "Must match MaterialData in object.frag");
}
