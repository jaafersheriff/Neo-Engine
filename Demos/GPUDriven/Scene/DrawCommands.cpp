#include "DrawCommands.hpp"
#include "DrawCommand.hpp"

#include "Util/HashedString.hpp"

#include <vector>

using namespace neo;

namespace GPUDriven {

	const GPUDrawCommands& DrawCommands::allocate(const ResourceManagers& resourceManagers, uint32_t maxCommands) {
		mHandles.mMaxCommands = maxCommands;

		// Filled by buildCommands every frame. Zeroes until then, which draw nothing
		const std::vector<DrawCommand> emptyCommands(maxCommands);
		mHandles.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Commands"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyCommands.size() * sizeof(DrawCommand)),
			reinterpret_cast<const uint8_t*>(emptyCommands.data())
		});
		const uint32_t emptyCount = 0;
		mHandles.mDrawCount = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Count"), ShaderBufferLoadDetails{
			sizeof(emptyCount),
			reinterpret_cast<const uint8_t*>(&emptyCount)
		});
		return mHandles;
	}

	void DrawCommands::discard(const ResourceManagers& resourceManagers) {
		resourceManagers.mShaderBufferManager.discard(mHandles.mCommands);
		resourceManagers.mShaderBufferManager.discard(mHandles.mDrawCount);
		mHandles = {};
	}
}
