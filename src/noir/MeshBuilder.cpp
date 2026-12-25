#include "MeshBuilder.h"
#include <cmath>

namespace noir {

	glm::quat AxisAngle(const glm::vec3& axis, float degrees) {
		return glm::angleAxis(glm::radians(degrees), glm::normalize(axis));
	}

	MeshBuilder::Part& MeshBuilder::PartFor(const Mat& mat) {
		for (Part& part : parts) {
			if (part.mat.color == mat.color && part.mat.roughness == mat.roughness && part.mat.emissive == mat.emissive) return part;
		}
		parts.push_back(Part{ mat, {}, {} });
		return parts.back();
	}

	//a, b, c, d counter clockwise seen from the side the normal points to
	void MeshBuilder::Quad(Part& part, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, const glm::vec3& normal) {
		GLuint base = static_cast<GLuint>(part.vertices.size());
		glm::vec4 tangent(glm::normalize(b - a), 1.0f);
		for (const glm::vec3& p : { a, b, c, d }) {
			Vertex v;
			v.position = p;
			v.normal = normal;
			v.tangent = tangent;
			part.vertices.push_back(v);
		}
		for (GLuint i : { 0u, 1u, 2u, 0u, 2u, 3u }) part.indices.push_back(base + i);
	}

	void MeshBuilder::Box(const glm::vec3& c, const glm::vec3& h, const Mat& mat, const glm::quat& r) {
		Part& part = PartFor(mat);
		auto p = [&](float x, float y, float z) { return c + r * glm::vec3(x * h.x, y * h.y, z * h.z); };
		auto n = [&](float x, float y, float z) { return glm::normalize(r * glm::vec3(x, y, z)); };
		Quad(part, p(-1, -1, 1), p(1, -1, 1), p(1, 1, 1), p(-1, 1, 1), n(0, 0, 1));		//+z
		Quad(part, p(1, -1, -1), p(-1, -1, -1), p(-1, 1, -1), p(1, 1, -1), n(0, 0, -1));	//-z
		Quad(part, p(1, -1, 1), p(1, -1, -1), p(1, 1, -1), p(1, 1, 1), n(1, 0, 0));		//+x
		Quad(part, p(-1, -1, -1), p(-1, -1, 1), p(-1, 1, 1), p(-1, 1, -1), n(-1, 0, 0));	//-x
		Quad(part, p(-1, 1, 1), p(1, 1, 1), p(1, 1, -1), p(-1, 1, -1), n(0, 1, 0));		//+y
		Quad(part, p(-1, -1, -1), p(1, -1, -1), p(1, -1, 1), p(-1, -1, 1), n(0, -1, 0));	//-y
	}

	void MeshBuilder::BoxMinMax(const glm::vec3& min, const glm::vec3& max, const Mat& mat) {
		Box((min + max) * 0.5f, (max - min) * 0.5f, mat);
	}

	void MeshBuilder::Cylinder(const glm::vec3& c, float r0, float r1, float hh, int segments, const Mat& mat, const glm::quat& r) {
		Part& part = PartFor(mat);
		segments = std::max(segments, 3);
		const float slope = (r0 - r1) / (2.0f * hh); //tilts the side normals of a cone
		//sides: smooth normals so the toon bands wrap around it
		GLuint base = static_cast<GLuint>(part.vertices.size());
		for (int i = 0; i <= segments; ++i) {
			float a = (float)i / segments * 6.2831853f;
			glm::vec3 radial(std::cos(a), 0.0f, -std::sin(a));
			glm::vec3 normal = glm::normalize(r * glm::vec3(radial.x, slope, radial.z));
			for (int top = 0; top < 2; ++top) {
				Vertex v;
				v.position = c + r * (radial * (top ? r1 : r0) + glm::vec3(0, top ? hh : -hh, 0));
				v.normal = normal;
				v.tangent = glm::vec4(r * glm::vec3(0, 1, 0), 1.0f);
				part.vertices.push_back(v);
			}
		}
		for (int i = 0; i < segments; ++i) {
			GLuint b0 = base + i * 2, t0 = b0 + 1, b1 = b0 + 2, t1 = b0 + 3;
			for (GLuint idx : { b0, b1, t1, b0, t1, t0 }) part.indices.push_back(idx);
		}
		//caps (fans), skipped when they shrink to a point
		for (int top = 0; top < 2; ++top) {
			float radius = top ? r1 : r0;
			if (radius <= 1e-4f) continue;
			glm::vec3 normal = glm::normalize(r * glm::vec3(0, top ? 1.0f : -1.0f, 0));
			GLuint center = static_cast<GLuint>(part.vertices.size());
			Vertex cv;
			cv.position = c + r * glm::vec3(0, top ? hh : -hh, 0);
			cv.normal = normal;
			cv.tangent = glm::vec4(r * glm::vec3(1, 0, 0), 1.0f);
			part.vertices.push_back(cv);
			for (int i = 0; i <= segments; ++i) {
				float a = (float)i / segments * 6.2831853f;
				Vertex v = cv;
				v.position = c + r * glm::vec3(std::cos(a) * radius, top ? hh : -hh, -std::sin(a) * radius);
				part.vertices.push_back(v);
			}
			for (int i = 0; i < segments; ++i) {
				GLuint a = center + 1 + i, b = center + 2 + i;
				if (top) { part.indices.push_back(center); part.indices.push_back(a); part.indices.push_back(b); }
				else { part.indices.push_back(center); part.indices.push_back(b); part.indices.push_back(a); }
			}
		}
	}

	void MeshBuilder::Sphere(const glm::vec3& c, const glm::vec3& radii, int rings, int segments, const Mat& mat) {
		Part& part = PartFor(mat);
		rings = std::max(rings, 2);
		segments = std::max(segments, 3);
		GLuint base = static_cast<GLuint>(part.vertices.size());
		for (int ring = 0; ring <= rings; ++ring) {
			float v = (float)ring / rings * 3.14159265f; //0 = top
			for (int s = 0; s <= segments; ++s) {
				float u = (float)s / segments * 6.2831853f;
				glm::vec3 unit(std::sin(v) * std::cos(u), std::cos(v), -std::sin(v) * std::sin(u));
				Vertex vert;
				vert.position = c + unit * radii;
				vert.normal = glm::normalize(unit / radii); //ellipsoid normal
				vert.tangent = glm::vec4(-std::sin(u), 0.0f, -std::cos(u), 1.0f);
				part.vertices.push_back(vert);
			}
		}
		const GLuint row = segments + 1;
		for (int ring = 0; ring < rings; ++ring) {
			for (int s = 0; s < segments; ++s) {
				GLuint a = base + ring * row + s, b = a + row, c1 = b + 1, d = a + 1;
				for (GLuint idx : { a, b, c1, a, c1, d }) part.indices.push_back(idx);
			}
		}
	}

	ModelHandle MeshBuilder::Build() {
		auto model = std::make_unique<Model>();
		for (Part& part : parts) {
			if (part.indices.empty()) continue;
			Material material;
			material.properties.baseColor = glm::vec4(part.mat.color, 1.0f);
			material.properties.roughness = part.mat.roughness;
			material.properties.metallic = 0.0f;
			material.properties.emissiveFactor = part.mat.emissive;
			Primitive primitive;
			primitive.mesh = AssetManager::Get().CreateMesh(part.vertices, part.indices);
			primitive.material = AssetManager::Get().CreateMaterial(material);
			model->root.primitives.push_back(primitive);
			model->bounds.Expand(AssetManager::Get().GetMesh(primitive.mesh).bounds);
		}
		parts.clear();
		return AssetManager::Get().AddModel(std::move(model));
	}
}
