#pragma once

#include "ECS/Component/Component.hpp"

namespace GPUDriven {

	START_COMPONENT(GPUDrivenParamsComponent);
		bool mGPUDriven = false; // Off: the ECS pipeline draws the objects
	END_COMPONENT();
}
