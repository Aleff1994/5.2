// Desktop GLSL adapter; source supplied in Shader.zip.
#version 330 compatibility




in vec4 v_TileTexCoord;
flat in ivec2 v_TileTextureId;
in vec3 v_TileLight;
in float v_TileMixAlpha;
in vec3 v_WorldPosition;

out vec4 FragColor;

uniform sampler2DArray u_TileTextureArr;
uniform sampler2DArray u_TileNormalArr;
uniform sampler2DArray u_TileMRAOArr;
uniform sampler2D u_TileTextureAttr;

uniform vec3 u_SunDirection;
uniform vec3 u_SunWorldPos;
uniform vec3 u_CameraPosition;
uniform vec3 u_CameraForward;


// ---------- Constants ----------

const float PI = 3.14159265359;
const vec3  F0_DIELECTRIC = vec3(0.04);
const float k_AmbientStrength      = 0.65; // base ambient — matches original shader brightness in unlit areas
const float k_SpecularAmbientBoost = 2.0;  // IBL approximation boost — only applied to metallic surfaces
const float k_SpecularBoost        = 4.0;  // direct specular multiplier — compensates for no IBL on terrain
const float k_RoughnessMax         = 0.6;  // clamp roughness so even rough terrain shows some specular


// ---------- Cook-Torrance BRDF ----------

float DistributionGGX(float NdotH, float roughness)
{
	float a    = roughness * roughness;
	float a2   = a * a;
	float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
	return a2 / (PI * denom * denom + 0.0001);
}

float GeometrySmith(float NdotV, float NdotL, float roughness)
{
	float r  = roughness + 1.0;
	float k  = (r * r) / 8.0;
	float g1v = NdotV / (NdotV * (1.0 - k) + k);
	float g1l = NdotL / (NdotL * (1.0 - k) + k);
	return g1v * g1l;
}

vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
	return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}


// ---------- Per-layer PBR data ----------

struct PBRLayer
{
	vec3  albedo;
	vec3  normal;    // tangent-space
	float metallic;
	float roughness;
	float ao;
};

PBRLayer SampleLayer(int texId, vec2 texCoord)
{
	PBRLayer layer;
	layer.albedo = texture(u_TileTextureArr, vec3(texCoord, float(texId))).rgb;

	vec4 attr    = texelFetch(u_TileTextureAttr, ivec2(texId, 0), 0);
	float hasNormal = attr.z;
	float hasMRAO   = attr.w;

	if (hasNormal > 0.5)
	{
		vec3 n = texture(u_TileNormalArr, vec3(texCoord, float(texId))).rgb;
		layer.normal = normalize(n * 2.0 - 1.0);
	}
	else
	{
		layer.normal = vec3(0.0, 0.0, 1.0);
	}
	
	if (hasMRAO > 0.5)
	{
		vec3 mrao       = texture(u_TileMRAOArr, vec3(texCoord, float(texId))).rgb;
		layer.metallic  = mrao.r;
		layer.roughness = mrao.g;
		layer.ao        = mrao.b;
	}
	else
	{
		layer.metallic  = 0.0;
		layer.roughness = 0.8;
		layer.ao        = 1.0;
	}

	return layer;
}


// ---------- TBN (terrain quads are axis-aligned on XY plane) ----------
// Tangent = world X, Bitangent = world Y, Normal = world Z.
// Constructed as column-major: TBN * tangentSpaceVec = worldSpaceVec.
const mat3 k_TBN = mat3(
	vec3(1.0, 0.0, 0.0),
	vec3(0.0, 1.0, 0.0),
	vec3(0.0, 0.0, 1.0)
);


// ---------- Lighting ----------

vec3 ComputePBR(vec3 albedo, vec3 N, float metallic, float roughness, float ao,
                vec3 V, vec3 L, vec3 lightColor, vec3 ambientColor)
{
	float NdotL = max(dot(N, L), 0.0);
	float NdotV = max(dot(N, V), 0.001);
	vec3  H     = normalize(V + L);
	float NdotH = max(dot(N, H), 0.0);
	float HdotV = max(dot(H, V), 0.0);

	vec3 F0 = mix(F0_DIELECTRIC, albedo, metallic);

	// Clamp roughness so rough terrain still shows some specular highlight
	float r = min(roughness, k_RoughnessMax);

	float D = DistributionGGX(NdotH, r);
	float G = GeometrySmith(NdotV, NdotL, r);
	vec3  F = FresnelSchlick(HdotV, F0);

	vec3 specular = (D * G * F) / (4.0 * NdotV * NdotL + 0.0001) * k_SpecularBoost;

	vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
	// No /PI: keeps brightness consistent with the non-PBR terrain shader.
	// Physically correct renderers compensate via high sun intensity (50000+ lux),
	// but here light values are normalized [0..1].
	vec3 diffuse = kD * albedo;

	vec3 direct = (diffuse + specular) * lightColor * NdotL;

	// IBL approximation:
	// Use F0 directly (NOT FresnelSchlick) — Fresnel at grazing angle (NdotV→0) blows up to 1.0
	// even for rough non-metals (grass, dirt), causing bright glare at screen edges.
	// F0 is view-angle-independent and gives correct energy split per-material.
	vec3  kD_env      = (vec3(1.0) - F0) * (1.0 - metallic);
	float smoothness  = 1.0 - roughness;
	// Specular ambient boost only for metallic surfaces — approximates IBL environment reflections.
	// Non-metals (metallic=0) get no boost: just the tiny F0=0.04 dielectric reflectance.
	vec3  specAmbient = F0 * (1.0 + k_SpecularAmbientBoost * metallic * smoothness * smoothness);
	vec3  ambient     = (kD_env * albedo + specAmbient) * ambientColor * ao;

	return direct + ambient;
}


void main()
{
	if (v_TileTextureId.x == 255)
	{
		FragColor = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	vec3 V = normalize(u_CameraPosition - v_WorldPosition);

	// Find lookat point: intersect camera forward ray with this tile's height level
	// t = (tileZ - camZ) / forwardZ  →  lookatPoint.z == v_WorldPosition.z
	float t = (v_WorldPosition.z - u_CameraPosition.z) / u_CameraForward.z;
	vec3  lookatPoint = u_CameraPosition + u_CameraForward * t;

	// Point light: L varies per tile based on tile position relative to sun world pos.
	// As camera/character moves, visible tiles change → different L angles → moving specular.
	vec3  L = normalize(u_SunWorldPos - v_WorldPosition);

	// Circular attenuation from lookat point (horizontal distance only)
	// lightRadius  — world units at which light fully fades out
	// lightFalloff — 1.0 = linear, 2.0 = smooth, 3.0+ = very soft edge
	float lightDist    = length(lookatPoint.xy - v_WorldPosition.xy);
	float lightRadius  = 5000.0;
	float lightFalloff = 2.0;
	float attenuation  = pow(clamp(1.0 - (lightDist / lightRadius), 0.0, 1.0), lightFalloff);

	const vec3 sunColor = vec3(1.0, 0.98, 0.95);


	PBRLayer layer1   = SampleLayer(v_TileTextureId.x, v_TileTexCoord.xy);
	vec3     N1       = normalize(k_TBN * layer1.normal);
	vec3     ambient1 = v_TileLight * k_AmbientStrength;
	vec3     color1  = ComputePBR(layer1.albedo, N1, layer1.metallic, layer1.roughness,
	                              layer1.ao, V, L, sunColor * attenuation, ambient1);

	if (v_TileTextureId.y != 255)
	{
		PBRLayer layer2  = SampleLayer(v_TileTextureId.y, v_TileTexCoord.zw);
		vec3     N2      = normalize(k_TBN * layer2.normal);
		vec3     ambient2 = v_TileLight * k_AmbientStrength;
		vec3     color2  = ComputePBR(layer2.albedo, N2, layer2.metallic, layer2.roughness,
		                              layer2.ao, V, L, sunColor * attenuation, ambient2);

		float alpha = v_TileMixAlpha * step(0.25, v_TileMixAlpha);
		FragColor = vec4(mix(color1, color2, alpha), 1.0);
	}
	else
	{
		FragColor = vec4(color1, 1.0);
	}
}
