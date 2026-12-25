#pragma once

#include "World.h"
#include <string>
#include <vector>

namespace noir {

	enum class CarType { Caboose, Passenger, Dining, Baggage, Tender, Locomotive };

	struct CarInfo {
		CarType type;
		std::string name;
		float zBack;  //rear wall (larger z)
		float zFront; //front wall (smaller z, towards the engine)
		bool walkableRoof = true;
		float Mid() const { return (zBack + zFront) * 0.5f; }
	};

	//box in front of a ladder: inside it, pushing towards the wall climbs
	struct LadderZone {
		glm::vec3 min;
		glm::vec3 max;
		glm::vec3 climbDirection; //horizontal, towards the wall
		float topY;				  //root height at which you step off onto the roof
	};

	enum class EnemyKind { Goon, Tommy, Boss };
	struct SpawnPoint {
		glm::vec3 position;
		int car;
		EnemyKind kind;
		float yawDegrees; //facing, 0 = towards -z (the engine)
	};

	//a light the game animates. hanging ones are pendulums: `pivot` sits at the ceiling hook and is rotated,
	//the cord, shade, bulb and light hang `length` below it and swing with the train (and when shot)
	struct Lamp {
		GameObject* pivot = nullptr;	 //rotated; nullptr for lights that don't swing
		GameObject* light = nullptr;	 //has the PointLightComponent
		float baseIntensity = 1.0f;
		bool flicker = false;
		float length = 0.5f;
		glm::vec2 angle = glm::vec2(0);	 //x: about z (sideways swing), y: about x (fore/aft)
		glm::vec2 spin = glm::vec2(0);	 //angular velocity
		float hitFlicker = 0.0f;		 //> 0: stutters after a bullet clips it
	};

	//---navigation: a small hand built graph along the train---
	enum class NavLinkType { Walk, Climb, Jump, Drop };
	struct NavNode {
		glm::vec3 position; //root height (feet + 0.9)
		int car;			//-1 = gangway / porch
		bool roof;
	};
	struct NavLink {
		int to;
		NavLinkType type;
		float cost;
	};

	struct TrainLayout {
		std::vector<CarInfo> cars; //index 0 = caboose at the back, last = locomotive
		std::vector<LadderZone> ladders;
		std::vector<SpawnPoint> spawns;
		std::vector<Lamp> lamps;
		std::vector<NavNode> nodes;
		std::vector<std::vector<NavLink>> links;
		glm::vec3 playerSpawn = glm::vec3(0);
		glm::vec3 smokestack = glm::vec3(0); //where the locomotive's smoke comes out
		float rearZ = 0.0f;
		float frontZ = 0.0f;

		//car whose walls contain z (-1 between cars)
		int CarAt(float z) const;
		//under a roof, between the walls
		bool IsIndoors(const glm::vec3& p) const;
		bool IsOnRoof(const glm::vec3& rootPosition) const;
		//standing somewhere on the train (not fallen beside the track)
		bool IsAboard(const glm::vec3& rootPosition) const;

		int NearestNode(const glm::vec3& p) const;
		//node indices from -> to (both included), empty if unreachable
		std::vector<int> FindPath(int from, int to) const;

		int AddNode(const glm::vec3& p, int car, bool roof);
		void Link(int a, int b, NavLinkType type, bool bothWays = true);
	};

	//builds the train's geometry, colliders, lamps, nav graph and spawn points into the scene
	void BuildTrain(Scene& scene, TrainLayout& layout);
}
