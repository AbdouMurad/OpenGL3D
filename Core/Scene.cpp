#include "Scene.h"
#include "Render/DebugRender.h"
#include "Core/Time_.h"
#include <cmath>
#include <algorithm>

GameObject& Scene::CreateObject() {
	std::unique_ptr<GameObject> object = std::make_unique<GameObject>();
	GameObject* ptr = object.get();
	ptr->AddComponent<TransformComponent>();
	ptr->SetID(nextID++);
	objects.push_back(std::move(object));
	dirtyScene = true;
	return *ptr;
}
GameObject& Scene::CreateObject(ObjectHandle i) {
	std::unique_ptr<GameObject> object = std::make_unique<GameObject>();
	GameObject* ptr = object.get();
	ptr->SetID(i);
	nextID = i + 1;
	ptr->AddComponent<TransformComponent>();
	objects.push_back(std::move(object));
	dirtyScene = true;
	return *ptr;
}
GameObject& Scene::GetObject(ObjectHandle id) {
	for (std::unique_ptr<GameObject>& ptr : objects) {
		if (ptr->GetID() == id) return *ptr.get();
	}
	throw std::out_of_range("Game Object ID not found");
}

void Scene::SetMainCamera(GameObject& camera) {
	mainCamera = &camera;
}

CameraComponent* Scene::GetMainCamera() {
	return mainCamera->GetComponent<CameraComponent>();
}

void Scene::Start() {
	physics.colliders.clear();
	physics.bodies.clear();
	for (std::unique_ptr<GameObject>& object : objects) {
		for (RigidBodyComponent* rb : object->GetComponents<RigidBodyComponent>()) {
			physics.bodies.push_back(rb);
		}
		for (ColliderComponent* c : object->GetComponents<ColliderComponent>()) {
			physics.colliders.push_back(c);
		}
	}
	dirtyScene = false;
}
//Removes everything so the scene can be rebuilt from scratch (physics first, it holds pointers into the objects)
void Scene::Clear() {
	pendingDestroy.clear();
	physics.Clear();
	eventBus.Clear();
	objects.clear();
	mainCamera = nullptr;
	nextID = 1;
	dirtyScene = false;
	physicsAccumulator = 0.0f;
}
void Scene::Update(float dt) {
	if (dirtyScene) Start();
	//by index, size fixed up front: components may create objects while this runs (they start updating next frame)
	for (size_t i = 0, count = objects.size(); i < count; ++i) {
		objects[i]->Update(dt);
	}
	FlushDestroyed();
	if (dirtyScene) Start(); //objects created or destroyed above join/leave physics before it steps

	//fixed timestep: physics always advances in exact 1/120 s steps, whatever the frame rate
	//-> damping, sleeping and position correction behave the same at 60 fps and 1000 fps
	//frame time left over (less than a step) carries over to the next frame
	constexpr float physicsStep = 1.0f / 120.0f;
	//cap -> a slow frame can't request more steps, which would make the next frame slower (spiral)
	constexpr int maxStepsPerFrame = 4;

	physicsAccumulator += dt;
	int steps = 0;
	double physicsStart = glfwGetTime();
	while (physicsAccumulator >= physicsStep && steps < maxStepsPerFrame) {
		physics.Step(physicsStep);
		physicsAccumulator -= physicsStep;
		++steps;
	}
	Time::profile.physics = static_cast<float>((glfwGetTime() - physicsStart) * 1000.0);
	//still behind after the cap -> drop the backlog, physics runs slower than real time instead of catching up
	if (physicsAccumulator >= physicsStep) physicsAccumulator = 0.0f;
}

void Scene::DestroyObject(GameObject& object) {
	pendingDestroy.insert(&object);
}

void Scene::AddBallJoint(RigidBodyComponent* a, RigidBodyComponent* b, const glm::vec3& worldAnchor, const glm::vec3& worldAxis, float coneAngleDegrees) {
	physics.AddBallJoint(a, b, worldAnchor, worldAxis, coneAngleDegrees);
}

void Scene::FlushDestroyed() {
	if (pendingDestroy.empty()) return;
	//children go too: their transforms point at the parent's. repeat until no new child turns up (any depth)
	bool grew = true;
	while (grew) {
		grew = false;
		for (const std::unique_ptr<GameObject>& object : objects) {
			if (pendingDestroy.contains(object.get())) continue;
			TransformComponent* parent = object->GetComponent<TransformComponent>()->parent;
			if (parent && pendingDestroy.contains(parent->getOwner())) {
				pendingDestroy.insert(object.get());
				grew = true;
			}
		}
	}
	if (mainCamera && pendingDestroy.contains(mainCamera)) mainCamera = nullptr;
	physics.Forget(pendingDestroy);
	std::erase_if(objects, [this](const std::unique_ptr<GameObject>& object) { return pendingDestroy.contains(object.get()); });
	pendingDestroy.clear();
	dirtyScene = true; //physics lists rebuilt before the next use
}

bool Scene::Raycast(const glm::vec3& origin, const glm::vec3& direction, RaycastHit& hit, const RaycastOptions& options) {
	if (dirtyScene) Start(); //objects added this frame aren't in the physics lists until the next Start()
	return physics.Raycast(origin, direction, hit, options);
}

void Scene::DebugRender(DebugRenderer& renderer) {
	if (!mainCamera) return;
	for (const auto& obj : objects) {
		ColliderComponent* collider = obj.get()->GetComponent<ColliderComponent>();
		if (collider) {
			if (collider->shape.get()->GetType() == SHAPE::Box) {
				glm::mat4 mat = collider->GetMatrix();
				Box* shape = static_cast<Box*>(collider->shape.get());
				glm::vec3 axes[3] = {
					glm::normalize(mat[0]),
					glm::normalize(mat[1]),
					glm::normalize(mat[2])
				};
				renderer.DrawBox(mat[3], axes, shape->GetHalfExtent());
			}
			if (collider->shape.get()->GetType() == SHAPE::Sphere) {
				glm::mat4 mat = collider->GetMatrix();
				renderer.DrawSphere(mat[3], static_cast<Sphere*>(collider->shape.get())->GetRadius());
			}
		}
	}
	//physics.DebugRender(renderer);
	renderer.Render(GetMainCamera()->cameraMatrix);
}

void Scene::Render(Renderer& renderer) {
	
	if (!mainCamera) return; //nothing to look through (e.g. the camera was destroyed)
	RenderFrame frame;
	GetMainCamera()->UpdateMatrix();
	frame.cameraMatrix = GetMainCamera()->cameraMatrix;
	frame.cameraPosition = GetMainCamera()->GetPosition();
	{
		glm::quat q = mainCamera->GetComponent<TransformComponent>()->GetQuat();
		frame.cameraRight = q * glm::vec3(1, 0, 0);
		frame.cameraUp = q * glm::vec3(0, 1, 0);
	}
	frame.nearPlane = GetMainCamera()->nearPlane;
	frame.farPlane = GetMainCamera()->farPlane;
	for (std::unique_ptr<GameObject>& object : objects) {
		auto* light = object.get()->GetComponent<PointLightComponent>();
		auto* directionalLight = object.get()->GetComponent<DirectionalLightComponent>();
		auto* transform = object.get()->GetComponent<TransformComponent>();
		auto* mesh = object.get()->GetComponent<MeshRenderer>();
		if (!transform) continue;
		//a switched off light (intensity 0) would still take one of the 16 slots
		if (light && light->intensity > 0.0f && light->range > 0.0f)
			frame.lights.push_back({
				transform->GetPosition(),
				light->color, //write getters and setters
				light->intensity,
				light->range,
				light->reveal
			});
		if (directionalLight)
			frame.directionalLights.push_back({
				glm::normalize(transform->GetQuat() * glm::vec3(0, 0, -1)), //world forward, same convention as the camera
				directionalLight->color,
				directionalLight->intensity
			});
		if (mesh && mesh->visible) {
			frame.renderObjects.push_back({
				transform->GetMatrix(),
				mesh->modelID,
				mesh->emissiveBoost,
				mesh->castShadows
			});
		}
	}
	renderer.Render(frame);
}