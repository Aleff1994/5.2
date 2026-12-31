// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_SceneTexture;   // original full-res scene color
uniform sampler2D u_BlurTexture;    // blurred result (blur-res, upsampled by GL_LINEAR)
uniform sampler2D u_DepthTexture;   // scene depth (full-res)
uniform mat4      u_Projection;
uniform float     u_FocalDistance;
uniform float     u_FocalRange;
uniform float     u_NearMaxBlur;
uniform float     u_NearBlurRange;
uniform float     u_FarMaxBlur;
uniform float     u_FarBlurRange;
uniform int       u_NearEnabled;
uniform int       u_FarEnabled;
uniform int       u_AutoFocus;      // 1 = derive focal distance from center pixel depth


float LinearizeDepth(float rawDepth)
{
    float z_ndc = rawDepth * 2.0 - 1.0;
    return u_Projection[3][2] / (z_ndc + u_Projection[2][2]);
}

float ComputeCoC(float linearDepth, float focalDistance)
{
    float delta = linearDepth - focalDistance;

    if (delta < -u_FocalRange)
    {
        if (u_NearEnabled == 0) return 0.0;
        float t = clamp((-delta - u_FocalRange) / u_NearBlurRange, 0.0, 1.0);
        return smoothstep(0.0, 1.0, t) * u_NearMaxBlur;
    }

    if (delta > u_FocalRange)
    {
        if (u_FarEnabled == 0) return 0.0;
        float t = clamp((delta - u_FocalRange) / u_FarBlurRange, 0.0, 1.0);
        return smoothstep(0.0, 1.0, t) * u_FarMaxBlur;
    }

    return 0.0;
}


void main()
{
    float focalDistance = u_FocalDistance;
    if (u_AutoFocus != 0)
    {
        float centerRaw = texture(u_DepthTexture, vec2(0.5, 0.5)).r;
        if (centerRaw < 0.9999)
            focalDistance = LinearizeDepth(centerRaw);
    }

    vec3  sharp    = texture(u_SceneTexture, v_TexCoord).rgb;
    vec3  blurred  = texture(u_BlurTexture,  v_TexCoord).rgb;

    float rawDepth = texture(u_DepthTexture, v_TexCoord).r;

    // Sky / far clip: no geometry, treat as maximum far blur
    if (rawDepth >= 0.9999)
    {
        float coc = u_FarEnabled != 0 ? u_FarMaxBlur : 0.0;
        FragColor = vec4(mix(sharp, blurred, coc), 1.0);
        return;
    }

    float linearDepth = LinearizeDepth(rawDepth);
    float coc         = ComputeCoC(linearDepth, focalDistance);

    // Hard cutoff: fully sharp pixels never blend with the blurred texture.
    // This eliminates residual halo bleed at the edges of in-focus objects.
    if (coc < 0.02)
    {
        FragColor = vec4(sharp, 1.0);
        return;
    }

    FragColor = vec4(mix(sharp, blurred, coc), 1.0);
}
