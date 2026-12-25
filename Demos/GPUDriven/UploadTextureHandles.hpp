#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <vector>

namespace GPUDriven {

	// Fills the texture buffer with one 64-bit bindless handle per texture, in the same order as the list
	// Queued, because only the render thread can ask OpenGL for handles
	void uploadTextureHandles(const neo::ResourceManagers& resourceManagers, const neo::ShaderBufferHandle& textureBuffer, std::vector<neo::TextureHandle> textures);
}
