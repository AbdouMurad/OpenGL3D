#include "Engine.h"

Application::Application(int w, int h, std::string n, bool fs)
	:	width(w), height(h), name(n), fullscreen(fs) {}

void Application::Run(Game& game) {
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	window.Init(width, height, name, fullscreen);
	//fullscreen uses the monitor's resolution, not the requested one
	width = window.GetWindowWidth();
	height = window.GetWindowHeight();

	gladLoadGL();
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_FRAMEBUFFER_SRGB);

	//Face Culling
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);

	//turns off vsync -> only use to test fps
	glfwSwapInterval(0);

	std::cout << glGetString(GL_VERSION) << std::endl;

	glViewport(0, 0, width, height);

	renderer.init();
	debugRenderer.init();
	uiRenderer.init();
	Collision::init();
	Input::Init(window.GetHandler());
	Input::SetCursorLocked(true);

	startGame(game);
	while (!window.ShouldClose()) {
		Time::Update();
		float dt = Time::DeltaTime();	
		if (dt > 0.1f) dt = 0.1f;	
		
		Input::Update();
		window.PollEvents();	
		if (Input::GetKeyDown(GLFW_KEY_Z)) debugRenderer.ToggleDebug();
		if (Input::GetKeyDown(GLFW_KEY_X)) renderer.ToggleShadowDebug();
		if (Input::GetKeyDown(GLFW_KEY_ESCAPE) || game.quitRequested) glfwSetWindowShouldClose(window.GetHandler(), GLFW_TRUE);
		if (game.restartRequested || ((Input::GetKey(GLFW_KEY_LEFT_CONTROL) || Input::GetKey(GLFW_KEY_RIGHT_CONTROL)) && Input::GetKeyDown(GLFW_KEY_R))) {
			startGame(game);
			continue;
		}

		//scene goes into the renderer's offscreen target, EndFrame post processes it onto the window
		renderer.BeginFrame(width, height);

		double t0 = glfwGetTime();
		game.Update(dt);
		double t1 = glfwGetTime();
		game.scene.Update(dt);
		double t2 = glfwGetTime();
		game.scene.Render(renderer);
		double t3 = glfwGetTime();
		Time::profile.game = static_cast<float>((t1 - t0) * 1000.0);
		Time::profile.components = static_cast<float>((t2 - t1) * 1000.0) - Time::profile.physics;
		Time::profile.render = static_cast<float>((t3 - t2) * 1000.0);
		if (debugRenderer.IsDebug()) {
			game.scene.DebugRender(debugRenderer);
		}
		renderer.EndFrame();

		uiRenderer.Begin(width, height);
		game.DrawHUD(uiRenderer);
		uiRenderer.End();
		game.PostFrame();

		glfwSwapBuffers(window.GetHandler());
	}
	
	game.Shutdown();
	shutdown();
}

//(Re)builds the game's scene. Safe to call again at runtime to reset the game.
void Application::startGame(Game& game) {
	game.restartRequested = false;
	game.renderer = &renderer;
	game.screenWidth = width;
	game.screenHeight = height;
	renderer.settings = RenderSettings(); //a restart starts from the default look, the game sets its own
	game.scene.Clear();
	game.Start(width, height);
	game.scene.Start();
}

void Application::shutdown() {
	window.Shutdown();
} 
