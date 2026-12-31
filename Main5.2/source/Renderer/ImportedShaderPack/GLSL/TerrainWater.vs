// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in uvec2 i_Position;

out vec3 v_WorldPos;

uniform mat4 u_MVP;
uniform sampler2D u_WaveTexture;
// xy = grid origin in wave-space cells
uniform vec4 u_GridOrigin;


const int WAVE_TERRAIN_SIZE = 256;
const float WAVE_SCALE = 50.0;


float SampleWave(ivec2 cell)
{
	// Out-of-bounds returns flat rest height, matching legacy CreateTerrain boundary behaviour
	if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, ivec2(WAVE_TERRAIN_SIZE))))
		return 350.0;
	return texelFetch(u_WaveTexture, cell, 0).r;
}


void main()
{
	ivec2 cell = ivec2(i_Position) + ivec2(int(u_GridOrigin.x), int(u_GridOrigin.y));

	float h = SampleWave(cell);

	vec3 world_pos = vec3(float(cell.x) * WAVE_SCALE, float(cell.y) * WAVE_SCALE, h);

	v_WorldPos = world_pos;

	gl_Position = u_MVP * vec4(world_pos, 1.0);
}
