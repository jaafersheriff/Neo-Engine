#pragma once

#include "ECS/Component/Component.hpp"

#include "ResourceManager/MeshManager.hpp"
#include "ResourceManager/ShaderBufferManager.hpp"

#include "ObjectUpdate.hpp"

#include <memory>
#include <vector>

namespace GPUDriven {

	// Everything the GPU driven path draws. Handles and pointers only, because components are cloned every frame
	START_COMPONENT(GPUSceneComponent);
		neo::MeshHandle mMesh; // Every mesh, packed into one
		neo::ShaderBufferHandle mObjects; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		neo::ShaderBufferHandle mCommands; // DrawCommand per object
		neo::ShaderBufferHandle mUpdateBuffer; // mUpdates is uploaded here. Room for every object
		std::shared_ptr<const std::vector<ObjectUpdate>> mUpdates; // Objects that moved this frame, shared_ptr because it's sized for the worst case, and components are copied for the Render thread's ECS
		uint32_t mNumCommands = 0;
		uint32_t mNumPrimitives = 0; // Across every object, for the frame stats
	END_COMPONENT();
}
