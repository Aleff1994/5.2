// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in int i_BoneId;        // unused in static fast-path
layout (location = 1) in int i_NormalBoneId;  // unused in static fast-path
layout (location = 2) in vec3 i_Position;
layout (location = 3) in vec2 i_TextureCoord;
layout (location = 4) in vec3 i_Normal;
// Static instance layout (replaces the bone-offset path):
//   xyz = world-space translation, w = uniform scale.
// The current static-object path on the CPU side (SetIdentityBone in AddMesh) collapses
// every bone of a NumActions==0 model to identity*scale + BodyOrigin, so a single scaled
// translation matches the existing visual behaviour without any bone-texture sampling.
layout (location = 5) in vec4 i_WorldTransform;
layout (location = 6) in vec3 i_BodyLight;
layout (location = 7) in float i_Alpha;

uniform mat4 u_MVP;
uniform mat4 u_LightVP0;
uniform mat4 u_LightVP1;
uniform mat4 u_LightVP2;
uniform vec3 u_LightPosition;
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


void main()
{
	vec3 position = i_Position * i_WorldTransform.w + i_WorldTransform.xyz;
	vec3 normal   = normalize(i_Normal);

	float luminosity = 1.0;
	if (u_LightEnable != 0)
	{
		luminosity = max(dot(normal, u_LightPosition) * 0.8 + 0.4, 0.2);
	}

	v_TextureCoord = i_TextureCoord + u_TexCoordOffset;
	v_TerrainLight = clamp(vec4(i_BodyLight, i_Alpha) * vec4(luminosity, luminosity, luminosity, 1.0), 0.0, 1.0);

	gl_Position = u_MVP * vec4(position, 1.0);

	if (u_ShadowEnable != 0)
	{
		vec3 lightDir  = normalize(u_LightPosition);
		float NoL      = clamp(dot(normal, lightDir), 0.0, 1.0);
		vec3 biasedPos = position + normal * (u_NormalOffsetScale * (1.0 - NoL));

		v_ShadowCoord0 = u_LightVP0 * vec4(biasedPos, 1.0);
		v_ShadowCoord1 = u_LightVP1 * vec4(biasedPos, 1.0);
		v_ShadowCoord2 = u_LightVP2 * vec4(biasedPos, 1.0);

		v_ViewDepth = gl_Position.w;
	}
}
