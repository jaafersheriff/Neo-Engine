// Matches ObjectData.hpp
struct ObjectData {
	mat4 M;
	uint meshIndex;
	uint materialIndex; // std430 pads the struct to 80 bytes
};
