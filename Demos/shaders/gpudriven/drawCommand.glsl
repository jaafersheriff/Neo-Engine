// Matches DrawCommand in DrawCommands.hpp. OpenGL reads this layout, so the order is fixed
struct DrawCommand {
	uint indexCount;
	uint instanceCount;
	uint firstIndex;
	int baseVertex;
	uint baseInstance;
};
