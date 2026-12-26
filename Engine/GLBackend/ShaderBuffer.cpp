#include "GLBackend/pch.hpp"
#include "ShaderBuffer.hpp"

#include "GLBackend/GLHelper.hpp"

#include "GL/glew.h"
#include "Util/Assert.hpp"
#include "Util/Profiler.hpp"
#include "HAL/GpuScope.hpp"

namespace neo {

	ShaderBuffer::ShaderBuffer(uint32_t byteSize, const uint8_t* data, const std::optional<std::string>& debugName)
		: mByteSize(byteSize)
	{
		glGenBuffers(1, reinterpret_cast<GLuint*>(&mBufferID));
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, mBufferID);

		if (debugName.has_value() && !debugName.value().empty()) {
			glObjectLabel(GL_BUFFER, mBufferID, -1, debugName.value().c_str());
		}
		glBufferData(GL_SHADER_STORAGE_BUFFER, mByteSize, data, GL_DYNAMIC_DRAW);
		if (data == nullptr) {
			// glBufferData leaves the storage undefined without data. A null clear value fills with zeroes, and R8 works for any size
			glClearBufferData(GL_SHADER_STORAGE_BUFFER, GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
		}

		glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
	}

	void ShaderBuffer::update(uint32_t byteSize, const uint8_t* data, uint32_t offset) {
		NEO_ASSERT(offset + byteSize <= mByteSize, "Shader buffer update out of bounds");
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, mBufferID);
		if (byteSize) {
			TRACY_GPUN("glBufferSubData");
			glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, byteSize, data);
		}
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
	}

	void ShaderBuffer::_clear(uint32_t byteSize, uint32_t offset, types::InternalFormats internalFormat, types::ByteFormats format, const uint8_t* clearValue) {
		TRACY_GPUN("glClearBufferSubData");
		GLenum baseFormat = GL_RED;

		switch (format) {
		case types::ByteFormats::Float:
			baseFormat = GL_RED;
			break;
		case types::ByteFormats::Int:
		case types::ByteFormats::UnsignedInt:
			baseFormat = GL_RED_INTEGER;
			break;
		default:
			NEO_FAIL("Unsupported byte format");
			break;
		}

		glBindBuffer(GL_SHADER_STORAGE_BUFFER, mBufferID);
		glClearBufferSubData(
			GL_SHADER_STORAGE_BUFFER,
			GLHelper::getGLInternalFormat(internalFormat),
			offset,
			byteSize,
			baseFormat,
			GLHelper::getGLByteFormat(format),
			clearValue
		);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
	}

	void ShaderBuffer::destroy() {
		if (mBufferID) {
			glDeleteBuffers(1, reinterpret_cast<GLuint*>(&mBufferID));
			mBufferID = 0;
			mByteSize = 0;
		}
	}
}
