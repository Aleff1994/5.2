// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


// Per-instance attributes (divisor=1), BL/BR/TR/TL order
layout (location = 0) in vec3 i_Corner0; // BL world-space XYZ
layout (location = 1) in vec3 i_Corner1; // BR world-space XYZ
layout (location = 2) in vec3 i_Corner2; // TR world-space XYZ
layout (location = 3) in vec3 i_Corner3; // TL world-space XYZ
layout (location = 4) in vec4 i_Color;   // RGBA normalized

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_VP;


void main()
{
    // EBO: [0,1,2,0,2,3] => gl_VertexID cycles 0..3
    // BL=0: UV(0,1)  BR=1: UV(1,1)  TR=2: UV(1,0)  TL=3: UV(0,0)
    vec3 pos;
    if      (gl_VertexID == 0) { pos = i_Corner0; v_TexCoord = vec2(0.0, 1.0); }
    else if (gl_VertexID == 1) { pos = i_Corner1; v_TexCoord = vec2(1.0, 1.0); }
    else if (gl_VertexID == 2) { pos = i_Corner2; v_TexCoord = vec2(1.0, 0.0); }
    else                        { pos = i_Corner3; v_TexCoord = vec2(0.0, 0.0); }

    gl_Position = u_VP * vec4(pos, 1.0);
    v_Color = i_Color;
}
