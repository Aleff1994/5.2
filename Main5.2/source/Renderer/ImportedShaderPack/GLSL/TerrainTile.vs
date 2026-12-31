// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec2 i_Position;
layout (location = 1) in uvec2 i_TilePosition;
layout (location = 2) in uvec2 i_TileTextureId;

out vec4 v_TileTexCoord;
flat out ivec2 v_TileTextureId;
out vec3 v_TileLight;
out float v_TileMixAlpha;
flat out ivec2 v_TileHasAlpha;
#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
flat out int v_TileLayer2Mode;	// 0 no layer 2, 1 layer 2 over the base, 2 layer 2 is the base (alpha 1 at every corner)
#endif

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
	v_TileHasAlpha = ivec2(0, 0);

	bool has_tile1_texture = v_TileTextureId.x != 255;
    bool has_tile2_texture = v_TileTextureId.y != 255;

	if (has_tile1_texture || has_tile2_texture)
	{
		float wind_force = (sin(u_WindParam.x + position.x * u_WaterParam.x) * u_WindParam.y) * u_WaterParam.y;

		if (has_tile1_texture)
		{
			vec4 texture_attr = texelFetch(u_TileTextureAttr, ivec2(v_TileTextureId.x, 0), 0);

			v_TileTexCoord.xy = position.xy / texture_attr.x;
			v_TileHasAlpha.x = int(texture_attr.z > 0.5);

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
			v_TileHasAlpha.y = int(texture_attr.z > 0.5);

			if (texture_attr.y > 0.0)
			{
				v_TileTexCoord.z += u_WaterParam.z;
				v_TileTexCoord.w += u_WaterParam.w + wind_force;
			}
		}
	}

#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
	// RenderTerrainFace: layer 2 only on a tile with alpha at one of its corners; alpha 1 at all four makes it the base
	v_TileLayer2Mode = 0;
	if (has_tile2_texture)
	{
		ivec2 tile = ivec2(i_TilePosition);
		float a0 = texelFetch(u_AlphaTexture, tile & 255, 0).x;
		float a1 = texelFetch(u_AlphaTexture, (tile + ivec2(1, 0)) & 255, 0).x;
		float a2 = texelFetch(u_AlphaTexture, (tile + ivec2(1, 1)) & 255, 0).x;
		float a3 = texelFetch(u_AlphaTexture, (tile + ivec2(0, 1)) & 255, 0).x;
		if (a0 >= 1.0 && a1 >= 1.0 && a2 >= 1.0 && a3 >= 1.0)
		{
			v_TileLayer2Mode = 2;
		}
		else if (a0 > 0.0 || a1 > 0.0 || a2 > 0.0 || a3 > 0.0)
		{
			v_TileLayer2Mode = 1;
		}
	}
#endif
	position.xy *= 100.0;
	position.z = texelFetch(u_HeightTexture, tex_position, 0).x;

	gl_Position = u_MVP * vec4(position, 1.0);
}
