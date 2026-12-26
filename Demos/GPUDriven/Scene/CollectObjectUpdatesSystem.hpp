#pragma once

#include "ECS/Systems/System.hpp"

#include "ObjectUpdate.hpp"

#include <memory>
#include <vector>

namespace GPUDriven {

	// Uploads this frame's moved objects for scatterObjects. Must be the last system, so it sees every other system's writes
	// TEMPORARY - scans every SpatialComponent's changed flag each frame, so there can only be one consumer. Long term, a
	// revamped Messenger delivers transform changes instead
	// TODO - live material edits: only transforms are collected
	class CollectObjectUpdatesSystem : public neo::System {
	public:
		CollectObjectUpdatesSystem() :
			System("Collect Object Updates System")
		{}

		virtual void update(neo::ECS& ecs, const neo::ResourceManagers& resourceManagers) override;

	private:
		// The last list handed to transact. Expires once the render thread has uploaded it
		std::weak_ptr<const std::vector<ObjectUpdate>> mPendingUpdates;
	};
}
