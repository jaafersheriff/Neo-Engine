#pragma once

#include "GPUDriven/Scene/GPUScene.hpp"

#include "ECS/ECS.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// Draws every visible object with one multi-draw. The only pass that needs all of the scene's handles
	void drawObjects(neo::RenderPasses& renderPasses, const neo::FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const neo::ECS::Entity cameraEntity, const GPUSceneHandles& scene);
}
