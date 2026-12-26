#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// The index of "no texture"
	constexpr uint32_t kNoTexture = UINT32_MAX;

	// What the passes need to sample from a TextureTable
	struct GPUTextureHandles {
		neo::ShaderBufferHandle mTextures; // 64-bit bindless handle per texture, indexed by MaterialData's texture indices
		uint32_t mNumTextures = 0;
	};

	// Every texture the GPU driven path can sample, and each one's index. Main thread only
	// DEFERRED - engine port: TextureManager could own this. Shader buffers tick before textures, so an update from there lands a tick late
	class TextureTable {
	public:
		// DEFERRED - late textures: gives kNoTexture if the texture isn't loaded, until the next discard
		[[nodiscard]] uint32_t findOrAdd(const neo::ResourceManagers& resourceManagers, const neo::TextureHandle& textureHandle);

		const GPUTextureHandles& upload(const neo::ResourceManagers& resourceManagers);

		// The textures belong to the materials, so they stay loaded and resident
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		std::vector<neo::TextureHandle> mTextureHandles;
		GPUTextureHandles mHandles;
	};
}
