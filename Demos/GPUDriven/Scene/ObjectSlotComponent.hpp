#pragma once

#include "ECS/Component/Component.hpp"

#include <cstdint>

namespace GPUDriven {

	// Where this entity's ObjectData lives in GPUObjectsHandles::mObjectsHandle
	// Attached to every object, moving or not, for as long as the GPU scene exists
	START_COMPONENT(ObjectSlotComponent);
		ObjectSlotComponent(uint32_t slot)
			: mSlot(slot)
		{}
		uint32_t mSlot;
	END_COMPONENT();
}
