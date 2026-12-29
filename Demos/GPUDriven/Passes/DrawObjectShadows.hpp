#pragma once

#include "GPUDriven/Scene/GPUScene.hpp"

#include "ECS/ECS.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

namespace GPUDriven {

	// The GPU driven version of neo::drawCSMShadows. Each cascade culls against its own camera, then draws its mip of the light's CSMShadowMapComponent
	// Must come after scatterObjects and before drawObjects
	// Casters are picked per bucket, not per object: every object in the opaque and alpha test buckets casts, and nothing else does
	// Unlike neo::drawCSMShadows there's no ShadowCasterRenderComponent filter, because the GPU object list has no per-object caster info. An opaque non-caster can't be expressed
	// TODO - a caster flag in ObjectData (mPadding has room), filled by extractObjects from ShadowCasterRenderComponent and tested by buildCommands for shadow views
	void drawObjectShadows(neo::RenderPasses& renderPasses, const neo::ResourceManagers& resourceManagers, const neo::ECS& ecs, const neo::ECS::Entity lightEntity, const GPUSceneHandles& scene);
}
