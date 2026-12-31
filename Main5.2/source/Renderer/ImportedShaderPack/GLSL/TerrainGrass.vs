// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec2 i_Position;
layout (location = 1) in vec2 i_TexCoord;
layout (location = 2) in vec2 i_TexCoord2;
layout (location = 3) in uvec2 i_TilePosition;
layout (location = 4) in uint i_TileTextureId;
layout (location = 5) in float i_GrassTexture;

out vec2 v_TileTexCoord;
flat out uint v_TileTextureId;
out vec4 v_TileLight;
out vec4 v_ShadowCoord0;
out vec4 v_ShadowCoord1;
out vec4 v_ShadowCoord2;
out float v_ViewDepth;

uniform mat4 u_MVP;
uniform sampler2D u_LightTexture;
uniform sampler2D u_HeightTexture;
uniform sampler2D u_GrassTextureAttr;
// 0: WindSpeed
// 1: WindScale
// 2: GrassWindScale
// 3: Reserved
uniform vec4 u_WindParam;
uniform mat4 u_LightVP0;
uniform mat4 u_LightVP1;
uniform mat4 u_LightVP2;


void main()
{
	vec3 position = vec3(i_Position.x + float(i_TilePosition.x), i_Position.y + float(i_TilePosition.y), 0.0);
	ivec2 tex_position = ivec2(position.xy);
	
	v_TileLight = vec4(texelFetch(u_LightTexture, tex_position, 0).xyz, 1.0);
	
	v_TileTexCoord.x = (float(i_TilePosition.x) * 0.25) + (i_TexCoord2.x * 0.25) + i_GrassTexture;
	v_TileTexCoord.y = i_TexCoord2.y;
	
	v_TileTextureId = i_TileTextureId;	
	
	position.xy *= 100.0;
	position.z = texelFetch(u_HeightTexture, tex_position, 0).x;
	
	float height = texelFetch(u_GrassTextureAttr, ivec2(i_TileTextureId, 0), 0).y;
	
	position.z += i_TexCoord.x * (height * 2.0);
	position.x += i_TexCoord.x * -50.0;
	
	float wind = (sin(u_WindParam.x + position.x * u_WindParam.z) * u_WindParam.y);
	
	position.y += (i_TexCoord.x * wind);
	
	gl_Position = u_MVP * vec4(position, 1.0);

	v_ShadowCoord0 = u_LightVP0 * vec4(position, 1.0);
	v_ShadowCoord1 = u_LightVP1 * vec4(position, 1.0);
	v_ShadowCoord2 = u_LightVP2 * vec4(position, 1.0);
	v_ViewDepth = gl_Position.w;
}
