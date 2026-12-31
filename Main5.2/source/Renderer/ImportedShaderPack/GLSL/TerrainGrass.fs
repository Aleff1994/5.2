// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility






in vec2 v_TileTexCoord;
flat in uint v_TileTextureId;
in vec4 v_TileLight;
in vec4 v_ShadowCoord0;
in vec4 v_ShadowCoord1;
in vec4 v_ShadowCoord2;
in float v_ViewDepth;

out vec4 FragColor;

uniform sampler2DArray u_GrassTextureArr;
uniform float u_LodBias;
uniform sampler2DShadow u_ShadowMap0;
uniform sampler2DShadow u_ShadowMap1;
uniform sampler2DShadow u_ShadowMap2;
uniform int u_ShadowEnable;


const float k_PcfBlurFullDist = 5000.0;
const float k_PcfRadiusNear = 0.5;
const float k_PcfRadiusFar = 3.0;
uniform float u_TexelSize;
const float k_DepthBias = 0.0002;
const float k_Split0 = 2500.0;
const float k_Split1 = 4000.0;
const float k_BlendRange = 300.0;

const vec2 k_PcfOffsets[9] = vec2[9](
    vec2(-1.0, -1.0), vec2(0.0, -1.0), vec2(1.0, -1.0),
    vec2(-1.0,  0.0), vec2(0.0,  0.0), vec2(1.0,  0.0),
    vec2(-1.0,  1.0), vec2(0.0,  1.0), vec2(1.0,  1.0)
);


float ComputePCFRadius()
{
    float t = clamp(v_ViewDepth / k_PcfBlurFullDist, 0.0, 1.0);
    return (k_PcfRadiusNear + t * t * k_PcfRadiusFar) * (1.0 / 2048.0);
}

float SamplePCF0(vec3 coord, float radius)
{
    if (radius <= u_TexelSize)
    {
        return (textureOffset(u_ShadowMap0, coord, ivec2(0, 0)) +
                textureOffset(u_ShadowMap0, coord, ivec2(1, 0)) +
                textureOffset(u_ShadowMap0, coord, ivec2(0, 1)) +
                textureOffset(u_ShadowMap0, coord, ivec2(1, 1))) / 4.0;
    }

    float sum = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        sum += texture(u_ShadowMap0, coord + vec3(k_PcfOffsets[i] * radius, 0.0));
    }
    return sum / 9.0;
}

float SamplePCF1(vec3 coord, float radius)
{
    if (radius <= u_TexelSize)
    {
        return (textureOffset(u_ShadowMap1, coord, ivec2(0, 0)) +
                textureOffset(u_ShadowMap1, coord, ivec2(1, 0)) +
                textureOffset(u_ShadowMap1, coord, ivec2(0, 1)) +
                textureOffset(u_ShadowMap1, coord, ivec2(1, 1))) / 4.0;
    }

    float sum = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        sum += texture(u_ShadowMap1, coord + vec3(k_PcfOffsets[i] * radius, 0.0));
    }
    return sum / 9.0;
}

float SamplePCF2(vec3 coord)
{
    return (textureOffset(u_ShadowMap2, coord, ivec2(0, 0)) +
            textureOffset(u_ShadowMap2, coord, ivec2(1, 0)) +
            textureOffset(u_ShadowMap2, coord, ivec2(0, 1)) +
            textureOffset(u_ShadowMap2, coord, ivec2(1, 1))) / 4.0;
}

float ComputeShadow()
{
    vec3 c0 = v_ShadowCoord0.xyz / v_ShadowCoord0.w;
    c0 = c0 * 0.5 + 0.5;
    c0.z -= k_DepthBias;

    vec3 c1 = v_ShadowCoord1.xyz / v_ShadowCoord1.w;
    c1 = c1 * 0.5 + 0.5;
    c1.z -= k_DepthBias;

    vec3 c2 = v_ShadowCoord2.xyz / v_ShadowCoord2.w;
    c2 = c2 * 0.5 + 0.5;
    c2.z -= k_DepthBias;

    float radius = ComputePCFRadius();

    float s0 = SamplePCF0(c0, radius);
    float s1 = SamplePCF1(c1, radius);
    float s2 = SamplePCF2(c2);

    float blend0 = smoothstep(k_Split0 - k_BlendRange, k_Split0 + k_BlendRange, v_ViewDepth);
    float blend1 = smoothstep(k_Split1 - k_BlendRange, k_Split1 + k_BlendRange, v_ViewDepth);
    float s01 = mix(s0, s1, blend0);
    return mix(s01, s2, blend1);
}


void main()
{
	vec4 grass = texture(u_GrassTextureArr, vec3(v_TileTexCoord.xy, v_TileTextureId), u_LodBias) * v_TileLight;

	if (grass.a < 0.25)
	{
		discard;
	}

	grass *= step(0.25, grass.a);

	if (u_ShadowEnable != 0)
	{
		float lit = mix(0.5, 1.0, ComputeShadow());
		grass.rgb *= lit;
	}

	FragColor = grass;
}
