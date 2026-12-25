#pragma once

#include "ECS/Component/Component.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include <memory>
#include <vector>

namespace GPUDriven {

	// Every mesh the GPU driven path can draw
	START_COMPONENT(GPUMeshesComponent);
		neo::MeshHandle mMesh; // Every mesh, packed into one
		neo::ShaderBufferHandle mMeshRanges; // MeshRange per mesh, indexed by ObjectData::mMeshIndex
	END_COMPONENT();

	// Packs the meshes into one. The ranges keep the order of the list
	[[nodiscard]] GPUMeshesComponent createGPUMeshes(const neo::ResourceManagers& resourceManagers, const std::vector<std::unique_ptr<neo::MeshLoadDetails>>& meshes);
	void discardGPUMeshes(const neo::ResourceManagers& resourceManagers, const GPUMeshesComponent& meshes);
}
