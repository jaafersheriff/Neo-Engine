#pragma once

#include "ECS/Component/Component.hpp"
#include "Renderer/RenderingSystems/BloomRenderer.hpp"

#include <glm/glm.hpp>

namespace GPUDriven {

	START_COMPONENT(GPUDrivenParamsComponent);
		bool mGPUDriven = false; // Off: the ECS pipeline draws the objects
		bool mFreezeCulling = false; // Keep culling with mFrozenCullPV while the real camera moves
		glm::mat4 mFrozenCullPV{ 1.f };

		bool mDoBloom = true;
		BloomParameters mBloomParams; 
	END_COMPONENT();
}
