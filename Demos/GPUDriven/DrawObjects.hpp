#pragma once

#include "ECS/ECS.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// Draws the GPUSceneComponent with one multi-draw
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity);
}
