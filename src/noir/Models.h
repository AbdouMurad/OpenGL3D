#pragma once

#include "MeshBuilder.h"
#include <array>
#include <string>
#include <unordered_map>

namespace noir {

	//every body part of the cartoon rig. pivot = the joint it turns around
	enum class Part : int {
		Torso, Head, Hat, UpperArmL, LowerArmL, UpperArmR, LowerArmR, ThighL, ShinL, ThighR, ShinR, Gun, Count
	};
	constexpr int PartCount = static_cast<int>(Part::Count);
	constexpr float TunnelLength = 55.0f;

	//rest pose geometry, shared by the living rig and the ragdoll it turns into
	struct PartDef {
		Part parent;			   //Part::Count = the character's body root
		glm::vec3 pivot;		   //relative to the parent's pivot
		glm::vec3 visualOffset;	   //mesh centre relative to its own pivot
		glm::vec3 halfExtent;	   //ragdoll collider box
		float mass;
		float coneDegrees;		   //ragdoll joint limit to the parent
	};
	const PartDef& GetPartDef(Part part);

	//colours of one character (only visible near revealing lights, but they're there)
	struct Outfit {
		Mat coat, pants, shirt, tie, hat, hatBand, skin, shoes, gloves;
		bool trenchCoat = false; //long coat tails (the detective)
		bool bigHat = false;
		float headScale = 1.0f;
		bool mustache = false;
	};

	enum class WeaponModel { Revolver, Tommy };

	struct CharacterModels {
		std::array<ModelHandle, PartCount> parts{};
	};

	//all procedural models, built once (they survive restarts in the AssetManager)
	class Models {
	public:
		static Models& Get();
		void BuildIfNeeded();

		CharacterModels BuildCharacter(const Outfit& outfit, WeaponModel weapon);
		//built once per key, then shared by everyone wearing it
		const CharacterModels& CharacterLook(const std::string& key, const Outfit& outfit, WeaponModel weapon);

		ModelHandle muzzleFlash = 0;
		ModelHandle tracer = 0;		//1 unit long along -z
		ModelHandle spark = 0;
		ModelHandle dust = 0;
		ModelHandle smoke = 0;
		ModelHandle splinter = 0;
		ModelHandle revolver = 0;	 //for ragdolls dropping it
		ModelHandle tommy = 0;

		ModelHandle tieStrip = 0;	 //a run of sleepers, 16 m
		ModelHandle telegraphPole = 0;
		ModelHandle tree = 0;
		ModelHandle treeTall = 0;
		ModelHandle lampPost = 0;
		ModelHandle signalPost = 0;
		ModelHandle moon = 0;
		std::vector<ModelHandle> buildings;
		ModelHandle gantry = 0;		 //low bridge over the track
		ModelHandle tunnel = 0;		 //front portal at z = 0, runs TunnelLength towards +z
		ModelHandle crate = 0;
		ModelHandle barrel = 0;

	private:
		bool built = false;
		std::unordered_map<std::string, CharacterModels> characterCache;
	};

	//handy palette
	namespace Palette {
		inline Mat M(float r, float g, float b, float rough = 0.8f) { return Mat{ glm::vec3(r, g, b), rough, glm::vec3(0) }; }
		inline Mat Glow(float r, float g, float b, float strength = 1.0f) { return Mat{ glm::vec3(r, g, b), 1.0f, glm::vec3(r, g, b) * strength }; }
	}
}
