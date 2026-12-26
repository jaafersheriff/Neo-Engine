#pragma once

#include "PassTypes.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>

namespace GPUDriven {

	// The part of the command buffer that belongs to one pass
	struct CommandRange {
		uint32_t mStartIndex = 0; // Index of the range's first DrawCommand in GPUDrawCommands::mCommands
		uint32_t mCapacity = 0; // In DrawCommands. Room for every object in the pass
	};

	// What to draw this frame. Written by buildCommands and read by drawObjects, both on the GPU
	struct GPUDrawCommandHandles {
		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object, packed at the start of its pass's range
		neo::ShaderBufferHandle mDrawCounts; // One uint per pass, how many commands buildCommands wrote to its range
		PassTypes::PerPass<CommandRange> mRanges;
	};

	// Owns the buffers that the GPU writes its draw commands to. Not a table, because the CPU never sees what's in them
	//
	// DEFERRED - more views: shadows and occlusion culling each need one of these, so it would move out of GPUScene
	class DrawCommands {
	public:
		// Makes room for the worst case, where every object is visible. Needs at least one object
		const GPUDrawCommandHandles& allocate(const neo::ResourceManagers& resourceManagers, const PassTypes::PerPass<uint32_t>& objectsPerPass);
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		GPUDrawCommandHandles mHandles;
	};
}
