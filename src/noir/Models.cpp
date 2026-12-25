#include "Models.h"
#include <random>

namespace noir {
	using namespace Palette;

	//root origin is the middle of the body: feet at y = -0.9, top of the head ~1.0
	const PartDef& GetPartDef(Part part) {
		static const PartDef defs[PartCount] = {
			/*Torso    */ { Part::Count,     { 0.0f, -0.08f, 0.0f },  { 0, 0.30f, 0 },  { 0.27f, 0.31f, 0.16f },  10.0f, 0.0f },
			/*Head     */ { Part::Torso,     { 0.0f, 0.60f, 0.0f },   { 0, 0.24f, 0 },  { 0.21f, 0.22f, 0.21f },  4.0f, 35.0f },
			/*Hat      */ { Part::Head,      { 0.0f, 0.43f, 0.0f },   { 0, 0.07f, 0 },  { 0.30f, 0.09f, 0.30f },  0.4f, 0.0f },
			/*UpperArmL*/ { Part::Torso,     { -0.36f, 0.52f, 0.0f }, { 0, -0.17f, 0 }, { 0.08f, 0.19f, 0.08f },  2.0f, 85.0f },
			/*LowerArmL*/ { Part::UpperArmL, { 0.0f, -0.34f, 0.0f },  { 0, -0.19f, 0 }, { 0.075f, 0.2f, 0.075f }, 1.5f, 75.0f },
			/*UpperArmR*/ { Part::Torso,     { 0.36f, 0.52f, 0.0f },  { 0, -0.17f, 0 }, { 0.08f, 0.19f, 0.08f },  2.0f, 85.0f },
			/*LowerArmR*/ { Part::UpperArmR, { 0.0f, -0.34f, 0.0f },  { 0, -0.19f, 0 }, { 0.075f, 0.2f, 0.075f }, 1.5f, 75.0f },
			/*ThighL   */ { Part::Torso,     { -0.14f, -0.02f, 0.0f },{ 0, -0.2f, 0 },  { 0.1f, 0.21f, 0.1f },    3.0f, 70.0f },
			/*ShinL    */ { Part::ThighL,    { 0.0f, -0.4f, 0.0f },   { 0, -0.2f, 0 },  { 0.09f, 0.2f, 0.12f },   2.5f, 70.0f },
			/*ThighR   */ { Part::Torso,     { 0.14f, -0.02f, 0.0f }, { 0, -0.2f, 0 },  { 0.1f, 0.21f, 0.1f },    3.0f, 70.0f },
			/*ShinR    */ { Part::ThighR,    { 0.0f, -0.4f, 0.0f },   { 0, -0.2f, 0 },  { 0.09f, 0.2f, 0.12f },   2.5f, 70.0f },
			/*Gun      */ { Part::LowerArmR, { 0.0f, -0.36f, -0.02f },{ 0, -0.1f, 0 },  { 0.04f, 0.16f, 0.07f },  1.0f, 0.0f },
		};
		return defs[static_cast<int>(part)];
	}

	Models& Models::Get() {
		static Models instance;
		return instance;
	}

	//---weapons: built around the gun's visual centre, barrel along -y, grip towards +z (down when aiming)---
	static void BuildRevolver(MeshBuilder& b) {
		Mat steel = M(0.18f, 0.18f, 0.2f, 0.35f);
		Mat wood = M(0.42f, 0.24f, 0.12f, 0.7f);
		b.Box({ 0, 0.10f, 0.035f }, { 0.028f, 0.035f, 0.06f }, wood, AxisAngle({ 1, 0, 0 }, -12.0f)); //grip
		b.Box({ 0, 0.04f, -0.035f }, { 0.04f, 0.045f, 0.04f }, steel);								   //frame
		b.Cylinder({ 0, 0.035f, -0.04f }, 0.045f, 0.045f, 0.03f, 8, steel);						   //cylinder
		b.Cylinder({ 0, -0.08f, -0.05f }, 0.02f, 0.02f, 0.1f, 8, steel);							   //barrel
		b.Box({ 0, -0.17f, -0.07f }, { 0.006f, 0.01f, 0.012f }, steel);							   //front sight
		b.Box({ 0, 0.08f, -0.075f }, { 0.012f, 0.02f, 0.012f }, steel);							   //hammer
	}
	static void BuildTommy(MeshBuilder& b) {
		Mat steel = M(0.15f, 0.15f, 0.17f, 0.35f);
		Mat wood = M(0.45f, 0.26f, 0.12f, 0.7f);
		b.Box({ 0, 0.10f, 0.04f }, { 0.028f, 0.035f, 0.06f }, wood);					 //grip
		b.Box({ 0, 0.22f, -0.03f }, { 0.03f, 0.12f, 0.04f }, wood, AxisAngle({ 1, 0, 0 }, 8.0f)); //stock
		b.Box({ 0, 0.0f, -0.045f }, { 0.04f, 0.1f, 0.045f }, steel);					 //receiver
		b.Cylinder({ 0, -0.02f, 0.06f }, 0.09f, 0.09f, 0.035f, 14, steel, AxisAngle({ 0, 0, 1 }, 90.0f)); //drum
		b.Cylinder({ 0, -0.2f, -0.05f }, 0.032f, 0.032f, 0.1f, 8, steel);				 //finned barrel
		b.Cylinder({ 0, -0.36f, -0.05f }, 0.018f, 0.018f, 0.08f, 8, steel);			 //barrel tip
		b.Box({ 0, -0.12f, 0.02f }, { 0.022f, 0.05f, 0.035f }, wood);					 //fore grip
	}

	CharacterModels Models::BuildCharacter(const Outfit& o, WeaponModel weapon) {
		CharacterModels result;
		MeshBuilder b;
		Mat dark = M(0.06f, 0.06f, 0.07f);
		Mat white = M(0.95f, 0.95f, 0.92f, 0.5f);
		auto build = [&](Part part) { result.parts[static_cast<int>(part)] = b.Build(); };

		//torso: coat, shirt V, tie, belt, tails
		const PartDef& torso = GetPartDef(Part::Torso);
		b.Box({ 0, 0, 0 }, torso.halfExtent, o.coat);
		b.Box({ 0, 0.27f, 0 }, { 0.3f, 0.05f, 0.17f }, o.coat);								  //shoulder pads
		b.Box({ 0, 0.13f, -0.162f }, { 0.08f, 0.17f, 0.01f }, o.shirt);					  //shirt
		b.Box({ 0, 0.1f, -0.175f }, { 0.03f, 0.16f, 0.01f }, o.tie);						  //tie
		b.Box({ 0, 0.26f, -0.178f }, { 0.04f, 0.025f, 0.012f }, o.tie);					  //knot
		b.Box({ -0.09f, 0.16f, -0.168f }, { 0.035f, 0.15f, 0.01f }, o.coat, AxisAngle({ 0, 0, 1 }, -14.0f)); //lapels
		b.Box({ 0.09f, 0.16f, -0.168f }, { 0.035f, 0.15f, 0.01f }, o.coat, AxisAngle({ 0, 0, 1 }, 14.0f));
		for (int i = 0; i < 2; ++i) b.Box({ 0.06f, -0.05f - i * 0.11f, -0.165f }, { 0.018f, 0.018f, 0.008f }, dark); //buttons
		if (o.trenchCoat) {
			b.Box({ 0, -0.21f, 0 }, { 0.285f, 0.035f, 0.17f }, M(o.coat.color.r * 0.6f, o.coat.color.g * 0.6f, o.coat.color.b * 0.6f)); //belt
			b.Box({ 0, -0.5f, 0.01f }, { 0.29f, 0.27f, 0.175f }, o.coat);					  //long tails
			b.Box({ 0, 0.33f, 0.05f }, { 0.25f, 0.07f, 0.12f }, o.coat);					  //turned up collar
		}
		else {
			b.Box({ 0, -0.36f, 0 }, { 0.275f, 0.07f, 0.165f }, o.coat);
		}
		build(Part::Torso);

		//head: big round cartoon head with a scowl
		float s = o.headScale;
		b.Sphere({ 0, 0, 0 }, glm::vec3(0.215f, 0.23f, 0.21f) * s, 9, 14, o.skin);
		b.Sphere({ 0, -0.03f * s, -0.205f * s }, glm::vec3(0.05f, 0.045f, 0.06f) * s, 5, 8, o.skin);		//nose
		b.Sphere({ -0.215f * s, 0.0f, 0.0f }, glm::vec3(0.035f, 0.06f, 0.05f) * s, 4, 6, o.skin);		//ears
		b.Sphere({ 0.215f * s, 0.0f, 0.0f }, glm::vec3(0.035f, 0.06f, 0.05f) * s, 4, 6, o.skin);
		for (float side : { -1.0f, 1.0f }) {
			b.Box({ side * 0.075f * s, 0.045f * s, -0.19f * s }, glm::vec3(0.035f, 0.03f, 0.012f) * s, white);		//eye
			b.Box({ side * 0.07f * s, 0.04f * s, -0.2f * s }, glm::vec3(0.015f, 0.018f, 0.008f) * s, dark);		//pupil
			b.Box({ side * 0.08f * s, 0.105f * s, -0.195f * s }, glm::vec3(0.055f, 0.013f, 0.012f) * s, dark,
				AxisAngle({ 0, 0, 1 }, side * 14.0f));																//brow
		}
		b.Box({ 0, -0.12f * s, -0.185f * s }, glm::vec3(0.06f, 0.01f, 0.01f) * s, dark);						//mouth
		if (o.mustache) b.Box({ 0, -0.075f * s, -0.205f * s }, glm::vec3(0.075f, 0.018f, 0.015f) * s, dark);
		b.Box({ 0, -0.16f * s, -0.12f * s }, glm::vec3(0.16f, 0.06f, 0.08f) * s, M(o.skin.color.r * 0.8f, o.skin.color.g * 0.8f, o.skin.color.b * 0.82f)); //stubbly jaw
		build(Part::Head);

		//fedora
		float h = o.bigHat ? 1.18f : 1.0f;
		b.Cylinder({ 0, -0.06f * h, 0 }, 0.32f * h, 0.31f * h, 0.012f, 18, o.hat);
		b.Cylinder({ 0, 0.03f * h, 0 }, 0.2f * h, 0.17f * h, 0.085f * h, 16, o.hat);
		b.Cylinder({ 0, -0.025f * h, 0 }, 0.205f * h, 0.2f * h, 0.022f * h, 16, o.hatBand);
		b.Box({ 0, 0.11f * h, 0 }, glm::vec3(0.04f, 0.012f, 0.13f) * h, M(o.hat.color.r * 0.55f, o.hat.color.g * 0.55f, o.hat.color.b * 0.55f)); //crease
		build(Part::Hat);

		//arms: sleeve, cuff, cartoon mitt
		for (Part upper : { Part::UpperArmL, Part::UpperArmR }) {
			b.Box({ 0, 0, 0 }, GetPartDef(upper).halfExtent, o.coat);
			build(upper);
		}
		for (Part lower : { Part::LowerArmL, Part::LowerArmR }) {
			b.Box({ 0, 0.05f, 0 }, { 0.075f, 0.15f, 0.075f }, o.coat);
			b.Box({ 0, -0.1f, 0 }, { 0.07f, 0.02f, 0.07f }, o.shirt);
			b.Sphere({ 0, -0.17f, 0 }, glm::vec3(0.085f, 0.075f, 0.085f), 5, 8, o.gloves);
			b.Box({ lower == Part::LowerArmL ? 0.07f : -0.07f, -0.15f, -0.03f }, { 0.025f, 0.04f, 0.025f }, o.gloves); //thumb
			build(lower);
		}

		//legs: trousers and big shoes
		for (Part thigh : { Part::ThighL, Part::ThighR }) {
			b.Box({ 0, 0, 0 }, GetPartDef(thigh).halfExtent, o.pants);
			build(thigh);
		}
		for (Part shin : { Part::ShinL, Part::ShinR }) {
			b.Box({ 0, 0.03f, 0 }, { 0.09f, 0.17f, 0.09f }, o.pants);
			b.Box({ 0, -0.165f, -0.045f }, { 0.1f, 0.035f, 0.15f }, o.shoes);
			b.Box({ 0, -0.13f, -0.15f }, { 0.095f, 0.03f, 0.05f }, o.shoes);
			build(shin);
		}

		if (weapon == WeaponModel::Tommy) BuildTommy(b);
		else BuildRevolver(b);
		build(Part::Gun);
		return result;
	}

	void Models::BuildIfNeeded() {
		if (built) return;
		built = true;
		MeshBuilder b;

		BuildRevolver(b);
		revolver = b.Build();
		BuildTommy(b);
		tommy = b.Build();

		//---effects---
		Mat flashCore = Glow(1.0f, 0.95f, 0.6f, 6.0f);
		Mat flashOuter = Glow(1.0f, 0.65f, 0.15f, 4.0f);
		b.Box({ 0, 0, -0.16f }, { 0.03f, 0.03f, 0.16f }, flashCore);
		for (int i = 0; i < 3; ++i) {
			glm::quat r = AxisAngle({ 0, 0, 1 }, i * 60.0f);
			b.Box(r * glm::vec3(0, 0, -0.05f), { 0.13f, 0.02f, 0.05f }, flashOuter, r);
		}
		b.Sphere({ 0, 0, -0.04f }, glm::vec3(0.07f), 4, 6, flashCore);
		muzzleFlash = b.Build();

		b.Box({ 0, 0, -0.5f }, { 0.012f, 0.012f, 0.5f }, Glow(1.0f, 0.9f, 0.55f, 3.0f));
		tracer = b.Build();
		b.Box({ 0, 0, 0 }, glm::vec3(0.025f), Glow(1.0f, 0.75f, 0.3f, 5.0f));
		spark = b.Build();
		b.Box({ 0, 0, 0 }, glm::vec3(0.04f), M(0.55f, 0.55f, 0.55f, 1.0f));
		dust = b.Build();
		b.Sphere({ 0, 0, 0 }, glm::vec3(0.5f), 5, 8, M(0.32f, 0.32f, 0.34f, 1.0f));
		smoke = b.Build();
		b.Box({ 0, 0, 0 }, { 0.02f, 0.02f, 0.07f }, M(0.5f, 0.32f, 0.16f));
		splinter = b.Build();

		//---track and scenery---
		Mat sleeper = M(0.22f, 0.18f, 0.15f, 1.0f);
		for (int i = 0; i < 20; ++i) b.Box({ 0, 0.07f, -i * 0.8f }, { 1.25f, 0.07f, 0.12f }, sleeper);
		tieStrip = b.Build();

		Mat pole = M(0.26f, 0.2f, 0.15f, 1.0f);
		Mat glass = M(0.55f, 0.6f, 0.65f, 0.3f);
		b.Cylinder({ 0, 3.6f, 0 }, 0.13f, 0.1f, 3.6f, 8, pole);
		b.Box({ 0, 6.6f, 0 }, { 0.9f, 0.06f, 0.07f }, pole);
		b.Box({ 0, 6.0f, 0 }, { 0.6f, 0.05f, 0.06f }, pole);
		for (float x : { -0.75f, -0.35f, 0.35f, 0.75f }) b.Cylinder({ x, 6.72f, 0 }, 0.04f, 0.03f, 0.06f, 6, glass);
		telegraphPole = b.Build();

		Mat bark = M(0.25f, 0.2f, 0.16f);
		Mat needles = M(0.12f, 0.24f, 0.14f, 0.9f);
		Mat needlesLight = M(0.16f, 0.3f, 0.16f, 0.9f);
		b.Cylinder({ 0, 0.8f, 0 }, 0.2f, 0.15f, 0.8f, 7, bark);
		b.Cylinder({ 0, 2.2f, 0 }, 1.8f, 0.0f, 1.3f, 9, needles);
		b.Cylinder({ 0, 3.4f, 0 }, 1.35f, 0.0f, 1.1f, 9, needlesLight);
		b.Cylinder({ 0, 4.5f, 0 }, 0.9f, 0.0f, 0.9f, 9, needles);
		tree = b.Build();
		b.Cylinder({ 0, 1.2f, 0 }, 0.28f, 0.2f, 1.2f, 7, bark);
		b.Cylinder({ 0, 3.2f, 0 }, 2.4f, 0.0f, 1.8f, 9, needlesLight);
		b.Cylinder({ 0, 5.0f, 0 }, 1.8f, 0.0f, 1.6f, 9, needles);
		b.Cylinder({ 0, 6.7f, 0 }, 1.2f, 0.0f, 1.3f, 9, needlesLight);
		treeTall = b.Build();

		Mat iron = M(0.12f, 0.12f, 0.13f, 0.5f);
		b.Cylinder({ 0, 2.3f, 0 }, 0.09f, 0.07f, 2.3f, 8, iron);
		b.Box({ -0.45f, 4.55f, 0 }, { 0.5f, 0.04f, 0.04f }, iron);
		b.Box({ -0.9f, 4.3f, 0 }, { 0.16f, 0.2f, 0.16f }, Glow(1.0f, 0.62f, 0.25f, 2.5f));
		b.Box({ -0.9f, 4.53f, 0 }, { 0.2f, 0.04f, 0.2f }, iron);
		b.Box({ 0, 0.15f, 0 }, { 0.25f, 0.15f, 0.25f }, iron);
		lampPost = b.Build();

		b.Cylinder({ 0, 2.2f, 0 }, 0.1f, 0.1f, 2.2f, 8, iron);
		b.Box({ 0, 4.6f, 0 }, { 0.22f, 0.5f, 0.12f }, iron);
		b.Sphere({ 0, 4.85f, -0.13f }, glm::vec3(0.1f), 4, 8, Glow(1.0f, 0.1f, 0.08f, 3.0f));
		b.Sphere({ 0, 4.45f, -0.13f }, glm::vec3(0.1f), 4, 8, Glow(0.15f, 1.0f, 0.3f, 1.2f));
		signalPost = b.Build();

		b.Sphere({ 0, 0, 0 }, glm::vec3(9.0f), 10, 16, Glow(0.92f, 0.92f, 0.86f, 25.0f));
		moon = b.Build();

		//distant buildings: dark blocks with a few lit windows (emissive keeps its colour in the gray world)
		std::mt19937 rng(7);
		std::uniform_real_distribution<float> unit(0.0f, 1.0f);
		for (int variant = 0; variant < 5; ++variant) {
			float w = 6.0f + unit(rng) * 8.0f;
			float d = 6.0f + unit(rng) * 6.0f;
			float hgt = 8.0f + unit(rng) * 22.0f;
			float tone = 0.12f + unit(rng) * 0.08f;
			b.BoxMinMax({ -w * 0.5f, 0, -d * 0.5f }, { w * 0.5f, hgt, d * 0.5f }, M(tone, tone, tone * 1.05f, 1.0f));
			b.BoxMinMax({ -w * 0.5f - 0.2f, hgt, -d * 0.5f - 0.2f }, { w * 0.5f + 0.2f, hgt + 0.5f, d * 0.5f + 0.2f }, M(tone * 0.7f, tone * 0.7f, tone * 0.7f));
			if (unit(rng) > 0.5f) b.BoxMinMax({ -0.4f, hgt + 0.5f, -0.4f }, { 0.4f, hgt + 3.0f, 0.4f }, M(tone * 0.8f, tone * 0.8f, tone * 0.8f)); //water tower / chimney
			Mat lit = Glow(1.0f, 0.78f, 0.35f, 1.4f);
			Mat litCool = Glow(0.55f, 0.75f, 1.0f, 0.9f);
			for (float y = 2.0f; y < hgt - 1.0f; y += 2.6f) {
				for (float x = -w * 0.5f + 1.2f; x < w * 0.5f - 0.8f; x += 1.8f) {
					float roll = unit(rng);
					if (roll > 0.72f) {
						//windows on both long faces
						for (float face : { -1.0f, 1.0f })
							b.Box({ x, y, face * (d * 0.5f + 0.02f) }, { 0.45f, 0.6f, 0.03f }, roll > 0.95f ? litCool : lit);
					}
				}
			}
			buildings.push_back(b.Build());
		}

		//low bridge: steel truss over both tracks, beam bottom at roof height + 1.6 (duck!)
		Mat girder = M(0.2f, 0.2f, 0.22f, 0.6f);
		for (float x : { -8.6f, 8.6f }) {
			b.BoxMinMax({ x - 0.35f, 0, -0.35f }, { x + 0.35f, 6.4f, 0.35f }, girder);
			for (float y = 0.8f; y < 6.0f; y += 1.2f)
				b.Box({ x, y, 0 }, { 0.5f, 0.05f, 0.05f }, girder, AxisAngle({ 0, 0, 1 }, 35.0f));
		}
		b.BoxMinMax({ -9.0f, 5.6f, -0.4f }, { 9.0f, 6.4f, 0.4f }, girder);
		b.BoxMinMax({ -9.0f, 6.4f, -0.5f }, { 9.0f, 6.6f, 0.5f }, M(0.15f, 0.15f, 0.16f));
		for (float x = -8.0f; x <= 8.0f; x += 1.0f)
			b.Box({ x, 6.0f, -0.42f }, { 0.04f, 0.35f, 0.03f }, M(0.3f, 0.3f, 0.32f), AxisAngle({ 0, 0, 1 }, 40.0f));
		//hazard stripes on the beam face (yellow and black: gray bands until the red lamps reveal them)
		for (float x = -8.7f; x <= 8.7f; x += 0.6f)
			b.Box({ x, 5.75f, -0.42f }, { 0.15f, 0.12f, 0.02f }, M(0.85f, 0.7f, 0.1f, 0.6f), AxisAngle({ 0, 0, 1 }, 45.0f));
		for (float x : { -2.5f, 2.5f, 5.0f })
			b.Sphere({ x, 5.45f, 0 }, glm::vec3(0.12f), 4, 8, Glow(1.0f, 0.12f, 0.08f, 4.0f));
		gantry = b.Build();

		//tunnel: stone portals and a long low tube through a hill. ceiling at roof height + 1.0: only lying flat fits
		Mat stone = M(0.32f, 0.31f, 0.3f, 1.0f);
		Mat stoneDark = M(0.2f, 0.2f, 0.2f, 1.0f);
		Mat hill = M(0.1f, 0.12f, 0.1f, 1.0f);
		const float L = TunnelLength;
		const float top = 5.0f;
		for (float face : { 0.0f, L }) {
			float z0 = face == 0.0f ? -1.0f : L, z1 = z0 + 1.0f;
			b.BoxMinMax({ -18.0f, 0, z0 }, { -9.2f, 12.0f, z1 }, stone);
			b.BoxMinMax({ 9.2f, 0, z0 }, { 18.0f, 12.0f, z1 }, stone);
			b.BoxMinMax({ -9.2f, top, z0 }, { 9.2f, 12.0f, z1 }, stone);
			//voussoirs round the opening + a keystone
			for (float x = -9.0f; x <= 9.0f; x += 1.5f)
				b.BoxMinMax({ x - 0.05f, top, z0 - 0.08f }, { x + 0.05f, top + 1.0f, z0 }, stoneDark);
			b.BoxMinMax({ -9.4f, top + 1.0f, z0 - 0.1f }, { 9.4f, top + 1.15f, z0 }, stoneDark);
			b.BoxMinMax({ -0.5f, top, z0 - 0.15f }, { 0.5f, top + 1.4f, z0 }, M(0.4f, 0.39f, 0.37f, 1.0f));
			for (float y = 1.5f; y < 12.0f; y += 1.5f) {
				b.BoxMinMax({ -18.0f, y - 0.04f, z0 - 0.05f }, { -9.2f, y + 0.04f, z0 }, stoneDark);
				b.BoxMinMax({ 9.2f, y - 0.04f, z0 - 0.05f }, { 18.0f, y + 0.04f, z0 }, stoneDark);
			}
		}
		b.BoxMinMax({ -9.2f, top, 0 }, { 9.2f, top + 0.6f, L }, stoneDark);
		b.BoxMinMax({ -9.8f, 0, 0 }, { -9.2f, top + 0.6f, L }, stoneDark);
		b.BoxMinMax({ 9.2f, 0, 0 }, { 9.8f, top + 0.6f, L }, stoneDark);
		b.BoxMinMax({ -30.0f, top + 0.6f, -0.5f }, { 30.0f, 13.0f, L + 0.5f }, hill);
		for (float side : { -1.0f, 1.0f })
			b.Box({ side * 32.0f, 6.0f, L * 0.5f }, { 6.0f, 9.0f, L * 0.5f + 0.5f }, hill, AxisAngle({ 0, 0, 1 }, side * 35.0f));
		//soot streaks on the ceiling
		for (float z = 3.0f; z < L; z += 6.0f) b.BoxMinMax({ -1.0f, top - 0.02f, z - 1.5f }, { 1.0f, top, z + 1.5f }, M(0.06f, 0.06f, 0.06f));
		//caged work lamps hanging from the ceiling (their light is added by the scenery)
		for (float z = 6.0f; z < L; z += 14.0f) {
			b.Box({ -4.2f, top - 0.18f, z }, { 0.1f, 0.12f, 0.1f }, Glow(1.0f, 0.55f, 0.2f, 2.5f));
			b.Box({ 3.3f, top - 0.18f, z + 7.0f }, { 0.1f, 0.12f, 0.1f }, Glow(1.0f, 0.55f, 0.2f, 2.5f));
		}
		tunnel = b.Build();

		//props
		Mat plank = M(0.5f, 0.36f, 0.2f);
		Mat plankDark = M(0.36f, 0.25f, 0.14f);
		b.Box({ 0, 0, 0 }, glm::vec3(0.4f), plank);
		for (float y : { -0.36f, 0.36f })
			for (float z : { -0.36f, 0.36f })
				b.Box({ 0, y, z }, { 0.42f, 0.05f, 0.05f }, plankDark);
		for (float x : { -0.36f, 0.36f })
			for (float z : { -0.36f, 0.36f })
				b.Box({ x, 0, z }, { 0.05f, 0.42f, 0.05f }, plankDark);
		b.Box({ 0, 0, -0.405f }, { 0.3f, 0.04f, 0.01f }, plankDark, AxisAngle({ 0, 0, 1 }, 45.0f));
		crate = b.Build();
		Mat barrelWood = M(0.42f, 0.28f, 0.16f);
		b.Cylinder({ 0, 0, 0 }, 0.32f, 0.32f, 0.45f, 12, barrelWood);
		for (float y : { -0.3f, 0.3f }) b.Cylinder({ 0, y, 0 }, 0.335f, 0.335f, 0.04f, 12, iron);
		barrel = b.Build();
	}
}

namespace noir {
	const CharacterModels& Models::CharacterLook(const std::string& key, const Outfit& outfit, WeaponModel weapon) {
		auto it = characterCache.find(key);
		if (it != characterCache.end()) return it->second;
		return characterCache.emplace(key, BuildCharacter(outfit, weapon)).first->second;
	}
}
