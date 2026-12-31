// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_AOTexture;
uniform vec2      u_TexelSize;
uniform vec2      u_Direction;  // (1,0) horizontal  /  (0,1) vertical


// 4-tap Gaussian weights (sigma ≈ 1.0): centre not included here,
// samples at ±1 and ±2 pixels along the blur direction.
const float W0 = 0.3829;   // weight at ±1
const float W1 = 0.1353;   // weight at ±2
const float W_SUM = 1.0 + 2.0 * W0 + 2.0 * W1;


void main()
{
    vec2 step = u_TexelSize * u_Direction;

    float ao = texture(u_AOTexture, v_TexCoord).r;
    ao += texture(u_AOTexture, v_TexCoord + step * 1.0).r * W0;
    ao += texture(u_AOTexture, v_TexCoord - step * 1.0).r * W0;
    ao += texture(u_AOTexture, v_TexCoord + step * 2.0).r * W1;
    ao += texture(u_AOTexture, v_TexCoord - step * 2.0).r * W1;

    FragColor = vec4(ao / W_SUM);
}
