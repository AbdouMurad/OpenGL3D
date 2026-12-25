#pragma once

#include "Core/gl_core.h"
#include <iostream>
class Time {
public:
	static void Update();
	static float DeltaTime();

	static float FPS();
	static float FrameTimeMS();
	static float TotalTime();

	//where the last frame went, milliseconds (filled by the engine loop and the scene)
	struct FrameProfile { float game = 0, components = 0, physics = 0, render = 0, hud = 0; };
	static FrameProfile profile;

private:
	static float dt;
	static float lastFrame;

	static float fps;
	static float frameTimeMs;

	static float fpsTimer;
	static int frameCount;
};