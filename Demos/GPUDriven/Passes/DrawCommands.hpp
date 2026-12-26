#pragma once

#include "GPUDriven/Scene/PassTypes.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>

namespace GPUDriven {

	// Instructions for where on mesh exists within packed geometry buffers, how many instances of that mesh to draw, and the draw index/count
	// https://registry.khronos.org/OpenGL-Refpages/gl4/html/glMultiDrawElementsIndirect.xhtml
	struct DrawCommand {
		uint32_t mIndexCount;
		uint32_t mInstanceCount;
		uint32_t mFirstIndex;    // In indices, not bytes
		int32_t  mBaseVertex;    // In vertices. Signed, for some reason
		uint32_t mBaseInstance;  // Object/draw index/count
	};
	static_assert(sizeof(DrawCommand) == 20, "Must match the layout OpenGL reads");

	// The part of the command buffer that belongs to one pass
	struct CommandRange {
		uint32_t mStartIndex = 0; // Index of the range's first DrawCommand in GPUDrawCommandHandles::mCommands
		uint32_t mCapacity = 0; // In DrawCommands. Room for every object in the pass
	};

	// One view's draw commands, for one frame. Written by buildCommands and read by drawObjects, both on the GPU
	// buildCommands hands these out, so a view only exists while something builds commands for it
	struct GPUDrawCommandHandles {
		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object, packed at the start of its pass's range
		neo::ShaderBufferHandle mDrawCounts; // One uint per pass, how many commands buildCommands wrote to its range
		PassTypes::PerPass<CommandRange> mRanges;
	};
}
