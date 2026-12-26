#pragma once

#include "ResourceManagerInterface.hpp"
#include "GLBackend/Mesh.hpp"

namespace neo {
	class ResourceManagers;

	struct MeshLoadDetails {
		types::mesh::Primitive mPrimtive;

		struct VertexBuffer {
			uint32_t mComponents; 
			uint32_t mStride; 
			types::ByteFormats mFormat; 
			bool mNormalized; 
			// In components, not vertices: a vec3 counts as 3. Mesh::draw divides this by mComponents to get the vertex count,
			// but only for meshes without an element buffer
			uint32_t mCount; 
			uint32_t mOffset; 
			uint32_t mByteSize; 
			const uint8_t* mData = nullptr;
		};
		struct ElementBuffer {
			uint32_t mCount; // In indices
			types::ByteFormats mFormat;
			uint32_t mByteSize;
			const uint8_t* mData = nullptr;
		};
		std::unordered_map<types::mesh::VertexType, VertexBuffer> mVertexBuffers;
		std::optional<ElementBuffer> mElementBuffer;
	};
	using MeshHandle = ResourceHandle<Mesh>;

	class MeshManager final : public ResourceManagerInterface<MeshManager, Mesh, MeshLoadDetails> {
		friend ResourceManagerInterface;
	public:

		MeshManager();
		~MeshManager();

		void imguiEditor();

	protected:
		[[nodiscard]] MeshHandle _asyncLoadImpl(MeshHandle id, MeshLoadDetails meshDetails, const std::optional<std::string>& debugName) const;
		void _destroyImpl(CachedResource<Mesh>& mesh);
		void _initImpl();
		void _tickImpl();

	};
}