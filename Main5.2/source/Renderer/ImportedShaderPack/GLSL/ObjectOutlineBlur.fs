// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_Texture;
uniform vec2 u_Direction;   // (1,0) horizontal  |  (0,1) vertical
uniform vec2 u_TexelSize;   // 1.0 / (fbo_width, fbo_height)
uniform float u_BlurScale;   // multiplier for sample offsets: 1.0 = normal, 2.0 = double width

// 9-tap Gaussian (radius 4), weights normalised to 1
const float w[5] = float[](0.22703, 0.19459, 0.12162, 0.05405, 0.01621);


void main() 
{
    vec4 color = texture(u_Texture, v_TexCoord) * w[0];
	
    for (int i = 1; i < 5; i++)
	{
        vec2 off = u_Direction * u_TexelSize * float(i) * u_BlurScale;
        color += texture(u_Texture, v_TexCoord + off) * w[i];
        color += texture(u_Texture, v_TexCoord - off) * w[i];
    }
	
    FragColor = color;
}
