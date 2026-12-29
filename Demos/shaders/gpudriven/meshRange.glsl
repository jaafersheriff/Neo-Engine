// Matches MeshRange in MeshTable.hpp
struct MeshRange {
	uint indexCount;
	uint firstIndex;
	int baseVertex;
	vec4 bounds; // Local space sphere. xyz: center, w: radius
};
