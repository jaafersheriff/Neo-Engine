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
	void extractObjects(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene, const DrawLayout& drawLayout) {
		scene.mDrawLayout = drawLayout;
		uint32_t numUnmatched = 0;
		for (auto&& [entity, spatial, meshComponent, material] : ecs.getView<SpatialComponent, MeshComponent, MaterialComponent>().each()) {
			const std::optional<uint32_t> meshIndex = scene.mMeshTable.find(meshComponent.mMeshHandle);
			if (!meshIndex) {
				continue;
			}
			const std::optional<uint32_t> bucketIndex = drawLayout.match(ecs, entity);
			if (!bucketIndex) {
				// TODO - maybe we reserve one bucket at the tail for any object that has no representative bucket or matches multiple buckets
				numUnmatched++;
				continue;
			}

			// TODO - material data construction should move to material table
			MaterialData materialData;
			materialData.mAlbedo = material.mAlbedoColor;
			materialData.mEmissiveFactor = material.mEmissiveFactor;
			materialData.mEmissiveTextureIndex = scene.mTextureTable.findOrAdd(resourceManagers, material.mEmissiveMap);
			materialData.mAlbedoTextureIndex = scene.mTextureTable.findOrAdd(resourceManagers, material.mAlbedoMap);
			materialData.mNormalTextureIndex = scene.mTextureTable.findOrAdd(resourceManagers, material.mNormalMap);
			materialData.mMetalRoughnessTextureIndex = scene.mTextureTable.findOrAdd(resourceManagers, material.mMetallicRoughnessMap);
			materialData.mNormalScale = material.mNormalScale;
			materialData.mMetalness = material.mMetallic;
			materialData.mRoughness = material.mRoughness;
			const uint32_t materialIndex = scene.mMaterialTable.findOrAdd(materialData);
			const uint32_t slot = scene.mObjects.add(
				// TODO - object construction should move to object table
				ObjectData{ 
					spatial.getModelMatrix(), 
					*meshIndex, 
					materialIndex, 
					*bucketIndex
				}
			);
			ecs.addComponent<ObjectSlotComponent>(entity, slot);
		}
		if (numUnmatched > 0) {
			NEO_LOG_W("%u objects match no DrawLayout bucket, or more than one. They won't be drawn", numUnmatched);
		}
	}
}
