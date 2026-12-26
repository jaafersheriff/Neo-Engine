#pragma once

#include "GPUScene.hpp"

#include "ECS/Component/Component.hpp"

namespace GPUDriven {

	// Carries GPUScene's handles to the render thread. Not where they are owned
	// The ECS is cloned per render job, so each job sees its own frame's handles
	START_COMPONENT(GPUSceneComponent);
		GPUSceneHandles mHandles;
	END_COMPONENT();
}
