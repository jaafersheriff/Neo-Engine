#include "MeshTable.hpp"

#include "Util/Assert.hpp"
#include "Util/HashedString.hpp"
#include "Util/Log/Log.hpp"

#include <cstring>

using namespace neo;

namespace GPUDriven {

	void MeshTable::add(const MeshHandle& mesh, const MeshLoadDetails& details, const glm::vec4& bounds) {
		std::lock_guard<std::mutex> lock(mMutex);
		if (!mIndices.emplace(mesh, static_cast<uint32_t>(mRanges.size())).second) {
			return;
		}

		MeshRange range = _append(details);
		range.mBounds = bounds;
		mRanges.push_back(range);
	}

	std::optional<uint32_t> MeshTable::find(const MeshHandle& mesh) const {
		std::lock_guard<std::mutex> lock(mMutex);
		const auto it = mIndices.find(mesh);
		return it != mIndices.end() ? std::make_optional(it->second) : std::nullopt;
	}

	const GPUMeshHandles& MeshTable::upload(const ResourceManagers& resourceManagers) {
		std::lock_guard<std::mutex> lock(mMutex);

		if (mGeometry.mIndices.empty()) {
			NEO_LOG_W("No geometry was packed");
			return mHandles;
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
		details.mVertexBuffers[types::mesh::VertexType::Position] = floatBuffer(mGeometry.mPositions, 3);
		details.mVertexBuffers[types::mesh::VertexType::Normal] = floatBuffer(mGeometry.mNormals, 3);
		details.mVertexBuffers[types::mesh::VertexType::Texture0] = floatBuffer(mGeometry.mUVs, 2);
		details.mVertexBuffers[types::mesh::VertexType::Tangent] = floatBuffer(mGeometry.mTangents, 4);
		details.mElementBuffer = {
			static_cast<uint32_t>(mGeometry.mIndices.size()),
			kPackedIndexFormat,
			static_cast<uint32_t>(mGeometry.mIndices.size() * sizeof(PackedIndex)),
			reinterpret_cast<const uint8_t*>(mGeometry.mIndices.data())
		};

		mHandles.mMeshHandle = resourceManagers.mMeshManager.asyncLoad(HashedString("Shared Geometry"), details);
		mHandles.mMeshRangesHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Mesh Ranges"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mRanges.size() * sizeof(MeshRange)),
			reinterpret_cast<const uint8_t*>(mRanges.data()),
			false
		});
		return mHandles;
	}

	void MeshTable::discard(const ResourceManagers& resourceManagers) {
		// Both go together. Ranges that are newer than the geometry would point past the end of it
		resourceManagers.mMeshManager.discard(mHandles.mMeshHandle);
		resourceManagers.mShaderBufferManager.discard(mHandles.mMeshRangesHandle);
		mHandles = {};
	}

	MeshRange MeshTable::_append(const MeshLoadDetails& mesh) {
		NEO_ASSERT(mesh.mPrimtive == types::mesh::Primitive::Triangles, "Mesh is not triangles");
		NEO_ASSERT(mesh.mElementBuffer.has_value(), "Mesh has no element buffer");

		MeshRange range;
		range.mFirstIndex = static_cast<uint32_t>(mGeometry.mIndices.size());
		range.mIndexCount = mesh.mElementBuffer->mCount;
		range.mBaseVertex = static_cast<int32_t>(mGeometry.mPositions.size() / 3);

		NEO_ASSERT(mesh.mVertexBuffers.find(types::mesh::VertexType::Position) != mesh.mVertexBuffers.end(), "Mesh has no position buffer");
		const std::size_t vertCount = mesh.mVertexBuffers.at(types::mesh::VertexType::Position).mCount / 3;
		NEO_ASSERT(vertCount > 0, "Mesh has no vertices");
		NEO_ASSERT(vertCount <= kMaxVerticesPerMesh, "Mesh has too many vertices for PackedIndex");

		auto copyFloatBuffer = [&](types::mesh::VertexType vertexType, std::vector<float>& target, uint32_t expectedComponents) {
			// Attributes the mesh doesn't have stay zero, so every array keeps the same vertex count
			const size_t oldTargetSize = target.size();
			target.resize(oldTargetSize + vertCount * expectedComponents);

			const auto it = mesh.mVertexBuffers.find(vertexType);
			if (it == mesh.mVertexBuffers.end()) {
				return;
			}
			const MeshLoadDetails::VertexBuffer& buffer = it->second;
			NEO_ASSERT(buffer.mFormat == types::ByteFormats::Float, "Mesh has unsupported vertex buffer format");
			NEO_ASSERT(buffer.mComponents == expectedComponents, "Mesh has incorrect number of components for vertex buffer");
			NEO_ASSERT(buffer.mCount == vertCount * expectedComponents, "Mesh has a different number of vertices per vertex buffer");

			// Attributes can be interleaved, so step over whatever sits between two vertices. A stride of 0 means tightly packed
			const size_t vertexSize = expectedComponents * sizeof(float);
			const size_t stride = buffer.mStride ? buffer.mStride : vertexSize;
			for (size_t i = 0; i < vertCount; i++) {
				std::memcpy(
					target.data() + oldTargetSize + i * expectedComponents,
					buffer.mData + buffer.mOffset + i * stride,
					vertexSize
				);
			}
		};

		copyFloatBuffer(types::mesh::VertexType::Position, mGeometry.mPositions, 3);
		copyFloatBuffer(types::mesh::VertexType::Normal, mGeometry.mNormals, 3);
		copyFloatBuffer(types::mesh::VertexType::Texture0, mGeometry.mUVs, 2);
		copyFloatBuffer(types::mesh::VertexType::Tangent, mGeometry.mTangents, 4);

		// Meshes come with either index size, and the packed geometry only has one
		auto copyIndices = [&](const auto* source) {
			const size_t oldSize = mGeometry.mIndices.size();
			mGeometry.mIndices.resize(oldSize + mesh.mElementBuffer->mCount);
			for (size_t i = 0; i < mesh.mElementBuffer->mCount; i++) {
				mGeometry.mIndices[oldSize + i] = static_cast<PackedIndex>(source[i]);
			}
		};
		switch (mesh.mElementBuffer->mFormat) {
		case types::ByteFormats::UnsignedShort:
			copyIndices(reinterpret_cast<const uint16_t*>(mesh.mElementBuffer->mData));
			break;
		case types::ByteFormats::UnsignedInt:
			copyIndices(reinterpret_cast<const uint32_t*>(mesh.mElementBuffer->mData));
			break;
		default:
			NEO_FAIL("Mesh has unsupported index format");
			break;
		}

		return range;
	}
}
