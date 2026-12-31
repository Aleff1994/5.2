// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_SourceTexture;  // RGBA: RGB = color, A = CoC (abs value)
uniform vec2      u_TexelSize;
uniform vec2      u_Direction;
uniform int       u_SampleCount;    // 4 (Low) or 8 (Medium / High)


void main()
{
    vec4  center     = texture(u_SourceTexture, v_TexCoord);
    float centerCoC  = center.a;

    vec3  colorSum  = center.rgb;
    float weightSum = 1.0;

    for (int i = 1; i <= u_SampleCount; i++)
    {
        float fi = float(i);

        // Linear falloff — cheap Gaussian approximation
        float w = 1.0 - fi / float(u_SampleCount + 1);

        // Scale offset by center CoC so in-focus pixels produce no spread
        vec2 offset = u_Direction * u_TexelSize * fi * 2.0 * centerCoC;

        vec4 sP = texture(u_SourceTexture, v_TexCoord + offset);
        vec4 sN = texture(u_SourceTexture, v_TexCoord - offset);

        // Only allow pixels with their own blur to contribute.
        // Sharp pixels (CoC ~ 0) get near-zero weight, preventing them from
        // contaminating blurry neighbours and causing halos.
        float wP = w * sP.a;
        float wN = w * sN.a;

        colorSum  += sP.rgb * wP + sN.rgb * wN;
        weightSum += wP + wN;
    }

    FragColor = vec4(colorSum / weightSum, centerCoC);
}
