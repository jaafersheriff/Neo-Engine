#include "CollectObjectUpdatesSystem.hpp"
#include "GPUSceneComponent.hpp"
#include "ObjectSlotComponent.hpp"
#include "ObjectUpdate.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <atomic>
#include <memory>
#include <vector>

using namespace neo;

namespace GPUDriven {

	void CollectObjectUpdatesSystem::update(ECS& ecs, const ResourceManagers& resourceManagers) {
		TRACY_ZONEN("CollectObjectUpdatesSystem");

		// While GPU driven is off, flags just stay raised. Nothing is missed when it comes back on
		auto sceneView = ecs.getComponent<GPUSceneComponent>();
		if (!sceneView) {
			return;
		}
		GPUObjectsHandles& objects = std::get<1>(*sceneView).mHandles.mObjects;

		objects.mNumUpdates = 0;

		// Transactions only drain while rendering, so they would pile up while minimized. Leave the flags raised until
		// the last list is uploaded
		if (!mPendingUpdates.expired()) {
			return;
		}

		auto view = ecs.getView<SpatialComponent, ObjectSlotComponent>();

		// Shared, because transact copies the function that holds it
		auto updates = std::make_shared<std::vector<ObjectUpdate>>();
		updates->resize(view.size_hint());
		std::atomic_size_t index{ 0 };

		ecs.parallelForEach<SpatialComponent, ObjectSlotComponent>([&updates, &index](ECS::Entity, SpatialComponent& spatial, ObjectSlotComponent& slot) {
			if (!spatial.consumeChanged()) {
				return;
			}
			size_t i = index.fetch_add(1);
			NEO_ASSERT(i < updates->size(), "size_hint failed: buffer %d elements, index %d", updates->size(), i);
			(*updates)[i] = ObjectUpdate{ spatial.getModelMatrix(), slot.mSlot };
		});

		updates->resize(index.load());

		if (updates->empty()) {
			return;
		}

		objects.mNumUpdates = static_cast<uint32_t>(updates->size());
		mPendingUpdates = updates;
		resourceManagers.mShaderBufferManager.transact(objects.mUpdatesHandle, [updates](ShaderBuffer& buffer) {
			buffer.update(static_cast<uint32_t>(updates->size() * sizeof(ObjectUpdate)), reinterpret_cast<const uint8_t*>(updates->data()));
		});
	}
}
