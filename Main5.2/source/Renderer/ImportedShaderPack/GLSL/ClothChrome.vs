// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec3 i_Position;
layout (location = 1) in vec2 i_TexCoord;

out vec2 v_TexCoord;

uniform mat4 u_MVP;


void main()
{
	// The chrome UV is computed on the CPU from the cloth normals (same formulas as ObjectChrome.vs).
	v_TexCoord = i_TexCoord;
	gl_Position = u_MVP * vec4(i_Position, 1.0);
}
