#extension GL_ARB_bindless_texture : require
// Depth only. Same alpha test as depth.frag, so both paths cast the same shadows

#include "alphaDiscard.glsl"

#ifdef ALPHA_TEST
#include "gpudriven/materialData.glsl"

layout(std430, binding = 1) readonly buffer Materials {
	MaterialData materials[];
};

// 64-bit bindless handles, as two 32-bit halves
layout(std430, binding = 2) readonly buffer Textures {
	uvec2 textures[];
};

in vec2 fragTex;
flat in uint fragMaterialIndex;
#endif

void main() {
#ifdef ALPHA_TEST
	uint albedoTexture = materials[fragMaterialIndex].albedoTexture;
	if (albedoTexture != NO_TEXTURE) {
		alphaDiscard(texture(sampler2D(textures[albedoTexture]), fragTex).a);
	}
#endif
}
