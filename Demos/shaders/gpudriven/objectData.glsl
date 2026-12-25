// Matches ObjectData.hpp
struct ObjectData {
	mat4 M;
	vec4 albedo;
	uint meshIndex; // std430 pads the struct to 96 bytes
};
