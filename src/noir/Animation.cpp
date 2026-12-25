#include "Animation.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace noir {

	RigPose Blend(const RigPose& a, const RigPose& b, float t) {
		if (t <= 0.0f) return a;
		if (t >= 1.0f) return b;
		RigPose r;
		for (int i = 0; i < PartCount; ++i) r.rotation[i] = glm::slerp(a.rotation[i], b.rotation[i], t);
		r.hips = glm::mix(a.hips, b.hips, t);
		r.bodyPitch = glm::mix(a.bodyPitch, b.bodyPitch, t);
		r.bodyDrop = glm::mix(a.bodyDrop, b.bodyDrop, t);
		r.bodyRotation = glm::slerp(a.bodyRotation, b.bodyRotation, t);
		r.bodyOffset = glm::mix(a.bodyOffset, b.bodyOffset, t);
		return r;
	}

	RigPose AnimClip::Sample(float t) const {
		if (frames.empty()) return RigPose();
		if (frames.size() == 1) return frames[0];
		float duration = Duration();
		if (loop) t = std::fmod(std::fmod(t, duration) + duration, duration);
		else t = glm::clamp(t, 0.0f, duration);
		float f = t * fps;
		size_t i0 = static_cast<size_t>(std::floor(f));
		size_t i1 = i0 + 1;
		if (i0 >= frames.size() - 1) { i0 = frames.size() - 1; i1 = loop ? 0 : i0; }
		return Blend(frames[i0], frames[i1], f - std::floor(f));
	}

	AnimLibrary& AnimLibrary::Get() {
		static AnimLibrary instance;
		return instance;
	}

	const AnimClip* AnimLibrary::Find(const std::string& name) {
		auto it = clips.find(name);
		if (it != clips.end()) return it->second.get();

		std::unique_ptr<AnimClip> clip;
		std::ifstream file("assets/anim/" + name + ".json");
		if (file.is_open()) {
			try {
				nlohmann::json data = nlohmann::json::parse(file);
				clip = std::make_unique<AnimClip>();
				clip->name = name;
				clip->fps = data.value("fps", 30.0f);
				clip->loop = data.value("loop", false);
				//map the file's part order onto ours by name (the exporter may list them differently)
				std::vector<int> mapping;
				static const char* names[PartCount] = { "Torso", "Head", "Hat", "UpperArmL", "LowerArmL", "UpperArmR", "LowerArmR", "ThighL", "ShinL", "ThighR", "ShinR", "Gun" };
				for (const auto& partName : data["parts"]) {
					int index = -1;
					for (int i = 0; i < PartCount; ++i) if (partName.get<std::string>() == names[i]) index = i;
					mapping.push_back(index);
				}
				auto quat = [](const nlohmann::json& q) { return glm::normalize(glm::quat(q[0].get<float>(), q[1].get<float>(), q[2].get<float>(), q[3].get<float>())); };
				for (const auto& frame : data["frames"]) {
					RigPose pose;
					pose.bodyRotation = quat(frame["body"]);
					pose.bodyOffset = glm::vec3(frame["offset"][0].get<float>(), frame["offset"][1].get<float>(), frame["offset"][2].get<float>());
					const auto& rotations = frame["rotations"];
					for (size_t i = 0; i < rotations.size() && i < mapping.size(); ++i)
						if (mapping[i] >= 0) pose.rotation[mapping[i]] = quat(rotations[i]);
					clip->frames.push_back(pose);
				}
				std::cout << "anim clip " << name << ": " << clip->frames.size() << " frames" << std::endl;
			}
			catch (const std::exception& e) {
				std::cout << "anim clip " << name << " could not be read: " << e.what() << std::endl;
				clip.reset();
			}
		}
		const AnimClip* result = clip.get();
		clips[name] = std::move(clip); //nullptr stays cached: not looked for again
		return result;
	}
}
