#pragma once

#include "ResourceManager/MeshManager.hpp"

#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

namespace GPUDriven {

	// The index type of the packed geometry. Change it here and everything below follows
	using PackedIndex = uint16_t;
	static_assert(std::is_same_v<PackedIndex, uint16_t> || std::is_same_v<PackedIndex, uint32_t>);
	constexpr neo::types::ByteFormats kPackedIndexFormat = std::is_same_v<PackedIndex, uint16_t>
		? neo::types::ByteFormats::UnsignedShort
		: neo::types::ByteFormats::UnsignedInt;
	// Per mesh, not in total, because the base vertex is added after the index is read
	constexpr std::size_t kMaxVerticesPerMesh = static_cast<std::size_t>(std::numeric_limits<PackedIndex>::max()) + 1;

	// Every mesh back to back. One array per attribute, same as neo::Mesh
	struct PackedGeometry {
		std::vector<float> mPositions; // 3 per vertex
		std::vector<float> mNormals;   // 3 per vertex
		std::vector<float> mUVs;       // 2 per vertex
		std::vector<PackedIndex> mIndices;
	};

	// Where one mesh lives inside the packed geometry
	struct MeshRange {
		uint32_t mIndexCount = 0;
		uint32_t mFirstIndex = 0; // In indices, not bytes
		int32_t mBaseVertex = 0;  // In vertices, not floats or bytes
	};
	static_assert(sizeof(MeshRange) == 12, "Must match MeshRange in buildCommands.compute");

	// Append a mesh to the packed geometry and return where it landed
	MeshRange appendMesh(PackedGeometry& geometry, const neo::MeshLoadDetails& mesh);
}
