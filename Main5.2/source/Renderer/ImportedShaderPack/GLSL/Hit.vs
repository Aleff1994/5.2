// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout (location = 0) in vec3 i_Center;
layout (location = 1) in vec2 i_HalfSize;
layout (location = 2) in vec4 i_Color;
layout (location = 3) in vec4 i_UVRect;

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;


void main()
{
    // BL=0: (-1,-1)  BR=1: (+1,-1)  TR=2: (+1,+1)  TL=3: (-1,+1)
    int corner = gl_VertexID;
    float sx = (corner == 1 || corner == 2) ? 1.0 : -1.0;
    float sy = (corner == 2 || corner == 3) ? 1.0 : -1.0;

    gl_Position = u_ViewProjection * vec4(i_Center.xy + vec2(sx * i_HalfSize.x, sy * i_HalfSize.y), i_Center.z, 1.0);

    // i_UVRect = (u0, v0, u1, v1)
    // BL: (u0,v1)  BR: (u1,v1)  TR: (u1,v0)  TL: (u0,v0)
    v_TexCoord = vec2(
        (sx > 0.0) ? i_UVRect.z : i_UVRect.x,
        (sy > 0.0) ? i_UVRect.y : i_UVRect.w
    );
    v_Color = i_Color;
}
