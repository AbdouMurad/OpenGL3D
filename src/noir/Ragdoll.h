#pragma once

#include "Character.h"
#include <vector>

namespace noir {

	//turns a dead character into a floppy pile of jointed boxes that keep its look
	//dolls that fall off the train are dragged away by the "moving" ground and cleaned up behind it
	class Ragdolls {
	public:
		void Init(NoirWorld* world) { this->world = world; dolls.clear(); protectedTorso = nullptr; }
		void Spawn(Character& character, const HitInfo& hit);
		void Update(float dt);

		//every rigid part of every doll (for bridges smacking them, debug)
		template<typename F> void ForEachPart(F&& f) {
			for (Doll& doll : dolls) for (GameObject* part : doll.parts) f(*part);
		}
		GameObject* LastTorso() const { return dolls.empty() ? nullptr : dolls.back().torso; }
		size_t Count() const { return dolls.size(); }
		//this doll's torso is never cleaned up (the camera is watching it). nullptr = none
		void Protect(GameObject* torso) { protectedTorso = torso; }

	private:
		struct Doll {
			std::vector<GameObject*> parts;
			GameObject* torso = nullptr;
			float age = 0.0f;
		};
		NoirWorld* world = nullptr;
		std::vector<Doll> dolls;
		int nextGroup = 1000;
		GameObject* protectedTorso = nullptr;
		void Destroy(Doll& doll);
	};
}
