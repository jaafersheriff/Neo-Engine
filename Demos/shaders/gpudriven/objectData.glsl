// Matches ObjectData.hpp
struct ObjectData {
	mat4 M;
	uint meshIndex;
	uint materialIndex;
	uint passIndex; // Index into PassTypes, in PassTypes.hpp. std430 pads the struct to 80 bytes
};
