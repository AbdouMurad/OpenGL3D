#pragma once

#include "World.h"
#include "Train.h"
#include <vector>

namespace noir {

	//a freight train on the next track over. now and then it catches up, runs beside us long enough to jump
	//across (boxcar roofs, a flatcar of crates, a gondola), brings a few hoods along, then drops back
	//it's one moving root: colliders hang off it, MovingPlatform carries whoever stands on it
	class FreightTrain {
	public:
		enum class State { Away, Approaching, Alongside, Leaving };

		void Build(Scene& scene, const TrainLayout& train);
		void Update(float dt, NoirWorld& world);

		State GetState() const { return state; }
		float TimeLeftAlongside() const { return state == State::Alongside ? timer : 0.0f; }
		bool JustArrived() { bool a = arrivedEvent; arrivedEvent = false; return a; }
		bool JustLeft() { bool l = leftEvent; leftEvent = false; return l; }
		//bring it in now (tests)
		void Summon() { if (state == State::Away) { timer = 0.0f; quickApproach = true; } }

		//where hoods ride along, in world space for the current position
		std::vector<glm::vec3> GoonSpots() const; //roof spots first (those hoods can jump across)
		//where a pickup rides (on a boxcar roof), local to Root()
		glm::vec3 PickupSpot(int index) const { return localPickupSpots.empty() ? glm::vec3(0) : localPickupSpots[index % localPickupSpots.size()]; }
		GameObject* Root() const { return root; }
		float AlongsideZ() const { return alongsideZ; } //where its front end stops when running beside us
		float Velocity() const { return velocity; }
		static constexpr float TrackX = 5.0f;

	private:
		GameObject* root = nullptr;
		MovingPlatform* platform = nullptr;
		State state = State::Away;
		float timer = 22.0f; //until the first visit
		float z = 0.0f;		 //front end
		float velocity = 0.0f;
		float length = 0.0f;
		float alongsideZ = 0.0f;
		float awayZ = 0.0f;
		bool arrivedEvent = false;
		bool leftEvent = false;
		bool quickApproach = false; //tests: start just behind the train instead of far back in the fog
		std::vector<LadderZone> localLadders;
		std::vector<glm::vec3> localGoonSpots;
		std::vector<glm::vec3> localPickupSpots;
		glm::vec3 localMin = glm::vec3(0), localMax = glm::vec3(0);
		const TrainLayout* train = nullptr;
	};
}
