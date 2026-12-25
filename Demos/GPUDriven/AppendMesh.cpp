// TODO - this file should be PackedGeometry.cpp
#include "PackedGeometry.hpp"

#include "Util/Assert.hpp"

using namespace neo;

namespace GPUDriven {
	MeshRange appendMesh(PackedGeometry& geometry, const MeshLoadDetails& mesh) {
		NEO_ASSERT(mesh.mPrimtive == types::mesh::Primitive::Triangles, "Mesh is not triangles");
		NEO_ASSERT(mesh.mElementBuffer.has_value(), "Mesh has no element buffer");

		MeshRange range;
		range.mFirstIndex = static_cast<uint32_t>(geometry.mIndices.size());
		range.mIndexCount = mesh.mElementBuffer->mCount;
		range.mBaseVertex = static_cast<uint32_t>(geometry.mPositions.size() / 3);

		NEO_ASSERT(mesh.mVertexBuffers.find(types::mesh::VertexType::Position) != mesh.mVertexBuffers.end(), "Mesh has no position buffer");
		const std::size_t vertCount = mesh.mVertexBuffers.at(types::mesh::VertexType::Position).mCount / 3;
		NEO_ASSERT(vertCount > 0, "Mesh has no vertices");
		NEO_ASSERT(vertCount <= kMaxVerticesPerMesh, "Mesh has too many vertices for PackedIndex");

		auto copyFloatBuffer = [&](types::mesh::VertexType vertexType, std::vector<float>& target, uint32_t expectedComponents) {
			auto buffer = mesh.mVertexBuffers.find(vertexType);
			if (buffer != mesh.mVertexBuffers.end()) {
				NEO_ASSERT(buffer->second.mFormat == types::ByteFormats::Float, "Mesh has unsupported vertex buffer format");
				NEO_ASSERT(buffer->second.mComponents == expectedComponents, "Mesh has incorrect number of components for vertex buffer");
			}
			const uint32_t byteSize = buffer != mesh.mVertexBuffers.end()
				? buffer->second.mByteSize
				: static_cast<uint32_t>(vertCount * expectedComponents * sizeof(float));

			const size_t oldTargetSize = target.size();
			target.resize(target.size() + byteSize / sizeof(float));
			if (buffer != mesh.mVertexBuffers.end()) {
				std::memcpy(
					target.data() + oldTargetSize,
					buffer->second.mData,
					byteSize
				);
			}
			};

		copyFloatBuffer(types::mesh::VertexType::Position, geometry.mPositions, 3);
		copyFloatBuffer(types::mesh::VertexType::Normal, geometry.mNormals, 3);
		copyFloatBuffer(types::mesh::VertexType::Texture0, geometry.mUVs, 2);

		if (mesh.mElementBuffer->mFormat == types::ByteFormats::UnsignedInt) {
			// Need to downcast each element :( 
			for (uint32_t i = 0; i < mesh.mElementBuffer->mCount; i++) {
				geometry.mIndices.push_back(static_cast<PackedIndex>(reinterpret_cast<const uint32_t*>(mesh.mElementBuffer->mData)[i]));
			}
		}
		else if (mesh.mElementBuffer->mFormat == kPackedIndexFormat) {
			const size_t oldSize = geometry.mIndices.size();
			geometry.mIndices.resize(geometry.mIndices.size() + mesh.mElementBuffer->mByteSize / sizeof(PackedIndex));
			std::memcpy(
				geometry.mIndices.data() + oldSize,
				mesh.mElementBuffer->mData,
				mesh.mElementBuffer->mByteSize);
		}
		else {
			NEO_FAIL("Mesh has unsupported index format");
		}

		return range;
	}
}
