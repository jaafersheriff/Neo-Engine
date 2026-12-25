#include "GPUDrawCommands.hpp"
#include "DrawCommand.hpp"
#include "LoadBuffer.hpp"

using namespace neo;

namespace GPUDriven {

	GPUDrawCommandsComponent createGPUDrawCommands(const ResourceManagers& resourceManagers, uint32_t maxCommands) {
		GPUDrawCommandsComponent component;
		component.mMaxCommands = maxCommands;

		// Filled by buildCommands every frame. Zeroes until then, which draw nothing
		component.mCommands = loadBuffer(resourceManagers, "Draw Commands", std::vector<DrawCommand>(maxCommands));
		component.mDrawCount = loadBuffer(resourceManagers, "Draw Count", std::vector<uint32_t>(1));
		return component;
	}

	void discardGPUDrawCommands(const ResourceManagers& resourceManagers, const GPUDrawCommandsComponent& drawCommands) {
		resourceManagers.mShaderBufferManager.discard(drawCommands.mCommands);
		resourceManagers.mShaderBufferManager.discard(drawCommands.mDrawCount);
	}
}
