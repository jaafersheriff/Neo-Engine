#pragma once

#include "ObjectData.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// Every object the GPU driven path draws, and this frame's changes to them
	struct GPUObjects {
		neo::ShaderBufferHandle mObjects; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		uint32_t mNumObjects = 0; // Size of mObjects - how many distinct objects in the scene

		neo::ShaderBufferHandle mUpdates; // ObjectUpdate per object that moved this frame. Room for every object
		uint32_t mNumUpdates = 0;
	};

	// The buffer keeps the order of the list, which can't be empty
	[[nodiscard]] GPUObjects createGPUObjects(const neo::ResourceManagers& resourceManagers, const std::vector<ObjectData>& objects);
	void discardGPUObjects(const neo::ResourceManagers& resourceManagers, const GPUObjects& objects);
}
