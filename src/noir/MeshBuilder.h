#pragma once

#include "Core/Engine.h"
#include <vector>

namespace noir {

	//flat colour material for procedural meshes
	struct Mat {
		glm::vec3 color = glm::vec3(0.7f);
		float roughness = 0.8f;
		glm::vec3 emissive = glm::vec3(0.0f);
	};

	//collects coloured shapes and turns them into one Model: one mesh + material per distinct Mat
	//everything is in the model's own space; rotations are optional per shape
	class MeshBuilder {
	public:
		void Box(const glm::vec3& center, const glm::vec3& halfExtent, const Mat& mat, const glm::quat& rotation = glm::quat(1, 0, 0, 0));
		//box from min to max corner (axis aligned)
		void BoxMinMax(const glm::vec3& min, const glm::vec3& max, const Mat& mat);
		//along the local Y axis (rotate to point it elsewhere). bottom/top radius differ for cones and lampshades
		void Cylinder(const glm::vec3& center, float bottomRadius, float topRadius, float halfHeight, int segments, const Mat& mat, const glm::quat& rotation = glm::quat(1, 0, 0, 0));
		void Sphere(const glm::vec3& center, const glm::vec3& radii, int rings, int segments, const Mat& mat);

		bool Empty() const { return parts.empty(); }
		void Clear() { parts.clear(); }
		ModelHandle Build();

	private:
		struct Part {
			Mat mat;
			std::vector<Vertex> vertices;
			std::vector<GLuint> indices;
		};
		std::vector<Part> parts;
		Part& PartFor(const Mat& mat);
		void Quad(Part& part, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d, const glm::vec3& normal);
	};

	glm::quat AxisAngle(const glm::vec3& axis, float degrees);
}
