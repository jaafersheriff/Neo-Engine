#pragma once

#include "MaterialData.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// What the passes need to shade with a MaterialTable
	struct GPUMaterialsHandles {
		neo::ShaderBufferHandle mMaterialsHandle; // MaterialData per material, indexed by ObjectData::mMaterialIndex
		uint32_t mNumMaterials = 0;
	};

	// Every distinct material the GPU driven path can draw with, and each one's index. Main thread only
	// DEFERRED - engine port: there is no material manager to move this to yet
	class MaterialTable {
	public:
		// TODO - linear search. Fine for a few dozen materials
		[[nodiscard]] uint32_t findOrAdd(const MaterialData& material);

		// Can't be empty
		const GPUMaterialsHandles& upload(const neo::ResourceManagers& resourceManagers);

		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		std::vector<MaterialData> mMaterials;
		GPUMaterialsHandles mHandles;
	};
}
