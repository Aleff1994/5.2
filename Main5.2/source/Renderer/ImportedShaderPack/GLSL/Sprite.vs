// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec3 i_Center;
layout (location = 1) in vec4 i_SizeRot;
layout (location = 2) in vec4 i_ColorBL;
layout (location = 3) in vec4 i_ColorBR;
layout (location = 4) in vec4 i_ColorTR;
layout (location = 5) in vec4 i_ColorTL;
layout (location = 6) in vec2 i_UVBL;
layout (location = 7) in vec2 i_UVBR;
layout (location = 8) in vec2 i_UVTR;
layout (location = 9) in vec2 i_UVTL;

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;


void main()
{
    float halfW = i_SizeRot.x;
    float halfH = i_SizeRot.y;
    float c     = i_SizeRot.z;
    float s     = i_SizeRot.w;

    // EBO indices: [0,1,2,0,2,3] => gl_VertexID is 0..3
    // BL=0: (-1,-1)  BR=1: (+1,-1)  TR=2: (+1,+1)  TL=3: (-1,+1)
    int corner = gl_VertexID;
    float sx = (corner == 1 || corner == 2) ? 1.0 : -1.0;
    float sy = (corner == 2 || corner == 3) ? 1.0 : -1.0;

    vec2 local   = vec2(sx * halfW, sy * halfH);
    vec2 rotated = vec2(local.x * c - local.y * s, local.x * s + local.y * c);

    gl_Position = u_ViewProjection * vec4(i_Center.xy + rotated, i_Center.z, 1.0);

    if (corner == 0)      { v_Color = i_ColorBL; v_TexCoord = i_UVBL; }
    else if (corner == 1) { v_Color = i_ColorBR; v_TexCoord = i_UVBR; }
    else if (corner == 2) { v_Color = i_ColorTR; v_TexCoord = i_UVTR; }
    else                  { v_Color = i_ColorTL; v_TexCoord = i_UVTL; }
}
