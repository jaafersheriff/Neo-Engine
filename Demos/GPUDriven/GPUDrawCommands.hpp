#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>

namespace GPUDriven {

	// What to draw this frame. Written by buildCommands and read by drawObjects, both on the GPU
	// TODO - ownership is weird. This could live in the actual renderer module
	struct GPUDrawCommands {
		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object
		neo::ShaderBufferHandle mDrawCount; // One uint, how many commands buildCommands wrote
		uint32_t mMaxCommands = 0; // Room in mCommands
	};

	[[nodiscard]] GPUDrawCommands createGPUDrawCommands(const neo::ResourceManagers& resourceManagers, uint32_t maxCommands);
	void discardGPUDrawCommands(const neo::ResourceManagers& resourceManagers, const GPUDrawCommands& drawCommands);
}
