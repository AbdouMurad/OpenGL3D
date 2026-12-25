#include "Combat.h"
#include "Effects.h"
#include <random>

namespace noir {
	namespace {
		std::mt19937& Rng() {
			static std::mt19937 rng(99);
			return rng;
		}
	}

	WeaponStats PlayerRevolver() {
		WeaponStats w;
		w.damage = 55.0f;	   //two to the body, one to the head
		w.headMultiplier = 3.0f;
		w.fireInterval = 0.26f;
		w.magazine = 6;
		w.reloadTime = 1.4f;
		w.spreadDegrees = 0.0f;
		w.impulse = 14.0f;
		w.flashColor = glm::vec3(1.0f, 0.82f, 0.25f);
		return w;
	}
	WeaponStats GoonRevolver() {
		WeaponStats w;
		w.damage = 9.0f;
		w.headMultiplier = 1.5f;
		w.fireInterval = 0.9f;
		w.magazine = 6;
		w.reloadTime = 2.2f;
		w.spreadDegrees = 2.2f;
		w.impulse = 8.0f;
		w.flashColor = glm::vec3(1.0f, 0.78f, 0.25f);
		return w;
	}
	WeaponStats GoonTommy() {
		WeaponStats w;
		w.damage = 5.0f;
		w.headMultiplier = 1.5f;
		w.fireInterval = 0.1f;
		w.magazine = 20;
		w.reloadTime = 2.6f;
		w.spreadDegrees = 4.0f;
		w.automatic = true;
		w.impulse = 5.0f;
		w.flashColor = glm::vec3(1.0f, 0.7f, 0.2f);
		w.model = WeaponModel::Tommy;
		return w;
	}
	WeaponStats BossRevolver() {
		WeaponStats w = GoonRevolver();
		w.damage = 14.0f;
		w.fireInterval = 0.5f;
		w.spreadDegrees = 1.6f;
		w.magazine = 6;
		w.reloadTime = 1.6f;
		w.impulse = 12.0f;
		return w;
	}

	glm::vec3 Spread(const glm::vec3& direction, float degrees) {
		if (degrees <= 0.0f) return direction;
		std::normal_distribution<float> gauss(0.0f, glm::radians(degrees) * 0.5f);
		glm::vec3 d = glm::normalize(direction);
		glm::vec3 helper = std::abs(d.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
		glm::vec3 right = glm::normalize(glm::cross(d, helper));
		glm::vec3 up = glm::cross(right, d);
		return glm::normalize(d + right * gauss(Rng()) + up * gauss(Rng()));
	}

	void FireWeapon(NoirWorld& world, Character& shooter) {
		Scene& scene = *world.scene;
		const WeaponStats& weapon = shooter.weapon;
		glm::vec3 muzzle = shooter.MuzzlePosition();
		glm::vec3 origin = shooter.command.aimOrigin;
		glm::vec3 aim = glm::normalize(shooter.command.aimDirection);

		for (int pellet = 0; pellet < weapon.pellets; ++pellet) {
			glm::vec3 direction = Spread(aim, weapon.spreadDegrees);

			RaycastOptions options;
			options.ignore = shooter.getOwner();
			options.maxDistance = weapon.range;
			options.layerMask = ~Layer::Lamp; //lamps don't stop bullets, they just get knocked about (below)
			RaycastHit hit;
			bool hasHit = scene.Raycast(origin, direction, hit, options);
			glm::vec3 end = hasHit ? hit.point : origin + direction * weapon.range;

			//any hanging lamp along the way swings
			{
				RaycastOptions lampOptions;
				lampOptions.layerMask = Layer::Lamp;
				lampOptions.maxDistance = glm::distance(origin, end);
				RaycastHit lampHit;
				if (world.onLampHit && scene.Raycast(origin, direction, lampHit, lampOptions)) {
					world.onLampHit(*lampHit.collider->getOwner(), direction);
					world.effects->Impact(lampHit.point, -direction, false);
				}
			}

			//the aim ray starts at the camera: make sure nothing sits between the gun and that point
			//(shooting round a corner the camera can see past but the gun can't)
			glm::vec3 fromMuzzle = end - muzzle;
			float muzzleDistance = glm::length(fromMuzzle);
			if (muzzleDistance > 0.05f) {
				RaycastHit blocker;
				RaycastOptions blockOptions = options;
				blockOptions.maxDistance = muzzleDistance - 0.05f;
				if (scene.Raycast(muzzle, fromMuzzle, blocker, blockOptions)) {
					hit = blocker;
					hasHit = true;
					end = blocker.point;
					direction = glm::normalize(fromMuzzle);
				}
			}

			world.effects->Tracer(muzzle + glm::normalize(end - muzzle) * 0.25f, end);
			if (!hasHit) continue;

			GameObject* target = hit.collider->getOwner();
			Character* victim = target->GetComponent<Character>();
			if (victim && !victim->dead) {
				HitInfo info;
				info.attacker = &shooter;
				info.point = hit.point;
				info.direction = direction;
				info.headshot = hit.collider == victim->headCollider;
				info.damage = weapon.damage * (info.headshot ? weapon.headMultiplier : 1.0f);
				info.impulse = weapon.impulse;
				victim->TakeHit(info);
				world.effects->Impact(hit.point, hit.normal, true);
			}
			else {
				//ragdolls jump, crates skid
				RigidBodyComponent* body = hit.collider->GetRigidBody();
				if (body && !body->IsStatic()) {
					glm::vec3 impulse = direction * weapon.impulse * 1.6f + glm::vec3(0, weapon.impulse * 0.25f, 0);
					body->AddImpulse(impulse);
					body->AddAngularImpulse(glm::cross(hit.point - body->GetCenterMass(), impulse) * 0.5f);
				}
				world.effects->Impact(hit.point, hit.normal, hit.collider->layer == Layer::Ragdoll);
			}
		}

		world.effects->MuzzleFlash(muzzle, aim, weapon.flashColor);
		world.noisePosition = muzzle;
		world.noiseTime = world.time;
		world.noiseTeam = shooter.team;
	}
}
