#pragma once

#include "DrawCommands.hpp"

#include "GPUDriven/Scene/ObjectTable.hpp"
#include "GPUDriven/Assets/MeshTable.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

#include <glm/glm.hpp>

namespace GPUDriven {

	// Culls the objects for one view, and fills that view's command buffer on the GPU. Each object that cullPV can see gets
	// one command, in the range of the object's pass
	// The handles are only good for this frame. viewName keeps the buffers of each view apart, and the buffers of a view
	// that stops building commands are evicted after a few frames
	// Must come after scatterObjects and before drawObjects
	[[nodiscard]] GPUDrawCommandHandles buildCommands(neo::RenderPasses& renderPasses, const neo::ResourceManagers& resourceManagers, const GPUMeshHandles& meshes, const GPUObjectsHandles& objects, const glm::mat4& cullPV, const char* viewName);
}
