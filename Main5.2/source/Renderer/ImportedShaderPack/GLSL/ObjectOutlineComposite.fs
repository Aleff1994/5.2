// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_BlurredMask;    // RGBA — one channel per colour group
uniform sampler2D u_OriginalMask;   // RGBA — one channel per colour group
uniform vec3 u_OutlineColor;
uniform float u_Intensity;
uniform float u_Alpha;


void main() 
{
    float blurred  = texture(u_BlurredMask,  v_TexCoord).r;
    float original = texture(u_OriginalMask, v_TexCoord).r;

    float outside = 1.0 - step(0.5, original);
    float halo    = clamp(blurred * u_Intensity, 0.0, 1.0) * outside * u_Alpha;

    FragColor = vec4(u_OutlineColor, halo);
}
