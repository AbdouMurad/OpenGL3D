#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "Core/ShaderManager.h"
#include "GPU/ShadowMap.h"
#include "Particles.h"

struct RenderLight {
	glm::vec3 position; //switch to mat4
	glm::vec3 color;
	float intensity;
	float range;
	float reveal = 0.0f; //how much true colour it brings back when the world is desaturated (0..1)
};

struct RenderDirectionalLight {
	glm::vec3 direction; //world space, normalized, the way the light travels
	glm::vec3 color;
	float intensity;
};

struct RenderObject {
	glm::mat4 transform;
	ModelHandle modelID;
	glm::vec3 emissiveBoost = glm::vec3(0.0f);
	bool castShadows = true;
};

struct RenderFrame {
	std::vector<RenderObject> renderObjects;
	std::vector<RenderLight> lights;
	std::vector<RenderDirectionalLight> directionalLights;
	glm::mat4 cameraMatrix = glm::mat4(1.0f);
	glm::vec3 cameraPosition = glm::vec3(0.0f);
	glm::vec3 cameraRight = glm::vec3(1, 0, 0); //for camera facing sprites
	glm::vec3 cameraUp = glm::vec3(0, 1, 0);
	float nearPlane = 0.1f;
	float farPlane = 100.0f;
};

struct RenderStats {
	int objectsDrawn = 0;
	int objectsCulled = 0; //outside the camera frustum
	int objectsInShadowPass = 0; //drawn into the shadow map (inside the light's box)
};

//look of the whole frame. the defaults leave a scene looking the way it always did
struct RenderSettings {
	glm::vec3 clearColor = glm::vec3(0.0f);
	glm::vec3 ambient = glm::vec3(0.03f);
	glm::vec3 fogColor = glm::vec3(0.0f);
	float fogDensity = 0.0f;	 //0 = no fog
	float desaturate = 0.0f;	 //1 = gray world, colour only near lights with reveal > 0
	float toon = 0.0f;			 //1 = lighting snaps into hard cartoon bands
	//post process
	float outline = 0.0f;		 //ink lines where depth / normals jump (needs a shader writing normals, e.g. noir.frag)
	glm::vec3 outlineColor = glm::vec3(0.0f);
	float grain = 0.0f;			 //film grain strength
	float vignette = 0.0f;		 //dark corners
	float rain = 0.0f;			 //screen space rain streaks
	float contrast = 1.0f;		 //S-curve around mid gray
	float exposure = 1.0f;
	float tonemap = 0.0f;		 //1 = soft roll off of bright values instead of clipping
	glm::vec4 screenTint = glm::vec4(0.0f); //rgb + amount, e.g. red when hurt
	float fade = 0.0f;			 //0..1 to black
	float time = 0.0f;			 //seconds, animates grain/rain
};

class Renderer {
public:

	bool init();
	//binds the offscreen scene target (resized to the window) and clears it. everything until EndFrame draws into it
	void BeginFrame(int width, int height);
	void Render(RenderFrame& frame);
	//post process the scene target onto the window
	void EndFrame();

	const RenderStats& GetStats() const { return stats; } //last frame

	//shows the shadow map in the bottom right corner (dark = close to the light)
	void ToggleShadowDebug() { showShadowMap = !showShadowMap; }

	//window contents as a png (call after EndFrame and any UI, before swapping)
	bool SaveScreenshot(const std::string& path);

	//area the sun's shadows cover: a box around shadowCenter reaching shadowRadius in every direction
	//anything outside gets no shadows. bigger = more area but blurrier shadows (same number of texels)
	glm::vec3 shadowCenter = glm::vec3(0.0f);
	float shadowRadius = 20.0f;

	RenderSettings settings;

	//sprites submitted for this frame are drawn after the solid geometry, then cleared
	ParticleRenderer& Particles() { return particles; }

private:
	RenderFrame* currentFrame = nullptr;
	ParticleRenderer particles;
	RenderStats stats;

	void DrawNode(Node* node, const glm::mat4& parentTransformComponent, const glm::vec3& emissiveBoost);

	//---scene target---
	GLuint sceneFBO = 0;
	GLuint sceneColor = 0;  //RGBA16F, lit colour (not yet tone/post processed)
	GLuint sceneNormal = 0; //RGBA8, view independent world normal * 0.5 + 0.5 (a = 1 where something was drawn)
	GLuint sceneDepth = 0;
	int targetWidth = 0;
	int targetHeight = 0;
	Shader* postShader = nullptr;
	float lastNear = 0.1f;
	float lastFar = 100.0f;
	bool ResizeTarget(int width, int height);

	//---shadows---
	ShadowMap shadowMap;
	bool shadowsReady = false;			   //shadow map created (false = render without shadows)
	bool shadowsThisFrame = false;		   //shadow pass ran this frame -> pass 2 reads the map
	Shader* shadowShader = nullptr;		   //depth only
	Shader* shadowDebugShader = nullptr;   //shadow map as grey
	glm::mat4 lightMatrix = glm::mat4(1.0f); //projection * view of the shadow casting light, also needed by pass 2
	bool showShadowMap = false;
	VAO debugQuadVAO;
	VBO debugQuadVBO;

	//uniform names built once instead of per light per draw
	static constexpr int MaxPointLights = 24;
	static constexpr int MaxDirectionalLights = 4;
	struct PointLightNames { std::string position, color, intensity, range, reveal; };
	struct DirectionalLightNames { std::string direction, color, intensity; };
	PointLightNames pointLightNames[MaxPointLights];
	DirectionalLightNames directionalLightNames[MaxDirectionalLights];
	std::vector<RenderLight> lightScratch;

	struct DrawLocations {
		GLint model, baseColor, metallic, roughness, normalScale, emissive;
		GLint hasBaseTex, baseTex, hasNormalTex, normalTex, hasMRTex, mrTex, hasEmissiveTex, emissiveTex;
		GLint lightCount;
		GLint lightPosition[MaxPointLights], lightColor[MaxPointLights], lightIntensity[MaxPointLights], lightRange[MaxPointLights], lightReveal[MaxPointLights];
	};
	std::unordered_map<Shader*, DrawLocations> drawLocations;
	std::unordered_set<Shader*> framePrepared; //got this frame's camera/look/light uniforms already
	Shader* activeShader = nullptr;
	DrawLocations& LocationsFor(Shader& shader);
	void SetFrameUniforms(Shader& shader);

	glm::mat4 ComputeLightMatrix(const glm::vec3& lightDirection) const;
	void RenderShadowPass(const RenderDirectionalLight& light);
	void DrawNodeDepth(Node* node, const glm::mat4& parentMatrix);
	void DrawShadowMapDebug();
};
