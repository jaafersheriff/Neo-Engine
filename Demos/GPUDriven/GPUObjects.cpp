#include "GPUObjects.hpp"
#include "LoadBuffer.hpp"
#include "ObjectUpdate.hpp"

using namespace neo;

namespace GPUDriven {

	GPUObjectsComponent createGPUObjects(const ResourceManagers& resourceManagers, const std::vector<ObjectData>& objects) {
		GPUObjectsComponent component;
		component.mNumObjects = static_cast<uint32_t>(objects.size());

		// Per-object data - essentially stripping the ECS components down to just the per-draw-relevant bits
		component.mObjects = loadBuffer(resourceManagers, "Objects", objects);

		// Incremental updates to Objects buffer. Prep for worst case, where every object moves
		// TODO - should this be moved to the update system?
		component.mUpdates = loadBuffer(resourceManagers, "Object Updates", std::vector<ObjectUpdate>(objects.size()));
		return component;
	}

	void discardGPUObjects(const ResourceManagers& resourceManagers, const GPUObjectsComponent& objects) {
		// asyncLoad returns an existing buffer as is, so a quick re-tick would get these stale transforms back
		resourceManagers.mShaderBufferManager.discard(objects.mObjects);
		resourceManagers.mShaderBufferManager.discard(objects.mUpdates);
	}
}
