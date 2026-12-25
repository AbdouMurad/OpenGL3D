#include "Window.h"

bool Window::Init(int w, int h, std::string windowName, bool fullscreen) {
	GLFWmonitor* monitor = glfwGetPrimaryMonitor();
	const GLFWvidmode* mode = glfwGetVideoMode(monitor);

	if (fullscreen) {
		//borderless window over the whole screen, not exclusive fullscreen: if the game ever hangs,
		//Alt+Tab / Ctrl+Alt+Del can still get on top of it instead of the whole PC looking frozen
		glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
		glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);
		handler = glfwCreateWindow(mode->width, mode->height, windowName.c_str(), NULL, NULL);
		if (handler) glfwSetWindowPos(handler, 0, 0);
		height = mode->height;
		width = mode->width;
	}
	else {
		handler = glfwCreateWindow(w, h, windowName.c_str(), NULL, NULL);
		width = w;
		height = h;
	}
	if (handler == NULL) {
		std::cout << "Failed to creatWe GLFW window" << std::endl;
		glfwTerminate();
		return false;
	}
	glfwMakeContextCurrent(handler);

	return true;
}
void Window::SwapBuffers() {
	glfwSwapBuffers(handler);
}
bool Window::ShouldClose() {
	return glfwWindowShouldClose(handler);
}
void Window::PollEvents() {
	glfwPollEvents();
}
void Window::Shutdown() {
	glfwDestroyWindow(handler);
	glfwTerminate();
}