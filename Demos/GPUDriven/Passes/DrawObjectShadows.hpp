#pragma once

#include "GPUDriven/Scene/GPUScene.hpp"

#include "ECS/ECS.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// The GPU driven version of neo::drawCSMShadows. Each cascade culls against its own camera, then draws its mip of the light's CSMShadowMapComponent
	// Must come after scatterObjects and before drawObjects
	void drawObjectShadows(neo::RenderPasses& renderPasses, const neo::ResourceManagers& resourceManagers, const neo::ECS& ecs, const neo::ECS::Entity lightEntity, const GPUSceneHandles& scene);
}
