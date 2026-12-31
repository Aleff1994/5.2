// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout(location = 0) in int   i_BoneId;
layout(location = 2) in vec3  i_Position;
layout(location = 3) in vec2  i_TexCoord;
layout(location = 5) in int   i_BoneOffset;

uniform mat4      u_MVP;
uniform sampler2D u_BoneTexture;

out vec2 v_TexCoord;


ivec2 BoneTex(int offset)
{
    return ivec2(offset % 1024, offset / 1024);
}

mat4 GetBoneMatrix(int base)
{
    int o = base * 3;
    vec4 r0 = texelFetch(u_BoneTexture, BoneTex(o),     0);
    vec4 r1 = texelFetch(u_BoneTexture, BoneTex(o + 1), 0);
    vec4 r2 = texelFetch(u_BoneTexture, BoneTex(o + 2), 0);
    return mat4(r0, r1, r2, vec4(0.0, 0.0, 0.0, 1.0));
}


void main()
{
    mat4 m = GetBoneMatrix(i_BoneOffset + i_BoneId);

    vec3 pos = vec3(dot(i_Position, m[0].xyz) + m[0].w,
                    dot(i_Position, m[1].xyz) + m[1].w,
                    dot(i_Position, m[2].xyz) + m[2].w);

    gl_Position = u_MVP * vec4(pos, 1.0);
    v_TexCoord  = i_TexCoord;
}
