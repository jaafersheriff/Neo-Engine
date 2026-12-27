// Matches ObjectData.hpp
struct ObjectData {
	mat4 M;
	uint meshIndex;
	uint materialIndex;
	uint bucketIndex; // Index into drawCounts in buildCommands.compute
	uint commandStart; // Index into commands in buildCommands.compute where the bucket's range starts
};
