// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility

// Edge A control points: p0, p1, p2, p3  (locations 0-3)
layout(location =  0) in vec3 i_PA0;
layout(location =  1) in vec3 i_PA1;
layout(location =  2) in vec3 i_PA2;
layout(location =  3) in vec3 i_PA3;

// Edge B control points: p0, p1, p2, p3  (locations 4-7)
layout(location =  4) in vec3 i_PB0;
layout(location =  5) in vec3 i_PB1;
layout(location =  6) in vec3 i_PB2;
layout(location =  7) in vec3 i_PB3;

layout(location =  8) in vec2 i_UV01;       // L1, L2  (along-trail UV at t=0, t=1)
layout(location =  9) in vec2 i_UVCross;    // VA, VB  (cross-trail V for edge A, B)
layout(location = 10) in vec4 i_Color;      // RGBA uint8 normalized
layout(location = 11) in vec4 i_AlphaTaper; // alpha_t0, alpha_t1, taper_t0, taper_t1 [0..1 uint8 normalized]

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;
uniform int  u_CRK;


vec3 catmullRom(vec3 p0, vec3 p1, vec3 p2, vec3 p3, float t)
{
    float t2 = t * t;
    float t3 = t2 * t;
    return 0.5 * (
          2.0 * p1
        + (-p0 + p2) * t
        + (2.0*p0 - 5.0*p1 + 4.0*p2 - p3) * t2
        + (-p0 + 3.0*p1 - 3.0*p2 + p3) * t3
    );
}


void main()
{
    int sub = gl_VertexID / 6;
    int vi  = gl_VertexID % 6;

    // 6 vertices per sub-quad (GL_TRIANGLES, no EBO):
    // tri0: 0(A,t0)  1(B,t0)  2(B,t1)
    // tri1: 3(A,t0)  4(B,t1)  5(A,t1)
    bool useB  = (vi == 1 || vi == 2 || vi == 4);
    bool useT1 = (vi == 2 || vi == 4 || vi == 5);

    float t = useT1 ? float(sub + 1) / float(u_CRK) : float(sub) / float(u_CRK);

    vec3 posA = catmullRom(i_PA0, i_PA1, i_PA2, i_PA3, t);
    vec3 posB = catmullRom(i_PB0, i_PB1, i_PB2, i_PB3, t);

    // Taper: scale each edge toward ribbon midline
    float taper  = mix(i_AlphaTaper.z, i_AlphaTaper.w, t);
    vec3  center = (posA + posB) * 0.5;
    posA = center + (posA - center) * taper;
    posB = center + (posB - center) * taper;

    vec3  pos      = useB ? posB : posA;
    float uv_along = mix(i_UV01.x, i_UV01.y, t);
    float uv_cross = useB ? i_UVCross.y : i_UVCross.x;
    float alpha    = mix(i_AlphaTaper.x, i_AlphaTaper.y, t);

    v_TexCoord  = vec2(uv_along, uv_cross);
    v_Color     = vec4(i_Color.rgb, i_Color.a * alpha);
    gl_Position = u_ViewProjection * vec4(pos, 1.0);
}
