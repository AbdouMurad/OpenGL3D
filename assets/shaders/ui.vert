#version 330 core

layout (location = 0) in vec2 aPos;   //pixels, top left origin
layout (location = 1) in vec2 aLocal; //-1..1 across the shape
layout (location = 2) in vec4 aColor;
layout (location = 3) in vec2 aShape; //x: 0 rect, 1 circle, 2 ring. y: ring inner radius

uniform vec2 u_screen;

out vec2 local;
out vec4 color;
flat out vec2 shape;

void main() {
	local = aLocal;
	color = aColor;
	shape = aShape;
	vec2 ndc = vec2(aPos.x / u_screen.x * 2.0 - 1.0, 1.0 - aPos.y / u_screen.y * 2.0);
	gl_Position = vec4(ndc, 0.0, 1.0);
}
