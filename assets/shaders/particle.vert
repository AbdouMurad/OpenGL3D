#version 330 core

layout (location = 0) in vec3 aPos;	   //already expanded to the quad corner on the CPU
layout (location = 1) in vec2 aUV;	   //-1..1
layout (location = 2) in vec4 aColor;
layout (location = 3) in vec4 aParams; //x shape, y seed, z emissive, w aspect

uniform mat4 u_viewProjection;

out vec2 uv;
out vec4 color;
flat out vec4 params;
out vec3 worldPos;

void main() {
	uv = aUV;
	color = aColor;
	params = aParams;
	worldPos = aPos;
	gl_Position = u_viewProjection * vec4(aPos, 1.0);
}
