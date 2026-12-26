#include "GPUScene.hpp"

using namespace neo;

namespace GPUDriven {

	GPUSceneHandles GPUScene::upload(const ResourceManagers& resourceManagers) {
		GPUSceneHandles handles;
		handles.mMeshes = mMeshes.upload(resourceManagers);
		handles.mTextures = mTextures.upload(resourceManagers);
		handles.mMaterials = mMaterials.upload(resourceManagers);
		handles.mObjects = mObjects.upload(resourceManagers);
		handles.mDrawCommands = mDrawCommands.allocate(resourceManagers, mObjects.size()); // Worst case, every object is visible
		return handles;
	}

	void GPUScene::discard(const ResourceManagers& resourceManagers) {
		mMeshes.discard(resourceManagers);
		mTextures.discard(resourceManagers);
		mMaterials.discard(resourceManagers);
		mObjects.discard(resourceManagers);
		mDrawCommands.discard(resourceManagers);
	}
}
