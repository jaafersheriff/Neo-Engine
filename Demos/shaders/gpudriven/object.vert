layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec3 vertNor;
layout(location = 2) in vec2 vertTex;

#include "gpudriven/objectData.glsl"

layout(std430, binding = 0) readonly buffer Objects {
	ObjectData objects[];
};

uniform mat4 P;
uniform mat4 V;

out vec4 fragPos;
out vec3 fragNor;
out vec2 fragTex;
flat out uint fragMaterialIndex;

void main() {
	ObjectData object = objects[gl_BaseInstance];
	fragPos = object.M * vec4(vertPos, 1.0);

	// Normals need the inverse scale to stay perpendicular to a stretched surface. Each column of M is a rotated axis times
	// its scale, so dividing by the squared length leaves the axis over its scale. Only works without shear, which
	// SpatialComponent can't store. Same as SpatialComponent::getNormalMatrix, up to a length that object.frag normalizes away
	mat3 N = mat3(object.M);
	N[0] /= dot(N[0], N[0]);
	N[1] /= dot(N[1], N[1]);
	N[2] /= dot(N[2], N[2]);
	fragNor = N * vertNor;

	fragTex = vertTex;
	fragMaterialIndex = object.materialIndex;
	gl_Position = P * V * fragPos;
}
