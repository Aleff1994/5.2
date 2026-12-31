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
uniform sampler2D u_BoneTexture;
uniform sampler2D u_LightTexture;
uniform sampler2D u_MeshTexture;
uniform float u_Time;
uniform vec2 u_TexCoordOffset;
uniform int u_ChromeType;

out vec2 v_TextureCoord;
out vec4 v_TerrainLight;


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
	vec3 n = normalize(NormalTransform(i_Normal, normal_matrix));

	// Wave values matching old BMD::Transform formulas exactly
	float wave  = mod(u_Time, 10000.0) * 0.0001;           // (int)WorldTime%10000 * 0.0001f
	float wave2 = mod(u_Time, 5000.0) * 0.00024 - 0.4;     // (int)WorldTime%5000 * 0.00024f - 0.4f

	vec2 tc;

	// UV formula per chrome type — matches BMD::Transform g_chrome[] computation
	// and the glTexCoord2f calls in the old BMD::RenderMesh vertex loop.
	// Only CHROME4, CHROME8, OIL add BlendMeshTexCoordU/V (u_TexCoordOffset).
	if (u_ChromeType == 1)
	{
		// CHROME2: (Nz+Nx)*0.8 + wave2*2, (Ny+Nx)*1.0 + wave2*3
		tc = vec2((n.z + n.x) * 0.8 + wave2 * 2.0,
		          (n.y + n.x) * 1.0 + wave2 * 3.0);
	}
	else if (u_ChromeType == 2)
	{
		// CHROME3: dot(N, LightVector), 1 - dot(N, LightVector)
		// LightVector = {0, -0.1, -0.8} (static const in BMD.cpp)
		const vec3 LV = vec3(0.0, -0.1, -0.8);
		float d = dot(n, LV);
		tc = vec2(d, 1.0 - d);
	}
	else if (u_ChromeType == 3)
	{
		// CHROME4: uses L = {cos(t*0.001), sin(t*0.002), 1}
		// g_chrome[j][0] = dot(N,L) + Ny*0.5 + L.y*3
		// g_chrome[j][1] = 1 - dot(N,L) - Nz*0.5 - Wave*3
		// glTexCoord adds BlendMeshTexCoordU/V
		vec3 L = vec3(cos(u_Time * 0.001), sin(u_Time * 0.002), 1.0);
		float d = dot(n, L);
		tc = vec2(d + n.y * 0.5 + L.y * 3.0,
		          1.0 - d - n.z * 0.5 - wave * 3.0)
		     + u_TexCoordOffset;
	}
	else if (u_ChromeType == 4)
	{
		// CHROME5: uses L = {cos(t*0.001), sin(t*0.002), 1}
		// g_chrome[j][0] = dot(N,L) + Ny*3 + L.y*5
		// g_chrome[j][1] = 1 - dot(N,L) - Nz*2.5 - Wave
		// glTexCoord uses RENDER_CHROME case (no offset)
		vec3 L = vec3(cos(u_Time * 0.001), sin(u_Time * 0.002), 1.0);
		float d = dot(n, L);
		tc = vec2(d + n.y * 3.0 + L.y * 5.0,
		          1.0 - d - n.z * 2.5 - wave);
	}
	else if (u_ChromeType == 5)
	{
		// CHROME6: (Nz+Nx)*0.8 + wave2*2 for both U and V
		float v = (n.z + n.x) * 0.8 + wave2 * 2.0;
		tc = vec2(v, v);
	}
	else if (u_ChromeType == 6)
	{
		// CHROME7: (Nz+Nx)*0.8 + WorldTime*0.00006 for both U and V
		float v = (n.z + n.x) * 0.8 + u_Time * 0.00006;
		tc = vec2(v, v);
	}
	else if (u_ChromeType == 7)
	{
		// CHROME8: Nx, Ny + BlendMeshTexCoordU/V
		tc = vec2(n.x, n.y) + u_TexCoordOffset;
	}
	else if (u_ChromeType == 8)
	{
		// OIL: g_chrome * original_texcoord + offset
		// g_chrome[j] = {Nx, Ny}
		tc = vec2(n.x * i_TextureCoord.x + u_TexCoordOffset.x,
		          n.y * i_TextureCoord.y + u_TexCoordOffset.y);
	}
	else if (u_ChromeType == 9)
	{
		// METAL (else branch in old code): static offsets, no wave
		tc = vec2(n.z * 0.5 + 0.2, n.y * 0.5 + 0.5);
	}
	else
	{
		// CHROME (basic, type 0) and default
		// g_chrome[j][0] = Nz*0.5 + Wave, g_chrome[j][1] = Ny*0.5 + Wave*2
		// glTexCoord: no BlendMeshTexCoordU/V offset
		tc = vec2(n.z * 0.5 + wave, n.y * 0.5 + wave * 2.0);
	}

	v_TextureCoord = tc;

	// Chrome color is flat BodyLight — no directional lighting.
	// Old code: glColor3fv(BodyLight) for ALL chrome types (no IntensityTransform).
	v_TerrainLight = vec4(i_BodyLight, i_Alpha);

	gl_Position = u_MVP * vec4(position, 1.0);
}
