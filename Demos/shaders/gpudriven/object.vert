layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec3 vertNor;
layout(location = 2) in vec2 vertTex;
layout(location = 3) in vec4 vertTan; // All zeroes for meshes without tangents

#include "gpudriven/objectData.glsl"

layout(std430, binding = 0) readonly buffer Objects {
	ObjectData objects[];
};

uniform mat4 P;
uniform mat4 V;

out vec4 fragPos;
out vec3 fragNor;
out vec2 fragTex;
out vec4 fragTan;
flat out uint fragMaterialIndex;

#ifdef ENABLE_SHADOWS
// Same cascade transforms as model.vert
uniform mat4 L0;
uniform mat4 L1;
uniform mat4 L2;
out vec4 shadowCoord[3];
#endif

void main() {
	ObjectData object = objects[gl_BaseInstance];
	fragPos = object.M * vec4(vertPos, 1.0);

	// Inverse scale keeps normals perpendicular: each column of M is an axis times its scale, so dividing by its squared
	// length gives axis / scale. Needs no shear, which SpatialComponent can't store
	mat3 N = mat3(object.M);
	N[0] /= dot(N[0], N[0]);
	N[1] /= dot(N[1], N[1]);
	N[2] /= dot(N[2], N[2]);
	fragNor = N * vertNor;

	fragTex = vertTex;
	fragTan = vec4(mat3(object.M) * vertTan.xyz, vertTan.w); // Same as model.vert
	fragMaterialIndex = object.materialIndex;
	gl_Position = P * V * fragPos;

#ifdef ENABLE_SHADOWS
	shadowCoord[0] = L0 * fragPos;
	shadowCoord[1] = L1 * fragPos;
	shadowCoord[2] = L2 * fragPos;
#endif
}
