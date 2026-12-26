#include "GPUObjects.hpp"
#include "ObjectUpdate.hpp"

using namespace neo;

namespace GPUDriven {

	GPUObjects createGPUObjects(const ResourceManagers& resourceManagers, const std::vector<ObjectData>& objects) {
		GPUObjects handles;
		handles.mNumObjects = static_cast<uint32_t>(objects.size());

		// Per-object data - essentially stripping the ECS components down to just the per-draw-relevant bits
		handles.mObjects = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(objects.size() * sizeof(ObjectData)),
			reinterpret_cast<const uint8_t*>(objects.data())
		});

		// Incremental updates to Objects buffer. Prep for worst case, where every object moves
		// TODO - should this be moved to the update system?
		const std::vector<ObjectUpdate> emptyUpdates(objects.size());
		handles.mUpdates = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Object Updates"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyUpdates.size() * sizeof(ObjectUpdate)),
			reinterpret_cast<const uint8_t*>(emptyUpdates.data())
		});
		return handles;
	}

	void discardGPUObjects(const ResourceManagers& resourceManagers, const GPUObjects& objects) {
		// asyncLoad returns an existing buffer as is, so a quick re-tick would get these stale transforms back
		resourceManagers.mShaderBufferManager.discard(objects.mObjects);
		resourceManagers.mShaderBufferManager.discard(objects.mUpdates);
	}
}
