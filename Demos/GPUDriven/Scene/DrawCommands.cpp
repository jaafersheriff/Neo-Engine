#include "DrawCommands.hpp"
#include "DrawCommand.hpp"

#include "Util/HashedString.hpp"

#include <vector>

using namespace neo;

namespace GPUDriven {

	const GPUDrawCommandHandles& DrawCommands::allocate(const ResourceManagers& resourceManagers, const PassTypes::PerPass<uint32_t>& objectsPerPass) {
		// The ranges sit back to back
		uint32_t maxCommands = 0;
		for (uint32_t i = 0; i < PassTypes::kCount; i++) {
			mHandles.mRanges[i] = CommandRange{ maxCommands, objectsPerPass[i] };
			maxCommands += objectsPerPass[i];
		}

		// Filled by buildCommands every frame. Zeroes until then, which draw nothing
		const std::vector<DrawCommand> emptyCommands(maxCommands);
		mHandles.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Commands"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyCommands.size() * sizeof(DrawCommand)),
			reinterpret_cast<const uint8_t*>(emptyCommands.data())
		});
		const PassTypes::PerPass<uint32_t> emptyCounts = {};
		mHandles.mDrawCounts = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Counts"), ShaderBufferLoadDetails{
			sizeof(emptyCounts),
			reinterpret_cast<const uint8_t*>(emptyCounts.data())
		});
		return mHandles;
	}

	void DrawCommands::discard(const ResourceManagers& resourceManagers) {
		resourceManagers.mShaderBufferManager.discard(mHandles.mCommands);
		resourceManagers.mShaderBufferManager.discard(mHandles.mDrawCounts);
		mHandles = {};
	}
}
