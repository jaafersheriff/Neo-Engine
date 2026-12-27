#pragma once

#include "GPUScene.hpp"

#include "ECS/ECS.hpp"

namespace GPUDriven {

	// Fills the scene's tables from every drawable entity, and gives each one an ObjectSlotComponent
	// Each object goes in the one drawLayout bucket it matches. Objects that match none, or several, are left out with a warning
	// TEMPORARY - a one-off walk over everything. Keep logic out of here: what should last goes in a table
	void extractObjects(neo::ECS& ecs, const neo::ResourceManagers& resourceManagers, GPUScene& scene, const DrawLayout& drawLayout);
}
