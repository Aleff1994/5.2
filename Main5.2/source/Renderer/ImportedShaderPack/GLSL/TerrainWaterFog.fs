// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility



in vec2 v_UV;
out vec4 FragColor;

uniform sampler2D u_Depth;
uniform mat4 u_ViewProjInverse;
uniform float u_WaterSurfaceZ;
uniform float u_FogDensity;
uniform vec3  u_WaterColor;  // color objects fade toward at depth
uniform int   u_Pass;        // 0 = multiply pass, 1 = additive water-color pass


void main()
{
    float rawDepth = texture(u_Depth, v_UV).r;

    // Sky / background — no fog
    if (rawDepth >= 0.9999)
    {
        FragColor = (u_Pass == 0) ? vec4(1.0) : vec4(0.0);
        return;
    }

    // Reconstruct world-space position from depth
    vec4 ndc      = vec4(v_UV * 2.0 - 1.0, rawDepth * 2.0 - 1.0, 1.0);
    vec4 worldPos = u_ViewProjInverse * ndc;
    worldPos.xyz /= worldPos.w;

    // Depth below water surface (positive = underwater)
    float depth_below = max(u_WaterSurfaceZ - worldPos.z, 0.0);

    // Per-channel absorption: red fastest, blue slowest (realistic water optics)
    float fog_r = exp(-u_FogDensity * 3.0 * depth_below);
    float fog_g = exp(-u_FogDensity * 1.8 * depth_below);
    float fog_b = exp(-u_FogDensity * 1.2 * depth_below);

    if (u_Pass == 0)
    {
        // Pass 1 — multiplicative: scene *= fog  (blend: GL_ZERO, GL_SRC_COLOR)
        FragColor = vec4(fog_r, fog_g, fog_b, 1.0);
    }
    else
    {
        // Pass 2 — additive water color: scene += water_color * (1-fog)  (blend: GL_ONE, GL_ONE)
        // Combined result: mix(water_color, scene, fog)  — objects fade INTO water color
        FragColor = vec4(
            u_WaterColor.r * (1.0 - fog_r),
            u_WaterColor.g * (1.0 - fog_g),
            u_WaterColor.b * (1.0 - fog_b),
            0.0);
    }
}
