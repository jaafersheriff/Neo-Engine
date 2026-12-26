#extension GL_ARB_bindless_texture : require
// The handle must be the same for every invocation in a group (dynamically uniform). Ours is, because it only changes
// between draws: gl_DrawIDARB is specified as dynamically uniform, so a group can't span two draws of a multi-draw
// Picking a texture per triangle or per pixel would break this

#include "alphaDiscard.glsl"
#include "phong.glsl"
#include "normal.glsl"

// Matches MaterialData.hpp
struct MaterialData {
	vec4 albedo;
	uint albedoTexture; // Index into textures, or NO_TEXTURE
	uint normalTexture; // Same
	float normalScale; // std430 pads the struct to 32 bytes
};

const uint NO_TEXTURE = 0xFFFFFFFFu; // Matches kNoTexture in TextureTable.hpp

layout(std430, binding = 1) readonly buffer Materials {
	MaterialData materials[];
};

// 64-bit bindless handles, as two 32-bit halves
layout(std430, binding = 2) readonly buffer Textures {
	uvec2 textures[];
};

in vec4 fragPos;
in vec3 fragNor;
in vec2 fragTex;
flat in uint fragMaterialIndex;

uniform vec3 lightCol;
uniform vec3 lightDir;

out vec4 color;

// Same lighting as phong.frag with DIRECTIONAL_LIGHT, so both paths render the same image
void main() {
	MaterialData material = materials[fragMaterialIndex];
	vec4 albedo = material.albedo;

	if (material.albedoTexture != NO_TEXTURE) {
		albedo *= texture(sampler2D(textures[material.albedoTexture]), fragTex);
	}

#ifdef ALPHA_TEST
	alphaDiscard(albedo.a);
#endif

	vec3 N = normalize(fragNor);
	if (material.normalTexture != NO_TEXTURE) {
		vec3 texNormal = texture(sampler2D(textures[material.normalTexture]), fragTex).rgb;
		N = getNormal(N, texNormal, material.normalScale, fragPos.xyz, fragTex);
	}

	color.rgb = lambertianDiffuse(normalize(lightDir), N, albedo.rgb, lightCol, 1.0);
	color.a = 1.0;
}
