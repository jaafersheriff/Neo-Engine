#extension GL_ARB_bindless_texture : require

#include "alphaDiscard.glsl"
#include "shadowreceiver.glsl"
#include "color.glsl"
#include "normal.glsl"
#include "pbr.glsl"

#include "gpudriven/materialData.glsl"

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

#ifdef ENABLE_SHADOWS
in vec4 shadowCoord[3];
uniform vec2 shadowMapResolution;
layout(binding = 0) uniform sampler2D shadowMap; // One cascade per mip
#endif

out vec4 color;

// Same shading as forwardpbr.frag with DIRECTIONAL_LIGHT and ENABLE_SHADOWS, but no IBL or occlusion, so both paths render the same image
void main() {
	MaterialData material = materials[fragMaterialIndex];

	vec4 albedo = material.albedo;
	if (material.albedoTexture != NO_TEXTURE) {
		albedo *= srgbToLinear(texture(sampler2D(textures[material.albedoTexture]), fragTex));
	}

#ifdef ALPHA_TEST
	alphaDiscard(albedo.a);
#endif
#ifdef TRANSPARENT
	alphaDiscard(albedo.a, 0.1); // Same cutoff as forwardpbr.frag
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
#ifdef DOUBLE_SIDED
	// Same flip as forwardpbr.frag. glTF lights back faces with the flipped normal
	N = gl_FrontFacing ? N : -N;
#endif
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

#ifdef ENABLE_SHADOWS
	float visibility = getCSMShadowVisibility(1, shadowCoord, shadowMap, shadowMapResolution.x, 0.001);
	pbrColor.directDiffuse *= visibility;
	pbrColor.directSpecular *= visibility;
#endif

	color.rgb = pbrColor.directDiffuse
		+ pbrColor.directSpecular
		+ calculateIndirectDiffuse(pbrMaterial.albedo, pbrMaterial.metalness, pbrLight.radiance, 0.003)
		+ emissive * 3.f; // TODO - modify the assets, not this
	color.a = 1.0;
#ifdef TRANSPARENT
	color.a = albedo.a;
#endif
}
