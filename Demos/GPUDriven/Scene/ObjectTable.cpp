#include "ObjectTable.hpp"
#include "ObjectUpdate.hpp"

#include "Util/HashedString.hpp"

using namespace neo;

namespace GPUDriven {

	uint32_t ObjectTable::add(const ObjectData& object) {
		mObjects.push_back(object);
		mCountPerPass[object.mPassIndex]++;
		return static_cast<uint32_t>(mObjects.size() - 1);
	}

	const GPUObjectsHandles& ObjectTable::upload(const ResourceManagers& resourceManagers) {
		mHandles.mNumObjects = size();
		mHandles.mObjectsHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mObjects.size() * sizeof(ObjectData)),
			reinterpret_cast<const uint8_t*>(mObjects.data())
		});

		// Room for the worst case, where every object moves
		const std::vector<ObjectUpdate> emptyUpdates(mObjects.size());
		mHandles.mUpdatesHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Object Updates"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyUpdates.size() * sizeof(ObjectUpdate)),
			reinterpret_cast<const uint8_t*>(emptyUpdates.data())
		});
		return mHandles;
	}

	void ObjectTable::discard(const ResourceManagers& resourceManagers) {
		// asyncLoad returns an existing buffer as is, so a quick re-tick would get these stale transforms back
		resourceManagers.mShaderBufferManager.discard(mHandles.mObjectsHandle);
		resourceManagers.mShaderBufferManager.discard(mHandles.mUpdatesHandle);
		mHandles = {};
		mObjects.clear();
		mCountPerPass = {};
	}
}
