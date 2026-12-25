#version 330 core

//scene target -> window: ink outlines, tone curve, rain, vignette, grain, tint and fade
//every effect is off at its default, so a plain scene comes through unchanged

out vec4 FragColor;
in vec2 uv;

uniform sampler2D u_color;
uniform sampler2D u_normal; //world normal * 0.5 + 0.5, a = 0 where nothing was drawn
uniform sampler2D u_depth;
uniform vec2 u_resolution;
uniform float u_near;
uniform float u_far;
uniform float u_time;

uniform float u_outline;
uniform vec3 u_outlineColor;
uniform float u_grain;
uniform float u_vignette;
uniform float u_rain;
uniform float u_contrast;
uniform float u_exposure;
uniform float u_tonemap;
uniform vec4 u_tint;
uniform float u_fade;

float linearDepth(vec2 p) {
	float z = texture(u_depth, p).r * 2.0 - 1.0;
	return (2.0 * u_near * u_far) / (u_far + u_near - z * (u_far - u_near));
}

float hash(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

//1 on an edge: depth jumps relative to distance (silhouettes) or the surface turns sharply (creases)
float edge(vec2 p) {
	vec2 px = (max(u_resolution.y / 1080.0, 1.0) * 1.25) / u_resolution;
	float d = linearDepth(p);
	vec4 n = texture(u_normal, p);
	vec2 offsets[4] = vec2[](vec2(px.x, 0.0), vec2(-px.x, 0.0), vec2(0.0, px.y), vec2(0.0, -px.y));
	float depthEdge = 0.0;
	float normalEdge = 0.0;
	for (int i = 0; i < 4; ++i) {
		vec2 q = p + offsets[i];
		float dq = linearDepth(q);
		vec4 nq = texture(u_normal, q);
		//only the nearer side draws the line, so it sits on the object's silhouette and not behind it
		depthEdge = max(depthEdge, smoothstep(0.06, 0.12, (dq - d) / max(d, 0.1)));
		if (n.a > 0.5 && nq.a > 0.5) {
			normalEdge = max(normalEdge, smoothstep(0.35, 0.6, 1.0 - dot(n.xyz * 2.0 - 1.0, nq.xyz * 2.0 - 1.0)));
		}
		else if (n.a > 0.5) depthEdge = 1.0; //against the sky
	}
	float fadeOut = 1.0 - smoothstep(25.0, 60.0, d); //far lines would turn into noise
	return max(depthEdge, normalEdge) * fadeOut;
}

//two layers of falling streaks, slanted by the train's wind
float rain(vec2 p) {
	float total = 0.0;
	for (int layer = 0; layer < 2; ++layer) {
		float scale = layer == 0 ? 90.0 : 160.0;
		float speed = layer == 0 ? 2.6 : 1.9;
		vec2 q = p * vec2(u_resolution.x / u_resolution.y, 1.0);
		q.x += q.y * 0.35;
		float column = floor(q.x * scale);
		float offset = hash(vec2(column, float(layer)));
		float y = fract(q.y * (layer == 0 ? 2.0 : 3.0) + u_time * speed + offset * 10.0);
		float streak = smoothstep(0.0, 0.02, y) * (1.0 - smoothstep(0.02, 0.09, y));
		float thin = 1.0 - smoothstep(0.0, 0.18, abs(fract(q.x * scale) - 0.5));
		total += streak * thin * step(0.55, offset) * (layer == 0 ? 0.6 : 0.35);
	}
	return total;
}

void main() {
	vec3 color = texture(u_color, uv).rgb * u_exposure;

	//filmic-ish curve, then contrast around mid gray
	color = mix(color, color / (1.0 + color * 0.6), u_tonemap);
	color = clamp((color - 0.5) * u_contrast + 0.5, 0.0, 4.0);

	if (u_outline > 0.0) color = mix(color, u_outlineColor, edge(uv) * u_outline);

	if (u_rain > 0.0) color += vec3(0.55, 0.58, 0.62) * rain(uv) * u_rain;

	if (u_vignette > 0.0) {
		vec2 c = uv - 0.5;
		c.x *= u_resolution.x / u_resolution.y;
		color *= 1.0 - u_vignette * smoothstep(0.35, 1.0, length(c));
	}

	color = mix(color, u_tint.rgb, clamp(u_tint.a, 0.0, 1.0));

	if (u_grain > 0.0) {
		float n = hash(uv * u_resolution + fract(u_time * 13.7) * 300.0) - 0.5;
		color += n * u_grain;
	}

	color *= 1.0 - clamp(u_fade, 0.0, 1.0);
	FragColor = vec4(max(color, 0.0), 1.0);
}
