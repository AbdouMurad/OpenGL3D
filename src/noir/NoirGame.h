#pragma once

#include "World.h"
#include "Train.h"
#include "Character.h"
#include "Effects.h"
#include "Ragdoll.h"
#include "Scenery.h"
#include "Brains.h"
#include "Freight.h"
#include <fstream>
#include <string>

namespace noir {

	struct NoirOptions {
		bool autotest = false;	 //plays itself, saves screenshots to captures/, then quits
		bool god = false;		 //player can't be hurt by bullets
		std::string scenario;	 //autotest script: "" = clear the whole train, "roof" = ladders, hazards, the freight
	};

	//MIDNIGHT EXPRESS: a detective fights his way from the caboose to the engine of a night train
	class NoirGame : public Game {
	public:
		explicit NoirGame(NoirOptions options) : options(options) {}

		void Start(float width, float height) override;
		void Update(float dt) override;
		void DrawHUD(UIRenderer& ui) override;
		void PostFrame() override;

	private:
		enum class Phase { Playing, Dead, Won, GameOver };

		NoirOptions options;
		NoirWorld world;
		TrainLayout train;
		Effects effects;
		Ragdolls ragdolls;
		Scenery scenery;
		FreightTrain freight;
		DirectionalLightComponent* moonLight = nullptr;
		float tunnelDark = 0.0f; //0..1 how far into the tunnel's gloom the camera is

		GameObject* cameraObject = nullptr;
		ThirdPersonCamera* camera = nullptr;
		glm::vec3 moonDirection = glm::vec3(0);

		Phase phase = Phase::Playing;
		float phaseTimer = 0.0f;
		float playTime = 0.0f;
		int lives = 3;
		int kills = 0;
		int enemiesTotal = 0;
		int shotsFired = 0;
		int headshots = 0;
		glm::vec3 checkpoint = glm::vec3(0);
		int lastCar = 0;

		//HUD state
		float hurtFlash = 0.0f;
		float hitMarker = 0.0f;
		float killMarker = 0.0f;
		std::string banner;
		float bannerTimer = 0.0f;
		float rainAmount = 0.0f;
		float smokeTimer = 0.0f;
		float wheelSparkTimer = 1.0f;
		int lastAmmo = 6;

		Character* SpawnPlayer(const glm::vec3& position, float yawDegrees);
		Character* SpawnEnemy(const SpawnPoint& spawn, int index);
		void AnimateLamps(float dt);
		void UpdateFreightCrew();
		enum class PickupKind { Medkit, SpareHat };
		PickupKind pickupKind = PickupKind::Medkit;
		bool pickupActive = false;
		GameObject* pickupRoot = nullptr;
		GameObject* medkitObject = nullptr;
		GameObject* hatObject = nullptr;
		PointLightComponent* pickupLight = nullptr;
		void BuildPickups();
		void ShowPickup(bool show);
		void UpdatePickup();
		void KnockLamp(GameObject& lamp, const glm::vec3& direction);
		float swayJolt = 0.0f;
		float joltTimer = 4.0f;
		float joltSign = 1.0f;
		void UpdateLook(float dt);
		void Banner(const std::string& text, float seconds) { banner = text; bannerTimer = seconds; }
		int AliveEnemies() const;
		int EnemiesInCar(int car) const;

		//---autotest---
		ScriptedBrain* bot = nullptr;
		float botFireTimer = 0.0f;
		int shotIndex = 0;
		float nextShotTime = 0.0f;
		bool screenshotPending = false;
		std::string screenshotName;
		std::ofstream log;
		float logTimer = 0.0f;
		bool bridgeSummoned = false;
		bool roofPhase = false;
		void DriveBot(float dt);
		void DriveRoofScenario(float dt);
		void DriveAnimScenario(float dt);
		void DriveFxScenario(float dt);
		void DriveFreightScenario(float dt);
		void DriveFalloffScenario(float dt);
		int scenarioStep = 0;
		float scenarioTimer = 0.0f;
		int freightVisits = 0;
		void Capture(const std::string& name) { screenshotPending = true; screenshotName = name; }
	};
}
