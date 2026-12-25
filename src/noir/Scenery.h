#pragma once

#include "World.h"
#include "Train.h"
#include <string>
#include <vector>

namespace noir {

	enum class HazardKind { LowBridge, Tunnel };

	//the train never moves: everything outside it slides past towards +z and wraps around ahead again
	//(keeps the physics simple and stable, and later the same for every player online)
	//now and then something comes down the line that swats people off the roofs:
	//  low bridge - duck (C) or lie down
	//  tunnel     - only lying flat (V) fits under its ceiling, for its whole length
	class Scenery {
	public:
		void Build(Scene& scene, const TrainLayout& train, const glm::vec3& moonDirection);
		void Update(float dt, NoirWorld& world);

		//the hazard on its way (or over us), and how far ahead of z its front is (negative once it's reached)
		HazardKind CurrentHazard() const { return hazard; }
		float HazardDistanceAhead(float z) const { return z - hazardZ; }
		//true while z is under the tunnel
		bool InTunnel(float z) const { return hazard == HazardKind::Tunnel && z <= hazardZ && z >= hazardZ - HazardLength(); }
		float HazardLength() const;
		//lets a test bring one in right away
		void Summon(HazardKind kind, float distanceAhead, float z);

	private:
		struct Item {
			GameObject* object;
			glm::vec3 base;
		};
		std::vector<Item> items;
		float scroll = 0.0f; //metres travelled
		float zAhead = 0.0f; //wrap range: items live between zAhead and zBehind
		float zBehind = 0.0f;
		GameObject* bridge = nullptr;
		GameObject* tunnel = nullptr;
		HazardKind hazard = HazardKind::LowBridge;
		float hazardZ = -400.0f; //its leading edge: the end that reaches the train first (largest z)
		int hazardCount = 0;
		GameObject* moon = nullptr;
		glm::vec3 moonOffset = glm::vec3(0);
		const TrainLayout* train = nullptr;

		void Add(GameObject& object, const glm::vec3& base) { items.push_back({ &object, base }); }
		void Swat(NoirWorld& world, float previousZ, float z);
		void NextHazard();
	};
}
