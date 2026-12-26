#pragma once

#include "DrawCommands.hpp"
#include "ObjectTable.hpp"

#include "GPUDriven/Assets/MaterialTable.hpp"
#include "GPUDriven/Assets/MeshTable.hpp"
#include "GPUDriven/Assets/TextureTable.hpp"

namespace GPUDriven {

	// Everything the passes need to draw the scene. Handles and counts only, cheap to copy
	struct GPUSceneHandles {
		// TODO - each of these owns handles to GPU resources, but the tables also own them...there should only be one owner..
		GPUMeshHandles mMeshes;
		GPUTextureHandles mTextures;
		GPUMaterialsHandles mMaterials;
		GPUObjectsHandles mObjects;
		GPUDrawCommandHandles mDrawCommands;
	};

	// The data behind the GPU driven path. Lives on the main thread, outside the ECS
	// The render thread must not touch it. It reads GPUSceneComponent instead
	struct GPUScene {
		MeshTable mMeshTable;
		TextureTable mTextureTable;
		MaterialTable mMaterialTable;
		ObjectTable mObjects;
		DrawCommands mDrawCommands;

		// Sends every table to the GPU. Needs at least one object
		[[nodiscard]] GPUSceneHandles upload(const neo::ResourceManagers& resourceManagers);

		// Leaves only the CPU copy of the meshes, ready for the next extractObjects
		void discard(const neo::ResourceManagers& resourceManagers);
	};
}
