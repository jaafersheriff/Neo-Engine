#pragma once

#include "ECS/Component/Component.hpp"

namespace neo {
	// Draws with no face culling. Renderers given this in CompTs draw both faces of every entity
	START_COMPONENT(DoubleSidedComponent);
	END_COMPONENT();
}