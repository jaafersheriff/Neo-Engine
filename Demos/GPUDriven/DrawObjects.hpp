#pragma once

#include "ECS/ECS.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// Draws every visible object with one multi-draw. The only pass that needs every GPU* component
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity);
}
