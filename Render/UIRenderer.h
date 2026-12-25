#pragma once

#include <string>
#include <vector>
#include <glm/glm.hpp>

#include "Core/gl_core.h"
#include "GPU/shaderClass.h"

//2D overlay in pixels, (0,0) = top left. shapes are collected between Begin and End and drawn in one call
//text uses a built-in 5x7 pixel font (A-Z, 0-9 and common punctuation, lower case is drawn as upper case)
class UIRenderer {
public:
	bool init();

	void Begin(int screenWidth, int screenHeight);
	void Rect(float x, float y, float w, float h, const glm::vec4& color);
	//filled circle, or a ring when thickness > 0 (pixels)
	void Circle(float cx, float cy, float radius, const glm::vec4& color, float thickness = 0.0f);
	//line between two points, `width` pixels thick
	void Line(const glm::vec2& a, const glm::vec2& b, float width, const glm::vec4& color);
	//scale = pixels per font pixel. returns the width drawn
	float Text(float x, float y, float scale, const std::string& text, const glm::vec4& color);
	float TextWidth(float scale, const std::string& text) const;
	//text centred on x
	void TextCentered(float cx, float y, float scale, const std::string& text, const glm::vec4& color);
	void End();

	int Width() const { return width; }
	int Height() const { return height; }

private:
	struct UIVertex {
		glm::vec2 position;
		glm::vec2 local;	//-1..1 across the quad, for circles
		glm::vec4 color;
		glm::vec2 shape;	//x: 0 rect, 1 circle, 2 ring. y: ring inner radius (0..1)
	};
	std::vector<UIVertex> vertices;
	GLuint vao = 0;
	GLuint vbo = 0;
	Shader* shader = nullptr;
	int width = 1;
	int height = 1;

	void Quad(const glm::vec2 corners[4], const glm::vec4& color, float shape, float inner);
};
