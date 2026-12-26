#include "ExtractObjects.hpp"
#include "ObjectSlotComponent.hpp"

#include "ECS/Component/RenderingComponent/MaterialComponent.hpp"
#include "ECS/Component/RenderingComponent/MeshComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include <optional>

using namespace neo;

namespace GPUDriven {

	// TODO - replace this with something that 
	// 1. doesn't require iterating over each object
	// 2. can react to new/discarded entities
	// Probably works with whatever replaces CollectObjectUpdatesSystem
	void extractObjects(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene) {
		// DEFERRED - 6d: takes every object, whatever its pass type. Sort them by pass here
		for (auto&& [entity, spatial, meshComponent, material] : ecs.getView<SpatialComponent, MeshComponent, MaterialComponent>().each()) {
			const std::optional<uint32_t> meshIndex = scene.mMeshes.find(meshComponent.mMeshHandle);
			if (!meshIndex) {
				continue;
			}

			const uint32_t albedoTexture = scene.mTextures.findOrAdd(resourceManagers, material.mAlbedoMap);
			const uint32_t normalTexture = scene.mTextures.findOrAdd(resourceManagers, material.mNormalMap);
			const uint32_t materialIndex = scene.mMaterials.findOrAdd(MaterialData{ material.mAlbedoColor, albedoTexture, normalTexture, material.mNormalScale });
			const uint32_t slot = scene.mObjects.add(ObjectData{ spatial.getModelMatrix(), *meshIndex, materialIndex });
			ecs.addComponent<ObjectSlotComponent>(entity, slot);
		}
	}
}
