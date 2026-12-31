// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility


layout(location =  0) in vec3 i_Pos0;
layout(location =  1) in vec3 i_Pos1;
layout(location =  2) in vec3 i_Pos2;
layout(location =  3) in vec3 i_Pos3;

layout(location =  4) in vec4 i_Color0;
layout(location =  5) in vec4 i_Color1;
layout(location =  6) in vec4 i_Color2;
layout(location =  7) in vec4 i_Color3;

layout(location =  8) in vec2 i_UV0;
layout(location =  9) in vec2 i_UV1;
layout(location = 10) in vec2 i_UV2;
layout(location = 11) in vec2 i_UV3;

out vec2 v_TexCoord;
out vec4 v_Color;

uniform mat4 u_ViewProjection;


void main()
{
    // EBO indices: [0,1,2,0,2,3] => gl_VertexID is 0..3, matches the legacy
    // GL_TRIANGLE_FAN vertex order (p1[j], p2[j], p2[j+1], p1[j+1]).
    vec3 pos;
    vec2 uv;
    vec4 color;

    if (gl_VertexID == 0)      { pos = i_Pos0; uv = i_UV0; color = i_Color0; }
    else if (gl_VertexID == 1) { pos = i_Pos1; uv = i_UV1; color = i_Color1; }
    else if (gl_VertexID == 2) { pos = i_Pos2; uv = i_UV2; color = i_Color2; }
    else                       { pos = i_Pos3; uv = i_UV3; color = i_Color3; }

    v_TexCoord  = uv;
    v_Color     = color;
    gl_Position = u_ViewProjection * vec4(pos, 1.0);
}
