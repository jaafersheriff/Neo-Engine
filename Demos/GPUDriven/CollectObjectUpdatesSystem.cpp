#include "CollectObjectUpdatesSystem.hpp"
#include "GPUSceneComponent.hpp"
#include "ObjectSlotComponent.hpp"
#include "ObjectUpdate.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include <memory>
#include <vector>

using namespace neo;

namespace GPUDriven {

	void CollectObjectUpdatesSystem::update(ECS& ecs, const ResourceManagers& resourceManagers) {
		NEO_UNUSED(resourceManagers);
		TRACY_ZONEN("CollectObjectUpdatesSystem");

		// While GPU driven is off, flags just stay raised. Nothing is missed when it comes back on
		auto sceneView = ecs.getComponent<GPUSceneComponent>();
		if (!sceneView) {
			return;
		}
		auto& scene = std::get<1>(*sceneView);

		auto view = ecs.getView<SpatialComponent, ObjectSlotComponent>();

		// A new list every frame, because the render thread may still be reading the previous one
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

		scene.mUpdates = std::move(updates);
	}
}
