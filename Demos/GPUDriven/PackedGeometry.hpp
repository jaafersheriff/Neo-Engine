#pragma once

#include "ResourceManager/MeshManager.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// Every mesh back to back. One array per attribute, same as neo::Mesh
	struct PackedGeometry {
		std::vector<float> mPositions; // 3 per vertex
		std::vector<float> mNormals;   // 3 per vertex
		std::vector<float> mUVs;       // 2 per vertex
		std::vector<uint16_t> mIndices;
	};

	// Where one mesh lives inside the packed geometry
	struct MeshRange {
		uint32_t mIndexCount = 0;
		uint32_t mFirstIndex = 0; // In indices, not bytes
		uint32_t mBaseVertex = 0;  // In vertices, not floats or bytes
	};

	// Append a mesh to the packed geometry and return where it landed
	MeshRange appendMesh(PackedGeometry& geometry, const neo::MeshLoadDetails& mesh);
}
