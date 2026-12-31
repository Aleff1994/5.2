// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;

uniform sampler2D u_Texture;
uniform float u_AlphaThreshold;


void main()
{
	if (u_AlphaThreshold > 0.0 && texture(u_Texture, v_TexCoord).a < u_AlphaThreshold)
		discard;
}
