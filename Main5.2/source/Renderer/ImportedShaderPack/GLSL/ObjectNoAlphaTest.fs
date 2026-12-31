// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility






in vec2 v_TextureCoord;
in vec4 v_TerrainLight;
in vec4 v_ShadowCoord0;
in vec4 v_ShadowCoord1;
in vec4 v_ShadowCoord2;
in float v_ViewDepth;

out vec4 FragColor;

uniform sampler2D u_MeshTexture;
uniform float u_LodBias;
uniform int u_ForceLod0;
uniform sampler2DShadow u_ShadowMap0;
uniform sampler2DShadow u_ShadowMap1;
uniform sampler2DShadow u_ShadowMap2;
uniform int u_LightEnable;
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
	// Warning: Branching
    if (radius <= u_TexelSize)
	{
        return (textureOffset(u_ShadowMap0, coord, ivec2(0, 0)) +
                textureOffset(u_ShadowMap0, coord, ivec2(1, 0)) +
                textureOffset(u_ShadowMap0, coord, ivec2(0, 1)) +
                textureOffset(u_ShadowMap0, coord, ivec2(1, 1))) / 4.0;
	}
	
	// Warning: Loop can be replaced
    float sum = 0.0;
	
    for (int i = 0; i < 9; ++i)
	{
        sum += texture(u_ShadowMap0, coord + vec3(k_PcfOffsets[i] * radius, 0.0));
	}
	
    return sum / 9.0;
}

float SamplePCF1(vec3 coord, float radius)
{
	// Warning: Branching
    if (radius <= u_TexelSize)
	{
        return (textureOffset(u_ShadowMap1, coord, ivec2(0, 0)) +
                textureOffset(u_ShadowMap1, coord, ivec2(1, 0)) +
                textureOffset(u_ShadowMap1, coord, ivec2(0, 1)) +
                textureOffset(u_ShadowMap1, coord, ivec2(1, 1))) / 4.0;
	}
	
	// Warning: Loop can be replaced
    float sum = 0.0;
	
    for (int i = 0; i < 9; ++i)
	{
        sum += texture(u_ShadowMap1, coord + vec3(k_PcfOffsets[i] * radius, 0.0));
	}
	
    return sum / 9.0;
}

float SamplePCF2(vec3 coord, float radius)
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
    float s2 = SamplePCF2(c2, radius);

    float blend0 = smoothstep(k_Split0 - k_BlendRange, k_Split0 + k_BlendRange, v_ViewDepth);
    float blend1 = smoothstep(k_Split1 - k_BlendRange, k_Split1 + k_BlendRange, v_ViewDepth);
    float s01 = mix(s0, s1, blend0);
    return mix(s01, s2, blend1);
}


void main()
{
    vec4 color;
	
	// u_ForceLod0 (DT_GL_SKILL_EFFECT, Wrath cast): S21 wratha01 / wratha02 load GL_NEAREST without mipmaps, sample level 0
	// Warning: Branching
    if (u_ForceLod0 != 0)
    {
        color = textureLod(u_MeshTexture, v_TextureCoord, 0.0).rgba;
    }
    else
    {
        color = texture(u_MeshTexture, v_TextureCoord, u_LodBias).rgba;
    }
	
	// ObjectNoAlphaTest (DT_GL_SKILL_EFFECT): no 0.26 alpha discard, like S21 EnableAlphaBlend (GL_ALPHA_TEST off)
	
    float lit = 1.0;
	
	// Warning: Branching
    if (u_LightEnable != 0 && u_ShadowEnable != 0)
    {
        lit = mix(0.5, 1.0, ComputeShadow());
    }
	
    FragColor = vec4(color.rgb * v_TerrainLight.rgb * lit, color.a * v_TerrainLight.a);
}
