#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// The index of "no texture"
	constexpr uint32_t kNoTexture = UINT32_MAX;

	// What the passes need to sample from a TextureTable
	struct GPUTextureHandles {
		neo::ShaderBufferHandle mTextures; // 64-bit bindless handle per texture, indexed by MaterialData::mAlbedoTexture and mNormalTexture
		uint32_t mNumTextures = 0;
	};

	// Every texture the GPU driven path can sample, and each one's index. Main thread only
	// Everyone else only sees the index. In Vulkan the table would be a descriptor array, still using the same index
	//
	// DEFERRED - engine port: TextureManager could own this, and hand out the index on load. Watch out for the order in
	// ResourceManagers::_tick: shader buffers tick before textures, so a table update sent from there lands a tick late
	class TextureTable {
	public:
		// Index of the texture. Adds it if it isn't in here yet
		//
		// DEFERRED - textures that load late: gives kNoTexture if the texture isn't loaded, and nothing corrects that until
		// the next discard. Instead, hand out the index right away and point the entry at a fallback until the load is done
		[[nodiscard]] uint32_t findOrAdd(const neo::ResourceManagers& resourceManagers, const neo::TextureHandle& textureHandle);

		// Sends everything added so far to the GPU
		const GPUTextureHandles& upload(const neo::ResourceManagers& resourceManagers);

		// Drops the table on both sides. The textures themselves belong to the materials, so they stay loaded and resident
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		std::vector<neo::TextureHandle> mTextureHandles;
		GPUTextureHandles mHandles;
	};
}
