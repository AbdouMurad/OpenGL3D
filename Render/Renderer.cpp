#include "Renderer.h"
#include <cstddef>
#include <stb_image_write.h>

bool Renderer::init() {
	//shadows: one layer for now (the first directional light). the array leaves room for more casters later
	constexpr int shadowMapSize = 2048;
	constexpr int shadowCasters = 1;
	shadowsReady = shadowMap.init(shadowMapSize, shadowCasters);

	shadowShader = &AssetManager::Get().GetShader(AssetManager::Get().LoadShader("assets/shaders/shadow.vert", "assets/shaders/shadow.frag"));
	shadowDebugShader = &AssetManager::Get().GetShader(AssetManager::Get().LoadShader("assets/shaders/shadow_debug.vert", "assets/shaders/shadow_debug.frag"));
	postShader = &AssetManager::Get().GetShader(AssetManager::Get().LoadShader("assets/shaders/post.vert", "assets/shaders/post.frag"));
	particles.init();

	//debug quad covering all of clip space, uv 0..1. DrawShadowMapDebug shrinks it into a corner with the viewport
	//counter clockwise, so face culling keeps it. the post pass draws the same quad full screen
	const glm::vec3 positions[6] = { {-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, -1, 0}, {1, 1, 0}, {-1, 1, 0} };
	const glm::vec2 uvs[6] = { {0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1} };
	std::vector<Vertex> quad(6);
	for (int i = 0; i < 6; ++i) {
		quad[i].position = positions[i];
		quad[i].texUV = uvs[i];
	}
	debugQuadVAO.init();
	debugQuadVAO.Bind();
	debugQuadVBO.init(quad);
	debugQuadVAO.LinkAttrib(debugQuadVBO, 0, 3, GL_FLOAT, sizeof(Vertex), (void*)0);
	debugQuadVAO.LinkAttrib(debugQuadVBO, 1, 2, GL_FLOAT, sizeof(Vertex), (void*)offsetof(Vertex, texUV));
	debugQuadVAO.Unbind();

	for (int i = 0; i < MaxPointLights; ++i) {
		std::string base = "u_lights[" + std::to_string(i) + "]";
		pointLightNames[i] = { base + ".position", base + ".color", base + ".intensity", base + ".range", base + ".reveal" };
	}
	for (int i = 0; i < MaxDirectionalLights; ++i) {
		std::string base = "u_directionalLights[" + std::to_string(i) + "]";
		directionalLightNames[i] = { base + ".direction", base + ".color", base + ".intensity" };
	}

	return true;
}

//-------------------Scene target-----------------
//(re)creates the offscreen colour + normal + depth textures at the window's size
bool Renderer::ResizeTarget(int width, int height) {
	if (width == targetWidth && height == targetHeight && sceneFBO) return true;
	if (sceneFBO) {
		glDeleteFramebuffers(1, &sceneFBO);
		glDeleteTextures(1, &sceneColor);
		glDeleteTextures(1, &sceneNormal);
		glDeleteTextures(1, &sceneDepth);
	}
	targetWidth = width;
	targetHeight = height;

	auto makeTexture = [width, height](GLint internalFormat, GLenum format, GLenum type) {
		GLuint id;
		glGenTextures(1, &id);
		glBindTexture(GL_TEXTURE_2D, id);
		glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		return id;
	};
	sceneColor = makeTexture(GL_RGBA16F, GL_RGBA, GL_FLOAT);
	sceneNormal = makeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
	sceneDepth = makeTexture(GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT);
	glBindTexture(GL_TEXTURE_2D, sceneDepth);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glBindTexture(GL_TEXTURE_2D, 0);

	glGenFramebuffers(1, &sceneFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColor, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, sceneNormal, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepth, 0);
	const GLenum drawBuffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
	glDrawBuffers(2, drawBuffers);
	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (!complete) std::cout << "SCENE TARGET: framebuffer incomplete" << std::endl;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete;
}

void Renderer::BeginFrame(int width, int height) {
	ResizeTarget(width, height);
	glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
	glViewport(0, 0, width, height);
	glEnable(GL_DEPTH_TEST);
	//colour gets the sky, normals get alpha 0 = "nothing drawn here" (no outlines against the sky)
	const float clear[4] = { settings.clearColor.r, settings.clearColor.g, settings.clearColor.b, 1.0f };
	const float clearNormal[4] = { 0.5f, 0.5f, 0.5f, 0.0f };
	glClearBufferfv(GL_COLOR, 0, clear);
	glClearBufferfv(GL_COLOR, 1, clearNormal);
	glClear(GL_DEPTH_BUFFER_BIT);
}

void Renderer::EndFrame() {
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, targetWidth, targetHeight);
	glDisable(GL_DEPTH_TEST);

	postShader->Activate();
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneColor);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, sceneNormal);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, sceneDepth);
	postShader->setInt("u_color", 0);
	postShader->setInt("u_normal", 1);
	postShader->setInt("u_depth", 2);
	postShader->setVec2("u_resolution", glm::vec2(targetWidth, targetHeight));
	postShader->setFloat("u_near", lastNear);
	postShader->setFloat("u_far", lastFar);
	postShader->setFloat("u_time", settings.time);
	postShader->setFloat("u_outline", settings.outline);
	postShader->setVec3("u_outlineColor", settings.outlineColor);
	postShader->setFloat("u_grain", settings.grain);
	postShader->setFloat("u_vignette", settings.vignette);
	postShader->setFloat("u_rain", settings.rain);
	postShader->setFloat("u_contrast", settings.contrast);
	postShader->setFloat("u_exposure", settings.exposure);
	postShader->setFloat("u_tonemap", settings.tonemap);
	postShader->setVec4("u_tint", settings.screenTint);
	postShader->setFloat("u_fade", settings.fade);
	debugQuadVAO.Bind();
	glDrawArrays(GL_TRIANGLES, 0, 6);
	debugQuadVAO.Unbind();
	glActiveTexture(GL_TEXTURE0);

	if (showShadowMap && shadowsReady) {
		DrawShadowMapDebug();
	}
	glEnable(GL_DEPTH_TEST);
}

bool Renderer::SaveScreenshot(const std::string& path) {
	if (targetWidth <= 0 || targetHeight <= 0) return false;
	std::vector<unsigned char> pixels(static_cast<size_t>(targetWidth) * targetHeight * 3);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, targetWidth, targetHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
	stbi_flip_vertically_on_write(1); //GL rows start at the bottom
	return stbi_write_png(path.c_str(), targetWidth, targetHeight, 3, pixels.data(), targetWidth * 3) != 0;
}

void Renderer::Render(RenderFrame& frame) {
	currentFrame = &frame;
	framePrepared.clear(); //frame uniforms (camera, lights, look) go to each shader again this frame
	stats = RenderStats();
	lastNear = frame.nearPlane;
	lastFar = frame.farPlane;

	//pass 1: depth from the first directional light, before anything is drawn to the window
	shadowsThisFrame = shadowsReady && !frame.directionalLights.empty();
	if (shadowsThisFrame) {
		RenderShadowPass(frame.directionalLights[0]);
	}

	//pass 2: the normal render from the camera
	//shadow map bound once for the whole pass (materials use units 0-3, so nothing else touches unit 4)
	if (shadowsReady) shadowMap.Bind(SHADOW_MAP_SLOT);
	activeShader = nullptr; //the shadow pass used its own program
	Frustum frustum;
	frustum.Extract(frame.cameraMatrix);

	for (RenderObject& object : currentFrame->renderObjects) {
		Model& model = AssetManager::Get().GetModel(object.modelID);
		//skip before any uniforms/draw calls happen. models without bounds (no meshes) are never culled
		if (model.bounds.IsValid() && !frustum.IsVisible(model.bounds.Transformed(object.transform))) {
			++stats.objectsCulled;
			continue;
		}
		++stats.objectsDrawn;
		Renderer::DrawNode(&model.root, object.transform, object.emissiveBoost);
	}

	//sprites over the solid scene (depth tested against it)
	ParticleRenderer::Look look{ frame.cameraMatrix, frame.cameraPosition, frame.cameraRight, frame.cameraUp,
		settings.fogColor, settings.fogDensity, settings.desaturate, settings.time };
	particles.Draw(look);
	activeShader = nullptr;

	currentFrame = nullptr;
}

//-------------------Shadows-----------------
//the light as a camera: placed behind the shadow box, looking along the light direction, orthographic
//(sun rays are parallel, so a box instead of a perspective pyramid)
glm::mat4 Renderer::ComputeLightMatrix(const glm::vec3& lightDirection) const {
	glm::vec3 direction = glm::normalize(lightDirection);
	//lookAt needs an up vector that isn't parallel to the view direction (a sun pointing straight down)
	glm::vec3 up = std::abs(direction.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);

	glm::vec3 eye = shadowCenter - direction * (shadowRadius * 2.0f);
	glm::mat4 view = glm::lookAt(eye, shadowCenter, up);
	//near 0.1 keeps tall casters between the light and the box. the box ends at 2r + r = 3r from the eye
	glm::mat4 projection = glm::ortho(-shadowRadius, shadowRadius, -shadowRadius, shadowRadius, 0.1f, shadowRadius * 3.0f);
	return projection * view;
}

void Renderer::RenderShadowPass(const RenderDirectionalLight& light) {
	lightMatrix = ComputeLightMatrix(light.direction);
	//same culling as the camera pass, but against the light's box: objects outside it can't cast into it
	Frustum lightFrustum;
	lightFrustum.Extract(lightMatrix);

	shadowMap.BeginLayer(0);
	//draw back faces into the map: the lit surface then isn't compared against its own depth -> far less acne
	//(works for closed meshes, a single sided plane would cast no shadow)
	glCullFace(GL_FRONT);
	shadowShader->Activate();
	shadowShader->setMat4("u_lightMatrix", lightMatrix);

	for (RenderObject& object : currentFrame->renderObjects) {
		if (!object.castShadows) continue;
		Model& model = AssetManager::Get().GetModel(object.modelID);
		if (model.bounds.IsValid() && !lightFrustum.IsVisible(model.bounds.Transformed(object.transform))) continue;
		++stats.objectsInShadowPass;
		DrawNodeDepth(&model.root, object.transform);
	}

	glCullFace(GL_BACK);
	shadowMap.End();
}

//like DrawNode, but only positions: no materials, textures or lights
void Renderer::DrawNodeDepth(Node* node, const glm::mat4& parentMatrix) {
	glm::mat4 worldMatrix = parentMatrix * node->localTransformComponent.GetLocalMatrix();
	for (auto& p : node->primitives) {
		Mesh& mesh = AssetManager::Get().GetMesh(p.mesh);
		shadowShader->setMat4("model", worldMatrix);
		mesh.VAO.Bind();
		glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, 0);
	}
	for (auto& child : node->children) {
		DrawNodeDepth(child.get(), worldMatrix);
	}
}

//layer 0 as a grey square in the bottom right corner, on top of everything
void Renderer::DrawShadowMapDebug() {
	GLint viewport[4];
	glGetIntegerv(GL_VIEWPORT, viewport);
	GLint side = viewport[3] / 3;
	GLint margin = 10;
	glViewport(viewport[0] + viewport[2] - side - margin, viewport[1] + margin, side, side);
	glDisable(GL_DEPTH_TEST);

	shadowDebugShader->Activate();
	shadowMap.Bind(SHADOW_MAP_SLOT);
	shadowDebugShader->setInt("u_shadowMap", SHADOW_MAP_SLOT);
	shadowDebugShader->setInt("u_layer", 0);
	debugQuadVAO.Bind();
	glDrawArrays(GL_TRIANGLES, 0, 6);
	debugQuadVAO.Unbind();

	glEnable(GL_DEPTH_TEST);
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
}

//uniform locations of one material shader, looked up once instead of by name on every draw
Renderer::DrawLocations& Renderer::LocationsFor(Shader& shader) {
	auto it = drawLocations.find(&shader);
	if (it != drawLocations.end()) return it->second;
	DrawLocations& l = drawLocations[&shader];
	l.model = shader.Location("model");
	l.baseColor = shader.Location("u_baseColor");
	l.metallic = shader.Location("u_metallic");
	l.roughness = shader.Location("u_roughness");
	l.normalScale = shader.Location("u_normalScale");
	l.emissive = shader.Location("u_emissiveFactor");
	l.hasBaseTex = shader.Location("u_hasBaseColorTex");
	l.baseTex = shader.Location("u_baseColorTex");
	l.hasNormalTex = shader.Location("u_hasNormalTex");
	l.normalTex = shader.Location("u_normalTex");
	l.hasMRTex = shader.Location("u_hasMetallicRoughnessTex");
	l.mrTex = shader.Location("u_metallicRoughnessTex");
	l.hasEmissiveTex = shader.Location("u_hasEmissiveTex");
	l.emissiveTex = shader.Location("u_emissiveTex");
	l.lightCount = shader.Location("u_lightCount");
	for (int i = 0; i < MaxPointLights; ++i) {
		l.lightPosition[i] = shader.Location(pointLightNames[i].position);
		l.lightColor[i] = shader.Location(pointLightNames[i].color);
		l.lightIntensity[i] = shader.Location(pointLightNames[i].intensity);
		l.lightRange[i] = shader.Location(pointLightNames[i].range);
		l.lightReveal[i] = shader.Location(pointLightNames[i].reveal);
	}
	return l;
}

//uniforms that are the same for every draw this frame: set once per shader per frame (programs keep them)
void Renderer::SetFrameUniforms(Shader& shader) {
	shader.setMat4("camMatrix", currentFrame->cameraMatrix);
	shader.setVec3("u_cameraPos", currentFrame->cameraPosition);
	//frame wide look (unknown names are ignored by shaders that don't use them)
	shader.setVec3("u_ambient", settings.ambient);
	shader.setVec3("u_fogColor", settings.fogColor);
	shader.setFloat("u_fogDensity", settings.fogDensity);
	shader.setFloat("u_desaturate", settings.desaturate);
	shader.setFloat("u_toon", settings.toon);
	shader.setFloat("u_time", settings.time);
	//shadows. u_shadowMap is set even when off: left at its default (unit 0) it would share a unit with
	//u_baseColorTex, and two sampler types on one unit is an error in a draw call
	shader.setInt("u_shadowMap", SHADOW_MAP_SLOT);
	shader.setInt("u_hasShadowMap", shadowsThisFrame ? 1 : 0);
	shader.setMat4("u_lightMatrix", lightMatrix);
	//directional lights reach everything -> no distance filtering or sorting
	int directionalCount = static_cast<int>(std::min<size_t>(currentFrame->directionalLights.size(), MaxDirectionalLights));
	shader.setInt("u_directionalLightCount", directionalCount);
	for (int i = 0; i < directionalCount; ++i) {
		const RenderDirectionalLight& light = currentFrame->directionalLights[i];
		const DirectionalLightNames& names = directionalLightNames[i];
		shader.setVec3(names.direction, light.direction);
		shader.setVec3(names.color, light.color);
		shader.setFloat(names.intensity, light.intensity);
	}
	//texture units never change: bind each sampler to its slot once
	DrawLocations& l = LocationsFor(shader);
	glUniform1i(l.baseTex, BASE_COLOR_SLOT);
	glUniform1i(l.normalTex, NORMAL_SLOT);
	glUniform1i(l.mrTex, METALLIC_ROUGHNESS_SLOT);
	glUniform1i(l.emissiveTex, EMISSIVE_SLOT);
}

void Renderer::DrawNode(Node* node, const glm::mat4& parentTransformMatrix, const glm::vec3& emissiveBoost) {
	glm::mat4 worldTransformMatrix = parentTransformMatrix * node->localTransformComponent.GetLocalMatrix();
	for (auto& p : node->primitives) {
		Material& material = AssetManager::Get().GetMaterial(p.material);
		Mesh& mesh = AssetManager::Get().GetMesh(p.mesh);
		Shader& shader = AssetManager::Get().GetShader(ShaderManager::Get().GetMaterialShader(material.flags));

		if (&shader != activeShader) {
			shader.Activate();
			activeShader = &shader;
		}
		if (!framePrepared.contains(&shader)) {
			SetFrameUniforms(shader);
			framePrepared.insert(&shader);
		}
		DrawLocations& l = LocationsFor(shader);
		mesh.VAO.Bind();

		glUniformMatrix4fv(l.model, 1, GL_FALSE, glm::value_ptr(worldTransformMatrix));
		glUniform4fv(l.baseColor, 1, glm::value_ptr(material.properties.baseColor));
		glUniform1f(l.metallic, material.properties.metallic);
		glUniform1f(l.roughness, material.properties.roughness);
		glUniform1f(l.normalScale, material.properties.normalScale);
		glm::vec3 emissive = material.properties.emissiveFactor * material.properties.emissiveStrength + emissiveBoost;
		glUniform3fv(l.emissive, 1, glm::value_ptr(emissive));

		auto bindTexture = [](TextureHandle handle, GLint hasLocation, GLuint slot) {
			glUniform1i(hasLocation, handle ? 1 : 0);
			if (handle) AssetManager::Get().GetTexture(handle).Bind(slot);
		};
		bindTexture(material.textures.baseColor, l.hasBaseTex, BASE_COLOR_SLOT);
		bindTexture(material.textures.normal, l.hasNormalTex, NORMAL_SLOT);
		bindTexture(material.textures.metallicRoughness, l.hasMRTex, METALLIC_ROUGHNESS_SLOT);
		bindTexture(material.textures.emissive, l.hasEmissiveTex, EMISSIVE_SLOT);

		//Lights: the closest ones in reach. measured to the mesh's box, not its origin, so a long
		//train car still gets the lamp at its far end
		BoundingBox worldBounds = mesh.bounds.Transformed(worldTransformMatrix);
		auto distanceToBounds = [&worldBounds](const glm::vec3& point) {
			glm::vec3 closest = glm::clamp(point, worldBounds.min, worldBounds.max);
			return glm::distance2(closest, point);
		};
		lightScratch.clear();
		for (auto& light : currentFrame->lights) {
			if (distanceToBounds(light.position) < light.range * light.range) {
				lightScratch.push_back(light);
			}
		}
		if (lightScratch.size() > MaxPointLights) {
			//a big mesh has many lights at distance 0 -> then the ones near the camera win (what's on screen matters most)
			const glm::vec3 eye = currentFrame->cameraPosition;
			auto priority = [&distanceToBounds, &eye](const RenderLight& light) {
				return std::sqrt(distanceToBounds(light.position)) + 0.3f * glm::distance(light.position, eye);
			};
			std::sort(lightScratch.begin(), lightScratch.end(), [&priority](const RenderLight& a, const RenderLight& b)
				{
					return priority(a) < priority(b);
				});
		}
		int lightCount = static_cast<int>(std::min<size_t>(lightScratch.size(), MaxPointLights));
		glUniform1i(l.lightCount, lightCount);
		for (int i = 0; i < lightCount; ++i) {
			glUniform3fv(l.lightPosition[i], 1, glm::value_ptr(lightScratch[i].position));
			glUniform3fv(l.lightColor[i], 1, glm::value_ptr(lightScratch[i].color));
			glUniform1f(l.lightIntensity[i], lightScratch[i].intensity);
			glUniform1f(l.lightRange[i], lightScratch[i].range);
			glUniform1f(l.lightReveal[i], lightScratch[i].reveal);
		}
		glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, 0);
	}

	for (auto& c : node->children) {
		DrawNode(c.get(), worldTransformMatrix, emissiveBoost);
	}
}
