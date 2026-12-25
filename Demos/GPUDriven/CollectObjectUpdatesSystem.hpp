#pragma once

#include "ECS/Systems/System.hpp"

#include "ObjectUpdate.hpp"

#include <memory>
#include <vector>

namespace GPUDriven {

	// Uploads this frame's list of moved objects, for scatterObjects to apply on the GPU
	// Must be the last system, so it sees every other system's writes. ImGui runs after all systems, so gizmo and
	// editor changes are picked up next frame
	//
	// TEMPORARY - finds moved objects through a changed flag that every SpatialComponent setter raises
	// - Any source of movement is covered, and nothing has to declare itself as a mover
	// - Every object is scanned every frame, even if nothing moved
	// - Consuming the flag clears it, so there can only be one consumer
	// - A list that never gets rendered (e.g. window minimized or resized) is lost, and its objects stay stale until they move again
	//
	// Long term, a revamped Messenger should deliver transform changes instead, replacing both the flag and the scan
	// Today's isn't suited to it: SpatialComponent doesn't know its entity, each message takes a global lock, and
	// several writes to one transform send duplicates
	//
	// TODO - live material edits: only transforms are collected. MaterialComponent needs the same treatment, see MaterialData.hpp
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
