// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in int i_BoneId;
layout (location = 1) in int i_NormalBoneId;
layout (location = 2) in vec3 i_Position;
layout (location = 3) in vec2 i_TextureCoord;
layout (location = 4) in vec3 i_Normal;
layout (location = 5) in int i_BoneOffset;
layout (location = 6) in vec3 i_BodyLight;
layout (location = 7) in float i_Alpha;

uniform mat4 u_MVP;
uniform mat4 u_LightVP0;
uniform mat4 u_LightVP1;
uniform mat4 u_LightVP2;
uniform vec3 u_LightPosition;
uniform sampler2D u_BoneTexture;
uniform sampler2D u_LightTexture;
uniform vec2 u_TexCoordOffset;
uniform int u_LightEnable;
uniform int u_ShadowEnable;
uniform float u_NormalOffsetScale;

out vec2 v_TextureCoord;
out vec4 v_TerrainLight;
out vec4 v_ShadowCoord0;
out vec4 v_ShadowCoord1;
out vec4 v_ShadowCoord2;
out float v_ViewDepth;
out float v_WorldZ;


ivec2 GetBoneTexturePoint(int offset, int index)
{
	offset += index;
	return ivec2(offset % 1024, offset / 1024);
}

mat4 GetBoneMatrix(int offset)
{
	offset *= 3;
	vec4 row1 = texelFetch(u_BoneTexture, GetBoneTexturePoint(offset, 0), 0);
	vec4 row2 = texelFetch(u_BoneTexture, GetBoneTexturePoint(offset, 1), 0);
	vec4 row3 = texelFetch(u_BoneTexture, GetBoneTexturePoint(offset, 2), 0);
	return mat4(row1, row2, row3, vec4(0.0, 0.0, 0.0, 1.0));
}

vec3 PositionTransform(vec3 in1, mat4 in2)
{
    return vec3(dot(in1, in2[0].xyz) + in2[0].w,
                dot(in1, in2[1].xyz) + in2[1].w,
                dot(in1, in2[2].xyz) + in2[2].w);
}

vec3 NormalTransform(vec3 in1, mat4 in2)
{
    return vec3(dot(in1, in2[0].xyz),
                dot(in1, in2[1].xyz),
                dot(in1, in2[2].xyz));
}


void main()
{
	mat4 matrix = GetBoneMatrix(i_BoneOffset + i_BoneId);
	mat4 normal_matrix = GetBoneMatrix(i_BoneOffset + i_NormalBoneId);
	vec3 position = PositionTransform(i_Position, matrix);
	vec3 normal = normalize(NormalTransform(i_Normal, normal_matrix));
	
	// Warning: Branching
	float luminosity = 1.0;
	
	if (u_LightEnable != 0)
	{
		luminosity = max(dot(normal, u_LightPosition) * 0.8 + 0.4, 0.2);
	}
	
	v_TextureCoord = i_TextureCoord + u_TexCoordOffset;
	v_TerrainLight = clamp(vec4(i_BodyLight, i_Alpha) * vec4(luminosity, luminosity, luminosity, 1.0), 0.0, 1.0);
	
	gl_Position = u_MVP * vec4(position, 1.0);
	v_WorldZ = position.z;
	
	// Warning: Branching
	if (u_ShadowEnable != 0)
	{
		vec3 lightDir   = normalize(u_LightPosition);
		float NoL       = clamp(dot(normal, lightDir), 0.0, 1.0);
		vec3 biasedPos  = position + normal * (u_NormalOffsetScale * (1.0 - NoL));

		v_ShadowCoord0 = u_LightVP0 * vec4(biasedPos, 1.0);
		v_ShadowCoord1 = u_LightVP1 * vec4(biasedPos, 1.0);
		v_ShadowCoord2 = u_LightVP2 * vec4(biasedPos, 1.0);

		v_ViewDepth  = gl_Position.w;
	}
}
