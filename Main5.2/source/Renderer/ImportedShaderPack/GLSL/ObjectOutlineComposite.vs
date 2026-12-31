// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout(location = 0) in vec2 i_Position;
layout(location = 1) in vec2 i_TexCoord;


out vec2 v_TexCoord;


void main() 
{
    v_TexCoord  = i_TexCoord;
    gl_Position = vec4(i_Position, 0.0, 1.0);
}
