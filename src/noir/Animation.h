#pragma once

#include "Models.h"
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace noir {

	//one frame of the cartoon rig: a local rotation per part (identity = rest pose),
	//plus how the whole body tilts and shifts. procedural poses and Blender clips both produce these
	struct RigPose {
		std::array<glm::quat, PartCount> rotation;
		glm::vec3 hips = glm::vec3(0);			//torso + legs shift (crouching)
		float bodyPitch = 0.0f;					//degrees, -90 = face down (lying flat)
		float bodyDrop = 0.0f;					//metres the figure sinks (lying flat)
		glm::quat bodyRotation = glm::quat(1, 0, 0, 0); //extra turn of the whole body (clips)
		glm::vec3 bodyOffset = glm::vec3(0);	//in the character's facing frame (clips)
		RigPose() { rotation.fill(glm::quat(1, 0, 0, 0)); }
	};
	RigPose Blend(const RigPose& a, const RigPose& b, float t);

	//a keyframed clip exported from Blender (art/noir_rig.blend -> tools/export_noir_anims.py -> assets/anim/*.json)
	struct AnimClip {
		std::string name;
		float fps = 30.0f;
		bool loop = false;
		std::vector<RigPose> frames;

		float Duration() const { return frames.size() > 1 ? (frames.size() - 1) / fps : 0.0f; }
		//interpolated pose at t seconds (wraps when looping, holds the last frame otherwise)
		RigPose Sample(float t) const;
	};

	//loads clips on first use from assets/anim/<name>.json. a missing file is remembered as missing
	//(the game falls back to its procedural poses)
	class AnimLibrary {
	public:
		static AnimLibrary& Get();
		const AnimClip* Find(const std::string& name);
	private:
		std::unordered_map<std::string, std::unique_ptr<AnimClip>> clips;
	};
}
