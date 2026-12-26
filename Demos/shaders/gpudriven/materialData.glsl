// A texture handle must be the same for every invocation in a group (dynamically uniform). Ours is, because it only changes
// between draws: gl_DrawIDARB is specified as dynamically uniform, so a group can't span two draws of a multi-draw
// Picking a texture per triangle or per pixel would break this

// Matches MaterialData.hpp
struct MaterialData {
	vec4 albedo;
	vec3 emissiveFactor;
	uint emissiveTexture; // Index into textures, or NO_TEXTURE
	uint albedoTexture; // Same
	uint normalTexture; // Same
	uint metalRoughnessTexture; // Same
	float normalScale;
	float metalness;
	float roughness; // std430 pads the struct to 64 bytes
};

const uint NO_TEXTURE = 0xFFFFFFFFu; // Matches kNoTexture in TextureTable.hpp
