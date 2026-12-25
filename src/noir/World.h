#pragma once

#include "Core/Engine.h"
#include <functional>
#include <vector>

//shared state for the noir train game. components get a pointer to this instead of to each other
//the simulation side (characters, combat, AI) only talks through here, so a server could own it later
namespace noir {

	class Character;
	class Effects;
	class Ragdolls;
	struct TrainLayout;

	//collision layers
	namespace Layer {
		constexpr uint32_t World = 1 << 0;
		constexpr uint32_t Character = 1 << 1;
		constexpr uint32_t Ragdoll = 1 << 2;
		constexpr uint32_t Prop = 1 << 3;
		constexpr uint32_t Lamp = 1 << 4; //hanging lamps: bullets hit them, nothing bumps into them
		constexpr uint32_t All = ~0u;
	}

	//the train's fixed numbers (metres). the train runs towards -z; the world scrolls past it towards +z
	namespace TrainDims {
		constexpr float HalfWidth = 1.6f;
		constexpr float FloorY = 1.2f;
		constexpr float CeilingY = 3.8f;
		constexpr float RoofY = 4.0f;
		constexpr float Gap = 2.0f;			//gangway between cars
		constexpr float DoorHalfWidth = 0.55f;
		constexpr float DoorHeight = 2.15f;
		constexpr float LadderX = 1.15f;
		constexpr float CharacterHalfHeight = 0.9f; //root above the feet
	}

	enum class Team { Detective, Gang };

	//on the root of something that moves by itself (the freight train): whoever stands on it rides along
	class MovingPlatform : public Component {
	public:
		glm::vec3 velocity = glm::vec3(0);
	};
	//velocity of the platform this object belongs to (it or any parent), zero if none
	inline glm::vec3 PlatformVelocity(GameObject* object) {
		for (TransformComponent* t = object ? object->GetComponent<TransformComponent>() : nullptr; t; t = t->parent) {
			if (MovingPlatform* p = t->getOwner()->GetComponent<MovingPlatform>()) return p->velocity;
		}
		return glm::vec3(0);
	}

	struct HitInfo {
		Character* attacker = nullptr;
		glm::vec3 point = glm::vec3(0);
		glm::vec3 direction = glm::vec3(0, 0, -1);
		float damage = 0.0f;
		float impulse = 0.0f;
		bool headshot = false;
		bool environmental = false; //bridges, falls: not a bullet
		const char* cause = nullptr; //for the death banner, e.g. "LEFT BEHIND."
	};

	struct NoirWorld {
		Scene* scene = nullptr;
		TrainLayout* train = nullptr;
		Effects* effects = nullptr;
		Ragdolls* ragdolls = nullptr;

		std::vector<Character*> characters; //alive only
		Character* player = nullptr;

		//ladders on things that move (the freight train), refreshed every frame. the train's own are in TrainLayout
		std::vector<struct LadderZone> movingLadders;

		//where the freight train is right now (when it's running beside us)
		struct Footprint {
			bool active = false;
			glm::vec3 min = glm::vec3(0);
			glm::vec3 max = glm::vec3(0);
			glm::vec3 velocity = glm::vec3(0);
		} freight;
		bool OnFreight(const glm::vec3& p) const {
			return freight.active && glm::all(glm::greaterThanEqual(p, freight.min)) && glm::all(glm::lessThanEqual(p, freight.max));
		}

		float time = 0.0f;
		float trainSpeed = 24.0f; //m/s the scenery scrolls by

		//last gunshot: AI hears it
		glm::vec3 noisePosition = glm::vec3(0);
		float noiseTime = -100.0f;
		Team noiseTeam = Team::Detective;

		//game reacts (score, camera, respawn)
		std::function<void(Character&, const HitInfo&)> onDeath;
		std::function<void(Character&, const HitInfo&)> onHurt;
		//a bullet passed through a hanging lamp (the lamp object, travel direction)
		std::function<void(GameObject&, const glm::vec3&)> onLampHit;

		//sideways sway of the cars this frame (m/s^2): lamps swing with it
		glm::vec2 sway = glm::vec2(0);

		void Remove(Character* c) { std::erase(characters, c); if (player == c) player = nullptr; }
	};
}
