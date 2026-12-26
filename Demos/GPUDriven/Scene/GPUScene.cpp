#include "GPUScene.hpp"

using namespace neo;

namespace GPUDriven {

	GPUSceneHandles GPUScene::upload(const ResourceManagers& resourceManagers) {
		GPUSceneHandles handles;
		handles.mMeshes = mMeshTable.upload(resourceManagers);
		handles.mTextures = mTextureTable.upload(resourceManagers);
		handles.mMaterials = mMaterialTable.upload(resourceManagers);
		handles.mObjects = mObjects.upload(resourceManagers);
		handles.mDrawCommands = mDrawCommands.allocate(resourceManagers, mObjects.countPerPass());
		return handles;
	}

	void GPUScene::discard(const ResourceManagers& resourceManagers) {
		mMeshTable.discard(resourceManagers);
		mTextureTable.discard(resourceManagers);
		mMaterialTable.discard(resourceManagers);
		mObjects.discard(resourceManagers);
		mDrawCommands.discard(resourceManagers);
	}
}
