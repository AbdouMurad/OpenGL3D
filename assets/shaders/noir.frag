#version 330 core

//noir material: cartoon (banded) lighting in a gray world
//colour only comes back near point lights with reveal > 0, on the side facing them. emissive keeps its colour
//writes the world normal to a second target so the post pass can ink the edges

layout(location = 0) out vec4 FragColor;
layout(location = 1) out vec4 NormalOut;

in vec2 TexCoord;
in vec3 FragPos;

in vec3 Normal;
in vec3 Tangent;
in float TangentSign;
in vec4 FragPosLightSpace;

uniform vec3 u_cameraPos;

uniform vec4 u_baseColor;
uniform float u_roughness;
uniform float u_metallic;
uniform bool u_hasBaseColorTex;
uniform sampler2D u_baseColorTex;

uniform vec3 u_emissiveFactor;
uniform bool u_hasEmissiveTex;
uniform sampler2D u_emissiveTex;

uniform vec3 u_ambient;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform float u_desaturate; //1 = full noir
uniform float u_toon;		//1 = hard bands

const int MAX_LIGHTS = 24;
struct PointLight {
	vec3 position;
	vec3 color;
	float intensity;
	float range;
	float reveal;
};
uniform int u_lightCount;
uniform PointLight u_lights[MAX_LIGHTS];

const int MAX_DIRECTIONAL_LIGHTS = 4;
struct DirectionalLight {
	vec3 direction;
	vec3 color;
	float intensity;
};
uniform int u_directionalLightCount;
uniform DirectionalLight u_directionalLights[MAX_DIRECTIONAL_LIGHTS];

uniform bool u_hasShadowMap;
uniform sampler2DArray u_shadowMap;

float shadowFactor(vec3 N, vec3 L) {
	if (!u_hasShadowMap) return 0.0;
	vec3 p = FragPosLightSpace.xyz / FragPosLightSpace.w;
	p = p * 0.5 + 0.5;
	if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 0.0;
	float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0007);
	vec2 texel = 1.0 / vec2(textureSize(u_shadowMap, 0).xy);
	float shadow = 0.0;
	for (int x = -1; x <= 1; ++x) {
		for (int y = -1; y <= 1; ++y) {
			float closest = texture(u_shadowMap, vec3(p.xy + vec2(x, y) * texel, 0.0)).r;
			shadow += (p.z - bias > closest) ? 1.0 : 0.0;
		}
	}
	return shadow / 9.0;
}

//diffuse term: smooth Lambert blended towards three flat bands (dark / mid / lit)
float band(float NdotL) {
	float smoothTerm = max(NdotL, 0.0);
	float toonTerm = 0.1 + smoothstep(0.0, 0.05, NdotL) * 0.45 + smoothstep(0.45, 0.52, NdotL) * 0.45;
	return mix(smoothTerm, toonTerm, u_toon);
}
//point light falloff: a pool of light with a crisp rim instead of a long fade
float poolFalloff(float distance, float range) {
	float a = clamp(1.0 - distance / range, 0.0, 1.0);
	a *= a;
	float toonTerm = smoothstep(0.0, 0.06, a) * 0.4 + smoothstep(0.18, 0.26, a) * 0.6;
	return mix(a, toonTerm, u_toon);
}
//cartoon highlight: a hard blob that shrinks as the surface gets rougher
float highlight(vec3 N, vec3 V, vec3 L) {
	vec3 H = normalize(V + L);
	float shininess = mix(96.0, 8.0, u_roughness);
	float s = pow(max(dot(N, H), 0.0), shininess);
	float toonTerm = smoothstep(0.45, 0.5, s);
	return mix(s, toonTerm, u_toon) * (1.0 - u_roughness * 0.85);
}

void main() {
	vec4 albedo = u_baseColor;
	if (u_hasBaseColorTex) albedo *= texture(u_baseColorTex, TexCoord);

	vec3 N = normalize(Normal);
	if (!gl_FrontFacing) N = -N;
	vec3 V = normalize(u_cameraPos - FragPos);

	vec3 lit = vec3(0.0);
	float reveal = 0.0;

	for (int i = 0; i < u_lightCount; ++i) {
		vec3 toLight = u_lights[i].position - FragPos;
		float distance = length(toLight);
		vec3 L = toLight / max(distance, 1e-4);
		float NdotL = dot(N, L);
		float falloff = poolFalloff(distance, u_lights[i].range);
		vec3 radiance = u_lights[i].color * u_lights[i].intensity * falloff;
		lit += radiance * (albedo.rgb * band(NdotL) + highlight(N, V, L) * step(0.0, NdotL) * 0.6);

		//colour comes back inside the pool, strongest on the side facing the light
		float inside = 1.0 - smoothstep(u_lights[i].range * 0.4, u_lights[i].range * 0.75, distance);
		float facing = 0.35 + 0.65 * smoothstep(-0.15, 0.3, NdotL);
		reveal = max(reveal, u_lights[i].reveal * inside * facing);
	}

	for (int i = 0; i < u_directionalLightCount; ++i) {
		vec3 L = normalize(-u_directionalLights[i].direction);
		float NdotL = dot(N, L);
		float shadow = (i == 0) ? shadowFactor(normalize(Normal), L) : 0.0;
		shadow = mix(shadow, smoothstep(0.3, 0.7, shadow), u_toon);
		vec3 radiance = u_directionalLights[i].color * u_directionalLights[i].intensity * (1.0 - shadow);
		lit += radiance * (albedo.rgb * band(NdotL) + highlight(N, V, L) * step(0.0, NdotL) * 0.4);
	}

	//sky above, darker below + a thin rim so silhouettes read in the dark
	vec3 ambient = u_ambient * albedo.rgb * (0.65 + 0.35 * N.y);
	float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
	ambient += u_ambient * 1.5 * mix(rim, smoothstep(0.55, 0.6, rim), u_toon);

	vec3 color = lit + ambient;

	//gray world: luminance keeps light and dark the same, revealed areas get a little extra saturation
	float luminance = dot(color, vec3(0.299, 0.587, 0.114));
	vec3 vivid = max(mix(vec3(luminance), color, 1.15), 0.0);
	float colorAmount = mix(1.0, reveal, u_desaturate);
	color = mix(vec3(luminance), vivid, colorAmount);

	vec3 emissive = u_emissiveFactor;
	if (u_hasEmissiveTex) emissive *= texture(u_emissiveTex, TexCoord).rgb;
	color += emissive;

	if (u_fogDensity > 0.0) {
		float d = length(u_cameraPos - FragPos);
		float fog = 1.0 - exp(-pow(d * u_fogDensity, 1.6));
		color = mix(color, u_fogColor, fog);
	}

	FragColor = vec4(color, albedo.a);
	NormalOut = vec4(N * 0.5 + 0.5, 1.0);
}
