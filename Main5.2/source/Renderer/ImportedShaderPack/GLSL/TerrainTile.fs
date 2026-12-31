// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec4 v_TileTexCoord;
flat in ivec2 v_TileTextureId;
in vec3 v_TileLight;
in float v_TileMixAlpha;
flat in ivec2 v_TileHasAlpha;
#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
flat in int v_TileLayer2Mode;
#endif

out vec4 FragColor;

uniform sampler2DArray u_TileTextureArr;
uniform float u_LodBias;


void main()
{
	vec4 tile1_raw = texture(u_TileTextureArr, vec3(v_TileTexCoord.xy, v_TileTextureId.x), u_LodBias);
	
#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
	// a tile with layer 2 as its base does not draw layer 1
	if (v_TileHasAlpha.x != 0 && tile1_raw.a < 0.5 && v_TileLayer2Mode != 2)
	{
		discard;
	}
#else
	if (v_TileHasAlpha.x != 0 && tile1_raw.a < 0.5)
	{
		discard;
	}
#endif
		
	vec3 tile1 = tile1_raw.rgb * v_TileLight;

	if (v_TileTextureId.y != 255)
	{
		vec4 tile2_raw = texture(u_TileTextureArr, vec3(v_TileTexCoord.zw, v_TileTextureId.y), u_LodBias);
		
#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
		// RenderFaceAlpha: a transparent texel of layer 2 drops only layer 2, the base under it stays; as the base it cuts the tile
		bool layer2_cut = v_TileHasAlpha.y != 0 && tile2_raw.a < 0.5;
		if (layer2_cut && v_TileLayer2Mode == 2)
		{
			discard;
		}
#else
		if (v_TileHasAlpha.y != 0 && tile2_raw.a < 0.5) 
		{
			discard;
		}
#endif
		
		vec3 tile2 = tile2_raw.rgb * v_TileLight;

#ifdef DT_TERRAIN_LAYER2_ALPHA_TEST
		float mix_alpha = (layer2_cut || v_TileLayer2Mode == 0) ? 0.0 : v_TileMixAlpha * step(0.25, v_TileMixAlpha);
		FragColor = vec4(mix(tile1, tile2, mix_alpha), 1.0);
#else
		FragColor = vec4(mix(tile1, tile2, v_TileMixAlpha * step(0.25, v_TileMixAlpha)), 1.0);
#endif
	}
	else
	{
		FragColor = vec4(tile1.rgb, 1.0);
	}
}
