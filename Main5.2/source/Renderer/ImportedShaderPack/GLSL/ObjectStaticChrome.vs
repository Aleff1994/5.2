// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in int i_BoneId;        // unused in static fast-path
layout (location = 1) in int i_NormalBoneId;  // unused in static fast-path
layout (location = 2) in vec3 i_Position;
layout (location = 3) in vec2 i_TextureCoord;
layout (location = 4) in vec3 i_Normal;
layout (location = 5) in vec4 i_WorldTransform; // xyz = translation, w = uniform scale
layout (location = 6) in vec3 i_BodyLight;
layout (location = 7) in float i_Alpha;

uniform mat4 u_MVP;
uniform vec3 u_LightPosition;
uniform sampler2D u_LightTexture;
uniform sampler2D u_MeshTexture;
uniform float u_Time;
uniform vec2 u_TexCoordOffset;
uniform int u_ChromeType;

out vec2 v_TextureCoord;
out vec4 v_TerrainLight;


void main()
{
	vec3 position = i_Position * i_WorldTransform.w + i_WorldTransform.xyz;
	vec3 n        = normalize(i_Normal);

	float wave  = mod(u_Time, 10000.0) * 0.0001;
	float wave2 = mod(u_Time, 5000.0) * 0.00024 - 0.4;

	vec2 tc;

	if (u_ChromeType == 1)
	{
		tc = vec2((n.z + n.x) * 0.8 + wave2 * 2.0,
		          (n.y + n.x) * 1.0 + wave2 * 3.0);
	}
	else if (u_ChromeType == 2)
	{
		const vec3 LV = vec3(0.0, -0.1, -0.8);
		float d = dot(n, LV);
		tc = vec2(d, 1.0 - d);
	}
	else if (u_ChromeType == 3)
	{
		vec3 L = vec3(cos(u_Time * 0.001), sin(u_Time * 0.002), 1.0);
		float d = dot(n, L);
		tc = vec2(d + n.y * 0.5 + L.y * 3.0,
		          1.0 - d - n.z * 0.5 - wave * 3.0)
		     + u_TexCoordOffset;
	}
	else if (u_ChromeType == 4)
	{
		vec3 L = vec3(cos(u_Time * 0.001), sin(u_Time * 0.002), 1.0);
		float d = dot(n, L);
		tc = vec2(d + n.y * 3.0 + L.y * 5.0,
		          1.0 - d - n.z * 2.5 - wave);
	}
	else if (u_ChromeType == 5)
	{
		float v = (n.z + n.x) * 0.8 + wave2 * 2.0;
		tc = vec2(v, v);
	}
	else if (u_ChromeType == 6)
	{
		float v = (n.z + n.x) * 0.8 + u_Time * 0.00006;
		tc = vec2(v, v);
	}
	else if (u_ChromeType == 7)
	{
		tc = vec2(n.x, n.y) + u_TexCoordOffset;
	}
	else if (u_ChromeType == 8)
	{
		tc = vec2(n.x * i_TextureCoord.x + u_TexCoordOffset.x,
		          n.y * i_TextureCoord.y + u_TexCoordOffset.y);
	}
	else if (u_ChromeType == 9)
	{
		tc = vec2(n.z * 0.5 + 0.2, n.y * 0.5 + 0.5);
	}
	else
	{
		tc = vec2(n.z * 0.5 + wave, n.y * 0.5 + wave * 2.0);
	}

	v_TextureCoord = tc;
	v_TerrainLight = vec4(i_BodyLight, i_Alpha);

	gl_Position = u_MVP * vec4(position, 1.0);
}
