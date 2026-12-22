#include "RsLowPoly.h"
#include <map>

// Armes, projectiles, ressources et pictogrammes. Les armes pointent vers +X et sont à plat ;
// ressources et pictogrammes se regardent de face (+X vers le joueur, Z en haut) et tiennent dans 100 cm.
namespace rs::models
{
namespace
{
constexpr uint32_t kWood = 0x8a5a32, kSteel = 0xc9d2dc, kGold = 0xf5c542, kDark = 0x26262e, kWhite = 0xffffff, kBone = 0xf2ead6, kRed = 0xe8434a, kGreen = 0x4ad06a, kBlue = 0x4a9af0, kViolet = 0xa86af0;
constexpr float kSides[2] = {-1.f, 1.f};
float F(int i) { return static_cast<float>(i); }
Vec2 Turn(int i, int n) { return Vec2::FromAngle(2 * kPi * F(i) / F(n)); }

/** Lame plate à arête centrale, contour dans le plan XY. */
void Blade(Mesh& m, const std::vector<Vec2>& outline, float thickness, uint32_t color)
{
	Vec2 c;
	for (const Vec2& p : outline) c += p * (1.f / F(static_cast<int>(outline.size())));
	for (size_t i = 0; i < outline.size(); ++i)
	{
		const Vec2 a = outline[i], b = outline[(i + 1) % outline.size()];
		for (const float s : kSides)
		{
			Vec3 p{a.x, a.y, 0}, q{b.x, b.y, 0};
			const Vec3 top{c.x, c.y, s * thickness};
			if ((p - top).Cross(q - top).z * s < 0) std::swap(p, q);
			m.tris.push_back({top, p, q, s > 0 ? color : Shade(color, .8f)});
		}
	}
}
/** Même chose, mais dressée face au joueur (plan YZ). */
void Plate(Mesh& m, const std::vector<Vec2>& outline, float thickness, uint32_t color, Vec3 at = {})
{
	Mesh flat;
	Blade(flat, outline, thickness, color);
	for (const Tri& t : flat.tris)
	{
		const auto up = [&at](Vec3 v) { return Vec3{v.z, v.x, v.y} + at; };
		m.tris.push_back({up(t.a), up(t.b), up(t.c), t.color});
	}
}
void UprightRing(Mesh& m, float inner, float outer, float thick, uint32_t color, int n = 14, Vec3 at = {}, float arc = 2 * kPi, float turn = 0)
{
	Mesh r;
	r.Ring(inner, outer, -thick / 2, thick, arc, n, color);
	Mesh turned;
	turned.Append(r, {}, turn);
	for (const Tri& t : turned.tris)
	{
		const auto up = [&at](Vec3 v) { return Vec3{v.z, v.x, v.y} + at; };
		m.tris.push_back({up(t.a), up(t.b), up(t.c), t.color});
	}
}
std::vector<Vec2> StarShape(int points, float outer, float inner, float turn = kPi / 2)
{
	std::vector<Vec2> out;
	for (int i = 0; i < points * 2; ++i) out.push_back(Vec2::FromAngle(turn + kPi * F(i) / F(points)) * (i % 2 ? inner : outer));
	return out;
}
void Gem(Mesh& m, Vec3 at, float r, float up, float low, uint32_t c) { m.Lathe(at, {{0, -low}, {r, 0}, {r * .72f, up}}, 6, c, .8f); }
void Shard(Mesh& m, Vec3 at, Vec3 to, float r, uint32_t c) { m.Path({at, at + (to - at) * .3f, to}, r, 0, 5, c); }
void Flame(Mesh& m, Vec3 at, float size, uint32_t c)
{
	m.Lathe(at, {{0, -.5f * size}, {.36f * size, -.22f * size}, {.4f * size, .05f * size}, {.2f * size, .4f * size}, {0, .75f * size}}, 7, c);
	for (const float s : kSides) m.Path({at + Vec3{0, s * .3f * size, -.05f * size}, at + Vec3{0, s * .44f * size, .2f * size}, at + Vec3{0, s * .36f * size, .48f * size}}, .13f * size, 0, 5, c);
	m.Lathe(at + Vec3{.24f * size, 0, -.12f * size}, {{0, -.2f * size}, {.2f * size, 0}, {0, .42f * size}}, 6, 0xfff0a0);
}
void Skull(Mesh& m, Vec3 at, float r, uint32_t c, uint32_t glow)
{
	m.Ball(at, {r, r, r * .95f}, c, 0, 1, true); m.Block(at + Vec3{r * .3f, 0, -r * .8f}, {r, r * 1.1f, r * .5f}, r * .14f, c);
	for (const float s : kSides) { m.Ball(at + Vec3{r * .85f, s * r * .38f, 0}, {r * .2f, r * .27f, r * .3f}, kDark); m.Ball(at + Vec3{r, s * r * .38f, 0}, {r * .1f, r * .1f, r * .12f}, glow); }
	m.Cone(at + Vec3{r * .95f, 0, -r * .45f}, r * .12f, r * .24f, 3, kDark);
}

/** Les vingt armes et sorts communs, et les dix armes de héros. */
Mesh Arm(const std::string& k, uint32_t c, int e)
{
	Mesh m;
	const uint32_t trim = e >= 3 ? kGold : (e >= 1 ? 0xb8c4d0 : 0x8a7a6a), grip = e >= 3 ? 0x4a2a5a : 0x6a4428, light = Shade(c, 1.2f);
	const auto staff = [&] { m.Path({{-52, 0, 0}, {-10, 2, 0}, {58, 0, 0}}, 4.5f, 4, 6, grip); for (const float x : {-50.f, 4.f, 52.f}) m.Tube({x - 3, 0, 0}, {x + 3, 0, 0}, 6.5f, 6.5f, 7, trim); };
	const auto handle = [&](float from, float to, float r) { m.Tube({from, 0, 0}, {to, 0, 0}, r, r, 7, grip); m.Ball({from - r * .4f, 0, 0}, {r * 1.4f, r * 1.4f, r * 1.4f}, trim); };
	if (k == "sword") { handle(-20, 8, 4); m.Block({11, 0, 0}, {8, 40, 10}, 3, trim); for (const float s : kSides) m.Path({{11, s * 18, 0}, {20, s * 25, 0}}, 5, 1, 5, trim); Blade(m, {{14, -10}, {86, -10}, {112, 0}, {86, 10}, {14, 10}}, 5, c); m.Block({46, 0, 0}, {54, 4, 11}, 1.5f, light); m.Ball({11, 0, 5}, {5, 5, 5}, kRed); }
	else if (k == "bow") { for (const float s : kSides) { m.Path({{14, 0, 0}, {16, s * 18, 0}, {4, s * 42, 0}, {-14, s * 58, 0}, {-10, s * 68, 0}}, 6.5f, 2, 6, c); m.Tube({-14, s * 58, 0}, {-22, 0, 0}, 1, 1, 4, kWhite); m.Leaf({6, s * 40, 2}, {22, s * 52, 2}, {-4, s * 56, 2}, trim); } m.Tube({13, -10, 0}, {13, 10, 0}, 7.5f, 7.5f, 7, grip); m.Tube({-22, 0, 0}, {52, 0, 0}, 2, 2, 5, 0xb88a50); m.Tube({52, 0, 0}, {68, 0, 0}, 6, 0, 4, kSteel); }
	else if (k == "hammer") { handle(-38, 46, 5.5f); m.Block({62, 0, 0}, {38, 58, 38}, 7, 0x8a96a8); for (const float s : kSides) { m.Block({62, s * 32, 0}, {44, 14, 44}, 5, 0xaab6c6); m.Block({62, s * 41, 0}, {30, 5, 30}, 2, c); } m.Ball({62, 0, 19}, {9, 9, 5}, c); m.Tube({40, 0, 0}, {47, 0, 0}, 10, 12, 7, trim); }
	else if (k == "fireorb") { m.Ball({30, 0, 0}, {18, 18, 18}, c, 0, 1, true); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6); m.Path({{26, d.x * 14, d.y * 14}, {12, d.x * 22, d.y * 22}, {-8.f - 6 * F(i % 2), d.x * 14, d.y * 14}}, 9, 0, 5, i % 2 ? 0xffc04a : 0xff8a2a); } m.Ball({37, 0, 5}, {12, 12, 12}, 0xffe88a); }
	else if (k == "icestaff") { staff(); Shard(m, {56, 0, 0}, {116, 0, 0}, 11, c); for (const float s : kSides) { Shard(m, {58, 0, 0}, {92, s * 28, 0}, 8, light); Shard(m, {54, 0, 0}, {62, s * 30, 0}, 6, c); } }
	else if (k == "skullstaff") { staff(); Mesh s; Skull(s, {}, 18, kBone, c); m.Append(s, {76, 0, 0}, 0, 1, kPi / 2); for (const float q : kSides) m.Path({{60, q * 10, 0}, {72, q * 28, 0}, {94, q * 26, 0}}, 5, 0, 5, trim); }
	else if (k == "starstaff") { staff(); Mesh s; Blade(s, StarShape(5, 30, 13, 0), 8, c); m.Append(s, {84, 0, 0}); Mesh r; r.Ring(34, 38, -2, 4, 4.6f, 14, trim); m.Append(r, {84, 0, 0}); }
	else if (k == "fan") { for (int i = -3; i <= 3; ++i) { const float a = .3f * F(i); Mesh rib; Blade(rib, {{4, -2}, {56, -9}, {70, 0}, {56, 9}, {4, 2}}, 3, i % 2 ? c : kWhite); m.Append(rib, {0, 0, F(i + 3) * .8f}, a); } m.Tube({0, 0, -5}, {0, 0, 9}, 7, 7, 8, trim); m.Path({{0, 0, 0}, {-16, 6, 0}, {-30, -2, 0}}, 3, 1, 4, c); }
	else if (k == "wrench") { m.Tube({-34, 0, 0}, {38, 0, 0}, 7, 7, 8, c); m.Tube({-38, 0, 0}, {-22, 0, 0}, 9, 9, 8, grip); m.Block({46, 0, 0}, {22, 38, 14}, 4, kSteel); for (const float s : kSides) m.Path({{50, s * 15, 0}, {66, s * 20, 0}, {82, s * 12, 0}}, 8, 5, 6, kSteel); m.Ball({46, 0, 7}, {6, 6, 4}, trim); }
	else if (k == "dagger") { handle(-28, -6, 4); m.Block({-4, 0, 0}, {6, 26, 9}, 2, trim); Blade(m, {{0, -8}, {30, -9}, {52, 0}, {30, 9}, {0, 8}}, 5, c); }
	else if (k == "axe") { handle(-46, 48, 4.5f); for (const float s : kSides) Blade(m, {{20, s * 3}, {48, s * 3}, {60, s * 36}, {36, s * 44}, {12, s * 34}}, 6, c); m.Block({34, 0, 0}, {30, 13, 13}, 4, trim); m.Tube({48, 0, 0}, {66, 0, 0}, 6, 0, 5, trim); }
	else if (k == "spear") { handle(-76, 46, 3.5f); m.Tube({40, 0, 0}, {50, 0, 0}, 7, 7, 7, trim); Blade(m, {{48, -4}, {60, -14}, {104, 0}, {60, 14}, {48, 4}}, 6, c); for (const float s : kSides) m.Leaf({40, 0, 1}, {22, s * 16, 0}, {34, s * 3, 0}, kRed); }
	else if (k == "crossbow") { m.Block({-6, 0, 0}, {86, 13, 13}, 4, c); m.Block({-46, 0, -5}, {28, 11, 22}, 4, Shade(c, .8f)); for (const float s : kSides) { m.Path({{32, 0, 2}, {28, s * 28, 2}, {8, s * 52, 2}}, 6, 2.5f, 6, kSteel); m.Tube({8, s * 52, 2}, {-20, 0, 8}, 1.2f, 1.2f, 4, kWhite); } m.Tube({-20, 0, 9}, {50, 0, 9}, 2.5f, 2.5f, 5, 0xd8b070); m.Tube({50, 0, 9}, {68, 0, 9}, 7, 0, 4, trim); m.Tube({-12, 0, -6}, {-18, 0, -20}, 3, 2, 5, trim); }
	else if (k == "mace") { m.Ball({}, {25, 25, 25}, c, 0, 1, true); const float t = .577f * 40; for (const float x : kSides) { m.Tube({x * 18, 0, 0}, {x * 43, 0, 0}, 9, 0, 5, light); m.Tube({0, x * 18, 0}, {0, x * 43, 0}, 9, 0, 5, light); m.Tube({0, 0, x * 18}, {0, 0, x * 43}, 9, 0, 5, light); for (const float y : kSides) for (const float z : kSides) m.Tube({x * 11, y * 11, z * 11}, {x * t, y * t, z * t}, 7, 0, 4, trim); } }
	else if (k == "whip") { handle(-50, -20, 5.5f); std::vector<Vec3> p; for (int i = 0; i < 12; ++i) { const float a = -.4f + .62f * F(i), r = 14 + 2.6f * F(i); p.push_back({24 - std::cos(a) * r, std::sin(a) * r, F(i)}); } p.insert(p.begin(), {-20, 0, 0}); m.Path(p, 5, 1.5f, 6, c); for (size_t i = 2; i < p.size(); ++i) { const Vec2 d = Vec2{p[i].x - 24, p[i].y}.Norm() * 11; m.Tube(p[i], p[i] + Vec3{d.x, d.y, 3}, 3.5f, 0, 4, light); } }
	else if (k == "bomb") { m.Ball({}, {30, 30, 30}, c, 0, 1, true); m.Lathe({0, 0, 24}, {{12, 0}, {12, 8}, {8, 9}}, 8, trim); m.Path({{0, 0, 32}, {4, 6, 44}, {0, 16, 52}}, 3, 2, 5, 0xd8b88a); Flame(m, {0, 18, 60}, 16, 0xffa02a); m.Ball({21, -9, 12}, {5, 6, 6}, light); m.Block({29, 0, -3}, {5, 22, 8}, 2, kRed); }
	else if (k == "scythe") { m.Path({{-66, 0, 0}, {-10, -5, 0}, {52, 0, 0}}, 4.5f, 4, 6, grip); m.Tube({44, 0, 0}, {58, 0, 0}, 8, 8, 7, trim); Blade(m, {{44, 4}, {62, 0}, {60, 30}, {42, 58}, {8, 76}, {30, 50}, {42, 26}}, 5, c); m.Path({{54, -4, 0}, {66, -16, 0}}, 6, 0, 5, trim); }
	else if (k == "pistol") { m.Tube({-10, 0, 8}, {58, 0, 10}, 8, 7, 8, kSteel); m.Tube({52, 0, 10}, {62, 0, 10}, 10, 11, 8, trim); m.Block({4, 0, 2}, {52, 13, 13}, 4, grip); m.Path({{-18, 0, 2}, {-32, 0, -10}, {-36, 0, -32}}, 9, 8, 7, grip); m.Ball({-37, 0, -35}, {10, 9, 7}, trim); m.Block({-10, 0, 17}, {12, 6, 12}, 2, c); m.Path({{2, 0, -4}, {4, 0, -16}, {-10, 0, -15}}, 2, 2, 4, trim); }
	else if (k == "shuriken") { Blade(m, StarShape(4, 44, 13, 0), 7, c); m.Ring(7, 13, -6, 12, 2 * kPi, 10, trim); for (int i = 0; i < 4; ++i) { const Vec2 d = Turn(i, 4); Blade(m, {d * 20, d * 38 + Vec2{-d.y, d.x} * 4, d * 44}, 8, light); } }
	else if (k == "trap") { m.Ring(14, 21, 0, 5, 2 * kPi, 10, trim); for (const float s : kSides) { Mesh jaw; jaw.Ring(31, 39, 0, 9, 2.9f, 9, c); for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(-1.2f + .48f * F(i)) * 34; jaw.Cone({d.x, d.y, 7}, 6, 21, 4, kSteel); } m.Append(jaw, {s * 3, 0, 0}, s > 0 ? 0 : kPi); } m.Lathe({}, {{13, 0}, {11, 7}}, 8, kRed); }
	else if (k == "orb") { m.Ball({6, 0, 0}, {25, 25, 25}, c, 0, 1, true); m.Ball({16, 0, 5}, {16, 17, 17}, 0xffe88a); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6); m.Path({{0, d.x * 18, d.y * 18}, {-26, d.x * 22, d.y * 22}, {-54.f - 14 * F(i % 2), d.x * 8, d.y * 8}}, 12, 0, 5, i % 2 ? light : c); } }
	else if (k == "bolt") { Blade(m, {{-52, 4}, {4, 26}, {-6, 5}, {58, -4}, {2, -25}, {10, -5}}, 10, c); Blade(m, {{-34, 4}, {1, 15}, {-3, 2}, {38, -3}, {3, -14}, {6, -2}}, 13, 0xf4fcff); }
	else if (k == "snow") { for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6), n{-d.y, d.x}; m.Tube({d.x * 6, d.y * 6, 0}, {d.x * 50, d.y * 50, 0}, 5, 2.5f, 5, c); for (const float r : {24.f, 37.f}) for (const float s : kSides) { const Vec2 a = d * r, b = d * (r + 10) + n * (s * (r > 30 ? 9.f : 15.f)); m.Tube({a.x, a.y, 0}, {b.x, b.y, 0}, 3.5f, 1.5f, 4, light); } } m.Ball({}, {11, 11, 9}, kWhite); }
	else if (k == "cloud") { const float p[6][4] = {{-26, 0, 0, 20}, {0, 14, 6, 25}, {26, 4, 0, 20}, {6, -18, 3, 20}, {-14, -14, 8, 17}, {-10, 18, 10, 15}}; for (int i = 0; i < 6; ++i) m.Ball({p[i][0], p[i][1], p[i][2]}, {p[i][3], p[i][3], p[i][3] * .8f}, i % 2 ? light : c, .06f, static_cast<uint32_t>(i + 1), true); for (int i = 0; i < 4; ++i) { const Vec2 d = Turn(i, 4) * 42; m.Ball({d.x, d.y, 16}, {5, 5, 5}, light); } Mesh s; Skull(s, {}, 13, 0xf4ffe0, 0x4a6a1a); m.Append(s, {4, 0, 24}, 0, 1, kPi / 2); }
	else if (k == "meteor") { m.Ball({}, {33, 31, 31}, 0x5a4038, .14f, 8, true); for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5) * 21; m.Ball({14.f - 9 * F(i % 2), d.x, d.y}, {15, 9, 9}, c); } for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6); m.Path({{-12, d.x * 24, d.y * 24}, {-48, d.x * 26, d.y * 26}, {-86.f - 18 * F(i % 2), d.x * 7, d.y * 7}}, 14, 0, 5, i % 2 ? 0xffc04a : c); } }
	else if (k == "rock") { m.Ball({}, {38, 34, 31}, c, .16f, 5, true); m.Grade(c, .78f, 1.18f); m.Ball({12, 10, 20}, {17, 15, 12}, light, .15f, 9); Shard(m, {-18, -16, 12}, {-34, -30, 34}, 8, 0x7ae4c0); Shard(m, {-10, -22, 8}, {-14, -44, 22}, 6, 0x7ae4c0); }
	else if (k == "wand") { m.Path({{-52, 0, 0}, {-10, 3, 0}, {30, 0, 0}}, 5, 3.5f, 7, grip); m.Tube({24, 0, 0}, {34, 0, 0}, 7, 9, 7, trim); m.Ball({46, 0, 0}, {15, 13, 13}, c, 0, 1, true); for (int i = 0; i < 4; ++i) { const Vec2 d = Turn(i, 4); m.Path({{32, d.x * 7, d.y * 7}, {46, d.x * 17, d.y * 17}, {62, d.x * 9, d.y * 9}}, 3, 1, 4, trim); } for (int i = 0; i < 3; ++i) { const Vec2 d = Vec2::FromAngle(-.8f + .8f * F(i)) * 32; Blade(m, {{46 + d.x - 6, d.y}, {46 + d.x, d.y + 3}, {46 + d.x + 6, d.y}, {46 + d.x, d.y - 3}}, 4, light); } }
	else if (k == "rune") { m.Ring(37, 46, 0, 5, 2 * kPi, 16, c); m.Ring(27, 30, 0, 4, 2 * kPi, 16, light); for (const float s : kSides) for (int i = 0; i < 3; ++i) { const Vec2 a = Turn(i, 3) * (s * 28), b = Turn(i + 1, 3) * (s * 28); m.Tube({a.x, a.y, 3}, {b.x, b.y, 3}, 3, 3, 4, s > 0 ? c : light); } m.Lathe({}, {{9, 1}, {7, 9}, {0, 15}}, 6, kWhite); }
	else if (k == "hole") { m.Ball({}, {19, 19, 19}, 0x120a20, 0, 1, true); for (int i = 0; i < 3; ++i) { Mesh r; r.Ring(23.f + 8 * F(i), 29.f + 8 * F(i), -1.5f, 3, 4.6f, 14, i == 1 ? light : c); m.Append(r, {}, 2.1f * F(i)); } for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5) * 53; m.Ball({d.x, d.y, 4}, {4, 4, 4}, kWhite); } }
	else // spirit
	{
		m.Ball({0, 0, 64}, {25, 25, 25}, c, 0, 1, true); m.Path({{0, 0, 52}, {-10, 4, 30}, {-24, -4, 14}, {-40, 4, 8}}, 21, 1, 8, c); m.Ball({9, 0, 60}, {18, 19, 17}, light); for (const float s : kSides) { m.Ball({24, s * 9, 66}, {4, 5, 7}, kDark); m.Ball({27, s * 9 + 1, 69}, {1.5f, 2, 2}, kWhite); m.Path({{4, s * 22, 56}, {20, s * 34, 50}}, 7, 3, 5, c); m.Leaf({-8, s * 12, 72}, {-30, s * 44, 92}, {-22, s * 38, 56}, light); } m.Path({{0, 0, 86}, {-6, 0, 100}, {4, 0, 108}}, 7, 0, 5, light);
	}
	return m;
}
void Adorn(Mesh& m, int evolution, uint32_t color)
{
	// À partir de la 3e évolution, des éclats gravitent autour de l'arme.
	for (int i = 0; i < (evolution - 1) * 2 && evolution >= 2; ++i)
	{
		const float a = 2.4f * F(i) + .5f, x = 30 * std::cos(a) + 18;
		m.Path({{x - 5, 27 * std::sin(a), 16}, {x, 27 * std::sin(a), 16}, {x + 8, 27 * std::sin(a), 16}}, 4, 0, 4, evolution >= 4 && i % 2 ? kGold : Shade(color, 1.25f));
	}
}
}

Mesh Held(const std::string& model, uint32_t color, int evolution)
{
	Mesh m = Arm(model, color, evolution);
	Adorn(m, evolution, color);
	return m;
}

Mesh Shot(const std::string& k, uint32_t c, int evolution)
{
	Mesh m;
	if (k == "crossbow" || k == "bow") { m.Tube({-44, 0, 0}, {30, 0, 0}, 3, 3, 5, 0xb88a50); m.Tube({28, 0, 0}, {54, 0, 0}, 9, 0, 4, c); for (const float s : kSides) { m.Leaf({-30, 0, 0}, {-46, s * 13, 0}, {-58, s * 13, 0}, c); m.Leaf({-30, 0, 0}, {-58, s * 13, 0}, {-46, 0, 0}, kWhite); } }
	else if (k == "pistol") { m.Tube({-12, 0, 0}, {6, 0, 0}, 9, 9, 7, kGold); m.Tube({6, 0, 0}, {22, 0, 0}, 9, 1, 7, c); m.Tube({-12, 0, 0}, {-34, 0, 0}, 6, 0, 5, 0xffe88a); }
	else if (k == "wrench") { m.Ring(6, 15, -4, 8, 2 * kPi, 6, kGold); m.Tube({10, 0, 0}, {26, 0, 0}, 7, 0, 5, c); }
	else if (k == "fireorb") return Shot("orb", c, evolution);
	else if (k == "starstaff" || k == "icestaff" || k == "skullstaff") { if (k == "skullstaff") { Mesh s = Creature("skeleton", 0xe8e4d0, c, false); m.Append(s, {}, 0, .6f); } else Blade(m, StarShape(k == "icestaff" ? 6 : 5, 30, 12, 0), 9, c); }
	else if (k == "fan") { for (int i = 0; i < 3; ++i) { Mesh b; const float r = 44.f - 10 * F(i); b.Ring(r - 7, r, F(i) * 2, 4, 2.3f, 8, i == 1 ? kWhite : Shade(c, 1.f + .12f * F(i))); m.Append(b, {-22, 0, 0}); } }
	else if (k == "enemy") { m.Ball({}, {23, 23, 23}, c, 0, 1, true); m.Ball({6, 0, 9}, {15, 15, 15}, 0xfff0d0); for (int i = 0; i < 4; ++i) { const Vec2 d = Turn(i, 4); m.Path({{-8, d.x * 15, d.y * 15}, {-30, d.x * 14, d.y * 14}, {-52, 0, 0}}, 9, 0, 4, Shade(c, .8f)); } }
	else m = Arm(k, c, evolution);
	Mesh out;
	out.Append(m, {}, 0, (k == "spirit" ? .8f : 1.f) * (1.f + .08f * F(evolution)));
	return out;
}

namespace
{
using Maker = void (*)(Mesh& m, uint32_t c, uint32_t d);
/** Formes de ressources : c = couleur de la ressource, d = couleur secondaire. */
const std::vector<std::pair<std::string, Maker>>& Shapes()
{
	static const std::vector<std::pair<std::string, Maker>> all = {
		{"goo", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({}, {{40, 0}, {44, 7}, {34, 24}, {24, 40}, {0, 48}}, 10, c); m.Grade(c, .82f, 1.18f); m.Ball({32, 16, 8}, {15, 17, 12}, c); m.Ball({28, -30, 4}, {15, 15, 8}, c); m.Ball({24, 10, 30}, {5, 7, 8}, kWhite); m.Ball({30, -12, 16}, {7, 7, 7}, d); }},
		{"core", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {26, 26, 26}, c, 0, 1, true); m.Ball({17, 0, 6}, {14, 14, 14}, Shade(c, 1.35f)); UprightRing(m, 34, 40, 6, d); for (int i = 0; i < 4; ++i) { const Vec2 a = Turn(i, 4) * 40; m.Ball({0, a.x, a.y}, {6, 7, 7}, kGold); } }},
		{"heart", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) { m.Ball({0, s * 17, 14}, {19, 22, 21}, c, 0, 1, true); m.Path({{0, s * 24, 6}, {0, s * 14, -18}, {0, 0, -40}}, 17, 1, 7, c); } m.Path({{0, 0, 10}, {0, 0, -14}, {0, 0, -40}}, 20, 1, 7, c); m.Ball({14, -18, 22}, {5, 7, 6}, kWhite); if (c != d) m.Path({{0, 4, 26}, {0, 10, 42}, {0, 22, 46}}, 7, 4, 6, d); }},
		{"fur", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 9; ++i) { const float a = -1.5f + .375f * F(i); m.Path({{0, std::sin(a) * 9, -30}, {8, std::sin(a) * 30, 4}, {0, std::sin(a) * 46, 24 + 20 * std::cos(a)}}, 11, 0, 5, i % 2 ? c : Shade(c, .8f)); } m.Lathe({0, 0, -38}, {{12, 0}, {15, 6}, {11, 14}}, 8, d); }},
		{"fang", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 14, 34}, {0, 14, 8}, {0, 4, -20}, {0, -20, -42}}, 19, 0, 8, Shade(c, 1.25f)); m.Lathe({0, 14, 26}, {{20, 0}, {23, 5}, {20, 14}, {10, 20}}, 8, d); }},
		{"claw", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = -1; i <= 1; ++i) m.Path({{0, F(i) * 25, 30}, {6, F(i) * 27, 4}, {2, F(i) * 24 - 5, -22}, {-6, F(i) * 20 - 14, -42}}, 10, 0, 6, c); m.Block({0, 0, 34}, {22, 74, 16}, 6, d); }},
		{"eye", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {38, 38, 38}, 0xfff6ea, 0, 1, true); m.Ball({22, 0, 0}, {18, 23, 23}, c, 0, 1, true); m.Ball({37, 0, 0}, {5, 7, 15}, kDark, 0, 1, true); m.Ball({41, 9, 10}, {3, 5, 5}, kWhite); m.Path({{-30, 0, -8}, {-34, 14, -30}, {-24, 28, -42}}, 7, 2, 5, d); }},
		{"spore", [](Mesh& m, uint32_t c, uint32_t d) { const float p[6][3] = {{0, 0, 24}, {-26, 14, 15}, {24, 20, 13}, {-20, -24, 14}, {26, -16, 12}, {2, 38, 9}}; for (const auto& q : p) { m.Ball({0, q[0], q[1]}, {q[2], q[2], q[2]}, c, 0, 1, true); m.Ball({q[2] * .8f, q[0] + 2, q[1] + 3}, {q[2] * .35f, q[2] * .4f, q[2] * .4f}, d); } }},
		{"cap", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -34}, {{12, 0}, {14, 8}, {11, 34}}, 8, kBone); m.Lathe({0, 0, -8}, {{14, 2}, {44, 0}, {46, 7}, {34, 28}, {14, 40}, {0, 42}}, 11, c); for (int i = 0; i < 5; ++i) { const Vec2 a = Vec2::FromAngle(-1.2f + .6f * F(i)) * 36; m.Ball({a.x, a.y, 10.f + 9 * F(i % 2)}, {7, 8, 8}, d); } }},
		{"root", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 6, 44}, {0, -6, 18}, {0, 8, -8}, {0, -4, -40}}, 11, 2, 7, c); m.Path({{0, -4, 18}, {0, -24, 4}, {0, -36, -18}}, 7, 1, 6, c); m.Path({{0, 7, -4}, {0, 28, -14}, {0, 32, -38}}, 7, 1, 6, Shade(c, .82f)); m.Path({{0, 2, 32}, {0, 24, 26}, {0, 40, 10}}, 6, 1, 6, c); m.Leaf({0, 6, 42}, {2, 26, 52}, {0, 12, 60}, d); }},
		{"thread", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -34}, {{27, 0}, {27, 9}}, 11, d); m.Lathe({0, 0, 26}, {{27, 0}, {27, 9}}, 11, d); for (int i = 0; i < 6; ++i) m.Lathe({0, 0, -25.f + 8.5f * F(i)}, {{19, 0}, {23, 4}, {19, 8.5f}}, 11, i % 2 ? c : Shade(c, 1.2f)); m.Path({{20, 8, -12}, {28, 26, -24}, {20, 42, -34}}, 2, 1.5f, 4, c); }},
		{"gland", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -38}, {{0, 0}, {22, 7}, {30, 24}, {24, 44}, {10, 58}, {7, 68}}, 10, c); m.Grade(c, .8f, 1.2f); m.Path({{0, 0, 28}, {0, 10, 40}, {0, 24, 40}}, 7, 4, 6, d); for (int i = 0; i < 4; ++i) m.Ball({22, -12.f + 9 * F(i), -16.f + 9 * F(i % 2)}, {7, 6, 6}, d); }},
		{"bark", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -40, -10}, {0, 40, 8}}, 21, 19, 9, c); m.Tube({0, 39, 8}, {0, 42, 8.6f}, 16, 16, 9, 0xe0b880); m.Tube({0, 42, 8.6f}, {0, 43, 9}, 8, 8, 8, 0xb88850); m.Path({{8, -8, 10}, {14, -16, 30}}, 7, 5, 6, c); m.Ball({16, -18, 34}, {7, 11, 9}, d); }},
		{"drop", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -38}, {{0, 0}, {20, 5}, {30, 20}, {27, 38}, {13, 60}, {0, 82}}, 10, c); m.Grade(c, .82f, 1.2f); m.Ball({24, 9, -12}, {5, 6, 9}, kWhite); m.Ball({26, -8, -24}, {4, 5, 5}, d); }},
		{"seed", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 0, -12}, {24, 24, 30}, d, 0, 1, true); m.Ball({9, 0, -12}, {17, 18, 25}, Shade(d, 1.25f)); m.Path({{0, 0, 14}, {0, -3, 26}, {0, 2, 36}}, 4, 3, 5, 0x5ab04a); m.Leaf({0, 2, 34}, {2, 30, 50}, {0, 26, 30}, 0x7ad05a); m.Leaf({0, 2, 34}, {2, -26, 52}, {0, -26, 32}, 0x5ab04a); m.Ball({12, 0, -4}, {15, 9, 9}, c); }},
		{"acorn", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -40}, {{0, 0}, {12, 9}, {24, 24}, {27, 42}}, 9, c); m.Lathe({0, 0, 0}, {{28, 0}, {32, 5}, {24, 20}, {0, 26}}, 10, d); m.Path({{0, 0, 24}, {0, 5, 34}, {0, 12, 40}}, 4, 3, 5, kWood); }},
		{"crown", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -26}, {{34, 0}, {38, 5}, {36, 14}}, 12, c); for (int i = 0; i < 7; ++i) { const Vec2 a = Turn(i, 7) * 35; m.Cone({a.x, a.y, -13}, 11, i % 2 ? 26.f : 38.f, 5, c); m.Ball({a.x, a.y, i % 2 ? 14.f : 26.f}, {5, 5, 5}, d); } for (int i = -1; i <= 1; ++i) m.Ball({35.f - 5 * std::fabs(F(i)), F(i) * 17, -18}, {4, 5, 5}, i ? d : kWhite); }},
		{"gem", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({}, {{0, -40}, {38, 6}, {24, 26}}, 8, c, .85f); m.Grade(c, .78f, 1.24f); m.Lathe({0, 0, 26}, {{18, 0}, {0, 1}}, 8, Shade(c, 1.4f), .85f); m.Leaf({30, -9, 16}, {33, -4, 8}, {26, -13, 6}, kWhite); m.Ball({0, 40, 30}, {4, 4, 4}, d); }},
		{"shell", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({-6, 0, -4}, {30, 42, 34}, c, 0, 1, true); m.Grade(c, .82f, 1.15f); for (int i = -1; i <= 1; ++i) m.Path({{8, F(i) * 34, -22}, {24, F(i) * 19, 4}, {4, F(i) * 9, 31}}, 4, 3, 5, d); m.Lathe({-6, 0, -36}, {{28, 0}, {42, 5}, {40, 11}}, 11, d); }},
		{"stinger", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, -12, -18}, {23, 23, 23}, c, 0, 1, true); m.Path({{0, -8, 0}, {0, 10, 22}, {0, 34, 26}, {0, 46, 8}}, 14, 0, 7, d); m.Ball({0, 46, -4}, {4, 4, 6}, 0xc8ff5a); }},
		{"feather", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, {{-6, -34}, {-22, -8}, {-22, 18}, {-6, 44}, {14, 52}, {18, 26}, {12, -6}, {0, -34}}, 5, c); m.Path({{4, -6, -52}, {6, -2, -20}, {4, 10, 48}}, 3, 1, 5, kWhite); Plate(m, {{2, 30}, {14, 52}, {-8, 42}}, 7, d); }},
		{"beak", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -34, 10}, {0, 6, 14}, {0, 32, 0}, {0, 36, -28}}, 22, 0, 8, c); m.Path({{0, -32, -12}, {0, 2, -12}, {0, 20, -20}}, 14, 1, 7, Shade(c, .75f)); m.Lathe({0, -32, -16}, {{16, 0}, {25, 8}, {25, 30}, {14, 40}}, 8, d); }},
		{"cloth", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -26, 18}, {0, 26, 18}, 20, 20, 10, c); m.Tube({0, 26, 18}, {0, 27, 18}, 9, 9, 8, d); for (int i = 0; i < 3; ++i) { const float y = -26.f + 17.3f * F(i); m.Leaf({19, y, 14}, {19, y + 17.3f, 14}, {14, y + 17.3f, -30.f - 8 * F(i % 2)}, i % 2 ? c : Shade(c, .84f)); m.Leaf({19, y, 14}, {14, y + 17.3f, -30.f - 8 * F(i % 2)}, {14, y, -40.f + 8 * F(i % 2)}, i % 2 ? c : Shade(c, .84f)); } m.Tube({0, -10, 18}, {0, -4, 18}, 21, 21, 10, d); }},
		{"amulet", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 24, 28, 4, kGold, 14, {0, 0, 24}); m.Tube({-5, 0, -16}, {5, 0, -16}, 25, 25, 10, kGold); m.Tube({5, 0, -16}, {9, 0, -16}, 18, 14, 8, c); m.Ball({9, 0, -16}, {5, 7, 7}, d); }},
		{"scarab", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) { m.Ball({0, s * 11, -8}, {18, 19, 30}, c, 0, 1, true); for (int i = 0; i < 3; ++i) m.Path({{0, s * 22, 6.f - 15 * F(i)}, {0, s * 38, 14.f - 18 * F(i)}, {0, s * 46, 4.f - 20 * F(i)}}, 4, 1, 4, d); } m.Ball({2, 0, 26}, {15, 18, 13}, d, 0, 1, true); for (const float s : kSides) m.Path({{4, s * 7, 36}, {4, s * 14, 48}, {4, s * 5, 54}}, 4, 1, 4, d); m.Block({17, 0, -8}, {4, 4, 48}, 1, kGold); }},
		{"hide", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, {{-20, 44}, {-10, 34}, {10, 34}, {20, 44}, {24, 24}, {46, 26}, {34, 8}, {30, -14}, {44, -34}, {22, -28}, {0, -46}, {-22, -28}, {-44, -34}, {-30, -14}, {-34, 8}, {-46, 26}, {-24, 24}}, 7, c); for (int i = 0; i < 3; ++i) m.Ball({6, -13.f + 13 * F(i), 8.f - 15 * F(i % 2)}, {4, 7, 6}, d); }},
		{"dust", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -34}, {{44, 0}, {36, 9}, {18, 24}, {0, 34}}, 11, c); m.Grade(c, .85f, 1.16f); for (int i = 0; i < 7; ++i) { const float a = .9f * F(i), r = 14.f + 4 * F(i); const Vec3 p{8, std::cos(a) * r, 14 + std::sin(a) * r * .7f}; m.Cone(p, 4, 7, 4, i % 2 ? d : c); m.Cone(p - Vec3{0, 0, 7}, 0, 7, 4, i % 2 ? d : c, 4); } }},
		{"ring", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 24, 34, 14, c, 14, {0, 0, -8}); UprightRing(m, 27, 31, 17, Shade(c, 1.25f), 14, {0, 0, -8}); Gem(m, {0, 0, 32}, 14, 9, 12, d); }},
		{"bottle", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -40}, {{16, 0}, {28, 9}, {30, 26}, {19, 44}, {10, 52}}, 10, c); m.Grade(c, .8f, 1.25f); m.Lathe({0, 0, 11}, {{9, 0}, {9, 14}, {13, 15}, {13, 20}}, 9, 0xe8f4ff); m.Lathe({0, 0, 30}, {{8, 0}, {10, 10}}, 8, kWood); m.Ball({25, 9, -14}, {5, 5, 9}, kWhite); m.Ball({27, -8, -22}, {5, 6, 6}, d); }},
		{"plate", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, {{-34, 36}, {0, 42}, {34, 36}, {36, 0}, {22, -28}, {0, -44}, {-22, -28}, {-36, 0}}, 14, c); Plate(m, {{-13, 13}, {0, 24}, {13, 13}, {9, -10}, {0, -20}, {-9, -10}}, 9, d, {9, 0, 0}); for (const float s : kSides) for (const float z : {26.f, -4.f}) m.Ball({7, s * 25, z}, {4, 4, 4}, kGold); }},
		{"pincer", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 0, -44}, {0, 0, -26}}, 10, 13, 7, d); m.Ball({0, 0, -12}, {18, 24, 20}, c, 0, 1, true); m.Path({{0, -12, 0}, {0, -30, 18}, {0, -24, 40}, {0, -4, 50}}, 15, 1, 7, c); m.Path({{0, 12, 0}, {0, 26, 14}, {0, 22, 30}, {0, 6, 40}}, 11, 1, 7, d); }},
		{"sceptre", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -28, -42}, {0, 10, 12}, 5, 5, 7, kGold); m.Ball({0, -30, -44}, {8, 8, 8}, d); m.Lathe({0, 14, 12}, {{8, 0}, {15, 7}, {9, 13}}, 8, kGold); m.Ball({0, 17, 34}, {16, 16, 16}, c, 0, 1, true); for (const float s : kSides) m.Path({{0, 14 + s * 9, 20}, {0, 17 + s * 25, 34}, {0, 17 + s * 13, 56}}, 5, 1, 5, kGold); }},
		{"mask", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {15, 31, 40}, c, 0, 1, true); for (const float s : kSides) { m.Ball({13, s * 12, 7}, {5, 8, 5}, kDark); m.Path({{12, s * 5, 17}, {11, s * 22, 20}}, 3, 1, 4, d); m.Path({{0, s * 26, 20}, {-4, s * 40, 34}, {-2, s * 38, 52}}, 7, 0, 5, d); } m.Path({{16, 0, 8}, {21, 0, -6}}, 3, 6, 5, d); m.Tube({13, -9, -21}, {13, 9, -21}, 3, 3, 5, kDark); }},
		{"segment", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 3; ++i) m.Lathe({0, 0, -34.f + 23 * F(i)}, {{25, 0}, {34, 7}, {33, 16}, {24, 22}}, 11, i % 2 ? d : c); m.Lathe({0, 0, 34}, {{20, 0}, {0, 2}}, 10, 0xffb0a0); }},
		{"pearl", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -38}, {{16, 0}, {42, 10}, {45, 17}, {34, 14}}, 11, d); m.Ball({0, 0, 0}, {28, 28, 28}, c, 0, 1, true); m.Grade(c, .84f, 1.2f); m.Ball({22, 9, 12}, {5, 7, 7}, kWhite); }},
		{"crystal", [](Mesh& m, uint32_t c, uint32_t d) { const float p[5][3] = {{0, 48, 15}, {-22, 26, 11}, {24, 20, 10}, {-36, 4, 8}, {38, 0, 7}}; for (int i = 0; i < 5; ++i) m.Path({{0, p[i][0] * .35f, -40}, {i % 2 ? 9.f : 3.f, p[i][0] * .8f, p[i][1] - 26}, {0, p[i][0] * 1.05f, p[i][1]}}, p[i][2], 0, 6, i % 2 ? Shade(c, .82f) : c); m.Grade(c, .9f, 1.18f); m.Ball({4, 0, -40}, {18, 30, 9}, d, .15f, 3); }},
		{"flake", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 6; ++i) { const Vec2 a = Vec2::FromAngle(kPi / 2 + kPi / 3 * F(i)), n{-a.y, a.x}; m.Tube({0, a.x * 5, a.y * 5}, {0, a.x * 46, a.y * 46}, 5, 2.5f, 5, c); for (const float s : kSides) { const Vec2 p = a * 26, q = a * 38 + n * (s * 14); m.Tube({0, p.x, p.y}, {0, q.x, q.y}, 3.5f, 1.5f, 4, d); } } m.Ball({}, {9, 11, 11}, kWhite); }},
		{"ball", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, -8, -12}, {30, 30, 30}, c, 0, 1, true); m.Ball({4, 24, 18}, {17, 17, 17}, Shade(c, .92f), 0, 1, true); m.Ball({18, 0, 0}, {5, 6, 6}, d); m.Ball({6, -30, 26}, {8, 8, 8}, c); }},
		{"carrot", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 18, 20}, {0, 2, -8}, {0, -22, -46}}, 16, 1, 8, 0xff8a2a); for (int i = -1; i <= 1; ++i) m.Path({{0, 20, 22}, {0, 28 + F(i) * 9, 36}, {0, 32 + F(i) * 18, 52.f - 5 * std::fabs(F(i))}}, 6, 0, 5, 0x5ac04a); for (int i = 0; i < 3; ++i) m.Ball({12.f - 2 * F(i), 14.f - 11 * F(i), 8.f - 16 * F(i)}, {3, 6, 2}, i % 2 ? c : d); }},
		{"hat", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -28}, {{26, 0}, {46, 2}, {45, 7}, {27, 9}, {25, 34}, {30, 56}, {0, 57}}, 12, kDark); m.Lathe({0, 0, -20}, {{28, 0}, {27, 10}}, 12, c); Plate(m, StarShape(5, 11, 5), 4, d, {28, 0, -14}); }},
		{"horn", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -26, -30}, {0, 6, -26}, {0, 28, -2}, {0, 22, 26}, {0, 2, 46}}, 17, 0, 8, c); m.Tube({0, -34, -31}, {0, -22, -30}, 20, 18, 8, d); m.Tube({0, -4, -28}, {0, 2, -26.6f}, 16.5f, 16, 8, d); }},
		{"tongue", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -40, 22}, {10, -14, 26}, {14, 8, 6}, {8, 14, -20}, {2, 34, -32}, {0, 44, -14}}, 12, 7, 7, 0xff7a90); m.Ball({0, 45, -8}, {12, 12, 12}, 0xff9aac, 0, 1, true); m.Ball({0, -42, 22}, {15, 11, 15}, c); m.Ball({12, 12, 20}, {4, 5, 5}, d); }},
		{"stone", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 0, -8}, {34, 40, 30}, c, .16f, 6, true); m.Grade(c, .78f, 1.18f); m.Path({{30, -16, 8}, {35, -2, -4}, {31, 12, -10}, {26, 18, -24}}, 4, 2, 4, d); m.Ball({10, 30, -30}, {14, 15, 11}, Shade(c, .86f), .18f, 3); }},
		{"wing", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 5; ++i) { const float a = 1.35f - .42f * F(i), l = 82.f - 9 * F(i); const Vec2 e = Vec2::FromAngle(a), n{-e.y, e.x}; const Vec2 o{-36, -30}; Plate(m, {o, o + e * (l * .55f) + n * 8, o + e * l, o + e * (l * .55f) - n * 8}, 3, i % 2 ? Shade(c, .84f) : c, {F(i), 0, 0}); } m.Path({{2, -40, -36}, {4, -34, -4}, {3, -20, 40}}, 7, 2, 6, d); }},
		{"petal", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 5; ++i) { Mesh p; Plate(p, {{0, 4}, {15, 24}, {9, 44}, {0, 48}, {-9, 44}, {-15, 24}}, 6, i % 2 ? Shade(c, .86f) : c); const float a = 2 * kPi * F(i) / 5; for (Tri& t : p.tris) { const auto turn = [a](Vec3 v) { return Vec3{v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a)}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } } m.Ball({4, 0, 0}, {9, 12, 12}, kGold); m.Ball({12, 0, 0}, {4, 6, 6}, d); }},
		{"bulb", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -36}, {{9, 0}, {28, 13}, {32, 28}, {20, 50}, {5, 66}}, 9, c); m.Grade(c, .82f, 1.14f); for (int i = -1; i <= 1; ++i) m.Path({{0, 0, 26}, {0, F(i) * 10, 38}, {0, F(i) * 24, 50}}, 5, 0, 5, d); for (int i = 0; i < 6; ++i) m.Cone({28, -20.f + 8 * F(i), -12}, 4, 9, 4, kWhite); }},
		{"medal", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) { m.Leaf({0, s * 4, 4}, {0, s * 28, 46}, {0, s * 9, 46}, d); m.Leaf({0, s * 4, 4}, {0, s * 18, 6}, {0, s * 28, 46}, Shade(d, .8f)); } m.Tube({-5, 0, -14}, {5, 0, -14}, 28, 28, 12, c); Plate(m, StarShape(5, 20, 9), 5, Shade(c, 1.3f), {6, 0, -14}); }},
		{"bubble", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, -4, -6}, {33, 33, 33}, c, 0, 1, true); m.Grade(c, .85f, 1.2f); m.Ball({26, -16, 8}, {5, 7, 10}, kWhite); m.Ball({30, -4, 18}, {3, 5, 4}, kWhite); m.Ball({4, 32, 24}, {13, 13, 13}, Shade(c, 1.1f), 0, 1, true); m.Ball({6, 34, -26}, {8, 8, 8}, d); }},
		{"flame", [](Mesh& m, uint32_t c, uint32_t d) { Flame(m, {0, 0, -8}, 74, c); m.Ball({0, 0, -42}, {14, 24, 6}, d, .1f, 4); }},
		{"powder", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -40}, {{20, 0}, {32, 12}, {31, 28}, {16, 46}}, 10, 0xb08858); m.Lathe({0, 0, 4}, {{15, 0}, {19, 4}, {15, 8}}, 10, d); m.Lathe({0, 0, 11}, {{16, 0}, {26, 12}, {22, 13}}, 10, 0xc89a68); m.Lathe({0, 0, 20}, {{22, 0}, {12, 12}, {0, 18}}, 9, c); Plate(m, StarShape(4, 13, 5), 4, c, {31, 0, -18}); }},
		{"scale", [](Mesh& m, uint32_t c, uint32_t d) { const auto one = [&m](Vec3 at, float s, uint32_t q) { Plate(m, {{-24 * s, 16 * s}, {0, 30 * s}, {24 * s, 16 * s}, {20 * s, -10 * s}, {0, -36 * s}, {-20 * s, -10 * s}}, 10 * s, q, at); }; one({-6, -18, 18}, .8f, d); one({-6, 20, 20}, .8f, Shade(c, .8f)); one({4, 0, -8}, 1.1f, c); m.Path({{16, 0, 16}, {17, 0, -6}, {8, 0, -40}}, 2.5f, 1, 4, Shade(c, 1.35f)); }},
		{"dragonhead", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {26, 28, 25}, c, 0, 1, true); m.Path({{14, 0, -4}, {40, 0, -9}}, 19, 13, 7, c); for (const float s : kSides) { m.Path({{-8, s * 14, 16}, {-16, s * 28, 34}, {-6, s * 32, 52}}, 8, 0, 6, d); m.Ball({22, s * 15, 9}, {6, 7, 8}, 0xffe86a); m.Ball({27, s * 15, 9}, {3, 2.5f, 6}, kDark); m.Ball({49, s * 6, -4}, {3, 3, 3}, kDark); m.Cone({44, s * 8, -26}, 0, 12, 4, kWhite, 4); m.Leaf({-8, s * 22, 4}, {-24, s * 46, 10}, {-16, s * 22, -14}, d); } }},
		{"herb", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = -2; i <= 2; ++i) { const float y = F(i) * 15, h = 40.f - 6 * std::fabs(F(i)); m.Path({{0, 0, -40}, {4, y * .6f, -6}, {0, y * 1.6f, h}}, 4, 1, 5, 0x4a9a4a); for (int j = 0; j < 3; ++j) { const float t = .35f + .25f * F(j); const Vec3 p{3, y * 1.6f * t, -40 + (h + 40) * t}; m.Leaf(p, p + Vec3{4, 13, 12}, p + Vec3{0, 3, 17}, i % 2 ? c : 0x7ad05a); m.Leaf(p, p + Vec3{4, -13, 12}, p + Vec3{0, -3, 17}, i % 2 ? c : 0x5ab04a); } } m.Lathe({0, 0, -24}, {{10, 0}, {12, 4}, {10, 9}}, 8, d); }},
		{"ladle", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 34, 48}, {0, 26, 40}, {0, 6, 0}, {0, -4, -18}}, 4, 5, 6, kWood); m.Lathe({0, -14, -44}, {{10, 0}, {25, 11}, {28, 26}, {24, 27}, {20, 18}}, 10, 0x8a8f9a); m.Lathe({0, -14, -24}, {{23, 0}, {0, 3}}, 10, c); m.Ball({6, -20, -16}, {5, 6, 6}, d); m.Ball({6, -8, -8}, {4, 4, 4}, c); }},
		{"book", [](Mesh& m, uint32_t c, uint32_t d) { m.Block({0, 0, 0}, {24, 62, 80}, 4, c); m.Block({-1, 4, 0}, {18, 62, 72}, 2, 0xfff4dc); m.Block({0, -30, 0}, {27, 8, 82}, 3, Shade(c, .75f)); Plate(m, StarShape(6, 17, 8), 5, d, {13, 2, 4}); for (const float s : kSides) m.Block({12, 24, s * 33}, {5, 12, 12}, 2, kGold); }},
		{"lily", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -32}, {{38, 0}, {46, 3}, {40, 7}}, 12, 0x5aa04a); for (int r = 0; r < 2; ++r) for (int i = 0; i < 7; ++i) { const Vec2 a = Vec2::FromAngle(2 * kPi * (F(i) + .5f * F(r)) / 7), n{-a.y, a.x}; const float o = r ? 20.f : 36.f, h = r ? 32.f : 12.f; m.Leaf({a.x * 5 + n.x * 9, a.y * 5 + n.y * 9, -22}, {a.x * 5 - n.x * 9, a.y * 5 - n.y * 9, -22}, {a.x * o, a.y * o, h}, r ? Shade(c, 1.2f) : c); } m.Ball({0, 0, -10}, {10, 10, 12}, d); }},
		{"orb", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 0, 8}, {31, 31, 31}, c, 0, 1, true); m.Grade(c, .78f, 1.25f); m.Ball({26, 11, 20}, {5, 7, 7}, kWhite); Mesh swirl; swirl.Ring(25, 34, -2, 4, 3.4f, 12, d); m.Append(swirl, {0, 0, 8}, 0, 1, .35f); m.Lathe({0, 0, -44}, {{27, 0}, {26, 7}, {16, 12}, {21, 24}}, 9, kGold); }},
		{"tail", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -34, -40}, {0, -4, -34}, {0, 14, -10}, {0, -6, 10}, {0, 4, 32}}, 10, 3, 7, c); Plate(m, {{4, 28}, {-14, 34}, {6, 56}, {24, 36}}, 7, d); }},
		{"scroll", [](Mesh& m, uint32_t c, uint32_t d) { for (const float z : {34.f, -34.f}) { m.Tube({0, -34, z}, {0, 34, z}, 9, 9, 8, 0xf0dcb0); for (const float s : kSides) m.Ball({0, s * 37, z}, {6, 6, 6}, d); } m.Block({0, 0, 0}, {5, 56, 62}, 1.5f, 0xfff0cc); for (int i = 0; i < 4; ++i) m.Block({4, i % 2 ? -5.f : 0.f, 19.f - 10 * F(i)}, {2, i % 2 ? 30.f : 40.f, 3.5f}, .8f, c); m.Ball({5, 14, -20}, {4, 9, 9}, d); }},
		{"seal", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({-6, 0, 0}, {6, 0, 0}, 38, 36, 9, d); UprightRing(m, 24, 29, 14, c); for (int i = 0; i < 5; ++i) { const Vec2 a = Vec2::FromAngle(kPi / 2 + 4 * kPi * F(i) / 5) * 26, b = Vec2::FromAngle(kPi / 2 + 4 * kPi * F(i + 1) / 5) * 26; m.Tube({8, a.x, a.y}, {8, b.x, b.y}, 2.5f, 2.5f, 4, c); } }},
		{"trident", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, 0, -54}, {0, 0, 16}, 4, 4, 6, d); m.Path({{0, -20, 40}, {0, -18, 16}, {0, 0, 8}, {0, 18, 16}, {0, 20, 40}}, 4.5f, 4.5f, 6, c); for (int i = -1; i <= 1; ++i) m.Path({{0, F(i) * 20, i ? 36.f : 12.f}, {0, F(i) * 20, i ? 42.f : 40.f}, {0, F(i) * 21, i ? 58.f : 66.f}}, 8, 0, 4, c); m.Ball({4, 0, 10}, {6, 7, 7}, kRed); }},
		{"bone", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -20, -20}, {0, 20, 20}, 8, 8, 8, c); for (const float s : kSides) { m.Ball({0, s * 30, s * 20}, {12, 12, 12}, c, 0, 1, true); m.Ball({0, s * 20, s * 30}, {12, 12, 12}, c, 0, 1, true); } m.Tube({0, -4, -4}, {0, 4, 4}, 10, 10, 8, d); }},
		{"skull", [](Mesh& m, uint32_t c, uint32_t d) { Skull(m, {0, 0, 8}, 34, Shade(c, 1.15f), d); }},
		{"wisp", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 0, -8}, {25, 25, 25}, c, 0, 1, true); m.Path({{0, 0, 6}, {0, 14, 26}, {0, 4, 40}, {0, 16, 54}}, 20, 0, 8, c); m.Path({{0, -10, 6}, {0, -20, 22}, {0, -14, 36}}, 10, 0, 6, d); for (const float s : kSides) m.Ball({22, s * 9, -6}, {4, 5, 7}, kDark); m.Ball({-2, 32, -30}, {6, 6, 6}, d); m.Ball({-2, -34, -24}, {5, 5, 5}, c); }},
		{"meat", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 8, 10}, {24, 32, 26}, c, 0, 1, true); m.Path({{0, -14, -8}, {0, -34, -28}}, 6, 6, 7, kBone); for (const float s : kSides) m.Ball({0, -36 + s * 5, -32 - s * 5}, {7, 8, 8}, kBone); m.Ball({19, 14, 12}, {8, 15, 11}, d); }},
		{"arrow", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -34, -34}, {0, -2, -2}, 3.5f, 3.5f, 6, kWood); m.Tube({0, 6, 0}, {0, 28, 26}, 3.5f, 3.5f, 6, kWood); Plate(m, {{24, 20}, {46, 46}, {18, 32}, {27, 29}}, 6, kSteel); for (const float s : kSides) m.Leaf({0, -22, -22}, {0, -34 - s * 10, -34 + s * 10}, {0, -46, -46}, s > 0 ? c : d); }},
		{"quiver", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 12, -44}, {0, -8, 14}}, 13, 18, 9, c); m.Path({{0, -6, 8}, {0, -8, 15}}, 20, 21, 9, kGold); m.Path({{0, 8, -34}, {0, 6, -28}}, 16, 16.5f, 9, kGold); for (int i = -1; i <= 1; ++i) { m.Tube({0, -8 + F(i) * 9, 12}, {0, -16 + F(i) * 11, 38}, 2.2f, 2.2f, 5, kWood); m.Leaf({0, -13 + F(i) * 10, 28}, {4, -8 + F(i) * 11, 46}, {0, -19 + F(i) * 12, 50}, i ? d : kWhite); m.Leaf({0, -13 + F(i) * 10, 28}, {-3, -25 + F(i) * 11, 42}, {0, -19 + F(i) * 12, 50}, i ? d : kWhite); } }},
		{"banner", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -30, -52}, {0, -30, 48}, 3.5f, 3.5f, 6, kWood); m.Cone({0, -30, 46}, 6, 14, 4, kGold); Plate(m, {{-28, 42}, {38, 38}, {30, 20}, {40, 4}, {26, 0}, {30, -20}, {12, -10}, {4, -26}, {-10, -8}, {-28, -14}}, 5, c); Plate(m, StarShape(4, 14, 5), 4, d, {5, 2, 16}); }},
		{"helm", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -36}, {{28, 0}, {33, 14}, {32, 36}, {20, 56}, {0, 62}}, 10, c); m.Grade(c, .82f, 1.2f); m.Block({30, 0, -4}, {8, 48, 8}, 2, kDark); m.Block({32, 0, -20}, {7, 7, 32}, 2, kGold); for (int i = 0; i < 4; ++i) m.Path({{-4.f * F(i), 0, 24}, {-9.f * F(i), 0, 44.f - 3 * F(i)}, {-16.f - 9 * F(i), 0, 42.f - 11 * F(i)}}, 6, 1, 5, d); }},
		{"vertebra", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -16}, {{22, 0}, {17, 12}, {17, 20}, {22, 32}}, 9, c); m.Lathe({0, 0, 16}, {{14, 0}, {0, 1}}, 9, d); for (const float s : kSides) m.Path({{0, s * 15, 0}, {0, s * 32, 7}, {0, s * 48, -4}}, 10, 2, 6, c); m.Path({{0, 0, 14}, {-6, 0, 30}, {2, 0, 50}}, 10, 2, 6, c); }},
		{"rib", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 3; ++i) { const float r = 40.f - 11 * F(i); m.Path({{0, -r * .9f, -30}, {0, -r, 0}, {0, -r * .55f, 28.f - 6 * F(i)}, {0, r * .3f, 36.f - 9 * F(i)}, {0, r, 12.f - 6 * F(i)}}, 6, 1, 6, i % 2 ? Shade(c, .84f) : c); } m.Ball({0, -34, -32}, {9, 12, 9}, d); }},
		{"jaw", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) { m.Path({{-14, -36, s * 14}, {12, -22, s * 26}, {20, 0, s * 29}, {12, 22, s * 26}, {-14, 36, s * 14}}, 8, 8, 7, c); for (int i = -2; i <= 2; ++i) { const float y = F(i) * 12, x = 20.f - 3 * std::fabs(F(i)); if (s > 0) m.Cone({x, y, 6}, 0, 19, 4, kWhite, 6); else m.Cone({x, y, -25}, 6, 19, 4, kWhite); } } for (const float s : kSides) m.Ball({-14, s * 37, 0}, {8, 8, 13}, d); }},
		{"fin", [](Mesh& m, uint32_t c, uint32_t d) { const Vec2 o{-34, -34}; for (int i = 0; i < 5; ++i) { const Vec2 a = Vec2::FromAngle(.05f + .36f * F(i)), b = Vec2::FromAngle(.05f + .36f * F(i + 1)); const float l = 60.f + 9 * F(i); Plate(m, {o, o + a * l, o + (a + b) * (l * .44f), o + b * (l + 9)}, 3, i % 2 ? Shade(c, .84f) : c); m.Tube({2, o.x, o.y}, {2, o.x + a.x * l, o.y + a.y * l}, 3, 1, 4, d); } m.Ball({0, -34, -34}, {10, 13, 13}, d); }},
		{"tentacle", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -18, -46}, {0, -26, -16}, {0, -4, 8}, {0, 24, 6}, {0, 28, 28}, {0, 6, 42}, {0, -6, 32}}, 15, 3, 8, c); const float p[6][2] = {{-18, -34}, {-16, -12}, {0, 0}, {18, -2}, {24, 16}, {10, 34}}; for (int i = 0; i < 6; ++i) m.Ball({12.f - 1.4f * F(i), p[i][0], p[i][1]}, {4, 6.f - .5f * F(i), 6.f - .5f * F(i)}, d); }},
		{"bell", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -30}, {{42, 0}, {36, 10}, {28, 30}, {23, 50}, {10, 62}, {0, 64}}, 11, c); m.Grade(c, .82f, 1.22f); m.Lathe({0, 0, -31}, {{43, 0}, {45, 3}, {40, 8}}, 11, d); m.Ball({6, 0, -34}, {10, 10, 10}, d); UprightRing(m, 6, 11, 6, kGold, 10, {0, 0, 40}); }},
		{"spark", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, {{8, 52}, {-28, -2}, {-4, 0}, {-12, -50}, {28, 10}, {4, 8}}, 12, c); for (int i = 0; i < 5; ++i) { const Vec2 a = Turn(i, 5) * 44; m.Tube({0, a.x * .8f, a.y * .8f}, {0, a.x * 1.1f, a.y * 1.1f}, 4, 0, 4, d); } }},
		{"spike", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 5; ++i) { const float a = kPi / 2 + .5f * F(i - 2); m.Path({{0, 0, -34}, {6, std::cos(a) * 32, -34 + std::sin(a) * 38}, {0, std::cos(a) * 62, -34 + std::sin(a) * (i == 2 ? 88.f : 74.f)}}, 11, 0, 6, i % 2 ? Shade(c, .82f) : c); } m.Ball({0, 0, -36}, {20, 26, 13}, d, .08f, 3); }},
		{"sucker", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({-14, 0, 0}, {6, 0, 0}, 30, 42, 12, c); m.Tube({5, 0, 0}, {8, 0, 0}, 33, 32, 12, d); m.Tube({7, 0, 0}, {10, 0, 0}, 19, 17, 10, Shade(c, .65f)); for (int i = 0; i < 8; ++i) { const Vec2 a = Turn(i, 8) * 27; m.Ball({9, a.x, a.y}, {3, 5, 5}, kWhite); } }},
		{"sail", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 5; ++i) { const float y = -36.f + 18 * F(i); m.Leaf({i % 2 ? 8.f : -2.f, y - 9, 36}, {i % 2 ? -2.f : 8.f, y + 9, 36}, {0, y - 5, -36.f + 14 * F(i % 2)}, i % 2 ? Shade(c, .84f) : c); m.Leaf({i % 2 ? -2.f : 8.f, y + 9, 36}, {0, y + 13, -22.f - 14 * F(i % 2)}, {0, y - 5, -36.f + 14 * F(i % 2)}, i % 2 ? Shade(c, .84f) : c); } m.Tube({0, -48, 38}, {0, 48, 38}, 5, 5, 6, d); for (const float s : kSides) m.Ball({0, s * 49, 38}, {8, 8, 8}, kGold); }},
		{"coral", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 0, -44}, {4, -4, -10}, {0, 2, 44}}, 11, 5, 7, c); m.Path({{2, -2, -16}, {8, -24, 0}, {0, -30, 28}}, 8, 4, 6, c); m.Path({{2, 0, -4}, {-4, 24, 8}, {0, 30, 36}}, 8, 4, 6, Shade(c, .84f)); m.Path({{4, -25, 2}, {4, -42, 10}}, 6, 3, 5, c); for (const Vec3& p : {Vec3{0, 2, 46}, Vec3{0, -30, 30}, Vec3{0, 30, 38}, Vec3{4, -43, 11}}) m.Ball(p, {7, 7, 7}, d); }},
		{"propeller", [](Mesh& m, uint32_t c, uint32_t d) { for (int i = 0; i < 3; ++i) { const Vec2 a = Vec2::FromAngle(.5f + 2.094f * F(i)), n{-a.y, a.x}; Plate(m, {a * 8, a * 26 + n * 15, a * 48 + n * 11, a * 50 - n * 3, a * 24 - n * 7}, 5, i ? c : Shade(c, .84f)); } m.Tube({-9, 0, 0}, {13, 0, 0}, 11, 9, 9, d); m.Ball({14, 0, 0}, {5, 7, 7}, kGold); }},
		{"lens", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 27, 35, 13, d, 16, {0, 0, 8}); m.Tube({-3, 0, 8}, {4, 0, 8}, 27, 25, 14, c); m.Leaf({6, -15, 20}, {6, -3, 26}, {6, -17, 6}, kWhite); m.Path({{0, 18, -20}, {0, 32, -46}}, 6, 7, 7, kWood); }},
		{"chip", [](Mesh& m, uint32_t c, uint32_t d) { m.Block({}, {14, 62, 62}, 4, 0x2a4a3a); m.Block({8, 0, 0}, {8, 34, 34}, 3, c); m.Ball({12, -9, 9}, {2, 4, 4}, d); for (int i = -2; i <= 2; ++i) for (const float s : kSides) { m.Block({0, s * 37, F(i) * 12}, {6, 15, 5}, 1, kGold); m.Block({0, F(i) * 12, s * 37}, {6, 5, 15}, 1, kGold); } }},
		{"nut", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 14, 30, 16, c, 6, {0, -14, 12}); m.Tube({0, 24, -30}, {0, 8, -48}, 0, 0, 3, c); m.Tube({0, 34, 10}, {0, 34, 24}, 17, 17, 6, d); m.Tube({0, 34, 10}, {0, 34, -40}, 9, 9, 8, c); for (int i = 0; i < 5; ++i) m.Tube({0, 34, -2.f - 8 * F(i)}, {0, 34, -5.f - 8 * F(i)}, 11.5f, 11.5f, 8, Shade(c, .78f)); }},
		{"leg", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, -36, 0}, {0, -14, 32}}, 7, 8, 7, c); m.Ball({0, -14, 34}, {11, 11, 11}, d, 0, 1, true); m.Path({{0, -14, 34}, {0, 20, 10}}, 7, 6, 7, c); m.Ball({0, 21, 9}, {9, 9, 9}, d, 0, 1, true); m.Path({{0, 21, 9}, {0, 32, -42}}, 6, 1, 6, Shade(c, .84f)); }},
		{"spring", [](Mesh& m, uint32_t c, uint32_t d) { std::vector<Vec3> p; for (int i = 0; i <= 32; ++i) { const Vec2 a = Vec2::FromAngle(kPi / 4 * F(i)) * 24; p.push_back({a.x, a.y, -36 + 2.25f * F(i)}); } m.Path(p, 4.5f, 4.5f, 5, c); for (const float z : {-44.f, 38.f}) m.Lathe({0, 0, z}, {{31, 0}, {31, 6}}, 11, d); }},
		{"ingot", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) { m.Block({0, s * 25, -22}, {60, 42, 24}, 4, s > 0 ? c : Shade(c, .86f), .8f); } m.Block({0, 0, 6}, {60, 42, 24}, 4, Shade(c, 1.12f), .8f); m.Block({0, 0, 18}, {26, 18, 3}, 1, d); }},
		{"motor", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({0, -28, 0}, {0, 20, 0}, 26, 26, 10, c); for (int i = 0; i < 4; ++i) m.Tube({0, -22.f + 11 * F(i), 0}, {0, -17.f + 11 * F(i), 0}, 29, 29, 10, Shade(c, .75f)); m.Tube({0, 20, 0}, {0, 28, 0}, 18, 15, 9, d); m.Tube({0, 28, 0}, {0, 48, 0}, 5, 5, 7, kSteel); m.Block({0, -4, -30}, {38, 44, 9}, 3, d); m.Path({{8, -24, 22}, {8, -34, 38}, {8, -46, 30}}, 3, 3, 5, kRed); }},
		{"machineheart", [](Mesh& m, uint32_t c, uint32_t d) { Mesh h; for (const float s : kSides) { h.Ball({0, s * 16, 12}, {19, 21, 20}, c, 0, 1, true); h.Path({{0, s * 22, 4}, {0, s * 13, -18}, {0, 0, -38}}, 16, 1, 7, c); } h.Path({{0, 0, 10}, {0, 0, -14}, {0, 0, -38}}, 19, 1, 7, c); m.Append(h, {}); UprightRing(m, 9, 15, 10, d, 10, {17, 0, 2}); for (int i = 0; i < 8; ++i) { const Vec2 a = Turn(i, 8) * 17; m.Block({17, a.x, 2 + a.y}, {8, 5, 5}, 1, d); } m.Path({{0, 12, 28}, {0, 16, 44}, {0, 32, 46}}, 6, 6, 7, kSteel); m.Path({{0, -12, 28}, {0, -14, 46}}, 5, 5, 7, kSteel); }},
		{"gear", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 14, 35, 14, c, 16); for (int i = 0; i < 8; ++i) { const Vec2 a = Turn(i, 8), n{-a.y, a.x}; Plate(m, {a * 32 + n * 9, a * 47 + n * 6, a * 47 - n * 6, a * 32 - n * 9}, 7, c); } UprightRing(m, 11, 17, 19, d, 12); }},
		{"card", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, {{-30, 42}, {16, 42}, {32, 26}, {32, -42}, {-30, -42}}, 6, c); m.Block({5, -2, -14}, {6, 42, 34}, 2, 0xf4f8ff); for (int i = 0; i < 3; ++i) m.Block({9, -2, -5.f - 9 * F(i)}, {2, 30, 3}, .5f, d); for (int i = 0; i < 4; ++i) m.Block({4, -20.f + 11 * F(i), 32}, {6, 6, 14}, 1, kGold); }},
		{"can", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -42}, {{30, 0}, {32, 4}, {32, 56}, {28, 62}, {12, 68}}, 11, c); m.Lathe({0, 0, -22}, {{33.5f, 0}, {33.5f, 22}}, 11, d); m.Path({{0, 0, 24}, {0, 10, 40}, {0, 32, 52}}, 7, 4, 6, kSteel); m.Lathe({33, 0, -18}, {{0, 0}, {6, 5}, {0, 15}}, 6, kDark, .5f); }},
		{"valve", [](Mesh& m, uint32_t c, uint32_t d) { UprightRing(m, 26, 35, 9, c, 14, {10, 0, 12}); for (int i = 0; i < 4; ++i) { const Vec2 a = Vec2::FromAngle(kPi / 4 + kPi / 2 * F(i)) * 28; m.Tube({10, 0, 12}, {10, a.x, 12 + a.y}, 4, 4, 5, c); } m.Ball({14, 0, 12}, {8, 9, 9}, d); m.Tube({10, 0, 12}, {-12, 0, 12}, 6, 6, 7, kSteel); m.Tube({-12, -42, -34}, {-12, 42, -34}, 12, 12, 9, d); m.Tube({-12, 0, -34}, {-12, 0, 12}, 10, 9, 8, d); }},
		{"boiler", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -38}, {{28, 0}, {33, 6}, {33, 52}, {22, 68}, {0, 72}}, 11, c); for (const float z : {-28.f, 8.f}) m.Lathe({0, 0, z}, {{33, 0}, {35, 2}, {35, 5}, {33, 7}}, 11, d); m.Tube({30, 0, -8}, {36, 0, -8}, 14, 14, 10, d); m.Tube({35, 0, -8}, {38, 0, -8}, 9, 9, 9, 0xff9a3a); m.Tube({0, 0, 32}, {0, 0, 50}, 8, 9, 8, d); m.Ball({2, 6, 54}, {10, 12, 9}, 0xf0f4f8); }},
		{"compass", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({-8, 0, -4}, {6, 0, -4}, 37, 37, 14, c); m.Tube({6, 0, -4}, {8, 0, -4}, 30, 30, 14, 0xfff8e8); Plate(m, {{0, 26}, {7, 0}, {-7, 0}}, 3, kRed, {10, 0, -4}); Plate(m, {{0, -26}, {7, 0}, {-7, 0}}, 3, d, {10, 0, -4}); m.Ball({12, 0, -4}, {3, 5, 5}, kGold); UprightRing(m, 6, 11, 6, c, 10, {0, 0, 42}); }},
		{"plan", [](Mesh& m, uint32_t c, uint32_t d) { m.Block({}, {5, 78, 62}, 2, 0x2f62b8); for (int i = -2; i <= 2; ++i) m.Block({3, F(i) * 15, 0}, {1.5f, 1.2f, 58}, .3f, 0x6a9ae0); UprightRing(m, 11, 14, 4, kWhite, 12, {4, -13, 4}); m.Block({4, 18, 6}, {3, 24, 3}, .8f, kWhite); m.Block({4, 18, -8}, {3, 24, 3}, .8f, c); m.Tube({0, 40, -31}, {0, 40, 31}, 7, 7, 8, 0x4a7ad0); m.Ball({5, 28, -24}, {3, 6, 6}, d); }},
		{"prism", [](Mesh& m, uint32_t c, uint32_t d) { m.Tube({-20, 0, -4}, {20, 0, -4}, 40, 40, 3, c); for (int i = 0; i < 4; ++i) { const uint32_t r[4] = {0xff6a6a, 0xffe06a, 0x6affa0, 0x6aa8ff}; m.Leaf({12, 10, -4}, {12, 50, 14.f - 11 * F(i)}, {12, 50, 4.f - 11 * F(i)}, r[i]); } m.Tube({12, -52, 4}, {12, -14, -2}, 2.5f, 2.5f, 4, d); }},
		{"geode", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({-8, 0, 0}, {32, 42, 38}, 0x6f6678, .1f, 5, true); m.Tube({14, 0, 0}, {21, 0, 0}, 31, 29, 10, Shade(c, .7f)); for (int i = 0; i < 9; ++i) { const Vec2 a = Turn(i, 9) * (i % 2 ? 21.f : 13.f); m.Path({{16, a.x, a.y}, {28, a.x * .9f, a.y * .9f}, {i % 2 ? 36.f : 44.f, a.x * .6f, a.y * .6f}}, 8, 0, 5, i % 2 ? c : d); } }},
		{"egg", [](Mesh& m, uint32_t c, uint32_t d) { m.Lathe({0, 0, -32}, {{10, 0}, {27, 12}, {30, 30}, {22, 54}, {10, 68}, {0, 72}}, 10, c); m.Grade(c, .84f, 1.2f); m.Path({{0, -34, -30}, {24, -18, -36}, {32, 0, -36}, {24, 18, -36}, {0, 34, -30}}, 9, 9, 6, 0xb08850); for (int i = 0; i < 5; ++i) m.Ball({25.f - 2 * F(i % 2), -14.f + 9 * F(i % 4), -8.f + 11 * F(i)}, {4, 6, 6}, d); }},
		{"star", [](Mesh& m, uint32_t c, uint32_t d) { Plate(m, StarShape(5, 48, 21), 17, c); for (int i = 0; i < 4; ++i) { const Vec2 a = Vec2::FromAngle(.3f + 1.7f * F(i)) * 48; m.Ball({4, a.x, a.y}, {4, 4, 4}, d); } }},
		{"comet", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({0, 20, -20}, {21, 21, 21}, c, 0, 1, true); for (int i = -1; i <= 1; ++i) m.Path({{0, 14 + F(i) * 10, -12 + F(i) * 10}, {0, -10 + F(i) * 12, 14 + F(i) * 12}, {0, -40 + F(i) * 9, 46 + F(i) * 9}}, i ? 9.f : 13.f, 0, 6, i ? d : Shade(c, 1.2f)); m.Ball({15, 24, -14}, {7, 9, 9}, kWhite); }},
		{"void", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {22, 22, 22}, 0x140a24, 0, 1, true); UprightRing(m, 27, 35, 6, c, 18, {}, 5.2f); UprightRing(m, 39, 43, 5, d, 18, {}, 4.4f, 2.4f); for (int i = 0; i < 4; ++i) { const Vec2 a = Turn(i, 4) * 48; m.Ball({0, a.x, a.y}, {4, 4, 4}, kWhite); } m.Leaf({21, -9, 9}, {21, 0, 13}, {22, -10, 1}, 0x5a3a9a); }},
		{"belt", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {22, 22, 22}, c, 0, 1, true); for (int i = 0; i < 12; ++i) { const Vec2 a = Turn(i, 12); const float r = 6.f + 2.5f * F(i % 3); m.Ball({a.x * 40, a.y * 46, a.y * 15}, {r, r, r}, i % 2 ? d : Shade(d, .75f), .2f, static_cast<uint32_t>(i + 1)); } }},
		{"stomach", [](Mesh& m, uint32_t c, uint32_t d) { m.Path({{0, 14, 46}, {0, 10, 26}, {0, -2, 8}, {0, -14, -14}, {0, 6, -32}, {0, 34, -24}, {0, 42, -6}}, 8, 8, 8, c); m.Ball({0, -6, -10}, {25, 28, 25}, c, 0, 1, true); m.Ball({22, -10, -8}, {5, 14, 11}, kDark); for (int i = -1; i <= 1; ++i) m.Cone({27, -10.f + F(i) * 7, -4}, 0, 8, 4, kWhite, 3); m.Ball({16, 10, -24}, {6, 7, 7}, d); }},
		{"brain", [](Mesh& m, uint32_t c, uint32_t d) { for (const float s : kSides) for (int i = 0; i < 4; ++i) { const Vec2 a = Vec2::FromAngle(.3f + .75f * F(i)); m.Ball({(i % 2 ? 9.f : -3.f), s * (13 + 9 * std::fabs(a.y)), 4 + a.x * 22}, {21, 16, 16}, (i % 2) ? c : Shade(c, .86f), 0, 1, true); } m.Path({{0, 0, -14}, {0, 3, -44}}, 9, 4, 7, d); for (int i = 0; i < 3; ++i) m.Ball({0, -44.f + 44 * F(i), 40.f + 8 * F(i % 2)}, {5, 5, 5}, d); }},
		{"world", [](Mesh& m, uint32_t c, uint32_t d) { m.Ball({}, {33, 33, 33}, 0x3a8ae0, 0, 1, true); for (const Vec3& p : {Vec3{24, -10, 14}, Vec3{26, 14, -8}, Vec3{12, 20, 20}, Vec3{16, -20, -16}}) m.Ball(p, {11, 14, 11}, 0x5ac05a, .15f, 4); Mesh r; r.Ring(41, 49, -1.5f, 3, 2 * kPi, 20, c); m.Append(r, {}, 0, 1, .35f); m.Ball({40, 20, 12}, {6, 6, 6}, d); }},
	};
	return all;
}
void Coin(Mesh& m, Vec3 at, float r) { m.Tube(at - Vec3{r * .18f, 0, 0}, at + Vec3{r * .18f, 0, 0}, r, r, 14, kGold); m.Tube(at + Vec3{r * .18f, 0, 0}, at + Vec3{r * .26f, 0, 0}, r * .72f, r * .7f, 12, 0xffde7a); Plate(m, StarShape(4, r * .46f, r * .18f), r * .16f, 0xd8922a, at + Vec3{r * .26f, 0, 0}); }
void Boot(Mesh& m, uint32_t c, uint32_t trim) { m.Path({{-8, -14, 38}, {-8, -14, 8}, {-6, -12, -20}}, 17, 15, 8, c); m.Path({{-6, -12, -22}, {4, 8, -26}, {4, 30, -30}}, 16, 12, 8, c); m.Block({0, 6, -42}, {34, 70, 9}, 3, trim); m.Lathe({-8, -14, 32}, {{18, 0}, {21, 4}, {18, 11}}, 9, trim); }
const std::vector<std::pair<std::string, Maker>>& Signs()
{
	static const std::vector<std::pair<std::string, Maker>> all = {
		{"coin", [](Mesh& m, uint32_t, uint32_t) { Coin(m, {}, 42); }},
		{"coins", [](Mesh& m, uint32_t, uint32_t) { for (int i = 0; i < 4; ++i) m.Lathe({-6, -20, -40.f + 11 * F(i)}, {{24, 0}, {25, 2}, {25, 8}, {24, 10}}, 12, i % 2 ? 0xffde7a : kGold); for (int i = 0; i < 2; ++i) m.Lathe({-2, 26, -40.f + 11 * F(i)}, {{22, 0}, {23, 2}, {23, 8}, {22, 10}}, 12, i % 2 ? 0xffde7a : kGold); Coin(m, {14, 14, 14}, 26); }},
		{"lock", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, 0, -16}, {26, 62, 50}, 7, kGold); m.Path({{0, -20, 6}, {0, -20, 26}, {0, 0, 44}, {0, 20, 26}, {0, 20, 6}}, 6.5f, 6.5f, 7, kSteel); m.Ball({13, 0, -10}, {3, 8, 8}, kDark); m.Block({13, 0, -24}, {5, 7, 18}, 1.5f, kDark); }},
		{"play", [](Mesh& m, uint32_t, uint32_t) { for (const float s : kSides) { Mesh a = Arm("sword", s > 0 ? 0xdfe8f2 : 0xb8c8dc, 3), up; for (const Tri& t : a.tris) { const auto turn = [s](Vec3 v) { const float x = v.x - 44, q = .72f; return Vec3{v.z + s * 5, s * (x * q - v.y * q), x * q + v.y * q}; }; if (s > 0) up.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); else up.tris.push_back({turn(t.a), turn(t.c), turn(t.b), t.color}); } m.Append(up, {}); } }},
		{"hero", [](Mesh& m, uint32_t, uint32_t) { Mesh h; for (const auto& s : Shapes()) if (s.first == "helm") s.second(h, 0xb8c8dc, kRed); m.Append(h, {}); }},
		{"anvil", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, 0, -34}, {40, 52, 14}, 4, 0x5a6472); m.Block({0, 0, -16}, {24, 28, 28}, 4, 0x6a7686, .9f); m.Block({0, -4, 6}, {36, 62, 20}, 5, 0x8a96a8); m.Path({{0, 24, 8}, {0, 50, 12}}, 10, 1, 6, 0x8a96a8); Mesh h = Arm("hammer", 0xff9a3a, 2), up; for (const Tri& t : h.tris) { const auto turn = [](Vec3 v) { return Vec3{v.z, v.x * .8f - v.y * .6f, v.x * .6f + v.y * .8f}; }; up.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } m.Append(up, {8, -34, 22}, 0, .55f); }},
		{"shop", [](Mesh& m, uint32_t, uint32_t) { m.Lathe({0, 0, -42}, {{26, 0}, {38, 14}, {38, 34}, {20, 58}, {14, 62}}, 11, 0xb87a48); m.Lathe({0, 0, 14}, {{15, 0}, {18, 4}, {14, 9}}, 11, kRed); m.Lathe({0, 0, 22}, {{14, 0}, {25, 13}, {20, 14}}, 11, 0xc88a58); Coin(m, {36, 0, -14}, 17); for (int i = 0; i < 3; ++i) m.Ball({4, -10.f + 10 * F(i), 34}, {7, 8, 7}, kGold); }},
		{"bag", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, 0, -10}, {38, 72, 60}, 10, 0x9a6a3a); m.Block({12, 0, 12}, {26, 76, 24}, 8, 0xb88248); m.Block({25, 0, -2}, {7, 18, 20}, 3, kGold); m.Path({{0, -20, 22}, {0, -14, 42}, {0, 14, 42}, {0, 20, 22}}, 5, 5, 6, 0x7a4e2a); m.Path({{6, 26, 24}, {4, 34, 40}, {0, 32, 54}}, 9, 0, 6, 0x7ae4ff); }},
		{"palette", [](Mesh& m, uint32_t, uint32_t) { m.Ball({0, 0, 0}, {9, 44, 36}, 0xc8935a, 0, 1, true); const uint32_t c[5] = {kRed, 0xffc83a, kGreen, kBlue, kViolet}; for (int i = 0; i < 5; ++i) { const Vec2 a = Vec2::FromAngle(.5f + .62f * F(i)); m.Ball({8, a.x * 28, a.y * 22}, {6, 9, 9}, c[i], 0, 1, true); } m.Ball({7, 8, -14}, {4, 8, 7}, kDark); m.Path({{12, -36, -44}, {14, 6, 8}}, 3, 4, 6, 0x8a5a32); m.Path({{14, 6, 8}, {14, 20, 26}}, 6, 0, 6, kBlue); }},
		{"door", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, -6, 0}, {12, 56, 88}, 4, 0x5a4030); m.Block({6, -6, -2}, {10, 42, 76}, 3, 0xb07a48); m.Ball({12, 9, -4}, {4, 5, 5}, kGold); m.Tube({14, 16, 4}, {14, 38, 4}, 5, 5, 6, kGreen); m.Tube({14, 36, 4}, {14, 54, 4}, 13, 0, 6, kGreen); }},
		{"book", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "book") s.second(m, 0x6a4ad0, kGold); }},
		{"skill", [](Mesh& m, uint32_t, uint32_t) { m.Path({{0, 0, -46}, {0, 0, -8}}, 7, 5, 7, 0x9a6a3a); const float p[5][2] = {{0, 34}, {-30, 14}, {30, 14}, {-18, -8}, {18, -8}}; const uint32_t c[5] = {kGold, kRed, kBlue, kGreen, kViolet}; for (int i = 0; i < 5; ++i) { m.Path({{0, 0, -16}, {0, p[i][0], p[i][1]}}, 4, 3, 5, 0x9a6a3a); m.Ball({3, p[i][0], p[i][1]}, {12, 13, 13}, c[i], 0, 1, true); } }},
		{"trophy", [](Mesh& m, uint32_t, uint32_t) { m.Lathe({0, 0, -44}, {{24, 0}, {24, 9}, {9, 14}, {7, 28}, {24, 42}, {33, 64}, {34, 84}, {28, 84}}, 11, kGold); for (const float s : kSides) m.Path({{0, s * 30, 30}, {0, s * 48, 26}, {0, s * 44, 8}, {0, s * 24, 0}}, 4, 4, 6, 0xffde7a); Plate(m, StarShape(5, 14, 6), 5, kWhite, {31, 0, 20}); }},
		{"music", [](Mesh& m, uint32_t, uint32_t) { for (const float s : kSides) { m.Ball({0, s * 22 - 6, -30 + s * 4}, {9, 15, 12}, kViolet, 0, 1, true); m.Tube({0, s * 22 + 6, -28 + s * 4}, {0, s * 22 + 6, 34 + s * 5}, 4, 4, 6, 0xc8a0ff); } Plate(m, {{-19, 40}, {31, 50}, {31, 34}, {-19, 24}}, 6, 0xc8a0ff); }},
		{"sound", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, 34, 0}, {26, 18, 30}, 4, 0x8fa2c0); Plate(m, {{26, 15}, {26, -15}, {-2, -38}, {-2, 38}}, 13, 0xd4deee); m.Path({{0, -14, 16}, {0, -21, 0}, {0, -14, -16}}, 4, 4, 6, kGold); m.Path({{0, -27, 30}, {0, -39, 0}, {0, -27, -30}}, 5, 5, 6, kGold); }},
		{"gear", [](Mesh& m, uint32_t, uint32_t) { UprightRing(m, 15, 36, 16, 0x9aa8c4, 16); UprightRing(m, 13, 22, 22, 0xd4deee, 16); for (int i = 0; i < 8; ++i) { const Vec2 d = Turn(i, 8); m.Tube({0, d.x * 32, d.y * 32}, {0, d.x * 48, d.y * 48}, 11, 8, 4, 0x9aa8c4); } }},
		{"skullsign", [](Mesh& m, uint32_t, uint32_t) { Skull(m, {0, 0, 6}, 36, kBone, kRed); }},
		{"boss", [](Mesh& m, uint32_t, uint32_t) { Skull(m, {0, 0, -8}, 31, 0xe8505a, 0xffe04a); for (const float s : kSides) m.Path({{0, s * 20, 10}, {-4, s * 42, 22}, {4, s * 42, 46}}, 9, 0, 6, kBone); m.Lathe({0, 0, 18}, {{19, 0}, {21, 9}}, 10, kGold); for (int i = 0; i < 5; ++i) { const Vec2 a = Turn(i, 5) * 19; m.Cone({a.x, a.y, 26}, 7, 16, 4, kGold); } }},
		{"wave", [](Mesh& m, uint32_t, uint32_t) { m.Tube({0, -28, -50}, {0, -28, 48}, 4, 4, 6, 0x8a5a32); m.Ball({0, -28, 51}, {7, 7, 7}, kGold); Plate(m, {{-24, 44}, {42, 34}, {26, 20}, {42, 4}, {-24, 0}}, 6, kRed); }},
		{"shuffle", [](Mesh& m, uint32_t, uint32_t) { m.Block({}, {58, 58, 58}, 9, kWhite); m.Ball({30, 0, 0}, {3, 7, 7}, kRed); for (const float s : kSides) { m.Ball({30, s * 17, s * 17}, {3, 7, 7}, kRed); m.Ball({s * 15, 30, 0}, {7, 3, 7}, kDark); m.Ball({s * 14, s * 12, 30}, {7, 7, 3}, kDark); } }},
		{"trash", [](Mesh& m, uint32_t, uint32_t) { m.Lathe({0, 0, -42}, {{23, 0}, {30, 58}}, 11, 0x9aa8b8); m.Lathe({0, 0, 17}, {{34, 0}, {35, 5}, {24, 12}, {0, 14}}, 11, 0xc8d4e0); m.Tube({0, -9, 34}, {0, 9, 34}, 4, 4, 6, 0x6a7888); for (int i = -1; i <= 1; ++i) m.Block({27, F(i) * 13, -14}, {5, 4, 40}, 1, 0x6a7888); }},
		{"eraser", [](Mesh& m, uint32_t, uint32_t) { Mesh b; b.Block({0, 0, 0}, {30, 70, 34}, 6, 0xff8a9a); b.Block({0, -20, 0}, {32, 34, 36}, 4, kBlue); for (const Tri& t : b.tris) { const auto turn = [](Vec3 v) { return Vec3{v.x, v.y * .8f - v.z * .6f, v.y * .6f + v.z * .8f}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } }},
		{"plus", [](Mesh& m, uint32_t, uint32_t) { m.Block({}, {22, 80, 26}, 6, kGreen); m.Block({}, {22.5f, 26, 80}, 6, kGreen); }},
		{"check", [](Mesh& m, uint32_t, uint32_t) { m.Path({{0, 36, 0}, {0, 10, -28}, {0, -38, 34}}, 9, 9, 7, kGreen); }},
		{"clock", [](Mesh& m, uint32_t, uint32_t) { for (const float z : {-44.f, 36.f}) m.Lathe({0, 0, z}, {{32, 0}, {32, 8}}, 10, 0xb07a48); m.Lathe({0, 0, -36}, {{26, 0}, {22, 20}, {4, 36}, {22, 52}, {26, 72}}, 10, 0xd8f0ff); m.Lathe({0, 0, -34}, {{27, 0}, {20, 14}, {0, 26}}, 10, kGold); m.Lathe({0, 0, 4}, {{4, 0}, {23, 18}, {23, 22}}, 10, kGold); for (const float s : kSides) m.Tube({0, s * 29, -36}, {0, s * 29, 36}, 3, 3, 5, 0x8a5a32); }},
		// Statistiques
		{"damage", [](Mesh& m, uint32_t, uint32_t) { Mesh a = Arm("sword", 0xff6a5a, 3); for (const Tri& t : a.tris) { const auto turn = [](Vec3 v) { const float x = v.x - 44; return Vec3{v.z, x * .7f - v.y * .7f, x * .7f + v.y * .7f}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } }},
		{"attack_speed", [](Mesh& m, uint32_t, uint32_t) { Mesh a = Arm("dagger", 0xe8f0f8, 3); for (int i = 0; i < 2; ++i) for (const Tri& t : a.tris) { const auto turn = [i](Vec3 v) { const float x = v.x - 10; return Vec3{v.z, x * .7f - v.y * .7f + 14 * F(i), x * .7f + v.y * .7f - 14 * F(i)}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } for (int i = 0; i < 3; ++i) m.Tube({0, -52.f + 9 * F(i), 8.f - 14 * F(i)}, {0, -28.f + 9 * F(i), 30.f - 14 * F(i)}, 1, 3, 4, 0xffe04a); }},
		{"max_hp", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "heart") s.second(m, kRed, kRed); }},
		{"armor", [](Mesh& m, uint32_t, uint32_t) { Plate(m, {{-38, 34}, {0, 46}, {38, 34}, {36, 0}, {22, -28}, {0, -46}, {-22, -28}, {-36, 0}}, 14, kGold); Plate(m, {{-29, 26}, {0, 35}, {29, 26}, {27, 0}, {16, -21}, {0, -34}, {-16, -21}, {-27, 0}}, 14, kBlue, {5, 0, 0}); Plate(m, StarShape(4, 19, 7), 5, kWhite, {17, 0, 2}); }},
		{"regen", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "heart") s.second(m, 0x5ad06a, 0x5ad06a); m.Block({22, 0, 2}, {6, 28, 9}, 2, kWhite); m.Block({22, 0, 2}, {6.5f, 9, 28}, 2, kWhite); }},
		{"move_speed", [](Mesh& m, uint32_t, uint32_t) { Boot(m, 0x4ab0e8, kGold); for (int i = 0; i < 3; ++i) m.Leaf({0, -28, 6}, {-2, -56.f + 7 * F(i), 34.f - 13 * F(i)}, {-2, -38, -4.f - 5 * F(i)}, i % 2 ? 0xd8ecff : kWhite); }},
		{"crit_chance", [](Mesh& m, uint32_t, uint32_t) { UprightRing(m, 34, 43, 8, kRed, 18); UprightRing(m, 15, 24, 8, kWhite, 14); m.Ball({4, 0, 0}, {5, 9, 9}, kRed); for (int i = 0; i < 4; ++i) { const Vec2 a = Turn(i, 4); m.Tube({4, a.x * 28, a.y * 28}, {4, a.x * 52, a.y * 52}, 4, 4, 4, kDark); } }},
		{"crit_damage", [](Mesh& m, uint32_t, uint32_t) { Plate(m, StarShape(8, 50, 25), 8, 0xff8a2a); Plate(m, StarShape(8, 32, 16), 9, 0xffe04a, {5, 0, 0}); m.Block({15, 0, 5}, {5, 9, 26}, 2, kRed); m.Ball({15, 0, -16}, {3, 6, 6}, kRed); }},
		{"area", [](Mesh& m, uint32_t, uint32_t) { m.Ball({}, {13, 13, 13}, kViolet, 0, 1, true); UprightRing(m, 24, 29, 6, 0xc89aff, 16); for (int i = 0; i < 4; ++i) { const Vec2 a = Vec2::FromAngle(kPi / 4 + kPi / 2 * F(i)); m.Tube({0, a.x * 34, a.y * 34}, {0, a.x * 56, a.y * 56}, 11, 0, 5, kViolet); } }},
		{"projectiles", [](Mesh& m, uint32_t, uint32_t) { for (int i = -1; i <= 1; ++i) { const float a = kPi / 4 - .42f * F(i); const Vec2 e = Vec2::FromAngle(a), o{-34, -34}; const Vec2 t = o + e * 74, b = o + e * 14, q = o + e * 94; m.Tube({0, b.x, b.y}, {0, t.x, t.y}, 3, 3, 5, 0xb88a50); m.Tube({0, t.x, t.y}, {0, q.x, q.y}, 9, 0, 4, 0x7ae4ff); m.Ball({0, b.x, b.y}, {4, 7, 7}, kWhite); } }},
		{"lifesteal", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "drop") s.second(m, 0xd82a4a, 0xff8a9a); for (const float s : kSides) m.Path({{27, s * 9, 6}, {33, s * 9, -8}, {30, s * 8, -20}}, 5, 0, 5, kWhite); }},
		{"pickup", [](Mesh& m, uint32_t, uint32_t) { m.Path({{0, -26, 34}, {0, -28, 0}, {0, -18, -26}, {0, 0, -34}, {0, 18, -26}, {0, 28, 0}, {0, 26, 34}}, 11, 11, 7, kRed); for (const float s : kSides) { m.Tube({0, s * 26, 26}, {0, s * 26, 42}, 12, 12, 7, kSteel); m.Tube({0, s * 26, 48}, {0, s * 26, 56}, 2, 2, 4, 0xffe04a); } }},
		{"gold", [](Mesh& m, uint32_t, uint32_t) { Coin(m, {-10, -16, 10}, 27); Coin(m, {6, 14, -10}, 30); }},
		{"xp", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "book") s.second(m, 0x3a7ad8, 0xffe04a); }},
		{"dodge", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "feather") s.second(m, 0x8affd8, 0x3ac0a0); }},
		{"unique_damage", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "star") s.second(m, kGold, kWhite); Mesh a = Arm("dagger", kWhite, 0); for (const Tri& t : a.tris) { const auto turn = [](Vec3 v) { return Vec3{v.z + 20, -v.y, v.x - 12}; }; m.tris.push_back({turn(t.a), turn(t.c), turn(t.b), t.color}); } }},
		{"boss_damage", [](Mesh& m, uint32_t, uint32_t) { Skull(m, {0, 0, 0}, 28, kBone, kRed); for (const float s : kSides) { m.Path({{0, s * 17, 14}, {-4, s * 36, 24}, {2, s * 36, 44}}, 8, 0, 6, kRed); } m.Tube({24, -42, -42}, {24, 34, 34}, 3, 3, 5, kSteel); }},
		{"thorns", [](Mesh& m, uint32_t, uint32_t) { m.Ball({}, {25, 25, 25}, 0x4a9a4a, 0, 1, true); for (int i = 0; i < 10; ++i) { const Vec2 a = Turn(i, 10); m.Tube({0, a.x * 21, a.y * 21}, {0, a.x * 50, a.y * 50}, 7, 0, 5, i % 2 ? 0x8ad05a : 0xd8f0a0); } for (int i = 0; i < 4; ++i) { const Vec2 a = Vec2::FromAngle(.8f + kPi / 2 * F(i)) * 13; m.Tube({18, a.x, a.y}, {42, a.x * 1.7f, a.y * 1.7f}, 6, 0, 5, 0xd8f0a0); } }},
		{"duration", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Signs()) if (s.first == "clock") s.second(m, 0, 0); }},
		{"revive", [](Mesh& m, uint32_t, uint32_t) { UprightRing(m, 13, 22, 9, kGold, 14, {0, 0, 24}); m.Block({0, 0, -22}, {10, 11, 50}, 3, kGold); m.Block({0, 0, -8}, {10.5f, 50, 11}, 3, kGold); for (const float s : kSides) for (int i = 0; i < 3; ++i) m.Leaf({-3, s * 8, 0}, {-5, s * (52.f - 6 * F(i)), 36.f - 17 * F(i)}, {-5, s * 32, -4.f - 8 * F(i)}, i % 2 ? 0xffb04a : 0xff7a3a); }},
		{"pact", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "heart") s.second(m, 0x8a1a3a, 0x8a1a3a); Mesh a = Arm("dagger", 0xe8f0f8, 3); for (const Tri& t : a.tris) { const auto turn = [](Vec3 v) { const float x = 10 - v.x; return Vec3{v.z + 22, x * .7f - v.y * .7f, x * .7f + v.y * .7f}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } }},
		// Paramètres d'arme sans équivalent dans les statistiques du héros
		{"range", [](Mesh& m, uint32_t, uint32_t) { m.Tube({0, -50, -50}, {0, 26, 26}, 4, 4, 6, 0xb88a50); m.Tube({0, 26, 26}, {0, 52, 52}, 13, 0, 5, 0xe8f0f8); for (const float s : kSides) m.Leaf({0, -30, -30}, {0, -44 - s * 11, -44 + s * 11}, {0, -56, -56}, kRed); }},
		{"pierce", [](Mesh& m, uint32_t, uint32_t) { UprightRing(m, 17, 31, 9, 0x8a96a8, 12); Mesh a = Arm("spear", 0xffe04a, 3); for (const Tri& t : a.tris) { const auto turn = [](Vec3 v) { const float x = (v.x - 14) * .72f; return Vec3{v.z + 5, x * .7f - v.y * .7f, x * .7f + v.y * .7f}; }; m.tris.push_back({turn(t.a), turn(t.b), turn(t.c), t.color}); } }},
		{"arc", [](Mesh& m, uint32_t, uint32_t) { for (int i = 0; i < 3; ++i) UprightRing(m, 24.f + 14 * F(i), 33.f + 14 * F(i), 5, i == 1 ? kWhite : 0x7ae4ff, 9, {0, -16, -16}, 1.7f, kPi / 4); m.Ball({0, -22, -22}, {9, 10, 10}, kGold); }},
		{"chain", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "spark") s.second(m, 0x7ae4ff, kWhite); }},
		{"burn", [](Mesh& m, uint32_t, uint32_t) { Flame(m, {0, 0, -8}, 80, 0xff6a2a); }},
		{"poison", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "bottle") s.second(m, 0x8ad03a, 0xd8ff8a); }},
		{"slow", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "flake") s.second(m, 0x9ae4ff, 0x5ab8f0); }},
		{"stun", [](Mesh& m, uint32_t, uint32_t) { m.Ball({0, 0, -14}, {25, 25, 25}, 0xffd9b5, 0, 1, true); for (const float s : kSides) { m.Tube({24, s * 10 - 5, -14}, {24, s * 10 + 5, -6}, 2, 2, 4, kDark); m.Tube({24, s * 10 + 5, -14}, {24, s * 10 - 5, -6}, 2, 2, 4, kDark); } for (int i = 0; i < 3; ++i) Plate(m, StarShape(5, 14, 6), 4, 0xffe04a, {8, -32.f + 32 * F(i), 24.f + (i == 1 ? 12.f : 0.f)}); }},
		{"knockback", [](Mesh& m, uint32_t, uint32_t) { m.Block({0, -14, 0}, {34, 44, 40}, 10, 0xe8a87a); for (int i = 0; i < 4; ++i) m.Block({4, 10, 14.f - 10 * F(i)}, {30, 14, 9}, 3, 0xf4c09a); m.Block({0, -38, 0}, {30, 14, 34}, 5, kBlue); for (int i = -1; i <= 1; ++i) m.Tube({0, 24, F(i) * 16}, {0, 50, F(i) * 28}, 6, 0, 4, 0xffe04a); }},
		{"splash", [](Mesh& m, uint32_t, uint32_t) { const Mesh b = Arm("bomb", 0x3a4050, 2); m.Append(b, {}, 0, .9f); Plate(m, StarShape(9, 54, 32), 6, 0xff8a2a, {-30, 0, 4}); }},
		{"split", [](Mesh& m, uint32_t, uint32_t) { m.Tube({0, 0, -46}, {0, 0, -4}, 6, 6, 6, 0x7ae4ff); for (int i = -1; i <= 1; ++i) { m.Tube({0, 0, -4}, {0, F(i) * 26, 24}, 6, 5, 6, 0x7ae4ff); m.Tube({0, F(i) * 26, 22}, {0, F(i) * 42, 50}, 11, 0, 5, kWhite); } }},
		{"pull", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "void") s.second(m, kViolet, 0xff7ad0); }},
		{"homing", [](Mesh& m, uint32_t, uint32_t) { for (const auto& s : Shapes()) if (s.first == "eye") s.second(m, 0xffa02a, kRed); }},
	};
	return all;
}
/** Paramètres d'arme illustrés par la statistique équivalente. */
const char* Alias(const std::string& name)
{
	static const std::map<std::string, const char*> same = {{"cooldown", "attack_speed"}, {"speed", "move_speed"}, {"radius", "area"}, {"count", "projectiles"}, {"leech", "lifesteal"}, {"crit", "crit_chance"}};
	const auto it = same.find(name);
	return it == same.end() ? nullptr : it->second;
}
std::vector<std::string> Names(const std::vector<std::pair<std::string, Maker>>& list)
{
	std::vector<std::string> out;
	for (const auto& e : list) out.push_back(e.first);
	return out;
}
}

const std::vector<std::string>& ItemShapes() { static const std::vector<std::string> names = Names(Shapes()); return names; }
const std::vector<std::string>& Symbols() { static const std::vector<std::string> names = Names(Signs()); return names; }

Mesh Item(const std::string& shape, uint32_t color, uint32_t second)
{
	Mesh m;
	for (const auto& s : Shapes()) if (s.first == shape) { s.second(m, color, second); return m; }
	m.Box({}, {60, 60, 60}, 0xff00ff); // forme inconnue : visible au premier coup d'œil, refusée par les tests
	return m;
}
Mesh Symbol(const std::string& name)
{
	Mesh m;
	const char* alias = Alias(name);
	for (const auto& s : Signs()) if (s.first == (alias ? alias : name)) { s.second(m, 0, 0); return m; }
	m.Box({}, {60, 60, 60}, 0xff00ff);
	return m;
}
}
