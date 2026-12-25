#include "Freight.h"
#include "Models.h"
#include <random>
#include <algorithm>
#include <unordered_map>

namespace noir {
	using namespace Palette;
	using namespace TrainDims;

	namespace {
		constexpr float CarGap = 1.6f;
		constexpr float BoxRoofY = 3.9f;
		constexpr float WallTopY = 3.75f;

		std::mt19937& Rng() {
			static std::mt19937 rng(888);
			return rng;
		}
		float Random(float a, float b) { return std::uniform_real_distribution<float>(a, b)(Rng()); }

		//geometry + colliders in the freight's own space (x across its track, z from its front end backwards)
		struct FreightBuilder {
			Scene& scene;
			TransformComponent* root;
			MeshBuilder mesh;
			std::vector<LadderZone>& ladders;
			std::vector<glm::vec3>& goons;
			std::vector<glm::vec3>& pickups;

			void Collider(const glm::vec3& min, const glm::vec3& max) {
				GameObject& o = scene.CreateObject();
				o.SetName("freight");
				TransformComponent* t = o.GetComponent<TransformComponent>();
				t->parent = root;
				t->SetPosition((min + max) * 0.5f);
				ColliderComponent* c = o.AddComponent<ColliderComponent>(SHAPE::Box);
				c->SetHalfExtent((max - min) * 0.5f);
				c->layer = Layer::World;
			}
			void Solid(const glm::vec3& min, const glm::vec3& max, const Mat& m) {
				mesh.BoxMinMax(min, max, m);
				Collider(min, max);
			}
			void Light(const glm::vec3& p, const glm::vec3& color, float intensity, float range) {
				GameObject& o = scene.CreateObject();
				o.GetComponent<TransformComponent>()->parent = root;
				o.GetComponent<TransformComponent>()->SetPosition(p);
				o.AddComponent<PointLightComponent>(color, intensity, range)->reveal = 1.0f;
			}
			void Running(float z0, float z1) {
				Mat iron = M(0.1f, 0.1f, 0.11f, 0.5f);
				mesh.BoxMinMax({ -1.2f, 0.7f, z0 + 0.3f }, { 1.2f, FloorY - 0.25f, z1 - 0.3f }, iron);
				for (float bz : { z0 + 1.8f, z1 - 1.8f }) {
					mesh.BoxMinMax({ -1.05f, 0.3f, bz - 1.1f }, { 1.05f, 0.72f, bz + 1.1f }, iron);
					for (float dz : { -0.7f, 0.7f })
						for (float x : { -0.85f, 0.85f })
							mesh.Cylinder({ x, 0.42f, bz + dz }, 0.42f, 0.42f, 0.07f, 14, M(0.16f, 0.16f, 0.17f, 0.4f), AxisAngle({ 0, 0, 1 }, 90.0f));
				}
				mesh.BoxMinMax({ -0.15f, 0.85f, z1 - 0.3f }, { 0.15f, 1.05f, z1 + CarGap * 0.5f + 0.1f }, iron); //coupler
				mesh.BoxMinMax({ -0.15f, 0.85f, z0 - CarGap * 0.5f - 0.1f }, { 0.15f, 1.05f, z0 + 0.3f }, iron);
			}
			void Deck(float z0, float z1, const Mat& m) {
				Solid({ -HalfWidth, FloorY - 0.25f, z0 }, { HalfWidth, FloorY, z1 }, m);
			}
			void Ladder(float zWall, float x, float topY) {
				Mat iron = M(0.15f, 0.15f, 0.16f, 0.4f);
				for (float dx : { -0.22f, 0.22f })
					mesh.BoxMinMax({ x + dx - 0.025f, FloorY, zWall + 0.05f }, { x + dx + 0.025f, topY + 0.3f, zWall + 0.1f }, iron);
				for (float y = FloorY + 0.3f; y < topY + 0.2f; y += 0.32f)
					mesh.BoxMinMax({ x - 0.22f, y - 0.02f, zWall + 0.06f }, { x + 0.22f, y + 0.02f, zWall + 0.1f }, iron);
				ladders.push_back({ { x - 0.45f, FloorY - 0.1f, zWall }, { x + 0.45f, topY + 1.3f, zWall + 0.8f }, { 0, 0, -1 }, topY + CharacterHalfHeight + 0.05f });
			}

			void Boxcar(float z0, float length, const Mat& paint) {
				float z1 = z0 + length;
				Running(z0, z1);
				Deck(z0, z1, M(0.2f, 0.16f, 0.12f));
				Mat dark = M(paint.color.r * 0.6f, paint.color.g * 0.6f, paint.color.b * 0.6f);
				float mid = (z0 + z1) * 0.5f;
				//side towards us (-x) has an open sliding door: jump in from the baggage car
				Solid({ -HalfWidth, FloorY, z0 }, { -HalfWidth + 0.1f, WallTopY, mid - 1.2f }, paint);
				Solid({ -HalfWidth, FloorY, mid + 1.2f }, { -HalfWidth + 0.1f, WallTopY, z1 }, paint);
				Solid({ -HalfWidth, FloorY + 2.3f, mid - 1.2f }, { -HalfWidth + 0.1f, WallTopY, mid + 1.2f }, paint);
				mesh.BoxMinMax({ -HalfWidth - 0.08f, FloorY + 0.1f, mid + 1.2f }, { -HalfWidth - 0.02f, FloorY + 2.35f, mid + 3.5f }, dark); //door slid open
				Solid({ HalfWidth - 0.1f, FloorY, z0 }, { HalfWidth, WallTopY, z1 }, paint);
				Solid({ -HalfWidth, FloorY, z0 }, { HalfWidth, WallTopY, z0 + 0.1f }, paint);
				Solid({ -HalfWidth, FloorY, z1 - 0.1f }, { HalfWidth, WallTopY, z1 }, paint);
				//ribs and lettering bands
				for (float z = z0 + 0.8f; z < z1; z += 1.6f)
					for (float x : { -HalfWidth - 0.03f, HalfWidth })
						mesh.BoxMinMax({ x, FloorY, z - 0.04f }, { x + 0.03f, WallTopY, z + 0.04f }, dark);
				for (float x : { -HalfWidth - 0.025f, HalfWidth })
					mesh.BoxMinMax({ x, FloorY + 1.9f, z0 + 2.0f }, { x + 0.025f, FloorY + 2.15f, z0 + 5.5f }, M(0.85f, 0.83f, 0.75f));
				//walkable roof with a catwalk
				Solid({ -HalfWidth - 0.05f, WallTopY, z0 - 0.05f }, { HalfWidth + 0.05f, BoxRoofY, z1 + 0.05f }, M(0.22f, 0.2f, 0.19f));
				mesh.BoxMinMax({ -0.3f, BoxRoofY, z0 + 0.1f }, { 0.3f, BoxRoofY + 0.04f, z1 - 0.1f }, M(0.3f, 0.24f, 0.16f));
				//hay inside
				Solid({ 0.3f, FloorY, mid + 1.5f }, { HalfWidth - 0.1f, FloorY + 0.9f, mid + 3.0f }, M(0.75f, 0.62f, 0.3f, 1.0f));
				Ladder(z1, 1.0f, BoxRoofY);
				goons.push_back({ 0.0f, BoxRoofY + CharacterHalfHeight + 0.05f, mid + 2.0f });
				goons.push_back({ 0.4f, BoxRoofY + CharacterHalfHeight + 0.05f, mid - 3.5f });
				pickups.push_back({ 0.0f, BoxRoofY + 0.45f, mid - 1.0f });
			}

			void Flatcar(float z0, float length) {
				float z1 = z0 + length;
				Running(z0, z1);
				Deck(z0, z1, M(0.3f, 0.22f, 0.14f));
				Mat crate = M(0.48f, 0.34f, 0.18f);
				Mat strap = M(0.15f, 0.15f, 0.16f);
				//stacks of crates leave a lane down the middle-ish: cover across the gap
				struct Stack { float x0, x1, za, zb, h; };
				const Stack stacks[] = {
					{ -1.5f, -0.3f, 0.6f, 2.2f, 1.0f }, { 0.4f, 1.5f, 1.0f, 3.2f, 2.0f }, { -1.5f, -0.5f, 4.2f, 5.6f, 2.0f },
					{ 0.3f, 1.5f, 6.0f, 7.4f, 1.0f }, { -1.4f, 0.0f, 8.4f, 9.8f, 1.0f }, { 0.5f, 1.5f, 9.6f, 11.4f, 3.0f },
				};
				for (const Stack& s : stacks) {
					Solid({ s.x0, FloorY, z0 + s.za }, { s.x1, FloorY + s.h, z0 + s.zb }, crate);
					for (float y = FloorY + 0.5f; y < FloorY + s.h; y += 1.0f)
						mesh.BoxMinMax({ s.x0 - 0.01f, y - 0.03f, z0 + s.za - 0.01f }, { s.x1 + 0.01f, y + 0.03f, z0 + s.zb + 0.01f }, strap);
				}
				//stakes along the edges
				for (float z = z0 + 0.4f; z < z1; z += 1.5f)
					for (float x : { -HalfWidth, HalfWidth - 0.06f })
						mesh.BoxMinMax({ x, FloorY, z - 0.04f }, { x + 0.06f, FloorY + 0.6f, z + 0.04f }, M(0.3f, 0.2f, 0.12f));
				//a brakeman's lantern hung on a stake
				mesh.Box({ -1.4f, FloorY + 0.75f, z0 + 3.4f }, { 0.08f, 0.11f, 0.08f }, Glow(1.0f, 0.6f, 0.2f, 2.5f));
				Light({ -1.4f, FloorY + 0.9f, z0 + 3.4f }, glm::vec3(1.0f, 0.6f, 0.22f), 1.8f, 4.2f);
				goons.push_back({ 0.0f, FloorY + CharacterHalfHeight + 0.05f, z0 + 3.6f });
				goons.push_back({ -0.6f, FloorY + CharacterHalfHeight + 0.05f, z0 + 7.8f });
			}

			void Gondola(float z0, float length) {
				float z1 = z0 + length;
				Running(z0, z1);
				Mat black = M(0.1f, 0.1f, 0.11f, 0.5f);
				Deck(z0, z1, black);
				for (float x : { -HalfWidth, HalfWidth - 0.1f }) Solid({ x, FloorY, z0 }, { x + 0.1f, FloorY + 1.1f, z1 }, black);
				Solid({ -HalfWidth, FloorY, z0 }, { HalfWidth, FloorY + 1.1f, z0 + 0.1f }, black);
				Solid({ -HalfWidth, FloorY, z1 - 0.1f }, { HalfWidth, FloorY + 1.1f, z1 }, black);
				Mat barrel = M(0.42f, 0.28f, 0.16f);
				for (int k = 0; k < 6; ++k) {
					float bz = z0 + 1.2f + k * 1.4f;
					float bx = (k % 2) ? 0.9f : -0.9f;
					mesh.Cylinder({ bx, FloorY + 0.45f, bz }, 0.32f, 0.32f, 0.45f, 12, barrel);
					Collider({ bx - 0.32f, FloorY, bz - 0.32f }, { bx + 0.32f, FloorY + 0.9f, bz + 0.32f });
				}
				//red marker lamp on the back corner
				mesh.Box({ HalfWidth - 0.1f, FloorY + 1.3f, z1 + 0.05f }, { 0.08f, 0.1f, 0.06f }, Glow(1.0f, 0.1f, 0.06f, 3.0f));
				Light({ HalfWidth - 0.1f, FloorY + 1.4f, z1 + 0.5f }, glm::vec3(1.0f, 0.12f, 0.06f), 1.8f, 4.0f);
				goons.push_back({ 0.0f, FloorY + CharacterHalfHeight + 0.05f, (z0 + z1) * 0.5f });
			}
		};
	}

	void FreightTrain::Build(Scene& scene, const TrainLayout& layout) {
		train = &layout;
		localLadders.clear();
		localGoonSpots.clear();
		root = &scene.CreateObject();
		root->SetName("freight train");
		platform = root->AddComponent<MovingPlatform>();
		TransformComponent* rt = root->GetComponent<TransformComponent>();

		localPickupSpots.clear();
		FreightBuilder b{ scene, rt, MeshBuilder(), localLadders, localGoonSpots, localPickupSpots };
		float z = 0.0f;
		b.Boxcar(z, 13.0f, M(0.5f, 0.17f, 0.1f)); z += 13.0f + CarGap;
		b.Flatcar(z, 12.0f); z += 12.0f + CarGap;
		b.Boxcar(z, 13.0f, M(0.2f, 0.28f, 0.36f)); z += 13.0f + CarGap;
		b.Gondola(z, 10.0f); z += 10.0f + CarGap;
		b.Boxcar(z, 13.0f, M(0.45f, 0.38f, 0.15f)); z += 13.0f + CarGap;
		b.Flatcar(z, 12.0f); z += 12.0f + CarGap;
		b.Boxcar(z, 13.0f, M(0.3f, 0.3f, 0.3f)); z += 13.0f;
		length = z;

		static ModelHandle model = 0; //same every restart
		if (!model) model = b.mesh.Build();
		else b.mesh.Clear();
		GameObject& visual = scene.CreateObject();
		visual.GetComponent<TransformComponent>()->parent = rt;
		visual.AddComponent<MeshRenderer>(model);

		localMin = glm::vec3(-HalfWidth - 0.4f, FloorY + 0.4f, -0.5f); //from deck level up: the ground beside it doesn't count
		localMax = glm::vec3(HalfWidth + 0.4f, 7.0f, length + 0.5f);

		//alongside: centred on our train
		float ourMid = (layout.rearZ + layout.frontZ) * 0.5f;
		alongsideZ = ourMid - length * 0.5f;
		awayZ = layout.rearZ + 600.0f;
		state = State::Away;
		timer = 22.0f;
		z = awayZ;
		this->z = awayZ;
		velocity = 0.0f;
		rt->SetPosition({ TrackX, 0.0f, this->z });
	}

	std::vector<glm::vec3> FreightTrain::GoonSpots() const {
		std::vector<glm::vec3> spots;
		for (const glm::vec3& p : localGoonSpots) spots.push_back(p + glm::vec3(TrackX, 0, z));
		//roofs first, then the decks
		std::stable_sort(spots.begin(), spots.end(), [](const glm::vec3& a, const glm::vec3& b) { return a.y > b.y + 0.5f; });
		return spots;
	}

	void FreightTrain::Update(float dt, NoirWorld& world) {
		switch (state) {
		case State::Away:
			timer -= dt;
			if (timer <= 0.0f) {
				state = State::Approaching;
				z = train->rearZ + (quickApproach ? 15.0f : 120.0f); //well back in the fog
				quickApproach = false;
			}
			break;
		case State::Approaching: {
			//catches up fast, then eases in beside us
			float remaining = z - alongsideZ;
			velocity = -glm::clamp(remaining * 0.45f, 0.5f, 16.0f);
			if (remaining < 0.05f) {
				z = alongsideZ;
				velocity = 0.0f;
				state = State::Alongside;
				timer = 40.0f;
				arrivedEvent = true;
			}
			break;
		}
		case State::Alongside:
			velocity = 0.0f;
			timer -= dt;
			if (timer <= 0.0f) state = State::Leaving;
			break;
		case State::Leaving:
			//brakes and drops back
			velocity = std::min(velocity + 2.0f * dt, 12.0f);
			if (z > train->rearZ + 45.0f) {
				state = State::Away;
				z = awayZ;
				velocity = 0.0f;
				timer = Random(35.0f, 60.0f);
				leftEvent = true;
			}
			break;
		}
		z += velocity * dt;
		root->GetComponent<TransformComponent>()->SetPosition({ TrackX, 0.0f, z });
		platform->velocity = glm::vec3(0, 0, velocity);

		glm::vec3 offset(TrackX, 0.0f, z);
		world.freight.active = state != State::Away;
		world.freight.min = localMin + offset;
		world.freight.max = localMax + offset;
		world.freight.velocity = platform->velocity;
		world.movingLadders.clear();
		if (state != State::Away)
			for (const LadderZone& l : localLadders) world.movingLadders.push_back({ l.min + offset, l.max + offset, l.climbDirection, l.topY });
	}
}
