#pragma once

#include "TextureTable.hpp"

#include <glm/glm.hpp>

#include <cstdint>

namespace GPUDriven {

	// One per distinct material. Objects that look the same share one, through ObjectData::mMaterialIndex
	// DEFERRED - live edits: a snapshot of MaterialComponent, so edits do nothing until the next discard
	struct MaterialData {
		glm::vec4 mAlbedo = glm::vec4(1.f);
		glm::vec3 mEmissiveFactor = glm::vec3(0.f);
		uint32_t mEmissiveTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture. Fills the vec3's 16 bytes
		uint32_t mAlbedoTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture
		uint32_t mNormalTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture
		uint32_t mMetalRoughnessTextureIndex = kNoTexture; // Index into GPUTextureHandles::mTextures, or kNoTexture. glTF packing: g roughness, b metalness
		float mNormalScale = 1.f;
		float mMetalness = 0.f;
		float mRoughness = 1.f;
		uint32_t mPadding[2] = {}; // std430 rounds the struct up to its vec4's alignment

		bool operator==(const MaterialData& other) const {
			return mAlbedo == other.mAlbedo
				&& mEmissiveFactor == other.mEmissiveFactor
				&& mEmissiveTextureIndex == other.mEmissiveTextureIndex
				&& mAlbedoTextureIndex == other.mAlbedoTextureIndex
				&& mNormalTextureIndex == other.mNormalTextureIndex
				&& mMetalRoughnessTextureIndex == other.mMetalRoughnessTextureIndex
				&& mNormalScale == other.mNormalScale
				&& mMetalness == other.mMetalness
				&& mRoughness == other.mRoughness;
		}
	};
	static_assert(sizeof(MaterialData) == 64, "Must match MaterialData in materialData.glsl");
}
