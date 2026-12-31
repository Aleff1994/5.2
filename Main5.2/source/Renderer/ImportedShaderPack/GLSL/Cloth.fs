// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;

out vec4 FragColor;

uniform sampler2D u_Texture;
uniform vec3 u_Color;
uniform float u_AlphaThreshold;


void main()
{
	vec4 texColor = texture(u_Texture, v_TexCoord);
	if (texColor.a < u_AlphaThreshold)
		discard;
	FragColor = vec4(texColor.rgb * u_Color, texColor.a);
}
