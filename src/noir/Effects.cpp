#include "Effects.h"
#include <random>

namespace noir {
	namespace {
		std::mt19937& Rng() {
			static std::mt19937 rng(1234);
			return rng;
		}
		float Random(float a, float b) { return std::uniform_real_distribution<float>(a, b)(Rng()); }
		glm::vec3 RandomUnit() {
			glm::vec3 v(Random(-1, 1), Random(-1, 1), Random(-1, 1));
			return glm::length2(v) > 1e-6f ? glm::normalize(v) : glm::vec3(0, 1, 0);
		}
		constexpr size_t MaxParticles = 900;

		const glm::vec4 SparkHot(1.0f, 0.85f, 0.45f, 1.0f);
		const glm::vec4 SparkCool(1.0f, 0.35f, 0.05f, 0.0f);
	}

	void Effects::Init(Scene& scene) {
		flashes.clear();
		particles.clear();
		particles.reserve(MaxParticles);
		nextFlash = 0;
		for (int i = 0; i < 10; ++i) {
			Flash f;
			f.light = &scene.CreateObject();
			f.light->SetName("flash light");
			f.lightComponent = f.light->AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.8f, 0.3f), 0.0f, 7.5f);
			f.lightComponent->reveal = 1.0f;
			flashes.push_back(f);
		}
	}

	Effects::Particle& Effects::Spawn(SpriteShape shape, const glm::vec3& position, const glm::vec3& velocity, float life, float startSize, float endSize, const glm::vec4& color) {
		//full: reuse a slot round robin instead of growing (keeps references from earlier Spawns in this call valid)
		static size_t recycle = 0;
		Particle* slot;
		if (particles.size() >= MaxParticles) slot = &particles[recycle++ % particles.size()];
		else slot = &particles.emplace_back();
		Particle& p = *slot;
		p = Particle();
		p.shape = shape;
		p.position = position;
		p.velocity = velocity;
		p.life = std::max(life, 0.01f);
		p.startSize = startSize;
		p.endSize = endSize;
		p.startColor = color;
		p.endColor = glm::vec4(glm::vec3(color), 0.0f);
		p.rotation = Random(0.0f, 6.2831853f);
		p.seed = Random(0.0f, 1.0f);
		return p;
	}

	void Effects::Sparks(const glm::vec3& position, const glm::vec3& direction, int count, float speed, float spread) {
		for (int i = 0; i < count; ++i) {
			glm::vec3 d = glm::normalize(direction + RandomUnit() * spread);
			Particle& p = Spawn(SpriteShape::Streak, position, d * speed * Random(0.5f, 1.2f), Random(0.12f, 0.35f), Random(0.008f, 0.016f), 0.004f, SparkHot);
			p.endColor = SparkCool;
			p.gravity = 9.0f;
			p.drag = 1.5f;
			p.additive = true;
			p.emissive = true;
		}
	}

	void Effects::MuzzleFlash(const glm::vec3& position, const glm::vec3& direction, const glm::vec3& color) {
		Flash& f = flashes[nextFlash++ % flashes.size()];
		f.age = 0.0f;
		f.life = 0.09f;
		f.intensity = 7.0f;
		f.lightComponent->color = color;
		f.light->GetComponent<TransformComponent>()->SetPosition(position + direction * 0.3f);

		glm::vec3 d = glm::normalize(direction);
		//the star burst, a white hot core, a few sparks thrown out of the barrel
		Particle& flare = Spawn(SpriteShape::Flare, position + d * 0.12f, glm::vec3(0), 0.07f, Random(0.36f, 0.48f), 0.22f, glm::vec4(color * glm::vec3(1.0f, 0.8f, 0.45f), 1.0f));
		flare.additive = flare.emissive = true;
		Particle& core = Spawn(SpriteShape::Puff, position + d * 0.05f, glm::vec3(0), 0.04f, 0.08f, 0.05f, glm::vec4(1.0f, 0.85f, 0.5f, 0.9f));
		core.additive = core.emissive = true;
		Particle& jet = Spawn(SpriteShape::Streak, position + d * 0.25f, glm::vec3(0), 0.05f, 0.05f, 0.02f, glm::vec4(color, 0.9f));
		jet.direction = d;
		jet.length = 0.28f;
		jet.additive = jet.emissive = true;
		Sparks(position + d * 0.15f, d, 5, 9.0f, 0.35f);
		//gun smoke curls away
		Particle& smoke = Spawn(SpriteShape::Smoke, position + d * 0.2f, d * 1.4f + glm::vec3(0, 0.35f, 0), 0.9f, 0.1f, 0.45f, glm::vec4(0.6f, 0.6f, 0.62f, 0.4f));
		smoke.drag = 2.5f;
		smoke.gravity = -0.3f;
		smoke.spin = Random(-1.0f, 1.0f);
		smoke.fadeIn = 0.1f;
	}

	void Effects::Tracer(const glm::vec3& from, const glm::vec3& to) {
		glm::vec3 d = to - from;
		float length = glm::length(d);
		if (length < 0.3f) return;
		Particle& p = Spawn(SpriteShape::Streak, (from + to) * 0.5f, glm::vec3(0), 0.05f, 0.016f, 0.006f, glm::vec4(1.0f, 0.88f, 0.55f, 0.85f));
		p.direction = d / length;
		p.length = length * 0.5f;
		p.additive = p.emissive = true;
	}

	void Effects::Impact(const glm::vec3& position, const glm::vec3& normal, bool flesh) {
		if (flesh) {
			//cartoon: an inked POW star, a pop ring and a little dust
			Particle& pow = Spawn(SpriteShape::Pow, position + normal * 0.08f, glm::vec3(0), 0.22f, 0.2f, 0.42f, glm::vec4(1.0f, 0.88f, 0.3f, 1.0f));
			pow.emissive = true; //a comic book splash: keeps its yellow in the gray
			pow.endColor = glm::vec4(1.0f, 0.88f, 0.3f, 0.0f);
			Particle& ring = Spawn(SpriteShape::Ring, position, glm::vec3(0), 0.16f, 0.1f, 0.55f, glm::vec4(1.0f, 1.0f, 1.0f, 0.7f));
			(void)ring;
			for (int i = 0; i < 3; ++i) {
				Particle& dust = Spawn(SpriteShape::Puff, position, (normal + RandomUnit() * 0.8f) * Random(0.6f, 1.6f), Random(0.3f, 0.5f), 0.05f, 0.18f, glm::vec4(0.35f, 0.35f, 0.36f, 0.6f));
				dust.drag = 4.0f;
			}
			return;
		}
		Sparks(position, normal, 8, 6.0f, 0.8f);
		for (int i = 0; i < 2; ++i) {
			Particle& dust = Spawn(SpriteShape::Smoke, position + normal * 0.05f, (normal + RandomUnit() * 0.4f) * Random(0.4f, 1.0f), Random(0.5f, 0.8f), 0.06f, 0.32f, glm::vec4(0.62f, 0.6f, 0.58f, 0.55f));
			dust.drag = 3.0f;
			dust.spin = Random(-2.0f, 2.0f);
			dust.fadeIn = 0.05f;
		}
		for (int i = 0; i < 3; ++i) {
			//splinters / chips: small dark streaks tumbling down
			Particle& chip = Spawn(SpriteShape::Streak, position, (normal + RandomUnit() * 0.7f) * Random(1.5f, 3.5f), Random(0.4f, 0.7f), 0.012f, 0.012f, glm::vec4(0.3f, 0.22f, 0.15f, 1.0f));
			chip.length = 0.04f;
			chip.gravity = 9.8f;
			chip.endColor.a = 0.6f;
		}
		Particle& flash = Spawn(SpriteShape::Flare, position + normal * 0.03f, glm::vec3(0), 0.05f, 0.12f, 0.05f, glm::vec4(1.0f, 0.75f, 0.35f, 1.0f));
		flash.additive = flash.emissive = true;
	}

	void Effects::Smoke(const glm::vec3& position, const glm::vec3& velocity, float size, float life) {
		Particle& p = Spawn(SpriteShape::Smoke, position, velocity, life, size * 0.7f, size * 3.0f, glm::vec4(0.3f, 0.3f, 0.32f, 0.55f));
		p.gravity = -0.4f;
		p.drag = 0.6f;
		p.spin = Random(-0.6f, 0.6f);
		p.fadeIn = 0.08f;
	}

	void Effects::Burst(const glm::vec3& position, int count) {
		Particle& pow = Spawn(SpriteShape::Pow, position, glm::vec3(0), 0.3f, 0.35f, 0.8f, glm::vec4(1.0f, 0.88f, 0.3f, 1.0f));
		pow.emissive = true;
		pow.endColor.a = 0.0f;
		Spawn(SpriteShape::Ring, position, glm::vec3(0), 0.22f, 0.2f, 1.2f, glm::vec4(1, 1, 1, 0.8f));
		for (int i = 0; i < count; ++i) {
			Particle& s = Spawn(SpriteShape::Smoke, position + RandomUnit() * 0.2f, RandomUnit() * 2.5f + glm::vec3(0, 0.8f, 0), Random(0.5f, 0.9f), 0.15f, 0.6f, glm::vec4(0.55f, 0.55f, 0.56f, 0.6f));
			s.drag = 3.0f;
			s.spin = Random(-2.0f, 2.0f);
		}
		Sparks(position, glm::vec3(0, 1, 0), count, 5.0f, 1.0f);
	}

	void Effects::WheelSparks(const glm::vec3& position, float trainSpeed) {
		for (int i = 0; i < 6; ++i) {
			//the rail rushes backwards under the wheel: sparks fly that way, low and fast
			glm::vec3 v(Random(-1.5f, 1.5f), Random(0.5f, 2.5f), trainSpeed * Random(0.25f, 0.5f));
			Particle& p = Spawn(SpriteShape::Streak, position, v, Random(0.1f, 0.25f), 0.01f, 0.004f, SparkHot);
			p.endColor = SparkCool;
			p.gravity = 9.0f;
			p.additive = p.emissive = true;
		}
	}

	void Effects::Update(float dt) {
		flashAmount = 0.0f;
		for (Flash& f : flashes) {
			if (f.age >= f.life) {
				f.lightComponent->intensity = 0.0f;
				continue;
			}
			f.age += dt;
			float k = std::max(0.0f, 1.0f - f.age / f.life);
			f.lightComponent->intensity = f.intensity * k * k;
			flashAmount = std::max(flashAmount, k);
		}
		for (Particle& p : particles) {
			p.age += dt;
			p.velocity.y -= p.gravity * dt;
			p.velocity *= 1.0f / (1.0f + p.drag * dt);
			p.position += p.velocity * dt;
			p.rotation += p.spin * dt;
		}
		std::erase_if(particles, [](const Particle& p) { return p.age >= p.life; });
	}

	void Effects::Draw(ParticleRenderer& out) const {
		for (const Particle& p : particles) {
			float k = glm::clamp(p.age / p.life, 0.0f, 1.0f);
			ParticleSprite s;
			s.position = p.position;
			s.shape = p.shape;
			s.size = glm::mix(p.startSize, p.endSize, k);
			s.color = glm::mix(p.startColor, p.endColor, k);
			if (p.fadeIn > 0.0f) s.color.a *= glm::clamp(k / p.fadeIn, 0.0f, 1.0f);
			s.rotation = p.rotation;
			s.seed = p.seed;
			s.additive = p.additive;
			s.emissive = p.emissive;
			if (p.shape == SpriteShape::Streak) {
				float speed = glm::length(p.velocity);
				s.direction = speed > 1e-3f ? p.velocity / speed : (glm::length2(p.direction) > 0.0f ? p.direction : glm::vec3(0, 1, 0));
				s.length = p.length > 0.0f ? p.length : std::max(s.size, speed * 0.025f);
			}
			out.Submit(s);
		}
	}
}
