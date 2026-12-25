#pragma once

#include "gl_core.h"
#include <string>

#include "Window.h"
#include "Input.h"
#include "Time_.h"
#include "Render/DebugRender.h"
#include "Render/UIRenderer.h"
#include "Core/Scene.h"
#include "SceneSerializer.h"

class Game {
private:
	
public:
	SceneSerializer serializer;
	Scene scene;

	//set by the Application before Start
	Renderer* renderer = nullptr;
	int screenWidth = 0;
	int screenHeight = 0;

	//the game asks the Application to rebuild it (next frame) or to close the window
	bool restartRequested = false;
	bool quitRequested = false;

	virtual void Start(float width, float height) {};
	virtual void Update(float dt) {};
	//2D overlay, drawn after the scene and post processing
	virtual void DrawHUD(UIRenderer& ui) {};
	//the finished frame is on screen (before swapping): e.g. for screenshots
	virtual void PostFrame() {};
	virtual void Shutdown() {};
};

class Application {
public:
	Application(int width, int height, std::string applciationName, bool fullscreen = true);
	void Run(Game& game);

private:
	void startGame(Game& game);
	void shutdown();

	std::string name;
	int width = 1280;
	int height = 720;
	bool fullscreen = true;

	Window window;
	Renderer renderer;
	DebugRenderer debugRenderer;
	UIRenderer uiRenderer;

	float deltaTime = 0.0f;
	float lastFrame = 0.0f;
};
