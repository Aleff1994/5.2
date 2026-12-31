// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;

out vec4 FragColor;

uniform sampler2D u_Texture;
uniform vec3 u_Color;
uniform float u_Alpha;
uniform int u_ClampDiscard;


void main()
{
	// Same rule as ObjectChrome.fs: the clamp reflection maps (CHROME2/3/4, CHROME6, CHROME8, METAL) show only where the
	// chrome UV falls inside the map; outside it the legacy GL_CLAMP border was black.
	if (u_ClampDiscard != 0 &&
	    (v_TexCoord.x < 0.0 || v_TexCoord.x > 1.0 || v_TexCoord.y < 0.0 || v_TexCoord.y > 1.0))
	{
		discard;
	}

	vec4 color = texture(u_Texture, v_TexCoord);

	if (color.a * u_Alpha < 0.01)
	{
		discard;
	}

	FragColor = vec4(color.rgb * u_Color, color.a * u_Alpha);
}
