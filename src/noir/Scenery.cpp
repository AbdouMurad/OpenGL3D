#include "Scenery.h"
#include "Models.h"
#include "Character.h"
#include "Ragdoll.h"
#include "Effects.h"
#include <random>

namespace noir {
	using namespace Palette;
	using namespace TrainDims;

	namespace {
		GameObject& Prop(Scene& scene, ModelHandle model, const glm::vec3& position, float yawDegrees = 0.0f, float scale = 1.0f, bool shadows = false) {
			GameObject& o = scene.CreateObject();
			o.SetName("scenery");
			TransformComponent* t = o.GetComponent<TransformComponent>();
			t->SetPosition(position);
			t->SetRotation(glm::vec3(0, yawDegrees, 0));
			t->SetSize(glm::vec3(scale));
			o.AddComponent<MeshRenderer>(model)->castShadows = shadows;
			return o;
		}
	}

	void Scenery::Build(Scene& scene, const TrainLayout& layout, const glm::vec3& moonDirection) {
		train = &layout;
		items.clear();
		scroll = 0.0f;
		Models& m = Models::Get();
		std::mt19937 rng(2024);
		auto random = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

		zAhead = layout.frontZ - 230.0f;
		zBehind = layout.rearZ + 110.0f;
		const float span = zBehind - zAhead;

		//---static: ground, ballast, rails, wires (they look the same moving or not)---
		{
			MeshBuilder b;
			b.BoxMinMax({ -260, -1.0f, zAhead - 300 }, { 260, 0.0f, zBehind + 300 }, M(0.13f, 0.14f, 0.12f, 1.0f));
			b.BoxMinMax({ -2.4f, 0.0f, zAhead - 300 }, { 2.4f, 0.06f, zBehind + 300 }, M(0.26f, 0.25f, 0.24f, 1.0f));
			for (float x : { -0.72f, 0.72f })
				b.BoxMinMax({ x - 0.04f, 0.14f, zAhead - 300 }, { x + 0.04f, 0.26f, zBehind + 300 }, M(0.45f, 0.45f, 0.48f, 0.3f));
			//second track beside this one
			b.BoxMinMax({ 3.0f, 0.0f, zAhead - 300 }, { 7.0f, 0.06f, zBehind + 300 }, M(0.24f, 0.23f, 0.22f, 1.0f));
			for (float x : { 4.28f, 5.72f })
				b.BoxMinMax({ x - 0.04f, 0.14f, zAhead - 300 }, { x + 0.04f, 0.26f, zBehind + 300 }, M(0.4f, 0.4f, 0.43f, 0.3f));
			for (float x : { -6.25f, -5.45f, -4.75f })
				b.BoxMinMax({ x - 0.012f, 6.68f, zAhead - 300 }, { x + 0.012f, 6.71f, zBehind + 300 }, M(0.1f, 0.1f, 0.1f));
			GameObject& ground = scene.CreateObject();
			ground.SetName("ground");
			ground.AddComponent<MeshRenderer>(b.Build())->castShadows = false;

			GameObject& floor = scene.CreateObject();
			floor.SetName("ground collider");
			floor.GetComponent<TransformComponent>()->SetPosition({ 0, -0.5f, (zAhead + zBehind) * 0.5f });
			ColliderComponent* c = floor.AddComponent<ColliderComponent>(SHAPE::Box);
			c->SetHalfExtent({ 80.0f, 0.5f, span });
			c->layer = Layer::World;
		}

		//---scrolling---
		for (float z = zAhead; z < zBehind; z += 16.0f) {
			Add(Prop(scene, m.tieStrip, { 0, 0, z }), { 0, 0, z });
			Add(Prop(scene, m.tieStrip, { 5.0f, 0, z + 5.0f }), { 5.0f, 0, z + 5.0f });
		}
		for (float z = zAhead; z < zBehind; z += 36.0f)
			Add(Prop(scene, m.telegraphPole, { -5.5f, 0, z }), { -5.5f, 0, z });
		for (int i = 0; i < 70; ++i) {
			float side = random(0, 1) > 0.5f ? 1.0f : -1.0f;
			float x = side * random(10.0f, 60.0f);
			float z = random(zAhead, zBehind);
			float s = random(0.8f, 1.5f);
			Add(Prop(scene, random(0, 1) > 0.4f ? m.tree : m.treeTall, { x, 0, z }, random(0, 360), s), { x, 0, z });
		}
		for (int i = 0; i < 26; ++i) {
			float side = i % 2 ? 1.0f : -1.0f;
			float x = side * random(70.0f, 140.0f);
			float z = zAhead + span * (i + random(0.0f, 0.8f)) / 26.0f;
			ModelHandle model = m.buildings[i % m.buildings.size()];
			Add(Prop(scene, model, { x, 0, z }, random(-15, 15) + (side > 0 ? 90.0f : -90.0f), random(1.0f, 1.6f)), { x, 0, z });
		}
		//sodium lamps on the far side: pools of orange light sweep through the cars as they pass
		for (int i = 0; i < 3; ++i) {
			float z = zAhead + span * (i + 0.3f) / 3.0f;
			GameObject& post = Prop(scene, m.lampPost, { 8.6f, 0, z }, 0.0f, 1.0f, true);
			GameObject& light = scene.CreateObject();
			light.GetComponent<TransformComponent>()->parent = post.GetComponent<TransformComponent>();
			light.GetComponent<TransformComponent>()->SetPosition({ -0.9f, 4.0f, 0 });
			PointLightComponent* pl = light.AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.55f, 0.18f), 4.0f, 11.0f);
			pl->reveal = 1.0f;
			Add(post, { 8.6f, 0, z });
		}
		for (int i = 0; i < 2; ++i) {
			float z = zAhead + span * (i + 0.75f) / 2.0f;
			GameObject& post = Prop(scene, m.signalPost, { -3.2f, 0, z });
			GameObject& light = scene.CreateObject();
			light.GetComponent<TransformComponent>()->parent = post.GetComponent<TransformComponent>();
			light.GetComponent<TransformComponent>()->SetPosition({ 0, 4.85f, -0.6f });
			PointLightComponent* pl = light.AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.12f, 0.08f), 2.0f, 5.0f);
			pl->reveal = 1.0f;
			Add(post, { -3.2f, 0, z });
		}

		//---hazards: the low bridge (red warning lamps) and the tunnel (dim lamps along its walls)---
		bridge = &Prop(scene, m.gantry, { 0, 0, -2000.0f }, 0.0f, 1.0f, true);
		for (float x : { -2.5f, 2.5f, 5.0f }) {
			GameObject& light = scene.CreateObject();
			light.GetComponent<TransformComponent>()->parent = bridge->GetComponent<TransformComponent>();
			light.GetComponent<TransformComponent>()->SetPosition({ x, 5.2f, 0.6f });
			PointLightComponent* pl = light.AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.1f, 0.06f), 3.0f, 6.0f);
			pl->reveal = 1.0f;
		}
		tunnel = &Prop(scene, m.tunnel, { 0, 0, -2000.0f }, 0.0f, 1.0f, true);
		for (float z = 6.0f; z < TunnelLength; z += 14.0f) {
			for (float x : { -9.0f, 9.0f }) {
				GameObject& light = scene.CreateObject();
				light.GetComponent<TransformComponent>()->parent = tunnel->GetComponent<TransformComponent>();
				light.GetComponent<TransformComponent>()->SetPosition({ x > 0 ? 3.3f : -4.2f, 4.75f, z + (x > 0 ? 7.0f : 0.0f) });
				PointLightComponent* pl = light.AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.5f, 0.15f), 1.8f, 7.5f);
				pl->reveal = 1.0f;
			}
		}
		hazardCount = 0;
		hazard = HazardKind::LowBridge;
		hazardZ = layout.frontZ - 900.0f; //first one ~40 s in

		//moon, far away against the light direction
		moonOffset = -glm::normalize(moonDirection) * 260.0f + glm::vec3(0, 40, 0);
		moon = &Prop(scene, m.moon, moonOffset);
	}

	float Scenery::HazardLength() const { return hazard == HazardKind::Tunnel ? TunnelLength : 0.8f; }

	void Scenery::Summon(HazardKind kind, float distanceAhead, float z) {
		hazard = kind;
		hazardZ = z - distanceAhead;
	}

	void Scenery::NextHazard() {
		static std::mt19937 rng(77);
		++hazardCount;
		//alternate, with the odd repeat
		bool tunnelNext = (hazardCount % 2 == 1) != (std::uniform_real_distribution<float>(0, 1)(rng) < 0.25f);
		hazard = tunnelNext ? HazardKind::Tunnel : HazardKind::LowBridge;
		hazardZ = train->frontZ - std::uniform_real_distribution<float>(650.0f, 1000.0f)(rng);
	}

	//anyone too tall on a roof (ours or the freight's) when the hazard reaches them is swatted off backwards
	void Scenery::Swat(NoirWorld& world, float previousZ, float z) {
		constexpr float RoofLine = 4.3f; //root height above which you're up on a roof
		auto under = [&](float pz) {
			if (hazard == HazardKind::LowBridge) return pz > previousZ && pz <= z + 0.3f;
			return pz <= z && pz >= z - TunnelLength; //anywhere under the tunnel's ceiling
		};
		std::vector<Character*> victims;
		for (Character* c : world.characters) {
			glm::vec3 p = c->Position();
			if (p.y < RoofLine || !under(p.z)) continue;
			bool safe = hazard == HazardKind::LowBridge ? c->LowProfile() : c->prone;
			if (!safe) victims.push_back(c);
		}
		for (Character* c : victims) {
			HitInfo hit;
			hit.damage = 1000.0f;
			hit.environmental = true;
			hit.direction = glm::vec3(0, 0.2f, 1.0f);
			hit.point = c->HeadPosition();
			world.effects->Burst(c->HeadPosition(), 6);
			c->TakeHit(hit);
		}
		world.ragdolls->ForEachPart([&](GameObject& part) {
			glm::vec3 p = part.GetComponent<TransformComponent>()->GetPosition();
			float ceiling = hazard == HazardKind::LowBridge ? 5.6f : 4.75f;
			if (under(p.z) && p.y > ceiling - 0.3f) {
				if (RigidBodyComponent* rb = part.GetComponent<RigidBodyComponent>()) rb->SetVelocity(rb->GetVelocity() + glm::vec3(0, -1.0f, 15.0f));
			}
		});
	}

	void Scenery::Update(float dt, NoirWorld& world) {
		float step = world.trainSpeed * dt;
		scroll += step;
		const float span = zBehind - zAhead;
		for (Item& item : items) {
			float z = item.base.z + std::fmod(scroll, span);
			if (z > zBehind) z -= span;
			item.object->GetComponent<TransformComponent>()->SetPosition({ item.base.x, item.base.y, z });
		}

		float previous = hazardZ;
		hazardZ += step;
		Swat(world, previous, hazardZ);
		if (hazardZ - HazardLength() > train->rearZ + 60.0f) NextHazard(); //its tail is well behind us
		GameObject* active = hazard == HazardKind::LowBridge ? bridge : tunnel;
		GameObject* idle = hazard == HazardKind::LowBridge ? tunnel : bridge;
		//the tunnel model runs from its portal at local 0 towards +z, so it sits a length behind its leading edge
		active->GetComponent<TransformComponent>()->SetPosition({ 0, 0, hazardZ - (hazard == HazardKind::Tunnel ? TunnelLength : 0.0f) });
		active->GetComponent<MeshRenderer>()->visible = hazardZ > zAhead - 100.0f;
		idle->GetComponent<TransformComponent>()->SetPosition({ 0, 0, -3000.0f });
		idle->GetComponent<MeshRenderer>()->visible = false;

		if (world.player) {
			glm::vec3 p = world.player->Position();
			moon->GetComponent<TransformComponent>()->SetPosition(glm::vec3(p.x, 0, p.z) + moonOffset);
		}
	}
}
