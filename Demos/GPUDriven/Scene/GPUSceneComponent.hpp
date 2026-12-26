#pragma once

#include "GPUScene.hpp"

#include "ECS/Component/Component.hpp"

namespace GPUDriven {

	// Carries the handles to the render thread. Not where they are owned
	// The main thread can change the scene while the last frame is still rendering, and the ECS is cloned for every
	// render job, so each job sees the handles that match its frame
	//
	// Only Demo::render should read this. Passes take the plain structs, so they don't care where the handles came from
	// DEFERRED - engine port: if the tables end up outside the ECS, only this component and its reader have to change
	START_COMPONENT(GPUSceneComponent);
		GPUSceneHandles mHandles;
	END_COMPONENT();
}
