#include "ObjectTable.hpp"
#include "ObjectUpdate.hpp"

#include "Util/HashedString.hpp"

using namespace neo;

namespace GPUDriven {

	uint32_t ObjectTable::add(const ObjectData& object) {
		NEO_ASSERT(object.mBucketIndex < kMaxBuckets, "Bucket index out of range");
		mObjects.push_back(object);
		mCountPerBucket[object.mBucketIndex]++;
		return static_cast<uint32_t>(mObjects.size() - 1);
	}

	const GPUObjectsHandles& ObjectTable::upload(const ResourceManagers& resourceManagers, const DrawLayout& drawLayout) {
		mHandles.mNumObjects = size();
		mHandles.mLayout = drawLayout.layOut(mCountPerBucket);
		for (ObjectData& object : mObjects) {
			object.mCommandStart = mHandles.mLayout.mRanges[object.mBucketIndex].mStartIndex;
		}
		mHandles.mObjectsHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mObjects.size() * sizeof(ObjectData)),
			reinterpret_cast<const uint8_t*>(mObjects.data()),
			false
		});

		// Room for the worst case, where every object moves
		mHandles.mUpdatesHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Object Updates"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mObjects.size() * sizeof(ObjectUpdate)),
			nullptr,
			false
		});
		return mHandles;
	}

	void ObjectTable::discard(const ResourceManagers& resourceManagers) {
		// asyncLoad returns an existing buffer as is, so a quick re-tick would get these stale transforms back
		resourceManagers.mShaderBufferManager.discard(mHandles.mObjectsHandle);
		resourceManagers.mShaderBufferManager.discard(mHandles.mUpdatesHandle);
		mHandles = {};
		mObjects.clear();
		mCountPerBucket = {};
	}
}
