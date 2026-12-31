// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility

layout(location = 0) in vec2 i_Pos;  // NDC position [-1,1]

out vec2 v_UV;

void main()
{
    gl_Position = vec4(i_Pos, 0.0, 1.0);
    v_UV = i_Pos * 0.5 + 0.5;
}
