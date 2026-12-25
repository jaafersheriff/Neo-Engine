#pragma once

#include "ECS/Component/Component.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// The texture table: every texture the GPU driven path can sample. Materials refer to textures by their index in here
	//
	// TODO - WORKAROUND: the table is built backwards. Textures load first, their handles are stored in MaterialComponents,
	// and _loadScene digs them back out of the entities to fill a table that never changes again. So:
	// - A texture that hasn't loaded when the scene is created is left out until the checkbox is toggled
	// - A texture that is discarded while the scene exists leaves a dead handle behind
	//
	// Long term, TextureManager should own the table, and this file goes away:
	// - asyncLoad hands out the index, so a material can refer to a texture that hasn't loaded yet
	// - The entry points at the manager's fallback texture until the load finishes, then at the real one
	// - Destroying the texture frees its index
	// Watch out for the order in ResourceManagers::_tick: shader buffers tick before textures, so a table update that
	// TextureManager sends through transact lands one tick late
	//
	// Materials, objects and shaders only see the index, so none of them have to change. In Vulkan the table would be a
	// descriptor array, still using the same index
	START_COMPONENT(GPUTexturesComponent);
		neo::ShaderBufferHandle mTextures; // 64-bit bindless handle per distinct texture, indexed by MaterialData::mAlbedoTexture
		uint32_t mNumTextures = 0;
	END_COMPONENT();

	// Index of this texture in the list. Adds it if it isn't in there yet
	// TODO - alias Texure Index? Or is that too many texture resource aliases flying around..
	[[nodiscard]] uint32_t findOrAddTexture(std::vector<neo::TextureHandle>& textures, const neo::TextureHandle& texture);

	// The table keeps the order of the list. Every texture in it must be loaded already
	[[nodiscard]] GPUTexturesComponent createGPUTextures(const neo::ResourceManagers& resourceManagers, std::vector<neo::TextureHandle> textures);
	void discardGPUTextures(const neo::ResourceManagers& resourceManagers, const GPUTexturesComponent& textures);
}
