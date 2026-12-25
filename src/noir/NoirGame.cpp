#include "NoirGame.h"
#include "Combat.h"
#include "Models.h"
#include "src/CrashHandler.h"
#include <cmath>
#include <filesystem>
#include <random>
#include <sstream>
#include <iomanip>

namespace noir {
	using namespace Palette;
	using namespace TrainDims;

	namespace {
		//---cast---
		Outfit DetectiveOutfit() {
			Outfit o;
			o.coat = M(0.62f, 0.5f, 0.32f);
			o.pants = M(0.24f, 0.2f, 0.16f);
			o.shirt = M(0.92f, 0.92f, 0.88f);
			o.tie = M(0.8f, 0.07f, 0.07f, 0.5f);
			o.hat = M(0.42f, 0.31f, 0.2f);
			o.hatBand = M(0.1f, 0.08f, 0.06f);
			o.skin = M(0.95f, 0.75f, 0.6f, 0.7f);
			o.shoes = M(0.2f, 0.12f, 0.07f, 0.4f);
			o.gloves = M(0.28f, 0.18f, 0.1f, 0.6f);
			o.trenchCoat = true;
			return o;
		}
		Outfit GoonOutfit(int variant) {
			static const glm::vec3 suits[] = { {0.45f, 0.08f, 0.12f}, {0.14f, 0.36f, 0.2f}, {0.12f, 0.17f, 0.42f}, {0.62f, 0.48f, 0.12f}, {0.36f, 0.14f, 0.42f} };
			static const glm::vec3 ties[] = { {0.95f, 0.8f, 0.2f}, {0.9f, 0.3f, 0.5f}, {0.95f, 0.5f, 0.1f}, {0.2f, 0.25f, 0.6f}, {0.3f, 0.85f, 0.4f} };
			static const glm::vec3 skins[] = { {0.93f, 0.72f, 0.58f}, {0.72f, 0.5f, 0.36f}, {0.98f, 0.82f, 0.7f}, {0.55f, 0.37f, 0.25f} };
			Outfit o;
			glm::vec3 s = suits[variant % 5];
			o.coat = M(s.r, s.g, s.b);
			o.pants = M(s.r * 0.7f, s.g * 0.7f, s.b * 0.7f);
			o.shirt = M(0.1f, 0.1f, 0.12f);
			glm::vec3 t = ties[variant % 5];
			o.tie = M(t.r, t.g, t.b, 0.5f);
			o.hat = variant % 2 ? M(0.1f, 0.1f, 0.11f) : M(0.3f, 0.3f, 0.32f);
			o.hatBand = M(t.r, t.g, t.b);
			glm::vec3 k = skins[variant % 4];
			o.skin = M(k.r, k.g, k.b, 0.7f);
			o.shoes = M(0.08f, 0.08f, 0.08f, 0.3f);
			o.gloves = M(k.r * 0.95f, k.g * 0.95f, k.b * 0.95f, 0.7f);
			o.mustache = variant % 3 == 1;
			o.headScale = 0.95f + (variant % 3) * 0.05f;
			return o;
		}
		Outfit BossOutfit() {
			Outfit o;
			o.coat = M(0.93f, 0.9f, 0.84f);
			o.pants = M(0.88f, 0.85f, 0.78f);
			o.shirt = M(0.08f, 0.08f, 0.09f);
			o.tie = M(0.9f, 0.05f, 0.05f, 0.4f);
			o.hat = M(0.95f, 0.93f, 0.88f);
			o.hatBand = M(0.85f, 0.05f, 0.05f);
			o.skin = M(0.92f, 0.7f, 0.55f, 0.7f);
			o.shoes = M(0.9f, 0.9f, 0.88f, 0.3f);
			o.gloves = M(0.95f, 0.95f, 0.92f, 0.6f);
			o.mustache = true;
			o.bigHat = true;
			o.headScale = 1.12f;
			return o;
		}

		const glm::vec4 Ink(0.02f, 0.02f, 0.025f, 1.0f);
		const glm::vec4 Paper(0.93f, 0.91f, 0.86f, 1.0f);
		const glm::vec4 Brass(0.92f, 0.72f, 0.3f, 1.0f);
		const glm::vec4 Blood(0.85f, 0.1f, 0.08f, 1.0f);
		glm::vec4 Alpha(glm::vec4 c, float a) { c.a *= a; return c; }

		float YawDegrees(const glm::vec3& d) { return glm::degrees(std::atan2(-d.x, -d.z)); }
	}

	//---------------------------------------------------------------------------------------------
	//setup
	//---------------------------------------------------------------------------------------------
	void NoirGame::Start(float width, float height) {
		WatchdogHeartbeat(); //(re)building the train can take a moment in debug builds
		scenarioStep = 0;
		scenarioTimer = 0.0f;
		world = NoirWorld();
		world.scene = &scene;
		world.train = &train;
		world.effects = &effects;
		world.ragdolls = &ragdolls;
		phase = Phase::Playing;
		phaseTimer = 0.0f;
		playTime = 0.0f;
		lives = 3;
		kills = shotsFired = headshots = 0;
		lastCar = 0;
		hurtFlash = hitMarker = killMarker = 0.0f;
		bot = nullptr;
		shotIndex = 0;
		nextShotTime = 1.0f;
		bridgeSummoned = false;
		roofPhase = false;

		Models::Get().BuildIfNeeded();
		ShaderManager::Get().SetMaterialShaderFiles("assets/shaders/pbr.vert", "assets/shaders/noir.frag");

		//---the look: gray night, ink lines, grain, rain---
		RenderSettings& look = renderer->settings;
		look.clearColor = glm::vec3(0.035f, 0.04f, 0.05f);
		look.fogColor = look.clearColor;
		look.fogDensity = 0.0085f;
		look.ambient = glm::vec3(0.15f, 0.16f, 0.19f);
		look.desaturate = 1.0f;
		look.toon = 1.0f;
		look.outline = 1.0f;
		look.outlineColor = glm::vec3(0.01f, 0.01f, 0.015f);
		look.grain = 0.07f;
		look.vignette = 0.6f;
		look.contrast = 1.12f;
		look.exposure = 1.15f;
		look.tonemap = 1.0f;
		renderer->shadowRadius = 16.0f;

		BuildTrain(scene, train);

		//moon light, low from the left so it slants through the windows
		moonDirection = glm::normalize(glm::vec3(0.78f, -0.55f, 0.28f));
		GameObject& moon = scene.CreateObject();
		moon.SetName("moonlight");
		moon.GetComponent<TransformComponent>()->SetRotation(glm::quatLookAt(moonDirection, glm::vec3(0, 1, 0)));
		moonLight = moon.AddComponent<DirectionalLightComponent>(glm::vec3(0.62f, 0.68f, 0.85f), 0.75f);

		scenery.Build(scene, train, moonDirection);
		freight.Build(scene, train);
		BuildPickups();
		tunnelDark = 0.0f;
		effects.Init(scene);
		ragdolls.Init(&world);

		//loose props that react to bullets
		const CarInfo& baggage = train.cars[3];
		auto prop = [this](ModelHandle model, const glm::vec3& position, const glm::vec3& half, float mass, bool cylinder) {
			GameObject& o = scene.CreateObject();
			o.SetName("prop");
			o.GetComponent<TransformComponent>()->SetPosition(position);
			o.AddComponent<MeshRenderer>(model);
			ColliderComponent* c = o.AddComponent<ColliderComponent>(SHAPE::Box);
			c->SetHalfExtent(half);
			c->layer = Layer::Prop;
			RigidBodyComponent* rb = o.AddComponent<RigidBodyComponent>();
			rb->SetMass(mass);
			rb->SetFriction(0.6f);
			rb->SetAngularDamping(1.5f);
		};
		Models& m = Models::Get();
		prop(m.crate, { 1.0f, FloorY + 0.41f, baggage.Mid() + 1.7f }, glm::vec3(0.4f), 18.0f, false);
		prop(m.crate, { 1.05f, FloorY + 1.23f, baggage.Mid() + 1.75f }, glm::vec3(0.4f), 18.0f, false);
		prop(m.barrel, { 1.1f, FloorY + 0.46f, baggage.Mid() - 1.6f }, { 0.32f, 0.45f, 0.32f }, 22.0f, true);

		//---cast---
		checkpoint = train.playerSpawn;
		Character* player = SpawnPlayer(train.playerSpawn, 0.0f);

		cameraObject = &scene.CreateObject();
		cameraObject->SetName("camera");
		CameraComponent* cam = cameraObject->AddComponent<CameraComponent>(static_cast<int>(width), static_cast<int>(height));
		cam->SetViewport(static_cast<int>(width), static_cast<int>(height));
		cam->farPlane = 420.0f;
		cam->nearPlane = 0.08f;
		camera = cameraObject->AddComponent<ThirdPersonCamera>(&scene, player->getOwner());
		camera->SetZoom(3.8f, 1.8f, 6.5f);
		camera->SetAimDistance(2.2f);
		camera->SetPivotOffset({ 0.0f, 0.72f, 0.0f });
		camera->SetShoulder(0.55f, 0.75f);
		camera->SetRumble(0.1f);
		camera->SetCollisionMask(Layer::World | Layer::Prop);
		scene.SetMainCamera(*cameraObject);

		if (options.autotest) {
			auto scripted = std::make_unique<ScriptedBrain>(camera);
			bot = scripted.get();
			player->brain = std::move(scripted);
			camera->SetMouseLook(false);
			Input::SetCursorLocked(false); //it plays itself: leave the mouse alone
		}
		else {
			player->brain = std::make_unique<PlayerBrain>(camera);
		}

		enemiesTotal = 0;
		for (size_t i = 0; i < train.spawns.size(); ++i) {
			SpawnEnemy(train.spawns[i], static_cast<int>(i));
			++enemiesTotal;
		}

		world.onHurt = [this](Character& victim, const HitInfo& hit) {
			if (&victim == world.player) {
				hurtFlash = std::min(1.0f, hurtFlash + 0.45f);
				camera->AddTrauma(0.25f);
			}
			else if (hit.attacker && hit.attacker == world.player) {
				hitMarker = 1.0f;
				if (hit.headshot) ++headshots;
			}
		};
		world.onDeath = [this](Character& victim, const HitInfo& hit) {
			if (victim.team == Team::Detective) {
				--lives;
				phase = Phase::Dead;
				phaseTimer = 3.5f;
				if (GameObject* torso = ragdolls.LastTorso()) { camera->SetTarget(torso); ragdolls.Protect(torso); }
				if (options.scenario == "roof" || options.scenario == "freight") { Capture("died"); quitRequested = true; } //a scripted run stops at the first death
				if (log.is_open()) log << "[" << world.time << "] DETECTIVE DIED: " << (hit.cause ? hit.cause : hit.environmental ? "environment" : "shot") << " at (" << victim.Position().x << ", " << victim.Position().y << ", " << victim.Position().z << ")" << (victim.prone ? " prone" : "") << (victim.crouching ? " crouching" : "") << "\n";
				camera->AddTrauma(0.6f);
				Banner(hit.cause ? hit.cause : hit.environmental ? (hit.direction.y > 0.1f ? "SWATTED OFF THE ROOF." : "OFF THE TRAIN.") : "YOU'VE BEEN PLUGGED.", 3.0f);
				if (bot) bot = nullptr;
			}
			else {
				++kills;
				killMarker = 1.0f;
				if (hit.attacker == world.player) camera->AddTrauma(0.12f);
				if (victim.label == "boss") Banner("THE BOSS IS DOWN", 3.0f);
			}
		};

		world.onLampHit = [this](GameObject& lamp, const glm::vec3& direction) { KnockLamp(lamp, direction); };

		Banner("MIDNIGHT EXPRESS", 4.5f);

		if (options.autotest) {
			std::filesystem::create_directories("captures");
			if (log.is_open()) log.close();
			log.open("captures/noir_log.txt", std::ios::app); //appends across restarts
			log << "noir autotest: " << scene.ObjectCount() << " objects, " << enemiesTotal << " goons, " << train.nodes.size() << " nav nodes\n";
			if (options.scenario == "roof" || options.scenario == "freight") {
				//just the detective at the foot of the coach's ladder, no goons in the way
				std::vector<Character*> goons;
				for (Character* c : world.characters) if (c->team == Team::Gang) goons.push_back(c);
				for (Character* c : goons) c->Despawn();
				enemiesTotal = 0;
				player->Teleport({ LadderX, FloorY + CharacterHalfHeight + 0.05f, train.cars[1].zBack + 0.5f }, 0.0f);
				scenarioStep = 0;
				scenarioTimer = 0.0f;
				log << "roof scenario\n";
			}
			if (options.scenario == "anim" || options.scenario == "fx") {
				//one boss (always taunts) facing the detective in the caboose aisle
				std::vector<Character*> goons;
				for (Character* c : world.characters) if (c->team == Team::Gang) goons.push_back(c);
				for (Character* c : goons) c->Despawn();
				float walkY = FloorY + CharacterHalfHeight + 0.05f;
				player->Teleport({ 0.0f, walkY, -4.0f }, 0.0f);
				SpawnEnemy({ { 0.0f, walkY, options.scenario == "fx" ? -8.5f : -5.4f }, 0, EnemyKind::Boss, 180.0f }, 1);
				enemiesTotal = 1;
				scenarioStep = 0;
				scenarioTimer = 0.0f;
				log << "anim scenario\n";
			}
		}
	}

	Character* NoirGame::SpawnPlayer(const glm::vec3& position, float yawDegrees) {
		GameObject& root = scene.CreateObject();
		root.SetName("detective");
		root.GetComponent<TransformComponent>()->SetPosition(position);
		Character* c = root.AddComponent<Character>(&world, Team::Detective, "detective", DetectiveOutfit(), PlayerRevolver(), 100.0f);
		c->label = "detective";
		c->invulnerable = options.god || options.autotest;
		c->Teleport(position, yawDegrees);
		world.characters.push_back(c);
		world.player = c;
		return c;
	}

	Character* NoirGame::SpawnEnemy(const SpawnPoint& spawn, int index) {
		GameObject& root = scene.CreateObject();
		root.SetName("goon");
		root.GetComponent<TransformComponent>()->SetPosition(spawn.position);
		Character* c = nullptr;
		switch (spawn.kind) {
		case EnemyKind::Boss:
			c = root.AddComponent<Character>(&world, Team::Gang, "boss", BossOutfit(), BossRevolver(), 320.0f);
			c->label = "boss";
			break;
		case EnemyKind::Tommy: {
			int variant = (index * 3 + 1) % 5;
			c = root.AddComponent<Character>(&world, Team::Gang, "tommy" + std::to_string(variant), GoonOutfit(variant), GoonTommy(), 90.0f);
			c->label = "tommy";
			break;
		}
		default: {
			int variant = (index * 2) % 5;
			c = root.AddComponent<Character>(&world, Team::Gang, "goon" + std::to_string(variant), GoonOutfit(variant), GoonRevolver(), 100.0f);
			c->label = "goon";
			break;
		}
		}
		c->brain = std::make_unique<EnemyBrain>(spawn.kind, index + 1);
		c->Teleport(spawn.position, spawn.yawDegrees);
		world.characters.push_back(c);
		return c;
	}

	int NoirGame::AliveEnemies() const {
		int n = 0;
		for (Character* c : world.characters) if (c->team == Team::Gang && c->label != "freight") ++n;
		return n;
	}
	int NoirGame::EnemiesInCar(int car) const {
		int n = 0;
		for (Character* c : world.characters)
			if (c->team == Team::Gang && train.CarAt(c->Position().z) == car) ++n;
		return n;
	}

	//---------------------------------------------------------------------------------------------
	//frame
	//---------------------------------------------------------------------------------------------
	//the cars rock side to side (a few slow waves + the odd jolt over a bad joint in the rails)
	//lamps are pendulums driven by that rocking, plus whatever bullets clip them
	void NoirGame::AnimateLamps(float dt) {
		float t = world.time;
		swayJolt = std::max(0.0f, swayJolt - dt * 3.0f);
		joltTimer -= dt;
		if (joltTimer <= 0.0f) {
			static std::mt19937 rng(31);
			joltTimer = std::uniform_real_distribution<float>(3.0f, 8.0f)(rng);
			swayJolt = 1.0f;
			joltSign = -joltSign;
			camera->AddTrauma(0.08f);
		}
		world.sway = glm::vec2(
			1.1f * std::sin(t * 1.15f) + 0.6f * std::sin(t * 2.6f + 1.0f) + joltSign * swayJolt * 4.0f,
			0.4f * std::sin(t * 0.7f + 2.0f) + swayJolt * 1.5f);

		constexpr float Gravity = 9.81f;
		for (size_t i = 0; i < train.lamps.size(); ++i) {
			Lamp& lamp = train.lamps[i];
			PointLightComponent* light = lamp.light->GetComponent<PointLightComponent>();
			float k = 1.0f;
			if (lamp.flicker) {
				//mostly steady, now and then a stutter
				float f = t * 13.0f + i * 7.1f;
				float n = std::sin(f) * std::sin(f * 2.37f + 1.3f) * std::sin(f * 0.61f);
				k = n > 0.55f ? 0.15f : 0.9f + 0.1f * std::sin(f * 3.1f);
			}
			if (lamp.hitFlicker > 0.0f) {
				lamp.hitFlicker -= dt;
				k *= std::fmod(lamp.hitFlicker, 0.12f) < 0.05f ? 0.2f : 1.0f;
			}
			light->intensity = lamp.baseIntensity * k;
			if (!lamp.pivot) continue;

			//pendulum: gravity pulls it back, the car's sway pushes the hook sideways (the lamp lags behind it)
			float g = Gravity / lamp.length;
			for (int axis = 0; axis < 2; ++axis) {
				float a = lamp.angle[axis];
				float drive = (axis == 0 ? world.sway.x : world.sway.y) / lamp.length;
				float accel = -g * std::sin(a) - drive * std::cos(a) - 0.6f * lamp.spin[axis];
				lamp.spin[axis] += accel * dt;
				lamp.angle[axis] = glm::clamp(a + lamp.spin[axis] * dt, -1.3f, 1.3f);
			}
			glm::quat swing = glm::angleAxis(lamp.angle.x, glm::vec3(0, 0, 1)) * glm::angleAxis(-lamp.angle.y, glm::vec3(1, 0, 0));
			lamp.pivot->GetComponent<TransformComponent>()->SetRotation(swing);
		}
	}

	//the freight brings hoods with it, takes them away again, and takes you too if you're still aboard
	void NoirGame::UpdateFreightCrew() {
		if (freight.JustArrived()) {
			++freightVisits;
			Banner("A FREIGHT PULLS ALONGSIDE", 3.0f);
			//hoods on the boxcar roofs first (they jump across), then on the decks
			std::vector<glm::vec3> spots = freight.GoonSpots();
			int count = std::min<int>(static_cast<int>(spots.size()), 4 + std::min(freightVisits, 3));
			for (int i = 0; i < count; ++i) {
				EnemyKind kind = (i + freightVisits) % 3 == 0 ? EnemyKind::Tommy : EnemyKind::Goon;
				//facing across the gap at our train
				Character* c = SpawnEnemy({ spots[i], -1, kind, 90.0f }, 50 + freightVisits * 7 + i);
				c->label = "freight";
				auto brain = std::make_unique<EnemyBrain>(kind, 300 + freightVisits * 11 + i);
				brain->holdPosition = true;
				c->brain = std::move(brain);
			}
			//and something worth jumping over for: a medkit, every other visit a spare fedora (+1 life)
			pickupKind = freightVisits % 2 == 0 ? PickupKind::SpareHat : PickupKind::Medkit;
			ShowPickup(true);
			if (log.is_open()) log << "[" << world.time << "] freight alongside, " << count << " hoods aboard\n";
		}
		//a hood leapt onto our train: one more to put down before the case is closed
		for (Character* c : world.characters) {
			if (c->label != "boarder") continue;
			c->label = "boarded";
			++enemiesTotal;
			if (bannerTimer < 0.5f) Banner("A HOOD JUMPED ABOARD!", 2.0f);
			if (log.is_open()) log << "[" << world.time << "] a hood boarded our train\n";
		}
		UpdatePickup();
		Character* player = world.player;
		if (player && freight.GetState() == FreightTrain::State::Leaving && world.OnFreight(player->Position()) && world.freight.min.z > train.rearZ + 6.0f) {
			HitInfo hit;
			hit.damage = 1000.0f;
			hit.environmental = true;
			hit.direction = glm::vec3(0, 0, 1);
			hit.cause = "LEFT BEHIND.";
			player->Kill(hit);
		}
		if (freight.JustLeft()) {
			std::vector<Character*> riders;
			for (Character* c : world.characters) if (c->label == "freight") riders.push_back(c);
			for (Character* c : riders) c->Despawn();
			ShowPickup(false);
			if (log.is_open()) log << "[" << world.time << "] freight gone, " << riders.size() << " hoods rode off\n";
		}
	}

	//---pickups riding the freight---
	void NoirGame::BuildPickups() {
		pickupRoot = &scene.CreateObject();
		pickupRoot->SetName("pickup");
		pickupRoot->GetComponent<TransformComponent>()->parent = freight.Root()->GetComponent<TransformComponent>();
		pickupRoot->GetComponent<TransformComponent>()->SetPosition(freight.PickupSpot(1));
		//medkit: white case, red cross that glows (keeps its colour in the gray)
		static ModelHandle medkit = 0;
		if (!medkit) {
			MeshBuilder b;
			b.Box({ 0, 0, 0 }, { 0.26f, 0.17f, 0.12f }, M(0.92f, 0.92f, 0.9f, 0.5f));
			b.Box({ 0, 0.2f, 0 }, { 0.08f, 0.03f, 0.03f }, M(0.2f, 0.2f, 0.2f));
			for (float side : { -1.0f, 1.0f }) {
				b.Box({ 0, 0, side * 0.125f }, { 0.13f, 0.035f, 0.005f }, Glow(1.0f, 0.1f, 0.08f, 2.0f));
				b.Box({ 0, 0, side * 0.125f }, { 0.035f, 0.13f, 0.005f }, Glow(1.0f, 0.1f, 0.08f, 2.0f));
			}
			medkit = b.Build();
		}
		medkitObject = &scene.CreateObject();
		medkitObject->GetComponent<TransformComponent>()->parent = pickupRoot->GetComponent<TransformComponent>();
		medkitObject->AddComponent<MeshRenderer>(medkit)->castShadows = false;
		hatObject = &scene.CreateObject();
		hatObject->GetComponent<TransformComponent>()->parent = pickupRoot->GetComponent<TransformComponent>();
		hatObject->GetComponent<TransformComponent>()->SetSize(glm::vec3(1.4f));
		hatObject->AddComponent<MeshRenderer>(Models::Get().CharacterLook("detective", DetectiveOutfit(), WeaponModel::Revolver).parts[static_cast<int>(Part::Hat)])->castShadows = false;
		GameObject& glow = scene.CreateObject();
		glow.GetComponent<TransformComponent>()->parent = pickupRoot->GetComponent<TransformComponent>();
		glow.GetComponent<TransformComponent>()->SetPosition({ 0, 0.5f, 0 });
		pickupLight = glow.AddComponent<PointLightComponent>(glm::vec3(1.0f, 0.75f, 0.35f), 0.0f, 3.5f);
		pickupLight->reveal = 1.0f;
		pickupActive = false;
		ShowPickup(false);
	}

	void NoirGame::ShowPickup(bool show) {
		pickupActive = show;
		medkitObject->GetComponent<MeshRenderer>()->visible = show && pickupKind == PickupKind::Medkit;
		hatObject->GetComponent<MeshRenderer>()->visible = show && pickupKind == PickupKind::SpareHat;
		pickupLight->intensity = show ? 2.2f : 0.0f;
		pickupLight->color = pickupKind == PickupKind::Medkit ? glm::vec3(1.0f, 0.25f, 0.2f) : glm::vec3(1.0f, 0.8f, 0.4f);
	}

	void NoirGame::UpdatePickup() {
		if (!pickupActive) return;
		//bob and spin so it reads as a pickup from the other train
		float t = world.time;
		glm::quat spin = glm::angleAxis(t * 2.0f, glm::vec3(0, 1, 0));
		for (GameObject* o : { medkitObject, hatObject }) {
			TransformComponent* tr = o->GetComponent<TransformComponent>();
			tr->SetPosition({ 0, 0.12f * std::sin(t * 3.0f), 0 });
			tr->SetRotation(spin);
		}
		Character* player = world.player;
		if (!player) return;
		glm::vec3 at = pickupRoot->GetComponent<TransformComponent>()->GetPosition();
		if (glm::distance(player->Position(), at + glm::vec3(0, 0.3f, 0)) > 1.2f) return;
		effects.Burst(at, 4);
		if (pickupKind == PickupKind::Medkit) {
			player->health = player->maxHealth;
			Banner("PATCHED UP", 2.0f);
		}
		else {
			++lives;
			Banner("SPARE FEDORA! +1 LIFE", 2.5f);
		}
		if (log.is_open()) log << "[" << world.time << "] picked up the " << (pickupKind == PickupKind::Medkit ? "medkit" : "spare fedora") << "\n";
		ShowPickup(false);
	}

	void NoirGame::KnockLamp(GameObject& object, const glm::vec3& direction) {
		for (Lamp& lamp : train.lamps) {
			if (lamp.pivot != &object) continue;
			//a bullet clipping the shade shoves it the way the bullet was going
			float kick = 4.5f / std::max(lamp.length, 0.2f);
			lamp.spin.x += direction.x * kick;
			lamp.spin.y += direction.z * kick;
			lamp.hitFlicker = 0.5f;
			return;
		}
	}

	void NoirGame::UpdateLook(float dt) {
		RenderSettings& look = renderer->settings;
		look.time = world.time;
		glm::vec3 focus = world.player ? world.player->Position() : cameraObject->GetComponent<TransformComponent>()->GetPosition();
		renderer->shadowCenter = focus;

		//rain only out in the open
		glm::vec3 cameraPosition = cameraObject->GetComponent<TransformComponent>()->GetPosition();
		bool underTunnel = scenery.InTunnel(cameraPosition.z);
		tunnelDark = glm::mix(tunnelDark, underTunnel ? 1.0f : 0.0f, 1.0f - std::exp(-4.0f * dt));
		moonLight->intensity = glm::mix(0.75f, 0.05f, tunnelDark);
		look.ambient = glm::mix(glm::vec3(0.15f, 0.16f, 0.19f), glm::vec3(0.05f, 0.05f, 0.06f), tunnelDark);
		float wantRain = (train.IsIndoors(cameraPosition) || underTunnel) ? 0.0f : 0.55f;
		rainAmount = glm::mix(rainAmount, wantRain, 1.0f - std::exp(-5.0f * dt));
		look.rain = rainAmount;

		hurtFlash = std::max(0.0f, hurtFlash - dt * 1.6f);
		float lowHealth = world.player ? glm::clamp(1.0f - world.player->health / 45.0f, 0.0f, 1.0f) : 0.0f;
		float pulse = 0.5f + 0.5f * std::sin(world.time * 6.0f);
		look.screenTint = glm::vec4(0.55f, 0.02f, 0.02f, hurtFlash * 0.32f + lowHealth * 0.12f * pulse);
		look.vignette = 0.6f + lowHealth * 0.35f;
		look.exposure = 1.15f + effects.FlashAmount() * 0.12f;

		float fadeIn = glm::clamp(1.0f - playTime / 1.5f, 0.0f, 1.0f);
		float fadeOut = phase == Phase::Dead && lives <= 0 ? glm::clamp(1.0f - phaseTimer / 2.0f, 0.0f, 0.6f) : 0.0f;
		look.fade = std::max(fadeIn, fadeOut);
	}

	void NoirGame::Update(float dt) {
		world.time += dt;
		playTime += dt;
		hitMarker = std::max(0.0f, hitMarker - dt * 4.0f);
		killMarker = std::max(0.0f, killMarker - dt * 1.5f);
		bannerTimer -= dt;

		if (options.scenario == "falloff") DriveFalloffScenario(dt); //also runs between lives
		else if (bot) {
			if (options.scenario == "roof") DriveRoofScenario(dt);
			else if (options.scenario == "anim") DriveAnimScenario(dt);
			else if (options.scenario == "fx") DriveFxScenario(dt);
			else if (options.scenario == "freight") DriveFreightScenario(dt);
			else DriveBot(dt);
		}
		if (options.autotest && world.time > 100.0f) quitRequested = true; //safety net

		int ammoBefore = world.player ? world.player->ammo : 0;
		effects.Update(dt);
		effects.Draw(renderer->Particles());
		//now and then a wheel bites the rail: a spray of sparks under a random bogie
		wheelSparkTimer -= dt;
		if (wheelSparkTimer <= 0.0f) {
			static std::mt19937 sparkRng(17);
			std::uniform_real_distribution<float> unit(0.0f, 1.0f);
			wheelSparkTimer = 0.15f + unit(sparkRng) * 0.5f;
			const CarInfo& car = train.cars[static_cast<size_t>(unit(sparkRng) * train.cars.size()) % train.cars.size()];
			float z = unit(sparkRng) < 0.5f ? car.zFront + 2.0f : car.zBack - 2.0f;
			effects.WheelSparks({ unit(sparkRng) < 0.5f ? -0.85f : 0.85f, 0.15f, z + (unit(sparkRng) - 0.5f) * 1.5f }, world.trainSpeed);
		}
		ragdolls.Update(dt);
		freight.Update(dt, world);
		UpdateFreightCrew();
		scenery.Update(dt, world);
		AnimateLamps(dt);

		//engine smoke, blown back over the train
		smokeTimer -= dt;
		if (smokeTimer <= 0.0f) {
			smokeTimer = 0.07f;
			static std::mt19937 rng(5);
			std::uniform_real_distribution<float> jitter(-0.4f, 0.4f);
			effects.Smoke(train.smokestack + glm::vec3(jitter(rng), 0, jitter(rng)), glm::vec3(jitter(rng), 3.0f, world.trainSpeed * 0.35f), 0.9f, 2.6f);
		}

		Character* player = world.player;
		switch (phase) {
		case Phase::Playing:
			if (player) {
				if (player->timeSinceHurt > 4.0f) player->health = std::min(player->maxHealth, player->health + 14.0f * dt);
				//the camera looks from lower down when you duck or lie flat
				camera->SetPivotOffset({ 0.0f, player->prone ? -0.3f : (player->crouching ? 0.3f : 0.72f), 0.0f });
				int car = train.CarAt(player->Position().z);
				if (car > lastCar && train.IsAboard(player->Position())) {
					lastCar = car;
					const CarInfo& info = train.cars[car];
					checkpoint = glm::vec3(0.0f, FloorY + CharacterHalfHeight + 0.05f, info.zBack + 1.0f);
					if (bannerTimer < 1.0f) Banner(info.name, 2.5f);
				}
			}
			if (AliveEnemies() == 0 && enemiesTotal > 0) {
				phase = Phase::Won;
				phaseTimer = 0.0f;
				Banner("CASE CLOSED", 1e9f);
				if (world.player) world.player->PlayClip("victory", true); //hat tip and a little shuffle (Blender clip)
			}
			break;
		case Phase::Dead:
			phaseTimer -= dt;
			if (phaseTimer <= 0.0f) {
				if (lives > 0) {
					Character* fresh = SpawnPlayer(checkpoint, 0.0f);
					if (options.autotest) {
						auto scripted = std::make_unique<ScriptedBrain>(camera);
						bot = scripted.get();
						fresh->brain = std::move(scripted);
					}
					else fresh->brain = std::make_unique<PlayerBrain>(camera);
					camera->SetTarget(fresh->getOwner());
					ragdolls.Protect(nullptr);
					scenarioStep = 0;
					scenarioTimer = 0.0f;
					phase = Phase::Playing;
					Banner("BACK ON YOUR FEET", 2.0f);
				}
				else {
					phase = Phase::GameOver;
					Banner("CASE FAILED", 1e9f);
				}
			}
			break;
		case Phase::Won:
		case Phase::GameOver:
			phaseTimer += dt;
			if (phaseTimer > 1.0f && (Input::GetKeyDown(GLFW_KEY_ENTER) || Input::GetMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT))) restartRequested = true;
			break;
		}

		UpdateLook(dt);
		if (player && player->ammo < ammoBefore) ++shotsFired;
	}

	//---------------------------------------------------------------------------------------------
	//HUD
	//---------------------------------------------------------------------------------------------
	void NoirGame::DrawHUD(UIRenderer& ui) {
		const float w = static_cast<float>(ui.Width()), h = static_cast<float>(ui.Height());
		const float s = h / 1080.0f;
		const float cx = w * 0.5f, cy = h * 0.5f;
		Character* player = world.player;

		auto shadowText = [&](float x, float y, float scale, const std::string& text, glm::vec4 color, bool centered) {
			float offset = std::max(1.0f, scale * 0.6f);
			if (centered) {
				ui.TextCentered(x + offset, y + offset, scale, text, glm::vec4(0, 0, 0, color.a * 0.85f));
				ui.TextCentered(x, y, scale, text, color);
			}
			else {
				ui.Text(x + offset, y + offset, scale, text, glm::vec4(0, 0, 0, color.a * 0.85f));
				ui.Text(x, y, scale, text, color);
			}
		};

		if (player && phase == Phase::Playing) {
			//---crosshair: four ticks that open up when moving, close when aiming---
			float speed = glm::length(glm::vec2(player->Velocity().x, player->Velocity().z));
			float gap = (player->command.aim ? 6.0f : 10.0f + speed * 1.5f) * s;
			float len = 9.0f * s, thick = 2.5f * s;
			glm::vec4 cross = Alpha(Paper, 0.9f);
			ui.Rect(cx - thick * 0.5f, cy - gap - len, thick, len, cross);
			ui.Rect(cx - thick * 0.5f, cy + gap, thick, len, cross);
			ui.Rect(cx - gap - len, cy - thick * 0.5f, len, thick, cross);
			ui.Rect(cx + gap, cy - thick * 0.5f, len, thick, cross);
			ui.Circle(cx, cy, 2.0f * s, cross);
			if (hitMarker > 0.0f || killMarker > 0.6f) {
				glm::vec4 c = killMarker > 0.6f ? Blood : Paper;
				float a = std::max(hitMarker, (killMarker - 0.6f) * 2.5f);
				float r0 = 8.0f * s, r1 = 18.0f * s;
				for (int i = 0; i < 4; ++i) {
					glm::vec2 d(i % 2 ? 1.0f : -1.0f, i < 2 ? 1.0f : -1.0f);
					d = glm::normalize(d);
					ui.Line({ cx + d.x * r0, cy + d.y * r0 }, { cx + d.x * r1, cy + d.y * r1 }, 3.0f * s, Alpha(c, a));
				}
			}

			//---revolver cylinder, bottom right---
			float rx = w - 140.0f * s, ry = h - 140.0f * s, R = 78.0f * s;
			ui.Circle(rx, ry, R + 6.0f * s, Alpha(Ink, 0.75f));
			ui.Circle(rx, ry, R, Alpha(glm::vec4(0.35f, 0.35f, 0.37f, 1.0f), 1.0f), 6.0f * s);
			int loaded = player->IsReloading() ? static_cast<int>(player->ReloadProgress() * player->weapon.magazine) : player->ammo;
			float spin = player->IsReloading() ? world.time * 6.0f : 0.0f;
			for (int i = 0; i < player->weapon.magazine; ++i) {
				float a = spin + i / (float)player->weapon.magazine * 6.2831853f - 1.5707963f;
				float px = rx + std::cos(a) * R * 0.58f, py = ry + std::sin(a) * R * 0.58f;
				ui.Circle(px, py, R * 0.24f, Alpha(Ink, 1.0f));
				if (i < loaded) {
					ui.Circle(px, py, R * 0.19f, Brass);
					ui.Circle(px, py, R * 0.08f, glm::vec4(0.6f, 0.42f, 0.15f, 1.0f));
				}
			}
			ui.Circle(rx, ry, R * 0.14f, glm::vec4(0.3f, 0.3f, 0.32f, 1.0f));
			if (player->IsReloading()) shadowText(rx, ry + R + 14.0f * s, 3.0f * s, "RELOADING", Paper, true);

			//---health, bottom left---
			float hx = 48.0f * s, hy = h - 110.0f * s, hw = 360.0f * s, hh = 22.0f * s;
			shadowText(hx, hy - 34.0f * s, 3.5f * s, "HEALTH", Paper, false);
			ui.Rect(hx - 4 * s, hy - 4 * s, hw + 8 * s, hh + 8 * s, Alpha(Ink, 0.8f));
			float fraction = glm::clamp(player->health / player->maxHealth, 0.0f, 1.0f);
			glm::vec4 bar = fraction < 0.35f ? Blood : Paper;
			ui.Rect(hx, hy, hw * fraction, hh, bar);
			for (int i = 1; i < 10; ++i) ui.Rect(hx + hw * i / 10.0f, hy, 2.0f * s, hh, Alpha(Ink, 0.5f));
			//lives as fedoras
			for (int i = 0; i < lives; ++i) {
				float fx = hx + i * 64.0f * s, fy = hy + 46.0f * s;
				ui.Rect(fx, fy + 16 * s, 52 * s, 7 * s, Paper);
				ui.Rect(fx + 11 * s, fy, 30 * s, 18 * s, Paper);
				ui.Rect(fx + 11 * s, fy + 10 * s, 30 * s, 5 * s, Alpha(Ink, 0.8f));
			}

			//---where am I, how many left---
			int car = train.CarAt(player->Position().z);
			std::string where = car >= 0 ? train.cars[car].name : "BETWEEN CARS";
			if (player->OnRoof()) where += " - ROOF";
			shadowText(48.0f * s, 44.0f * s, 4.0f * s, where, Paper, false);
			shadowText(48.0f * s, 84.0f * s, 3.0f * s, "GOONS LEFT: " + std::to_string(AliveEnemies()) + " / " + std::to_string(enemiesTotal), Alpha(Paper, 0.85f), false);

			//kill tally, top right: groups of five
			float tx = w - 60.0f * s;
			for (int i = 0; i < kills; ++i) {
				int group = i / 5, mark = i % 5;
				float gx = tx - group * 70.0f * s;
				if (mark < 4) ui.Rect(gx - 50 * s + mark * 12 * s, 44 * s, 4 * s, 40 * s, Paper);
				else ui.Line({ gx - 56 * s, 80 * s }, { gx + 2 * s, 48 * s }, 4 * s, Blood);
			}

			//---hazard warnings (only matter up top)---
			glm::vec3 pp = player->Position();
			bool high = pp.y > 4.3f;
			float ahead = scenery.HazardDistanceAhead(pp.z);
			bool tunnelHazard = scenery.CurrentHazard() == HazardKind::Tunnel;
			bool flash = std::fmod(world.time, 0.5f) < 0.3f;
			if (high && ahead > 0.0f && ahead < 140.0f) {
				const char* text = tunnelHazard ? "TUNNEL! LIE DOWN! [V]" : "LOW BRIDGE! DUCK! [C]";
				if (flash) shadowText(cx, h * 0.24f, 6.0f * s, text, Blood, true);
				shadowText(cx, h * 0.24f + 56 * s, 3.0f * s, std::to_string(static_cast<int>(ahead)) + " M", Paper, true);
			}
			else if (high && scenery.InTunnel(pp.z)) {
				shadowText(cx, h * 0.24f, 4.0f * s, "STAY DOWN...", Alpha(Paper, 0.8f), true);
			}

			//---the freight train---
			if (freight.GetState() == FreightTrain::State::Alongside) {
				int left = static_cast<int>(freight.TimeLeftAlongside());
				glm::vec4 c = left < 8 && flash ? Blood : Alpha(Paper, 0.85f);
				shadowText(w - 48.0f * s - ui.TextWidth(3.0f * s, "FREIGHT ALONGSIDE  00"), 100.0f * s, 3.0f * s, "FREIGHT ALONGSIDE  " + std::to_string(left), c, false);
			}
			if (freight.GetState() == FreightTrain::State::Leaving && world.OnFreight(pp) && flash)
				shadowText(cx, h * 0.32f, 5.0f * s, "IT'S DROPPING BACK - JUMP!", Blood, true);
			if (player->prone) shadowText(cx, h - 120.0f * s, 2.6f * s, "LYING DOWN  [V] GET UP", Alpha(Paper, 0.7f), true);

			//controls, for the first moments
			if (playTime < 16.0f && !options.autotest) {
				float a = glm::clamp(16.0f - playTime, 0.0f, 1.0f);
				shadowText(cx, h - 96.0f * s, 2.6f * s, "WASD MOVE  SHIFT RUN  SPACE JUMP  C DUCK  V LIE DOWN  F KICK", Alpha(Paper, a * 0.8f), true);
				shadowText(cx, h - 66.0f * s, 2.6f * s, "RMB AIM  LMB SHOOT  R RELOAD  W AT A LADDER CLIMBS", Alpha(Paper, a * 0.8f), true);
			}
		}

		//---banner: titles, car names, deaths---
		if (bannerTimer > 0.0f && !banner.empty()) {
			float a = glm::clamp(bannerTimer, 0.0f, 1.0f) * glm::clamp((playTime > 0.6f ? 1.0f : playTime / 0.6f), 0.0f, 1.0f);
			bool title = banner == "MIDNIGHT EXPRESS" || phase == Phase::Won || phase == Phase::GameOver;
			float scale = (title ? 12.0f : 6.0f) * s;
			float y = title ? h * 0.36f : h * 0.3f;
			ui.Rect(0, y - 22 * s, w, scale * 7.0f + 44 * s, Alpha(Ink, 0.55f * a));
			shadowText(cx, y, scale, banner, Alpha(phase == Phase::GameOver ? Blood : Paper, a), true);
			if (banner == "MIDNIGHT EXPRESS")
				shadowText(cx, y + scale * 7.0f + 40 * s, 3.2f * s, "THE NIGHT TRAIN IS FULL OF HOODS. GET TO THE ENGINE.", Alpha(Paper, a * 0.8f), true);
		}
		if (phase == Phase::Won || phase == Phase::GameOver) {
			int minutes = static_cast<int>(playTime) / 60, seconds = static_cast<int>(playTime) % 60;
			std::ostringstream stats;
			stats << "GOONS " << kills << "   HEADSHOTS " << headshots << "   TIME " << minutes << ":" << std::setw(2) << std::setfill('0') << seconds;
			shadowText(cx, h * 0.36f + 150 * s, 3.5f * s, stats.str(), Paper, true);
			shadowText(cx, h * 0.36f + 200 * s, 3.0f * s, "PRESS ENTER TO RIDE AGAIN", Alpha(Paper, 0.6f + 0.4f * std::sin(world.time * 3.0f)), true);
		}
	}

	//---------------------------------------------------------------------------------------------
	//autotest: a bot plays (invulnerable), screenshots go to captures/
	//---------------------------------------------------------------------------------------------
	void NoirGame::DriveBot(float dt) {
		Character* p = world.player;
		if (!p || !bot) return;
		glm::vec3 position = p->Position();
		glm::vec3 eye = cameraObject->GetComponent<TransformComponent>()->GetPosition();

		//nearest goon in sight
		Character* target = nullptr;
		float best = 22.0f;
		for (Character* c : world.characters) {
			if (c->team != Team::Gang) continue;
			float d = glm::distance(c->Position(), position);
			if (d >= best) continue;
			RaycastOptions options;
			options.ignore = p->getOwner();
			options.layerMask = Layer::World | Layer::Character | Layer::Prop;
			RaycastHit hit;
			glm::vec3 from = p->HeadPosition();
			if (scene.Raycast(from, c->ChestPosition() - from, hit, options) && hit.collider->getOwner() == c->getOwner()) {
				best = d;
				target = c;
			}
		}

		bot->sprint = false;
		bot->crouch = false;
		//hazards: duck under bridges, lie flat for tunnels (the full run just reacts to whatever comes)
		float ahead = scenery.HazardDistanceAhead(position.z);
		bool tunnelHazard = scenery.CurrentHazard() == HazardKind::Tunnel;
		if (position.y > 4.3f && ahead > -1.0f && ahead < 25.0f) { if (tunnelHazard) bot->prone = true; else bot->crouch = true; }
		if (position.y > 4.3f && scenery.InTunnel(position.z)) bot->prone = true;
		if (!(position.y > 4.3f && (scenery.InTunnel(position.z) || (ahead > -1.0f && ahead < 25.0f && tunnelHazard)))) bot->prone = false;

		if (target) {
			//ducking behind a bench: go for the head. close enough: boot him
			glm::vec3 aimAt = target->LowProfile() ? target->HeadPosition() + glm::vec3(0, 0.1f, 0) : target->ChestPosition() + glm::vec3(0, 0.25f, 0);
			glm::vec3 d = glm::normalize(aimAt - eye);
			if (glm::distance(target->Position(), position) < 1.6f) bot->kick = true;
			float yaw = YawDegrees(d);
			float pitch = glm::degrees(std::asin(glm::clamp(d.y, -1.0f, 1.0f)));
			float yawError = std::remainder(yaw - bot->lookYawDegrees, 360.0f);
			bot->lookYawDegrees += yawError * std::min(1.0f, dt * 10.0f);
			bot->lookPitchDegrees = glm::mix(bot->lookPitchDegrees, pitch, std::min(1.0f, dt * 10.0f));
			bot->aim = true;
			bot->move = glm::vec2(0);
			if (logTimer - dt <= 0.0f) log << "   bot target " << target->label << " at " << glm::distance(target->Position(), position) << " m, yaw error " << yawError << "\n";
			botFireTimer -= dt;
			if (botFireTimer <= 0.0f && std::abs(yawError) < 4.0f) {
				bot->fire = true;
				botFireTimer = 0.5f;
				if (kills == 0 && shotsFired == 1) Capture("first_shots");
			}
		}
		else {
			bot->aim = false;
			//walk the nav graph towards the nearest goon, or the engine
			glm::vec3 goal = train.nodes[train.NearestNode({ 0, 0, train.cars.back().zBack - 2.0f })].position;
			float nearest = 1e9f;
			for (Character* c : world.characters) {
				if (c->team != Team::Gang) continue;
				float d = glm::distance(c->Position(), position);
				if (d < nearest) { nearest = d; goal = c->Position(); }
			}
			std::vector<int> path = train.FindPath(train.NearestNode(position), train.NearestNode(goal));
			glm::vec3 next = goal;
			bool jump = false;
			//the nearest node can be behind us: when we're already closer to the second node than the first is, skip the first
			//(otherwise standing between two nodes flips the path start every frame and the bot walks back and forth)
			size_t first = 0;
			if (path.size() >= 2) {
				glm::vec3 a = train.nodes[path[0]].position, b = train.nodes[path[1]].position;
				if (glm::distance(position, b) < glm::distance(a, b)) first = 1;
			}
			for (size_t i = first; i < path.size(); ++i) {
				glm::vec3 n = train.nodes[path[i]].position;
				if (glm::length(glm::vec2(n.x - position.x, n.z - position.z)) < 0.5f && std::abs(n.y - position.y) < 1.3f) continue;
				next = n;
				if (i > 0) for (const NavLink& link : train.links[path[i - 1]])
					if (link.to == path[i] && link.type == NavLinkType::Jump && p->grounded) jump = true;
				break;
			}
			if (logTimer - dt <= 0.0f) {
				log << "   bot goal (" << goal.x << ", " << goal.y << ", " << goal.z << ") next (" << next.x << ", " << next.y << ", " << next.z << ") path " << path.size() << "\n";
				for (Character* c : world.characters) {
					if (c->team != Team::Gang) continue;
					glm::vec3 q = c->Position();
					log << "   " << c->label << " (" << q.x << ", " << q.y << ", " << q.z << ") hp " << c->health << (c->climbing ? " climbing" : "") << "\n";
				}
			}
			glm::vec3 to = next - position;
			to.y = 0.0f;
			if (glm::length(to) > 0.05f) {
				to = glm::normalize(to);
				float yaw = YawDegrees(to);
				bot->lookYawDegrees += std::remainder(yaw - bot->lookYawDegrees, 360.0f) * std::min(1.0f, dt * 6.0f);
				bot->lookPitchDegrees = glm::mix(bot->lookPitchDegrees, -12.0f, std::min(1.0f, dt * 3.0f));
				float y = glm::radians(bot->lookYawDegrees);
				glm::vec3 forward(-std::sin(y), 0, -std::cos(y)), right(std::cos(y), 0, -std::sin(y));
				bot->move = glm::vec2(glm::dot(to, right), glm::dot(to, forward));
				bot->sprint = !p->OnRoof();
				bot->jump = jump;
			}
		}

		//regular screenshots + a log line
		if (world.time >= nextShotTime) {
			nextShotTime = world.time + 4.0f;
			Capture("tick");
		}
		logTimer -= dt;
		if (logTimer <= 0.0f) {
			logTimer = 2.0f;
			log << std::fixed << std::setprecision(2) << "[" << world.time << "] fps " << Time::FPS() << " objects " << scene.ObjectCount()
				<< " pos (" << position.x << ", " << position.y << ", " << position.z << ") car " << train.CarAt(position.z)
				<< (p->OnRoof() ? " roof" : "") << (p->climbing ? " climbing" : "") << " goons " << AliveEnemies() << " kills " << kills
				<< " ragdolls " << ragdolls.Count() << " drawn " << renderer->GetStats().objectsDrawn << "\n";
			log.flush();
		}
		if (world.time > 90.0f || phase == Phase::Won) {
			if (phase == Phase::Won) Capture("won");
			log << "[" << world.time << "] done. kills " << kills << " / " << enemiesTotal << (phase == Phase::Won ? " WON" : "") << "\n";
			quitRequested = true;
		}
	}

	//scripted tour of everything up top: ladder, low bridge (duck), tunnel (lie flat), freight (jump over and back)
	void NoirGame::DriveRoofScenario(float dt) {
		Character* p = world.player;
		if (!p || !bot) return;
		glm::vec3 position = p->Position();
		scenarioTimer += dt;
		bot->move = glm::vec2(0);
		bot->sprint = false;
		bot->aim = false;
		bot->lookPitchDegrees = -8.0f;
		bot->crouch = false;
		bot->prone = false;
		//walk towards a world point (the bot moves relative to where it looks)
		auto walkTo = [&](const glm::vec3& goal, float lookYaw) {
			bot->lookYawDegrees = lookYaw;
			glm::vec3 to = goal - position;
			to.y = 0.0f;
			if (glm::length(to) < 0.15f) return true;
			to = glm::normalize(to);
			float y = glm::radians(lookYaw);
			glm::vec3 forward(-std::sin(y), 0, -std::cos(y)), right(std::cos(y), 0, -std::sin(y));
			bot->move = glm::vec2(glm::dot(to, right), glm::dot(to, forward));
			return false;
		};
		auto next = [&](const char* what) {
			++scenarioStep;
			scenarioTimer = 0.0f;
			log << std::fixed << std::setprecision(2) << "[" << world.time << "] step " << scenarioStep << ": " << what
				<< " at (" << position.x << ", " << position.y << ", " << position.z << ")\n";
			log.flush();
		};
		float ahead = scenery.HazardDistanceAhead(position.z);

		switch (scenarioStep) {
		case 0: //up the ladder on the coach's back wall
			bot->lookYawDegrees = 0.0f;
			bot->move = glm::vec2(0, 1);
			if (p->climbing && position.y > 3.0f && shotIndex == 0) Capture("ladder");
			if (position.y > 4.6f && p->grounded) next("on the roof");
			if (scenarioTimer > 12.0f) next("ladder TIMEOUT");
			break;
		case 1: //along the roof, clear of the vents
			if (walkTo({ 1.25f, position.y, train.cars[1].zBack - 2.5f }, 0.0f) || scenarioTimer > 4.0f) { //outside the vents, level with a boxcar
				scenery.Summon(HazardKind::LowBridge, 35.0f, position.z);
				next("bridge coming");
			}
			break;
		case 2: //duck under the bridge
			bot->lookYawDegrees = 0.0f;
			bot->crouch = ahead < 18.0f;
			if (ahead < 2.5f && ahead > 0.0f && scenarioTimer > 0.2f && !roofPhase) { roofPhase = true; Capture("bridge_duck"); }
			if (ahead < -3.0f) {
				Capture("bridge_passed");
				scenery.Summon(HazardKind::Tunnel, 35.0f, position.z);
				roofPhase = false;
				next(p->dead ? "bridge KILLED us" : "survived the bridge, tunnel coming");
			}
			break;
		case 3: //flat for the tunnel
			bot->lookYawDegrees = 0.0f;
			bot->prone = ahead < 24.0f && ahead > -TunnelLength - 2.0f;
			if (ahead < 3.0f && !roofPhase) { roofPhase = true; Capture("tunnel_entry"); }
			if (ahead < -20.0f && ahead > -21.0f) Capture("in_tunnel");
			if (ahead < -TunnelLength - 4.0f) {
				bot->prone = false;
				freight.Summon();
				next("out of the tunnel, freight summoned");
			}
			break;
		case 4: //wait for the freight, watching it come
			bot->lookYawDegrees = -110.0f;
			if (freight.GetState() == FreightTrain::State::Alongside && scenarioTimer > 1.0f) {
				Capture("freight_alongside");
				next("freight alongside");
			}
			if (scenarioTimer > 20.0f) next("freight TIMEOUT");
			break;
		case 5: //walk off the edge with a jump, let go once over the boxcar roof
			bot->lookYawDegrees = -90.0f;
			bot->move = (p->grounded || position.x < 4.2f) ? glm::vec2(0, 1) : glm::vec2(0);
			if (world.OnFreight(position) && p->grounded) bot->move = glm::vec2(0);
			if (position.x > 1.2f && p->grounded && !world.OnFreight(position)) bot->jump = true;
			if (position.x > 2.4f && position.x < 2.9f && !p->grounded) Capture("leap");
			if (world.OnFreight(position) && p->grounded && scenarioTimer > 0.5f) {
				Capture("on_freight");
				next("landed on the freight");
			}
			if (scenarioTimer > 6.0f) next("leap TIMEOUT");
			break;
		case 6: //look back at our train from over there
			bot->lookYawDegrees = 90.0f;
			if (scenarioTimer > 1.5f) {
				Capture("view_from_freight");
				next("jumping back");
			}
			break;
		case 7: //and back again
			bot->lookYawDegrees = 90.0f;
			bot->move = (p->grounded || position.x > 1.0f) ? glm::vec2(0, 1) : glm::vec2(0);
			if (train.IsOnRoof(position) && p->grounded) bot->move = glm::vec2(0);
			if (position.x < 3.8f && p->grounded && world.OnFreight(position)) bot->jump = true;
			if (position.x < 1.5f && p->grounded && train.IsOnRoof(position) && scenarioTimer > 0.5f) {
				Capture("back_aboard");
				next("back on our roof");
			}
			if (scenarioTimer > 6.0f) next("leap back TIMEOUT");
			break;
		default:
			if (scenarioTimer > 1.5f) {
				log << "[" << world.time << "] roof scenario done, player " << (world.player ? "alive" : "dead") << "\n";
				quitRequested = true;
			}
			break;
		}

		logTimer -= dt;
		if (logTimer <= 0.0f) {
			logTimer = 1.0f;
			log << std::fixed << std::setprecision(2) << "[" << world.time << "] fps " << Time::FPS() << " pos (" << position.x << ", " << position.y << ", " << position.z << ")"
				<< (p->grounded ? " grounded" : " air") << (p->climbing ? " climbing" : "") << (p->crouching ? " crouch" : "") << (p->prone ? " prone" : "")
				<< (world.OnFreight(position) ? " on-freight" : "") << " hazard " << (scenery.CurrentHazard() == HazardKind::Tunnel ? "tunnel" : "bridge") << " " << ahead
				<< " freight " << static_cast<int>(freight.GetState()) << "\n";
		}
		if (world.time > 75.0f) quitRequested = true;
	}

	//Blender clips in the game: a goon taunts, the detective kicks him, then dances
	void NoirGame::DriveAnimScenario(float dt) {
		Character* p = world.player;
		if (!p || !bot) return;
		scenarioTimer += dt;
		bot->move = glm::vec2(0);
		bot->lookYawDegrees = 0.0f;
		bot->lookPitchDegrees = -6.0f;
		Character* goon = nullptr;
		for (Character* c : world.characters) if (c->team == Team::Gang) goon = c;
		switch (scenarioStep) {
		case 0:
			if (goon && goon->IsPlayingClip() && scenarioTimer > 0.4f) { Capture("goon_taunt"); ++scenarioStep; scenarioTimer = 0.0f; }
			if (scenarioTimer > 3.0f) { log << "no taunt seen\n"; ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 1:
			if (scenarioTimer > 0.6f) { bot->kick = true; ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 2:
			if (scenarioTimer > 0.22f) { Capture("kick"); ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 3:
			if (scenarioTimer > 1.5f) {
				Capture("kicked");
				log << "after kick: goon " << (goon ? "standing" : "down") << "\n";
				p->PlayClip("victory", true);
				bot->lookYawDegrees = 180.0f; //turn the camera round to watch
				++scenarioStep;
				scenarioTimer = 0.0f;
			}
			break;
		case 4:
			bot->lookYawDegrees = 180.0f;
			if (scenarioTimer > 0.6f && scenarioTimer - dt <= 0.6f) Capture("victory_hat_tip");
			if (scenarioTimer > 1.6f && scenarioTimer - dt <= 1.6f) Capture("victory_dance");
			if (scenarioTimer > 2.0f) quitRequested = true;
			break;
		}
	}

	//repro for "flung off the train freezes everything": lose every life off the train, game over, restart, again
	void NoirGame::DriveFalloffScenario(float dt) {
		static int restarts = 0;
		static float worstFrame = 0.0f;
		worstFrame = std::max(worstFrame, dt);
		logTimer -= dt;
		if (logTimer <= 0.0f) {
			logTimer = 1.0f;
			log << std::fixed << std::setprecision(3) << "[" << world.time << "] phase " << static_cast<int>(phase) << " lives " << lives
				<< " worst frame " << worstFrame << " fps " << Time::FPS() << " objects " << scene.ObjectCount() << " ragdolls " << ragdolls.Count()
				<< " player " << (world.player ? "alive" : "dead") << " | ms game " << Time::profile.game << " components " << Time::profile.components
				<< " physics " << Time::profile.physics << " render " << Time::profile.render << " drawn " << renderer->GetStats().objectsDrawn << "\n";
			log.flush();
			worstFrame = 0.0f;
		}
		if (phase == Phase::GameOver) {
			scenarioTimer += dt;
			if (scenarioTimer > 2.5f) {
				log << "[" << world.time << "] GAME OVER reached, restart " << restarts << "\n";
				log.flush();
				Capture("game_over");
				if (++restarts >= 2) quitRequested = true;
				else restartRequested = true;
				scenarioTimer = 0.0f;
			}
			return;
		}
		Character* p = world.player;
		if (!p || !bot) return;
		scenarioTimer += dt;
		bot->move = glm::vec2(0);
		bot->lookYawDegrees = 0.0f;
		if (scenarioStep == 0 && scenarioTimer > 1.0f) {
			//up on the caboose roof
			const CarInfo& caboose = train.cars[0];
			p->Teleport({ 0.0f, RoofY + CharacterHalfHeight + 0.1f, caboose.zBack - 1.5f }, 0.0f);
			scenarioStep = 1;
			scenarioTimer = 0.0f;
			log << "[" << world.time << "] on the roof, life " << lives << "\n";
		}
		else if (scenarioStep == 1 && scenarioTimer > 1.0f) {
			if (lives == 2) {
				scenery.Summon(HazardKind::LowBridge, 20.0f, p->Position().z); //get swatted
				log << "[" << world.time << "] bridge summoned\n";
			}
			else {
				p->Knockback({ 9.0f, 5.0f, 2.0f }, 1.0f); //flung sideways off the train
				log << "[" << world.time << "] flung\n";
			}
			scenarioStep = 2;
			scenarioTimer = 0.0f;
		}
		log.flush();
	}

	//sprite check: shooting a goon (flash, tracer, POW), a wall (sparks), then the engine smoke and wheel sparks
	void NoirGame::DriveFxScenario(float dt) {
		Character* p = world.player;
		if (!p || !bot) return;
		scenarioTimer += dt;
		bot->move = glm::vec2(0);
		bot->aim = true;
		Character* goon = nullptr;
		for (Character* c : world.characters) if (c->team == Team::Gang) goon = c;
		glm::vec3 eye = cameraObject->GetComponent<TransformComponent>()->GetPosition();
		auto lookAt = [&](const glm::vec3& target) {
			glm::vec3 d = glm::normalize(target - eye);
			bot->lookYawDegrees = YawDegrees(d);
			bot->lookPitchDegrees = glm::degrees(std::asin(glm::clamp(d.y, -1.0f, 1.0f)));
		};
		switch (scenarioStep) {
		case 0: //shoot the goon
			if (goon) lookAt(goon->ChestPosition());
			if (scenarioTimer > 1.0f) { bot->fire = true; ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 1:
			if (goon) lookAt(goon->ChestPosition());
			if (scenarioTimer > 0.02f && scenarioTimer - dt <= 0.02f) Capture("shot_flash");
			if (scenarioTimer > 0.09f) { Capture("shot_pow"); ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 2: //a wall: sparks and dust
			bot->lookYawDegrees = -70.0f;
			bot->lookPitchDegrees = -12.0f;
			if (scenarioTimer > 0.6f) { bot->fire = true; ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 3:
			bot->lookYawDegrees = -70.0f;
			bot->lookPitchDegrees = -12.0f;
			if (scenarioTimer > 0.05f) { Capture("wall_sparks"); ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 4: //up on the roof of the pullman, looking at the engine's smoke
			if (scenarioTimer < dt * 1.5f) p->Teleport({ 0.0f, RoofY + CharacterHalfHeight + 0.1f, train.cars[4].zFront + 3.0f }, 0.0f);
			bot->aim = false;
			bot->lookYawDegrees = 0.0f;
			bot->lookPitchDegrees = 4.0f;
			if (scenarioTimer > 2.5f) { Capture("engine_smoke"); ++scenarioStep; scenarioTimer = 0.0f; }
			break;
		case 5: //looking down the side of the train at the wheels
			bot->aim = false;
			bot->lookYawDegrees = 160.0f;
			bot->lookPitchDegrees = -38.0f;
			if (scenarioTimer > 1.2f) { Capture("wheel_sparks"); quitRequested = true; }
			break;
		}
	}

	//freight check: its hoods jump across to our roof, then the detective leaps over and grabs the pickup
	void NoirGame::DriveFreightScenario(float dt) {
		Character* p = world.player;
		if (!p || !bot) return;
		scenarioTimer += dt;
		glm::vec3 position = p->Position();
		bot->move = glm::vec2(0);
		bot->aim = false;
		bot->lookPitchDegrees = -10.0f;
		auto boarding = [this]() -> Character* {
			for (Character* c : world.characters)
				if (auto* b = dynamic_cast<EnemyBrain*>(c->brain.get()); b && b->IsBoarding() && !c->grounded) return c;
			return nullptr;
		};
		logTimer -= dt;
		if (logTimer <= 0.0f) {
			logTimer = 1.0f;
			int onFreight = 0, aboard = 0;
			for (Character* c : world.characters) {
				if (c->team != Team::Gang) continue;
				if (world.OnFreight(c->Position())) ++onFreight; else ++aboard;
			}
			log << std::fixed << std::setprecision(2) << "[" << world.time << "] step " << scenarioStep << " pos (" << position.x << ", " << position.y << ", " << position.z
				<< ") goons on freight " << onFreight << " on our train " << aboard << " freight state " << static_cast<int>(freight.GetState()) << " particles " << effects.ParticleCount() << "\n";
		}
		switch (scenarioStep) {
		case 0: {
			float z = pickupRoot->GetComponent<TransformComponent>()->GetLocalPosition().z + freight.AlongsideZ();
			p->Teleport({ 1.2f, RoofY + CharacterHalfHeight + 0.1f, z }, -90.0f);
			freight.Summon();
			scenarioStep = 1;
			scenarioTimer = 0.0f;
			log << "freight scenario, waiting at z " << z << "\n";
			break;
		}
		case 1:
			bot->lookYawDegrees = -100.0f;
			if (freight.GetState() == FreightTrain::State::Alongside && scenarioTimer > 0.5f) {
				Capture("freight_goons");
				scenarioStep = 2;
				scenarioTimer = 0.0f;
			}
			if (scenarioTimer > 25.0f) { log << "freight never arrived\n"; quitRequested = true; }
			break;
		case 2: //watch them come over
			bot->lookYawDegrees = -100.0f;
			if (Character* leaper = boarding(); leaper && !roofPhase) {
				//turn to watch the leap
				glm::vec3 d = glm::normalize(leaper->Position() - cameraObject->GetComponent<TransformComponent>()->GetPosition());
				bot->lookYawDegrees = YawDegrees(d);
				roofPhase = true;
				Capture("goon_leap");
			}
			if (scenarioTimer > 9.0f) {
				log << "[" << world.time << "] done watching\n";
				scenarioStep = 3;
				scenarioTimer = 0.0f;
			}
			break;
		case 3: //over to the freight
			bot->lookYawDegrees = -90.0f;
			bot->move = (p->grounded || position.x < 4.2f) ? glm::vec2(0, 1) : glm::vec2(0);
			if (world.OnFreight(position) && p->grounded) bot->move = glm::vec2(0);
			if (position.x > 1.2f && p->grounded && !world.OnFreight(position)) bot->jump = true;
			if (world.OnFreight(position) && p->grounded && scenarioTimer > 0.5f) { scenarioStep = 4; scenarioTimer = 0.0f; }
			if (scenarioTimer > 6.0f) { log << "leap TIMEOUT\n"; scenarioStep = 4; scenarioTimer = 0.0f; }
			break;
		case 4: { //walk to the pickup
			glm::vec3 at = pickupRoot->GetComponent<TransformComponent>()->GetPosition();
			glm::vec3 to = at - position;
			to.y = 0.0f;
			if (glm::length(to) > 0.2f) {
				to = glm::normalize(to);
				bot->lookYawDegrees = YawDegrees(to);
				bot->move = glm::vec2(0, 1);
			}
			if (!pickupActive || scenarioTimer > 6.0f) {
				Capture("after_pickup");
				log << "[" << world.time << "] pickup " << (pickupActive ? "NOT taken" : "taken") << ", lives " << lives << "\n";
				scenarioStep = 5;
				scenarioTimer = 0.0f;
			}
			break;
		}
		default:
			if (scenarioTimer > 1.0f) quitRequested = true;
			break;
		}
	}

	void NoirGame::PostFrame() {
		WatchdogHeartbeat(); //a frame got through
		if (!screenshotPending) return;
		screenshotPending = false;
		std::ostringstream path;
		path << "captures/noir_" << std::setw(2) << std::setfill('0') << shotIndex++ << "_" << screenshotName << ".png";
		bool ok = renderer->SaveScreenshot(path.str());
		if (log.is_open()) log << "[" << world.time << "] screenshot " << path.str() << (ok ? "" : " FAILED") << "\n";
	}
}
