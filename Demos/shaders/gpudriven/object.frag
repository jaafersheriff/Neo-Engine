#include "phong.glsl"

// Matches MaterialData.hpp
struct MaterialData {
	vec4 albedo;
};

layout(std430, binding = 1) readonly buffer Materials {
	MaterialData materials[];
};

in vec4 fragPos;
in vec3 fragNor;
flat in uint fragMaterialIndex;

uniform vec3 lightCol;
uniform vec3 lightDir;

out vec4 color;

// Same lighting as phong.frag with DIRECTIONAL_LIGHT, so both paths render the same image
void main() {
	MaterialData material = materials[fragMaterialIndex];
	vec4 albedo = material.albedo;

	color.rgb = lambertianDiffuse(normalize(lightDir), normalize(fragNor), albedo.rgb, lightCol, 1.0);
	color.a = 1.0;
}
