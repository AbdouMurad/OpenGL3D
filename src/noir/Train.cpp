#include "Train.h"
#include "MeshBuilder.h"
#include "Models.h"
#include <queue>
#include <unordered_map>
#include <cstdio>
#include <cmath>

namespace noir {
	using namespace Palette;
	using namespace TrainDims;

	//---------------------------------------------------------------------------------------------
	//layout queries
	//---------------------------------------------------------------------------------------------
	int TrainLayout::CarAt(float z) const {
		for (int i = 0; i < (int)cars.size(); ++i) {
			if (z <= cars[i].zBack && z >= cars[i].zFront) return i;
		}
		return -1;
	}

	bool TrainLayout::IsIndoors(const glm::vec3& p) const {
		int car = CarAt(p.z);
		if (car < 0 || std::abs(p.x) > HalfWidth) return false;
		CarType type = cars[car].type;
		if (type == CarType::Tender) return false;
		if (type == CarType::Locomotive && p.z < cars[car].zBack - 4.2f) return false; //only the cab has a roof
		return p.y > FloorY - 0.2f && p.y < CeilingY;
	}

	bool TrainLayout::IsOnRoof(const glm::vec3& root) const {
		return root.y > RoofY + 0.4f && std::abs(root.x) < HalfWidth + 0.2f && root.z < rearZ + 0.5f && root.z > frontZ;
	}

	bool TrainLayout::IsAboard(const glm::vec3& root) const {
		return root.y > FloorY - 0.4f && std::abs(root.x) < HalfWidth + 0.6f && root.z < rearZ + 3.0f && root.z > frontZ - 2.0f;
	}

	int TrainLayout::AddNode(const glm::vec3& p, int car, bool roof) {
		nodes.push_back({ p, car, roof });
		links.emplace_back();
		return (int)nodes.size() - 1;
	}

	void TrainLayout::Link(int a, int b, NavLinkType type, bool bothWays) {
		float cost = glm::distance(nodes[a].position, nodes[b].position);
		if (type == NavLinkType::Climb) cost *= 1.5f;
		if (type == NavLinkType::Jump) cost += 2.0f; //a bit risky, prefer walking when it's close
		links[a].push_back({ b, type, cost });
		if (bothWays) links[b].push_back({ a, type, cost });
	}

	int TrainLayout::NearestNode(const glm::vec3& p) const {
		int best = -1;
		float bestScore = 1e30f;
		for (int i = 0; i < (int)nodes.size(); ++i) {
			glm::vec3 d = nodes[i].position - p;
			//height counts extra: a roof node right above you is not "near"
			float score = d.x * d.x + d.z * d.z + d.y * d.y * 9.0f;
			if (score < bestScore) { bestScore = score; best = i; }
		}
		return best;
	}

	std::vector<int> TrainLayout::FindPath(int from, int to) const {
		if (from < 0 || to < 0) return {};
		std::vector<float> cost(nodes.size(), 1e30f);
		std::vector<int> previous(nodes.size(), -1);
		using Entry = std::pair<float, int>;
		std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
		cost[from] = 0.0f;
		open.push({ 0.0f, from });
		while (!open.empty()) {
			auto [c, node] = open.top();
			open.pop();
			if (node == to) break;
			if (c > cost[node]) continue;
			for (const NavLink& link : links[node]) {
				float next = c + link.cost;
				if (next < cost[link.to]) {
					cost[link.to] = next;
					previous[link.to] = node;
					open.push({ next, link.to });
				}
			}
		}
		if (from != to && previous[to] < 0) return {};
		std::vector<int> path;
		for (int n = to; n >= 0; n = previous[n]) {
			path.push_back(n);
			if (n == from) break;
		}
		std::reverse(path.begin(), path.end());
		return path;
	}

	//---------------------------------------------------------------------------------------------
	//building
	//---------------------------------------------------------------------------------------------
	namespace {
		struct CarStyle {
			Mat exterior, trim, roof, wallLower, wallUpper, floor, ceiling;
		};

		struct Builder {
			Scene& scene;
			TrainLayout& layout;
			MeshBuilder mesh;

			void Collider(const glm::vec3& min, const glm::vec3& max) {
				GameObject& o = scene.CreateObject();
				o.SetName("train");
				o.GetComponent<TransformComponent>()->SetPosition((min + max) * 0.5f);
				ColliderComponent* c = o.AddComponent<ColliderComponent>(SHAPE::Box);
				c->SetHalfExtent((max - min) * 0.5f);
				c->layer = Layer::World;
			}
			void Solid(const glm::vec3& min, const glm::vec3& max, const Mat& m) {
				mesh.BoxMinMax(min, max, m);
				Collider(min, max);
			}
			//a light fixed in place
			GameObject& Light(const glm::vec3& p, const glm::vec3& color, float intensity, float range, float reveal, bool flicker = false) {
				GameObject& o = scene.CreateObject();
				o.SetName("lamp");
				o.GetComponent<TransformComponent>()->SetPosition(p);
				PointLightComponent* light = o.AddComponent<PointLightComponent>(color, intensity, range);
				light->reveal = reveal;
				Lamp lamp;
				lamp.light = &o;
				lamp.baseIntensity = intensity;
				lamp.flicker = flicker;
				layout.lamps.push_back(lamp);
				return o;
			}

			//car meshes are the same every restart: built once, then only the colliders are made again
			ModelHandle Cached(const std::string& key, MeshBuilder& builder) {
				static std::unordered_map<std::string, ModelHandle> cache;
				auto it = cache.find(key);
				if (it != cache.end()) { builder.Clear(); return it->second; }
				return cache[key] = builder.Build();
			}
			void Flush(const std::string& name) {
				if (mesh.Empty()) return;
				GameObject& o = scene.CreateObject();
				o.SetName(name);
				o.AddComponent<MeshRenderer>(Cached("car " + name, mesh));
			}

			enum class Shade { Dome, Bulb, Lantern };
			//pendulum lamp: hook in the car mesh, everything below it on a pivot the game swings
			//bullets clip it through a collider that nothing else touches (Layer::Lamp)
			GameObject& HangingLamp(const glm::vec3& anchor, float length, Shade shade, const glm::vec3& color, float intensity, float range, bool flicker = false) {
				Mat brass = M(0.55f, 0.42f, 0.2f, 0.4f);
				Mat iron = M(0.12f, 0.12f, 0.13f, 0.5f);
				mesh.Cylinder({ anchor.x, anchor.y - 0.03f, anchor.z }, 0.07f, 0.07f, 0.03f, 8, shade == Shade::Lantern ? iron : brass);

				char key[96];
				snprintf(key, sizeof(key), "lamp %d %.2f %.2f %.2f %.2f", (int)shade, length, color.r, color.g, color.b);
				MeshBuilder lampMesh;
				lampMesh.Cylinder({ 0, -length * 0.5f, 0 }, 0.012f, 0.012f, length * 0.5f, 4, shade == Shade::Lantern ? iron : brass);
				switch (shade) {
				case Shade::Dome:
					lampMesh.Cylinder({ 0, -length + 0.02f, 0 }, 0.3f, 0.11f, 0.08f, 12, M(0.85f, 0.7f, 0.4f, 0.6f));
					lampMesh.Sphere({ 0, -length - 0.08f, 0 }, glm::vec3(0.09f), 4, 8, Glow(color.r, color.g, color.b, 3.0f));
					break;
				case Shade::Bulb:
					lampMesh.Cylinder({ 0, -length + 0.03f, 0 }, 0.04f, 0.04f, 0.04f, 6, M(0.3f, 0.3f, 0.3f));
					lampMesh.Sphere({ 0, -length - 0.08f, 0 }, glm::vec3(0.08f, 0.1f, 0.08f), 4, 8, Glow(color.r, color.g, color.b, 4.0f));
					break;
				case Shade::Lantern:
					lampMesh.Box({ 0, -length - 0.12f, 0 }, { 0.09f, 0.12f, 0.09f }, Glow(color.r, color.g, color.b, 2.0f));
					lampMesh.Box({ 0, -length + 0.01f, 0 }, { 0.11f, 0.02f, 0.11f }, iron);
					lampMesh.Box({ 0, -length - 0.25f, 0 }, { 0.11f, 0.015f, 0.11f }, iron);
					break;
				}
				GameObject& pivot = scene.CreateObject();
				pivot.SetName("hanging lamp");
				pivot.GetComponent<TransformComponent>()->SetPosition(anchor);
				pivot.AddComponent<MeshRenderer>(Cached(key, lampMesh))->castShadows = false;
				ColliderComponent* hitbox = pivot.AddComponent<ColliderComponent>(SHAPE::Sphere);
				hitbox->SetRadius(0.26f);
				hitbox->localOffset.position = { 0, -length - 0.08f, 0 };
				hitbox->layer = Layer::Lamp;
				hitbox->collidesWith = 0;

				GameObject& light = scene.CreateObject();
				light.GetComponent<TransformComponent>()->parent = pivot.GetComponent<TransformComponent>();
				light.GetComponent<TransformComponent>()->SetPosition({ 0, -length - 0.22f, 0 });
				light.AddComponent<PointLightComponent>(color, intensity, range)->reveal = 1.0f;

				Lamp lamp;
				lamp.pivot = &pivot;
				lamp.light = &light;
				lamp.baseIntensity = intensity;
				lamp.flicker = flicker;
				lamp.length = length;
				layout.lamps.push_back(lamp);
				return pivot;
			}
			void CeilingLamp(const glm::vec3& at, const glm::vec3& color, float intensity, float range, bool flicker = false) {
				HangingLamp({ at.x, CeilingY, at.z }, 0.55f, Shade::Dome, color, intensity, range, flicker);
			}

			void Bogie(float z) {
				Mat iron = M(0.1f, 0.1f, 0.11f, 0.5f);
				mesh.BoxMinMax({ -1.1f, 0.3f, z - 1.2f }, { 1.1f, 0.75f, z + 1.2f }, iron);
				for (float dz : { -0.75f, 0.75f })
					for (float x : { -0.85f, 0.85f })
						mesh.Cylinder({ x, 0.42f, z + dz }, 0.42f, 0.42f, 0.07f, 14, M(0.16f, 0.16f, 0.17f, 0.4f), AxisAngle({ 0, 0, 1 }, 90.0f));
			}

			void Ladder(float zWall) {
				Mat iron = M(0.15f, 0.15f, 0.16f, 0.4f);
				for (float dx : { -0.22f, 0.22f })
					mesh.BoxMinMax({ LadderX + dx - 0.025f, FloorY, zWall + 0.05f }, { LadderX + dx + 0.025f, RoofY + 0.5f, zWall + 0.1f }, iron);
				for (float y = FloorY + 0.3f; y < RoofY + 0.4f; y += 0.32f)
					mesh.BoxMinMax({ LadderX - 0.22f, y - 0.02f, zWall + 0.06f }, { LadderX + 0.22f, y + 0.02f, zWall + 0.1f }, iron);
				layout.ladders.push_back({
					{ LadderX - 0.45f, FloorY - 0.1f, zWall },
					{ LadderX + 0.45f, RoofY + 1.3f, zWall + 0.8f },
					{ 0, 0, -1 },
					RoofY + CharacterHalfHeight + 0.05f });
			}

			//floor, chassis, bogies
			void Base(const CarInfo& car, const CarStyle& style) {
				float zb = car.zBack, zf = car.zFront;
				mesh.BoxMinMax({ -HalfWidth, FloorY - 0.25f, zf }, { HalfWidth, FloorY - 0.02f, zb }, style.exterior);
				mesh.BoxMinMax({ -HalfWidth + 0.1f, FloorY - 0.02f, zf + 0.1f }, { HalfWidth - 0.1f, FloorY, zb - 0.1f }, style.floor);
				Collider({ -HalfWidth, FloorY - 0.25f, zf }, { HalfWidth, FloorY, zb });
				mesh.BoxMinMax({ -1.25f, 0.75f, zf + 0.4f }, { 1.25f, FloorY - 0.25f, zb - 0.4f }, M(0.09f, 0.09f, 0.1f));
				Bogie(zf + 2.0f);
				Bogie(zb - 2.0f);
			}

			//side wall at x = side * HalfWidth. windows: open gaps between floor+0.95 and floor+1.95
			//door: open gap (zMin..zMax) to floor+2.2 on this side (baggage car)
			void SideWall(const CarInfo& car, const CarStyle& style, float side, bool windows, float doorMin = 0.0f, float doorMax = 0.0f) {
				const float t = 0.1f;
				float x0 = side > 0 ? HalfWidth - t : -HalfWidth;
				float x1 = x0 + t;
				float zb = car.zBack, zf = car.zFront;
				const float sill = FloorY + 0.95f, head = FloorY + 1.95f;
				float inner = side > 0 ? x0 - 0.005f : x1 + 0.005f; //interior panelling face
				auto panel = [&](float y0, float y1, float za, float zz) {
					if (zz - za < 0.01f) return;
					Solid({ x0, y0, za }, { x1, y1, zz }, style.exterior);
					float ix0 = side > 0 ? inner - 0.01f : inner;
					float ix1 = side > 0 ? inner : inner + 0.01f;
					//wood below the sill, paper above
					if (y0 < sill) mesh.BoxMinMax({ ix0, std::max(y0, FloorY), za }, { ix1, std::min(y1, sill), zz }, style.wallLower);
					if (y1 > sill) mesh.BoxMinMax({ ix0, std::max(y0, sill), za }, { ix1, std::min(y1, CeilingY), zz }, style.wallUpper);
				};
				bool hasDoor = doorMax > doorMin;
				if (hasDoor) {
					panel(FloorY, CeilingY, zf, doorMin);
					panel(FloorY, CeilingY, doorMax, zb);
					panel(FloorY + 2.2f, CeilingY, doorMin, doorMax);
					return;
				}
				if (!windows) {
					panel(FloorY, CeilingY, zf, zb);
					return;
				}
				panel(FloorY, sill, zf, zb);
				panel(head, CeilingY, zf, zb);
				//livery stripe + sill trim outside
				float ox = side > 0 ? x1 : x0;
				mesh.BoxMinMax({ std::min(ox, ox + side * 0.02f), sill - 0.05f, zf }, { std::max(ox, ox + side * 0.02f), sill + 0.02f, zb }, style.trim);
				mesh.BoxMinMax({ std::min(ox, ox + side * 0.02f), head - 0.02f, zf }, { std::max(ox, ox + side * 0.02f), head + 0.05f, zb }, style.trim);
				//windows and the pillars between them
				const float window = 1.2f, pillar = 0.6f, endSolid = 1.0f;
				float span = (zb - zf) - 2.0f * endSolid;
				int count = std::max(1, (int)std::floor((span + pillar) / (window + pillar)));
				float total = count * window + (count - 1) * pillar;
				float start = zf + ((zb - zf) - total) * 0.5f;
				panel(sill, head, zf, start);
				for (int i = 0; i < count; ++i) {
					float w0 = start + i * (window + pillar);
					float w1 = w0 + window;
					if (i + 1 < count) panel(sill, head, w1, w1 + pillar);
					//curtains tied at the window sides (inside)
					float cx = side > 0 ? inner - 0.04f : inner + 0.04f;
					mesh.Box({ cx, (sill + head) * 0.5f + 0.1f, w0 + 0.08f }, { 0.035f, 0.42f, 0.08f }, M(0.55f, 0.1f, 0.12f));
					mesh.Box({ cx, (sill + head) * 0.5f + 0.1f, w1 - 0.08f }, { 0.035f, 0.42f, 0.08f }, M(0.55f, 0.1f, 0.12f));
				}
				panel(sill, head, start + total, zb);
			}

			//end wall with a centred doorway. zWall0..zWall1 = its thickness
			void EndWall(const CarStyle& style, float z0, float z1, float top = CeilingY, float doorTop = FloorY + DoorHeight) {
				Solid({ -HalfWidth, FloorY, z0 }, { -DoorHalfWidth, top, z1 }, style.wallLower);
				Solid({ DoorHalfWidth, FloorY, z0 }, { HalfWidth, top, z1 }, style.wallLower);
				if (top > doorTop) Solid({ -DoorHalfWidth, doorTop, z0 }, { DoorHalfWidth, top, z1 }, style.wallLower);
				//door frame
				Mat frame = style.trim;
				mesh.BoxMinMax({ -DoorHalfWidth - 0.06f, FloorY, z0 - 0.02f }, { -DoorHalfWidth, doorTop, z1 + 0.02f }, frame);
				mesh.BoxMinMax({ DoorHalfWidth, FloorY, z0 - 0.02f }, { DoorHalfWidth + 0.06f, doorTop, z1 + 0.02f }, frame);
				if (top > doorTop) mesh.BoxMinMax({ -DoorHalfWidth - 0.06f, doorTop, z0 - 0.02f }, { DoorHalfWidth + 0.06f, doorTop + 0.06f, z1 + 0.02f }, frame);
			}

			void Roof(const CarInfo& car, const CarStyle& style, bool vents) {
				float zb = car.zBack, zf = car.zFront;
				mesh.BoxMinMax({ -HalfWidth - 0.06f, CeilingY, zf - 0.05f }, { HalfWidth + 0.06f, RoofY, zb + 0.05f }, style.roof);
				mesh.BoxMinMax({ -1.25f, RoofY, zf + 0.1f }, { 1.25f, RoofY + 0.05f, zb - 0.1f }, M(style.roof.color.r * 1.2f, style.roof.color.g * 1.2f, style.roof.color.b * 1.2f));
				mesh.BoxMinMax({ -HalfWidth + 0.1f, CeilingY - 0.01f, zf + 0.1f }, { HalfWidth - 0.1f, CeilingY, zb - 0.1f }, style.ceiling);
				Collider({ -HalfWidth, CeilingY, zf }, { HalfWidth, RoofY, zb });
				if (!vents) return;
				Mat vent = M(0.2f, 0.2f, 0.21f, 0.5f);
				for (float dz : { -0.28f, 0.28f }) {
					float z = car.Mid() + dz * (zb - zf);
					float x = dz < 0 ? -0.55f : 0.55f;
					Solid({ x - 0.35f, RoofY, z - 0.4f }, { x + 0.35f, RoofY + 0.5f, z + 0.4f }, vent);
					mesh.BoxMinMax({ x - 0.42f, RoofY + 0.5f, z - 0.47f }, { x + 0.42f, RoofY + 0.58f, z + 0.47f }, vent);
				}
			}

			//open air platform between two cars (or the caboose's back porch) with side railings
			void Platform(float zMin, float zMax, bool backRail) {
				Mat deck = M(0.25f, 0.2f, 0.16f);
				Mat iron = M(0.13f, 0.13f, 0.14f, 0.4f);
				Solid({ -HalfWidth, FloorY - 0.25f, zMin }, { HalfWidth, FloorY, zMax }, deck);
				for (float side : { -1.0f, 1.0f }) {
					float x0 = side > 0 ? HalfWidth - 0.06f : -HalfWidth;
					Collider({ x0, FloorY, zMin }, { x0 + 0.06f, FloorY + 1.0f, zMax });
					mesh.BoxMinMax({ x0, FloorY + 0.95f, zMin }, { x0 + 0.06f, FloorY + 1.02f, zMax }, iron);
					mesh.BoxMinMax({ x0, FloorY + 0.5f, zMin }, { x0 + 0.06f, FloorY + 0.54f, zMax }, iron);
					for (float z = zMin + 0.1f; z < zMax; z += 0.45f)
						mesh.BoxMinMax({ x0, FloorY, z - 0.025f }, { x0 + 0.06f, FloorY + 1.0f, z + 0.025f }, iron);
				}
				if (backRail) {
					Collider({ -HalfWidth, FloorY, zMax - 0.06f }, { HalfWidth, FloorY + 1.0f, zMax });
					mesh.BoxMinMax({ -HalfWidth, FloorY + 0.95f, zMax - 0.06f }, { HalfWidth, FloorY + 1.02f, zMax }, iron);
					for (float x = -HalfWidth + 0.1f; x < HalfWidth; x += 0.4f)
						mesh.BoxMinMax({ x - 0.025f, FloorY, zMax - 0.06f }, { x + 0.025f, FloorY + 1.0f, zMax }, iron);
				}
				else {
					mesh.BoxMinMax({ -0.15f, 0.85f, zMin - 0.3f }, { 0.15f, 1.05f, zMax + 0.3f }, iron); //coupler
				}
			}

			void Benches(const CarInfo& car) {
				Mat velvet = M(0.55f, 0.08f, 0.1f, 0.95f);
				Mat wood = M(0.36f, 0.22f, 0.12f, 0.6f);
				for (float z = car.zFront + 1.4f; z < car.zBack - 1.2f; z += 1.8f) {
					for (float side : { -1.0f, 1.0f }) {
						float xIn = side * 0.62f, xOut = side * (HalfWidth - 0.12f);
						float xa = std::min(xIn, xOut), xb = std::max(xIn, xOut);
						mesh.BoxMinMax({ xa, FloorY, z - 0.3f }, { xb, FloorY + 0.38f, z + 0.3f }, wood);
						mesh.BoxMinMax({ xa, FloorY + 0.38f, z - 0.3f }, { xb, FloorY + 0.5f, z + 0.25f }, velvet);
						mesh.BoxMinMax({ xa, FloorY + 0.5f, z + 0.18f }, { xb, FloorY + 1.1f, z + 0.3f }, velvet);
						mesh.BoxMinMax({ xa, FloorY + 1.08f, z + 0.16f }, { xb, FloorY + 1.14f, z + 0.32f }, wood);
						Collider({ xa, FloorY, z - 0.3f }, { xb, FloorY + 1.1f, z + 0.3f });
						//luggage rack
						mesh.BoxMinMax({ side > 0 ? 1.05f : -HalfWidth + 0.1f, FloorY + 2.15f, z - 0.5f }, { side > 0 ? HalfWidth - 0.1f : -1.05f, FloorY + 2.18f, z + 0.5f }, M(0.5f, 0.4f, 0.2f, 0.3f));
						if (std::fmod(std::abs(z * 7.3f + side), 3.0f) < 1.2f) {
							mesh.Box({ side * 1.3f, FloorY + 2.33f, z }, { 0.22f, 0.15f, 0.3f }, M(0.45f, 0.3f, 0.18f)); //suitcase
						}
					}
				}
			}
		};
	}

	void BuildTrain(Scene& scene, TrainLayout& layout) {
		layout = TrainLayout();
		Builder b{ scene, layout };

		//rear to front
		struct CarPlan { CarType type; const char* name; float length; };
		const CarPlan plan[] = {
			{ CarType::Caboose, "CABOOSE", 10.0f },
			{ CarType::Passenger, "COACH", 14.0f },
			{ CarType::Dining, "DINING CAR", 14.0f },
			{ CarType::Baggage, "BAGGAGE CAR", 14.0f },
			{ CarType::Passenger, "PULLMAN", 14.0f },
			{ CarType::Tender, "TENDER", 7.0f },
			{ CarType::Locomotive, "ENGINE", 13.0f },
		};
		float z = 0.0f;
		for (const CarPlan& p : plan) {
			CarInfo car{ p.type, p.name, z, z - p.length };
			car.walkableRoof = p.type != CarType::Tender && p.type != CarType::Locomotive;
			layout.cars.push_back(car);
			z -= p.length + Gap;
		}
		layout.rearZ = 2.0f; //end of the caboose porch
		layout.frontZ = layout.cars.back().zFront - 2.5f;

		const float walkY = FloorY + CharacterHalfHeight;
		const float roofWalkY = RoofY + CharacterHalfHeight;

		Mat brass = M(0.6f, 0.45f, 0.18f, 0.35f);
		Mat roofGray = M(0.16f, 0.16f, 0.17f, 0.7f);
		Mat cream = M(0.82f, 0.76f, 0.6f);

		std::vector<int> aisleBack(layout.cars.size(), -1), aisleFront(layout.cars.size(), -1);
		std::vector<int> roofBack(layout.cars.size(), -1), roofFront(layout.cars.size(), -1);

		for (int i = 0; i < (int)layout.cars.size(); ++i) {
			const CarInfo& car = layout.cars[i];
			const float zb = car.zBack, zf = car.zFront, mid = car.Mid();

			switch (car.type) {
			case CarType::Caboose: {
				CarStyle style{ M(0.62f, 0.12f, 0.08f), brass, roofGray, M(0.42f, 0.26f, 0.14f), M(0.3f, 0.35f, 0.42f), M(0.3f, 0.2f, 0.12f), cream };
				b.Base(car, style);
				b.SideWall(car, style, -1.0f, true);
				b.SideWall(car, style, 1.0f, true);
				b.EndWall(style, zf, zf + 0.1f);
				b.EndWall(style, zb - 0.1f, zb);
				b.Roof(car, style, false);
				//cupola (lookout) on the roof
				b.Solid({ -1.0f, RoofY, mid - 1.5f }, { 1.0f, RoofY + 0.75f, mid + 1.5f }, style.exterior);
				b.mesh.BoxMinMax({ -1.1f, RoofY + 0.75f, mid - 1.6f }, { 1.1f, RoofY + 0.85f, mid + 1.6f }, roofGray);
				for (float side : { -1.0f, 1.0f })
					b.mesh.BoxMinMax({ side > 0 ? 1.0f : -1.02f, RoofY + 0.3f, mid - 1.1f }, { side > 0 ? 1.02f : -1.0f, RoofY + 0.62f, mid + 1.1f }, Glow(1.0f, 0.7f, 0.35f, 0.8f));
				//desk, stove, bunk
				b.Solid({ 0.7f, FloorY, zf + 0.6f }, { HalfWidth - 0.1f, FloorY + 0.8f, zf + 2.0f }, M(0.38f, 0.24f, 0.12f));
				b.mesh.BoxMinMax({ 0.9f, FloorY + 0.8f, zf + 1.0f }, { 1.3f, FloorY + 0.86f, zf + 1.5f }, M(0.85f, 0.85f, 0.78f)); //papers
				b.Solid({ -1.45f, FloorY, mid + 0.8f }, { -0.85f, FloorY + 0.9f, mid + 1.4f }, M(0.12f, 0.12f, 0.12f, 0.4f));
				b.mesh.Cylinder({ -1.15f, FloorY + 2.2f, mid + 1.1f }, 0.08f, 0.08f, 1.3f, 8, M(0.12f, 0.12f, 0.12f, 0.4f));
				b.mesh.Box({ -1.15f, FloorY + 0.45f, mid + 0.79f }, { 0.12f, 0.1f, 0.01f }, Glow(1.0f, 0.4f, 0.1f, 1.5f)); //stove door glow
				b.Solid({ -HalfWidth + 0.1f, FloorY + 0.9f, zb - 3.2f }, { -0.7f, FloorY + 1.1f, zb - 0.3f }, M(0.35f, 0.3f, 0.25f)); //bunk
				b.CeilingLamp({ 0, 0, mid }, glm::vec3(1.0f, 0.8f, 0.55f), 1.8f, 4.6f);
				b.Light({ -1.15f, FloorY + 0.5f, mid + 0.6f }, glm::vec3(1.0f, 0.45f, 0.12f), 1.4f, 2.6f, 1.0f, true); //stove
				//back porch, ladder up, red marker lanterns
				b.Platform(zb, zb + 2.0f, true);
				b.Ladder(zb);
				for (float x : { -1.45f, 1.45f }) {
					b.mesh.Box({ x, FloorY + 2.6f, zb + 0.15f }, { 0.1f, 0.14f, 0.1f }, Glow(1.0f, 0.1f, 0.06f, 3.0f));
					b.Light({ x, FloorY + 2.6f, zb + 0.4f }, glm::vec3(1.0f, 0.12f, 0.06f), 2.0f, 4.0f, 1.0f);
				}
				layout.playerSpawn = { 0.0f, walkY + 0.05f, mid + 1.5f };
				break;
			}
			case CarType::Passenger:
			case CarType::Dining:
			case CarType::Baggage: {
				CarStyle style;
				if (car.type == CarType::Passenger)
					style = { M(0.1f, 0.3f, 0.2f), brass, roofGray, M(0.42f, 0.26f, 0.14f), M(0.5f, 0.12f, 0.16f), M(0.45f, 0.08f, 0.1f), cream };
				else if (car.type == CarType::Dining)
					style = { M(0.45f, 0.1f, 0.1f), brass, roofGray, M(0.4f, 0.25f, 0.13f), M(0.1f, 0.36f, 0.26f), M(0.12f, 0.28f, 0.2f), cream };
				else
					style = { M(0.36f, 0.2f, 0.11f), M(0.25f, 0.15f, 0.08f), roofGray, M(0.34f, 0.22f, 0.12f), M(0.3f, 0.22f, 0.13f), M(0.28f, 0.2f, 0.12f), M(0.3f, 0.24f, 0.15f) };

				b.Base(car, style);
				if (car.type == CarType::Baggage) {
					b.SideWall(car, style, 1.0f, false, mid - 1.1f, mid + 1.1f); //side door open to the night (the freight track side)
					b.SideWall(car, style, -1.0f, false);
				}
				else {
					b.SideWall(car, style, -1.0f, true);
					b.SideWall(car, style, 1.0f, true);
				}
				b.EndWall(style, zf, zf + 0.1f);
				b.EndWall(style, zb - 0.1f, zb);
				b.Roof(car, style, true);
				b.Ladder(zb);
				//lantern over the rear door, lights the gangway
				b.mesh.BoxMinMax({ -1.0f, FloorY + 2.62f, zb }, { -0.9f, FloorY + 2.68f, zb + 0.45f }, M(0.12f, 0.12f, 0.13f)); //bracket
				b.HangingLamp({ -0.95f, FloorY + 2.62f, zb + 0.42f }, 0.25f, Builder::Shade::Lantern, glm::vec3(1.0f, 0.72f, 0.38f), 1.6f, 3.6f);

				if (car.type == CarType::Passenger) {
					b.Benches(car);
					bool flicker = i == 4;
					b.CeilingLamp({ 0, 0, zf + (zb - zf) * 0.3f }, glm::vec3(1.0f, 0.8f, 0.55f), 1.8f, 4.6f, flicker);
					b.CeilingLamp({ 0, 0, zf + (zb - zf) * 0.7f }, glm::vec3(1.0f, 0.8f, 0.55f), 1.8f, 4.6f);
				}
				else if (car.type == CarType::Dining) {
					Mat cloth = M(0.92f, 0.9f, 0.84f, 0.9f);
					Mat chair = M(0.5f, 0.32f, 0.12f);
					int lampIndex = 0;
					for (float tz = zf + 2.6f; tz < zb - 1.6f; tz += 2.8f) {
						for (float side : { -1.0f, 1.0f }) {
							float x0 = side > 0 ? 0.75f : -1.45f, x1 = x0 + 0.7f;
							b.Collider({ x0, FloorY, tz - 0.45f }, { x1, FloorY + 0.78f, tz + 0.45f });
							b.mesh.BoxMinMax({ x0, FloorY + 0.72f, tz - 0.45f }, { x1, FloorY + 0.78f, tz + 0.45f }, cloth);
							b.mesh.BoxMinMax({ x0 - 0.02f, FloorY + 0.45f, tz - 0.47f }, { x1 + 0.02f, FloorY + 0.74f, tz + 0.47f }, cloth);
							b.mesh.BoxMinMax({ (x0 + x1) * 0.5f - 0.06f, FloorY, tz - 0.06f }, { (x0 + x1) * 0.5f + 0.06f, FloorY + 0.45f, tz + 0.06f }, chair);
							for (float dz : { -0.75f, 0.75f }) {
								b.mesh.BoxMinMax({ x0 + 0.15f, FloorY + 0.42f, tz + dz - 0.2f }, { x1 - 0.15f, FloorY + 0.48f, tz + dz + 0.2f }, M(0.6f, 0.1f, 0.12f));
								b.mesh.BoxMinMax({ x0 + 0.18f, FloorY, tz + dz - 0.03f }, { x0 + 0.24f, FloorY + 0.42f, tz + dz + 0.03f }, chair);
								float back = dz > 0 ? 0.2f : -0.2f;
								b.mesh.BoxMinMax({ x0 + 0.15f, FloorY + 0.48f, tz + dz + back - 0.03f }, { x1 - 0.15f, FloorY + 1.0f, tz + dz + back + 0.03f }, chair);
							}
							//table lamp with a coloured shade: little pools of red and green in the gray
							glm::vec3 shade = (lampIndex++ % 2 == 0) ? glm::vec3(1.0f, 0.18f, 0.12f) : glm::vec3(0.2f, 1.0f, 0.4f);
							float lx = (x0 + x1) * 0.5f + side * 0.15f;
							b.mesh.Cylinder({ lx, FloorY + 0.86f, tz }, 0.04f, 0.04f, 0.08f, 6, brass);
							b.mesh.Cylinder({ lx, FloorY + 1.02f, tz }, 0.15f, 0.07f, 0.08f, 10, Glow(shade.r, shade.g, shade.b, 1.2f));
							b.Light({ lx, FloorY + 1.2f, tz }, shade, 1.5f, 3.2f, 1.0f);
							//wine bottle
							b.mesh.Cylinder({ lx - side * 0.3f, FloorY + 0.9f, tz + 0.2f }, 0.035f, 0.035f, 0.12f, 6, M(0.1f, 0.35f, 0.15f, 0.2f));
						}
					}
					//bar at the front end, chandelier in the middle
					b.Solid({ -HalfWidth + 0.1f, FloorY, zf + 0.2f }, { -0.55f, FloorY + 1.1f, zf + 1.3f }, M(0.35f, 0.2f, 0.1f, 0.4f));
					for (int k = 0; k < 4; ++k)
						b.mesh.Cylinder({ -1.3f + k * 0.18f, FloorY + 1.25f, zf + 0.75f }, 0.04f, 0.035f, 0.15f, 6, k % 2 ? M(0.4f, 0.25f, 0.08f, 0.2f) : M(0.1f, 0.3f, 0.15f, 0.2f));
					b.CeilingLamp({ 0, 0, mid }, glm::vec3(1.0f, 0.85f, 0.6f), 1.6f, 4.0f);
				}
				else {
					//baggage: crate stacks along the walls, mail sacks, one swinging bulb
					Mat crateMat = M(0.48f, 0.34f, 0.18f);
					Mat crateDark = M(0.34f, 0.23f, 0.12f);
					Mat sack = M(0.6f, 0.55f, 0.42f, 1.0f);
					auto stack = [&](float x0, float x1, float z0, float z1, float height) {
						b.Solid({ x0, FloorY, z0 }, { x1, FloorY + height, z1 }, crateMat);
						for (float y = FloorY + 0.6f; y < FloorY + height; y += 0.6f)
							b.mesh.BoxMinMax({ x0 - 0.01f, y - 0.03f, z0 - 0.01f }, { x1 + 0.01f, y + 0.03f, z1 + 0.01f }, crateDark);
					};
					stack(0.55f, HalfWidth - 0.1f, zf + 0.4f, zf + 2.2f, 1.8f);
					stack(-HalfWidth + 0.1f, -0.6f, zf + 0.4f, zf + 1.6f, 1.2f);
					stack(-HalfWidth + 0.1f, -0.7f, mid - 1.0f, mid + 0.6f, 1.2f);
					stack(0.6f, HalfWidth - 0.1f, zb - 2.6f, zb - 0.4f, 2.4f);
					stack(-HalfWidth + 0.1f, -0.75f, zb - 2.0f, zb - 0.6f, 0.6f);
					for (int k = 0; k < 5; ++k)
						b.mesh.Sphere({ -1.15f + (k % 2) * 0.3f, FloorY + 0.25f, mid + 2.2f + k * 0.45f }, glm::vec3(0.28f, 0.22f, 0.3f), 4, 7, sack);
					b.HangingLamp({ 0, CeilingY, mid }, 0.95f, Builder::Shade::Bulb, glm::vec3(0.8f, 0.92f, 1.0f), 2.2f, 5.0f);
				}
				break;
			}
			case CarType::Tender: {
				CarStyle style{ M(0.12f, 0.12f, 0.13f), M(0.3f, 0.25f, 0.1f), roofGray, M(0.14f, 0.14f, 0.15f), M(0.14f, 0.14f, 0.15f), M(0.1f, 0.1f, 0.1f), cream };
				b.Base(car, style);
				const float wallTop = FloorY + 1.4f;
				for (float side : { -1.0f, 1.0f }) {
					float x0 = side > 0 ? HalfWidth - 0.1f : -HalfWidth;
					b.Solid({ x0, FloorY, zf }, { x0 + 0.1f, wallTop, zb }, style.exterior);
				}
				b.EndWall(style, zf, zf + 0.1f, wallTop, wallTop);
				b.EndWall(style, zb - 0.1f, zb, wallTop, wallTop);
				//coal heaped against the walls (cover), loose lumps on top
				Mat coal = M(0.07f, 0.07f, 0.08f, 0.5f);
				for (float side : { -1.0f, 1.0f }) {
					float x0 = side > 0 ? 0.6f : -HalfWidth + 0.1f;
					b.Solid({ x0, FloorY, zf + 0.6f }, { x0 + 0.9f, FloorY + 0.95f, zb - 0.6f }, coal);
					for (int k = 0; k < 9; ++k) {
						float kz = zf + 0.9f + k * 0.65f;
						b.mesh.Box({ x0 + 0.45f + std::sin(k * 2.3f) * 0.2f, FloorY + 1.0f, kz }, glm::vec3(0.25f, 0.12f, 0.22f), coal, AxisAngle({ 0.3f, 1.0f, 0.2f }, k * 37.0f));
					}
				}
				break;
			}
			case CarType::Locomotive: {
				Mat black = M(0.08f, 0.08f, 0.09f, 0.45f);
				Mat red = M(0.55f, 0.08f, 0.06f, 0.5f);
				CarStyle style{ black, brass, roofGray, M(0.12f, 0.12f, 0.13f), M(0.12f, 0.12f, 0.13f), M(0.15f, 0.12f, 0.1f), M(0.2f, 0.2f, 0.2f) };
				const float cabFront = zb - 4.2f;
				//frame and drivers
				b.mesh.BoxMinMax({ -HalfWidth, FloorY - 0.25f, zf }, { HalfWidth, FloorY - 0.02f, zb }, black);
				b.mesh.BoxMinMax({ -HalfWidth + 0.1f, FloorY - 0.02f, cabFront }, { HalfWidth - 0.1f, FloorY, zb - 0.1f }, style.floor);
				b.Collider({ -HalfWidth, FloorY - 0.25f, zf }, { HalfWidth, FloorY, zb });
				b.mesh.BoxMinMax({ -1.0f, 0.6f, zf + 0.5f }, { 1.0f, FloorY - 0.25f, zb - 0.5f }, black);
				for (int k = 0; k < 3; ++k) {
					float wz = cabFront - 1.2f - k * 1.8f;
					for (float x : { -1.0f, 1.0f })
						b.mesh.Cylinder({ x, 0.78f, wz }, 0.78f, 0.78f, 0.08f, 18, red, AxisAngle({ 0, 0, 1 }, 90.0f));
				}
				for (float x : { -1.1f, 1.1f })
					b.mesh.BoxMinMax({ x - 0.03f, 0.72f, cabFront - 4.9f }, { x + 0.03f, 0.84f, cabFront - 1.0f }, M(0.5f, 0.5f, 0.52f, 0.3f)); //side rods
				//cab
				b.SideWall({ car.type, car.name, zb, cabFront }, style, -1.0f, true);
				b.SideWall({ car.type, car.name, zb, cabFront }, style, 1.0f, true);
				b.mesh.BoxMinMax({ -HalfWidth - 0.1f, CeilingY, cabFront - 0.1f }, { HalfWidth + 0.1f, RoofY, zb + 0.2f }, roofGray);
				b.Collider({ -HalfWidth, CeilingY, cabFront }, { HalfWidth, RoofY, zb });
				b.Solid({ -HalfWidth, FloorY, cabFront - 0.1f }, { HalfWidth, CeilingY, cabFront }, M(0.15f, 0.15f, 0.16f, 0.4f)); //backhead
				b.mesh.BoxMinMax({ -0.35f, FloorY + 0.6f, cabFront + 0.0f }, { 0.35f, FloorY + 1.1f, cabFront + 0.02f }, Glow(1.0f, 0.4f, 0.08f, 2.5f)); //firebox door
				for (int k = 0; k < 4; ++k)
					b.mesh.Cylinder({ -0.9f + k * 0.6f, FloorY + 1.9f, cabFront + 0.06f }, 0.1f, 0.1f, 0.03f, 10, brass, AxisAngle({ 1, 0, 0 }, 90.0f)); //gauges
				b.Light({ 0, FloorY + 0.9f, cabFront + 0.6f }, glm::vec3(1.0f, 0.42f, 0.1f), 2.8f, 4.8f, 1.0f, true);
				//boiler, smokebox, stack, domes
				float boilerY = FloorY + 1.4f;
				float boilerLength = cabFront - (zf + 0.8f);
				b.mesh.Cylinder({ 0, boilerY, (cabFront + zf + 0.8f) * 0.5f }, 1.12f, 1.12f, boilerLength * 0.5f, 20, black, AxisAngle({ 1, 0, 0 }, 90.0f));
				for (int k = 0; k < 4; ++k)
					b.mesh.Cylinder({ 0, boilerY, cabFront - 0.8f - k * 2.3f }, 1.15f, 1.15f, 0.04f, 20, brass, AxisAngle({ 1, 0, 0 }, 90.0f)); //bands
				b.mesh.Cylinder({ 0, boilerY, zf + 0.75f }, 1.0f, 1.0f, 0.06f, 20, M(0.2f, 0.2f, 0.21f, 0.4f), AxisAngle({ 1, 0, 0 }, 90.0f));
				b.Collider({ -1.1f, FloorY, zf + 0.6f }, { 1.1f, boilerY + 1.1f, cabFront - 0.1f });
				float stackZ = zf + 2.0f;
				b.mesh.Cylinder({ 0, boilerY + 1.55f, stackZ }, 0.3f, 0.45f, 0.55f, 14, black);
				b.mesh.Cylinder({ 0, boilerY + 2.15f, stackZ }, 0.48f, 0.48f, 0.06f, 14, black);
				b.mesh.Sphere({ 0, boilerY + 1.15f, cabFront - 3.0f }, glm::vec3(0.45f, 0.4f, 0.55f), 6, 12, brass);
				b.mesh.Sphere({ 0, boilerY + 1.1f, cabFront - 5.2f }, glm::vec3(0.38f, 0.32f, 0.45f), 6, 12, black);
				layout.smokestack = { 0, boilerY + 2.3f, stackZ };
				//headlight and cowcatcher
				b.mesh.BoxMinMax({ -0.3f, boilerY + 0.9f, zf + 0.5f }, { 0.3f, boilerY + 1.45f, zf + 1.0f }, black);
				b.mesh.Cylinder({ 0, boilerY + 1.17f, zf + 0.48f }, 0.22f, 0.22f, 0.03f, 14, Glow(1.0f, 0.92f, 0.7f, 5.0f), AxisAngle({ 1, 0, 0 }, 90.0f));
				b.Light({ 0, boilerY + 1.2f, zf - 1.2f }, glm::vec3(1.0f, 0.9f, 0.7f), 3.5f, 11.0f, 0.8f);
				for (int k = 0; k < 5; ++k)
					b.mesh.Box({ -1.0f + k * 0.5f, 0.55f, zf - 0.3f }, { 0.04f, 0.04f, 0.75f }, red, AxisAngle({ 1, 0, 0 }, -35.0f));
				//running boards along the boiler
				for (float side : { -1.0f, 1.0f }) {
					float x0 = side > 0 ? 1.12f : -HalfWidth;
					b.mesh.BoxMinMax({ x0, FloorY - 0.05f, zf + 0.6f }, { x0 + 0.48f, FloorY + 0.02f, cabFront }, M(0.2f, 0.2f, 0.2f));
					b.mesh.Cylinder({ side * 1.25f, boilerY + 0.4f, (cabFront + zf) * 0.5f }, 0.025f, 0.025f, boilerLength * 0.5f, 6, brass, AxisAngle({ 1, 0, 0 }, 90.0f));
				}
				break;
			}
			}

			//gangway platform to the car behind (the caboose has its porch instead)
			if (i > 0) {
				const CarInfo& behind = layout.cars[i - 1];
				b.Platform(zb, behind.zFront, false);
			}

			//---nav nodes for this car---
			float backZ = zb - 1.0f, frontZ = zf + 1.0f;
			if (car.type == CarType::Locomotive) frontZ = zb - 3.2f; //cab only
			aisleBack[i] = layout.AddNode({ 0, walkY, backZ }, i, false);
			int midNode = layout.AddNode({ 0, walkY, (backZ + frontZ) * 0.5f }, i, false);
			aisleFront[i] = layout.AddNode({ 0, walkY, frontZ }, i, false);
			layout.Link(aisleBack[i], midNode, NavLinkType::Walk);
			layout.Link(midNode, aisleFront[i], NavLinkType::Walk);
			if (car.walkableRoof) {
				roofBack[i] = layout.AddNode({ 0, roofWalkY, zb - 0.8f }, i, true);
				int roofMid = layout.AddNode({ 0, roofWalkY, mid }, i, true);
				roofFront[i] = layout.AddNode({ 0, roofWalkY, zf + 0.8f }, i, true);
				layout.Link(roofBack[i], roofMid, NavLinkType::Walk);
				layout.Link(roofMid, roofFront[i], NavLinkType::Walk);
			}

			//the platform behind this car: gangway (or porch) + ladder up this car's rear wall
			int platform = -1;
			if (i == 0) {
				platform = layout.AddNode({ 0, walkY, zb + 1.0f }, -1, false);
			}
			else {
				platform = layout.AddNode({ 0, walkY, zb + Gap * 0.5f }, -1, false);
				layout.Link(aisleFront[i - 1], platform, NavLinkType::Walk);
			}
			layout.Link(platform, aisleBack[i], NavLinkType::Walk);
			if (car.walkableRoof) {
				int ladderBottom = layout.AddNode({ LadderX, walkY, zb + 0.45f }, -1, false);
				int ladderTop = layout.AddNode({ LadderX, roofWalkY, zb - 0.7f }, i, true);
				layout.Link(platform, ladderBottom, NavLinkType::Walk);
				layout.Link(ladderBottom, ladderTop, NavLinkType::Climb, false);
				layout.Link(ladderTop, ladderBottom, NavLinkType::Drop, false);
				layout.Link(ladderTop, roofBack[i], NavLinkType::Walk);
				if (i > 0 && roofFront[i - 1] >= 0) layout.Link(roofFront[i - 1], roofBack[i], NavLinkType::Jump);
			}
			b.Flush(car.name);
		}

		//---enemies---
		auto spawn = [&](int car, float x, float dz, bool roof, EnemyKind kind, float yaw = 180.0f) {
			const CarInfo& c = layout.cars[car];
			layout.spawns.push_back({ { x, (roof ? roofWalkY : walkY) + 0.05f, c.Mid() + dz }, car, kind, yaw });
		};
		spawn(1, 0.25f, 3.5f, false, EnemyKind::Goon);
		spawn(1, -0.2f, -1.5f, false, EnemyKind::Goon, 160.0f);
		spawn(1, 0.0f, -5.0f, false, EnemyKind::Goon);
		spawn(2, 0.0f, 3.0f, false, EnemyKind::Goon);
		spawn(2, 0.0f, -4.5f, false, EnemyKind::Tommy);
		spawn(2, 0.3f, 0.0f, true, EnemyKind::Goon);
		spawn(3, -0.9f, 4.0f, false, EnemyKind::Goon);
		spawn(3, 0.3f, -1.5f, false, EnemyKind::Tommy);
		spawn(3, 0.0f, -5.2f, false, EnemyKind::Goon);
		spawn(3, -0.3f, 2.5f, true, EnemyKind::Goon);
		spawn(4, 0.0f, 3.5f, false, EnemyKind::Goon);
		spawn(4, 0.0f, -3.5f, false, EnemyKind::Tommy);
		spawn(4, 0.4f, 3.0f, true, EnemyKind::Goon);
		spawn(4, -0.3f, -3.5f, true, EnemyKind::Tommy);
		spawn(5, 0.0f, 0.0f, false, EnemyKind::Goon);
		{
			const CarInfo& loco = layout.cars.back();
			layout.spawns.push_back({ { 0.0f, walkY + 0.05f, loco.zBack - 2.4f }, (int)layout.cars.size() - 1, EnemyKind::Boss, 180.0f });
			layout.spawns.push_back({ { 0.9f, walkY + 0.05f, loco.zBack - 1.2f }, (int)layout.cars.size() - 1, EnemyKind::Tommy, 180.0f });
		}
	}
}
