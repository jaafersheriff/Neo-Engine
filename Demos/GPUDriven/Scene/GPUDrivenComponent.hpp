#pragma once

#include "ECS/Component/Component.hpp"

namespace GPUDriven {

	// Marks an entity for the GPU driven path, the same way neo::ForwardPBRRenderComponent marks one for neo::drawForwardPBR
	// extractObjects only uploads entities that have it. Which bucket they draw in still comes from the DrawLayout
	START_COMPONENT(GPUDrivenComponent);
	END_COMPONENT();
}
