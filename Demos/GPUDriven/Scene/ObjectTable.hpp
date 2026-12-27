#pragma once

#include "ObjectData.hpp"
#include "DrawLayout.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// What the passes need to update and draw the objects in an ObjectTable
	struct GPUObjectsHandles {
		neo::ShaderBufferHandle mObjectsHandle; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		uint32_t mNumObjects = 0;
		CommandLayout mLayout; // Where each bucket's commands go, in every view
		neo::ShaderBufferHandle mBucketStartsHandle; // uint per bucket, mLayout's range starts for buildCommands.compute. Indexed by ObjectData::mBucketIndex

		neo::ShaderBufferHandle mUpdatesHandle; // ObjectUpdate per object that moved this frame. Room for every object
		uint32_t mNumUpdates = 0; // Changes every frame, so CollectObjectUpdatesSystem sets it on the GPUSceneComponent
	};

	// Every object the GPU driven path draws, and each one's slot. Main thread only
	// The CPU side is what was last uploaded, so it doesn't see later movement
	// DEFERRED - spawn and delete: needs a free list of slots, and a way to mark a slot as empty for buildCommands.compute
	// TODO - this thing is probably temporary - the ECS should own the objects, and the GPU driven path should just see them
	class ObjectTable {
	public:
		// Returns the object's slot, which stays the same until discard
		[[nodiscard]] uint32_t add(const ObjectData& object);

		[[nodiscard]] uint32_t size() const { return static_cast<uint32_t>(mObjects.size()); }

		// Can't be empty. drawLayout must be the one the objects' bucket indices came from
		const GPUObjectsHandles& upload(const neo::ResourceManagers& resourceManagers, const DrawLayout& drawLayout);

		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		std::vector<ObjectData> mObjects;
		PerBucket<uint32_t> mCountPerBucket = {};
		GPUObjectsHandles mHandles;
	};
}
