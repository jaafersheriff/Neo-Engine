#pragma once

#include "MaterialData.hpp"

#include "ECS/Component/Component.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// Every material the GPU driven path can draw with
	START_COMPONENT(GPUMaterialsComponent);
		neo::ShaderBufferHandle mMaterials; // MaterialData per distinct material, indexed by ObjectData::mMaterialIndex
		uint32_t mNumMaterials = 0;
	END_COMPONENT();

	// Index of this material in the list. Adds it if no equal one is in there yet
	// TODO - need a new solution once we get to real content
	[[nodiscard]] uint32_t findOrAddMaterial(std::vector<MaterialData>& materials, const MaterialData& material);

	// The buffer keeps the order of the list, which can't be empty
	[[nodiscard]] GPUMaterialsComponent createGPUMaterials(const neo::ResourceManagers& resourceManagers, const std::vector<MaterialData>& materials);
	void discardGPUMaterials(const neo::ResourceManagers& resourceManagers, const GPUMaterialsComponent& materials);
}
