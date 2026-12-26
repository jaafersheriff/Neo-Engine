#include "TextureTable.hpp"

#include "Util/HashedString.hpp"
#include "Util/Log/Log.hpp"

// TEMPORARY - raw GL, because the engine has no bindless support. These calls belong in neo::Texture eventually
#include <GL/glew.h>

#include <algorithm>
#include <utility>

using namespace neo;

namespace GPUDriven {

	namespace {
		// Fills the table with one 64-bit bindless handle per texture, in the same order as the list
		// Queued, because only the render thread can ask OpenGL for handles
		void _uploadTextureHandles(const ResourceManagers& resourceManagers, const ShaderBufferHandle& textureBuffer, std::vector<TextureHandle> textures) {
			resourceManagers.mShaderBufferManager.transact(textureBuffer, [&resourceManagers, textures = std::move(textures)](ShaderBuffer& buffer) {
				// TODO - early-return in the demo if the extension isn't supported
				// TODO - delete this function once we don't need to make raw gl calls
				if (!GLEW_ARB_bindless_texture) {
					NEO_LOG_E("GL_ARB_bindless_texture isn't supported, so the GPU driven path can't draw");
					return;
				}
				std::vector<uint64_t> bindlessHandles(textures.size());
				for (size_t i = 0; i < textures.size(); i++) {
					const TextureHandle& texture = textures[i];
					const GLuint textureID = resourceManagers.mTextureManager.resolve(texture).mTextureID; // Yikes - extracting the raw GL handle.. how will this port to VK?

					// TODO - this all should move to neo::Texture..? Or a neo::BindlessTexture. And it gives back the bindless handle?
					// The texture's 64-bit handle, which a shader can sample through without the texture being bound to a unit
					bindlessHandles[i] = glGetTextureHandleARB(textureID);
					// A handle must be resident before any shader uses it. Making it resident twice is an error, so check first
					if (!glIsTextureHandleResidentARB(bindlessHandles[i])) {
						glMakeTextureHandleResidentARB(bindlessHandles[i]);
					}
					// TODO - this is all relying on a texture that was already uploaded via TextureManager - is that upload necessary? If a gltexturehandle is resident, does it still need to be uploaded with all of TextureManager's bookkeeping? 
				}
				buffer.update(static_cast<uint32_t>(bindlessHandles.size() * sizeof(uint64_t)), reinterpret_cast<const uint8_t*>(bindlessHandles.data()));
			});
		}
	}

	uint32_t TextureTable::findOrAdd(const ResourceManagers& resourceManagers, const TextureHandle& texture) {
		if (!resourceManagers.mTextureManager.isValid(texture)) {
			return kNoTexture;
		}

		const auto it = std::find(mTextureHandles.begin(), mTextureHandles.end(), texture);
		if (it != mTextureHandles.end()) {
			return static_cast<uint32_t>(it - mTextureHandles.begin());
		}
		mTextureHandles.push_back(texture);
		return static_cast<uint32_t>(mTextureHandles.size() - 1);
	}

	const GPUTextureHandles& TextureTable::upload(const ResourceManagers& resourceManagers) {
		mHandles.mNumTextures = static_cast<uint32_t>(mTextureHandles.size());

		// Zeroes until the render thread fills them in
		const std::vector<uint64_t> emptyHandles(std::max<size_t>(mTextureHandles.size(), 1)); // Buffers can't be empty
		mHandles.mTextures = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Textures"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyHandles.size() * sizeof(uint64_t)),
			reinterpret_cast<const uint8_t*>(emptyHandles.data()),
			false
		});
		if (!mTextureHandles.empty()) {
			_uploadTextureHandles(resourceManagers, mHandles.mTextures, mTextureHandles);
		}
		return mHandles;
	}

	void TextureTable::discard(const ResourceManagers& resourceManagers) {
		resourceManagers.mShaderBufferManager.discard(mHandles.mTextures);
		mHandles = {};
		mTextureHandles.clear();
	}
}
