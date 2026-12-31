// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout(location =  0) in vec3 i_PosBL;
layout(location =  1) in vec3 i_PosBR;
layout(location =  2) in vec3 i_PosTR;
layout(location =  3) in vec3 i_PosTL;

layout(location =  4) in vec4 i_ColorBL;
layout(location =  5) in vec4 i_ColorBR;
layout(location =  6) in vec4 i_ColorTR;
layout(location =  7) in vec4 i_ColorTL;

layout(location =  8) in vec2 i_UVBL;
layout(location =  9) in vec2 i_UVBR;
layout(location = 10) in vec2 i_UVTR;
layout(location = 11) in vec2 i_UVTL;

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;


void main()
{
    // EBO indices: [0,1,2,0,2,3] => gl_VertexID is 0..3
    // BL=0  BR=1  TR=2  TL=3
    vec3 pos;
    vec4 col;
    vec2 uv;

    if (gl_VertexID == 0)      { pos = i_PosBL; col = i_ColorBL; uv = i_UVBL; }
    else if (gl_VertexID == 1) { pos = i_PosBR; col = i_ColorBR; uv = i_UVBR; }
    else if (gl_VertexID == 2) { pos = i_PosTR; col = i_ColorTR; uv = i_UVTR; }
    else                       { pos = i_PosTL; col = i_ColorTL; uv = i_UVTL; }

    v_TexCoord  = uv;
    v_Color     = col;
    gl_Position = u_ViewProjection * vec4(pos, 1.0);
}
