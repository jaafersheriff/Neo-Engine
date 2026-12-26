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
	// Knows nothing about entities or MaterialComponent
	//
	// DEFERRED - engine port: there is no material manager to move this to yet
	class MaterialTable {
	public:
		// Index of the material. Adds it if no equal one is in here yet
		// TODO - linear search. Fine for a few dozen materials
		[[nodiscard]] uint32_t findOrAdd(const MaterialData& material);

		// Sends everything added so far to the GPU. Can't be empty
		// DEFERRED - live edits: upload again when entries were added
		const GPUMaterialsHandles& upload(const neo::ResourceManagers& resourceManagers);

		// Drops the table on both sides
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		std::vector<MaterialData> mMaterials;
		GPUMaterialsHandles mHandles;
	};
}
