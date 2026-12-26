#extension GL_ARB_bindless_texture : require
// The handle must be the same for every invocation in a group (dynamically uniform). Ours is, because it only changes
// between draws: gl_DrawIDARB is specified as dynamically uniform, so a group can't span two draws of a multi-draw
// Picking a texture per triangle or per pixel would break this

#include "alphaDiscard.glsl"
#include "color.glsl"
#include "normal.glsl"
#include "pbr.glsl"

// Matches MaterialData.hpp
struct MaterialData {
	vec4 albedo;
	vec3 emissiveFactor;
	uint emissiveTexture; // Index into textures, or NO_TEXTURE
	uint albedoTexture; // Same
	uint normalTexture; // Same
	uint metalRoughnessTexture; // Same
	float normalScale;
	float metalness;
	float roughness; // std430 pads the struct to 64 bytes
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
in vec4 fragTan;
flat in uint fragMaterialIndex;

uniform vec4 lightRadiance;
uniform vec3 lightDir;
uniform vec3 camPos;

out vec4 color;

// Same shading as forwardpbr.frag with DIRECTIONAL_LIGHT and no shadows, IBL or occlusion, so both paths render the same image
void main() {
	MaterialData material = materials[fragMaterialIndex];

	vec4 albedo = material.albedo;
	if (material.albedoTexture != NO_TEXTURE) {
		albedo *= srgbToLinear(texture(sampler2D(textures[material.albedoTexture]), fragTex));
	}

#ifdef ALPHA_TEST
	alphaDiscard(albedo.a);
#endif

	float metalness = material.metalness;
	float roughness = material.roughness;
	if (material.metalRoughnessTexture != NO_TEXTURE) {
		vec3 metalRoughness = texture(sampler2D(textures[material.metalRoughnessTexture]), fragTex).rgb;
		metalness *= metalRoughness.b;
		roughness *= metalRoughness.g;
	}

	vec3 emissive = material.emissiveFactor;
	if (material.emissiveTexture != NO_TEXTURE) {
		emissive *= srgbToLinear(texture(sampler2D(textures[material.emissiveTexture]), fragTex)).rgb;
	}

	vec3 N = normalize(fragNor);
	if (material.normalTexture != NO_TEXTURE) {
		vec3 texNormal = texture(sampler2D(textures[material.normalTexture]), fragTex).rgb;
		// A mesh without tangents has zeroes for every vertex. forwardpbr.frag picks the same way, through TANGENTS
		if (dot(fragTan.xyz, fragTan.xyz) > 0.0) {
			N = getNormal(N, texNormal, material.normalScale, fragTan);
		}
		else {
			N = getNormal(N, texNormal, material.normalScale, fragPos.xyz, fragTex);
		}
	}

	PBRMaterial pbrMaterial;
	pbrMaterial.albedo = albedo.rgb;
	pbrMaterial.N = N;
	pbrMaterial.V = normalize(camPos - fragPos.xyz);
	pbrMaterial.linearRoughness = roughness;
	pbrMaterial.metalness = max(0.01, metalness);
	pbrMaterial.F0 = calculateF0(albedo.rgb, metalness);
	pbrMaterial.ao = 1.0;

	PBRLight pbrLight;
	pbrLight.L = normalize(lightDir);
	pbrLight.radiance = lightRadiance.rgb * lightRadiance.a;

	PBRColor pbrColor;
	pbrColor.directDiffuse = vec3(0);
	pbrColor.directSpecular = vec3(0);
	brdf(pbrMaterial, pbrLight, pbrColor);

	color.rgb = pbrColor.directDiffuse
		+ pbrColor.directSpecular
		+ calculateIndirectDiffuse(pbrMaterial.albedo, pbrMaterial.metalness, pbrLight.radiance, 0.003)
		+ emissive;
	color.a = 1.0;
}
