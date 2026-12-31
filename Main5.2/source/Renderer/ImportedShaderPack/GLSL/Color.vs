// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec2 i_Position;
layout (location = 1) in vec4 i_Color;

out vec4 v_Color;

uniform mat4 u_Projection;


void main()
{
    gl_Position = u_Projection * vec4(i_Position, 0.0, 1.0);
    v_Color = i_Color;
}
