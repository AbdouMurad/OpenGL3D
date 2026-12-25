#pragma once

#include "Core/Engine.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

//Ember: roll a dying ember to the flag before its flame runs out
//A/D or arrows = move, Space/W/up = jump (hold = higher), R = start over
//
//everything is placed in sidescroller.json. objects are found by name:
//  player, camera, coin, spikes, roller, checkpoint, goal, moonlight
//  checkpoint_lit, goal_lit = burning versions of the lanterns, shown once reached (same order as the checkpoints)
//any object can also have "Motion": { "offset", "period", "phase" } to swing back and forth around its position
class SideScroller : public Game {
	//movement
	static constexpr float moveSpeed = 3.5f;
	static constexpr float groundAcceleration = 25.0f;
	static constexpr float airAcceleration = 14.0f;
	static constexpr float jumpSpeed = 4.8f;	//~1.2 m high
	static constexpr float coyoteTime = 0.1f;	//can still jump this long after rolling off an edge
	static constexpr float jumpBuffer = 0.12f;	//a press this long before landing still counts
	static constexpr float radius = 0.175f;		//same as the collider in the level file

	//flame
	static constexpr float flameDuration = 14.0f; //seconds from full to out
	static constexpr float coinFlame = 0.25f;	  //what a coin gives back (1 = full)

	static constexpr float fallHeight = -3.0f;	//below this = fell off the level

	struct Coin {
		GameObject* object;
		glm::vec3 home;
		bool collected = false;
	};
	struct Moonlight {
		PointLightComponent* light;
		glm::vec3 color;
		float intensity;
	};

	struct Mover {
		TransformComponent* transform;
		RigidBodyComponent* body; //null for hazards, they're only triggers
		glm::vec3 home;
		glm::vec3 offset; //how far it swings to each side
		float period;	  //seconds for a full swing
		float phase;	  //0..1, where in the swing it starts
		bool rolls;
	};
	//swapped in for the unlit lantern when it's reached
	struct Lantern {
		TransformComponent* transform;
		glm::vec3 home;
	};

	GameObject* player = nullptr;
	GameObject* camera = nullptr;
	TransformComponent* transform = nullptr;
	RigidBodyComponent* body = nullptr;
	PointLightComponent* flameLight = nullptr;

	std::vector<Coin> coins;
	std::vector<Moonlight> moonlights;
	std::vector<GameObject*> checkpoints;
	std::vector<Lantern> litCheckpoints;
	std::vector<Lantern> litGoal;
	std::vector<Mover> movers;

	glm::vec3 startPosition = glm::vec3(0.0f);
	glm::vec3 respawnPosition = glm::vec3(0.0f);

	float time = 0.0f;
	float flame = 1.0f; //1 = full, 0 = out
	float coyoteTimer = 0.0f;
	float bufferTimer = 0.0f;
	bool jumping = false; //rising from a jump -> letting go early cuts it short
	bool died = false;	  //set by a trigger, handled in the next Update
	bool won = false;
	float winTime = 0.0f;
	int deaths = 0;

public:
	void Start(float width, float height) override {
		serializer.Load("assets/level/sidescroller.json", scene);

		camera = scene.FindObjects("camera").at(0);
		camera->AddComponent<CameraComponent>(width, height);
		scene.SetMainCamera(*camera);

		player = scene.FindObjects("player").at(0);
		transform = player->GetComponent<TransformComponent>();
		body = player->GetComponent<RigidBodyComponent>();
		flameLight = player->GetComponent<PointLightComponent>();
		body->SetFriction(0.0f); //movement is set directly. with friction the ball would climb walls it's pushed into
		startPosition = transform->GetPosition();

		coins.clear();
		for (GameObject* object : scene.FindObjects("coin")) {
			coins.push_back({ object, object->GetComponent<TransformComponent>()->GetPosition() });
		}
		moonlights.clear();
		for (GameObject* object : scene.FindObjects("moonlight")) {
			PointLightComponent* light = object->GetComponent<PointLightComponent>();
			moonlights.push_back({ light, light->color, light->intensity });
		}
		checkpoints = scene.FindObjects("checkpoint");
		litCheckpoints = FindLanterns("checkpoint_lit");
		litGoal = FindLanterns("goal_lit");
		LoadMovers("assets/level/sidescroller.json");

		//Application clears the event bus before every Start, so this never subscribes twice
		scene.eventBus.Subscribe(this, &SideScroller::OnTriggerEnter);

		NewRun();
		UpdateCamera(1000.0f); //jump straight to the player instead of gliding in
	}

	void Update(float dt) override {
		time += dt;
		if (Input::GetKeyDown(GLFW_KEY_R)) NewRun();

		if (!won) {
			flame = std::max(flame - dt / flameDuration, 0.0f);
			if (died || flame <= 0.0f || transform->GetPosition().y < fallHeight) {
				++deaths;
				Respawn();
			}
		}
		else winTime += dt;

		UpdateMovers();
		Move(dt);
		UpdateCoins(dt);
		UpdateLights(dt);
		UpdateCamera(dt);
	}

private:
	//only records what happened. events arrive in the middle of a physics step, so nothing is moved here
	void OnTriggerEnter(const TriggerEnterEvent& e) {
		if (won || !e.other || e.other->getOwner() != player) return;
		GameObject* object = e.trigger->getOwner();
		const std::string& name = object->GetName();

		if (name == "spikes" || name == "roller") died = true;
		else if (name == "coin") {
			for (Coin& coin : coins) {
				if (coin.object != object || coin.collected) continue;
				coin.collected = true;
				flame = std::min(flame + coinFlame, 1.0f);
			}
		}
		else if (name == "checkpoint") {
			glm::vec3 position = object->GetComponent<TransformComponent>()->GetPosition();
			if (position.x > respawnPosition.x) respawnPosition = glm::vec3(position.x, position.y + 0.5f, 0.0f);
			flame = 1.0f;
		}
		else if (name == "goal") {
			won = true;
			std::cout << "You relit the forest! coins " << CollectedCoins() << "/" << coins.size() << ", deaths " << deaths << " (R to play again)\n";
		}
	}

	std::vector<Lantern> FindLanterns(const std::string& name) {
		std::vector<Lantern> lanterns;
		for (GameObject* object : scene.FindObjects(name)) {
			TransformComponent* lantern = object->GetComponent<TransformComponent>();
			lanterns.push_back({ lantern, lantern->GetPosition() });
		}
		return lanterns;
	}

	//"Motion" only means something to this game, so it's read here instead of in the engine's loader
	void LoadMovers(const std::string& path) {
		movers.clear();
		std::ifstream file(path);
		json level = json::parse(file);
		for (const json& objectData : level["objects"]) {
			if (!objectData.contains("Motion")) continue;
			const json& motion = objectData["Motion"];
			GameObject& object = scene.GetObject(objectData["id"]);
			TransformComponent* moverTransform = object.GetComponent<TransformComponent>();
			glm::vec3 offset(motion["offset"][0], motion["offset"][1], motion["offset"][2]);
			movers.push_back({ moverTransform, object.GetComponent<RigidBodyComponent>(), moverTransform->GetPosition(), offset, motion["period"], motion["phase"], object.GetName() == "roller" });
		}
	}

	void UpdateMovers() {
		for (Mover& mover : movers) {
			float speed = glm::two_pi<float>() / mover.period;
			float angle = time * speed + mover.phase * glm::two_pi<float>();
			mover.transform->SetPosition(mover.home + mover.offset * std::sin(angle));
			//static bodies aren't moved by the physics, but the solver uses their velocity -> a rising platform pushes the player up
			if (mover.body) mover.body->SetVelocity(mover.offset * (std::cos(angle) * speed));
			if (mover.rolls) mover.transform->SetRotation(glm::vec3(0.0f, 0.0f, glm::degrees(-mover.offset.x * std::sin(angle) / 0.36f)));
		}
	}

	void NewRun() {
		for (Coin& coin : coins) coin.collected = false;
		respawnPosition = startPosition;
		deaths = 0;
		won = false;
		winTime = 0.0f;
		Respawn();
	}

	void Respawn() {
		transform->SetPosition(respawnPosition);
		body->SetVelocity(glm::vec3(0.0f));
		body->SetAngularVelocity(glm::vec3(0.0f));
		flame = 1.0f;
		coyoteTimer = 0.0f;
		bufferTimer = 0.0f;
		jumping = false;
		died = false;
	}

	//rays down from the middle and both sides, so standing on the edge of a platform counts
	//groundVelocity = how fast the thing below is moving
	bool IsGrounded(glm::vec3& groundVelocity) {
		RaycastOptions options;
		options.ignore = player;
		options.maxDistance = radius + 0.05f;
		for (float offset : { 0.0f, -0.6f * radius, 0.6f * radius }) {
			RaycastHit hit;
			if (scene.Raycast(transform->GetPosition() + glm::vec3(offset, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), hit, options)) {
				RigidBodyComponent* ground = hit.collider->getOwner()->GetComponent<RigidBodyComponent>();
				if (ground) groundVelocity = ground->GetVelocity();
				return true;
			}
		}
		return false;
	}

	void Move(float dt) {
		glm::vec3 velocity = body->GetVelocity();
		if (velocity.y <= 0.0f) jumping = false;
		glm::vec3 groundVelocity(0.0f);
		bool grounded = !jumping && IsGrounded(groundVelocity);

		float direction = 0.0f;
		bool jumpPressed = false;
		bool jumpHeld = false;
		if (!won) {
			if (Input::GetKey(GLFW_KEY_D) || Input::GetKey(GLFW_KEY_RIGHT)) direction += 1.0f;
			if (Input::GetKey(GLFW_KEY_A) || Input::GetKey(GLFW_KEY_LEFT)) direction -= 1.0f;
			for (int key : { GLFW_KEY_SPACE, GLFW_KEY_W, GLFW_KEY_UP }) {
				jumpPressed |= Input::GetKeyDown(key);
				jumpHeld |= Input::GetKey(key);
			}
		}

		float maxChange = (grounded ? groundAcceleration : airAcceleration) * dt;
		velocity.x += glm::clamp(groundVelocity.x + direction * moveSpeed - velocity.x, -maxChange, maxChange);

		coyoteTimer = grounded ? coyoteTime : coyoteTimer - dt;
		bufferTimer = jumpPressed ? jumpBuffer : bufferTimer - dt;
		if (coyoteTimer > 0.0f && bufferTimer > 0.0f) {
			velocity.y = jumpSpeed;
			jumping = true;
			coyoteTimer = 0.0f;
			bufferTimer = 0.0f;
		}
		else if (jumping && !jumpHeld) {
			velocity.y *= 0.5f; //let go early -> short hop
			jumping = false;
		}

		//stay on the path, and spin to match the speed (there's no friction to do it)
		velocity.z = 0.0f;
		glm::vec3 position = transform->GetPosition();
		position.z = 0.0f;
		transform->SetPosition(position);
		body->SetVelocity(velocity);
		body->SetAngularVelocity(glm::vec3(0.0f, 0.0f, -velocity.x / radius));
	}

	//waiting coins spin in place, collected ones circle the player -> shows the count without any text
	void UpdateCoins(float dt) {
		float follow = 1.0f - std::exp(-10.0f * dt);
		int count = CollectedCoins();
		int index = 0;
		for (Coin& coin : coins) {
			TransformComponent* coinTransform = coin.object->GetComponent<TransformComponent>();
			coinTransform->SetRotation(glm::vec3(0.0f, time * 120.0f, 0.0f));
			if (!coin.collected) {
				coinTransform->SetSize(glm::vec3(1.0f));
				coinTransform->SetPosition(coin.home + glm::vec3(0.0f, 0.05f * std::sin(time * 3.0f + coin.home.x), 0.0f));
				continue;
			}
			float angle = time * 2.5f + glm::two_pi<float>() * index++ / count;
			glm::vec3 target = transform->GetPosition() + glm::vec3(std::cos(angle) * 0.45f, 0.05f, std::sin(angle) * 0.45f);
			coinTransform->SetSize(glm::vec3(0.35f));
			coinTransform->SetPosition(glm::mix(coinTransform->GetPosition(), target, follow));
		}
	}

	void UpdateLights(float dt) {
		//dying flame = smaller, dimmer light, with a little flicker
		float flicker = 1.0f + 0.06f * std::sin(time * 17.0f) + 0.04f * std::sin(time * 29.0f);
		float strength = won ? 1.0f + std::min(winTime, 2.0f) : flame;
		flameLight->range = 2.5f + 4.5f * strength;
		flameLight->intensity = (0.6f + 2.4f * strength) * flicker;

		//reached checkpoints light up. the burning lantern waits far below the level until then
		for (size_t i = 0; i < checkpoints.size(); ++i) {
			GameObject* checkpoint = checkpoints[i];
			bool reached = checkpoint->GetComponent<TransformComponent>()->GetPosition().x <= respawnPosition.x + 0.01f;
			PointLightComponent* light = checkpoint->GetComponent<PointLightComponent>();
			light->intensity = glm::mix(light->intensity, reached ? 2.0f : 0.0f, 1.0f - std::exp(-5.0f * dt));
			if (i < litCheckpoints.size()) ShowLantern(litCheckpoints[i], reached);
		}
		for (Lantern& lantern : litGoal) ShowLantern(lantern, won);

		//winning turns the cold moonlight into a warm sunrise
		float sunrise = glm::smoothstep(0.0f, 2.5f, winTime);
		for (Moonlight& moon : moonlights) {
			moon.light->color = glm::mix(moon.color, glm::vec3(1.0f, 0.75f, 0.45f), sunrise);
			moon.light->intensity = glm::mix(moon.intensity, 2.0f, sunrise);
		}
	}

	void ShowLantern(Lantern& lantern, bool lit) {
		lantern.transform->SetPosition(lit ? lantern.home : lantern.home - glm::vec3(0.0f, 100.0f, 0.0f));
	}

	//glides after the player, a bit ahead of it. the camera isn't a child of the player because that would make it roll too
	void UpdateCamera(float dt) {
		glm::vec3 position = transform->GetPosition();
		glm::vec3 target(position.x + 1.0f, 1.5f + 0.5f * std::max(position.y, 0.0f), won ? 9.5f : 7.0f);
		TransformComponent* cameraTransform = camera->GetComponent<TransformComponent>();
		cameraTransform->SetPosition(glm::mix(cameraTransform->GetPosition(), target, 1.0f - std::exp(-4.0f * dt)));
	}

	int CollectedCoins() const {
		return static_cast<int>(std::count_if(coins.begin(), coins.end(), [](const Coin& coin) { return coin.collected; }));
	}
};
