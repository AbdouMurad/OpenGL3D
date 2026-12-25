#pragma once

#include "Character.h"

namespace noir {

	WeaponStats PlayerRevolver();
	WeaponStats GoonRevolver();
	WeaponStats GoonTommy();
	WeaponStats BossRevolver();

	//one trigger pull: hitscan ray(s) along shooter.command.aimOrigin/aimDirection
	//damages characters, shoves ragdolls and props, and makes the flash + tracer + noise
	void FireWeapon(NoirWorld& world, Character& shooter);

	//nudge a direction randomly inside a cone
	glm::vec3 Spread(const glm::vec3& direction, float degrees);
}
