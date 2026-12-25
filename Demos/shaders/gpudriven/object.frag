#include "phong.glsl"

in vec4 fragPos;
in vec3 fragNor;
flat in vec4 fragAlbedo;

uniform vec3 lightCol;
uniform vec3 lightDir;

out vec4 color;

// Same lighting as phong.frag with DIRECTIONAL_LIGHT, so both paths render the same image
void main() {
	color.rgb = lambertianDiffuse(normalize(lightDir), normalize(fragNor), fragAlbedo.rgb, lightCol, 1.0);
	color.a = 1.0;
}
