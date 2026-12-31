// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;
in vec4 v_Color;

out vec4 FragColor;

uniform sampler2D u_Texture;
uniform float u_PxRange;


float Median(float r, float g, float b)
{
    return max(min(r, g), min(max(r, g), b));
}

float ScreenPxRange()
{
    vec2 unit_range = vec2(u_PxRange) / vec2(textureSize(u_Texture, 0));
    vec2 screen_tex_size = vec2(1.0) / fwidth(v_TexCoord);
	
    return max(0.5 * dot(unit_range, screen_tex_size), 1.0);
}


void main()
{
    vec3 msd = texture(u_Texture, v_TexCoord).rgb;
    float sd = Median(msd.r, msd.g, msd.b);

    float screen_px_distance = ScreenPxRange() * (sd - 0.5);
    float opacity = clamp(screen_px_distance + 0.5, 0.0, 1.0);

    if (opacity < 0.01)
	{
        discard;
	}
	
    FragColor = vec4(v_Color.rgb, v_Color.a * opacity);
}
