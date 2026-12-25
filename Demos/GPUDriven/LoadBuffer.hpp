#pragma once

#include "ResourceManager/ResourceManagers.hpp"

#include <cstdint>
#include <vector>

namespace GPUDriven {

	// Queues a shader buffer holding a copy of the data, which can't be empty
	template<typename T>
	[[nodiscard]] neo::ShaderBufferHandle loadBuffer(const neo::ResourceManagers& resourceManagers, const char* name, const std::vector<T>& data) {
		neo::ShaderBufferLoadDetails details;
		details.mByteSize = static_cast<uint32_t>(data.size() * sizeof(T));
		details.mData = reinterpret_cast<const uint8_t*>(data.data());
		return resourceManagers.mShaderBufferManager.asyncLoad(neo::HashedString(name), details);
	}
}
