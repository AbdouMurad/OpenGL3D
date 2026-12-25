#pragma once

#include "Shape.h"
#include "Components/GameObject.h"
#include <memory>

struct AABB {
	glm::vec3 max = glm::vec3(0);
	glm::vec3 min = glm::vec3(0);
};

class RigidBodyComponent;
class ColliderComponent : public Component {
public:
	ColliderComponent(SHAPE shape);

	AABB aabb;
	bool aabbValid = false; //aabb filled by the last physics step (raycasts use it to skip far colliders)
	std::unique_ptr<ColliderShape> shape = nullptr;
	Transform localOffset;

	glm::mat4 GetMatrix() const;

	bool IsTrigger() const;

	//filtering: two colliders only touch when each one's layer is in the other's mask
	//group: colliders sharing a non-zero group never touch each other (e.g. the parts of one ragdoll)
	uint32_t layer = 1;
	uint32_t collidesWith = ~0u;
	int group = 0;
	static bool CanCollide(const ColliderComponent& a, const ColliderComponent& b) {
		if (a.group != 0 && a.group == b.group) return false;
		return (a.layer & b.collidesWith) && (b.layer & a.collidesWith);
	}

	//setters notify the rigidbody so its inertia stays in sync with the shape
	void SetTrigger(bool trigger);
	void SetRadius(float radius);					//sphere only
	void SetHalfExtent(const glm::vec3& halfExtent);	//box only

	void Start() override;

	RigidBodyComponent* GetRigidBody();

private:
	bool isTrigger = false;

	void NotifyRigidBody();
};