#pragma once

#include "ECS/Component/Component.hpp"

#include "ResourceManager/MeshManager.hpp"
#include "ResourceManager/ShaderBufferManager.hpp"

namespace GPUDriven {

	// Everything the GPU driven path draws. Handles only, because components are cloned every frame
	START_COMPONENT(GPUSceneComponent);
		neo::MeshHandle mMesh; // Every mesh, packed into one
		neo::ShaderBufferHandle mObjects; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		neo::ShaderBufferHandle mCommands; // DrawCommand per object, written by buildCommands
		neo::ShaderBufferHandle mMeshRanges; // MeshRange per mesh, indexed by ObjectData::mMeshIndex
		neo::ShaderBufferHandle mUpdates; // ObjectUpdate per object that moved this frame. Room for every object
		uint32_t mNumUpdates = 0;
		uint32_t mNumCommands = 0;
		uint32_t mNumPrimitives = 0; // Across every object, for the frame stats
	END_COMPONENT();
}
