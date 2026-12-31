// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TexCoord;
in vec4 v_Color;

out vec4 FragColor;

uniform sampler2D u_Texture;
uniform int       u_AlphaFuncEnable;
uniform float     u_AlphaFuncRef;


void main()
{
    vec4 col = texture(u_Texture, v_TexCoord) * v_Color;

    if (u_AlphaFuncEnable != 0 && col.a <= u_AlphaFuncRef) discard;

    FragColor = col;
}
