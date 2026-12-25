#include "Ragdoll.h"
#include <random>

namespace noir {
	namespace {
		float Random(float a, float b) {
			static std::mt19937 rng(4242);
			return std::uniform_real_distribution<float>(a, b)(rng);
		}
		constexpr size_t MaxDolls = 12;
	}

	void Ragdolls::Spawn(Character& c, const HitInfo& hit) {
		Scene& scene = *world->scene;
		const int group = nextGroup++;
		glm::vec3 baseVelocity = c.Velocity();
		glm::vec3 direction = glm::length2(hit.direction) > 1e-6f ? glm::normalize(hit.direction) : glm::vec3(0, 0, 1);

		//cartoon knock back: the whole body is thrown along the shot, a little upwards
		glm::vec3 fling = hit.environmental
			? direction * 13.0f + glm::vec3(0, 5.0f, 0)
			: direction * (1.5f + hit.impulse * 0.12f) + glm::vec3(0, 1.8f, 0);

		Doll doll;
		std::array<RigidBodyComponent*, PartCount> bodies{};
		RigidBodyComponent* struck = nullptr;
		float struckDistance = 1e30f;

		for (int i = 0; i < PartCount; ++i) {
			Part part = static_cast<Part>(i);
			GameObject* visual = c.visuals[i];
			if (!visual) continue;
			TransformComponent* vt = visual->GetComponent<TransformComponent>();
			glm::vec3 position = vt->GetPosition();
			glm::quat rotation = vt->GetQuat();

			GameObject& o = scene.CreateObject();
			o.SetName("ragdoll");
			TransformComponent* t = o.GetComponent<TransformComponent>();
			t->SetPosition(position);
			t->SetRotation(rotation);
			o.AddComponent<MeshRenderer>(c.models.parts[i]);

			const PartDef& def = GetPartDef(part);
			ColliderComponent* collider = o.AddComponent<ColliderComponent>(SHAPE::Box);
			collider->SetHalfExtent(def.halfExtent);
			collider->layer = Layer::Ragdoll;
			collider->group = group;
			RigidBodyComponent* rb = o.AddComponent<RigidBodyComponent>();
			rb->SetMass(def.mass);
			rb->SetFriction(0.8f);
			rb->SetLinearDamping(0.08f);
			rb->SetAngularDamping(2.5f);

			glm::vec3 velocity = baseVelocity + fling;
			glm::vec3 spin(0.0f);
			if (part == Part::Hat) {
				//hats always come off
				velocity += glm::vec3(Random(-1, 1), hit.headshot ? 5.0f : 2.5f, Random(-1, 1)) + direction * 2.0f;
				spin = glm::vec3(Random(-8, 8), Random(-14, 14), Random(-8, 8));
			}
			else if (part == Part::Gun) {
				velocity += glm::vec3(Random(-2, 2), 2.5f, Random(-2, 2));
				spin = glm::vec3(Random(-10, 10), Random(-10, 10), Random(-10, 10));
			}
			rb->SetVelocity(velocity);
			rb->SetAngularVelocity(spin);
			bodies[i] = rb;
			doll.parts.push_back(&o);
			if (part == Part::Torso) doll.torso = &o;

			if (part != Part::Hat && part != Part::Gun) {
				float d = glm::distance2(position, hit.point);
				if (d < struckDistance) { struckDistance = d; struck = rb; }
			}
		}

		//joints at the living rig's pivots, cones around the bone direction
		for (int i = 0; i < PartCount; ++i) {
			Part part = static_cast<Part>(i);
			const PartDef& def = GetPartDef(part);
			if (part == Part::Hat || part == Part::Gun || def.parent == Part::Count) continue;
			RigidBodyComponent* parent = bodies[static_cast<int>(def.parent)];
			RigidBodyComponent* child = bodies[i];
			if (!parent || !child) continue;
			glm::vec3 anchor = c.pivots[i]->GetComponent<TransformComponent>()->GetPosition();
			glm::vec3 bone = c.visuals[i]->GetComponent<TransformComponent>()->GetPosition() - anchor;
			scene.AddBallJoint(parent, child, anchor, bone, def.coneDegrees);
		}

		if (struck && !hit.environmental) {
			glm::vec3 impulse = direction * hit.impulse * 1.4f;
			struck->AddImpulse(impulse);
			struck->AddAngularImpulse(glm::cross(hit.point - struck->GetCenterMass(), impulse) * 0.6f);
		}

		dolls.push_back(doll);
		//too many: drop the oldest (but never the one the camera follows)
		while (dolls.size() > MaxDolls) {
			auto oldest = std::find_if(dolls.begin(), dolls.end(), [this](const Doll& d) { return d.torso != protectedTorso; });
			if (oldest == dolls.end()) break;
			Destroy(*oldest);
			dolls.erase(oldest);
		}
	}

	void Ragdolls::Destroy(Doll& doll) {
		for (GameObject* part : doll.parts) world->scene->DestroyObject(*part);
		doll.parts.clear();
		doll.torso = nullptr;
	}

	void Ragdolls::Update(float dt) {
		const TrainLayout& train = *world->train;
		for (Doll& doll : dolls) {
			doll.age += dt;
			if (!doll.torso) continue;
			glm::vec3 p = doll.torso->GetComponent<TransformComponent>()->GetPosition();
			//fell beside the track: the ground is "moving" backwards under the train, so the body goes with it
			if (world->OnFreight(p)) {
				//riding the freight train: move with it
				glm::vec3 carry = world->freight.velocity * dt;
				for (GameObject* part : doll.parts) part->GetComponent<TransformComponent>()->Translate(carry);
			}
			else if (!train.IsAboard(p) && p.y < TrainDims::FloorY + 0.3f) {
				glm::vec3 drag(0, 0, world->trainSpeed * dt);
				for (GameObject* part : doll.parts) part->GetComponent<TransformComponent>()->Translate(drag);
			}
			//hats and guns that fly off on their own
			for (GameObject* part : doll.parts) {
				TransformComponent* t = part->GetComponent<TransformComponent>();
				glm::vec3 pp = t->GetPosition();
				if (part != doll.torso && !train.IsAboard(pp) && !world->OnFreight(pp) && pp.y < TrainDims::FloorY && glm::distance(pp, p) > 3.0f)
					t->Translate(glm::vec3(0, 0, world->trainSpeed * dt));
			}
		}
		//gone far behind the train -> remove
		std::erase_if(dolls, [this, &train](Doll& doll) {
			if (!doll.torso) return true;
			glm::vec3 p = doll.torso->GetComponent<TransformComponent>()->GetPosition();
			if (doll.torso != protectedTorso && (p.z > train.rearZ + 90.0f || p.y < -30.0f)) {
				Destroy(doll);
				return true;
			}
			return false;
		});
	}
}
