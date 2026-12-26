#pragma once

#include "GPUScene.hpp"

#include "ECS/ECS.hpp"

namespace GPUDriven {

	// Fills the scene's tables from every entity that can be drawn, and gives each one an ObjectSlotComponent
	// The only code that knows both the ECS and the tables. Nothing reaches the GPU until GPUScene::upload
	// Anything that moves afterwards is handled by CollectObjectUpdatesSystem and scatterObjects
	//
	// TEMPORARY - a one-off walk over everything. Long term, a listener on the components that hold GPU data queues up what
	// changed, and a drain writes only that to the tables. That replaces CollectObjectUpdatesSystem as well
	// Keep logic out of here: what should last goes in a table
	void extractObjects(neo::ECS& ecs, const neo::ResourceManagers& resourceManagers, GPUScene& scene);
}
