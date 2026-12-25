#include "UploadTextureHandles.hpp"

#include "Util/Log/Log.hpp"

// TEMPORARY - raw GL, because the engine has no bindless support. These calls belong in neo::Texture eventually
#include <GL/glew.h>

#include <cstdint>
#include <utility>

using namespace neo;

namespace GPUDriven {

	void uploadTextureHandles(const ResourceManagers& resourceManagers, const ShaderBufferHandle& textureBuffer, std::vector<TextureHandle> textures) {
		resourceManagers.mShaderBufferManager.transact(textureBuffer, [&resourceManagers, textures = std::move(textures)](ShaderBuffer& buffer) {
			// TODO - early-return in the demo if the extension isn't supported
			// TODO - delete this file once we don't need to make raw gl calls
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
