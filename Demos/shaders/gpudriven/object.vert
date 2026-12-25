layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec3 vertNor;

#include "gpudriven/objectData.glsl"

layout(std430, binding = 0) readonly buffer Objects {
	ObjectData objects[];
};

uniform mat4 P;
uniform mat4 V;

out vec4 fragPos;
out vec3 fragNor;
flat out uint fragMaterialIndex;

void main() {
	ObjectData object = objects[gl_BaseInstance];
	fragPos = object.M * vec4(vertPos, 1.0);
	fragNor = mat3(object.M) * vertNor;
	fragMaterialIndex = object.materialIndex;
	gl_Position = P * V * fragPos;
}
