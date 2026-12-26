#pragma once

#include "DrawCommands.hpp"

#include "GLBackend/Mesh.hpp"
#include "GLBackend/ShaderBuffer.hpp"

#include <cstdint>

namespace GPUDriven {

	// Issues every command that buildCommands wrote to one range, with whatever shader is bound. Render thread only
	// countIndex picks the count in counts that belongs to the range
	// TODO - move to Mesh as Mesh::drawIndirect, next to Mesh::draw. mesh becomes this, and the raw GL and command barrier go with it
	void multiDraw(const neo::Mesh& mesh, const neo::ShaderBuffer& commands, const neo::ShaderBuffer& counts, const CommandRange& range, uint32_t countIndex);
}
