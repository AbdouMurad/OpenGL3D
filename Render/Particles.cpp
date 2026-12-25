#include "Particles.h"
#include "Core/AssetManager.h"
#include <algorithm>
#include <cstddef>
#include <cmath>

bool ParticleRenderer::init() {
	shader = &AssetManager::Get().GetShader(AssetManager::Get().LoadShader("assets/shaders/particle.vert", "assets/shaders/particle.frag"));
	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SpriteVertex), (void*)offsetof(SpriteVertex, position));
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(SpriteVertex), (void*)offsetof(SpriteVertex, uv));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(SpriteVertex), (void*)offsetof(SpriteVertex, color));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(SpriteVertex), (void*)offsetof(SpriteVertex, params));
	glEnableVertexAttribArray(3);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	return true;
}

//the quad's two half axes: camera facing (turned by rotation), or along the motion for streaks
void ParticleRenderer::Emit(const ParticleSprite& s, const Look& look) {
	glm::vec3 axisA, axisB;
	float aspect = 1.0f;
	if (s.shape == SpriteShape::Streak) {
		glm::vec3 view = glm::normalize(s.position - look.cameraPosition);
		glm::vec3 along = s.direction - view * glm::dot(s.direction, view); //its direction as seen on screen
		if (glm::length2(along) < 1e-8f) along = look.cameraUp;
		along = glm::normalize(along);
		glm::vec3 side = glm::normalize(glm::cross(view, along));
		float length = std::max(s.length, s.size);
		axisA = side * s.size;
		axisB = along * length;
		aspect = length / std::max(s.size, 1e-4f);
	}
	else {
		float c = std::cos(s.rotation), sn = std::sin(s.rotation);
		axisA = (look.cameraRight * c + look.cameraUp * sn) * s.size;
		axisB = (look.cameraUp * c - look.cameraRight * sn) * s.size;
	}
	glm::vec4 params(static_cast<float>(s.shape), s.seed, s.emissive ? 1.0f : 0.0f, aspect);
	const glm::vec2 corners[4] = { {-1, -1}, {1, -1}, {1, 1}, {-1, 1} };
	const int order[6] = { 0, 1, 2, 0, 2, 3 };
	for (int i : order) {
		glm::vec2 c = corners[i];
		vertices.push_back({ s.position + axisA * c.x + axisB * c.y, c, s.color, params });
	}
}

void ParticleRenderer::DrawBatch(size_t first, size_t count) {
	if (count == 0) return;
	glDrawArrays(GL_TRIANGLES, static_cast<GLint>(first), static_cast<GLsizei>(count));
}

void ParticleRenderer::Draw(const Look& look) {
	if (sprites.empty()) return;
	//covering sprites far to near so the nearer ones blend over the farther ones; additive order doesn't matter
	std::stable_partition(sprites.begin(), sprites.end(), [](const ParticleSprite& s) { return !s.additive; });
	auto firstAdditive = std::find_if(sprites.begin(), sprites.end(), [](const ParticleSprite& s) { return s.additive; });
	std::sort(sprites.begin(), firstAdditive, [&look](const ParticleSprite& a, const ParticleSprite& b) {
		return glm::distance2(a.position, look.cameraPosition) > glm::distance2(b.position, look.cameraPosition);
	});
	size_t blendedCount = static_cast<size_t>(firstAdditive - sprites.begin());

	vertices.clear();
	for (const ParticleSprite& s : sprites) Emit(s, look);

	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(SpriteVertex), vertices.data(), GL_STREAM_DRAW);

	shader->Activate();
	shader->setMat4("u_viewProjection", look.viewProjection);
	shader->setVec3("u_cameraPos", look.cameraPosition);
	shader->setVec3("u_fogColor", look.fogColor);
	shader->setFloat("u_fogDensity", look.fogDensity);
	shader->setFloat("u_desaturate", look.desaturate);
	shader->setFloat("u_time", look.time);

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); //leave the normals (ink outlines) alone

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	DrawBatch(0, blendedCount * 6);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	DrawBatch(blendedCount * 6, (sprites.size() - blendedCount) * 6);

	glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glDepthMask(GL_TRUE);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	sprites.clear();
}
