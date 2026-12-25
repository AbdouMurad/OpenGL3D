#pragma once

#include "Character.h"
#include "src/ThirdPersonCamera.h"
#include <vector>

namespace noir {

	//keyboard + mouse -> command, aiming through the follow camera's crosshair
	class PlayerBrain : public Brain {
	public:
		explicit PlayerBrain(ThirdPersonCamera* camera) : camera(camera) {}
		bool proneToggle = false;
		void Think(Character& self, float dt) override;
		ThirdPersonCamera* camera;
	};

	//fills the command from a script instead (autotest / demo). camera driven by SetLook
	class ScriptedBrain : public Brain {
	public:
		explicit ScriptedBrain(ThirdPersonCamera* camera) : camera(camera) {}
		void Think(Character& self, float dt) override;
		ThirdPersonCamera* camera;
		//set by the script every frame
		glm::vec2 move = glm::vec2(0);
		bool jump = false, sprint = false, crouch = false, prone = false, aim = false, fire = false, kick = false;
		float lookYawDegrees = 0.0f, lookPitchDegrees = -10.0f;
	};

	//goons: notice the detective (sight, gunshots, getting shot), then close in, strafe and shoot
	//moves along the train's nav graph (aisles, gangways, ladders, roof jumps) when there's no straight line
	class EnemyBrain : public Brain {
	public:
		EnemyBrain(EnemyKind kind, int seed);
		void Think(Character& self, float dt) override;

		bool Alerted() const { return state != State::Idle; }
		//riding something that isn't on the nav graph (the freight train): only shuffle about and shoot
		bool holdPosition = false;
		bool IsBoarding() const { return boarding; }

	private:
		enum class State { Idle, Combat, Search };
		State state = State::Idle;
		EnemyKind kind;
		float perceptionTimer = 0.0f;
		bool seesTarget = false;
		float sightTime = 0.0f;		 //continuous seconds the target has been in view
		float reaction;				 //delay before the first shot
		glm::vec3 lastKnown = glm::vec3(0);
		float lostTime = 0.0f;
		float strafeTimer = 0.0f;
		float strafeSign = 1.0f;
		float burstTimer = 0.0f;
		int burstLeft = 0;
		float triggerTimer = 0.0f;
		float crouchTimer = 0.0f;
		bool crouchWanted = false;
		float minRange, maxRange;
		float idleYaw = 0.0f;
		bool boarding = false;		 //mid leap to the other train
		bool boardFromFreight = false;
		float boardTimer = 0.0f;
		float boardCooldown = 2.0f;
		bool idleYawSet = false;

		std::vector<int> path;
		size_t pathIndex = 0;
		float repathTimer = 0.0f;
		glm::vec3 pathGoal = glm::vec3(1e9f);
		unsigned int rng;

		float Random01();
		bool LineOfSight(Character& self, Character& target) const;
		glm::vec2 FollowPath(Character& self, const glm::vec3& goal, float dt, bool& jump);
	};
}
