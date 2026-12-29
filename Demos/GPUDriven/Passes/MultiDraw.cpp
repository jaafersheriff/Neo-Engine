#include "MultiDraw.hpp"

#include "GLBackend/GLDevice.hpp"

// TEMPORARY - raw GL until this moves to Mesh
#include <GL/glew.h>

using namespace neo;

namespace GPUDriven {

	void multiDraw(const Mesh& mesh, const ShaderBuffer& commands, const ShaderBuffer& counts, const CommandRange& range, uint32_t countIndex) {
		glBindVertexArray(mesh.mVAOID);

		// TEMPORARY - raw GL, because neo::ShaderBarrier has no command barrier type yet
		// ShaderBarrier shouldn't even be extended with command barrier. It belongs in Mesh::drawIndirect
		glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

		glBindBuffer(GL_DRAW_INDIRECT_BUFFER, commands.mBufferID);
		glBindBuffer(GL_PARAMETER_BUFFER, counts.mBufferID);
		glMultiDrawElementsIndirectCount(
			GL_TRIANGLES,
			mesh.getIBO().format, // Index type
			reinterpret_cast<const void*>(static_cast<uintptr_t>(range.mStartIndex * sizeof(DrawCommand))), // indirect: byte offset into commands of the first command to read
			static_cast<GLintptr>(countIndex * sizeof(uint32_t)), // drawcount: byte offset into counts of the number of draws, not the number itself
			static_cast<GLsizei>(range.mCapacity), // maxdrawcount: the most draws to issue, whatever counts says
			sizeof(DrawCommand) // stride: bytes from one command to the next
		);
		glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
		glBindBuffer(GL_PARAMETER_BUFFER, 0);

		// Mesh::draw normally counts these. Triangles are left out, because only the GPU knows what it drew
		GLDevice::stats().mNumDraws++;
		// TODO - could we estimate GLDevice::stats().mNumPrimitives += ?
	}
}
