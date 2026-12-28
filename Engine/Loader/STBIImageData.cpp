#include "STBIImageData.hpp"

#include "Util/Assert.hpp"

#include <climits>

#pragma warning(push)
#include <stb_image.h>
#pragma warning(pop)

namespace neo {
	namespace {
		int _desiredChannels(types::texture::BaseFormats baseFormat) {
			return baseFormat == types::texture::BaseFormats::RGBA ? STBI_rgb_alpha : STBI_rgb;
		}
	}

	STBImageData::STBImageData(const char* _filePath, types::texture::BaseFormats baseFormat, types::ByteFormats byteFormat, bool flip) {
		mFilePath = _filePath;
		mByteFormat = byteFormat;
		stbi_set_flip_vertically_on_load_thread(flip);
		int _components;
		if (byteFormat == types::ByteFormats::UnsignedByte) {
			mData = stbi_load(mFilePath.c_str(), &mWidth, &mHeight, &_components, _desiredChannels(baseFormat));
		}
		else if (byteFormat == types::ByteFormats::UnsignedShort) {
			mData = reinterpret_cast<uint8_t*>(stbi_load_16(mFilePath.c_str(), &mWidth, &mHeight, &_components, _desiredChannels(baseFormat)));
		}
		else if (byteFormat == types::ByteFormats::Float) {
			mData = reinterpret_cast<uint8_t*>(stbi_loadf(mFilePath.c_str(), &mWidth, &mHeight, &_components, _desiredChannels(baseFormat)));
		}
		else {
			NEO_FAIL("Invalid byte format for stbi");
		}
	}

	STBImageData::STBImageData(const char* _filePath, types::texture::BaseFormats baseFormat, bool flip) {
		mFilePath = _filePath;
		stbi_set_flip_vertically_on_load_thread(flip);
		int _components;
		if (stbi_is_16_bit(mFilePath.c_str())) {
			mByteFormat = types::ByteFormats::UnsignedShort;
			mData = reinterpret_cast<uint8_t*>(stbi_load_16(mFilePath.c_str(), &mWidth, &mHeight, &_components, _desiredChannels(baseFormat)));
		}
		else {
			mByteFormat = types::ByteFormats::UnsignedByte;
			mData = stbi_load(mFilePath.c_str(), &mWidth, &mHeight, &_components, _desiredChannels(baseFormat));
		}
	}

	STBImageData::STBImageData(const uint8_t* bytes, size_t size, types::texture::BaseFormats baseFormat, bool flip) {
		NEO_ASSERT(size <= static_cast<size_t>(INT_MAX), "Encoded image is too big for stbi: %zu bytes", size);
		const int len = static_cast<int>(size);
		stbi_set_flip_vertically_on_load_thread(flip);
		int _components;
		if (stbi_is_16_bit_from_memory(bytes, len)) {
			mByteFormat = types::ByteFormats::UnsignedShort;
			mData = reinterpret_cast<uint8_t*>(stbi_load_16_from_memory(bytes, len, &mWidth, &mHeight, &_components, _desiredChannels(baseFormat)));
		}
		else {
			mByteFormat = types::ByteFormats::UnsignedByte;
			mData = stbi_load_from_memory(bytes, len, &mWidth, &mHeight, &_components, _desiredChannels(baseFormat));
		}
	}

	STBImageData::~STBImageData() {
		stbi_image_free(mData);
	}
}
