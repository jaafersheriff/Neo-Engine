#pragma once

#include "Renderer/RenderingSystems/RenderPass.hpp"

#include <glm/glm.hpp>

namespace GPUDriven {

	// Fills the command buffer on the GPU, with one command per object that cullPV can see
	// Must come after scatterObjects and before drawObjects
	// TODO - this could return the command buffer..?
	void buildCommands(neo::RenderPasses& renderPasses, const glm::mat4& cullPV);
}
