#pragma once

#include "DrawCommands.hpp"

#include "GPUDriven/Scene/ObjectTable.hpp"
#include "GPUDriven/Assets/MeshTable.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

#include <glm/glm.hpp>

namespace GPUDriven {

	// Culls the objects against cullPV and writes one view's commands. viewName keeps each view's buffers apart
	// The handles are only good for this frame. Must come after scatterObjects and before drawObjects
	[[nodiscard]] GPUDrawCommandHandles buildCommands(neo::RenderPasses& renderPasses, const neo::ResourceManagers& resourceManagers, const GPUMeshHandles& meshes, const GPUObjectsHandles& objects, const glm::mat4& cullPV, const char* viewName);
}
