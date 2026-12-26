#pragma once

#include "DrawCommands.hpp"
#include "ObjectTable.hpp"

#include "GPUDriven/Assets/MaterialTable.hpp"
#include "GPUDriven/Assets/MeshTable.hpp"
#include "GPUDriven/Assets/TextureTable.hpp"

namespace GPUDriven {

	// Everything the passes need to draw the scene. Handles and counts only, cheap to copy
	struct GPUSceneHandles {
		GPUMeshes mMeshes;
		GPUTextures mTextures;
		GPUMaterials mMaterials;
		GPUObjects mObjects;
		GPUDrawCommands mDrawCommands;
	};

	// The data behind the GPU driven path. Lives on the main thread, outside the ECS
	// The render thread must not touch it. It reads GPUSceneComponent instead
	struct GPUScene {
		MeshTable mMeshes;
		TextureTable mTextures;
		MaterialTable mMaterials;
		ObjectTable mObjects;
		DrawCommands mDrawCommands;

		// Sends every table to the GPU. Needs at least one object
		[[nodiscard]] GPUSceneHandles upload(const neo::ResourceManagers& resourceManagers);

		// Leaves only the CPU copy of the meshes, ready for the next extractObjects
		void discard(const neo::ResourceManagers& resourceManagers);
	};
}
