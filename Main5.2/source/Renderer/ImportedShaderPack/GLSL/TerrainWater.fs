// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec3 v_WorldPos;

out vec4 FragColor;

uniform sampler2DArray u_TileTextureArr;
uniform sampler2D u_WaveTexture;
uniform vec3 u_LightVector;

// Shadow maps (cascade 0,1,2)
uniform sampler2D u_ShadowMap0;
uniform sampler2D u_ShadowMap1;
uniform sampler2D u_ShadowMap2;
uniform mat4 u_LightVP0;
uniform mat4 u_LightVP1;
uniform mat4 u_LightVP2;
uniform float u_ShadowTexelSize;
uniform int   u_ShadowEnabled;

const int   WAVE_TERRAIN_SIZE = 256;
const float WAVE_SCALE        = 50.0;


// PCF soft shadow: 3x3 kernel
float SampleShadowSoft(sampler2D shadowMap, vec2 uv, float z_recv, float bias, float spread)
{
    float s = 0.0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            vec2 p = clamp(uv + vec2(float(dx), float(dy)) * spread, 0.001, 0.999);
            s += (z_recv - bias > texture(shadowMap, p).r) ? 0.0 : 1.0;
        }
    return s / 9.0;
}


void main()
{
	// Per-fragment normal from wave texture gradient
	const float texel_size = 1.0 / float(WAVE_TERRAIN_SIZE);
	vec2  wave_uv = v_WorldPos.xy / (WAVE_SCALE * float(WAVE_TERRAIN_SIZE));
	float hL = texture(u_WaveTexture, wave_uv + vec2(-texel_size, 0.0)).r;
	float hR = texture(u_WaveTexture, wave_uv + vec2( texel_size, 0.0)).r;
	float hD = texture(u_WaveTexture, wave_uv + vec2(0.0, -texel_size)).r;
	float hU = texture(u_WaveTexture, wave_uv + vec2(0.0,  texel_size)).r;
	vec3 n = normalize(vec3(hL - hR, hD - hU, 2.0 * WAVE_SCALE));

	// Chrome UVs matching legacy: g_chrome[i][0] = Normal[2]*0.5+0.1, [1] = Normal[1]*0.5+0.5
	vec2 chrome_uv = vec2(n.z * 0.5 + 0.1, n.y * 0.5 + 0.5);

	// Pass 1: BITMAP_MAPTILE with base color (0.2, 0.5, 0.65)
	vec3 tile0 = texture(u_TileTextureArr, vec3(chrome_uv, 0.0)).rgb;
	vec3 color  = vec3(0.2, 0.5, 0.65) * tile0;

	// Pass 2: BITMAP_MAPTILE+1 additive with rim lighting
	// Legacy: alpha = 1 - dot(normal, lightVector); glColor3f(alpha, alpha*2.5, alpha*3)
	float rim  = 1.0 - dot(n, u_LightVector);
	vec3  tile1 = texture(u_TileTextureArr, vec3(chrome_uv, 1.0)).rgb;
	color += clamp(vec3(rim, rim * 2.5, rim * 3.0), 0.0, 1.0) * tile1;

	// Shadow (cascade PCF)
	vec3 shadow = vec3(1.0);
	if (u_ShadowEnabled != 0)
	{
		const float kBias   = 0.0015;
		const vec3  kDark   = vec3(0.44, 0.50, 0.65);
		float       kSpread = u_ShadowTexelSize * 3.0;

		vec4 lpos = u_LightVP0 * vec4(v_WorldPos, 1.0);
		vec3 proj = lpos.xyz / lpos.w * 0.5 + 0.5;
		if (all(greaterThan(proj.xy, vec2(0.01))) && all(lessThan(proj.xy, vec2(0.99))) && proj.z <= 1.0)
		{
			shadow = mix(kDark, vec3(1.0), SampleShadowSoft(u_ShadowMap0, proj.xy, proj.z, kBias, kSpread));
		}
		else
		{
			lpos = u_LightVP1 * vec4(v_WorldPos, 1.0);
			proj = lpos.xyz / lpos.w * 0.5 + 0.5;
			if (all(greaterThan(proj.xy, vec2(0.01))) && all(lessThan(proj.xy, vec2(0.99))) && proj.z <= 1.0)
			{
				shadow = mix(kDark, vec3(1.0), SampleShadowSoft(u_ShadowMap1, proj.xy, proj.z, kBias, kSpread));
			}
			else
			{
				lpos = u_LightVP2 * vec4(v_WorldPos, 1.0);
				proj = lpos.xyz / lpos.w * 0.5 + 0.5;
				if (all(greaterThan(proj.xy, vec2(0.01))) && all(lessThan(proj.xy, vec2(0.99))) && proj.z <= 1.0)
				{
					shadow = mix(kDark, vec3(1.0), SampleShadowSoft(u_ShadowMap2, proj.xy, proj.z, kBias, kSpread));
				}
			}
		}
	}
	color *= shadow;

	FragColor = vec4(color, 1.0);
}
