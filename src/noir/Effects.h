#pragma once

#include "World.h"
#include "Render/Particles.h"
#include <vector>

namespace noir {

	//short lived visuals: muzzle flashes (with their yellow light), tracers, sparks, smoke, cartoon POWs
	//all sprites (Render/Particles.h) simulated here and handed to the renderer every frame
	//the flash lights are pooled objects made up front, so nothing is created or destroyed mid fight
	class Effects {
	public:
		void Init(Scene& scene);
		void Update(float dt);
		//this frame's sprites to the renderer (after Update)
		void Draw(ParticleRenderer& out) const;

		void MuzzleFlash(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color);
		void Tracer(const glm::vec3& from, const glm::vec3& to);
		//flesh = hit a character (cartoon POW + dust), otherwise sparks + dust + splinters
		void Impact(const glm::vec3& position, const glm::vec3& normal, bool flesh);
		void Smoke(const glm::vec3& position, const glm::vec3& velocity, float size, float life);
		//big cartoon smack, e.g. someone getting swatted by a bridge or kicked
		void Burst(const glm::vec3& position, int count);
		//steel on steel under the cars, thrown backwards by the speed
		void WheelSparks(const glm::vec3& position, float trainSpeed);

		//how bright the flashes are right now (0..1): drives the screen flicker
		float FlashAmount() const { return flashAmount; }
		size_t ParticleCount() const { return particles.size(); }

	private:
		struct Flash {
			GameObject* light = nullptr;
			PointLightComponent* lightComponent = nullptr;
			float age = 1.0f;
			float life = 0.0f;
			float intensity = 0.0f;
		};
		struct Particle {
			glm::vec3 position = glm::vec3(0);
			glm::vec3 velocity = glm::vec3(0);
			glm::vec3 direction = glm::vec3(0); //streaks that don't move (tracers) point this way
			glm::vec4 startColor = glm::vec4(1);
			glm::vec4 endColor = glm::vec4(1);
			float age = 0.0f;
			float life = 1.0f;
			float startSize = 0.1f;
			float endSize = 0.1f;
			float length = 0.0f;	 //streak half length; 0 = from its speed
			float gravity = 0.0f;
			float drag = 0.0f;
			float rotation = 0.0f;
			float spin = 0.0f;
			float seed = 0.0f;
			float fadeIn = 0.0f;	 //fraction of the life spent fading in
			SpriteShape shape = SpriteShape::Puff;
			bool additive = false;
			bool emissive = false;
		};
		std::vector<Flash> flashes;
		std::vector<Particle> particles;
		size_t nextFlash = 0;
		float flashAmount = 0.0f;

		Particle& Spawn(SpriteShape shape, const glm::vec3& position, const glm::vec3& velocity, float life, float startSize, float endSize, const glm::vec4& color);
		void Sparks(const glm::vec3& position, const glm::vec3& direction, int count, float speed, float spread);
	};
}
