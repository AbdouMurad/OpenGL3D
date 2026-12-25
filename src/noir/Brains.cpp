#include "Brains.h"
#include <cmath>

namespace noir {
	using namespace TrainDims;

	namespace {
		//aim ray through the crosshair, started level with the shooter so nothing between the camera and them is hit
		void CameraAim(Character& self, ThirdPersonCamera* camera, CharacterCommand& c) {
			glm::vec3 origin = camera->GetAimOrigin();
			glm::vec3 direction = camera->GetAimDirection();
			glm::vec3 chest = self.ChestPosition();
			origin += direction * std::max(0.0f, glm::dot(chest - origin, direction));
			c.aimOrigin = origin;
			c.aimDirection = direction;
			c.aimYaw = glm::radians(camera->GetYaw());
			c.aimPitch = glm::radians(camera->GetPitch());
		}
		float YawOf(const glm::vec3& d) { return std::atan2(-d.x, -d.z); }
	}

	//---------------------------------------------------------------------------------------------
	void PlayerBrain::Think(Character& self, float dt) {
		CharacterCommand& c = self.command;
		glm::vec2 input(0.0f);
		if (Input::GetKey(GLFW_KEY_W)) input.y += 1.0f;
		if (Input::GetKey(GLFW_KEY_S)) input.y -= 1.0f;
		if (Input::GetKey(GLFW_KEY_D)) input.x += 1.0f;
		if (Input::GetKey(GLFW_KEY_A)) input.x -= 1.0f;
		glm::vec3 wish = camera->FlatForward() * input.y + camera->FlatRight() * input.x;
		c.move = glm::length2(wish) > 1e-6f ? glm::vec2(glm::normalize(wish).x, glm::normalize(wish).z) : glm::vec2(0.0f);
		if (Input::GetKeyDown(GLFW_KEY_V)) proneToggle = !proneToggle;
		if (proneToggle && (Input::GetKeyDown(GLFW_KEY_SPACE) || Input::GetKeyDown(GLFW_KEY_C))) proneToggle = false;
		c.prone = proneToggle;
		c.crouch = Input::GetKey(GLFW_KEY_C) && !proneToggle;
		c.kick = Input::GetKeyDown(GLFW_KEY_F);
		c.jump = Input::GetKeyDown(GLFW_KEY_SPACE) && !self.prone;
		c.jumpHeld = Input::GetKey(GLFW_KEY_SPACE);
		c.sprint = Input::GetKey(GLFW_KEY_LEFT_SHIFT);
		//V lies down until V, C or jump gets you up again. C held = duck
		c.aim = Input::GetMouseButton(GLFW_MOUSE_BUTTON_RIGHT);
		c.fire = Input::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT);
		c.fireHeld = Input::GetMouseButton(GLFW_MOUSE_BUTTON_LEFT);
		c.reload = Input::GetKeyDown(GLFW_KEY_R) && !Input::GetKey(GLFW_KEY_LEFT_CONTROL);
		camera->SetAiming(c.aim);
		camera->SetSprinting(self.sprinting && self.grounded);
		CameraAim(self, camera, c);
	}

	void ScriptedBrain::Think(Character& self, float dt) {
		CharacterCommand& c = self.command;
		camera->SetLook(lookYawDegrees, lookPitchDegrees);
		glm::vec3 wish = camera->FlatForward() * move.y + camera->FlatRight() * move.x;
		c.move = glm::length2(wish) > 1e-6f ? glm::vec2(glm::normalize(wish).x, glm::normalize(wish).z) * std::min(1.0f, glm::length(move)) : glm::vec2(0.0f);
		c.jump = jump;
		c.jumpHeld = jump;
		c.sprint = sprint;
		c.crouch = crouch;
		c.prone = prone;
		c.kick = kick;
		c.aim = aim;
		c.fire = fire;
		c.fireHeld = fire;
		c.reload = false;
		camera->SetAiming(aim);
		CameraAim(self, camera, c);
		jump = false;
		fire = false;
		kick = false;
	}

	//---------------------------------------------------------------------------------------------
	EnemyBrain::EnemyBrain(EnemyKind k, int seed) : kind(k), rng(static_cast<unsigned int>(seed) * 2654435761u + 17u) {
		reaction = 0.45f + Random01() * 0.45f;
		strafeSign = Random01() > 0.5f ? 1.0f : -1.0f;
		switch (kind) {
		case EnemyKind::Tommy: minRange = 4.0f; maxRange = 11.0f; break;
		case EnemyKind::Boss: minRange = 3.0f; maxRange = 8.0f; reaction = 0.35f; break;
		default: minRange = 3.5f; maxRange = 9.0f; break;
		}
	}

	float EnemyBrain::Random01() {
		rng = rng * 1664525u + 1013904223u;
		return (rng >> 8) / 16777216.0f;
	}

	bool EnemyBrain::LineOfSight(Character& self, Character& target) const {
		glm::vec3 eye = self.HeadPosition();
		for (const glm::vec3& point : { target.HeadPosition(), target.ChestPosition() }) {
			RaycastOptions options;
			options.ignore = self.getOwner();
			options.maxDistance = 45.0f;
			options.layerMask = Layer::World | Layer::Character | Layer::Prop;
			RaycastHit hit;
			if (self.world->scene->Raycast(eye, point - eye, hit, options) && hit.collider->getOwner() == target.getOwner()) return true;
		}
		return false;
	}

	glm::vec2 EnemyBrain::FollowPath(Character& self, const glm::vec3& goal, float dt, bool& jump) {
		const TrainLayout& train = *self.world->train;
		glm::vec3 position = self.Position();
		repathTimer -= dt;
		if (repathTimer <= 0.0f || glm::distance(goal, pathGoal) > 2.0f || pathIndex >= path.size()) {
			path = train.FindPath(train.NearestNode(position), train.NearestNode(goal));
			pathIndex = 0;
			//start at the second node when it's nearer than the first one is to it (the first is then behind us)
			if (path.size() > 1) {
				glm::vec3 a = train.nodes[path[0]].position, b = train.nodes[path[1]].position;
				if (glm::distance(position, b) < glm::distance(a, b)) pathIndex = 1;
			}
			pathGoal = goal;
			repathTimer = 1.0f;
		}
		if (path.empty()) return glm::vec2(0);

		//skip nodes already reached
		while (pathIndex < path.size()) {
			glm::vec3 p = train.nodes[path[pathIndex]].position;
			glm::vec2 flat(p.x - position.x, p.z - position.z);
			if (glm::length(flat) < 0.45f && std::abs(p.y - position.y) < 1.3f) ++pathIndex;
			else break;
		}
		if (pathIndex >= path.size()) {
			glm::vec2 flat(goal.x - position.x, goal.z - position.z);
			return glm::length(flat) > 0.5f ? glm::normalize(flat) : glm::vec2(0);
		}

		const NavNode& next = train.nodes[path[pathIndex]];
		if (pathIndex > 0) {
			const NavNode& from = train.nodes[path[pathIndex - 1]];
			for (const NavLink& link : train.links[path[pathIndex - 1]]) {
				if (link.to != path[pathIndex]) continue;
				if (link.type == NavLinkType::Jump && self.grounded) {
					glm::vec2 travelled(position.x - from.position.x, position.z - from.position.z);
					if (glm::length(travelled) > 0.3f) jump = true;
				}
			}
		}
		glm::vec2 flat(next.position.x - position.x, next.position.z - position.z);
		return glm::length(flat) > 1e-3f ? glm::normalize(flat) : glm::vec2(0);
	}

	void EnemyBrain::Think(Character& self, float dt) {
		NoirWorld& world = *self.world;
		CharacterCommand& c = self.command;
		c = CharacterCommand{};
		c.aimYaw = self.FacingYaw();
		if (!idleYawSet) { idleYaw = self.FacingYaw(); idleYawSet = true; }

		Character* target = world.player;
		glm::vec3 position = self.Position();
		if (!target || target->dead) {
			state = State::Idle;
			seesTarget = false;
			return;
		}
		glm::vec3 targetPosition = target->Position();
		float distance = glm::distance(position, targetPosition);
		//far away: asleep (saves the raycasts), unless already chasing
		if (distance > 40.0f && state == State::Idle) return;

		//---perception---
		perceptionTimer -= dt;
		if (perceptionTimer <= 0.0f) {
			perceptionTimer = 0.12f + Random01() * 0.06f;
			glm::vec3 toTarget = targetPosition - position;
			glm::vec3 facing(-std::sin(self.FacingYaw()), 0, -std::cos(self.FacingYaw()));
			float cosAngle = glm::dot(glm::normalize(glm::vec3(toTarget.x, 0, toTarget.z) + glm::vec3(1e-4f)), facing);
			bool inView = state != State::Idle || cosAngle > 0.2f || distance < 3.0f;
			seesTarget = inView && distance < 35.0f && LineOfSight(self, *target);
		}
		bool heardShot = world.noiseTeam == Team::Detective && world.time - world.noiseTime < 0.15f && glm::distance(world.noisePosition, position) < 24.0f;
		bool hurt = self.timeSinceHurt < 0.1f;
		bool spottedNow = false;
		if (seesTarget) {
			spottedNow = state == State::Idle;
			sightTime += dt;
			lastKnown = targetPosition;
			lostTime = 0.0f;
			state = State::Combat;
		}
		else {
			sightTime = std::max(0.0f, sightTime - dt * 2.0f);
			if (heardShot || hurt) {
				lastKnown = heardShot ? world.noisePosition : targetPosition;
				if (state == State::Idle) { state = State::Search; sightTime = 0.0f; }
			}
			if (state == State::Combat) state = State::Search;
			if (state == State::Search) {
				lostTime += dt;
				if (lostTime > 14.0f) state = State::Idle;
			}
		}

		//---movement---
		glm::vec2 move(0.0f);
		bool jump = false;
		glm::vec3 toTarget = targetPosition - position;
		glm::vec2 flatToTarget(toTarget.x, toTarget.z);
		bool sameLevel = std::abs(toTarget.y) < 1.4f;

		if (state == State::Combat && seesTarget) {
			glm::vec2 dir = glm::length(flatToTarget) > 1e-3f ? glm::normalize(flatToTarget) : glm::vec2(0, 1);
			if (!sameLevel) move = FollowPath(self, targetPosition, dt, jump);
			else if (distance > maxRange) move = dir;
			else if (distance < minRange) move = -dir * 0.8f;
			//strafe across the aisle, flip now and then or when about to hit something
			strafeTimer -= dt;
			if (strafeTimer <= 0.0f) {
				strafeTimer = 0.8f + Random01() * 1.6f;
				strafeSign = Random01() > 0.5f ? 1.0f : -1.0f;
			}
			glm::vec2 side(-dir.y, dir.x);
			float edge = self.OnRoof() ? 0.8f : 1.0f;
			if (position.x > edge) strafeSign = side.x > 0 ? -1.0f : 1.0f;
			if (position.x < -edge) strafeSign = side.x > 0 ? 1.0f : -1.0f;
			move += side * strafeSign * 0.6f;

			//duck behind things now and then (tommy gunners like to kneel)
			crouchTimer -= dt;
			if (crouchTimer <= 0.0f) {
				crouchTimer = 1.5f + Random01() * 2.5f;
				crouchWanted = !self.OnRoof() && Random01() < (kind == EnemyKind::Tommy ? 0.45f : 0.2f);
			}
			c.crouch = crouchWanted;

			//up close: a boot instead of a bullet (now and then)
			if (distance < 1.5f && sameLevel && Random01() < dt * 2.5f) {
				c.kick = true;
				c.crouch = false;
			}
		}
		else if (state != State::Idle) {
			move = FollowPath(self, lastKnown, dt, jump);
			c.sprint = true;
		}
		else {
			//idle: look around a little
			c.aimYaw = idleYaw + std::sin(world.time * 0.4f + (float)(rng % 7)) * 0.6f;
			c.aim = false;
		}
		//---jumping between the trains: up on a roof, the freight parked beside us, the detective up on the other one---
		const bool selfOnFreight = world.OnFreight(position);
		const bool targetOnFreight = world.OnFreight(targetPosition);
		const bool freightParked = world.freight.active && std::abs(world.freight.velocity.z) < 0.3f;
		const float freightX = (world.freight.min.x + world.freight.max.x) * 0.5f;
		const bool selfHigh = position.y > 4.3f;
		boardCooldown -= dt;
		if (!boarding && freightParked && state != State::Idle && selfHigh && targetPosition.y > 4.3f && selfOnFreight != targetOnFreight
			&& boardCooldown <= 0.0f && kind != EnemyKind::Boss && !self.IsPlayingClip() && Random01() < dt * 0.9f) {
			//only leap if there is a roof to land on straight across (not a gap between cars)
			RaycastOptions options;
			options.maxDistance = 3.5f;
			options.layerMask = Layer::World;
			RaycastHit below;
			glm::vec3 landing(selfOnFreight ? 0.0f : freightX, 7.5f, position.z);
			if (world.scene->Raycast(landing, glm::vec3(0, -1, 0), below, options) && below.point.y > 3.5f) {
				boarding = true;
				boardFromFreight = selfOnFreight;
				boardTimer = 0.0f;
			}
			else boardCooldown = 1.0f;
		}
		if (boarding) {
			boardTimer += dt;
			float dir = boardFromFreight ? -1.0f : 1.0f;
			bool stillOnStart = boardFromFreight ? selfOnFreight : !selfOnFreight;
			float edge = boardFromFreight ? freightX - 1.25f : 1.2f;
			bool pastEdge = boardFromFreight ? position.x < edge : position.x > edge;
			bool overTarget = boardFromFreight ? position.x < 0.7f : position.x > freightX - 0.6f;
			move = (self.grounded || !overTarget) ? glm::vec2(dir, 0.0f) : glm::vec2(0.0f); //let go once over it
			jump = pastEdge && self.grounded && stillOnStart;
			c.sprint = false;
			c.fire = c.fireHeld = false;
			bool landed = self.grounded && !stillOnStart && boardTimer > 0.4f;
			if (landed || boardTimer > 4.0f) {
				boarding = false;
				boardCooldown = 6.0f;
				if (landed) {
					holdPosition = selfOnFreight; //on the freight: no nav graph there
					self.label = selfOnFreight ? "freight" : "boarder"; //the game counts boarders as train goons
					path.clear();
				}
			}
		}
		else if (selfHigh) {
			//never walk off the side of a roof by accident
			float cx = selfOnFreight ? freightX : 0.0f;
			if (position.x - cx > 0.9f && move.x > 0.0f) move.x = 0.0f;
			if (position.x - cx < -0.9f && move.x < 0.0f) move.x = 0.0f;
		}
		//on the freight: no paths, just a shuffle up and down its length (never towards the edge)
		if (holdPosition && !boarding) { move = glm::vec2(0.0f, state == State::Combat ? strafeSign * 0.5f : 0.0f); jump = false; }
		if (glm::length(move) > 1.0f) move = glm::normalize(move);
		c.move = move;
		c.jump = jump;
		c.jumpHeld = jump;
		//cocky ones beckon when they first lay eyes on you (the boss always does)
		if (spottedNow && kind != EnemyKind::Tommy && (kind == EnemyKind::Boss || Random01() < 0.55f) && !holdPosition) {
			c.taunt = true;
			c.move = glm::vec2(0);
		}
		if (self.IsPlayingClip()) c.move = glm::vec2(0);

		//---aim and shoot---
		if (state == State::Combat && seesTarget) {
			//worse aim far away, against a moving target and right after spotting; better the longer they look
			float settle = glm::clamp(sightTime / 3.0f, 0.0f, 1.0f);
			float error = (0.25f + distance * 0.035f + glm::length(target->Velocity()) * 0.06f) * glm::mix(1.4f, 0.6f, settle);
			if (target->crouching) error *= 0.8f;
			glm::vec3 aimPoint = target->ChestPosition() + glm::vec3(Random01() - 0.5f, Random01() - 0.5f, Random01() - 0.5f) * 2.0f * error;
			glm::vec3 muzzle = self.MuzzlePosition();
			glm::vec3 aimDir = glm::normalize(aimPoint - muzzle);
			c.aim = true;
			c.aimOrigin = muzzle;
			c.aimDirection = aimDir;
			c.aimYaw = YawOf(aimDir);
			c.aimPitch = std::asin(glm::clamp(aimDir.y, -1.0f, 1.0f));

			bool facing = std::abs(std::remainder(self.FacingYaw() - c.aimYaw, 6.2831853f)) < 0.3f;
			if (sightTime > reaction && facing && !self.IsPlayingClip() && !boarding) { //no shooting mid-taunt (your window) or mid-leap
				if (self.weapon.automatic) {
					burstTimer -= dt;
					if (burstLeft > 0) {
						c.fireHeld = true;
						if (self.fireCooldown <= 0.0f) --burstLeft;
					}
					else if (burstTimer <= 0.0f) {
						burstLeft = 4 + static_cast<int>(Random01() * 4.0f);
						burstTimer = 0.9f + Random01() * 0.9f;
					}
				}
				else {
					triggerTimer -= dt;
					if (triggerTimer <= 0.0f && self.fireCooldown <= 0.0f) {
						c.fire = true;
						triggerTimer = (kind == EnemyKind::Boss ? 0.15f : 0.35f) + Random01() * 0.6f;
					}
				}
			}
		}
	}
}
