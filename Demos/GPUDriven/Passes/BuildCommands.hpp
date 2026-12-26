#pragma once

#include "GPUDriven/Scene/DrawCommands.hpp"
#include "GPUDriven/Scene/ObjectTable.hpp"
#include "GPUDriven/Assets/MeshTable.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

#include <glm/glm.hpp>

namespace GPUDriven {

	// Fills the command buffer on the GPU, with one command per object that cullPV can see. Each goes in the range of
	// the object's pass
	// Must come after scatterObjects and before drawObjects
	// TODO - this could return the command buffer..?
	void buildCommands(neo::RenderPasses& renderPasses, const GPUMeshHandles& meshes, const GPUObjectsHandles& objects, const GPUDrawCommandHandles& drawCommands, const glm::mat4& cullPV);
}
