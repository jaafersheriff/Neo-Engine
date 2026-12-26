#pragma once

#include "ECS/Component/Component.hpp"

namespace neo {
	// Draws with the renderer's standard face culling, the same as having neither SingleSidedComponent nor DoubleSidedComponent
	START_COMPONENT(SingleSidedComponent);
	END_COMPONENT();
}