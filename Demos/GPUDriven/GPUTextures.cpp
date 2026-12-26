#include "GPUTextures.hpp"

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
					bindlessHandles[i] = glGetTextureHandleARB(textureID);
					if (!glIsTextureHandleResidentARB(bindlessHandles[i])) {
						glMakeTextureHandleResidentARB(bindlessHandles[i]);
					}
				}
				buffer.update(static_cast<uint32_t>(bindlessHandles.size() * sizeof(uint64_t)), reinterpret_cast<const uint8_t*>(bindlessHandles.data()));
			});
		}
	}

	uint32_t findOrAddTexture(std::vector<TextureHandle>& textures, const TextureHandle& texture) {
		for (const TextureHandle& existing : textures) {
			if (existing == texture) {
				return static_cast<uint32_t>(&existing - textures.data());
			}
		}
		textures.push_back(texture);
		return static_cast<uint32_t>(textures.size() - 1);
	}

	GPUTextures createGPUTextures(const ResourceManagers& resourceManagers, std::vector<TextureHandle> textures) {
		GPUTextures handles;
		handles.mNumTextures = static_cast<uint32_t>(textures.size());

		// Zeroes until the render thread fills them in
		const std::vector<uint64_t> emptyHandles(std::max<size_t>(textures.size(), 1)); // Buffers can't be empty
		handles.mTextures = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Textures"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(emptyHandles.size() * sizeof(uint64_t)),
			reinterpret_cast<const uint8_t*>(emptyHandles.data())
		});
		if (!textures.empty()) {
			_uploadTextureHandles(resourceManagers, handles.mTextures, std::move(textures));
		}
		return handles;
	}

	void discardGPUTextures(const ResourceManagers& resourceManagers, const GPUTextures& textures) {
		// The textures belong to the materials, so only the table goes. Their handles stay resident until they're deleted
		resourceManagers.mShaderBufferManager.discard(textures.mTextures);
	}
}
