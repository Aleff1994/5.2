// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_SceneTexture;
uniform vec2      u_TexelSize;       // (1.0 / screenWidth, 1.0 / screenHeight)


// ── Quality uniforms (set from C++ via SetQuality) ───────────────────────────
// u_EdgeThreshold:    relative edge threshold [0.063 High .. 0.25 Low]
// u_EdgeThresholdMin: absolute threshold for flat/dark areas [0.031 .. 0.125]
// u_SubpixelQuality:  sub-pixel aliasing removal strength [0.5 Low .. 1.0 High]
// u_Sharpness:        post-FXAA sharpening strength [0.0 off .. 1.0 max]
//
// ITERATIONS is kept constant — 12 steps gives good endpoint accuracy.

uniform float u_EdgeThreshold;
uniform float u_EdgeThresholdMin;
uniform float u_SubpixelQuality;
uniform float u_Sharpness;

const int ITERATIONS = 12;


// Perceptual luma (BT.601 coefficients, standard for FXAA)
float Luma(vec3 rgb)
{
    return dot(rgb, vec3(0.299, 0.587, 0.114));
}


void main()
{
    vec2 uv = v_TexCoord;

    // ── 1. Sample 3x3 neighbourhood luma (cross + centre) ────────────────
    // These are always computed — reused for sharpening at the end at zero cost.
    float lumaM = Luma(texture(u_SceneTexture, uv).rgb);
    float lumaN = Luma(texture(u_SceneTexture, uv + vec2( 0.0,  1.0) * u_TexelSize).rgb);
    float lumaS = Luma(texture(u_SceneTexture, uv + vec2( 0.0, -1.0) * u_TexelSize).rgb);
    float lumaE = Luma(texture(u_SceneTexture, uv + vec2( 1.0,  0.0) * u_TexelSize).rgb);
    float lumaW = Luma(texture(u_SceneTexture, uv + vec2(-1.0,  0.0) * u_TexelSize).rgb);

    // ── 2. Detect edge ────────────────────────────────────────────────────
    float lumaMin   = min(lumaM, min(min(lumaN, lumaS), min(lumaE, lumaW)));
    float lumaMax   = max(lumaM, max(max(lumaN, lumaS), max(lumaE, lumaW)));
    float lumaRange = lumaMax - lumaMin;

    bool isEdge = lumaRange >= max(u_EdgeThresholdMin, lumaMax * u_EdgeThreshold);

    // ── 3..10. FXAA (edge pixels only) ───────────────────────────────────
    vec2 finalUV = uv;

    if (isEdge)
    {
        // ── 3. Sample corners ─────────────────────────────────────────────
        float lumaNW = Luma(texture(u_SceneTexture, uv + vec2(-1.0,  1.0) * u_TexelSize).rgb);
        float lumaNE = Luma(texture(u_SceneTexture, uv + vec2( 1.0,  1.0) * u_TexelSize).rgb);
        float lumaSW = Luma(texture(u_SceneTexture, uv + vec2(-1.0, -1.0) * u_TexelSize).rgb);
        float lumaSE = Luma(texture(u_SceneTexture, uv + vec2( 1.0, -1.0) * u_TexelSize).rgb);

        float lumaVert    = lumaN + lumaS;
        float lumaHorz    = lumaE + lumaW;
        float lumaCorners = lumaNW + lumaNE + lumaSW + lumaSE;

        // ── 4. Edge orientation ───────────────────────────────────────────
        float edgeH = abs(-2.0 * lumaW + lumaNW + lumaSW)
                    + abs(-2.0 * lumaM + lumaN  + lumaS ) * 2.0
                    + abs(-2.0 * lumaE + lumaNE + lumaSE);

        float edgeV = abs(-2.0 * lumaN + lumaNW + lumaNE)
                    + abs(-2.0 * lumaM + lumaW  + lumaE ) * 2.0
                    + abs(-2.0 * lumaS + lumaSW + lumaSE);

        bool isHorizontal = (edgeH >= edgeV);

        // ── 5. Steeper gradient side ──────────────────────────────────────
        float luma1      = isHorizontal ? lumaS : lumaW;
        float luma2      = isHorizontal ? lumaN : lumaE;
        float gradient1  = abs(luma1 - lumaM);
        float gradient2  = abs(luma2 - lumaM);
        bool  is1Steeper = (gradient1 >= gradient2);

        float gradientScaled = 0.25 * max(gradient1, gradient2);
        float lumaLocalAvg   = 0.5 * (is1Steeper ? luma1 : luma2) + 0.5 * lumaM;

        // ── 6. Sub-pixel offset ───────────────────────────────────────────
        float lumaAvg         = (1.0 / 12.0) * (2.0 * (lumaVert + lumaHorz) + lumaCorners);
        float subPixelOffset1 = clamp(abs(lumaAvg - lumaM) / lumaRange, 0.0, 1.0);
        float subPixelOffset2 = (-2.0 * subPixelOffset1 + 3.0) * subPixelOffset1 * subPixelOffset1;
        float subPixelOffsetFinal = subPixelOffset2 * subPixelOffset2 * u_SubpixelQuality;

        // ── 7. Step direction and starting UV ────────────────────────────
        float stepLength = isHorizontal ? u_TexelSize.y : u_TexelSize.x;
        if (is1Steeper) stepLength = -stepLength;

        vec2 currentUV = uv;
        if (isHorizontal) currentUV.y += stepLength * 0.5;
        else              currentUV.x += stepLength * 0.5;

        vec2 offset = isHorizontal ? vec2(u_TexelSize.x, 0.0) : vec2(0.0, u_TexelSize.y);

        // ── 8. Walk along edge in both directions ─────────────────────────
        vec2 uv1 = currentUV - offset;
        vec2 uv2 = currentUV + offset;

        float lumaEnd1 = Luma(texture(u_SceneTexture, uv1).rgb) - lumaLocalAvg;
        float lumaEnd2 = Luma(texture(u_SceneTexture, uv2).rgb) - lumaLocalAvg;

        bool reached1    = abs(lumaEnd1) >= gradientScaled;
        bool reached2    = abs(lumaEnd2) >= gradientScaled;
        bool reachedBoth = reached1 && reached2;

        if (!reached1) uv1 -= offset;
        if (!reached2) uv2 += offset;

        if (!reachedBoth)
        {
            for (int i = 2; i < ITERATIONS; i++)
            {
                if (!reached1)
                {
                    lumaEnd1 = Luma(texture(u_SceneTexture, uv1).rgb) - lumaLocalAvg;
                    reached1 = abs(lumaEnd1) >= gradientScaled;
                }
                if (!reached2)
                {
                    lumaEnd2 = Luma(texture(u_SceneTexture, uv2).rgb) - lumaLocalAvg;
                    reached2 = abs(lumaEnd2) >= gradientScaled;
                }
                reachedBoth = reached1 && reached2;
                if (!reached1) uv1 -= offset;
                if (!reached2) uv2 += offset;
                if (reachedBoth) break;
            }
        }

        // ── 9. Pixel offset from endpoint distances ───────────────────────
        float dist1      = isHorizontal ? (uv.x - uv1.x) : (uv.y - uv1.y);
        float dist2      = isHorizontal ? (uv2.x - uv.x) : (uv2.y - uv.y);
        float distFinal  = min(dist1, dist2);
        float edgeLength = dist1 + dist2;
        float pixelOffset = -distFinal / edgeLength + 0.5;

        bool isLumaMSmaller   = (lumaM < lumaLocalAvg);
        bool correctVariation = ((dist1 < dist2 ? lumaEnd1 : lumaEnd2) < 0.0) != isLumaMSmaller;
        float finalOffset     = correctVariation ? pixelOffset : 0.0;
        finalOffset = max(finalOffset, subPixelOffsetFinal);

        // ── 10. Shifted UV ────────────────────────────────────────────────
        if (isHorizontal) finalUV.y += finalOffset * stepLength;
        else              finalUV.x += finalOffset * stepLength;
    }

    vec4 color = texture(u_SceneTexture, finalUV);

    // ── 11. Sharpening ────────────────────────────────────────────────────
    // Reuses lumaM and lumaN/S/E/W already sampled above — zero extra texture fetches.
    // Unsharp mask in luma space to avoid colour fringing.
    if (u_Sharpness > 0.001)
    {
        float lumaBlur  = (lumaN + lumaS + lumaE + lumaW) * 0.25;
        float sharpLuma = lumaM + (lumaM - lumaBlur) * u_Sharpness;
        float scale     = (lumaM > 0.001) ? clamp(sharpLuma / lumaM, 0.0, 2.0) : 1.0;
        color.rgb       = clamp(color.rgb * scale, 0.0, 1.0);
    }

    FragColor = color;
}
