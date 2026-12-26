#pragma once

#include "DrawCommands.hpp"

#include "GLBackend/Mesh.hpp"
#include "GLBackend/ShaderBuffer.hpp"

#include <cstdint>

namespace GPUDriven {

	// Draws one range's commands with the bound shader. countIndex picks the range's count in counts
	// TODO - move to Mesh as Mesh::drawIndirect, next to Mesh::draw. mesh becomes this, and the raw GL and command barrier go with it
	void multiDraw(const neo::Mesh& mesh, const neo::ShaderBuffer& commands, const neo::ShaderBuffer& counts, const CommandRange& range, uint32_t countIndex);
}
