// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;  // R = AO factor (1.0 = no occlusion, 0.0 = fully occluded)

uniform sampler2D u_Depth;      // GL_DEPTH_COMPONENT24 or DEPTH24_STENCIL8, depth in .r
uniform sampler2D u_Noise;      // 4×4 random rotation vectors (RGB32F, REPEAT)

uniform vec3 u_Kernel[16];      // hemisphere samples in tangent space (z >= 0)

uniform mat4 u_Projection;      // for projecting samples back to screen
uniform mat4 u_ProjInverse;     // for reconstructing view-space positions

uniform vec2 u_TexelSize;       // (1/screenW, 1/screenH)
uniform vec2 u_NoiseScale;      // (screenW/4, screenH/4) — noise tiling scale

uniform float u_Radius;         // hemisphere radius in view space (tune for scene scale)
uniform float u_Bias;           // depth bias = u_Radius * biasRatio (avoids self-occlusion)
uniform float u_Strength;       // occlusion multiplier

const int KERNEL_SIZE = 16;


// Reconstruct view-space position from UV + raw depth [0,1].
vec3 ReconstructViewPos(vec2 uv)
{
    float rawDepth = texture(u_Depth, uv).r;
    vec4  ndcPos   = vec4(uv * 2.0 - 1.0, rawDepth * 2.0 - 1.0, 1.0);
    vec4  viewPos  = u_ProjInverse * ndcPos;
    return viewPos.xyz / viewPos.w;
}


void main()
{
    vec2 uv = v_TexCoord;

    // ── Early exit for sky / background ──────────────────────────────────
    float rawDepth = texture(u_Depth, uv).r;
    if (rawDepth >= 0.9999)
    {
        FragColor = vec4(1.0);
        return;
    }

    // ── Reconstruct view-space position ──────────────────────────────────
    vec3 fragPos = ReconstructViewPos(uv);

    // ── Reconstruct view-space normal from 2 neighbour depth samples ──────
    // More robust than dFdx/dFdy — avoids ANGLE/D3D y-axis inversion issues.
    vec3 posN = ReconstructViewPos(uv + vec2(0.0, u_TexelSize.y));
    vec3 posE = ReconstructViewPos(uv + vec2(u_TexelSize.x, 0.0));
    vec3 normal = normalize(cross(posE - fragPos, posN - fragPos));
    // In view space, front-facing surfaces have normal.z > 0 (toward camera).
    if (normal.z < 0.0) normal = -normal;

    // ── Build TBN with random rotation from noise texture ─────────────────
    vec3 randVec   = normalize(texture(u_Noise, uv * u_NoiseScale).rgb);
    vec3 tangent   = normalize(randVec - normal * dot(randVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN       = mat3(tangent, bitangent, normal);

    // ── Sample hemisphere ─────────────────────────────────────────────────
    float occlusion = 0.0;

    for (int i = 0; i < KERNEL_SIZE; i++)
    {
        // Transform kernel sample to view space around fragment's normal
        vec3 samplePos = fragPos + TBN * u_Kernel[i] * u_Radius;

        // Project sample to UV
        vec4 clipSample = u_Projection * vec4(samplePos, 1.0);
        vec2 sampleUV   = clamp(clipSample.xy / clipSample.w * 0.5 + 0.5, vec2(0.001), vec2(0.999));

        // Actual view-space z at the sample UV
        float sampleDepth = ReconstructViewPos(sampleUV).z;

        // Range check — attenuate distant occluders to avoid halos
        float rangeCheck = smoothstep(0.0, 1.0, u_Radius / max(abs(fragPos.z - sampleDepth), 0.001));

        // sampleDepth >= samplePos.z + bias → geometry is in front of (or at) the sample → occluded
        occlusion += (sampleDepth >= samplePos.z + u_Bias ? 1.0 : 0.0) * rangeCheck;
    }

    float ao = 1.0 - (occlusion / float(KERNEL_SIZE)) * u_Strength;
    FragColor = vec4(clamp(ao, 0.0, 1.0));
}
