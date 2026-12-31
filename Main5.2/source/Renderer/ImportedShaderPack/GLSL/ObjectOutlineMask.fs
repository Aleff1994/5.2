// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility



uniform sampler2D u_Texture;
uniform int       u_AlphaMode; // 0=solid, 1=rgba-alpha, 2=bright(black=transparent)

in  vec2 v_TexCoord;
out vec4 FragColor;


void main()
{
    if (u_AlphaMode == 1)
    {
        if (texture(u_Texture, v_TexCoord).a < 0.1) discard;
    }
    else if (u_AlphaMode == 2)
    {
        vec3 c = texture(u_Texture, v_TexCoord).rgb;
        if (dot(c, vec3(0.299, 0.587, 0.114)) < 0.05) discard;
    }

    FragColor = vec4(1.0);
}
