#include "GPUDrawCommands.hpp"
#include "DrawCommand.hpp"

using namespace neo;

namespace GPUDriven {

	GPUDrawCommands createGPUDrawCommands(const ResourceManagers& resourceManagers, uint32_t maxCommands) {
		GPUDrawCommands handles;
		handles.mMaxCommands = maxCommands;

		// Filled by buildCommands every frame. Zeroes until then, which draw nothing
		const std::vector<DrawCommand> emptyCommands(maxCommands);
		handles.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Commands"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyCommands.size() * sizeof(DrawCommand)),
			reinterpret_cast<const uint8_t*>(emptyCommands.data())
		});
		const uint32_t emptyCount = 0;
		handles.mDrawCount = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Count"), ShaderBufferLoadDetails{
			sizeof(emptyCount),
			reinterpret_cast<const uint8_t*>(&emptyCount)
		});
		return handles;
	}

	void discardGPUDrawCommands(const ResourceManagers& resourceManagers, const GPUDrawCommands& drawCommands) {
		resourceManagers.mShaderBufferManager.discard(drawCommands.mCommands);
		resourceManagers.mShaderBufferManager.discard(drawCommands.mDrawCount);
	}
}
