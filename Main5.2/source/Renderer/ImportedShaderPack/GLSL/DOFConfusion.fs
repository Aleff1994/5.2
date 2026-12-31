// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_SceneTexture;
uniform sampler2D u_DepthTexture;
uniform mat4      u_Projection;
uniform float     u_FocalDistance;  // view-space distance to focal plane (used when u_AutoFocus == 0)
uniform float     u_FocalRange;     // half-width of in-focus zone
uniform float     u_NearMaxBlur;    // max CoC for near field [0..1]
uniform float     u_NearBlurRange;  // distance over which near blur grows from 0 to max
uniform float     u_FarMaxBlur;     // max CoC for far field  [0..1]
uniform float     u_FarBlurRange;   // distance over which far blur grows from 0 to max
uniform int       u_NearEnabled;    // 1 = blur near field
uniform int       u_FarEnabled;     // 1 = blur far field
uniform int       u_AutoFocus;      // 1 = derive focal distance from center pixel depth


// Linearize a raw depth buffer value to view-space distance.
// Extracts near/far from the projection matrix directly so no extra uniforms are needed.
//   proj[2][2] = -(f+n)/(f-n)   proj[3][2] = -2*f*n/(f-n)
float LinearizeDepth(float rawDepth)
{
    float z_ndc = rawDepth * 2.0 - 1.0;
    return u_Projection[3][2] / (z_ndc + u_Projection[2][2]);
}

// Compute Circle of Confusion factor [0..1] for a given linear depth.
// Positive CoC = far field, negative CoC = near field (sign used to pick limit).
float ComputeCoC(float linearDepth, float focalDistance)
{
    float delta = linearDepth - focalDistance;

    if (delta < -u_FocalRange)
    {
        // Near field: object is closer than focal plane
        if (u_NearEnabled == 0) return 0.0;
        float t = clamp((-delta - u_FocalRange) / u_NearBlurRange, 0.0, 1.0);
        return -smoothstep(0.0, 1.0, t) * u_NearMaxBlur;   // negative = near
    }

    if (delta > u_FocalRange)
    {
        // Far field: object is farther than focal plane
        if (u_FarEnabled == 0) return 0.0;
        float t = clamp((delta - u_FocalRange) / u_FarBlurRange, 0.0, 1.0);
        return smoothstep(0.0, 1.0, t) * u_FarMaxBlur;     // positive = far
    }

    return 0.0;  // inside focal range: sharp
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

    float rawDepth = texture(u_DepthTexture, v_TexCoord).r;

    // Sky / far clip: no blur
    if (rawDepth >= 0.9999)
    {
        //FragColor = vec4(texture(u_SceneTexture, v_TexCoord).rgb, 0.0);
		FragColor = vec4(texture(u_SceneTexture, v_TexCoord).rgb, u_FarEnabled != 0 ? u_FarMaxBlur : 0.0);
        return;
    }

    float linearDepth = LinearizeDepth(rawDepth);
    float coc         = ComputeCoC(linearDepth, focalDistance);   // [-NearMaxBlur .. +FarMaxBlur]

    vec3 color = texture(u_SceneTexture, v_TexCoord).rgb;

    // Store abs(coc) in alpha so the blur shader can read blur strength.
    // Sign information is recovered at composite time from depth.
    FragColor = vec4(color, abs(coc));
}
