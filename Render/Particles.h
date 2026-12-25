#pragma once

#include <glm/glm.hpp>
#include <vector>

#include "Core/gl_core.h"
#include "GPU/shaderClass.h"

//what a sprite looks like. the shapes are drawn procedurally in assets/shaders/particle.frag
enum class SpriteShape : int {
	Puff = 0,	 //soft round blob (dust)
	Streak = 1,	 //glowing line stretched along its velocity (sparks, tracers)
	Flare = 2,	 //star burst with a hot core (muzzle flashes)
	Ring = 3,	 //thin expanding ring (shock of a hit)
	Smoke = 4,	 //noisy, lumpy puff (engine smoke, gun smoke)
	Pow = 5,	 //cartoon impact star: flat fill, ink outline
};

//one camera facing quad for this frame
struct ParticleSprite {
	glm::vec3 position = glm::vec3(0);
	glm::vec3 direction = glm::vec3(0, 1, 0); //Streak: the way it points (world space)
	glm::vec4 color = glm::vec4(1);			  //rgb + alpha
	float size = 0.1f;						  //half width, metres
	float length = 0.0f;					  //Streak: half length, metres
	float rotation = 0.0f;					  //radians, around the view axis
	float seed = 0.0f;						  //varies the noise / star points per sprite
	SpriteShape shape = SpriteShape::Puff;
	bool additive = false;					  //adds light (sparks, flashes) instead of covering what's behind
	bool emissive = false;					  //keeps its colour in the gray world (it's a light source)
};

//draws a frame's sprites in two batches: blended ones back to front, then additive ones
//depth tested against the scene but not written, so they never hide each other wrongly
class ParticleRenderer {
public:
	bool init();
	void Submit(const ParticleSprite& sprite) { sprites.push_back(sprite); }
	struct Look {
		glm::mat4 viewProjection;
		glm::vec3 cameraPosition, cameraRight, cameraUp;
		glm::vec3 fogColor;
		float fogDensity;
		float desaturate;
		float time;
	};
	void Draw(const Look& look);
	size_t Count() const { return sprites.size(); }

private:
	struct SpriteVertex {
		glm::vec3 position;
		glm::vec2 uv;		 //-1..1 across the quad
		glm::vec4 color;
		glm::vec4 params;	 //x shape, y seed, z emissive, w aspect (length / width, streaks)
	};
	std::vector<ParticleSprite> sprites;
	std::vector<SpriteVertex> vertices;
	GLuint vao = 0, vbo = 0;
	Shader* shader = nullptr;
	void Emit(const ParticleSprite& sprite, const Look& look);
	void DrawBatch(size_t first, size_t count);
};
