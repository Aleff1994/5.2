// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec2 i_Position;
layout (location = 1) in uvec2 i_TilePosition;
layout (location = 2) in uvec2 i_TileTextureId;

out vec4 v_TileTexCoord;
flat out ivec2 v_TileTextureId;
out vec3 v_TileLight;
out float v_TileMixAlpha;
out vec3 v_WorldPosition;

uniform mat4 u_MVP;
uniform sampler2D u_LightTexture;
uniform sampler2D u_HeightTexture;
uniform sampler2D u_AlphaTexture;
uniform sampler2D u_TileTextureAttr;
// 0: WindSpeed
// 1: WindScale
uniform vec2 u_WindParam;
// 0: WaterScale
// 1: WaterWindIntense
// 2: WaterU
// 3: WaterV
uniform vec4 u_WaterParam;


void main()
{
	vec3 position = vec3(i_Position.x + float(i_TilePosition.x), i_Position.y + float(i_TilePosition.y), 0.0);
	ivec2 tex_position = ivec2(position.xy);

	v_TileLight = texelFetch(u_LightTexture, tex_position, 0).xyz;
	v_TileTextureId = ivec2(i_TileTextureId.xy);

	bool has_tile1_texture = v_TileTextureId.x != 255;
    bool has_tile2_texture = v_TileTextureId.y != 255;

	if (has_tile1_texture || has_tile2_texture)
	{
		float wind_force = (sin(u_WindParam.x + position.x * u_WaterParam.x) * u_WindParam.y) * u_WaterParam.y;

		if (has_tile1_texture)
		{
			vec4 texture_attr = texelFetch(u_TileTextureAttr, ivec2(v_TileTextureId.x, 0), 0);

			v_TileTexCoord.xy = position.xy / texture_attr.x;

			if (texture_attr.y > 0.0)
			{
				v_TileTexCoord.x += u_WaterParam.z;
				v_TileTexCoord.y += u_WaterParam.w + wind_force;
			}

			if (has_tile2_texture)
			{
				v_TileMixAlpha = texelFetch(u_AlphaTexture, tex_position, 0).x;
			}
		}

		if (has_tile2_texture)
		{
			vec4 texture_attr = texelFetch(u_TileTextureAttr, ivec2(v_TileTextureId.y, 0), 0);

			v_TileTexCoord.zw = position.xy / texture_attr.x;

			if (texture_attr.y > 0.0)
			{
				v_TileTexCoord.z += u_WaterParam.z;
				v_TileTexCoord.w += u_WaterParam.w + wind_force;
			}
		}
	}

	position.xy *= 100.0;
	position.z = texelFetch(u_HeightTexture, tex_position, 0).x;

	v_WorldPosition = position;

	gl_Position = u_MVP * vec4(position, 1.0);
}
