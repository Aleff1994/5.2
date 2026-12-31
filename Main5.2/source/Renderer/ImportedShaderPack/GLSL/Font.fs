// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;
in vec4 v_Color;

out vec4 FragColor;

uniform sampler2D u_Texture;


void main()
{
    float alpha = texture(u_Texture, v_TexCoord).r;
    FragColor = vec4(v_Color.rgb, v_Color.a * alpha);
}
