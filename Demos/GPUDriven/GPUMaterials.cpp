#include "GPUMaterials.hpp"

using namespace neo;

namespace GPUDriven {

	uint32_t findOrAddMaterial(std::vector<MaterialData>& materials, const MaterialData& material) {
		for (size_t i = 0; i < materials.size(); i++) {
			// TODO - concoct some deduplication or drain system between GPU MaterialData and ECS/CPU MaterialComponent that also handles material updates
			// TODO - introduce some MaterialData comparator
			if (materials[i].mAlbedo == material.mAlbedo
				&& materials[i].mAlbedoTexture == material.mAlbedoTexture) {
				return static_cast<uint32_t>(i);
			}
		}

		materials.push_back(material);
		return static_cast<uint32_t>(materials.size() - 1);
	}

	GPUMaterials createGPUMaterials(const ResourceManagers& resourceManagers, const std::vector<MaterialData>& materials) {
		GPUMaterials handles;
		handles.mNumMaterials = static_cast<uint32_t>(materials.size());
		handles.mMaterials = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Materials"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(materials.size() * sizeof(MaterialData)),
			reinterpret_cast<const uint8_t*>(materials.data())
		});
		return handles;
	}

	void discardGPUMaterials(const ResourceManagers& resourceManagers, const GPUMaterials& materials) {
		resourceManagers.mShaderBufferManager.discard(materials.mMaterials);
	}
}
