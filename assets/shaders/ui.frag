#version 330 core

in vec2 local;
in vec4 color;
flat in vec2 shape;

out vec4 FragColor;

void main() {
	float alpha = color.a;
	if (shape.x > 0.5) {
		float d = length(local);
		float aa = fwidth(d) * 1.5;
		alpha *= 1.0 - smoothstep(1.0 - aa, 1.0, d);
		if (shape.x > 1.5) alpha *= smoothstep(shape.y - aa, shape.y, d);
	}
	if (alpha <= 0.001) discard;
	FragColor = vec4(color.rgb, alpha);
}
