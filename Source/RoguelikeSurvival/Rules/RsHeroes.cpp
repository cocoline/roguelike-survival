#include "RsLowPoly.h"

// Héros, accessoires et forgeron. Le visage regarde +X ; les couvre-chefs sont modelés autour d'une tête de rayon 27
// centrée sur l'origine, puis agrandis avec elle.
namespace rs::models
{
namespace
{
constexpr uint32_t kWood = 0x8a5a32, kSteel = 0xc9d2dc, kGold = 0xf5c542, kDark = 0x22222c, kWhite = 0xffffff, kBone = 0xf2ead6;
constexpr float kHeadScale = 1.24f;
constexpr float kSides[2] = {-1.f, 1.f};

float F(int i) { return static_cast<float>(i); }
Vec2 Turn(int i, int n) { return Vec2::FromAngle(2 * kPi * F(i) / F(n)); }

void Star(Mesh& m, Vec3 at, float r, float depth, uint32_t color)
{
	for (int i = 0; i < 10; ++i)
	{
		const auto corner = [&](int k) { const float a = kPi * F(k) / 5, q = k % 2 ? r * .45f : r; return at + Vec3{0, std::sin(a) * q, std::cos(a) * q}; };
		m.Leaf(at + Vec3{depth, 0, 0}, corner(i), corner(i + 1), color);
		m.Leaf(at - Vec3{depth, 0, 0}, corner(i), corner(i + 1), Shade(color, .85f));
	}
}
void Horns(Mesh& m, Vec3 at, float gap, float len, uint32_t color)
{
	for (const float s : kSides)
	{
		const Vec3 a = at + Vec3{0, s * gap, 0};
		m.Path({a, a + Vec3{-len * .06f, s * len * .36f, len * .12f}, a + Vec3{-len * .04f, s * len * .58f, len * .45f}, a + Vec3{len * .1f, s * len * .5f, len * .95f}}, len * .2f, .5f, 6, color);
	}
}
void Crown(Mesh& m, Vec3 at, float r, uint32_t color, uint32_t gem)
{
	m.Lathe(at, {{r, 0}, {r * 1.08f, 3}, {r * 1.04f, 9}, {r * .85f, 9}}, 10, color);
	for (int i = 0; i < 5; ++i)
	{
		const Vec2 d = Turn(i, 5) * r;
		m.Cone(at + Vec3{d.x, d.y, 8}, r * .27f, r * .62f, 4, color);
		m.Ball(at + Vec3{d.x, d.y, 9 + r * .66f}, {r * .12f, r * .12f, r * .12f}, gem);
	}
}
void Feathered(Mesh& m, Vec3 root, float span, float height, uint32_t color, int feathers)
{
	// Deux rangées : grandes rémiges, puis duvet plus clair devant.
	for (const float s : kSides)
	{
		for (int i = 0; i < feathers; ++i)
		{
			const float t = F(i) / F(feathers - 1), a = 1.05f - 1.75f * t, l = span * (1.f - .38f * t);
			const Vec3 tip = root + Vec3{-span * .22f, s * std::cos(a) * l, std::sin(a) * l * height / span};
			const Vec3 mid = root + (tip - root) * .55f, wide{0, s * std::sin(a) * span * .1f, -std::cos(a) * span * .1f};
			m.Leaf(root, mid + wide, tip, i % 2 ? Shade(color, .86f) : color);
			m.Leaf(root, tip, mid - wide, i % 2 ? Shade(color, .86f) : color);
		}
		for (int i = 0; i < 3; ++i)
		{
			const float a = .8f - .7f * F(i), l = span * .5f;
			m.Leaf(root + Vec3{3, 0, 0}, root + Vec3{-3, s * std::cos(a) * l, std::sin(a) * l}, root + Vec3{-2, s * std::cos(a - .5f) * l * .8f, std::sin(a - .5f) * l * .8f}, Shade(color, 1.14f));
		}
	}
}
void BatWings(Mesh& m, Vec3 root, float span, float height, uint32_t color, uint32_t bone)
{
	for (const float s : kSides)
	{
		const Vec3 wrist = root + Vec3{-6, s * span * .45f, height};
		const Vec3 tips[4] = {root + Vec3{-14, s * span, height * .55f}, root + Vec3{-16, s * span * .82f, -height * .25f}, root + Vec3{-14, s * span * .5f, -height * .5f}, root + Vec3{0, s * 4, -height * .3f}};
		m.Tube(root, wrist, 5, 4, 5, bone);
		for (int i = 0; i < 3; ++i)
		{
			const Vec3 dip = (tips[i] + tips[i + 1]) * .5f + (wrist - (tips[i] + tips[i + 1]) * .5f) * .22f;
			m.Leaf(wrist, tips[i], dip, i % 2 ? Shade(color, .85f) : color);
			m.Leaf(wrist, dip, tips[i + 1], i % 2 ? Shade(color, .85f) : color);
			m.Tube(wrist, tips[i], 3, .5f, 4, bone);
		}
		m.Leaf(root, wrist, tips[3], Shade(color, .85f));
		m.Cone(wrist, 4, 14, 4, bone);
	}
}

Mesh HeadGear(const HeroLook& k)
{
	Mesh m;
	const std::string& g = k.head;
	const uint32_t p = k.primary, a = k.accent, q = k.secondary;
	if (g == "helmet")
	{
		m.Lathe({-3, 0, -6}, {{30, 0}, {32, 8}, {31, 20}, {24, 32}, {11, 39}, {0, 41}}, 10, kSteel);
		m.Lathe({-3, 0, 2}, {{32, 0}, {34.5f, 3}, {32, 7}}, 10, a);
		m.Block({29, 0, -1}, {6, 6, 24}, 2, a);
		for (const float s : kSides) m.Block({13, s * 28, -12}, {20, 6, 22}, 2.5f, kSteel, .9f);
	}
	else if (g == "hood")
	{
		m.Ball({8, 0, 14}, {23, 27, 17}, 0x9a5a34, .06f, 4);
		m.Ball({-9, 0, 3}, {28, 34, 34}, p, 0, 1, true);
		m.Path({{-22, 0, 22}, {-42, 0, 22}, {-54, 0, 8}}, 17, 1, 6, p);
		m.Lathe({-4, 0, -33}, {{35, 0}, {31, 8}, {24, 14}}, 9, q);
		m.Leaf({4, 24, 14}, {-14, 40, 44}, {-10, 32, 14}, a);
	}
	else if (g == "wizard")
	{
		m.Ball({-9, 0, -2}, {25, 30, 26}, 0x3a2018, .08f, 6);
		m.Lathe({0, 0, 12}, {{27, 0}, {52, 1}, {50, 5}, {29, 8}}, 11, q);
		m.Lathe({0, 0, 17}, {{29.5f, 0}, {28.5f, 9}}, 9, a);
		m.Path({{0, 0, 22}, {-2, 0, 40}, {-10, 0, 58}, {-28, 0, 66}, {-40, 0, 58}}, 28, 2, 8, p);
		Star(m, {-41, 0, 57}, 8, 4, a);
	}
	else if (g == "crownice")
	{
		const uint32_t hair = 0xeef4ff;
		m.Ball({-8, 0, 5}, {28, 32, 28}, hair, 0, 1, true);
		for (const float s : kSides) m.Path({{6, s * 27, 6}, {4, s * 33, -14}, {0, s * 30, -40}}, 9, 2, 6, hair);
		m.Path({{-26, 0, 4}, {-38, 0, -16}, {-32, 0, -44}, {-38, 0, -66}}, 13, 3, 6, hair);
		for (int i = -2; i <= 2; ++i) m.Cone({16.f - 2 * std::fabs(F(i)), F(i) * 10, 20}, 6, 30.f - 7 * std::fabs(F(i)), 4, i % 2 ? 0x6cc8f4 : 0xa8ecff);
	}
	else if (g == "ninja")
	{
		m.Ball({-1, 0, 1}, {29.5f, 30, 30}, p, 0, 1, true);
		m.Ball({9, 0, 2}, {23, 25, 9}, k.skin, 0, 1, true);
		m.Lathe({-1, 0, 12}, {{29, 0}, {31.5f, 2}, {30, 10}, {27, 12}}, 10, a);
		m.Block({29, 0, 18}, {5, 20, 9}, 1.5f, kSteel);
		for (const float s : kSides) m.Path({{-26, s * 3, 16}, {-44, s * 14, 20}, {-68, s * 12, 6}}, 6, 2, 4, a);
	}
	else if (g == "skullhood")
	{
		m.Ball({-8, 0, 2}, {30, 34, 35}, p, 0, 1, true);
		m.Lathe({-4, 0, -34}, {{38, 0}, {31, 9}, {25, 15}}, 9, Shade(p, .78f));
		m.Ball({9, 0, 24}, {19, 17, 14}, kBone);
		for (const float s : kSides) m.Ball({25, s * 7, 25}, {5, 5, 5}, kDark);
		Horns(m, {0, 0, 20}, 21, 32, kBone);
		for (const float s : kSides) m.Path({{17, s * 19, 8}, {20, s * 21, -12}, {15, s * 19, -32}}, 6, 1, 5, 0x9a8ac0);
	}
	else if (g == "viking")
	{
		m.Lathe({-1, 0, 4}, {{31, 0}, {31, 8}, {24, 20}, {10, 28}, {0, 29}}, 9, kSteel);
		m.Lathe({-1, 0, 2}, {{32, 0}, {34, 3}, {33, 9}, {30, 10}}, 10, a);
		m.Block({0, 0, 24}, {56, 6, 16}, 2, a, .5f);
		Horns(m, {0, 0, 10}, 29, 38, kBone);
		for (const float s : kSides) m.Path({{12, s * 23, -4}, {14, s * 25, -26}, {16, s * 20, -46}}, 7, 3, 5, 0xc96a2a);
	}
	else if (g == "ribbon")
	{
		const uint32_t hair = 0x6a4030;
		m.Ball({-7, 0, 5}, {29, 32, 28}, hair, 0, 1, true);
		m.Ball({14, 0, 18}, {14, 22, 10}, hair);
		for (const float s : kSides)
		{
			m.Ball({-8, s * 25, 25}, {15, 14, 15}, hair);
			m.Path({{-12, s * 34, 26}, {-34, s * 50, 18}, {-52, s * 44, -8}, {-70, s * 54, -20}}, 5, 1, 4, a);
			m.Ball({-9, s * 33, 24}, {6, 5, 6}, a);
		}
	}
	else if (g == "goggles")
	{
		const uint32_t hair = 0xd8622a;
		m.Ball({-7, 0, 5}, {28, 31, 27}, hair, .05f, 5);
		for (int i = 0; i < 7; ++i) { const float t = F(i) - 3; m.Path({{4 - std::fabs(t) * 4, t * 7, 20}, {2 - std::fabs(t) * 6, t * 10, 34}, {12 - std::fabs(t) * 8, t * 13, 48 - std::fabs(t) * 5}}, 8, 0, 4, hair); }
		m.Lathe({-1, 0, 11}, {{29, 0}, {31, 2}, {31, 8}, {29, 10}}, 10, kDark);
		for (const float s : kSides) { m.Tube({22, s * 12, 17}, {33, s * 13, 19}, 11, 11, 8, kGold); m.Tube({30, s * 13, 19}, {35, s * 13, 19}, 8, 8, 8, 0x7ae4ff); }
	}
	else if (g == "star")
	{
		const uint32_t hair = 0xe6dcff;
		m.Ball({-7, 0, 5}, {29, 33, 29}, hair, 0, 1, true);
		m.Ball({13, 6, 17}, {15, 20, 11}, hair);
		for (const float s : kSides) m.Path({{-6, s * 26, 6}, {-10, s * 36, -14}, {-14, s * 30, -38}, {-8, s * 36, -56}}, 11, 2, 6, hair);
		m.Lathe({-1, 0, 14}, {{30, 0}, {32, 2}, {30, 6}}, 10, a);
		Star(m, {31, 0, 19}, 11, 4, a);
	}
	return m;
}

/** Ornement propre au skin ; body = attaché au corps plutôt qu'à la tête. */
bool OnBody(const std::string& f) { return f == "wings" || f == "spikes" || f == "aura"; }
Mesh Feature(const HeroLook& k)
{
	Mesh m;
	const std::string& f = k.feature;
	const uint32_t a = k.accent;
	if (f == "horns") Horns(m, {2, 0, 18}, 22, 34, a);
	else if (f == "crown") Crown(m, {-2, 0, 24}, 25, kGold, a);
	else if (f == "halo") { Mesh r; r.Ring(23, 31, 0, 5, 2 * kPi, 16, 0xffe88a); m.Append(r, {-4, 0, 52}, 0, 1, .15f); }
	else if (f == "plume") { for (int i = 0; i < 3; ++i) m.Path({{-4, 0, 28}, {-14.f - 5 * F(i), 0, 58.f - 7 * F(i)}, {-38.f - 7 * F(i), 0, 56.f - 17 * F(i)}, {-50.f - 3 * F(i), 0, 36.f - 19 * F(i)}}, 7, 1, 5, i % 2 ? Shade(a, .82f) : a); }
	else if (f == "feather") { m.Leaf({-6, 24, 12}, {-24, 36, 58}, {-28, 34, 24}, a); m.Leaf({-6, 24, 12}, {4, 34, 40}, {-24, 36, 58}, Shade(a, 1.2f)); m.Leaf({-12, 24, 8}, {-44, 36, 36}, {-34, 32, 10}, Shade(a, .75f)); }
	else if (f == "mask") { m.Ball({9, 0, -8}, {23, 24, 16}, a); m.Block({29, 0, -9}, {7, 16, 8}, 2, Shade(a, .7f)); }
	else if (f == "ears") { for (const float s : kSides) { m.Cone({-2, s * 19, 17}, 11, 30, 4, a); m.Cone({3, s * 19, 19}, 6, 20, 4, 0xffb8c0); } }
	else if (f == "flower") { for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5) * 10; m.Ball({8 + d.x, 28, 16 + d.y}, {7, 4, 7}, a); } m.Ball({8, 31, 16}, {5, 4, 5}, kGold); }
	else if (f == "antlers") { for (const float s : kSides) { m.Path({{0, s * 14, 20}, {-4, s * 28, 36}, {-2, s * 34, 62}}, 5, 1, 5, 0xa87848); m.Path({{-4, s * 26, 34}, {8, s * 38, 44}, {12, s * 40, 56}}, 4, .5f, 4, 0xa87848); m.Path({{-3, s * 31, 48}, {-14, s * 46, 60}}, 3.5f, .5f, 4, 0xa87848); } }
	else if (f == "beard") { m.Ball({14, 0, -16}, {18, 22, 13}, a); m.Path({{20, 0, -16}, {24, 0, -34}, {19, 0, -52}}, 15, 2, 7, a); for (const float s : kSides) m.Path({{27, s * 2, -8}, {28, s * 13, -11}, {24, s * 22, -4}}, 5, 1, 4, Shade(a, 1.15f)); }
	else if (f == "goggles" || f == "monocle") { for (const float s : kSides) if (f == "goggles" || s > 0) { m.Tube({21, s * 11, 1}, {33, s * 12, 1}, 11, 11, 9, kGold); m.Tube({30, s * 12, 1}, {35, s * 12, 1}, 8, 8, 9, a); } }
	else if (f == "turban") { m.Ball({-2, 0, 18}, {33, 36, 19}, a, 0, 1, true); m.Ball({-4, 0, 30}, {22, 24, 15}, Shade(a, 1.12f)); m.Ball({30, 0, 20}, {5, 7, 9}, k.secondary); m.Leaf({28, 0, 26}, {22, 8, 58}, {20, -4, 46}, kWhite); }
	else if (f == "straw") { m.Lathe({0, 0, 11}, {{30, 0}, {56, -3}, {54, 1}, {22, 18}, {0, 27}}, 12, 0xe8c670); m.Lathe({0, 0, 15}, {{42, 0}, {34, 5}}, 12, a); }
	else if (f == "skull" || f == "plague")
	{
		m.Ball({14, 0, 2}, {20, 24, 23}, kBone, 0, 1, true);
		for (const float s : kSides) m.Ball({31, s * 9, 3}, {4, 7, 8}, kDark);
		if (f == "plague") m.Path({{30, 0, -4}, {52, 0, -8}, {68, 0, -24}}, 10, 1, 6, kBone);
		else m.Block({30, 0, -14}, {8, 20, 6}, 1.5f, kDark);
	}
	else if (f == "eyepatch") { m.Ball({28, 11, 1}, {4, 9, 10}, kDark); m.Lathe({0, 0, 5}, {{28, 0}, {29.5f, 2}, {28, 5}}, 10, kDark); }
	else if (f == "helmet") { m.Ball({-3, 0, 8}, {35, 36, 30}, a, 0, 1, true); m.Lathe({-2, 0, 5}, {{36, 0}, {39, 2}, {36, 6}}, 12, Shade(a, .7f)); m.Ball({12, 0, 6}, {25, 28, 11}, 0x8ae8ff); }
	else if (f == "antenna") { m.Path({{0, 0, 26}, {-4, 0, 42}, {2, 0, 58}}, 3, 2, 5, kSteel); m.Ball({3, 0, 62}, {8, 8, 8}, a, 0, 1, true); }
	else if (f == "ring") { Mesh r; r.Ring(42, 58, 0, 3, 2 * kPi, 20, a); r.Ring(62, 66, 0, 3, 2 * kPi, 20, Shade(a, .8f)); m.Append(r, {}, 0, 1, .3f); }
	else if (f == "spikes") { for (const float s : kSides) for (int i = 0; i < 3; ++i) m.Path({{F(i - 1) * 9, s * 30, 92}, {F(i - 1) * 16, s * 44, 104}, {F(i - 1) * 20, s * (52.f - 3 * F(i)), 122}}, 8, 0, 5, a); }
	else if (f == "wings") Feathered(m, {-18, 0, 78}, 82, 78, a, 5);
	else if (f == "aura") { for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 54; const float z = 62.f + (i % 2 ? 38.f : 0.f); m.Cone({d.x, d.y, z}, 7, 13, 4, a); m.Cone({d.x, d.y, z - 9}, 0, 9, 4, Shade(a, .8f), 7); } }
	return m;
}

Mesh Hat(const std::string& h, uint32_t c)
{
	Mesh m;
	if (h == "cap") { m.Ball({-3, 0, 14}, {31, 33, 22}, c, 0, 1, true); m.Block({30, 0, 10}, {32, 42, 5}, 2, Shade(c, .8f), .9f); m.Ball({-3, 0, 36}, {5, 5, 4}, kWhite); }
	else if (h == "band") { m.Lathe({0, 0, 6}, {{28, 0}, {30, 2}, {30, 9}, {28, 11}}, 11, c); for (const float s : kSides) m.Path({{-27, 0, 11}, {-42, s * 10, 8}, {-54, s * 16, -8}}, 5, 2, 4, c); }
	else if (h == "straw") { m.Lathe({0, 0, 10}, {{29, 0}, {56, 2}, {55, 5}, {30, 7}, {27, 20}, {18, 26}, {0, 27}}, 12, c); m.Lathe({0, 0, 17}, {{31.5f, 0}, {30, 8}}, 12, 0xc84a3a); }
	else if (h == "miner") { m.Ball({-2, 0, 11}, {33, 35, 26}, c, 0, 1, true); m.Lathe({0, 0, 8}, {{34, 0}, {40, 1}, {38, 4}, {33, 6}}, 12, Shade(c, .82f)); m.Tube({26, 0, 22}, {38, 0, 23}, 10, 11, 9, 0x5a606a); m.Tube({36, 0, 23}, {40, 0, 23}, 9, 9, 9, 0xfff6b0); }
	else if (h == "fox")
	{
		m.Ball({10, 0, 0}, {23, 28, 24}, c, 0, 1, true); m.Path({{26, 0, -8}, {46, 0, -14}}, 11, 4, 6, kWhite); m.Ball({47, 0, -13}, {5, 5, 4}, kDark);
		for (const float s : kSides) { m.Cone({6, s * 20, 16}, 11, 30, 4, c); m.Cone({11, s * 20, 18}, 6, 18, 4, kDark); m.Ball({31, s * 11, 4}, {4, 7, 4}, kDark); }
	}
	else if (h == "tophat") { m.Lathe({0, 0, 14}, {{27, 0}, {42, 2}, {42, 5}, {26, 6}, {25, 28}, {30, 50}, {0, 51}}, 12, c); m.Lathe({0, 0, 21}, {{26.8f, 0}, {26.6f, 9}}, 12, 0xc83a4a); }
	else if (h == "elf") { m.Lathe({0, 0, 6}, {{31, 0}, {35, 4}, {32, 11}}, 10, kWhite); m.Path({{0, 0, 14}, {-4, 0, 34}, {-22, 0, 50}, {-42, 0, 40}}, 30, 3, 8, c); m.Ball({-45, 0, 37}, {9, 9, 9}, kWhite, 0, 1, true); }
	else if (h == "horned") { m.Lathe({-1, 0, 4}, {{32, 0}, {33, 8}, {26, 22}, {0, 32}}, 9, c); m.Lathe({-1, 0, 3}, {{33, 0}, {35, 3}, {33, 7}}, 9, kGold); Horns(m, {0, 0, 14}, 29, 44, kBone); }
	else if (h == "crystalcrown") { m.Lathe({0, 0, 12}, {{30, 0}, {31, 6}, {28, 6}}, 10, kGold); for (int i = 0; i < 8; ++i) { const Vec2 d = Turn(i, 8); m.Path({{d.x * 27, d.y * 27, 15}, {d.x * 34, d.y * 34, i % 2 ? 30.f : 38.f}, {d.x * 36, d.y * 36, i % 2 ? 40.f : 58.f}}, 8, 0, 4, i % 2 ? Shade(c, .8f) : c); } }
	else if (h == "darkhalo") { Mesh r; r.Ring(26, 37, 0, 6, 2 * kPi, 14, c); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 36; r.Tube({d.x, d.y, 3}, {d.x * 1.45f, d.y * 1.45f, 12}, 5, 0, 4, 0x2a1038); } m.Append(r, {-6, 0, 50}, 0, 1, .25f); }
	return m;
}
/** Origine au milieu du dos. */
Mesh Back(const std::string& b, uint32_t c)
{
	Mesh m;
	if (b == "cape")
	{
		const Vec3 row[3][3] = {{{2, -20, 22}, {0, 0, 24}, {2, 20, 22}}, {{-14, -30, -18}, {-20, 0, -20}, {-14, 30, -18}}, {{-30, -38, -58}, {-34, 0, -64}, {-30, 38, -58}}};
		for (int r = 0; r < 2; ++r) for (int i = 0; i < 2; ++i) { const uint32_t t = i ? Shade(c, .84f) : c; m.Leaf(row[r][i], row[r][i + 1], row[r + 1][i + 1], t); m.Leaf(row[r][i], row[r + 1][i + 1], row[r + 1][i], t); }
		for (const float s : kSides) m.Ball({4, s * 20, 23}, {6, 6, 6}, kGold);
	}
	else if (b == "backpack") { m.Block({-16, 0, -2}, {30, 46, 48}, 7, c, .9f); m.Block({-33, 0, -10}, {10, 28, 22}, 4, Shade(c, .75f)); m.Tube({-16, -29, 28}, {-16, 29, 28}, 10, 10, 8, 0xe6d6ac); m.Block({-33, 0, 8}, {6, 12, 8}, 2, kGold); }
	else if (b == "quiver") { m.Tube({-10, 16, -30}, {-10, -14, 26}, 10, 13, 8, c); m.Tube({-10, -11, 20}, {-10, -14, 27}, 14, 14.5f, 8, kGold); for (int i = 0; i < 3; ++i) { const float x = -16.f + 6 * F(i); m.Tube({x, -13, 24}, {x, -26, 50}, 2, 2, 4, kWood); m.Leaf({x, -23, 44}, {x + 6, -31, 58}, {x, -30, 60}, i % 2 ? 0xe04a4a : kWhite); m.Leaf({x, -23, 44}, {x - 6, -31, 58}, {x, -30, 60}, i % 2 ? 0xe04a4a : kWhite); } }
	else if (b == "shield") { m.Tube({-2, 0, 0}, {-10, 0, 0}, 41, 40, 10, kGold); m.Tube({-8, 0, 0}, {-15, 0, 0}, 35, 30, 10, c); m.Ball({-16, 0, 0}, {8, 11, 11}, kGold); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 37; m.Ball({-11, d.x, d.y}, {3, 4, 4}, kWhite); } }
	else if (b == "shell") { m.Ball({-5, 0, 0}, {15, 40, 46}, 0xe8d8a0, 0, 1, true); m.Ball({-9, 0, 0}, {24, 36, 42}, c, 0, 1, true); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 23; m.Ball({-22, d.x, d.y}, {9, 9, 9}, Shade(c, .75f)); } m.Ball({-29, 0, 0}, {6, 11, 11}, Shade(c, .75f)); }
	else if (b == "jetpack") { for (const float s : kSides) { m.Lathe({-14, s * 17, -26}, {{9, -6}, {13, 0}, {14, 10}, {14, 38}, {8, 52}, {0, 56}}, 9, c); m.Lathe({-14, s * 17, 6}, {{14.6f, 0}, {14.6f, 7}}, 9, 0xe0483a); m.Lathe({-14, s * 17, -58}, {{0, 0}, {7, 14}, {9, 26}}, 6, 0xffa02a); m.Lathe({-14, s * 17, -46}, {{0, 0}, {5, 16}}, 5, 0xffee7a); } m.Block({-10, 0, 0}, {10, 26, 20}, 3, 0x4a505a); }
	else if (b == "butterfly") { for (const float s : kSides) { const Vec3 o{-2, s * 4, 0}, p1{-14, s * 40, 66}, p2{-20, s * 84, 58}, p3{-16, s * 78, 14}, p4{-12, s * 30, -4}, q1{-16, s * 66, -18}, q2{-16, s * 46, -52}, q3{-8, s * 14, -30}; m.Leaf(o, p1, p2, c); m.Leaf(o, p2, p3, Shade(c, 1.15f)); m.Leaf(o, p3, p4, c); m.Leaf(o, p4, q1, Shade(c, .75f)); m.Leaf(o, q1, q2, Shade(c, .62f)); m.Leaf(o, q2, q3, Shade(c, .75f)); m.Ball({-17, s * 62, 42}, {3, 10, 10}, 0xffe07a); m.Ball({-14, s * 44, -28}, {3, 7, 7}, 0xffe07a); } }
	else if (b == "demonwings") BatWings(m, {-2, 0, 0}, 108, 58, c, Shade(c, .55f));
	else if (b == "angelwings") Feathered(m, {-2, 0, -4}, 108, 104, c, 7);
	return m;
}
/** Bijoux centrés sur l'origine, face vers +X. */
Mesh Jewel(const std::string& j, uint32_t c)
{
	Mesh m;
	if (j == "ring") { Mesh r; r.Ring(8, 12, -3, 6, 2 * kPi, 14, c); m.Append(r, {}, 0, 1, kPi / 2); m.Ball({0, 0, 14}, {5, 6, 6}, 0x7ae4ff); }
	else if (j == "necklace") { for (int i = -3; i <= 3; ++i) { const float t = F(i); m.Cone({-std::fabs(t) * 1.5f, t * 7, t * t * 1.6f - 17}, 0, 15, 4, c, 4.5f); m.Ball({-std::fabs(t) * 1.5f, t * 7, t * t * 1.6f}, {3, 3.5f, 3}, kWood); } }
	else if (j == "leaf") { m.Leaf({0, 0, -14}, {2, 10, 2}, {0, 0, 16}, c); m.Leaf({0, 0, -14}, {0, 0, 16}, {2, -10, 2}, Shade(c, .82f)); m.Tube({1, 0, -20}, {2, 0, 12}, 1.4f, .6f, 4, kGold); }
	else if (j == "watch") { m.Tube({-3, 0, 0}, {3, 0, 0}, 12, 12, 12, c); m.Tube({3, 0, 0}, {4, 0, 0}, 9, 9, 12, 0xfff8e8); m.Box({5, 0, 3}, {1, 2, 7}, kDark); m.Box({5, 2.5f, 0}, {1, 6, 2}, kDark); m.Tube({0, 0, 12}, {0, 0, 17}, 3, 3, 6, c); m.Path({{0, 0, 17}, {0, 8, 23}, {0, 18, 20}}, 1.2f, 1.2f, 4, c); }
	else if (j == "amulet") { m.Tube({-2, 0, 0}, {2, 0, 0}, 13, 13, 8, kGold); m.Ball({3, 0, 0}, {5, 9, 10}, c); for (const float s : kSides) m.Path({{0, s * 8, 10}, {-3, s * 16, 22}}, 1.5f, 1.5f, 4, kGold); }
	else if (j == "orbpet") { m.Ball({}, {15, 15, 15}, c, 0, 1, true); for (const float s : kSides) { m.Ball({13, s * 5, 2}, {3, 3, 4.5f}, kDark); } Mesh r; r.Ring(20, 24, -1, 2, 2 * kPi, 14, kGold); m.Append(r, {}, 0, 1, .4f); }
	else if (j == "clover") { for (int i = 0; i < 4; ++i) { const float a = kPi / 2 * F(i) + kPi / 4; for (const float s : kSides) m.Ball({0, std::cos(a + s * .35f) * 9, std::sin(a + s * .35f) * 9}, {3.5f, 5, 5}, i % 2 ? Shade(c, .85f) : c); } m.Path({{0, 0, 0}, {0, 2, -10}, {0, 7, -18}}, 1.8f, 1.2f, 4, Shade(c, .65f)); }
	else if (j == "eye") { m.Ball({}, {16, 16, 16}, 0xfff4e0, 0, 1, true); m.Ball({9, 0, 0}, {8, 10, 11}, c, 0, 1, true); m.Ball({16, 0, 0}, {2.5f, 2.5f, 7}, kDark); }
	else if (j == "fairy") { m.Ball({0, 0, 6}, {7, 7, 7}, 0xffe0c8); m.Lathe({0, 0, -10}, {{7, 0}, {4, 10}, {2, 14}}, 7, c); for (const float s : kSides) { m.Leaf({-3, 0, 2}, {-8, s * 22, 18}, {-7, s * 20, 0}, 0xd8f8ff); m.Leaf({-3, 0, 0}, {-7, s * 18, -2}, {-6, s * 12, -14}, 0xb8ecff); } m.Ball({0, 0, 11}, {7, 7.5f, 4}, 0xffd060); }
	else if (j == "starpet") { Star(m, {}, 21, 7, c); for (const float s : kSides) m.Ball({6, s * 5, 1}, {2.5f, 2.5f, 4}, kDark); }
	return m;
}
bool Floats(const std::string& jewel) { return jewel == "orbpet" || jewel == "eye" || jewel == "fairy" || jewel == "starpet"; }

/** Vêtement et détails propres à chaque héros. */
void Outfit(Mesh& m, const HeroLook& k)
{
	const std::string& g = k.head;
	const uint32_t p = k.primary, q = k.secondary, a = k.accent;
	const auto torso = [&](uint32_t c) { m.Lathe({0, 0, 0}, {{23, 46}, {22, 56}, {23, 74}, {20, 88}, {11, 96}}, 9, c, .82f); };
	const auto skirt = [&](float r, float z, uint32_t c, uint32_t hem) { m.Lathe({0, 0, 0}, {{r - 5, z}, {r, z + 2}, {r - 3, z + 9}}, 10, hem, .88f); m.Lathe({0, 0, 0}, {{r - 3, z + 9}, {22, 58}}, 10, c, .88f); };
	const auto belt = [&](uint32_t c) { m.Lathe({0, 0, 0}, {{22, 54}, {25, 56}, {25, 62}, {22, 64}}, 9, c, .84f); m.Block({22, 0, 59}, {5, 12, 11}, 2, kGold); };
	const auto fur = [&](uint32_t c) { for (int i = 0; i < 9; ++i) { const Vec2 d = Turn(i, 9) * 21; m.Ball({d.x * .9f, d.y * 1.15f, 91}, {10, 10, 9}, i % 2 ? c : Shade(c, .88f)); } };
	if (g == "helmet")
	{
		skirt(28, 34, q, a); torso(p);
		m.Ball({9, 0, 76}, {17, 21, 17}, Shade(p, 1.18f)); m.Block({25, 0, 77}, {5, 5, 22}, 1.5f, a); m.Block({25, 0, 80}, {5, 16, 5}, 1.5f, a); belt(0x5a3a22);
	}
	else if (g == "hood")
	{
		skirt(28, 34, p, Shade(p, .7f)); torso(p); belt(q);
		for (int i = 0; i < 4; ++i) m.Block({20, 17 - 11 * F(i), 86 - 7 * F(i)}, {6, 12, 8}, 2, q);
		m.Block({17, 17, 52}, {11, 12, 13}, 3, q);
	}
	else if (g == "wizard")
	{
		skirt(35, 10, p, a); torso(p); m.Lathe({0, 0, 0}, {{30, 78}, {23, 90}, {12, 97}}, 9, q); belt(q);
		m.Leaf({24, -7, 55}, {31, 0, 14}, {24, 7, 55}, a);
	}
	else if (g == "crownice")
	{
		skirt(37, 9, p, q); torso(p); fur(kWhite); belt(a); m.Ball({22, 0, 84}, {5, 6, 8}, 0x7ae4ff);
		for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5); m.Leaf({d.x * 20, d.y * 20, 56}, {d.x * 36, d.y * 36, 22}, {d.x * 25 - d.y * 13, d.y * 25 + d.x * 13, 36}, Shade(p, 1.2f)); }
	}
	else if (g == "ninja")
	{
		skirt(26, 36, p, a); torso(p); belt(a);
		m.Leaf({18, -15, 92}, {24, 12, 64}, {24, 3, 62}, a); m.Leaf({18, 15, 92}, {25, -12, 64}, {25, -3, 62}, a);
		m.Lathe({0, 0, 88}, {{17, 0}, {20, 4}, {16, 10}}, 9, a); m.Tube({-20, -20, 58}, {-18, 24, 104}, 3.5f, 3.5f, 6, kDark); m.Tube({-18, 24, 104}, {-18, 31, 112}, 5, 5, 6, a);
	}
	else if (g == "skullhood")
	{
		torso(p); belt(kBone);
		for (int i = 0; i < 9; ++i) { const Vec2 d = Turn(i, 9), e = Turn(i + 1, 9); m.Leaf({d.x * 19, d.y * 22, 60}, {e.x * 19, e.y * 22, 60}, {(d.x + e.x) * 17, (d.y + e.y) * 18, i % 2 ? 8.f : 18.f}, i % 2 ? q : p); }
		skirt(28, 24, q, q); m.Ball({25, 0, 60}, {6, 8, 8}, kBone); for (const float s : kSides) m.Ball({30, s * 3, 61}, {2, 2, 2}, a);
	}
	else if (g == "viking")
	{
		skirt(31, 32, p, q); torso(p); fur(q); belt(kDark); m.Tube({20, 0, 59}, {27, 0, 59}, 11, 10, 8, kGold);
		m.Leaf({16, -18, 88}, {23, 14, 64}, {23, 5, 62}, 0x5a3a22);
	}
	else if (g == "ribbon")
	{
		skirt(39, 26, p, a); m.Lathe({0, 0, 0}, {{31, 38}, {34, 40}, {23, 58}}, 10, q, .9f); torso(p); m.Lathe({0, 0, 0}, {{23, 53}, {26, 57}, {23, 63}}, 9, a, .86f);
		for (const float s : kSides) { m.Path({{-20, s * 4, 60}, {-34, s * 18, 66}, {-36, s * 6, 56}}, 6, 3, 4, a); m.Path({{-20, s * 3, 58}, {-32, s * 12, 38}, {-42, s * 10, 20}}, 5, 2, 4, a); } m.Ball({19, 0, 86}, {5, 7, 6}, a);
	}
	else if (g == "goggles")
	{
		skirt(26, 38, q, q); torso(0xf0e6d0); m.Block({15, 0, 68}, {14, 28, 28}, 4, q); for (const float s : kSides) { m.Tube({17, s * 11, 80}, {-14, s * 12, 92}, 3.5f, 3.5f, 5, q); m.Ball({21, s * 11, 80}, {3, 4, 4}, kGold); }
		belt(0x5a3a22); m.Block({15, 19, 53}, {12, 12, 14}, 3, p); m.Tube({19, -18, 48}, {19, -18, 66}, 2.5f, 2.5f, 5, kSteel); m.Lathe({0, 0, 88}, {{14, 0}, {18, 4}, {13, 9}}, 8, p);
	}
	else
	{
		skirt(35, 10, p, a); torso(p); m.Lathe({0, 0, 0}, {{33, 76}, {30, 84}, {13, 98}}, 10, q); m.Lathe({0, 0, 0}, {{34, 74}, {33, 78}}, 10, a); belt(q); Star(m, {27, 0, 85}, 9, 3, a);
		for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 29; m.Ball({d.x * .9f, d.y, 26.f + (i % 2 ? 9.f : 0.f)}, {4, 4, 4}, a); }
	}
}
void Face(Mesh& m, const HeroLook& k)
{
	const Vec3 h{0, 0, kHead};
	m.Ball(h, {32, 33, 32}, k.skin, 0, 1, true);
	if (k.feature == "skull" || k.feature == "plague") return;
	const bool masked = k.head == "ninja";
	const float out = masked ? 6.f : 0.f; // les yeux passent devant la fente de la cagoule
	for (const float s : kSides)
	{
		m.Ball(h + Vec3{29 + out, s * 12, 1}, {4, 5.5f, 8}, kDark, 0, 1, true);
		m.Ball(h + Vec3{32.4f + out, s * 12 + 1.8f, 4.5f}, {1.6f, 2.2f, 2.8f}, kWhite);
		m.Tube(h + Vec3{29 + out * 1.2f, s * 7, masked ? 10.f : 13.f}, h + Vec3{26 + out * 1.2f, s * 18, masked ? 11.f : 14.5f}, 1.9f, 1.3f, 4, Shade(k.skin, .42f));
		if (!masked) m.Ball(h + Vec3{25, s * 20, -8}, {3, 4.5f, 3}, 0xff9a8a);
		if (k.head != "hood" && k.head != "ninja" && k.head != "skullhood") m.Ball(h + Vec3{0, s * 32, -2}, {5, 5, 7}, k.skin);
	}
	if (masked) return;
	m.Ball(h + Vec3{33, 0, -5}, {3.5f, 3.5f, 3}, Shade(k.skin, .9f));
	if (k.feature != "beard") m.Tube(h + Vec3{30.5f, -4, -13}, h + Vec3{30.5f, 4, -13}, 1.5f, 1.5f, 4, 0x9a3a3a);
}
}

Mesh HeroBody(const HeroLook& k)
{
	Mesh m;
	Outfit(m, k);
	Face(m, k);
	const Vec3 head{0, 0, kHead};
	m.Append(HeadGear(k), head, 0, kHeadScale);
	if (!k.hatModel.empty()) m.Append(Hat(k.hatModel, k.hatColor), head + Vec3{0, 0, 5}, 0, kHeadScale * 1.1f);
	// Le couvre-chef acheté remplace l'ornement du skin, pas ses ailes ni son aura.
	if (OnBody(k.feature)) m.Append(Feature(k), {});
	else if (k.hatModel.empty()) m.Append(Feature(k), head, 0, kHeadScale);
	if (!k.backModel.empty()) m.Append(Back(k.backModel, k.backColor), {-20, 0, 72}, 0, .95f);
	if (!k.jewelModel.empty()) m.Append(Jewel(k.jewelModel, k.jewelColor), Floats(k.jewelModel) ? Vec3{-10, -62, 142} : (k.jewelModel == "ring" ? Vec3{6, -40, 52} : Vec3{27, 0, 80}), 0, Floats(k.jewelModel) ? 1.f : .72f);

	// Chaque évolution ajoute une pièce visible à la silhouette.
	const int e = k.evolution;
	for (const float s : kSides)
	{
		if (e >= 1) { m.Ball({0, s * 28, 90}, {17, 14, 12}, k.accent, 0, 1, true); m.Lathe({0, s * 28, 82}, {{15, 0}, {17, 2}, {14, 5}}, 8, kGold); }
		if (e >= 3) m.Path({{0, s * 32, 98}, {-3, s * 46, 104}, {0, s * 52, 122}}, 7, 0, 5, kGold);
		if (e >= 2 && k.backModel.empty() && k.feature != "wings") { m.Leaf({-15, 0, 94}, {-14, s * 22, 92}, {-38, s * 33, 24}, k.accent); m.Leaf({-15, 0, 94}, {-38, s * 33, 24}, {-42, 0, 18}, Shade(k.accent, .84f)); }
	}
	if (e >= 4)
	{
		Mesh r;
		r.Ring(44, 49, 0, 3, 2 * kPi, 20, 0xffe27a);
		m.Append(r, {-34, 0, 112}, 0, 1, kPi / 2);
		for (int i = 0; i < 8; ++i) { const Vec2 d = Turn(i, 8); m.Tube({-34, d.x * 50, 112 + d.y * 50}, {-34, d.x * (i % 2 ? 62.f : 72.f), 112 + d.y * (i % 2 ? 62.f : 72.f)}, 5, 0, 4, 0xffe27a); }
	}
	return m;
}
Mesh HeroLeg(const HeroLook& k)
{
	Mesh m;
	const uint32_t boot = Shade(k.secondary, .6f);
	m.Tube({0, 0, 2}, {0, 0, -24}, 11, 9, 7, Shade(k.secondary, .9f));
	m.Lathe({0, 0, -32}, {{10, 0}, {12, 9}, {12, 13}, {9, 14}}, 8, k.accent);
	m.Block({6, 0, -37}, {30, 19, 14}, 5, boot, .85f);
	return m;
}
Mesh HeroArm(const HeroLook& k)
{
	Mesh m;
	const bool bare = k.head == "viking" || k.head == "ribbon", wide = k.head == "wizard" || k.head == "star" || k.head == "crownice";
	m.Ball({0, 0, 0}, {11, 10, 11}, k.head == "helmet" ? k.accent : k.primary);
	if (wide) { m.Lathe({0, 0, -27}, {{13, 0}, {14, 3}, {8, 26}}, 8, k.primary); m.Lathe({0, 0, -29}, {{12, 0}, {15, 2}, {14, 6}}, 8, k.accent); }
	else { m.Tube({0, 0, 0}, {0, 0, -26}, 8, 7, 7, bare ? k.skin : k.primary); m.Lathe({0, 0, -27}, {{8, 0}, {10, 2}, {10, 9}, {8, 11}}, 8, k.secondary); }
	m.Ball({0, 0, -kArm}, {9.5f, 9, 9}, k.head == "goggles" ? 0x5a3a22 : k.skin, 0, 1, true);
	return m;
}

Mesh Accessory(const std::string& slot, const std::string& model, uint32_t color) { return slot == "tete" ? Hat(model, color) : (slot == "dos" ? Back(model, color) : Jewel(model, color)); }

Mesh Merchant()
{
	Mesh m;
	HeroLook k;
	k.primary = 0x8a4a2a; k.secondary = 0x5a4030; k.accent = 0xe8e0d0; k.skin = 0xf0b88a; k.feature = "beard"; k.head = "goggles";
	Mesh dwarf = HeroBody(k);
	for (const float s : kSides) { dwarf.Append(HeroLeg(k), {0, s * 13, kHip}); dwarf.Append(HeroArm(k), {0, s * 27, kShoulder}, 0, 1.15f, .7f); }
	Mesh hammer;
	hammer.Append(Held("hammer", 0xff9a3a, 1), {30, 27, 56}, 0, .75f, .9f);
	dwarf.Append(hammer, {});
	m.Append(dwarf, {}, 0, 1.1f);
	// Enclume, forge et auvent.
	m.Lathe({72, 58, 0}, {{22, 0}, {22, 6}, {15, 10}, {15, 26}}, 9, 0x6a4a30); m.Block({72, 58, 37}, {60, 26, 20}, 5, 0x6a7280); m.Path({{98, 58, 40}, {124, 58, 44}}, 9, 1, 6, 0x6a7280); m.Block({62, 58, 50}, {34, 6, 5}, 1, 0xff9a3a);
	m.Block({-50, -84, 30}, {70, 64, 60}, 8, 0x7a6a66); m.Block({-16, -84, 30}, {8, 34, 26}, 3, 0xff7a2a); m.Block({-54, -84, 90}, {46, 40, 70}, 6, 0x8a7a74, .75f);
	for (int i = 0; i < 4; ++i) m.Cone({-14, -98 + 9 * F(i), 34}, 6, 18.f + 6 * F(i % 2), 4, i % 2 ? 0xffd04a : 0xff9a2a);
	for (const float s : kSides) for (const float x : {-96.f, 60.f}) m.Block({x, s * 128, 106}, {9, 9, 212}, 2, kWood);
	for (int i = 0; i < 8; ++i)
	{
		const float y = -140 + 35 * F(i); const uint32_t c = i % 2 ? 0xfff4e0 : 0xd8433a;
		m.Leaf({-106, y, 236}, {-106, y + 35, 236}, {76, y, 204}, c); m.Leaf({-106, y + 35, 236}, {76, y + 35, 204}, {76, y, 204}, c); m.Leaf({76, y, 204}, {76, y + 35, 204}, {80, y + 17, 182}, c);
	}
	for (const float s : kSides) { m.Tube({66, s * 112, 204}, {66, s * 112, 184}, 1.5f, 1.5f, 4, kDark); m.Ball({66, s * 112, 172}, {11, 11, 13}, 0xffe08a); }
	return m;
}
}
