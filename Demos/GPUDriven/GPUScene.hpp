#pragma once

#include "MeshTable.hpp"

namespace GPUDriven {

	// The tables behind the GPU driven path. They live on the main thread, outside the ECS
	// The render thread must not touch them. It reads GPUSceneComponent instead
	//
	// TODO - step 2: textures, materials, objects and draw commands get a class in here too
	struct GPUScene {
		MeshTable mMeshes;
	};
}
