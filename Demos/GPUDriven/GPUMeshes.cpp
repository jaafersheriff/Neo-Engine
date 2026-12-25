#include "GPUMeshes.hpp"
#include "LoadBuffer.hpp"
#include "PackedGeometry.hpp"

#include "Util/HashedString.hpp"
#include "Util/Log/Log.hpp"

using namespace neo;

namespace GPUDriven {

	GPUMeshesComponent createGPUMeshes(const ResourceManagers& resourceManagers, const std::vector<std::unique_ptr<MeshLoadDetails>>& meshes) {
		GPUMeshesComponent component;

		std::vector<MeshRange> meshRanges;
		PackedGeometry geometry;
		for (const auto& mesh : meshes) {
			MeshRange range = appendMesh(geometry, *mesh);
			range.mBounds = computeBounds(geometry, range); // TODO - replace with gltf's node min/max when using real content
			meshRanges.push_back(range);
		}

		if (geometry.mIndices.empty()) {
			NEO_LOG_W("No geometry was packed");
			return component;
		}

		auto floatBuffer = [](const std::vector<float>& data, uint32_t components) {
			return MeshLoadDetails::VertexBuffer{
				components,
				0,
				types::ByteFormats::Float,
				false,
				static_cast<uint32_t>(data.size()),
				0,
				static_cast<uint32_t>(data.size() * sizeof(float)),
				reinterpret_cast<const uint8_t*>(data.data())
			};
		};

		MeshLoadDetails details;
		details.mPrimtive = types::mesh::Primitive::Triangles;
		details.mVertexBuffers[types::mesh::VertexType::Position] = floatBuffer(geometry.mPositions, 3);
		details.mVertexBuffers[types::mesh::VertexType::Normal] = floatBuffer(geometry.mNormals, 3);
		details.mVertexBuffers[types::mesh::VertexType::Texture0] = floatBuffer(geometry.mUVs, 2);
		details.mElementBuffer = {
			static_cast<uint32_t>(geometry.mIndices.size()),
			kPackedIndexFormat,
			static_cast<uint32_t>(geometry.mIndices.size() * sizeof(PackedIndex)),
			reinterpret_cast<const uint8_t*>(geometry.mIndices.data())
		};

		component.mMesh = resourceManagers.mMeshManager.asyncLoad(HashedString("Shared Geometry"), details);
		component.mMeshRanges = loadBuffer(resourceManagers, "Mesh Ranges", meshRanges);
		return component;
	}

	void discardGPUMeshes(const ResourceManagers& resourceManagers, const GPUMeshesComponent& meshes) {
		// The mesh itself stays loaded. Unlike shader buffers, meshes aren't evicted, and this one never goes stale
		resourceManagers.mShaderBufferManager.discard(meshes.mMeshRanges);
	}
}
