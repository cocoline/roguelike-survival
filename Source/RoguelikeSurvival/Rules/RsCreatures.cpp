#include "RsLowPoly.h"

// Bestiaire : une silhouette par "body", deux couleurs choisies dans les données. Environ 100 cm de haut, face vers +X.
namespace rs::models
{
namespace
{
constexpr uint32_t kDark = 0x1e1e28, kWhite = 0xffffff, kGold = 0xf5c542, kBone = 0xf2ead6, kSteel = 0xc9d2dc;
constexpr float kSides[2] = {-1.f, 1.f};
float F(int i) { return static_cast<float>(i); }
Vec2 Turn(int i, int n) { return Vec2::FromAngle(2 * kPi * F(i) / F(n)); }

/** Grands yeux ronds : blanc, pupille, reflet. brow = couleur des sourcils froncés (0 = aucun). */
void BigEyes(Mesh& m, Vec3 at, float gap, float r, uint32_t brow = 0, uint32_t white = kWhite)
{
	for (const float s : kSides)
	{
		const Vec3 e = at + Vec3{0, s * gap, 0};
		m.Ball(e, {r * .55f, r, r * 1.1f}, white, 0, 1, true);
		m.Ball(e + Vec3{r * .42f, -s * r * .15f, 0}, {r * .3f, r * .5f, r * .66f}, kDark);
		m.Ball(e + Vec3{r * .7f, -s * r * .15f + r * .2f, r * .3f}, {r * .12f, r * .2f, r * .2f}, kWhite);
		if (brow) m.Tube(e + Vec3{r * .45f, -s * r, r * .7f}, e + Vec3{r * .2f, s * r * 1.1f, r * 1.45f}, r * .3f, r * .2f, 4, brow);
	}
}
/** Yeux luisants d'une seule couleur, en amande. */
void GlowEyes(Mesh& m, Vec3 at, float gap, float r, uint32_t color)
{
	for (const float s : kSides)
	{
		m.Leaf(at + Vec3{r * .3f, s * (gap - r), -r * .3f}, at + Vec3{0, s * (gap + r), r * .8f}, at + Vec3{r * .1f, s * gap, -r * .8f}, color);
		m.Leaf(at + Vec3{r * .3f, s * (gap - r), -r * .3f}, at + Vec3{0, s * (gap + r), r * .8f}, at + Vec3{r * .3f, s * gap, r * .5f}, color);
	}
}
void Teeth(Mesh& m, Vec3 at, float width, int n, float size, bool up, uint32_t color = kWhite)
{
	for (int i = 0; i < n; ++i)
	{
		const float y = width * (F(i) / F(std::max(1, n - 1)) - .5f);
		if (up) m.Cone(at + Vec3{-std::fabs(y) * .25f, y, 0}, size * .4f, size, 4, color);
		else m.Cone(at + Vec3{-std::fabs(y) * .25f, y, -size}, 0, size, 4, color, size * .4f);
	}
}
void Horns(Mesh& m, Vec3 at, float gap, float len, uint32_t color)
{
	for (const float s : kSides)
	{
		const Vec3 a = at + Vec3{0, s * gap, 0};
		m.Path({a, a + Vec3{-len * .1f, s * len * .32f, len * .2f}, a + Vec3{-len * .1f, s * len * .46f, len * .55f}, a + Vec3{len * .12f, s * len * .34f, len}}, len * .19f, .5f, 6, color);
	}
}
void Wings(Mesh& m, Vec3 root, float span, float height, uint32_t color, uint32_t bone)
{
	for (const float s : kSides)
	{
		const Vec3 wrist = root + Vec3{4, s * span * .42f, height};
		const Vec3 tips[4] = {root + Vec3{-16, s * span, height * .5f}, root + Vec3{-26, s * span * .78f, -height * .2f}, root + Vec3{-26, s * span * .45f, -height * .45f}, root + Vec3{-12, s * 5, -height * .2f}};
		m.Path({root, root + Vec3{6, s * span * .2f, height * .7f}, wrist}, span * .05f, span * .035f, 5, bone);
		for (int i = 0; i < 3; ++i)
		{
			const Vec3 half = (tips[i] + tips[i + 1]) * .5f, dip = half + (wrist - half) * .25f;
			m.Leaf(wrist, tips[i], dip, i % 2 ? Shade(color, .85f) : color);
			m.Leaf(wrist, dip, tips[i + 1], i % 2 ? Shade(color, .85f) : color);
			m.Tube(wrist, tips[i], span * .025f, .5f, 4, bone);
		}
		m.Leaf(root, wrist, tips[3], Shade(color, .85f));
	}
}
void Crown(Mesh& m, Vec3 at, float r, uint32_t gem)
{
	m.Lathe(at, {{r, 0}, {r * 1.1f, 3}, {r * 1.05f, 9}, {r * .85f, 9}}, 10, kGold);
	for (int i = 0; i < 5; ++i)
	{
		const Vec2 d = Turn(i, 5) * r;
		m.Cone(at + Vec3{d.x, d.y, 8}, r * .28f, r * .7f, 4, kGold);
		m.Ball(at + Vec3{d.x, d.y, 9 + r * .74f}, {r * .13f, r * .13f, r * .13f}, gem);
	}
}

struct Head { Vec3 crown; float radius = 18; bool crowned = true; };

/** Famille des bipèdes : même ossature, tenue et tête selon le rôle. */
Head Biped(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .72f), light = Shade(c1, 1.2f);
	const Vec3 h{4, 0, 118};
	Head out{{2, 0, 142}, 20, true};
	const auto legs = [&](uint32_t c, uint32_t boot, float r) { for (const float s : kSides) { m.Tube({0, s * 12, 48}, {0, s * 13, 10}, r, r * .85f, 7, c); m.Block({6, s * 13, 7}, {28, 18, 14}, 5, boot, .85f); } };
	const auto arms = [&](uint32_t c, uint32_t hand, float r) { for (const float s : kSides) { m.Path({{0, s * 25, 88}, {10, s * 34, 74}, {32, s * 31, 72}}, r, r * .85f, 6, c); m.Ball({39, s * 30, 72}, {9, 9, 9}, hand, 0, 1, true); } };
	const auto robe = [&](uint32_t c, uint32_t hem) { m.Lathe({}, {{36, 4}, {38, 7}, {34, 16}}, 10, hem, .9f); m.Lathe({}, {{34, 16}, {20, 62}, {24, 84}, {11, 98}}, 10, c, .85f); };
	if (b == "skeleton")
	{
		for (const float s : kSides) { m.Tube({0, s * 11, 50}, {4, s * 12, 28}, 4, 4, 5, c1); m.Ball({4, s * 12, 28}, {6, 6, 6}, c1); m.Tube({4, s * 12, 28}, {0, s * 13, 6}, 4, 3.5f, 5, c1); m.Block({7, s * 13, 5}, {24, 11, 9}, 3, c1); }
		m.Block({0, 0, 52}, {18, 32, 12}, 4, c1); m.Tube({0, 0, 50}, {0, 0, 102}, 5, 5, 6, c2);
		for (int i = 0; i < 3; ++i) { Mesh r; r.Ring(16, 21.f - 1.5f * F(2 - i), -3, 6, 2 * kPi, 11, c1); m.Append(r, {2, 0, 68.f + 11 * F(i)}); }
		arms(c1, c1, 4.5f);
		m.Ball(h + Vec3{0, 0, 4}, {26, 27, 25}, c1, 0, 1, true); m.Block(h + Vec3{10, 0, -20}, {26, 30, 12}, 4, light);
		for (const float s : kSides) m.Ball(h + Vec3{22, s * 10, 2}, {6, 8, 9}, kDark); GlowEyes(m, h + Vec3{28, 0, 2}, 10, 4, 0xff5a3a); m.Cone(h + Vec3{26, 0, -10}, 4, 7, 3, kDark); Teeth(m, h + Vec3{23, 0, -13}, 20, 5, 6, false);
		m.Path({{44, 30, 52}, {44, 30, 118}}, 3, 3, 5, 0x6a4a34); m.Leaf({46, 30, 128}, {46, 14, 108}, {46, 30, 96}, kSteel); m.Leaf({46, 30, 128}, {46, 46, 108}, {46, 30, 96}, kSteel);
	}
	else if (b == "mummy")
	{
		legs(c1, c1, 11); m.Lathe({}, {{20, 44}, {25, 56}, {26, 80}, {12, 98}}, 9, c1, .85f); arms(c1, c1, 9); m.Ball(h, {27, 28, 28}, c1, 0, 1, true);
		for (int i = 0; i < 5; ++i) { Mesh r; const float k = i < 3 ? 26.f : 25.f; r.Ring(k - 3, k + 1.5f, -3, 6, 2 * kPi, 11, c2); m.Append(r, {0, 0, i < 3 ? 52.f + 15 * F(i) : 105.f + 27 * F(i - 3)}, .6f * F(i), 1, i % 2 ? .22f : -.2f); }
		m.Ball(h + Vec3{17, 0, 2}, {12, 22, 8}, kDark); GlowEyes(m, h + Vec3{29, 0, 2}, 10, 6, 0x7affc8);
		for (const float s : kSides) m.Path({{38, s * 30, 66}, {36, s * 34, 46}, {44, s * 32, 28}}, 4, 1, 4, c2);
	}
	else if (b == "demon")
	{
		legs(dark, kDark, 13); m.Lathe({}, {{22, 42}, {21, 56}, {32, 84}, {13, 100}}, 9, c1, .82f); m.Ball({14, 0, 80}, {15, 22, 14}, light); arms(c1, dark, 10);
		m.Lathe({}, {{25, 46}, {27, 50}, {22, 58}}, 9, c2, .85f); m.Leaf({22, -10, 50}, {22, 10, 50}, {26, 0, 18}, c2);
		m.Ball(h, {26, 27, 26}, c1, 0, 1, true); Horns(m, h + Vec3{2, 0, 14}, 17, 46, c2); GlowEyes(m, h + Vec3{26, 0, 3}, 10, 8, 0xffe04a); m.Block(h + Vec3{24, 0, -12}, {8, 24, 6}, 2, kDark); Teeth(m, h + Vec3{29, 0, -9}, 18, 4, 6, false);
		for (const float s : kSides) m.Cone(h + Vec3{0, s * 26, -2}, 7, 20, 4, c1); Wings(m, {-18, 0, 84}, 92, 46, dark, c2); m.Path({{-16, 0, 48}, {-42, 0, 36}, {-58, 0, 58}, {-74, 0, 54}}, 6, 2, 5, c1); m.Cone({-78, 0, 48}, 9, 16, 4, c2); out.crown = {2, 0, 141}; out.radius = 15;
	}
	else if (b == "witch")
	{
		robe(c1, c2); arms(c1, 0xa8c878, 8); m.Ball(h, {26, 27, 26}, 0xa8c878, 0, 1, true); m.Path({h + Vec3{24, 0, -2}, h + Vec3{40, 0, -7}, h + Vec3{46, 0, -14}}, 6, 1, 5, 0x98b868);
		BigEyes(m, h + Vec3{22, 0, 4}, 10, 7, kDark, 0xfff0a0); for (const float s : kSides) m.Path({h + Vec3{0, s * 24, 8}, h + Vec3{-4, s * 32, -12}, h + Vec3{0, s * 28, -36}}, 8, 1, 5, c2);
		m.Lathe(h, {{27, 14}, {50, 13}, {48, 17}, {28, 20}}, 11, dark); m.Path({h + Vec3{0, 0, 16}, h + Vec3{-3, 0, 38}, h + Vec3{-18, 0, 56}, h + Vec3{-34, 0, 48}}, 27, 2, 8, c1); m.Lathe(h, {{29, 18}, {28, 26}}, 9, c2);
		m.Path({{42, 30, 10}, {42, 32, 60}, {40, 30, 118}}, 4, 4, 5, 0x6a4a34); m.Ball({40, 30, 128}, {13, 13, 13}, c2, 0, 1, true); out.crown = {0, 0, 138}; out.radius = 30; out.crowned = false;
	}
	else if (b == "knight")
	{
		// Chevalier sans tête : une flamme sort du col.
		legs(c1, dark, 13); m.Lathe({}, {{24, 42}, {24, 60}, {32, 82}, {26, 96}, {14, 102}}, 9, c1, .85f); m.Block({24, 0, 78}, {8, 26, 30}, 3, light); m.Block({29, 0, 80}, {3, 6, 24}, 1, c2); m.Block({29, 0, 84}, {3, 18, 6}, 1, c2); arms(c1, dark, 11);
		for (const float s : kSides) { m.Ball({0, s * 32, 94}, {20, 17, 14}, light, 0, 1, true); m.Path({{0, s * 38, 102}, {-2, s * 52, 118}}, 7, 0, 5, c2); }
		m.Lathe({0, 0, 102}, {{15, 0}, {20, 4}, {18, 9}, {10, 6}}, 9, dark); m.Lathe({0, 0, 106}, {{10, 0}, {17, 12}, {10, 28}, {0, 46}}, 7, 0x4aa8ff); m.Lathe({2, 0, 108}, {{6, 0}, {10, 10}, {0, 28}}, 6, 0xc8f0ff);
		m.Leaf({-20, -24, 94}, {-20, 24, 94}, {-46, 30, 14}, c2); m.Leaf({-20, -24, 94}, {-46, 30, 14}, {-46, -30, 14}, Shade(c2, .85f));
		m.Tube({40, 30, 66}, {42, 30, 82}, 4, 4, 5, kDark); m.Block({43, 30, 86}, {8, 34, 7}, 2, kGold); m.Box({45, 30, 122}, {4, 15, 68}, kSteel, .5f); m.Ball({42, -36, 60}, {18, 18, 18}, light, 0, 1, true); GlowEyes(m, {59, -36, 60}, 7, 5, 0x4aa8ff); out.crown = {0, 0, 150}; out.radius = 16;
	}
	else if (b == "pharaoh")
	{
		legs(0xc8874a, kGold, 10); m.Lathe({}, {{28, 24}, {24, 56}}, 9, kWhite, .85f); m.Block({26, 0, 38}, {5, 12, 34}, 2, c1); m.Lathe({}, {{21, 54}, {22, 62}, {28, 84}, {12, 99}}, 9, 0xc8874a, .82f); arms(0xc8874a, kGold, 8);
		m.Lathe({}, {{24, 55}, {26, 58}, {24, 63}}, 9, c2, .85f); m.Lathe({}, {{30, 82}, {25, 92}, {13, 100}}, 10, c1); m.Lathe({}, {{33, 79}, {30, 83}}, 10, c2);
		m.Ball(h, {25, 25, 26}, c2, 0, 1, true); BigEyes(m, h + Vec3{21, 0, 3}, 10, 7, kDark); m.Block(h + Vec3{22, 0, -28}, {6, 7, 22}, 2, c1);
		m.Ball(h + Vec3{-4, 0, 8}, {27, 30, 25}, c1, 0, 1, true); for (const float s : kSides) for (int i = 0; i < 3; ++i) m.Block(h + Vec3{0, s * (27 + 2.5f * F(i)), 4 - 13 * F(i)}, {25, 11, 12}, 3, i % 2 ? c2 : c1);
		m.Path({h + Vec3{22, 0, 20}, h + Vec3{33, 0, 28}, h + Vec3{28, 0, 42}}, 5, 3, 5, c2); m.Ball(h + Vec3{31, 0, 44}, {7, 6, 6}, c2);
		m.Path({{42, 30, 8}, {42, 30, 124}}, 3.5f, 3.5f, 6, c2); Mesh ankh; ankh.Ring(8, 14, -3, 6, 2 * kPi, 12, c2); m.Append(ankh, {42, 30, 142}, 0, 1, kPi / 2); m.Block({42, 30, 124}, {6, 30, 6}, 1.5f, c2); out.crown = {0, 0, 143};
	}
	else if (b == "queen")
	{
		robe(c1, kWhite); arms(c1, 0xe8f4ff, 7); m.Lathe({}, {{18, 90}, {36, 116}, {33, 118}, {15, 98}}, 10, kWhite, .9f); m.Ball(h, {25, 26, 26}, 0xe8f4ff, 0, 1, true); BigEyes(m, h + Vec3{21, 0, 2}, 10, 7, c2, 0xd8ecff);
		m.Ball(h + Vec3{-7, 0, 6}, {26, 29, 26}, c2, 0, 1, true); for (const float s : kSides) m.Path({h + Vec3{-2, s * 24, 6}, h + Vec3{-8, s * 34, -20}, h + Vec3{-14, s * 28, -52}}, 11, 2, 6, c2);
		for (int i = -3; i <= 3; ++i) m.Path({h + Vec3{12.f - std::fabs(F(i)) * 4, F(i) * 8, 20}, h + Vec3{8.f - std::fabs(F(i)) * 4, F(i) * 12, 52.f - 8 * std::fabs(F(i))}}, 6, 0, 4, i % 2 ? c1 : kWhite);
		for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6); m.Leaf({d.x * 20, d.y * 22, 60}, {d.x * 46, d.y * 48, 24}, {d.x * 27 - d.y * 14, d.y * 27 + d.x * 14, 34}, Shade(c1, 1.15f)); }
		m.Tube({42, 30, 10}, {42, 30, 120}, 3, 3, 6, kWhite); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 22; m.Tube({42, 30, 132}, {42, 30 + d.x, 132 + d.y}, 6, 0, 4, c1); } out.crowned = false; out.crown = {0, 0, 150};
	}
	else if (b == "lich")
	{
		robe(c1, c2); arms(c1, kBone, 9); for (const float s : kSides) { m.Ball({0, s * 28, 92}, {20, 16, 12}, dark, 0, 1, true); m.Path({{0, s * 34, 100}, {-6, s * 50, 112}, {0, s * 52, 134}}, 7, 0, 5, kBone); }
		m.Ball(h + Vec3{-7, 0, 3}, {29, 33, 33}, c1, 0, 1, true); m.Ball(h + Vec3{6, 0, 0}, {21, 22, 23}, kBone, 0, 1, true); m.Block(h + Vec3{17, 0, -20}, {14, 19, 9}, 3, kBone); for (const float s : kSides) m.Ball(h + Vec3{23, s * 8, 2}, {5, 6.5f, 7}, kDark); GlowEyes(m, h + Vec3{29, 0, 2}, 8, 4, c2); Teeth(m, h + Vec3{24, 0, -13}, 14, 4, 5, false);
		m.Path({{42, 30, 6}, {42, 32, 60}, {42, 30, 122}}, 4, 4, 5, 0x5a4a3a); m.Ball({42, 30, 142}, {13, 13, 15}, c2, 0, 1, true); for (int i = 0; i < 3; ++i) { const Vec2 d = Turn(i, 3); m.Path({{42, 30, 118}, {42 + d.x * 19, 30 + d.y * 19, 134}, {42 + d.x * 11, 30 + d.y * 11, 160}}, 5, 0, 4, kBone); } out.crown = {-4, 0, 149};
	}
	else // humanoid : zombie voûté
	{
		legs(c2, Shade(c2, .6f), 10); m.Lathe({}, {{22, 44}, {22, 58}, {27, 82}, {12, 98}}, 9, c2, .82f); m.Leaf({24, -14, 82}, {25, 8, 86}, {24, -2, 58}, light);
		for (const float s : kSides) { m.Path({{0, s * 25, 88}, {24, s * 30, 88}, {48, s * 26, 88}}, 8, 7, 6, s < 0 ? c1 : c2); m.Ball({54, s * 26, 88}, {9, 9, 8}, c1, 0, 1, true); for (int i = -1; i <= 1; ++i) m.Cone({58, s * 26 + F(i) * 5, 78}, 0, 9, 4, kBone, 2.5f); }
		m.Ball(h, {27, 28, 28}, c1, 0, 1, true); m.Ball(h + Vec3{-5, 0, 14}, {24, 26, 17}, c2, .12f, 5); BigEyes(m, h + Vec3{21, 0, 3}, 11, 8, dark, 0xfff4b0); m.Block(h + Vec3{23, 0, -14}, {8, 22, 9}, 2, kDark); Teeth(m, h + Vec3{29, 0, -10}, 14, 3, 6, false);
	}
	return out;
}

/** Quadrupèdes à fourrure. */
Head Wolf(Mesh& m, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .72f);
	m.Path({{-46, 0, 52}, {-24, 0, 56}, {10, 0, 58}, {30, 0, 64}}, 19, 27, 8, c1); m.Ball({24, 0, 62}, {27, 29, 29}, c2, .1f, 4);
	for (const float s : kSides) { m.Path({{30, s * 17, 48}, {28, s * 19, 26}, {32, s * 19, 6}}, 10, 6, 6, c1); m.Block({37, s * 19, 5}, {22, 15, 10}, 4, dark); m.Path({{-38, s * 15, 52}, {-28, s * 19, 34}, {-44, s * 19, 20}, {-38, s * 19, 6}}, 13, 5, 6, c1); m.Block({-32, s * 19, 5}, {22, 15, 10}, 4, dark); }
	const Vec3 h{56, 0, 84};
	m.Ball(h, {27, 28, 25}, c1, 0, 1, true); m.Path({h + Vec3{18, 0, -5}, h + Vec3{46, 0, -9}}, 14, 9, 7, c2); m.Ball(h + Vec3{48, 0, -4}, {6, 7, 5}, kDark); m.Block(h + Vec3{29, 0, -18}, {30, 15, 6}, 2, dark); Teeth(m, h + Vec3{42, 0, -13}, 14, 3, 7, false);
	for (const float s : kSides) { m.Cone(h + Vec3{-4, s * 17, 15}, 11, 32, 4, c1); m.Cone(h + Vec3{2, s * 17, 17}, 6, 20, 4, dark); m.Path({h + Vec3{0, s * 20, -4}, h + Vec3{-12, s * 32, -10}}, 9, 0, 4, c2); }
	GlowEyes(m, h + Vec3{22, 0, 7}, 11, 7, 0xffe04a);
	for (int i = 0; i < 4; ++i) m.Cone({24.f - 17 * F(i), 0, 82.f - 3 * F(i)}, 9, 17, 4, dark);
	m.Path({{-44, 0, 58}, {-66, 0, 72}, {-90, 0, 76}, {-104, 0, 92}}, 12, 1, 6, c1); m.Ball({-88, 0, 77}, {15, 11, 11}, c2, .1f, 3);
	return {h + Vec3{-6, 0, 22}, 15, true};
}
Head Mammoth(Mesh& m, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .7f);
	m.Ball({-14, 0, 78}, {54, 44, 44}, c1, .05f, 3, true); m.Ball({-20, 0, 104}, {28, 26, 26}, c1, .1f, 5);
	for (int i = 0; i < 10; ++i) { const Vec2 d = Turn(i, 10); m.Leaf({-14 + d.x * 50, d.y * 42, 70}, {-14 + d.x * 40 - d.y * 16, d.y * 34 + d.x * 16, 72}, {-14 + d.x * 47, d.y * 41, 28}, i % 2 ? dark : Shade(c1, .86f)); }
	for (const float s : kSides) for (const float x : {20.f, -46.f}) { m.Tube({x, s * 24, 56}, {x, s * 25, 4}, 17, 15, 8, dark); m.Lathe({x + 2, s * 25, 0}, {{18, 0}, {17, 8}}, 8, c2); }
	const Vec3 h{44, 0, 100};
	m.Ball(h, {34, 34, 36}, c1, 0, 1, true); m.Ball(h + Vec3{-2, 0, 30}, {22, 24, 18}, dark, .12f, 7); m.Path({h + Vec3{26, 0, -6}, h + Vec3{44, 0, -30}, h + Vec3{44, 0, -66}, h + Vec3{60, 0, -78}, h + Vec3{70, 0, -66}}, 14, 6, 8, c1);
	for (const float s : kSides) { m.Path({h + Vec3{22, s * 18, -18}, h + Vec3{48, s * 28, -44}, h + Vec3{76, s * 24, -42}, h + Vec3{90, s * 12, -18}}, 9, 1, 7, c2); m.Ball(h + Vec3{-6, s * 38, -4}, {10, 18, 24}, dark); }
	BigEyes(m, h + Vec3{29, 0, 6}, 17, 7, dark); return {h + Vec3{-2, 0, 44}, 18, true};
}
Head Bugs(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .72f);
	const bool crab = b == "crab", beetle = b == "beetle", scorpion = b == "scorpion", spider = b == "spider";
	Head out{{-4, 0, 66}, 16, true};
	if (spider) { m.Ball({-32, 0, 48}, {40, 36, 34}, c1, 0, 1, true); m.Ball({22, 0, 40}, {25, 25, 21}, dark, 0, 1, true); for (int i = 0; i < 3; ++i) m.Ball({-52.f + 18 * F(i), 0, 73.f + 7 * F(i % 2)}, {9, 13, 5}, c2); out.crown = {18, 0, 58}; }
	else if (beetle) { m.Ball({-10, 0, 36}, {48, 40, 24}, dark, 0, 1, true); for (const float s : kSides) m.Ball({-14, s * 11, 46}, {46, 31, 28}, c1, 0, 1, true); m.Block({-14, 0, 72}, {76, 4, 8}, 1.5f, c2); m.Ball({36, 0, 40}, {21, 25, 20}, c2, 0, 1, true); m.Path({{48, 0, 46}, {74, 0, 52}, {92, 0, 78}}, 11, 1, 6, c2); m.Path({{76, 0, 56}, {90, 0, 54}}, 6, 0, 5, c2); for (const float s : kSides) m.Ball({-26, s * 24, 62}, {9, 8, 8}, c2); out.crown = {-8, 0, 76}; }
	else if (crab) { m.Ball({0, 0, 40}, {40, 58, 28}, c1, 0, 1, true); m.Ball({4, 0, 32}, {38, 52, 20}, Shade(c2, 1.4f), 0, 1, true); for (int i = -2; i <= 2; ++i) m.Cone({-8, F(i) * 19, 60.f - 3 * std::fabs(F(i))}, 8, 15, 5, c2); out.crown = {-4, 0, 66}; }
	else { for (int i = 0; i < 3; ++i) m.Ball({26.f - 28 * F(i), 0, 38}, {24, 34.f - 4 * F(i), 20}, i % 2 ? dark : c1, 0, 1, true); m.Path({{-40, 0, 42}, {-72, 0, 58}, {-86, 0, 92}, {-68, 0, 124}, {-38, 0, 130}}, 15, 10, 7, c1); m.Ball({-32, 0, 128}, {15, 13, 13}, c2, 0, 1, true); m.Path({{-24, 0, 126}, {-6, 0, 116}, {-2, 0, 98}}, 8, 0, 5, 0xc8ff5a); out.crown = {22, 0, 56}; }
	const int legs = spider ? 4 : 3;
	for (const float s : kSides)
		for (int i = 0; i < legs; ++i)
		{
			const float x = (spider ? 30.f : 14.f) - 21 * F(i), lift = spider ? 76.f : 50.f, reach = crab ? 86.f : 72.f;
			m.Path({{x * .7f, s * (crab ? 44.f : 18.f), 36}, {x * 1.4f, s * reach * .72f, lift}, {x * 1.8f, s * reach, 24}, {x * 2.f, s * (reach + 8), 0}}, 7, 2, 5, c2);
		}
	if (crab || scorpion) for (const float s : kSides) { m.Path({{26, s * 30, 38}, {50, s * 50, 46}, {68, s * 48, 50}}, 9, 8, 6, dark); m.Ball({80, s * 44, 52}, {21, 16, 17}, c1, 0, 1, true); m.Path({{88, s * 52, 54}, {110, s * 50, 60}, {120, s * 36, 58}}, 10, 1, 5, c1); m.Path({{88, s * 38, 50}, {104, s * 32, 50}, {114, s * 34, 52}}, 7, 1, 5, c2); }
	if (crab) { for (const float s : kSides) m.Tube({30, s * 13, 52}, {36, s * 14, 72}, 4, 4, 5, c1); BigEyes(m, {37, 0, 78}, 14, 11, 0); m.Tube({40, -8, 40}, {40, 8, 40}, 3, 3, 4, kDark); }
	else if (spider) { BigEyes(m, {41, 0, 46}, 9, 8, 0, 0xffe0e0); for (const float s : kSides) { m.Ball({38, s * 20, 52}, {4, 5, 5}, 0xff4a4a); m.Path({{42, s * 7, 32}, {52, s * 9, 24}, {48, s * 5, 12}}, 5, 0, 4, kWhite); } }
	else BigEyes(m, {beetle ? 52.f : 44.f, 0, beetle ? 44.f : 48.f}, beetle ? 13.f : 10.f, 8, kDark);
	return out;
}
Head Flyers(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .7f);
	if (b == "bat")
	{
		m.Ball({0, 0, 84}, {29, 29, 29}, c1, .04f, 3, true); m.Ball({12, 0, 76}, {20, 21, 19}, Shade(c1, 1.25f)); for (const float s : kSides) { m.Cone({2, s * 16, 104}, 12, 34, 4, c1); m.Cone({7, s * 16, 105}, 7, 22, 4, c2); m.Path({{4, s * 9, 58}, {8, s * 10, 46}}, 4, 1, 4, dark); }
		Wings(m, {-8, 0, 88}, 100, 38, c2, dark); BigEyes(m, {24, 0, 92}, 11, 9, dark, 0xffe86a); Teeth(m, {29, 0, 76}, 12, 2, 10, false); return {{0, 0, 112}, 14, true};
	}
	if (b == "bird")
	{
		m.Ball({-4, 0, 74}, {32, 26, 28}, c1, 0, 1, true); m.Ball({10, 0, 70}, {22, 21, 22}, c2, 0, 1, true); m.Path({{12, 0, 88}, {22, 0, 102}, {26, 0, 110}}, 15, 13, 7, c1); const Vec3 h{28, 0, 114};
		m.Ball(h, {21, 22, 20}, c1, 0, 1, true); m.Path({h + Vec3{16, 0, -2}, h + Vec3{36, 0, -4}, h + Vec3{42, 0, -18}}, 9, 1, 6, 0xffa82a); BigEyes(m, h + Vec3{15, 0, 4}, 11, 8, dark, 0xfff4b0); for (const float s : kSides) m.Leaf(h + Vec3{0, s * 12, 14}, h + Vec3{-18, s * 24, 38}, h + Vec3{-10, s * 10, 16}, c2);
		for (const float s : kSides)
		{
			for (int i = 0; i < 5; ++i) { const float a = 1.f - .42f * F(i), l = 96.f - 9 * F(i); const Vec3 r{-4, s * 20, 82}, t = r + Vec3{-14.f - 6 * F(i), s * std::cos(a) * l, std::sin(a) * l * .7f}; m.Leaf(r, t, r + (t - r) * .6f + Vec3{-6, 0, -16}, i % 2 ? c2 : c1); m.Leaf(r, t, r + (t - r) * .6f + Vec3{4, 0, 10}, i % 2 ? c1 : dark); }
			m.Path({{4, s * 9, 52}, {6, s * 10, 32}}, 3.5f, 3, 4, 0xffa82a); for (int i = -1; i <= 1; ++i) m.Tube({6, s * 10, 32}, {17, s * 10 + F(i) * 7, 26}, 3, 0, 4, 0xffa82a);
		}
		for (int i = -1; i <= 1; ++i) m.Leaf({-28, 0, 72}, {-70, F(i) * 22 - 7, 62}, {-70, F(i) * 22 + 7, 62}, i ? c2 : c1); return {h + Vec3{-2, 0, 17}, 13, true};
	}
	// moustique
	m.Path({{-10, 0, 84}, {-34, 0, 72}, {-58, 0, 52}, {-68, 0, 34}}, 13, 3, 7, c1); for (int i = 0; i < 3; ++i) m.Ball({-26.f - 15 * F(i), 0, 76.f - 13 * F(i)}, {5, 14.f - 2 * F(i), 13.f - 2 * F(i)}, 0xd83a4a); m.Ball({2, 0, 90}, {20, 18, 18}, c1, 0, 1, true); m.Ball({26, 0, 92}, {17, 18, 17}, Shade(c1, 1.3f), 0, 1, true); m.Tube({38, 0, 86}, {80, 0, 62}, 4, .5f, 5, kDark);
	BigEyes(m, {33, 0, 98}, 13, 11, 0, 0xff8a8a); for (const float s : kSides) { m.Leaf({0, s * 6, 104}, {-20, s * 84, 146}, {-44, s * 66, 112}, c2); m.Leaf({-4, s * 6, 102}, {-44, s * 66, 112}, {-40, s * 34, 94}, Shade(c2, .9f)); for (int i = 0; i < 3; ++i) m.Path({{8.f - 9 * F(i), s * 10, 80}, {16.f - 18 * F(i), s * 34, 84}, {20.f - 24 * F(i), s * 46, 36}}, 3, 1, 4, kDark); m.Path({{36, s * 6, 106}, {50, s * 16, 122}}, 2, .5f, 4, kDark); }
	return {{22, 0, 108}, 12, true};
}
Head Stones(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .74f), light = Shade(c1, 1.2f);
	if (b == "golem")
	{
		m.Ball({0, 0, 82}, {46, 58, 44}, c1, .1f, 7, true); m.Ball({14, 0, 128}, {25, 27, 22}, light, .08f, 9); m.Block({26, 0, 136}, {16, 44, 9}, 3, dark);
		for (const float s : kSides) { m.Ball({2, s * 62, 104}, {27, 25, 25}, light, .12f, 4); m.Ball({10, s * 74, 72}, {19, 18, 22}, dark, .1f, 5); m.Ball({22, s * 78, 34}, {27, 24, 27}, c1, .12f, 8); m.Ball({24, s * 80, 54}, {14, 26, 6}, c2); m.Ball({0, s * 27, 38}, {20, 20, 18}, dark, .1f, 3); m.Block({5, s * 28, 13}, {42, 34, 26}, 7, c1, .85f); }
		m.Ball({40, 0, 86}, {13, 18, 18}, c2); m.Tube({38, 14, 96}, {26, 40, 112}, 3, 1, 4, c2); m.Tube({38, -14, 76}, {30, -38, 62}, 3, 1, 4, c2); GlowEyes(m, {37, 0, 128}, 10, 8, c2); return {{8, 0, 146}, 20, true};
	}
	if (b == "yeti")
	{
		m.Ball({0, 0, 80}, {46, 56, 50}, c1, .05f, 3, true); m.Ball({28, 0, 74}, {24, 36, 32}, light, 0, 1, true); m.Ball({16, 0, 126}, {30, 33, 29}, c1, .05f, 6, true); m.Ball({32, 0, 122}, {17, 24, 19}, c2, 0, 1, true);
		for (const float s : kSides) { m.Path({{0, s * 50, 104}, {8, s * 76, 74}, {24, s * 74, 36}}, 25, 19, 8, c1); m.Ball({28, s * 74, 28}, {21, 19, 18}, c2, 0, 1, true); for (int i = -1; i <= 1; ++i) m.Cone({42, s * 74 + F(i) * 11, 8}, 0, 14, 4, kWhite, 4); m.Tube({0, s * 26, 42}, {2, s * 27, 10}, 21, 20, 8, c1); m.Block({10, s * 27, 8}, {44, 32, 16}, 6, c2); m.Path({{10, s * 26, 144}, {4, s * 44, 152}, {12, s * 50, 172}}, 9, 0, 6, 0xd8c8a8); }
		BigEyes(m, {43, 0, 128}, 11, 8, dark); m.Block({46, 0, 110}, {6, 28, 9}, 2, kDark); Teeth(m, {51, 0, 106}, 20, 2, 12, true); for (int i = 0; i < 5; ++i) m.Cone({4, -20.f + 10 * F(i), 148}, 9, 17, 4, i % 2 ? light : c1); return {{8, 0, 152}, 18, true};
	}
	if (b == "snowman")
	{
		m.Ball({0, 0, 34}, {42, 42, 36}, c1, 0, 1, true); m.Ball({0, 0, 80}, {31, 31, 28}, c1, 0, 1, true); m.Ball({0, 0, 116}, {25, 26, 24}, c1, 0, 1, true); m.Path({{22, 0, 114}, {48, 0, 110}}, 6, 0, 6, 0xff8a2a); BigEyes(m, {20, 0, 122}, 10, 7, kDark); for (int i = 0; i < 4; ++i) m.Ball({23.f - std::fabs(F(i) - 1.5f) * 2, -9 + 6 * F(i), 102.f + std::fabs(F(i) - 1.5f) * 3}, {2.5f, 2.5f, 2.5f}, kDark);
		m.Lathe({0, 0, 96}, {{22, 0}, {27, 4}, {22, 10}}, 10, 0xd83a3a); m.Path({{20, 14, 98}, {28, 20, 82}, {32, 18, 66}}, 6, 5, 5, 0xd83a3a); for (int i = 0; i < 2; ++i) m.Ball({30, 0, 74.f + 14 * F(i)}, {3, 4, 4}, kDark); for (const float s : kSides) { m.Path({{0, s * 28, 86}, {8, s * 52, 96}, {6, s * 68, 118}}, 3.5f, 2, 4, 0x6a4a34); m.Tube({7, s * 60, 107}, {14, s * 76, 104}, 2.5f, .5f, 4, 0x6a4a34); }
		m.Lathe({0, 0, 134}, {{34, 0}, {34, 4}, {21, 5}, {19, 28}, {0, 30}}, 10, kDark); m.Lathe({0, 0, 139}, {{21.5f, 0}, {21, 8}}, 10, c2); m.Path({{0, 0, 162}, {-4, 0, 174}, {4, 0, 184}}, 3, 2, 4, 0x8a7a5a); m.Ball({5, 0, 187}, {7, 7, 8}, 0xffc03a); return {{0, 0, 164}, 18, true};
	}
	// cristal
	const auto gem = [&](Vec3 at, float r, float up, float low, uint32_t c) { m.Lathe(at, {{0, -low}, {r, 0}, {r * .82f, up * .45f}, {0, up}}, 6, c); };
	gem({0, 0, 62}, 30, 62, 46, c1); m.Grade(c1, .82f, 1.18f); for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5) * 46; gem({d.x, d.y, 56.f + (i % 2 ? 12.f : -6.f)}, 10, 28, 15, c2); } BigEyes(m, {27, 0, 68}, 11, 9, c2); m.Tube({31, -5, 50}, {31, 5, 50}, 2.5f, 2.5f, 4, kDark); return {{0, 0, 112}, 15, true};
}
Head Soft(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .74f), light = Shade(c1, 1.22f);
	if (b == "slime")
	{
		m.Lathe({}, {{50, 0}, {55, 8}, {53, 26}, {44, 46}, {27, 62}, {10, 70}, {0, 72}}, 12, c1); m.Grade(c1, .8f, 1.16f); m.Path({{0, 0, 68}, {-3, 0, 80}, {5, 0, 90}}, 9, 2, 6, light); m.Ball({38, 22, 48}, {9, 9, 11}, 0xf4fff0); m.Ball({43, 27, 32}, {4, 4, 5}, 0xf4fff0);
		for (int i = 0; i < 4; ++i) { const Vec2 d = Vec2::FromAngle(1.1f + 1.5f * F(i)) * 47; m.Ball({d.x, d.y, 18.f + 11 * F(i % 3)}, {9, 9, 9}, c2); } BigEyes(m, {45, 0, 38}, 15, 11, 0); m.Block({53, 0, 20}, {6, 18, 7}, 2, kDark); m.Ball({54, 0, 18}, {4, 6, 3}, 0xff7a8a); return {{0, 0, 68}, 24, true};
	}
	if (b == "toad")
	{
		m.Ball({-6, 0, 42}, {52, 52, 38}, c1, .03f, 2, true); m.Ball({16, 0, 34}, {40, 46, 28}, c2, 0, 1, true); for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(1.3f + .75f * F(i)) * 34; m.Ball({d.x - 8, d.y, 70}, {9, 9, 7}, i % 2 ? dark : c2); }
		for (const float s : kSides) { m.Path({{-26, s * 38, 40}, {-4, s * 60, 34}, {-30, s * 58, 8}}, 17, 9, 7, c1); m.Block({-12, s * 60, 5}, {44, 24, 10}, 4, dark); m.Path({{26, s * 34, 34}, {40, s * 44, 6}}, 11, 7, 6, c1); m.Block({48, s * 46, 4}, {24, 24, 8}, 3, dark); m.Ball({26, s * 25, 76}, {17, 16, 16}, c1, 0, 1, true); } BigEyes(m, {36, 0, 80}, 25, 12, 0, 0xffe86a);
		m.Path({{46, -36, 46}, {57, -16, 41}, {57, 16, 41}, {46, 36, 46}}, 2.5f, 2.5f, 4, kDark); return {{-4, 0, 76}, 20, true};
	}
	if (b == "mushroom")
	{
		m.Lathe({}, {{24, 0}, {28, 10}, {21, 36}, {18, 56}}, 9, c2); m.Lathe({0, 0, 52}, {{20, 4}, {54, 0}, {60, 6}, {55, 24}, {36, 44}, {14, 54}, {0, 56}}, 12, c1); m.Grade(c1, .82f, 1.12f); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6) * 48; m.Ball({d.x, d.y, 72}, {9, 9, 9}, kWhite, 0, 1, true); } m.Ball({12, 6, 103}, {13, 13, 6}, kWhite);
		BigEyes(m, {22, 0, 36}, 10, 9, Shade(c2, .5f)); m.Tube({27, -5, 21}, {27, 5, 21}, 2.4f, 2.4f, 4, kDark); for (const float s : kSides) { m.Path({{4, s * 20, 34}, {14, s * 34, 26}}, 6, 5, 5, c2); m.Ball({4, s * 13, 4}, {17, 11, 7}, dark); } return {{0, 0, 104}, 20, true};
	}
	if (b == "ghost")
	{
		m.Lathe({0, 0, 24}, {{40, 0}, {38, 20}, {36, 54}, {28, 78}, {12, 90}, {0, 92}}, 11, c1); m.Grade(c1, .82f, 1.12f); for (int i = 0; i < 8; ++i) { const Vec2 d = Turn(i, 8) * 32; m.Path({{d.x, d.y, 26}, {d.x * 1.1f, d.y * 1.1f, 12}, {d.x * 1.3f - 8, d.y * 1.3f, i % 2 ? 2.f : 8.f}}, 12, 1, 5, i % 2 ? c1 : c2); }
		for (const float s : kSides) { m.Path({{8, s * 34, 72}, {28, s * 50, 74}, {40, s * 50, 60}}, 11, 3, 6, c1); m.Ball({31, s * 12, 86}, {6, 8, 11}, kDark, 0, 1, true); m.Ball({36, s * 12 + 2, 90}, {2.5f, 3, 3.5f}, c2); } m.Ball({35, 0, 66}, {5, 9, 11}, kDark, 0, 1, true); return {{0, 0, 112}, 19, true};
	}
	if (b == "jellyfish")
	{
		m.Lathe({0, 0, 70}, {{16, 6}, {46, 0}, {50, 8}, {44, 32}, {26, 50}, {0, 58}}, 12, c1); m.Grade(c1, .84f, 1.14f); for (int i = 0; i < 12; ++i) { const Vec2 d = Turn(i, 12) * 46; m.Ball({d.x, d.y, 71}, {7, 7, 7}, c2); } for (int i = 0; i < 7; ++i) { const Vec2 d = Turn(i, 7) * 27; const float w = i % 2 ? 9.f : -9.f; m.Path({{d.x, d.y, 74}, {d.x + w, d.y, 50}, {d.x - w, d.y, 28}, {d.x + w, d.y, 4}}, 6, 1, 5, i % 2 ? c2 : c1); }
		BigEyes(m, {42, 0, 92}, 14, 10, 0); m.Tube({47, -5, 78}, {47, 5, 78}, 2.2f, 2.2f, 4, kDark); for (const float s : kSides) m.Ball({22, s * 22, 116}, {9, 9, 5}, light); return {{0, 0, 124}, 19, true};
	}
	// kraken
	m.Lathe({-4, 0, 34}, {{30, 0}, {34, 18}, {44, 46}, {42, 74}, {26, 98}, {0, 108}}, 11, c1); m.Grade(c1, .82f, 1.15f); for (const float s : kSides) m.Leaf({-10, s * 36, 104}, {-24, s * 70, 120}, {-14, s * 34, 72}, c2);
	for (int i = 0; i < 8; ++i) { const Vec2 d = Vec2::FromAngle(2 * kPi * (F(i) + .5f) / 8), e{-d.y, d.x}; const float w = i % 2 ? 16.f : -16.f; m.Path({{d.x * 22, d.y * 22, 38}, {d.x * 50, d.y * 50, 18}, {d.x * 78 + e.x * w, d.y * 78 + e.y * w, 10}, {d.x * 96 + e.x * w, d.y * 96 + e.y * w, 30}, {d.x * 88, d.y * 88, 48}}, 14, 2, 6, c1); for (int j = 0; j < 3; ++j) m.Ball({d.x * (44.f + 17 * F(j)) + e.x * w * .4f * F(j), d.y * (44.f + 17 * F(j)) + e.y * w * .4f * F(j), 9}, {6, 6, 5}, c2); }
	BigEyes(m, {32, 0, 66}, 17, 13, c2, 0xffe86a); m.Cone({34, 0, 42}, 9, 12, 4, 0x3a2a30); return {{-4, 0, 134}, 24, true};
}
Head Long(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .74f);
	if (b == "serpent")
	{
		m.Path({{-60, 34, 8}, {-22, 46, 10}, {18, 34, 12}, {26, 0, 14}, {4, -26, 16}, {-28, -22, 18}, {-34, 4, 26}, {-14, 12, 44}, {10, 6, 66}, {18, 0, 92}}, 6, 17, 8, c1); for (int i = 0; i < 4; ++i) m.Block({14.f + 5 * F(i), 2.f - F(i), 52.f + 13 * F(i)}, {18, 24, 7}, 3, c2);
		for (const float s : kSides) { m.Leaf({16, s * 10, 102}, {6, s * 40, 84}, {14, s * 10, 56}, c2); m.Leaf({16, s * 10, 102}, {4, s * 32, 108}, {6, s * 40, 84}, c1); } const Vec3 h{32, 0, 104};
		m.Ball(h, {32, 25, 19}, c1, 0, 1, true); m.Ball(h + Vec3{10, 0, -8}, {24, 20, 11}, c2, 0, 1, true); BigEyes(m, h + Vec3{20, 0, 8}, 13, 8, dark, 0xffe86a); Teeth(m, h + Vec3{30, 0, -10}, 14, 2, 13, false); m.Tube(h + Vec3{28, 0, -9}, h + Vec3{48, 0, -14}, 2, 2, 4, 0xe83a5a); for (const float s : kSides) m.Tube(h + Vec3{48, 0, -14}, h + Vec3{57, s * 6, -12}, 1.6f, .3f, 4, 0xe83a5a); return {h + Vec3{-8, 0, 16}, 14, true};
	}
	// ver géant qui sort du sable
	m.Lathe({}, {{58, 0}, {50, 7}, {34, 11}}, 11, Shade(c1, 1.2f)); std::vector<Vec3> p; for (int i = 0; i < 7; ++i) { const float t = F(i) / 6; p.push_back({-26 + 46 * t * t, 12 * std::sin(t * 5), 4 + 106 * t}); }
	m.Path(p, 32, 26, 9, c1); for (int i = 1; i < 6; ++i) { Mesh r; r.Ring(20, 36.f - F(i), -5, 10, 2 * kPi, 11, i % 2 ? c2 : dark); m.Append(r, p[static_cast<size_t>(i)], 0, 1, -.15f * F(i)); } const Vec3 h{26, -11, 116};
	Mesh jaw; jaw.Lathe({}, {{24, -12}, {38, 6}, {36, 14}, {20, 2}, {0, -4}}, 11, c1); jaw.Lathe({}, {{31, 11}, {18, 5}, {0, 1}}, 11, 0x5a1a22); for (int i = 0; i < 9; ++i) { const Vec2 d = Turn(i, 9); jaw.Path({{d.x * 33, d.y * 33, 11}, {d.x * 24, d.y * 24, 26}}, 6, 0, 4, kWhite); } m.Append(jaw, h, 0, 1, -.95f); for (const float s : kSides) { m.Ball(h + Vec3{8, s * 27, 22}, {8, 8, 8}, 0xffe04a, 0, 1, true); m.Ball(h + Vec3{14, s * 29, 23}, {4, 4, 5}, kDark); } return {h + Vec3{-14, 0, 30}, 18, true};
}
Head Plants(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .72f);
	if (b == "treant")
	{
		m.Lathe({}, {{36, 0}, {27, 12}, {24, 50}, {29, 92}, {22, 104}}, 9, c1); for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(1.25f * F(i) + .6f); m.Path({{d.x * 22, d.y * 22, 16}, {d.x * 44, d.y * 44, 9}, {d.x * 62, d.y * 62, 0}}, 12, 2, 5, dark); }
		for (const float s : kSides) { m.Path({{0, s * 22, 78}, {18, s * 48, 82}, {38, s * 58, 60}}, 12, 8, 6, c1); for (int i = -1; i <= 1; ++i) m.Path({{38, s * 58, 60}, {48, s * 58 + F(i) * 10, 46}, {58, s * 56 + F(i) * 13, 40}}, 5, 1, 4, dark); m.Ball({14, s * 50, 92}, {17, 17, 13}, c2, .12f, 6); }
		m.Ball({-4, 0, 130}, {52, 54, 36}, c2, .1f, 11, true); m.Ball({14, 28, 150}, {28, 28, 22}, Shade(c2, 1.18f), .12f, 5); m.Ball({-8, -26, 154}, {30, 28, 22}, Shade(c2, .84f), .12f, 8); GlowEyes(m, {27, 0, 74}, 11, 9, 0xffe04a); m.Block({27, 0, 50}, {9, 28, 14}, 3, kDark); Teeth(m, {32, 0, 57}, 20, 3, 8, false, Shade(c1, 1.4f)); m.Path({{26, 0, 68}, {40, 0, 62}}, 6, 3, 5, dark); return {{-2, 0, 164}, 24, true};
	}
	// plante carnivore
	m.Path({{-8, 0, 0}, {-20, 0, 28}, {-10, 0, 56}, {6, 0, 78}}, 13, 10, 7, c2); for (int i = 0; i < 6; ++i) { const Vec2 d = Turn(i, 6), e{-d.y, d.x}; const Vec3 tip{d.x * 66, d.y * 66, 16}, mid{d.x * 34, d.y * 34, 24}; m.Leaf({0, 0, 6}, mid + Vec3{e.x * 15, e.y * 15, -4}, tip, c2); m.Leaf({0, 0, 6}, tip, mid - Vec3{e.x * 15, e.y * 15, 4}, Shade(c2, .8f)); }
	Mesh up, low; up.Lathe({}, {{42, 0}, {40, 14}, {25, 30}, {0, 36}}, 11, c1); up.Lathe({}, {{40, -1}, {0, 6}}, 11, 0x6a1a3a); for (int i = 0; i < 9; ++i) { const Vec2 d = Vec2::FromAngle(-1.7f + .425f * F(i)) * 37; up.Cone({d.x, d.y, -13}, 0, 14, 4, kWhite, 5); }
	low.Lathe({}, {{0, -30}, {24, -24}, {39, -10}, {41, 0}}, 11, dark); low.Lathe({}, {{39, 1}, {0, -6}}, 11, 0x6a1a3a); for (int i = 0; i < 8; ++i) { const Vec2 d = Vec2::FromAngle(-1.5f + .43f * F(i)) * 36; low.Cone({d.x, d.y, 0}, 5, 13, 4, kWhite); } m.Append(up, {10, 0, 108}, 0, 1, .42f); m.Append(low, {10, 0, 98}, 0, 1, -.12f);
	m.Path({{24, 0, 98}, {52, 0, 98}, {66, 0, 86}}, 8, 3, 6, 0xff8aa0); for (int i = 0; i < 5; ++i) { const Vec2 d = Turn(i, 5) * 24; m.Ball({d.x - 4, d.y, 136}, {8, 8, 5}, 0xffd0e0); } for (const float s : kSides) { m.Ball({16, s * 22, 138}, {10, 10, 10}, kWhite, 0, 1, true); m.Ball({24, s * 22, 139}, {4, 5, 6}, kDark); } return {{-2, 0, 142}, 18, true};
}
Head Machines(Mesh& m, const std::string& b, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .7f), light = Shade(c1, 1.2f);
	if (b == "robot")
	{
		m.Block({0, 0, 78}, {52, 66, 56}, 9, c1, .9f); m.Block({26, 0, 80}, {8, 38, 30}, 4, dark); m.Tube({28, -7, 84}, {33, -7, 84}, 10, 10, 9, kWhite); m.Tube({32, -7, 84}, {35, -4, 90}, 1.5f, 1, 4, 0xe83a3a); for (int i = 0; i < 2; ++i) m.Ball({31, 12, 74.f + 13 * F(i)}, {4, 5, 5}, i ? 0x5aff8a : c2); m.Block({0, 0, 49}, {38, 46, 10}, 3, dark);
		const Vec3 h{4, 0, 126}; m.Tube({0, 0, 102}, {0, 0, 112}, 12, 12, 8, dark); m.Block(h, {42, 48, 34}, 8, light); m.Block(h + Vec3{19, 0, 2}, {8, 38, 17}, 4, kDark); for (const float s : kSides) { m.Ball(h + Vec3{23, s * 10, 2}, {3, 6, 6}, c2, 0, 1, true); m.Tube(h + Vec3{0, s * 23, 0}, h + Vec3{0, s * 30, 0}, 9, 7, 8, c2); } m.Path({h + Vec3{0, 0, 16}, h + Vec3{-3, 0, 30}}, 2.5f, 2, 5, dark); m.Ball(h + Vec3{-3, 0, 34}, {7, 7, 7}, 0xff5a4a, 0, 1, true);
		for (const float s : kSides) { m.Ball({0, s * 42, 96}, {17, 15, 16}, c2, 0, 1, true); m.Path({{0, s * 46, 92}, {8, s * 54, 72}, {26, s * 54, 62}}, 9, 9, 7, dark); m.Block({36, s * 54, 58}, {28, 25, 24}, 6, light); for (int i = -1; i <= 1; i += 2) m.Block({54, s * 54 + F(i) * 7, 58}, {14, 7, 9}, 2, dark); m.Tube({0, s * 18, 46}, {0, s * 19, 16}, 9, 9, 7, dark); m.Block({6, s * 19, 10}, {42, 28, 20}, 6, c1, .85f); }
		for (const float s : kSides) { m.Tube({-30, s * 16, 70}, {-30, s * 16, 118}, 8, 7, 7, dark); m.Lathe({-30, s * 16, 116}, {{7, 0}, {11, 6}, {9, 8}}, 7, c2); } return {h + Vec3{0, 0, 17}, 19, true};
	}
	// drone
	m.Ball({0, 0, 88}, {34, 34, 30}, c1, 0, 1, true); Mesh ring; ring.Ring(34, 41, -5, 10, 2 * kPi, 14, dark); m.Append(ring, {0, 0, 88}); m.Tube({26, 0, 88}, {38, 0, 88}, 21, 19, 11, kDark); m.Ball({38, 0, 88}, {8, 14, 14}, c2, 0, 1, true); m.Ball({44, 4, 93}, {3, 4, 4}, kWhite);
	for (const float s : kSides) for (const float x : {-30.f, 26.f}) { m.Path({{x * .6f, s * 24, 96}, {x * 1.3f, s * 56, 108}}, 4, 3, 5, dark); m.Tube({x * 1.3f, s * 56, 104}, {x * 1.3f, s * 56, 114}, 6, 5, 7, c2); Mesh r; r.Ring(0, 28, 0, 2, .7f, 3, kSteel); m.Append(r, {x * 1.3f, s * 56, 114}, .6f); m.Append(r, {x * 1.3f, s * 56, 114}, .6f + kPi); }
	for (const float s : kSides) m.Path({{6, s * 12, 62}, {10, s * 18, 44}, {20, s * 10, 32}}, 4, 1, 5, light); m.Path({{-6, 0, 116}, {-12, 0, 136}}, 2, 1.5f, 4, dark); m.Ball({-12, 0, 139}, {5, 5, 5}, c2); return {{0, 0, 114}, 17, true};
}
Head Fish(Mesh& m, uint32_t c1, uint32_t c2)
{
	m.Path({{-46, 0, 62}, {-24, 0, 62}}, 9, 20, 8, c1); m.Ball({0, 0, 62}, {42, 28, 34}, c1, 0, 1, true); m.Ball({8, 0, 50}, {34, 24, 22}, Shade(c1, 1.3f), 0, 1, true); m.Leaf({-40, 0, 62}, {-86, 0, 100}, {-68, 0, 62}, c2); m.Leaf({-40, 0, 62}, {-68, 0, 62}, {-86, 0, 26}, Shade(c2, .85f)); for (int i = 0; i < 3; ++i) m.Leaf({14.f - 15 * F(i), 0, 88}, {-14.f - 17 * F(i), 0, 122.f - 8 * F(i)}, {-6.f - 15 * F(i), 0, 88}, i % 2 ? Shade(c2, .85f) : c2);
	for (const float s : kSides) { m.Leaf({2, s * 26, 56}, {-26, s * 60, 66}, {-24, s * 48, 34}, c2); for (int i = 0; i < 2; ++i) m.Path({{-6.f - 13 * F(i), s * 27, 74}, {-10.f - 13 * F(i), s * 27.5f, 56}}, 2.4f, 1.4f, 4, c2); } BigEyes(m, {27, 0, 74}, 17, 11, Shade(c1, .6f)); m.Ball({34, 0, 50}, {11, 20, 10}, 0x5a1a22); Teeth(m, {45, 0, 57}, 26, 5, 10, false); Teeth(m, {44, 0, 42}, 24, 4, 9, true); return {{-2, 0, 94}, 14, true};
}
Head Watcher(Mesh& m, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .74f);
	m.Ball({0, 0, 88}, {43, 43, 43}, c1, 0, 1, true); m.Ball({17, 0, 90}, {30, 33, 33}, 0xfff6e8, 0, 1, true); m.Ball({33, 0, 90}, {17, 21, 22}, c2, 0, 1, true); m.Ball({46, 0, 90}, {5, 8, 14}, kDark, 0, 1, true); m.Ball({49, 8, 100}, {3, 5, 5}, kWhite);
	for (const float s : kSides) m.Path({{34, s * 5, 120}, {34, s * 24, 121}, {18, s * 40, 104}}, 8, 5, 5, dark); m.Path({{36, -22, 62}, {42, 0, 56}, {36, 22, 62}}, 6, 6, 5, dark);
	for (int i = 0; i < 6; ++i) { const float a = 2 * kPi * F(i) / 6; m.Path({{-24, std::cos(a) * 24, 88 + std::sin(a) * 24}, {-50, std::cos(a) * 42, 84 + std::sin(a) * 40}, {-70, std::cos(a) * 34, 78 + std::sin(a) * 52}}, 9, 2, 5, dark); m.Ball({-72, std::cos(a) * 33, 78 + std::sin(a) * 54}, {7, 7, 7}, c2, 0, 1, true); } return {{-6, 0, 126}, 20, true};
}
Head Dragons(Mesh& m, bool hydra, uint32_t c1, uint32_t c2)
{
	const uint32_t dark = Shade(c1, .74f), belly = Shade(c2, 1.12f);
	m.Ball({-8, 0, 70}, {52, 38, 38}, c1, 0, 1, true); m.Ball({6, 0, 60}, {42, 30, 31}, belly, 0, 1, true);
	const auto head = [&](Vec3 h, float yaw, float scale)
	{
		Mesh g;
		g.Ball({}, {27, 25, 22}, c1, 0, 1, true); g.Path({{14, 0, -3}, {42, 0, -7}}, 18, 12, 7, c1); g.Ball({42, 0, -5}, {10, 13, 10}, c1); g.Block({26, 0, -20}, {42, 22, 8}, 3, belly); Teeth(g, {44, 0, -11}, 20, 4, 9, false); for (const float s : kSides) { g.Ball({50, s * 6, 1}, {3, 3, 3}, kDark); g.Leaf({-8, s * 20, 4}, {-34, s * 42, 14}, {-20, s * 20, -8}, c2); }
		Horns(g, {-10, 0, 14}, 12, 36, c2); BigEyes(g, {17, 0, 10}, 14, 8, dark, 0xffe86a); m.Append(g, h, yaw, scale);
	};
	if (hydra) { for (int i = -1; i <= 1; ++i) { const float y = F(i) * 52, z = i ? 128.f : 150.f; m.Path({{24, F(i) * 14, 82}, {50, y * .7f, 96}, {46, y, z - 24}, {62, y, z - 4}}, 18, 13, 7, c1); head({72, y, z}, F(i) * .3f, i ? .82f : .95f); } }
	else { m.Path({{26, 0, 80}, {50, 0, 96}, {56, 0, 118}, {68, 0, 130}}, 23, 15, 8, c1); for (int i = 0; i < 3; ++i) m.Block({62.f + 4 * F(i), 0, 88.f + 12 * F(i)}, {14, 20, 8}, 3, belly); head({80, 0, 138}, 0, 1); }
	Wings(m, {-12, 0, 96}, hydra ? 100.f : 136.f, hydra ? 44.f : 62.f, c2, dark); m.Path({{-46, 0, 62}, {-86, 0, 44}, {-120, 10, 38}, {-150, 6, 58}}, 25, 4, 8, c1); m.Cone({-152, 6, 58}, 14, 26, 4, c2);
	for (int i = 0; i < 6; ++i) m.Cone({26.f - 21 * F(i), 0, 104.f - std::fabs(F(i) - 1.5f) * 7 - (i > 3 ? 14.f * F(i - 3) : 0.f)}, 10, 21, 4, c2);
	for (const float s : kSides) { m.Path({{24, s * 26, 58}, {30, s * 36, 34}, {30, s * 34, 8}}, 14, 9, 6, c1); m.Block({37, s * 34, 6}, {30, 22, 12}, 4, dark); m.Path({{-36, s * 28, 62}, {-24, s * 40, 36}, {-38, s * 38, 8}}, 19, 10, 6, c1); m.Block({-30, s * 38, 6}, {34, 24, 12}, 4, dark); for (int i = -1; i <= 1; ++i) for (const float x : {50.f, -15.f}) m.Cone({x, s * (x > 0 ? 34.f : 38.f) + F(i) * 8, 0}, 4, 9, 4, kWhite); }
	return {hydra ? Vec3{66, 0, 170} : Vec3{72, 0, 158}, 14, true};
}
}

const std::vector<std::string>& CreatureBodies()
{
	static const std::vector<std::string> bodies = {"slime", "toad", "wolf", "mammoth", "spider", "scorpion", "crab", "beetle", "bat", "bird", "mosquito", "golem", "yeti", "snowman", "crystal",
		"humanoid", "skeleton", "mummy", "demon", "witch", "knight", "pharaoh", "queen", "lich", "mushroom", "ghost", "jellyfish", "kraken", "serpent", "worm", "plant", "treant", "fish", "eye", "robot", "drone", "dragon", "hydra"};
	return bodies;
}

Mesh Creature(const std::string& b, uint32_t c1, uint32_t c2, bool boss)
{
	Mesh m;
	Head head;
	const auto is = [&b](std::initializer_list<const char*> names) { return std::any_of(names.begin(), names.end(), [&b](const char* n) { return b == n; }); };
	if (is({"wolf"})) head = Wolf(m, c1, c2);
	else if (is({"mammoth"})) head = Mammoth(m, c1, c2);
	else if (is({"spider", "scorpion", "crab", "beetle"})) head = Bugs(m, b, c1, c2);
	else if (is({"bat", "bird", "mosquito"})) head = Flyers(m, b, c1, c2);
	else if (is({"golem", "yeti", "snowman", "crystal"})) head = Stones(m, b, c1, c2);
	else if (is({"slime", "toad", "mushroom", "ghost", "jellyfish", "kraken"})) head = Soft(m, b, c1, c2);
	else if (is({"serpent", "worm"})) head = Long(m, b, c1, c2);
	else if (is({"plant", "treant"})) head = Plants(m, b, c1, c2);
	else if (is({"robot", "drone"})) head = Machines(m, b, c1, c2);
	else if (is({"fish"})) head = Fish(m, c1, c2);
	else if (is({"eye"})) head = Watcher(m, c1, c2);
	else if (is({"dragon", "hydra"})) head = Dragons(m, b == "hydra", c1, c2);
	else head = Biped(m, b, c1, c2);
	if (boss && head.crowned) Crown(m, head.crown, head.radius, c2);
	return m;
}
}
