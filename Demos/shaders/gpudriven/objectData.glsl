// Matches ObjectData.hpp
struct ObjectData {
	mat4 M;
	uint meshIndex;
	uint materialIndex;
	uint bucketIndex; // Index into bucketStarts and drawCounts in buildCommands.compute. std430 pads the struct to 80 bytes
};
