layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec3 vertNor;

// Matches ObjectData.hpp
struct ObjectData {
    mat4 M;
    vec4 albedo;
};

layout(std430, binding = 0) readonly buffer Objects {
	ObjectData objects[];
};

uniform mat4 P;
uniform mat4 V;

out vec4 fragPos;
out vec3 fragNor;
flat out vec4 fragAlbedo;

void main() {
	ObjectData object = objects[gl_BaseInstance];
	fragPos = object.M * vec4(vertPos, 1.0);
	fragNor = mat3(object.M) * vertNor;
	fragAlbedo = object.albedo;
	gl_Position = P * V * fragPos;
}
