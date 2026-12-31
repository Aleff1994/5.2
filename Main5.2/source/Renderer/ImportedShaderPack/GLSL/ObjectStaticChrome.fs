// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec2 v_TextureCoord;
in vec4 v_TerrainLight;

out vec4 FragColor;

uniform sampler2D u_MeshTexture;
uniform int u_ChromeType;


void main()
{
	// Legacy loaded the dedicated reflection maps (Chrome02/03, Chrome06, Chrome08/09, Shiny*)
	// with GL_CLAMP, whose out-of-[0,1] samples returned the black border — the reflection only
	// appeared where the chrome UV fell inside the map (the classic sweeping "blink"). GLES
	// redefines GL_CLAMP to CLAMP_TO_EDGE, which repeats the bright edge texel and washes the
	// mesh out with the chrome colour (worst at silhouettes, where the CHROME4-style UV runs far
	// outside [0,1]). Restore the black border for the types bound to those clamp maps:
	// CHROME2/3/4 (1,2,3), CHROME6 (5), CHROME8 (7), METAL (9). Types 0/4/6/8 sample the mesh's
	// own (repeat) texture and are left untouched.
	if ((u_ChromeType == 1 || u_ChromeType == 2 || u_ChromeType == 3 ||
	     u_ChromeType == 5 || u_ChromeType == 7 || u_ChromeType == 9) &&
	    (v_TextureCoord.x < 0.0 || v_TextureCoord.x > 1.0 ||
	     v_TextureCoord.y < 0.0 || v_TextureCoord.y > 1.0))
	{
		discard;
	}

	vec4 color = texture(u_MeshTexture, v_TextureCoord).rgba;

	if (color.a * v_TerrainLight.a < 0.01) 
	{
		discard;
	}
	
	// Chrome is a reflective overlay effect — shadows are applied on the base mesh
	// (Object.fs) that always renders beneath chrome, so no shadow lookup here.
	FragColor = vec4(color.rgb * v_TerrainLight.rgb, color.a * v_TerrainLight.a);
}
