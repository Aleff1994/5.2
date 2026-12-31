// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in  vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D u_AOTexture;


// Outputs the AO factor as an RGB grey value.
// Rendered onto the scene FBO with blend func (GL_ZERO, GL_SRC_COLOR):
//   scene_result = scene_color * ao_grey
void main()
{
    float ao = texture(u_AOTexture, v_TexCoord).r;
    FragColor = vec4(ao, ao, ao, 1.0);
}
