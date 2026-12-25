#version 330 core

//full screen quad in clip space, uv 0..1
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aUV;

out vec2 uv;

void main() {
	uv = aUV;
	gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
