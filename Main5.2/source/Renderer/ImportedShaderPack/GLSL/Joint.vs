// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout(location =  0) in vec3 i_PosBL;
layout(location =  1) in vec3 i_PosBR;
layout(location =  2) in vec3 i_PosTR;
layout(location =  3) in vec3 i_PosTL;

layout(location =  4) in vec4 i_Color;

layout(location =  5) in vec2 i_UVBL;
layout(location =  6) in vec2 i_UVBR;
layout(location =  7) in vec2 i_UVTR;
layout(location =  8) in vec2 i_UVTL;

layout(location =  9) in vec4 i_Alpha;

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;


void main()
{
    // EBO indices: [0,1,2,0,2,3] => gl_VertexID is 0..3
    // BL=0  BR=1  TR=2  TL=3
    vec3 pos;
    vec2 uv;

    if (gl_VertexID == 0)      { pos = i_PosBL; uv = i_UVBL; }
    else if (gl_VertexID == 1) { pos = i_PosBR; uv = i_UVBR; }
    else if (gl_VertexID == 2) { pos = i_PosTR; uv = i_UVTR; }
    else                       { pos = i_PosTL; uv = i_UVTL; }

    float alpha_corner;
    if (gl_VertexID == 0)      alpha_corner = i_Alpha.x;
    else if (gl_VertexID == 1) alpha_corner = i_Alpha.y;
    else if (gl_VertexID == 2) alpha_corner = i_Alpha.z;
    else                       alpha_corner = i_Alpha.w;

    v_TexCoord  = uv;
    v_Color     = vec4(i_Color.rgb, i_Color.a * alpha_corner);
    gl_Position = u_ViewProjection * vec4(pos, 1.0);
}
