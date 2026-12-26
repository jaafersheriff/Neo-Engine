#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <limits>
#include <mutex>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace GPUDriven {

	// The index type of the packed geometry. Change it here and everything below follows
	using PackedIndex = uint32_t;
	static_assert(std::is_same_v<PackedIndex, uint16_t> || std::is_same_v<PackedIndex, uint32_t>);
	constexpr neo::types::ByteFormats kPackedIndexFormat = std::is_same_v<PackedIndex, uint16_t>
		? neo::types::ByteFormats::UnsignedShort
		: neo::types::ByteFormats::UnsignedInt;
	// Per mesh, not in total, because the base vertex is added after the index is read
	constexpr std::size_t kMaxVerticesPerMesh = static_cast<std::size_t>(std::numeric_limits<PackedIndex>::max()) + 1;

	// Where one mesh lives inside the packed geometry, and its metadata
	struct MeshRange {
		uint32_t mIndexCount = 0;
		uint32_t mFirstIndex = 0; // In indices, not bytes
		int32_t mBaseVertex = 0;  // In vertices, not floats or bytes
		uint32_t mPadding = 0;    // std430 aligns vec4 to 16 bytes
		glm::vec4 mBounds{ 0.f }; // Bounding sphere in the mesh's local space. xyz: center, w: radius
	};
	static_assert(sizeof(MeshRange) == 32, "Must match MeshRange in buildCommands.compute");

	// What the passes need to draw from a MeshTable
	struct GPUMeshHandles {
		neo::MeshHandle mMeshHandle; // Every mesh, packed into one
		neo::ShaderBufferHandle mMeshRangesHandle; // MeshRange per mesh, indexed by ObjectData::mMeshIndex
	};

	// Every mesh the GPU driven path can draw. Owns the packed geometry, on the CPU and the GPU, and each mesh's index
	// Knows nothing about entities or materials
	//
	// add and find can be called from any thread, because scenes load on several. upload and discard are main thread only
	//
	// DEFERRED - engine port: MeshManager could own this, and hand out the index on load
	class MeshTable {
	public:
		// Packs the mesh, unless it's already in here. Copies the vertices, so the caller can free them afterwards
		// bounds is a local space sphere. xyz: center, w: radius
		void add(const neo::MeshHandle& mesh, const neo::MeshLoadDetails& details, const glm::vec4& bounds);

		// Index of the mesh's MeshRange, which is ObjectData::mMeshIndex
		[[nodiscard]] std::optional<uint32_t> find(const neo::MeshHandle& mesh) const;

		// Sends everything added so far to the GPU
		// DEFERRED - streaming: meshes added after this aren't drawn until the next discard and upload. asyncLoad returns
		// an existing resource as is, so growing in place needs either a new name or an append on neo::Mesh
		const GPUMeshHandles& upload(const neo::ResourceManagers& resourceManagers);

		// Drops the GPU copy only. The vertices can't be fetched again, so the CPU copy stays for the next upload
		void discard(const neo::ResourceManagers& resourceManagers);

	private:
		// Every mesh back to back. One array per attribute, same as neo::Mesh
		struct PackedGeometry {
			std::vector<float> mPositions; // 3 per vertex
			std::vector<float> mNormals;   // 3 per vertex
			std::vector<float> mUVs;       // 2 per vertex
			std::vector<PackedIndex> mIndices;
		};

		// Leaves mBounds for the caller
		MeshRange _append(const neo::MeshLoadDetails& mesh);

		mutable std::mutex mMutex; // Guards everything but mHandles
		// TODO - this shouldn't be held.. it's only needed for the next full upload. Or, if we have a reactive system, it's not needed at all?
		PackedGeometry mGeometry;
		std::vector<MeshRange> mRanges;
		// TODO - this probably shouldn't rely on MeshHandle - this is assuming the mesh was uploaded independently to the mesh manager
		std::unordered_map<neo::MeshHandle, uint32_t> mIndices; // Index into mRanges

		GPUMeshHandles mHandles;
	};
}
