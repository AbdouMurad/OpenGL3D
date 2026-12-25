#include "Character.h"
#include "Combat.h"
#include "Ragdoll.h"
#include "Effects.h"
#include "Animation.h"
#include <cmath>

namespace noir {
	using namespace TrainDims;

	namespace {
		constexpr float Gravity = 9.81f;
		constexpr float Pi = 3.14159265f;

		glm::quat RotX(float degrees) { return glm::angleAxis(glm::radians(degrees), glm::vec3(1, 0, 0)); }
		glm::quat RotY(float radians) { return glm::angleAxis(radians, glm::vec3(0, 1, 0)); }
		glm::quat RotZ(float degrees) { return glm::angleAxis(glm::radians(degrees), glm::vec3(0, 0, 1)); }

		float Smooth(float sharpness, float dt) { return 1.0f - std::exp(-sharpness * dt); }

		glm::vec2 MoveTowards(glm::vec2 current, glm::vec2 target, float maxStep) {
			glm::vec2 delta = target - current;
			float length = glm::length(delta);
			if (length <= maxStep || length < 1e-6f) return target;
			return current + delta / length * maxStep;
		}

		float WrapAngle(float a) {
			while (a > Pi) a -= 2.0f * Pi;
			while (a < -Pi) a += 2.0f * Pi;
			return a;
		}

		bool IsLeg(Part p) { return p == Part::ThighL || p == Part::ThighR; }

		//where the barrel ends, in the gun's visual frame
		glm::vec3 MuzzleLocal(WeaponModel model) {
			return model == WeaponModel::Tommy ? glm::vec3(0, -0.44f, -0.05f) : glm::vec3(0, -0.19f, -0.05f);
		}
	}

	Character::Character(NoirWorld* w, Team t, const std::string& key, const Outfit& o, const WeaponStats& wpn, float hp)
		: world(w), team(t), health(hp), maxHealth(hp), weapon(wpn), ammo(wpn.magazine), outfit(o), lookKey(key) {}

	void Character::Start() {
		Scene& scene = *world->scene;
		TransformComponent* root = owner->GetComponent<TransformComponent>();
		models = Models::Get().CharacterLook(lookKey, outfit, weapon.model);

		//---physics: an upright box for the body, a sphere for the head (headshots)---
		RigidBodyComponent* rb = owner->AddComponent<RigidBodyComponent>();
		rb->SetConstraint(RigidBodyConstraints::FreezeRotation);
		rb->SetMass(80.0f);
		rb->SetFriction(0.0f); //walls don't grab you, movement does its own braking
		bodyCollider = owner->AddComponent<ColliderComponent>(SHAPE::Box);
		bodyCollider->SetID("body");
		bodyCollider->layer = Layer::Character;
		headCollider = owner->AddComponent<ColliderComponent>(SHAPE::Sphere);
		headCollider->SetID("head");
		headCollider->SetRadius(0.25f);
		headCollider->layer = Layer::Character;
		ApplyStance();

		//---rig: pivot objects you can turn, each carrying its visual---
		body = &scene.CreateObject();
		body->SetName("body");
		body->GetComponent<TransformComponent>()->parent = root;
		for (int i = 0; i < PartCount; ++i) {
			Part part = static_cast<Part>(i);
			const PartDef& def = GetPartDef(part);
			GameObject& pivot = scene.CreateObject();
			TransformComponent* pt = pivot.GetComponent<TransformComponent>();
			//legs hang from the body, not the torso, so leaning over doesn't swing them
			if (def.parent == Part::Count || IsLeg(part)) pt->parent = body->GetComponent<TransformComponent>();
			else pt->parent = pivots[static_cast<int>(def.parent)]->GetComponent<TransformComponent>();
			pt->SetPosition(IsLeg(part) ? GetPartDef(Part::Torso).pivot + def.pivot : def.pivot);
			pivots[i] = &pivot;

			GameObject& visual = scene.CreateObject();
			TransformComponent* vt = visual.GetComponent<TransformComponent>();
			vt->parent = pt;
			vt->SetPosition(def.visualOffset);
			visual.AddComponent<MeshRenderer>(models.parts[i]);
			visuals[i] = &visual;
		}
	}

	void Character::ApplyStance() {
		if (prone) {
			//flat on the floor: a low slab, head just above it
			bodyCollider->SetHalfExtent({ 0.32f, 0.2f, 0.32f });
			bodyCollider->localOffset.position = { 0, -0.7f, 0 };
			headCollider->localOffset.position = { 0, -0.6f, 0 };
		}
		else if (crouching) {
			bodyCollider->SetHalfExtent({ 0.3f, 0.45f, 0.3f });
			bodyCollider->localOffset.position = { 0, -0.45f, 0 };
			headCollider->localOffset.position = { 0, 0.32f, 0 };
		}
		else {
			bodyCollider->SetHalfExtent({ 0.3f, 0.7f, 0.3f });
			bodyCollider->localOffset.position = { 0, -0.2f, 0 };
			headCollider->localOffset.position = { 0, 0.76f, 0 };
		}
	}

	glm::vec3 Character::Position() const { return owner->GetComponent<TransformComponent>()->GetPosition(); }
	glm::vec3 Character::Velocity() const {
		RigidBodyComponent* rb = owner->GetComponent<RigidBodyComponent>();
		return rb ? rb->GetVelocity() : glm::vec3(0);
	}
	glm::vec3 Character::HeadPosition() const { return Position() + headCollider->localOffset.position; }
	glm::vec3 Character::ChestPosition() const { return Position() + glm::vec3(0, prone ? -0.65f : (crouching ? -0.1f : 0.25f), 0); }
	glm::vec3 Character::MuzzlePosition() const {
		glm::mat4 m = visuals[static_cast<int>(Part::Gun)]->GetComponent<TransformComponent>()->GetMatrix();
		return glm::vec3(m * glm::vec4(MuzzleLocal(weapon.model), 1.0f));
	}
	bool Character::OnRoof() const { return world->train->IsOnRoof(Position()); }

	//what we're standing on (nullptr in the air)
	GameObject* Character::CheckGroundObject() const {
		glm::vec3 centre = Position();
		const glm::vec2 offsets[5] = { {0, 0}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1} };
		RaycastOptions options;
		options.ignore = owner;
		options.maxDistance = CharacterHalfHeight + 0.14f;
		options.layerMask = ~Layer::Lamp;
		for (const glm::vec2& o : offsets) {
			RaycastHit hit;
			glm::vec3 origin = centre + glm::vec3(o.x * 0.22f, 0.0f, o.y * 0.22f);
			if (world->scene->Raycast(origin, glm::vec3(0, -1, 0), hit, options) && hit.normal.y > 0.6f) return hit.collider->getOwner();
		}
		return nullptr;
	}
	bool Character::CheckGround() const { return CheckGroundObject() != nullptr; }

	const LadderZone* Character::FindLadder(const glm::vec3& p) const {
		auto inside = [&p](const LadderZone& zone) { return glm::all(glm::greaterThanEqual(p, zone.min)) && glm::all(glm::lessThanEqual(p, zone.max)); };
		for (const LadderZone& zone : world->train->ladders) if (inside(zone)) return &zone;
		for (const LadderZone& zone : world->movingLadders) if (inside(zone)) return &zone;
		return nullptr;
	}

	void Character::Knockback(const glm::vec3& velocity, float stun) {
		if (RigidBodyComponent* rb = owner->GetComponent<RigidBodyComponent>()) rb->SetVelocity(velocity);
		stunTimer = std::max(stunTimer, stun);
		grounded = false;
		climbing = false;
		if (prone) { prone = false; ApplyStance(); }
	}

	//a short boot to the front: big shove, some damage. off a roof it's a long way down
	void Character::UpdateKick(float dt) {
		kickCooldown -= dt;
		if (command.kick && kickCooldown <= 0.0f && kickTimer <= 0.0f && !climbing && !prone && stunTimer <= 0.0f) {
			//the Blender clip times the kick when it's there; the boot lands a fifth of a second in
			kickDuration = PlayClip("kick") ? std::max(0.3f, AnimLibrary::Get().Find("kick")->Duration()) : 0.45f;
			kickTimer = kickDuration;
			kickCooldown = kickDuration + 0.45f;
			kickLanded = false;
		}
		if (kickTimer <= 0.0f) return;
		kickTimer -= dt;
		if (kickLanded || kickDuration - kickTimer < 0.2f) return;
		kickLanded = true;

		glm::vec3 forward(-std::sin(bodyYaw), 0, -std::cos(bodyYaw));
		glm::vec3 position = Position();
		std::vector<Character*> victims;
		for (Character* other : world->characters) {
			if (other == this || other->dead) continue;
			glm::vec3 to = other->Position() - position;
			to.y *= 0.5f;
			float d = glm::length(to);
			if (d < 1.8f && d > 1e-3f && glm::dot(glm::normalize(glm::vec3(to.x, 0, to.z) + glm::vec3(1e-5f)), forward) > 0.35f) victims.push_back(other);
		}
		for (Character* other : victims) {
			HitInfo hit;
			hit.attacker = this;
			hit.point = other->ChestPosition();
			hit.direction = glm::normalize(forward + glm::vec3(0, 0.35f, 0));
			hit.damage = 35.0f;
			hit.impulse = 45.0f;
			world->effects->Burst(hit.point, 3);
			other->Knockback(forward * 9.5f + glm::vec3(0, 4.0f, 0), 0.8f);
			other->TakeHit(hit);
		}
		//ragdolls and props get punted too
		world->ragdolls->ForEachPart([&](GameObject& part) {
			glm::vec3 to = part.GetComponent<TransformComponent>()->GetPosition() - position;
			if (glm::length(to) < 1.6f && glm::dot(glm::normalize(to + glm::vec3(1e-5f)), forward) > 0.2f)
				if (RigidBodyComponent* rb = part.GetComponent<RigidBodyComponent>()) rb->SetVelocity(rb->GetVelocity() + forward * 7.0f + glm::vec3(0, 3.0f, 0));
		});
	}

	void Character::Teleport(const glm::vec3& position, float yawDegrees) {
		owner->GetComponent<TransformComponent>()->SetPosition(position);
		if (RigidBodyComponent* rb = owner->GetComponent<RigidBodyComponent>()) rb->SetVelocity(glm::vec3(0));
		bodyYaw = glm::radians(yawDegrees);
		command.aimYaw = bodyYaw;
	}

	void Character::TakeHit(const HitInfo& hit) {
		if (dead) return;
		flinch = 1.0f;
		hitFlash = 1.0f;
		timeSinceHurt = 0.0f;
		if (!invulnerable || hit.environmental) health -= hit.damage;
		if (world->onHurt) world->onHurt(*this, hit);
		//shoved a bit along the shot
		if (RigidBodyComponent* rb = owner->GetComponent<RigidBodyComponent>()) {
			glm::vec3 shove = hit.direction * hit.impulse * 0.15f;
			shove.y = 0.0f;
			rb->SetVelocity(rb->GetVelocity() + shove);
		}
		if (health <= 0.0f) Kill(hit);
	}

	void Character::Kill(const HitInfo& hit) {
		if (dead) return;
		dead = true;
		health = 0.0f;
		world->ragdolls->Spawn(*this, hit);
		world->Remove(this);
		if (world->onDeath) world->onDeath(*this, hit);
		world->scene->DestroyObject(*owner);
	}

	void Character::Update(float dt) {
		if (dead || dt <= 0.0f) return;
		timeSinceHurt += dt;
		timeSinceShot += dt;
		if (brain) brain->Think(*this, dt);

		RigidBodyComponent* rb = owner->GetComponent<RigidBodyComponent>();
		glm::vec3 position = Position();
		glm::vec3 velocity = rb->GetVelocity();

		//fell off the train: the night takes you
		if (position.y < FloorY + 0.2f && !world->train->IsAboard(position) && !world->OnFreight(position)) {
			HitInfo fall;
			fall.damage = 1000.0f;
			fall.environmental = true;
			fall.direction = glm::vec3(0, 0, 1);
			Kill(fall);
			return;
		}

		//---ground---
		bool wasGrounded = grounded;
		GameObject* ground = velocity.y < 1.5f + platformVelocity.y ? CheckGroundObject() : nullptr;
		grounded = ground != nullptr;
		if (grounded) platformVelocity = PlatformVelocity(ground);
		else platformVelocity = glm::mix(platformVelocity, glm::vec3(0), Smooth(1.5f, dt)); //keeps some momentum after jumping off
		if (!grounded) {
			lowestAirVelocity = std::min(lowestAirVelocity, velocity.y);
			airTime += dt;
		}
		if (grounded && !wasGrounded) {
			squash = glm::clamp(-lowestAirVelocity * 0.045f, 0.0f, 0.35f);
			lowestAirVelocity = 0.0f;
			airTime = 0.0f;
		}
		coyote = grounded ? 0.12f : coyote - dt;
		jumpBuffer = command.jump ? 0.15f : jumpBuffer - dt;

		glm::vec2 move = command.move;
		if (glm::length2(move) > 1.0f) move = glm::normalize(move);
		bool hasInput = glm::length2(move) > 0.01f;

		//---stance: stand / crouch / prone---
		stunTimer -= dt;
		bool stunned = stunTimer > 0.0f;
		bool wantProne = command.prone && !climbing && !stunned && grounded;
		bool wantCrouch = command.crouch && !climbing && !wantProne;
		if (prone && !command.prone) wantProne = false;
		if (wantProne != prone || wantCrouch != crouching) {
			prone = wantProne;
			crouching = wantCrouch;
			ApplyStance();
		}
		UpdateKick(dt);
		if (command.taunt && !clip && grounded && !prone && !climbing) PlayClip("taunt");
		if (stunned || Kicking()) {
			//no steering while knocked about or mid kick: the push (or the plant) carries
			move = glm::vec2(0);
			hasInput = false;
		}

		//---ladders---
		const LadderZone* ladder = FindLadder(position);
		float climbInput = ladder ? glm::dot(glm::vec3(move.x, 0, move.y), ladder->climbDirection) : 0.0f;
		if (ladder && (climbing || climbInput > 0.4f) && !(grounded && climbInput < -0.2f)) climbing = true;
		else climbing = false;

		if (climbing) {
			climbPhase += dt * 7.0f * std::abs(climbInput);
			if (position.y >= ladder->topY) {
				//over the top and onto the roof
				velocity = ladder->climbDirection * 3.5f + glm::vec3(0, 1.5f, 0);
				climbing = false;
			}
			else {
				float vy = climbInput > 0.2f ? 3.4f : (climbInput < -0.2f ? -3.2f : 0.0f);
				velocity = ladder->climbDirection * 0.4f + glm::vec3(0, vy, 0);
				if (command.jump) {
					velocity = -ladder->climbDirection * 3.0f + glm::vec3(0, 3.5f, 0);
					climbing = false;
				}
			}
			rb->SetVelocity(velocity);
			//face the ladder
			bodyYaw = std::atan2(-ladder->climbDirection.x, -ladder->climbDirection.z);
		}
		else {
			//---walking, running, air---
			sprinting = command.sprint && hasInput && !crouching && !prone && !command.aim;
			float speed = sprinting ? 6.6f : 4.6f;
			if (crouching) speed = 2.3f;
			if (prone) speed = 1.3f;
			if (command.aim) speed *= 0.65f;

			//speeds are relative to whatever we stand on (the freight train carries you along)
			glm::vec2 target = move * speed + glm::vec2(platformVelocity.x, platformVelocity.z);

			//in the air: some steering, and letting go of the keys brakes you (aim your landing)
			float rate = grounded ? (hasInput ? 45.0f : 32.0f) : (hasInput ? 11.0f : 7.0f);
			if (stunned) rate = grounded ? 12.0f : 0.5f;
			glm::vec2 horizontal = MoveTowards(glm::vec2(velocity.x, velocity.z), target, rate * dt);
			velocity.x = horizontal.x;
			velocity.z = horizontal.y;

			if (jumpBuffer > 0.0f && coyote > 0.0f && !crouching && !prone && !stunned) {
				velocity.y = std::sqrt(2.0f * Gravity * 1.15f);
				jumpBuffer = 0.0f;
				coyote = 0.0f;
				grounded = false;
				squash = -0.18f; //stretch on take off
			}
			if (!grounded && velocity.y < 0.0f) {
				velocity.y -= Gravity * 0.6f * dt; //falls faster than it rises
				velocity.y = std::max(velocity.y, -28.0f);
			}
			rb->SetVelocity(velocity);

			//---facing---
			glm::vec3 face(0.0f);
			bool facingAim = command.aim || aimHold > 0.0f;
			if (facingAim) face = glm::vec3(-std::sin(command.aimYaw), 0, -std::cos(command.aimYaw));
			else if (hasInput) face = glm::vec3(move.x, 0, move.y);
			if (glm::length2(face) > 1e-6f) {
				float targetYaw = std::atan2(-face.x, -face.z);
				bodyYaw += WrapAngle(targetYaw - bodyYaw) * Smooth(facingAim ? 22.0f : 12.0f, dt);
				bodyYaw = WrapAngle(bodyYaw);
			}
		}

		UpdateWeapon(dt);
		Animate(dt, velocity);
	}

	void Character::UpdateWeapon(float dt) {
		fireCooldown -= dt;
		aimHold -= dt;
		if (reloadTimer > 0.0f) {
			reloadTimer -= dt;
			if (reloadTimer <= 0.0f) {
				reloadTimer = 0.0f;
				ammo = weapon.magazine;
			}
		}
		if (command.reload && ammo < weapon.magazine && reloadTimer <= 0.0f) reloadTimer = weapon.reloadTime;

		bool wantsFire = weapon.automatic ? command.fireHeld : command.fire;
		if (wantsFire && fireCooldown <= 0.0f && reloadTimer <= 0.0f && !climbing) {
			if (ammo > 0) {
				--ammo;
				fireCooldown = weapon.fireInterval;
				aimHold = 1.2f;
				recoil = 1.0f;
				timeSinceShot = 0.0f;
				FireWeapon(*world, *this);
				if (ammo == 0) reloadTimer = weapon.reloadTime; //empty: reload straight away
			}
			else {
				reloadTimer = weapon.reloadTime;
			}
		}
	}

	namespace {
		//one frame of the rig: a rotation per part, how far the hips drop/shift, and a tilt of the whole body
		using Pose = RigPose;
		glm::quat& R(Pose& p, Part part) { return p.rotation[static_cast<int>(part)]; }
	}

	void Character::Animate(float dt, const glm::vec3& velocity) {
		//speed over whatever we stand on, so riding the freight train doesn't make you run on the spot
		glm::vec3 relative = velocity - platformVelocity;
		float speed = glm::length(glm::vec2(relative.x, relative.z));
		float speedN = glm::clamp(speed / 6.5f, 0.0f, 1.0f);
		walkPhase += dt * (2.5f + speed * 1.7f) * (grounded ? 1.0f : 0.2f);
		crouchAmount = glm::mix(crouchAmount, crouching ? 1.0f : 0.0f, Smooth(14.0f, dt));
		proneAmount = glm::mix(proneAmount, prone ? 1.0f : 0.0f, Smooth(9.0f, dt));
		flinch = std::max(0.0f, flinch - dt * 5.0f);
		recoil = std::max(0.0f, recoil - dt * 9.0f);
		hitFlash = std::max(0.0f, hitFlash - dt * 8.0f);
		squash = glm::mix(squash, 0.0f, Smooth(10.0f, dt));
		float air = grounded || climbing ? 0.0f : glm::clamp(airTime * 5.0f, 0.0f, 1.0f);
		bool aiming = (command.aim || aimHold > 0.0f) && !climbing;
		float pitchDeg = glm::degrees(command.aimPitch);
		float breathe = std::sin(world->time * 2.2f) * 0.012f;

		//---upright: walk / run / jump / crouch / climb---
		Pose stand;
		{
			float swing = std::sin(walkPhase) * 38.0f * speedN * (1.0f - air);
			float lean = (sprinting ? 9.0f : 0.0f) + crouchAmount * 22.0f - flinch * 22.0f - recoil * 5.0f;
			float bob = std::abs(std::sin(walkPhase)) * 0.05f * speedN * (1.0f - air);
			stand.hips = glm::vec3(0, bob - crouchAmount * 0.38f, 0);
			R(stand, Part::Torso) = RotX(-lean) * RotZ(std::sin(walkPhase) * 3.0f * speedN);
			float headPitch = aiming ? pitchDeg * 0.45f : pitchDeg * 0.2f;
			R(stand, Part::Head) = RotX(lean * 0.7f + headPitch) * RotZ(-std::sin(walkPhase) * 2.0f * speedN);

			float thighL = swing, thighR = -swing;
			float shinL = -std::max(0.0f, std::sin(walkPhase - 1.3f)) * 60.0f * speedN;
			float shinR = -std::max(0.0f, std::sin(walkPhase + Pi - 1.3f)) * 60.0f * speedN;
			thighL = glm::mix(thighL, 40.0f, air);
			thighR = glm::mix(thighR, -12.0f, air);
			shinL = glm::mix(shinL, -55.0f, air);
			shinR = glm::mix(shinR, -25.0f, air);
			thighL = glm::mix(thighL, 75.0f + swing * 0.3f, crouchAmount);
			thighR = glm::mix(thighR, 75.0f - swing * 0.3f, crouchAmount);
			shinL = glm::mix(shinL, -100.0f, crouchAmount);
			shinR = glm::mix(shinR, -100.0f, crouchAmount);
			if (climbing) {
				float c = std::sin(climbPhase);
				thighL = 35.0f + c * 25.0f;
				thighR = 35.0f - c * 25.0f;
				shinL = shinR = -60.0f;
			}
			R(stand, Part::ThighL) = RotX(thighL) * RotZ(-3.0f);
			R(stand, Part::ThighR) = RotX(thighR) * RotZ(3.0f);
			R(stand, Part::ShinL) = RotX(shinL);
			R(stand, Part::ShinR) = RotX(shinR);

			float armSwing = swing * 0.8f;
			float spread = 8.0f + air * 45.0f;
			float elbow = 15.0f + speedN * 25.0f;
			R(stand, Part::UpperArmL) = RotX(-armSwing) * RotZ(-spread);
			R(stand, Part::UpperArmR) = RotX(armSwing) * RotZ(spread);
			R(stand, Part::LowerArmL) = RotX(elbow);
			R(stand, Part::LowerArmR) = RotX(elbow);
			if (aiming) {
				//gun arm straight out along the aim, kicked up by the recoil. undoes the torso lean so the aim stays true
				R(stand, Part::UpperArmR) = RotX(90.0f + pitchDeg + lean + recoil * 28.0f) * RotZ(3.0f);
				R(stand, Part::LowerArmR) = RotX(-recoil * 12.0f);
				R(stand, Part::UpperArmL) = RotX(35.0f + pitchDeg * 0.3f) * RotZ(-14.0f);
				R(stand, Part::LowerArmL) = RotX(40.0f);
			}
			if (climbing) {
				float c = std::sin(climbPhase);
				R(stand, Part::UpperArmL) = RotX(150.0f + c * 22.0f) * RotZ(-8.0f);
				R(stand, Part::UpperArmR) = RotX(150.0f - c * 22.0f) * RotZ(8.0f);
				R(stand, Part::LowerArmL) = R(stand, Part::LowerArmR) = RotX(10.0f);
			}
		}

		//---lying flat: belly down, crawling on elbows, gun out front---
		Pose pose = stand;
		if (proneAmount > 0.001f) {
			Pose flat;
			flat.bodyPitch = -86.0f;
			flat.bodyDrop = 0.7f;
			float crawl = std::sin(walkPhase * 0.8f) * speedN * 3.0f;
			crawl = glm::clamp(crawl, -1.0f, 1.0f);
			R(flat, Part::Head) = RotX(62.0f + pitchDeg * 0.5f);
			R(flat, Part::ThighL) = RotX(8.0f + crawl * 14.0f) * RotZ(-6.0f);
			R(flat, Part::ThighR) = RotX(8.0f - crawl * 14.0f) * RotZ(6.0f);
			R(flat, Part::ShinL) = RotX(-15.0f - std::max(0.0f, crawl) * 35.0f);
			R(flat, Part::ShinR) = RotX(-15.0f - std::max(0.0f, -crawl) * 35.0f);
			//arms point along the body's up = forward on the ground. 180 + pitch = level with the aim
			R(flat, Part::UpperArmL) = RotX(150.0f + crawl * 25.0f) * RotZ(-22.0f);
			R(flat, Part::LowerArmL) = RotX(35.0f);
			if (aiming) {
				R(flat, Part::UpperArmR) = RotX(180.0f + pitchDeg + recoil * 20.0f) * RotZ(6.0f);
				R(flat, Part::LowerArmR) = RotX(-recoil * 10.0f);
			}
			else {
				R(flat, Part::UpperArmR) = RotX(150.0f - crawl * 25.0f) * RotZ(22.0f);
				R(flat, Part::LowerArmR) = RotX(35.0f);
			}
			pose = Blend(stand, flat, proneAmount);
		}

		//---kick: plant, swing the right boot up, lean back for balance---
		if (kickTimer > 0.0f && !AnimLibrary::Get().Find("kick")) { //fallback when the Blender clip is missing
			float t = 1.0f - kickTimer / 0.45f;
			float weight = glm::clamp(std::sin(t * Pi) * 1.6f, 0.0f, 1.0f);
			Pose kick = pose;
			float extend = glm::smoothstep(0.1f, 0.35f, t);
			R(kick, Part::ThighR) = RotX(glm::mix(40.0f, 100.0f, extend));
			R(kick, Part::ShinR) = RotX(glm::mix(-80.0f, -5.0f, extend));
			R(kick, Part::ThighL) = RotX(-12.0f);
			R(kick, Part::ShinL) = RotX(-10.0f);
			R(kick, Part::Torso) = RotX(18.0f);
			R(kick, Part::Head) = RotX(-10.0f);
			R(kick, Part::UpperArmL) = RotX(40.0f) * RotZ(-50.0f);
			R(kick, Part::UpperArmR) = RotX(30.0f) * RotZ(50.0f);
			kick.hips = glm::vec3(0, -0.05f, 0.08f);
			pose = Blend(pose, kick, weight);
		}

		//---Blender clips (kick, taunt, victory) on top, faded in and out---
		if (clip) {
			clipTime += dt;
			float duration = clip->Duration();
			bool finished = !clipLoop && clipTime >= duration;
			float fadeIn = glm::clamp(clipTime / 0.08f, 0.0f, 1.0f);
			float fadeOut = clipLoop ? 1.0f : glm::clamp((duration - clipTime) / 0.1f, 0.0f, 1.0f);
			if (finished) clip = nullptr;
			else pose = Blend(pose, clip->Sample(clipTime), std::min(fadeIn, fadeOut));
		}

		//---apply---
		TransformComponent* bt = body->GetComponent<TransformComponent>();
		glm::quat facing = RotY(bodyYaw);
		bt->SetRotation(facing * pose.bodyRotation * RotX(pose.bodyPitch));
		bt->SetSize({ 1.0f + squash * 0.5f, 1.0f - squash, 1.0f + squash * 0.5f });
		bt->SetPosition(glm::vec3(0, -CharacterHalfHeight * squash - pose.bodyDrop, 0) + facing * pose.bodyOffset);
		for (int i = 0; i < PartCount; ++i) {
			Part p = static_cast<Part>(i);
			const PartDef& def = GetPartDef(p);
			TransformComponent* t = pivots[i]->GetComponent<TransformComponent>();
			glm::vec3 position = IsLeg(p) ? GetPartDef(Part::Torso).pivot + def.pivot : def.pivot;
			if (p == Part::Torso || IsLeg(p)) position += pose.hips;
			t->SetPosition(position);
			t->SetRotation(pose.rotation[i]);
		}
		pivots[static_cast<int>(Part::Torso)]->GetComponent<TransformComponent>()->SetSize({ 1.0f, 1.0f + breathe * (1.0f - proneAmount), 1.0f });

		//white hit flash
		glm::vec3 boost(hitFlash * 0.9f);
		for (GameObject* v : visuals) v->GetComponent<MeshRenderer>()->emissiveBoost = boost;
	}
}

namespace noir {
	void Character::Despawn() {
		if (dead) return;
		dead = true;
		world->Remove(this);
		world->scene->DestroyObject(*owner);
	}
}

namespace noir {
	bool Character::PlayClip(const std::string& name, bool loop) {
		const AnimClip* found = AnimLibrary::Get().Find(name);
		if (!found) return false;
		clip = found;
		clipTime = 0.0f;
		clipLoop = loop;
		return true;
	}
}
