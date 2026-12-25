#version 330 core

//procedural sprite shapes. covering ones go gray in the noir world, emissive ones (sparks, flashes) keep their colour
layout(location = 0) out vec4 FragColor;

in vec2 uv;
in vec4 color;
flat in vec4 params;
in vec3 worldPos;

uniform vec3 u_cameraPos;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform float u_desaturate;
uniform float u_time;

float hash(vec2 p) {
	p = fract(p * vec2(127.1, 311.7));
	p += dot(p, p + 19.19);
	return fract(p.x * p.y);
}
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
	return noise(p) * 0.55 + noise(p * 2.1 + 3.7) * 0.3 + noise(p * 4.3 + 9.1) * 0.15;
}

//star outline: radius of an n pointed star at angle a (points sharper as pinch grows)
float starRadius(float a, float points, float pinch) {
	float k = abs(fract(a * points / 6.2831853) - 0.5) * 2.0; //1 at a point, 0 between
	return mix(1.0 - pinch, 1.0, pow(k, 2.0));
}

void main() {
	int shape = int(params.x + 0.5);
	float seed = params.y;
	float r = length(uv);
	float a = atan(uv.y, uv.x);
	vec3 rgb = color.rgb;
	float alpha = 0.0;

	if (shape == 0) { //puff
		alpha = 1.0 - smoothstep(0.35, 1.0, r);
		alpha *= 0.75 + 0.25 * noise(uv * 3.0 + seed * 17.0);
		rgb *= 0.85 + 0.15 * (1.0 - r);
	}
	else if (shape == 1) { //streak: hot thin core, soft glow, tapered ends
		float across = abs(uv.x);
		float along = abs(uv.y);
		float taper = 1.0 - smoothstep(0.55, 1.0, along);
		float core = exp(-across * across * 30.0);
		float glow = exp(-across * across * 4.0) * 0.35;
		alpha = (core + glow) * taper;
		rgb = mix(rgb, vec3(1.0), core * 0.6);
	}
	else if (shape == 2) { //flare: star burst + core
		float star = starRadius(a + seed * 6.28, 5.0 + floor(seed * 3.0), 0.62);
		float body = 1.0 - smoothstep(star * 0.75, star, r);
		float core = exp(-r * r * 9.0);
		alpha = max(body * 0.85, core);
		rgb = mix(rgb, vec3(1.0, 0.98, 0.9), core);
	}
	else if (shape == 3) { //ring
		alpha = exp(-pow((r - 0.8) * 9.0, 2.0));
	}
	else if (shape == 4) { //smoke: lumpy edge that churns slowly, denser in the middle
		float n = fbm(uv * 2.2 + vec2(seed * 13.0, seed * 7.0) + u_time * 0.15);
		float edge = 0.55 + n * 0.45;
		alpha = 1.0 - smoothstep(edge - 0.35, edge, r);
		rgb *= 0.75 + 0.45 * n;	 //some lumps catch more light
		rgb *= 1.0 - 0.25 * smoothstep(-0.2, 0.8, -uv.y); //darker underside
	}
	else { //pow: flat cartoon star with an ink outline
		float star = starRadius(a + seed * 6.28, 7.0, 0.42);
		float fill = 1.0 - step(star * 0.86, r);
		float ink = 1.0 - step(star, r);
		alpha = ink;
		rgb = mix(vec3(0.02), rgb, fill);
	}

	alpha *= color.a;
	if (alpha < 0.004) discard;

	//gray world: only lights (emissive sprites) keep their colour
	if (params.z < 0.5) {
		float l = dot(rgb, vec3(0.299, 0.587, 0.114));
		rgb = mix(rgb, vec3(l), u_desaturate);
	}
	if (u_fogDensity > 0.0) {
		float d = length(u_cameraPos - worldPos);
		float fog = 1.0 - exp(-pow(d * u_fogDensity, 1.6));
		rgb = mix(rgb, u_fogColor, fog);
		if (params.z > 0.5) alpha *= 1.0 - fog * 0.7; //glows fade into the night rather than turning gray
	}
	FragColor = vec4(rgb, alpha);
}
