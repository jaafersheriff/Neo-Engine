#pragma once

#include "ObjectData.hpp"

#include "ECS/Component/Component.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// Every object the GPU driven path draws, and this frame's changes to them
	START_COMPONENT(GPUObjectsComponent);
		neo::ShaderBufferHandle mObjects; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		uint32_t mNumObjects = 0; // Size of mObjects - how many distinct objects in the scene

		neo::ShaderBufferHandle mUpdates; // ObjectUpdate per object that moved this frame. Room for every object
		uint32_t mNumUpdates = 0;
	END_COMPONENT();

	// The buffer keeps the order of the list, which can't be empty
	[[nodiscard]] GPUObjectsComponent createGPUObjects(const neo::ResourceManagers& resourceManagers, const std::vector<ObjectData>& objects);
	void discardGPUObjects(const neo::ResourceManagers& resourceManagers, const GPUObjectsComponent& objects);
}
