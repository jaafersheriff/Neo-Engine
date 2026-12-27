#pragma once

#include "GPUDriven/Scene/DrawLayout.hpp"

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

	// One view's draw commands, for one frame. Written by buildCommands and read by drawObjects, both on the GPU
	struct GPUDrawCommandHandles {
		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object, packed at the start of its bucket's range in CommandLayout
		neo::ShaderBufferHandle mDrawCounts; // One uint per bucket, how many commands buildCommands wrote to its range
	};
}
