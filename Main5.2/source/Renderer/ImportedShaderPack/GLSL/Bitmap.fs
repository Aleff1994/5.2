// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;
in vec4 v_Color;

out vec4 FragColor;

uniform sampler2D u_Texture;


void main()
{
	if (v_Color.a < 0.01) discard;

    FragColor = texture(u_Texture, v_TexCoord) * v_Color;
}
