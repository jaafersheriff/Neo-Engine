#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>

namespace GPUDriven {

	// What to draw this frame. Written by buildCommands and read by drawObjects, both on the GPU
	struct GPUDrawCommands {
		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object
		neo::ShaderBufferHandle mDrawCount; // One uint, how many commands buildCommands wrote
		uint32_t mMaxCommands = 0; // Room in mCommands
	};

	// Owns the buffers that the GPU writes its draw commands to. Not a table, because the CPU never sees what's in them
	//
	// DEFERRED - 6d: needs one range of commands and one count per pass
	// DEFERRED - more views: shadows and occlusion culling each need one of these, so it would move out of GPUScene
	class DrawCommands {
	public:
		const GPUDrawCommands& allocate(const neo::ResourceManagers& resourceManagers, uint32_t maxCommands);
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		GPUDrawCommands mHandles;
	};
}
