// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec3 i_Position; // world-space XYZ
layout (location = 1) in vec4 i_Color;    // RGBA normalized

out vec4 v_Color;

uniform mat4 u_VP;


void main()
{
    gl_Position = u_VP * vec4(i_Position, 1.0);
    v_Color = i_Color;
}
