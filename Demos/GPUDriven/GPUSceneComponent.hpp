#pragma once

#include "ECS/Component/Component.hpp"

#include "ResourceManager/MeshManager.hpp"
#include "ResourceManager/ShaderBufferManager.hpp"

namespace GPUDriven {

	// Everything the GPU driven path draws. Handles only, because components are cloned every frame
	START_COMPONENT(GPUSceneComponent);
		neo::MeshHandle mMesh; // Every mesh, packed into one
		neo::ShaderBufferHandle mMeshRanges; // MeshRange per mesh, indexed by ObjectData::mMeshIndex

		neo::ShaderBufferHandle mMaterials; // MaterialData per distinct material, indexed by ObjectData::mMaterialIndex
		uint32_t mNumMaterials = 0;

		neo::ShaderBufferHandle mTextures; // 64-bit bindless handle per distinct texture, indexed by MaterialData::mAlbedoTexture
		uint32_t mNumTextures = 0;

		neo::ShaderBufferHandle mObjects; // ObjectData per object, indexed by ObjectSlotComponent::mSlot
		uint32_t mNumObjects = 0; // Size of mObjects - how many distinct objects in the scene

		neo::ShaderBufferHandle mUpdates; // ObjectUpdate per object that moved this frame. Room for every object
		uint32_t mNumUpdates = 0;

		neo::ShaderBufferHandle mCommands; // DrawCommand per visible object, written by buildCommands. Room for every object
		neo::ShaderBufferHandle mDrawCount; // One uint, how many commands buildCommands wrote
	END_COMPONENT();
}
