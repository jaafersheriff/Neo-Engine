#pragma once

#include "ResourceManagerInterface.hpp"

#include "GLBackend/ShaderBuffer.hpp"
#include "GLBackend/ShaderBarrier.hpp"

namespace neo {
	class ResourceManagers;

	struct ShaderBufferLoadDetails {
		uint32_t mByteSize = 0; // Can't be 0, GL can't bind an empty buffer
		const uint8_t* mData = nullptr; // Optional, zeroes without it
		bool mEvictable = true; // False for buffers their owner discards. Otherwise a few frames without a resolve evict it
	};
	using ShaderBufferHandle = ResourceHandle<ShaderBuffer>;

	class ShaderBufferManager final : public ResourceManagerInterface<ShaderBufferManager, ShaderBuffer, ShaderBufferLoadDetails, 4> {
		friend ResourceManagerInterface;
	public:

		ShaderBufferManager();
		~ShaderBufferManager();

		void imguiEditor();

	protected:
		[[nodiscard]] ShaderBufferHandle _asyncLoadImpl(ShaderBufferHandle id, ShaderBufferLoadDetails details, const std::optional<std::string>& debugName) const;
		void _destroyImpl(CachedResource<ShaderBuffer>& buffer);
		void _initImpl();
		void _tickImpl();
	};
}
