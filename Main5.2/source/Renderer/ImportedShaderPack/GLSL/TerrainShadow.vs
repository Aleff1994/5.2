// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec2 i_Position;
layout (location = 1) in uvec2 i_TilePosition;

uniform mat4 u_MVP;
uniform mat4 u_LightVP0;
uniform mat4 u_LightVP1;
uniform mat4 u_LightVP2;
uniform sampler2D u_HeightTexture;

out vec4 v_ShadowCoord0;
out vec4 v_ShadowCoord1;
out vec4 v_ShadowCoord2;
out float v_ViewDepth;


void main()
{
	vec3 position = vec3(
		i_Position.x + float(i_TilePosition.x),
		i_Position.y + float(i_TilePosition.y),
		0.0
	);

	ivec2 tex_position = ivec2(position.xy);

	position.xy *= 100.0;
	position.z = texelFetch(u_HeightTexture, tex_position, 0).x;

	v_ShadowCoord0 = u_LightVP0 * vec4(position, 1.0);
	v_ShadowCoord1 = u_LightVP1 * vec4(position, 1.0);
	v_ShadowCoord2 = u_LightVP2 * vec4(position, 1.0);

	gl_Position = u_MVP * vec4(position, 1.0);
	v_ViewDepth  = gl_Position.w;
}
