// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TextureCoord;

uniform sampler2D u_MeshTexture;
uniform int u_AlphaTest;


void main()
{
	// Warning: Branching
	// Alpha-tested objects (e.g. foliage, banners): discard transparent fragments
	// so their shadow silhouette matches the visible shape, not the full mesh quad.
	// Opaque objects skip the texture fetch entirely via the uniform branch.
	if (u_AlphaTest != 0)
	{
		if (texture(u_MeshTexture, v_TextureCoord).a < 0.26)
		{
			discard;
		}
	}
}
