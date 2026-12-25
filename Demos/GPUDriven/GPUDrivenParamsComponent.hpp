#pragma once

#include "ECS/Component/Component.hpp"

namespace GPUDriven {

	START_COMPONENT(GPUDrivenParamsComponent);
		bool mPreviewSharedGeometry = false;
		bool mDrawObjects = false;
	END_COMPONENT();
}
