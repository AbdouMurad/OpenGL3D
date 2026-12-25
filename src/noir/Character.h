#pragma once

#include "World.h"
#include "Models.h"
#include "Train.h"
#include <array>
#include <memory>

namespace noir {

	//everything a character wants to do this frame. filled by a Brain: local input, AI or (later) the network
	//plain data on purpose, so it can be sent as is
	struct CharacterCommand {
		glm::vec2 move = glm::vec2(0.0f);	 //world x/z, length <= 1
		float aimYaw = 0.0f;				 //radians, 0 = looking down -z
		float aimPitch = 0.0f;				 //radians, + = up
		glm::vec3 aimOrigin = glm::vec3(0);	 //where the shot's ray starts (player: the camera ray, AI: its gun)
		glm::vec3 aimDirection = glm::vec3(0, 0, -1);
		bool jump = false;		//pressed this frame
		bool jumpHeld = false;
		bool sprint = false;
		bool crouch = false;	//held: duck (under low bridges, behind cover)
		bool prone = false;		//lie flat: crawl, the only way under a tunnel on the roof
		bool kick = false;		//pressed this frame: boot whoever is in front of you
		bool taunt = false;		//pressed this frame: a "come on then" gesture (goons, when they spot you)
		bool aim = false;		//held: slower, facing the aim
		bool fire = false;		//pressed this frame
		bool fireHeld = false;
		bool reload = false;
	};

	struct WeaponStats {
		float damage = 34.0f;
		float headMultiplier = 3.0f;
		float fireInterval = 0.3f;
		int magazine = 6;
		float reloadTime = 1.5f;
		int pellets = 1;
		float spreadDegrees = 0.0f;
		bool automatic = false;
		float range = 80.0f;
		float impulse = 9.0f; //shove on whatever it hits
		glm::vec3 flashColor = glm::vec3(1.0f, 0.82f, 0.3f);
		WeaponModel model = WeaponModel::Revolver;
	};

	class Character;
	struct AnimClip;
	class Brain {
	public:
		virtual ~Brain() = default;
		//fill self.command for this frame
		virtual void Think(Character& self, float dt) = 0;
	};

	class Character : public Component {
	public:
		//lookKey: outfits with the same key share their models
		Character(NoirWorld* world, Team team, const std::string& lookKey, const Outfit& outfit, const WeaponStats& weapon, float health);

		void Start() override;
		void Update(float dt) override;

		NoirWorld* world;
		Team team;
		CharacterCommand command;
		std::unique_ptr<Brain> brain;
		std::string label;

		float health;
		float maxHealth;
		bool dead = false;
		bool invulnerable = false;
		float timeSinceHurt = 100.0f;
		float timeSinceShot = 100.0f;

		WeaponStats weapon;
		int ammo;
		float fireCooldown = 0.0f;
		float reloadTimer = 0.0f;

		bool grounded = false;
		bool climbing = false;
		bool crouching = false;
		bool prone = false;
		bool sprinting = false;

		glm::vec3 Position() const;
		glm::vec3 Velocity() const;
		glm::vec3 HeadPosition() const;
		glm::vec3 ChestPosition() const;
		glm::vec3 MuzzlePosition() const;
		float FacingYaw() const { return bodyYaw; }
		bool OnRoof() const;
		bool IsReloading() const { return reloadTimer > 0.0f; }
		float ReloadProgress() const { return weapon.reloadTime > 0.0f ? 1.0f - reloadTimer / weapon.reloadTime : 1.0f; }

		void TakeHit(const HitInfo& hit);
		//shoved: velocity replaced, no control for `stun` seconds (kicks, explosions)
		void Knockback(const glm::vec3& velocity, float stun);
		bool Kicking() const { return kickTimer > 0.0f; }
		bool LowProfile() const { return crouching || prone; }
		void Kill(const HitInfo& hit);
		//gone without a body (rode off on the freight train)
		void Despawn();
		//put back on its feet somewhere (respawn)
		void Teleport(const glm::vec3& position, float yawDegrees);

		//play a Blender clip (assets/anim/<name>.json) over the procedural animation. false if it isn't there
		bool PlayClip(const std::string& name, bool loop = false);
		bool IsPlayingClip() const { return clip != nullptr; }

		//rig, read by the ragdoll when it takes over
		GameObject* body = nullptr; //under the root: turns to face, squashes
		std::array<GameObject*, PartCount> pivots{};
		std::array<GameObject*, PartCount> visuals{};
		CharacterModels models;
		ColliderComponent* bodyCollider = nullptr;
		ColliderComponent* headCollider = nullptr;

	private:
		Outfit outfit;
		std::string lookKey;
		float bodyYaw = 0.0f;
		float walkPhase = 0.0f;
		float aimHold = 0.0f;	 //> 0: keep the gun up and face the aim
		float recoil = 0.0f;
		float flinch = 0.0f;
		float hitFlash = 0.0f;
		float squash = 0.0f;	 //landing squash, + = flatter
		float lowestAirVelocity = 0.0f;
		float coyote = 0.0f;
		float jumpBuffer = 0.0f;
		float crouchAmount = 0.0f; //smoothed 0..1
		float airTime = 0.0f;
		float climbPhase = 0.0f;

		bool CheckGround() const;
		const LadderZone* FindLadder(const glm::vec3& p) const;
		void ApplyStance();
		GameObject* CheckGroundObject() const;
		void UpdateKick(float dt);
		float proneAmount = 0.0f;
		glm::vec3 platformVelocity = glm::vec3(0); //what we stand on is moving this fast
		float stunTimer = 0.0f;	 //knocked back: no control, the push carries
		float kickTimer = 0.0f;	 //> 0 while the kick plays
		float kickCooldown = 0.0f;
		bool kickLanded = false;
		float kickDuration = 0.45f;
		const AnimClip* clip = nullptr;
		float clipTime = 0.0f;
		bool clipLoop = false;
		void Animate(float dt, const glm::vec3& velocity);
		void UpdateWeapon(float dt);
	};
}
