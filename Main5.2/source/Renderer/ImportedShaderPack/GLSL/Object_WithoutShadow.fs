// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility






in vec2 v_TextureCoord;
in vec4 v_TerrainLight;
in vec4 v_ShadowCoord;
in float v_ViewDepth;

out vec4 FragColor;

uniform sampler2D u_MeshTexture;
uniform sampler2DShadow u_ShadowMap;
uniform int u_LightEnable;


// ─── DoF-like shadow softness ────────────────────────────────────────────────
// Hybrid PCF:
//   blurT = 0  (near, v_ViewDepth ≤ k_SharpDist):
//       textureOffset 3×3 with integer offsets — optimal hardware 2×2 PCF at
//       exact texel-centre positions.  Same quality as the original shader.
//
//   blurT = 1  (far, v_ViewDepth ≥ k_BlurDist):
//       Poisson-disk texture() — irregular sample positions, no grid artefact.
//
//   In between: smooth mix of both.
//
// Calibrated for MU Online (1 tile = 100 wu):
//   foreground ~500-1500 wu, character ~1750 wu, background ~3000+ wu.
// ─────────────────────────────────────────────────────────────────────────────
const float      k_SharpDist = 2000.0;
const float      k_BlurDist  = 5000.0;
const float      k_MaxSpread = 5.0;
const float k_TexelSize = 1.0 / 4096.0;

const vec2 k_Poisson[4] = vec2[4](
	vec2(-0.7071,  0.7071),
	vec2( 0.7071,  0.7071),
	vec2(-0.7071, -0.7071),
	vec2( 0.7071, -0.7071)
);


float ShadowPCF(vec4 shadowCoord)
{
	vec3 coord = shadowCoord.xyz / shadowCoord.w;
	coord = coord * 0.5 + 0.5;

	if (coord.x < 0.001 || coord.x > 0.999 || coord.y < 0.001 || coord.y > 0.999 || coord.z >= 1.0)
		return 1.0;

	coord.z -= 0.0008;

	float blurT = smoothstep(k_SharpDist, k_BlurDist, v_ViewDepth);

	// Sharp: textureOffset 2×2, integer offsets — optimal hardware PCF.
	// Always computed; the mix below weights it to 1.0 at blurT=0.
	float sharp =
		(textureOffset(u_ShadowMap, coord, ivec2(0, 0)) +
		 textureOffset(u_ShadowMap, coord, ivec2(1, 0)) +
		 textureOffset(u_ShadowMap, coord, ivec2(0, 1)) +
		 textureOffset(u_ShadowMap, coord, ivec2(1, 1))) / 4.0;

	if (blurT <= 0.0)
		return sharp;

	// Blurry: Poisson 4-point disk, spread grows with blurT.
	// mix() with sharp ensures: no double shadow (sharp anchors the correct
	// shadow at centre) and no abrupt transition at the zone boundary.
	float spread = k_TexelSize * k_MaxSpread * blurT;
	float blurry = 0.0;

	for (int i = 0; i < 4; ++i)
		blurry += texture(u_ShadowMap, vec3(coord.xy + k_Poisson[i] * spread, coord.z));

	blurry /= 4.0;

	return mix(sharp, blurry, blurT);
}


void main()
{
	vec4 color = texture(u_MeshTexture, v_TextureCoord).rgba;

	if (color.a < 0.26) discard;

	float lit = 1.0;

	if (u_LightEnable != 0)
	{
		float shadow = ShadowPCF(v_ShadowCoord);
		lit = mix(0.5, 1.0, shadow);
	}

	FragColor = vec4(color.rgb * v_TerrainLight.rgb * lit, color.a * v_TerrainLight.a);
}
