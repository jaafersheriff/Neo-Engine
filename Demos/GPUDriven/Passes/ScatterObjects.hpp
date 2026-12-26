#pragma once

#include "GPUDriven/Scene/ObjectTable.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// Writes this frame's moved objects into the object buffer. Must come before anything that reads that buffer
	void scatterObjects(neo::RenderPasses& renderPasses, const GPUObjectsHandles& objects);
}
