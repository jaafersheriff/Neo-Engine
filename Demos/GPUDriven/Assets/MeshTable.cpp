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

	const GPUMeshes& MeshTable::upload(const ResourceManagers& resourceManagers) {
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
		details.mElementBuffer = {
			static_cast<uint32_t>(mGeometry.mIndices.size()),
			kPackedIndexFormat,
			static_cast<uint32_t>(mGeometry.mIndices.size() * sizeof(PackedIndex)),
			reinterpret_cast<const uint8_t*>(mGeometry.mIndices.data())
		};

		mHandles.mMesh = resourceManagers.mMeshManager.asyncLoad(HashedString("Shared Geometry"), details);
		mHandles.mMeshRanges = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Mesh Ranges"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mRanges.size() * sizeof(MeshRange)),
			reinterpret_cast<const uint8_t*>(mRanges.data())
		});
		return mHandles;
	}

	void MeshTable::discard(const ResourceManagers& resourceManagers) {
		// Both go together. Ranges that are newer than the geometry would point past the end of it
		resourceManagers.mMeshManager.discard(mHandles.mMesh);
		resourceManagers.mShaderBufferManager.discard(mHandles.mMeshRanges);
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

		copyFloatBuffer(types::mesh::VertexType::Position, mGeometry.mPositions, 3);
		copyFloatBuffer(types::mesh::VertexType::Normal, mGeometry.mNormals, 3);
		copyFloatBuffer(types::mesh::VertexType::Texture0, mGeometry.mUVs, 2);

		if (mesh.mElementBuffer->mFormat == types::ByteFormats::UnsignedInt) {
			// Need to downcast each element :(
			for (uint32_t i = 0; i < mesh.mElementBuffer->mCount; i++) {
				mGeometry.mIndices.push_back(static_cast<PackedIndex>(reinterpret_cast<const uint32_t*>(mesh.mElementBuffer->mData)[i]));
			}
		}
		else if (mesh.mElementBuffer->mFormat == kPackedIndexFormat) {
			const size_t oldSize = mGeometry.mIndices.size();
			mGeometry.mIndices.resize(mGeometry.mIndices.size() + mesh.mElementBuffer->mByteSize / sizeof(PackedIndex));
			std::memcpy(
				mGeometry.mIndices.data() + oldSize,
				mesh.mElementBuffer->mData,
				mesh.mElementBuffer->mByteSize);
		}
		else {
			NEO_FAIL("Mesh has unsupported index format");
		}

		return range;
	}
}
