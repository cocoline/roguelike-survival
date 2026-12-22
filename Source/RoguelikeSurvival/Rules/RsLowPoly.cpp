#include "RsLowPoly.h"

namespace rs
{
uint32_t Shade(uint32_t color, float f)
{
	const auto part = [f, color](int shift) { return static_cast<uint32_t>(Clamp(static_cast<float>((color >> shift) & 255u) * f, 0, 255)) << shift; };
	return part(16) | part(8) | part(0);
}

Vec3 Rotate(Vec3 v, float yaw, float pitch)
{
	const float cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
	const float x = v.x * cp - v.z * sp, z = v.x * sp + v.z * cp;
	return {x * cy - v.y * sy, x * sy + v.y * cy, z};
}

/** Oriente la facette vers l'extérieur du volume : la normale (b-a)x(c-a) s'éloigne de "inside". */
void Mesh::Face(Vec3 a, Vec3 b, Vec3 c, Vec3 inside, uint32_t color)
{
	const Vec3 n = (b - a).Cross(c - a);
	if (n.Dot(n) < 1e-6f) return;
	const Vec3 middle = (a + b + c) * (1.f / 3);
	if (n.Dot(middle - inside) < 0) tris.push_back({a, c, b, color});
	else tris.push_back({a, b, c, color});
}
void Mesh::Leaf(Vec3 a, Vec3 b, Vec3 c, uint32_t color)
{
	// Deux faces légèrement écartées pour éviter le scintillement.
	const Vec3 gap = (b - a).Cross(c - a).Norm() * .6f;
	tris.push_back({a + gap, b + gap, c + gap, color});
	tris.push_back({a - gap, c - gap, b - gap, color});
}
void Mesh::Box(Vec3 o, Vec3 s, uint32_t color, float top)
{
	const float x = s.x / 2, y = s.y / 2, z = s.z / 2;
	const Vec3 v[8] = {o + Vec3{-x, -y, -z}, o + Vec3{x, -y, -z}, o + Vec3{x, y, -z}, o + Vec3{-x, y, -z},
		o + Vec3{-x * top, -y * top, z}, o + Vec3{x * top, -y * top, z}, o + Vec3{x * top, y * top, z}, o + Vec3{-x * top, y * top, z}};
	const int quads[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
	for (const auto& q : quads) { Face(v[q[0]], v[q[1]], v[q[2]], o, color); Face(v[q[0]], v[q[2]], v[q[3]], o, color); }
}
void Mesh::Tube(Vec3 from, Vec3 to, float r1, float r2, int sides, uint32_t color)
{
	const Vec3 axis = (to - from).Norm();
	const Vec3 u = axis.Cross(std::fabs(axis.z) > .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}).Norm(), w = axis.Cross(u);
	const Vec3 mid = (from + to) * .5f;
	for (int i = 0; i < sides; ++i)
	{
		const float a = 2 * kPi * static_cast<float>(i) / static_cast<float>(sides), b = 2 * kPi * static_cast<float>(i + 1) / static_cast<float>(sides);
		const Vec3 da = u * std::cos(a) + w * std::sin(a), db = u * std::cos(b) + w * std::sin(b);
		Face(from + da * r1, from + db * r1, to + da * r2, mid, color);
		Face(from + db * r1, to + db * r2, to + da * r2, mid, color);
		Face(from, from + da * r1, from + db * r1, mid, color);
		Face(to, to + da * r2, to + db * r2, mid, color);
	}
}
void Mesh::Cone(Vec3 base, float r, float h, int sides, uint32_t color, float top) { Tube(base, base + Vec3{0, 0, h}, r, top, sides, color); }
void Mesh::Ball(Vec3 o, Vec3 r, uint32_t color, float jitter, uint32_t seed, bool smooth)
{
	const float t = 1.618034f;
	const Vec3 raw[12] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
	const int f[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
	Rng rng(seed);
	Vec3 v[12];
	for (int i = 0; i < 12; ++i) v[i] = raw[i].Norm() * (1.f + (jitter > 0 ? rng.Range(-jitter, jitter) : 0.f));
	const auto place = [&](Vec3 p) { return o + Vec3{p.x * r.x, p.y * r.y, p.z * r.z}; };
	for (const auto& q : f)
	{
		const Vec3 a = v[q[0]], b = v[q[1]], c = v[q[2]];
		if (!smooth) { Face(place(a), place(b), place(c), o, color); continue; }
		const Vec3 ab = (a + b).Norm(), bc = (b + c).Norm(), ca = (c + a).Norm();
		Face(place(a), place(ab), place(ca), o, color); Face(place(b), place(bc), place(ab), o, color);
		Face(place(c), place(ca), place(bc), o, color); Face(place(ab), place(bc), place(ca), o, color);
	}
}
void Mesh::Ring(float inner, float outer, float z, float h, float arc, int n, uint32_t color)
{
	for (int i = 0; i < n; ++i)
	{
		const float a = -arc / 2 + arc * static_cast<float>(i) / static_cast<float>(n), b = -arc / 2 + arc * static_cast<float>(i + 1) / static_cast<float>(n);
		const Vec3 da{std::cos(a), std::sin(a), 0}, db{std::cos(b), std::sin(b), 0};
		const Vec3 up{0, 0, z + h}, low{0, 0, z};
		const Vec3 mid = (da + db) * ((inner + outer) / 4) + Vec3{0, 0, z + h / 2};
		Face(da * inner + up, da * outer + up, db * outer + up, mid, color); Face(da * inner + up, db * outer + up, db * inner + up, mid, color);
		Face(da * outer + up, da * outer + low, db * outer + low, mid, color); Face(da * outer + up, db * outer + low, db * outer + up, mid, color);
		if (inner > 0) { Face(da * inner + up, da * inner + low, db * inner + low, mid, color); Face(da * inner + up, db * inner + low, db * inner + up, mid, color); }
	}
}
void Mesh::Append(const Mesh& m, Vec3 offset, float yaw, float scale, float pitch)
{
	for (const Tri& t : m.tris) tris.push_back({Rotate(t.a * scale, yaw, pitch) + offset, Rotate(t.b * scale, yaw, pitch) + offset, Rotate(t.c * scale, yaw, pitch) + offset, t.color});
}

namespace models
{
namespace
{
constexpr uint32_t kWood = 0x8a5a32, kSteel = 0xc4ccd4, kGold = 0xf0c040, kDark = 0x26262e, kWhite = 0xffffff;

void Eyes(Mesh& m, Vec3 at, float gap, float size, uint32_t color)
{
	for (const float s : {-1.f, 1.f}) m.Box(at + Vec3{0, s * gap, 0}, {size * .6f, size, size * 1.3f}, color);
}
void Wings(Mesh& m, Vec3 root, float span, float height, uint32_t color, int feathers)
{
	for (const float s : {-1.f, 1.f})
		for (int i = 0; i < feathers; ++i)
		{
			const float t = static_cast<float>(i) / static_cast<float>(feathers), drop = height * (1.f - 1.5f * t);
			m.Leaf(root + Vec3{0, s * 6, 8}, root + Vec3{-span * .3f, s * span * (1.f - .3f * t), drop}, root + Vec3{-span * .15f, s * span * .45f, drop - height * .7f}, i % 2 ? Shade(color, .82f) : color);
		}
}
void CrownOn(Mesh& m, Vec3 at, float r, uint32_t color)
{
	m.Cone(at, r, 8, 7, color, r * 1.05f);
	for (int i = 0; i < 6; ++i)
	{
		const Vec2 d = Vec2::FromAngle(kPi / 3 * static_cast<float>(i)) * (r * .9f);
		m.Cone(at + Vec3{d.x, d.y, 7}, 5, 13, 4, color);
	}
}
void HornsOn(Mesh& m, Vec3 at, float gap, float len, uint32_t color)
{
	for (const float s : {-1.f, 1.f})
	{
		const Vec3 a = at + Vec3{0, s * gap, 0}, b = a + Vec3{0, s * len * .5f, len * .35f};
		m.Tube(a, b, len * .18f, len * .13f, 5, color);
		m.Tube(b, b + Vec3{len * .1f, s * len * .05f, len * .6f}, len * .13f, 0, 5, color);
	}
}

void HeadGear(Mesh& m, const HeroLook& k)
{
	const Vec3 h{0, 0, 142};
	const std::string& g = k.head;
	if (g == "helmet") { m.Ball(h + Vec3{-2, 0, 6}, {31, 31, 28}, kSteel); m.Box(h + Vec3{27, 0, 6}, {8, 8, 34}, k.accent); }
	else if (g == "hood") { m.Cone(h + Vec3{-6, 0, 2}, 33, 40, 6, k.primary, 6); m.Cone(h + Vec3{-4, 0, -20}, 28, 24, 6, k.primary, 33); m.Ball(h + Vec3{12, 0, -4}, {20, 20, 18}, k.skin); }
	else if (g == "wizard") { m.Cone(h + Vec3{0, 0, 14}, 46, 6, 8, k.secondary, 44); m.Cone(h + Vec3{0, 0, 18}, 28, 34, 7, k.primary, 14); m.Tube(h + Vec3{0, 0, 50}, h + Vec3{-18, 0, 76}, 14, 0, 6, k.primary); }
	else if (g == "crownice") { m.Ball(h + Vec3{-9, 0, 6}, {27, 31, 27}, 0xf4f8ff); m.Tube(h + Vec3{-24, 0, 0}, h + Vec3{-30, 0, -52}, 12, 5, 5, 0xf4f8ff); for (int i = -2; i <= 2; ++i) m.Cone(h + Vec3{14, static_cast<float>(i) * 9, 20}, 5, 26.f - 6.f * std::fabs(static_cast<float>(i)), 4, 0x9ae4ff); }
	else if (g == "ninja") { m.Ball(h + Vec3{-1, 0, 2}, {29, 29, 29}, k.primary); m.Box(h + Vec3{22, 0, 5}, {12, 40, 11}, k.skin); m.Box(h + Vec3{-1, 0, 15}, {57, 57, 8}, k.accent); m.Leaf(h + Vec3{-26, 0, 16}, h + Vec3{-66, 12, 6}, h + Vec3{-60, -10, 20}, k.accent); }
	else if (g == "skullhood") { m.Cone(h + Vec3{-6, 0, -18}, 34, 62, 6, k.primary, 4); m.Ball(h + Vec3{15, 0, -2}, {18, 19, 20}, k.skin); HornsOn(m, h + Vec3{0, 0, 16}, 18, 26, 0xe8e4d0); }
	else if (g == "viking") { m.Cone(h + Vec3{0, 0, 8}, 30, 24, 7, kSteel, 10); m.Cone(h + Vec3{0, 0, 5}, 32, 7, 7, k.accent, 32); HornsOn(m, h + Vec3{0, 0, 14}, 26, 30, 0xf0e8d0); m.Cone(h + Vec3{16, 0, -44}, 3, 38, 5, 0xd07a30, 18); }
	else if (g == "ribbon") { m.Ball(h + Vec3{-7, 0, 6}, {28, 30, 26}, 0x5a3a2a); m.Ball(h + Vec3{-18, 0, 32}, {14, 14, 14}, 0x5a3a2a); for (const float s : {-1.f, 1.f}) m.Leaf(h + Vec3{-20, s * 4, 28}, h + Vec3{-62, s * 34, 26}, h + Vec3{-58, s * 16, -6}, k.accent); }
	else if (g == "goggles") { m.Ball(h + Vec3{-6, 0, 8}, {28, 30, 26}, 0xc85a2a, .12f, 5); for (const float s : {-1.f, 1.f}) m.Tube(h + Vec3{20, s * 11, 18}, h + Vec3{30, s * 11, 20}, 10, 9, 7, k.accent); m.Box(h + Vec3{0, 0, 18}, {52, 58, 7}, kDark); }
	else if (g == "star") { m.Ball(h + Vec3{-7, 0, 5}, {29, 32, 29}, 0xe8e0ff); m.Ball(h + Vec3{-16, 24, -20}, {12, 10, 22}, 0xe8e0ff); m.Ball(h + Vec3{-16, -24, -20}, {12, 10, 22}, 0xe8e0ff); for (int i = 0; i < 5; ++i) m.Tube(h + Vec3{4, 0, 50}, h + Vec3{4, std::sin(2 * kPi * static_cast<float>(i) / 5) * 17, 50 + std::cos(2 * kPi * static_cast<float>(i) / 5) * 17}, 6, 0, 4, k.accent); }
}
void FeatureOn(Mesh& m, const HeroLook& k)
{
	const Vec3 h{0, 0, 142};
	const std::string& f = k.feature;
	if (f == "horns") HornsOn(m, h + Vec3{4, 0, 18}, 22, 30, k.accent);
	else if (f == "crown") CrownOn(m, h + Vec3{0, 0, 22}, 27, kGold);
	else if (f == "halo") { Mesh r; r.Ring(24, 32, 0, 5, 2 * kPi, 12, 0xffe88a); m.Append(r, h + Vec3{0, 0, 50}); }
	else if (f == "plume") { for (int i = 0; i < 3; ++i) m.Tube(h + Vec3{-4, 0, 30}, h + Vec3{-22.f - 14.f * static_cast<float>(i), 0, 62.f - 14.f * static_cast<float>(i)}, 6, 1, 4, k.accent); }
	else if (f == "feather") { m.Leaf(h + Vec3{-10, 22, 16}, h + Vec3{-30, 30, 58}, h + Vec3{-22, 26, 20}, k.accent); m.Leaf(h + Vec3{-14, 22, 12}, h + Vec3{-44, 32, 40}, h + Vec3{-26, 26, 8}, Shade(k.accent, .75f)); }
	else if (f == "spikes") { for (const float s : {-1.f, 1.f}) for (int i = 0; i < 3; ++i) m.Tube({0, s * 30, 108}, {static_cast<float>(i - 1) * 16, s * (52.f - 4.f * static_cast<float>(i)), 132}, 7, 0, 4, k.accent); }
	else if (f == "wings") Wings(m, {-20, 0, 96}, 78, 56, k.accent, 4);
	else if (f == "aura") { for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 3 * static_cast<float>(i)) * 56; m.Ball({d.x, d.y, 70.f + (i % 2 ? 34.f : 0.f)}, {6, 6, 10}, k.accent); } }
	else if (f == "mask") m.Box(h + Vec3{23, 0, 0}, {12, 42, 14}, k.accent);
	else if (f == "ears") { for (const float s : {-1.f, 1.f}) m.Cone(h + Vec3{0, s * 17, 20}, 10, 26, 4, k.accent); }
	else if (f == "flower") { for (int i = 0; i < 5; ++i) { const float a = 2 * kPi * static_cast<float>(i) / 5; m.Ball(h + Vec3{6 + std::cos(a) * 9, 26, 16 + std::sin(a) * 9}, {6, 4, 6}, k.accent); } m.Ball(h + Vec3{6, 29, 16}, {5, 4, 5}, kGold); }
	else if (f == "antlers") { for (const float s : {-1.f, 1.f}) { const Vec3 a = h + Vec3{0, s * 14, 20}, b = a + Vec3{-4, s * 16, 28}; m.Tube(a, b, 4, 3, 4, kWood); m.Tube(b, b + Vec3{8, s * 4, 20}, 3, 0, 4, kWood); m.Tube(b, b + Vec3{-10, s * 14, 10}, 3, 0, 4, kWood); } }
	else if (f == "beard") m.Cone(h + Vec3{15, 0, -46}, 4, 42, 5, k.accent, 21);
	else if (f == "goggles" || f == "monocle") { for (const float s : {-1.f, 1.f}) if (f == "goggles" || s > 0) m.Tube(h + Vec3{20, s * 11, 3}, h + Vec3{32, s * 11, 3}, 11, 10, 7, kGold); }
	else if (f == "turban") { m.Ball(h + Vec3{-3, 0, 20}, {34, 34, 20}, k.accent); m.Ball(h + Vec3{29, 0, 20}, {6, 6, 8}, k.secondary); }
	else if (f == "straw") m.Cone(h + Vec3{0, 0, 14}, 52, 26, 9, 0xe0c070);
	else if (f == "skull" || f == "plague") { m.Ball(h + Vec3{20, 0, 0}, {13, 18, 19}, 0xf0ead8); Eyes(m, h + Vec3{31, 0, 3}, 8, 8, kDark); if (f == "plague") m.Tube(h + Vec3{26, 0, -4}, h + Vec3{60, 0, -18}, 10, 0, 5, 0xf0ead8); }
	else if (f == "eyepatch") { m.Box(h + Vec3{26, 10, 4}, {8, 13, 13}, kDark); m.Box(h + Vec3{0, 0, 10}, {58, 58, 4}, kDark); }
	else if (f == "helmet") { m.Ball(h + Vec3{-3, 0, 10}, {34, 34, 28}, k.accent); m.Cone(h + Vec3{0, 0, 8}, 38, 5, 8, Shade(k.accent, .8f), 38); }
	else if (f == "antenna") { m.Tube(h + Vec3{0, 0, 24}, h + Vec3{0, 0, 58}, 3, 2, 4, kSteel); m.Ball(h + Vec3{0, 0, 62}, {7, 7, 7}, k.accent); }
	else if (f == "ring") { Mesh r; r.Ring(44, 58, 0, 4, 2 * kPi, 14, k.accent); m.Append(r, h, 0, 1, .35f); }
}
void AccessoriesOn(Mesh& m, const HeroLook& k)
{
	const Vec3 top{0, 0, 170}, back{-24, 0, 90};
	const uint32_t c = k.hatColor, b = k.backColor, j = k.jewelColor;
	const std::string& hat = k.hatModel;
	if (hat == "cap") { m.Ball(top + Vec3{0, 0, -4}, {28, 28, 14}, c); m.Box(top + Vec3{30, 0, -6}, {24, 34, 5}, c); }
	else if (hat == "band") m.Cone(top + Vec3{0, 0, -20}, 31, 8, 8, c, 31);
	else if (hat == "straw") { m.Cone(top + Vec3{0, 0, -6}, 50, 5, 9, c, 48); m.Cone(top, 27, 18, 7, c, 20); }
	else if (hat == "miner") { m.Ball(top + Vec3{0, 0, -6}, {32, 32, 20}, c); m.Tube(top + Vec3{26, 0, 4}, top + Vec3{38, 0, 4}, 9, 10, 7, kWhite); }
	else if (hat == "fox") { m.Box(top + Vec3{24, 0, -24}, {10, 42, 28}, c, .7f); m.Tube(top + Vec3{26, 0, -30}, top + Vec3{46, 0, -34}, 9, 2, 4, kWhite); for (const float s : {-1.f, 1.f}) m.Cone(top + Vec3{18, s * 17, -8}, 9, 24, 4, c); }
	else if (hat == "tophat") { m.Cone(top + Vec3{0, 0, -4}, 40, 5, 9, c, 40); m.Cone(top, 25, 42, 8, c, 28); m.Cone(top + Vec3{0, 0, 2}, 26.5f, 8, 8, 0xb03a3a, 26.8f); }
	else if (hat == "elf") { m.Cone(top + Vec3{0, 0, -8}, 31, 26, 7, c, 18); m.Tube(top + Vec3{0, 0, 16}, top + Vec3{-34, 0, 34}, 18, 3, 6, c); m.Ball(top + Vec3{-36, 0, 34}, {8, 8, 8}, kWhite); }
	else if (hat == "horned") { m.Ball(top + Vec3{0, 0, -8}, {32, 32, 22}, c); HornsOn(m, top + Vec3{0, 0, -2}, 28, 36, 0xf0e8d0); }
	else if (hat == "crystalcrown") { for (int i = 0; i < 7; ++i) { const Vec2 d = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / 7) * 25; m.Cone(top + Vec3{d.x, d.y, -6}, 8, i % 2 ? 26.f : 40.f, 4, c); } }
	else if (hat == "darkhalo") { Mesh r; r.Ring(28, 38, 0, 5, 2 * kPi, 10, c); m.Append(r, top + Vec3{-6, 0, 28}, 0, 1, .3f); for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / 5) * 36; m.Cone(top + Vec3{d.x - 6, d.y, 30}, 5, 16, 4, c); } }

	const std::string& bm = k.backModel;
	if (bm == "cape") { for (const float s : {-1.f, 1.f}) { m.Leaf({-22, 0, 116}, {-22, s * 27, 114}, {-46, s * 36, 30}, b); m.Leaf({-22, 0, 116}, {-46, s * 36, 30}, {-52, 0, 26}, Shade(b, .85f)); } }
	else if (bm == "backpack") { m.Box(back + Vec3{-14, 0, 0}, {28, 42, 50}, b, .85f); m.Tube(back + Vec3{-14, -26, 28}, back + Vec3{-14, 26, 28}, 9, 9, 6, 0xd8c8a0); }
	else if (bm == "quiver") { m.Tube(back + Vec3{-10, 16, -26}, back + Vec3{-10, -14, 30}, 10, 12, 6, b); for (int i = 0; i < 3; ++i) m.Tube(back + Vec3{-14.f + 5.f * static_cast<float>(i), -14, 30}, back + Vec3{-14.f + 5.f * static_cast<float>(i), -24, 50}, 2, 4, 4, kWhite); }
	else if (bm == "shield") { m.Tube(back + Vec3{-4, 0, 0}, back + Vec3{-14, 0, 0}, 38, 34, 8, b); m.Ball(back + Vec3{-14, 0, 0}, {8, 11, 11}, kGold); }
	else if (bm == "shell") { m.Ball(back + Vec3{-6, 0, 0}, {24, 36, 42}, b, 0, 1, true); }
	else if (bm == "jetpack") { for (const float s : {-1.f, 1.f}) { m.Cone(back + Vec3{-14, s * 16, -24}, 13, 48, 7, b, 12); m.Cone(back + Vec3{-14, s * 16, 24}, 12, 14, 7, 0xd04a3a); m.Cone(back + Vec3{-14, s * 16, -46}, 0, 22, 5, 0xffa02a, 10); } }
	else if (bm == "butterfly") Wings(m, back, 84, 60, b, 2);
	else if (bm == "demonwings") Wings(m, back, 104, 66, b, 3);
	else if (bm == "angelwings") Wings(m, back, 112, 74, b, 6);

	const std::string& jm = k.jewelModel;
	const Vec3 chest{24, 0, 98}, side{-6, -62, 150};
	if (jm == "ring") { Mesh r; r.Ring(6, 9, 0, 5, 2 * kPi, 7, j); m.Append(r, {12, 42, 66}); }
	else if (jm == "necklace") { for (int i = -2; i <= 2; ++i) m.Cone({23.f - 2.f * std::fabs(static_cast<float>(i)), static_cast<float>(i) * 9, 94}, 0, 14, 4, j, 5); }
	else if (jm == "leaf") m.Leaf(chest, chest + Vec3{3, 12, 14}, chest + Vec3{3, -4, 18}, j);
	else if (jm == "watch") m.Tube(chest + Vec3{-2, 12, -16}, chest + Vec3{4, 12, -16}, 9, 9, 8, j);
	else if (jm == "amulet") m.Ball(chest, {7, 9, 12}, j);
	else if (jm == "orbpet") m.Ball(side, {15, 15, 15}, j);
	else if (jm == "clover") { for (int i = 0; i < 4; ++i) { const float a = kPi / 2 * static_cast<float>(i) + kPi / 4; m.Ball(chest + Vec3{0, std::cos(a) * 7, std::sin(a) * 7}, {4, 6, 6}, j); } }
	else if (jm == "eye") { m.Ball(side, {16, 16, 16}, kWhite); m.Ball(side + Vec3{10, 0, 0}, {8, 9, 11}, j); }
	else if (jm == "fairy") { m.Ball(side, {8, 8, 11}, j); Wings(m, side + Vec3{-4, 0, -6}, 22, 18, kWhite, 2); }
	else if (jm == "starpet") { for (int i = 0; i < 5; ++i) { const float a = 2 * kPi * static_cast<float>(i) / 5; m.Tube(side, side + Vec3{0, std::sin(a) * 20, std::cos(a) * 20}, 8, 0, 4, j); } }
}
}

Mesh HeroBody(const HeroLook& k)
{
	Mesh m;
	m.Box({0, 0, 88}, {38, 54, 56}, k.primary, .86f);
	m.Box({0, 0, 62}, {41, 57, 10}, k.accent);
	m.Box({18, 0, 92}, {8, 22, 38}, k.secondary);
	for (const float s : {-1.f, 1.f})
	{
		m.Ball({0, s * 30, 108}, {15, 14, 13}, k.secondary);
		m.Tube({0, s * 34, 106}, {12, s * 41, 74}, 9, 8, 6, k.primary);
		m.Ball({14, s * 42, 68}, {9, 9, 9}, k.skin);
	}
	m.Ball({0, 0, 142}, {27, 27, 27}, k.skin, 0, 1, true);
	Eyes(m, {26, 0, 143}, 10, 6, kDark);
	HeadGear(m, k);
	if (k.hatModel.empty()) FeatureOn(m, k); // le couvre-chef acheté remplace l'ornement du skin
	AccessoriesOn(m, k);
	// Chaque évolution ajoute une pièce visible à la silhouette.
	if (k.evolution >= 1) for (const float s : {-1.f, 1.f}) m.Box({0, s * 36, 116}, {32, 22, 10}, k.accent, .7f);
	if (k.evolution >= 2 && k.backModel.empty() && k.feature != "wings") for (const float s : {-1.f, 1.f}) m.Leaf({-21, 0, 116}, {-21, s * 28, 114}, {-48, s * 24, 34}, k.accent);
	if (k.evolution >= 3) for (const float s : {-1.f, 1.f}) for (int i = 0; i < 2; ++i) m.Tube({static_cast<float>(i) * 14 - 7, s * 42, 118}, {static_cast<float>(i) * 18 - 9, s * 58, 140}, 6, 0, 4, kGold);
	if (k.evolution >= 4) for (int i = 0; i < 8; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 4 * static_cast<float>(i)); m.Tube({-28, d.x * 46, 120 + d.y * 46}, {-30, d.x * 66, 120 + d.y * 66}, 6, 0, 4, 0xffe27a); }
	return m;
}
Mesh HeroLeg(uint32_t color, uint32_t boot)
{
	Mesh m;
	m.Tube({0, 0, 0}, {0, 0, -42}, 11, 9, 6, color);
	m.Box({5, 0, -52}, {28, 18, 18}, boot, .8f);
	return m;
}

Mesh Creature(const std::string& body, uint32_t c1, uint32_t c2, bool boss)
{
	Mesh m;
	const uint32_t d1 = Shade(c1, .8f);
	float top = 100;
	if (body == "slime") { m.Ball({0, 0, 36}, {48, 48, 38}, c1, .06f, 3, true); m.Ball({-6, 0, 30}, {22, 22, 18}, c2); m.Ball({16, 22, 60}, {9, 9, 8}, c2); Eyes(m, {40, 0, 46}, 15, 11, kDark); top = 72; }
	else if (body == "wolf")
	{
		m.Box({-8, 0, 52}, {82, 36, 38}, c1, .85f); m.Box({26, 0, 62}, {30, 42, 44}, d1, .8f);
		m.Box({56, 0, 78}, {36, 32, 30}, c1, .85f); m.Box({80, 0, 70}, {24, 17, 15}, c2);
		for (const float s : {-1.f, 1.f}) { m.Cone({50, s * 11, 92}, 8, 20, 4, c2); m.Tube({28, s * 15, 44}, {30, s * 16, 0}, 8, 6, 5, d1); m.Tube({-38, s * 15, 44}, {-40, s * 16, 0}, 9, 6, 5, d1); }
		m.Tube({-48, 0, 60}, {-84, 0, 80}, 10, 2, 5, c2); Eyes(m, {74, 0, 85}, 9, 6, 0xffe04a); top = 96;
	}
	else if (body == "spider" || body == "scorpion" || body == "crab" || body == "beetle")
	{
		const bool crab = body == "crab", beetle = body == "beetle", scorpion = body == "scorpion";
		m.Ball({-14, 0, 38}, {beetle ? 46.f : 38.f, crab ? 50.f : 36.f, beetle ? 32.f : 26.f}, c1, 0, 1, beetle);
		m.Ball({26, 0, 34}, {20, 20, 17}, d1);
		if (beetle) { m.Box({-14, 0, 66}, {66, 4, 8}, c2); m.Tube({38, 0, 40}, {74, 0, 66}, 9, 0, 5, c2); }
		const int legs = body == "spider" ? 4 : 3;
		for (const float s : {-1.f, 1.f})
			for (int i = 0; i < legs; ++i)
			{
				const float x = 26.f - 20.f * static_cast<float>(i);
				const Vec3 knee{x * 1.3f, s * 58, 54};
				m.Tube({x * .7f, s * 22, 34}, knee, 6, 5, 4, c2); m.Tube(knee, {x * 1.7f, s * 78, 0}, 5, 1, 4, c2);
			}
		if (crab || scorpion) for (const float s : {-1.f, 1.f}) { m.Tube({28, s * 22, 36}, {62, s * 44, 42}, 8, 7, 5, d1); m.Ball({78, s * 40, 44}, {22, 14, 14}, c1); m.Tube({88, s * 34, 44}, {112, s * 28, 48}, 8, 0, 4, c2); }
		if (scorpion) { m.Tube({-46, 0, 46}, {-80, 0, 86}, 13, 11, 5, c1); m.Tube({-80, 0, 86}, {-52, 0, 126}, 11, 8, 5, d1); m.Tube({-52, 0, 126}, {-14, 0, 118}, 9, 0, 5, c2); }
		Eyes(m, {42, 0, 42}, 8, 7, body == "spider" ? 0xff4a4a : kDark); top = beetle ? 74 : 62;
	}
	else if (body == "bat")
	{
		m.Ball({0, 0, 86}, {26, 24, 25}, c1);
		for (const float s : {-1.f, 1.f}) { m.Cone({4, s * 12, 104}, 8, 20, 4, c1); m.Leaf({6, s * 18, 92}, {-4, s * 62, 116}, {-14, s * 36, 74}, c2); m.Leaf({-4, s * 62, 116}, {-10, s * 90, 78}, {-14, s * 36, 74}, Shade(c2, .8f)); }
		Eyes(m, {24, 0, 90}, 9, 7, 0xffe04a); m.Cone({22, 0, 68}, 0, 9, 4, kWhite, 5); top = 112;
	}
	else if (body == "golem")
	{
		m.Ball({0, 0, 78}, {44, 54, 46}, c1, .1f, 7); m.Ball({16, 0, 124}, {22, 24, 20}, d1, .08f, 9);
		for (const float s : {-1.f, 1.f}) { m.Ball({4, s * 60, 92}, {22, 20, 22}, d1, .1f, 4); m.Tube({6, s * 66, 84}, {18, s * 70, 40}, 15, 17, 6, c1); m.Ball({20, s * 70, 28}, {21, 19, 20}, d1, .12f, 8); m.Tube({0, s * 24, 46}, {2, s * 26, 0}, 18, 20, 6, d1); }
		m.Ball({36, 0, 82}, {13, 17, 17}, c2); Eyes(m, {37, 0, 128}, 9, 7, c2); top = 142;
	}
	else if (body == "humanoid")
	{
		m.Box({0, 0, 80}, {28, 44, 48}, c1, .9f); m.Box({14, 0, 76}, {8, 18, 34}, c2); m.Ball({4, 0, 124}, {22, 22, 23}, c1, 0, 1, true); m.Box({0, 0, 56}, {31, 46, 9}, c2);
		for (const float s : {-1.f, 1.f}) { m.Tube({0, s * 26, 98}, {34, s * 30, 86}, 8, 7, 5, c1); m.Ball({38, s * 30, 86}, {8, 8, 8}, c2); m.Tube({0, s * 11, 54}, {0, s * 12, 0}, 9, 8, 5, d1); }
		Eyes(m, {25, 0, 126}, 8, 7, kDark); top = 144;
	}
	else if (body == "mushroom") { m.Cone({0, 0, 0}, 24, 58, 7, c2, 20); m.Ball({0, 0, 66}, {54, 54, 34}, c1); for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(1.26f * static_cast<float>(i)) * 34; m.Ball({d.x, d.y, 86}, {9, 9, 7}, kWhite); } Eyes(m, {24, 0, 36}, 9, 8, kDark); top = 98; }
	else if (body == "ghost") { m.Ball({0, 0, 92}, {34, 34, 36}, c1, 0, 1, true); m.Cone({0, 0, 34}, 40, 58, 8, c1, 33); for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 3 * static_cast<float>(i)) * 30; m.Cone({d.x, d.y, 12}, 0, 26, 4, c2, 12); } Eyes(m, {31, 0, 96}, 12, 11, kDark); m.Ball({31, 0, 76}, {6, 9, 9}, kDark); top = 126; }
	else if (body == "serpent")
	{
		Vec3 p{-86, 0, 12};
		for (int i = 0; i < 6; ++i) { const float t = static_cast<float>(i + 1) / 6; const Vec3 q{-86 + 116 * t, 26 * std::sin(t * 8.5f), 12 + 62 * t * t}; m.Tube(p, q, 9 + 10 * (t - .16f), 9 + 10 * t, 6, i % 2 ? c1 : c2); p = q; }
		m.Ball({44, p.y, 86}, {30, 22, 18}, c1); Eyes(m, {62, p.y, 94}, 11, 7, 0xffe04a); m.Leaf({68, p.y, 80}, {94, p.y - 6, 76}, {94, p.y + 6, 76}, 0xe03a4a); top = 100;
	}
	else if (body == "plant") { m.Cone({0, 0, 0}, 30, 78, 6, c1, 20); m.Ball({0, 0, 100}, {44, 44, 32}, c2, .14f, 11); for (const float s : {-1.f, 1.f}) { m.Tube({0, s * 20, 62}, {30, s * 58, 78}, 8, 5, 5, c1); m.Ball({34, s * 62, 82}, {17, 17, 15}, c2, .12f, 6); m.Tube({4, s * 14, 10}, {22, s * 40, 0}, 10, 2, 4, c1); } Eyes(m, {24, 0, 54}, 9, 9, 0xffe04a); m.Box({25, 0, 34}, {8, 24, 8}, kDark); top = 126; }
	else if (body == "crystal") { m.Cone({0, 0, 58}, 30, 56, 5, c1); m.Cone({0, 0, 14}, 0, 44, 5, d1, 30); for (int i = 0; i < 4; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 2 * static_cast<float>(i) + .5f) * 42; m.Cone({d.x, d.y, 48}, 9, 28, 4, c2); m.Cone({d.x, d.y, 36}, 0, 12, 4, c2, 9); } Eyes(m, {24, 0, 64}, 8, 8, kDark); top = 112; }
	else if (body == "fish") { m.Ball({0, 0, 60}, {46, 26, 33}, c1, 0, 1, true); m.Leaf({-40, 0, 60}, {-80, 0, 92}, {-74, 0, 32}, c2); m.Leaf({6, 0, 88}, {-26, 0, 116}, {-26, 0, 82}, c2); for (const float s : {-1.f, 1.f}) { m.Leaf({8, s * 24, 56}, {-22, s * 52, 44}, {-16, s * 24, 62}, c2); m.Ball({30, s * 17, 70}, {8, 7, 9}, kWhite); m.Ball({35, s * 20, 70}, {5, 4, 5}, kDark); } for (int i = -1; i <= 1; ++i) m.Cone({41, static_cast<float>(i) * 8, 44}, 4, 11, 4, kWhite); top = 94; }
	else if (body == "eye") { m.Ball({0, 0, 88}, {40, 40, 40}, c1, 0, 1, true); m.Ball({26, 0, 90}, {19, 23, 23}, c2, 0, 1, true); m.Ball({40, 0, 90}, {8, 9, 14}, kDark); for (int i = 0; i < 5; ++i) { const float a = 2 * kPi * static_cast<float>(i) / 5; m.Tube({-22, std::cos(a) * 20, 84 + std::sin(a) * 20}, {-62, std::cos(a) * 40, 78 + std::sin(a) * 40}, 7, 1, 4, d1); } top = 128; }
	else if (body == "robot") { m.Box({0, 0, 74}, {44, 56, 56}, c1, .92f); m.Box({22, 0, 78}, {8, 30, 24}, c2); m.Box({4, 0, 120}, {36, 40, 30}, d1); m.Box({22, 0, 122}, {6, 30, 9}, c2); m.Tube({0, 0, 134}, {0, 0, 154}, 3, 2, 4, kSteel); m.Ball({0, 0, 156}, {6, 6, 6}, c2); for (const float s : {-1.f, 1.f}) { m.Tube({0, s * 34, 94}, {22, s * 42, 58}, 10, 11, 6, d1); m.Box({28, s * 42, 50}, {22, 20, 20}, c2); m.Box({0, s * 16, 24}, {24, 18, 48}, d1); } top = 140; }
	else // dragon
	{
		m.Ball({-6, 0, 68}, {54, 36, 36}, c1, .05f, 2); m.Ball({6, 0, 56}, {42, 28, 28}, c2);
		m.Tube({34, 0, 84}, {62, 0, 126}, 19, 14, 6, c1); m.Box({80, 0, 132}, {46, 30, 26}, c1, .8f); m.Box({106, 0, 126}, {22, 22, 15}, d1);
		HornsOn(m, {64, 0, 142}, 10, 28, c2); Wings(m, {-8, 0, 92}, 128, 74, c2, 3);
		m.Tube({-52, 0, 62}, {-98, 0, 40}, 18, 10, 6, c1); m.Tube({-98, 0, 40}, {-138, 0, 58}, 10, 1, 6, c1);
		for (const float s : {-1.f, 1.f}) { m.Tube({26, s * 22, 48}, {30, s * 28, 0}, 11, 9, 5, d1); m.Tube({-34, s * 24, 50}, {-34, s * 30, 0}, 14, 10, 5, d1); }
		for (int i = 0; i < 4; ++i) m.Cone({24.f - 26.f * static_cast<float>(i), 0, 96}, 8, 18, 4, c2);
		Eyes(m, {96, 0, 140}, 12, 7, 0xffe04a); top = 146;
	}
	if (boss) CrownOn(m, {body == "wolf" ? 54.f : (body == "dragon" ? 76.f : (body == "serpent" ? 40.f : 4.f)), body == "serpent" ? 21.f : 0.f, top}, 18, kGold);
	return m;
}

Mesh Prop(const std::string& k)
{
	Mesh m;
	if (k == "pine" || k == "snowpine") { m.Cone({0, 0, 0}, 16, 60, 5, kWood, 12); for (int i = 0; i < 3; ++i) { const float f = static_cast<float>(i); m.Cone({0, 0, 45 + 62 * f}, 82 - 18 * f, 92, 7, k == "pine" ? Shade(0x3a8a4a, 1 + .12f * f) : (i == 2 ? 0xffffff : Shade(0x7ab0b8, 1 + .12f * f))); } }
	else if (k == "oak") { m.Cone({0, 0, 0}, 20, 90, 6, kWood, 13); m.Ball({0, 0, 140}, {80, 76, 64}, 0x5fae45, .15f, 3); m.Ball({38, 28, 176}, {44, 44, 38}, 0x74c455, .15f, 8); }
	else if (k == "bush") { m.Ball({0, 0, 24}, {50, 44, 34}, 0x4f9e42, .15f, 2); m.Ball({34, 20, 18}, {30, 30, 24}, 0x66b850, .15f, 5); m.Ball({10, -20, 48}, {6, 6, 6}, 0xe04a5a); m.Ball({30, 10, 40}, {6, 6, 6}, 0xe04a5a); }
	else if (k == "rock") { m.Ball({0, 0, 30}, {72, 60, 48}, 0x8d9299, .2f, 4); m.Ball({52, 36, 12}, {32, 28, 24}, 0xa3a8ae, .2f, 9); }
	else if (k == "stump") { m.Cone({0, 0, 0}, 40, 38, 7, kWood, 32); m.Cone({0, 0, 38}, 28, 2, 7, 0xd8b080, 28); }
	else if (k == "cactus") { m.Cone({0, 0, 0}, 24, 150, 7, 0x4f9a55, 20); m.Ball({0, 0, 150}, {20, 20, 16}, 0x4f9a55); for (const float s : {-1.f, 1.f}) { const float z = 80 + 14 * s; m.Tube({0, s * 16, z}, {0, s * 52, z}, 12, 12, 6, 0x5fae62); m.Tube({0, s * 52, z - 8}, {0, s * 52, z + 48}, 12, 10, 6, 0x5fae62); } m.Ball({0, 0, 170}, {10, 10, 8}, 0xf06a9a); }
	else if (k == "sandstone") { m.Box({0, 0, 34}, {150, 110, 68}, 0xc98f52, .8f); m.Box({10, 6, 88}, {100, 80, 42}, 0xdca866, .8f); }
	else if (k == "obelisk") { m.Box({0, 0, 12}, {96, 96, 24}, 0x8f7f9a); m.Box({0, 0, 120}, {56, 56, 192}, 0xb0a0b8, .7f); m.Cone({0, 0, 216}, 28, 32, 4, kGold); }
	else if (k == "bones") { for (int i = 0; i < 4; ++i) for (const float s : {-1.f, 1.f}) { const float x = -45.f + 28.f * static_cast<float>(i); m.Tube({x, s * 8, 6}, {x, s * 40, 42}, 6, 5, 4, 0xece4cc); m.Tube({x, s * 40, 42}, {x, s * 22, 80}, 5, 1, 4, 0xece4cc); } m.Tube({-60, 0, 6}, {56, 0, 6}, 7, 7, 5, 0xded4b8); m.Ball({78, 0, 20}, {26, 20, 20}, 0xece4cc); }
	else if (k == "icecrystal" || k == "crystal") { const uint32_t c = k == "crystal" ? 0xb070f0 : 0x9adcf8; const float h[5] = {150, 96, 84, 70, 60}; for (int i = 0; i < 5; ++i) { const Vec2 d = i ? Vec2::FromAngle(1.57f * static_cast<float>(i)) : Vec2{}; m.Tube({d.x * 22, d.y * 22, 0}, {d.x * 60, d.y * 60, h[i]}, 26.f - 2.f * static_cast<float>(i), 0, 5, i % 2 ? Shade(c, .82f) : c); } }
	else if (k == "snowman") { m.Ball({0, 0, 36}, {46, 46, 42}, kWhite); m.Ball({0, 0, 94}, {34, 34, 32}, 0xf4f8fc); m.Ball({0, 0, 138}, {25, 25, 24}, kWhite); m.Tube({22, 0, 138}, {50, 0, 136}, 5, 0, 4, 0xff8a2a); Eyes(m, {21, 0, 148}, 9, 6, kDark); m.Cone({0, 0, 156}, 30, 4, 8, kDark, 30); m.Cone({0, 0, 160}, 19, 28, 8, kDark, 19); }
	else if (k == "deadtree") { const uint32_t c = 0x5e4a42; m.Tube({0, 0, 0}, {8, 4, 100}, 20, 12, 6, c); m.Tube({8, 4, 95}, {52, 30, 172}, 10, 1, 5, c); m.Tube({8, 4, 90}, {-42, -26, 158}, 10, 1, 5, c); m.Tube({4, 2, 60}, {-10, 52, 104}, 8, 1, 5, c); }
	else if (k == "reed") { for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(1.05f * static_cast<float>(i)) * (10.f + 5.f * static_cast<float>(i)); const float h = 64.f + 9.f * static_cast<float>(i); m.Tube({d.x, d.y, 0}, {d.x * 1.3f, d.y * 1.3f, h}, 3, 2, 4, 0x7a9a4a); m.Tube({d.x * 1.3f, d.y * 1.3f, h}, {d.x * 1.32f, d.y * 1.32f, h + 24}, 6, 5, 5, 0x7a4a2a); } }
	else if (k == "giantmushroom") { m.Tube({0, 0, 0}, {10, 0, 100}, 22, 15, 7, 0xe8dcc8); m.Ball({10, 0, 106}, {82, 82, 40}, 0x8a4ab0); for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(1.26f * static_cast<float>(i)) * 48; m.Ball({10 + d.x, d.y, 132}, {11, 11, 7}, 0x9affc8); } }
	else if (k == "lavarock") { m.Ball({0, 0, 34}, {80, 70, 58}, 0x2f2628, .2f, 6); m.Ball({16, 8, 64}, {38, 34, 30}, 0xff6a1a, .1f, 7); m.Ball({30, 24, 74}, {28, 26, 24}, 0x2f2628, .2f, 3); }
	else if (k == "vent") { m.Cone({0, 0, 0}, 86, 84, 8, 0x3f3234, 36); m.Cone({0, 0, 82}, 29, 6, 8, 0xff7a1a, 26); }
	else if (k == "obsidian") { for (int i = 0; i < 4; ++i) { const Vec2 d = Vec2::FromAngle(1.7f * static_cast<float>(i)); m.Tube({d.x * 16, d.y * 16, 0}, {d.x * 42, d.y * 42, 126.f - 20.f * static_cast<float>(i)}, 24, 0, 4, i % 2 ? 0x1f1a28 : 0x382f4a); } }
	else if (k == "tombstone") { m.Box({0, 0, 38}, {20, 60, 76}, 0x9a9aa6); m.Tube({-10, 0, 76}, {10, 0, 76}, 30, 30, 8, 0x9a9aa6); m.Box({11, 0, 66}, {4, 8, 40}, 0x5a5a66); m.Box({11, 0, 72}, {4, 26, 8}, 0x5a5a66); m.Box({28, 0, 4}, {70, 62, 8}, 0x5f4e40); }
	else if (k == "pillar") { m.Box({0, 0, 10}, {90, 90, 20}, 0xb8b4c0); m.Cone({0, 0, 20}, 32, 130, 8, 0xd0ccd8, 28); m.Ball({0, 0, 150}, {32, 32, 14}, 0xb8b4c0, .25f, 5); }
	else if (k == "lantern") { m.Cone({0, 0, 0}, 12, 8, 6, kDark, 10); m.Cone({0, 0, 0}, 5, 130, 5, kDark, 4); m.Box({0, 0, 146}, {28, 28, 32}, 0xffd870); m.Cone({0, 0, 162}, 24, 16, 4, kDark); }
	else if (k == "coral") { for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(1.26f * static_cast<float>(i)); const uint32_t c = i % 2 ? 0xff7a8a : 0xff9a6a; const Vec3 mid{d.x * 38, d.y * 38, 66}; m.Tube({0, 0, 0}, mid, 15, 11, 5, c); m.Tube(mid, {d.x * 34, d.y * 34, 120.f - 8.f * static_cast<float>(i)}, 11, 7, 5, c); m.Tube(mid, {d.x * 78, d.y * 78, 98}, 9, 5, 5, c); } }
	else if (k == "seaweed") { for (int i = 0; i < 4; ++i) { const Vec2 d = Vec2::FromAngle(1.6f * static_cast<float>(i)) * 22; Vec3 p{d.x, d.y, 0}; for (int j = 1; j < 5; ++j) { const Vec3 q{d.x + (j % 2 ? 13.f : -9.f), d.y, 38.f * static_cast<float>(j)}; m.Tube(p, q, 9.f - 1.6f * static_cast<float>(j - 1), 9.f - 1.6f * static_cast<float>(j), 4, i % 2 ? 0x3ab07a : 0x2a9068); p = q; } } }
	else if (k == "shell") { m.Ball({0, 0, 22}, {60, 54, 26}, 0xf0b8a8); m.Tube({-46, 0, 30}, {30, 0, 70}, 46, 6, 8, 0xf8d8c8); m.Ball({42, 0, 28}, {15, 15, 15}, 0xf4f4ff); }
	else if (k == "gear") { Mesh g; g.Ring(22, 58, 0, 22, 2 * kPi, 10, 0xb8863a); for (int i = 0; i < 8; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 4 * static_cast<float>(i)) * 64; g.Box({d.x, d.y, 11}, {22, 22, 22}, 0xa0722e); } m.Append(g, {0, 0, 60}, 0, 1, 1.35f); }
	else if (k == "pipe") { m.Cone({0, 0, 0}, 26, 90, 8, 0x8a5a42, 26); m.Cone({0, 0, 80}, 33, 14, 8, 0xa06a4a, 33); m.Tube({0, 0, 40}, {0, 90, 40}, 19, 19, 8, 0x8a5a42); m.Tube({0, 90, 40}, {0, 104, 40}, 25, 25, 8, 0xa06a4a); }
	else if (k == "crate") { m.Box({0, 0, 42}, {84, 84, 84}, 0xa87a48); for (const float z : {6.f, 78.f}) m.Box({0, 0, z}, {90, 90, 12}, 0x7a5530); m.Box({6, 10, 112}, {54, 54, 54}, 0x8a949e); }
	else if (k == "chimney") { m.Box({0, 0, 80}, {96, 96, 160}, 0x9a5646, .8f); m.Box({0, 0, 166}, {92, 92, 16}, 0x6a3a30); m.Ball({6, 0, 206}, {30, 28, 24}, 0xc8c8cc, .15f, 3); m.Ball({26, 12, 250}, {40, 36, 30}, 0xdcdce0, .15f, 4); }
	else if (k == "stalagmite") { m.Cone({0, 0, 0}, 48, 150, 6, 0x7a6890); m.Cone({44, 18, 0}, 28, 80, 5, 0x8d7aa6); m.Cone({-30, 34, 0}, 24, 58, 5, 0x6a587e); }
	else if (k == "asteroid") { m.Ball({0, 0, 80}, {80, 66, 58}, 0x7a7090, .25f, 12); m.Ball({96, 40, 130}, {22, 20, 18}, 0x958ab0, .25f, 13); m.Ball({-70, -60, 40}, {18, 18, 16}, 0x958ab0, .25f, 14); }
	else if (k == "portal") { Mesh g; g.Ring(62, 86, 0, 22, 2 * kPi, 12, 0x5a4a8a); g.Ring(0, 62, 8, 6, 2 * kPi, 12, 0x9a5aff); m.Append(g, {0, 0, 96}, 0, 1, kPi / 2); m.Box({0, 0, 8}, {70, 130, 16}, 0x3f3560); }
	else m.Box({0, 0, 30}, {60, 60, 60}, 0xff00ff);
	return m;
}

/** Arme tenue en main : manche à l'origine, pointe vers +X. */
Mesh Held(const std::string& k, uint32_t c, int evolution)
{
	Mesh m;
	const uint32_t trim = evolution >= 3 ? kGold : 0x5a4a3a;
	const auto staff = [&]() { m.Tube({-46, 0, 0}, {62, 0, 0}, 4, 4, 5, trim); };
	if (k == "sword") { m.Tube({-12, 0, 0}, {10, 0, 0}, 4, 4, 5, trim); m.Box({12, 0, 0}, {7, 32, 9}, kGold); m.Box({56, 0, 0}, {82, 13, 4}, c); m.Leaf({97, -6, 0}, {97, 6, 0}, {114, 0, 0}, c); }
	else if (k == "bow") { for (const float s : {-1.f, 1.f}) { m.Tube({12, 0, 0}, {4, s * 34, 0}, 5, 4, 5, trim); m.Tube({4, s * 34, 0}, {-14, s * 56, 0}, 4, 2, 5, c); m.Tube({-14, s * 56, 0}, {-14, 0, 0}, 1, 1, 3, kWhite); } }
	else if (k == "hammer") { m.Tube({-20, 0, 0}, {60, 0, 0}, 5, 5, 6, trim); m.Box({66, 0, 0}, {32, 62, 34}, 0x9aa2ac); for (const float s : {-1.f, 1.f}) m.Box({66, s * 34, 0}, {24, 8, 26}, c); }
	else if (k == "fireorb") { m.Ball({28, 0, 6}, {17, 17, 17}, c); for (int i = 0; i < 4; ++i) m.Cone({20.f + 6.f * static_cast<float>(i), i % 2 ? 7.f : -7.f, 14}, 7, 22, 4, 0xffc04a); }
	else if (k == "icestaff") { staff(); for (int i = 0; i < 3; ++i) m.Tube({62, 0, 0}, {i == 1 ? 104.f : 84.f, static_cast<float>(i - 1) * 24, 0}, 10, 0, 4, c); }
	else if (k == "skullstaff") { staff(); m.Ball({72, 0, 0}, {17, 15, 16}, 0xf0ead8); Eyes(m, {80, 0, 12}, 6, 7, c); }
	else if (k == "starstaff") { staff(); for (int i = 0; i < 5; ++i) { const Vec2 d = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / 5) * 26; m.Tube({76, 0, 0}, {76 + d.x, d.y, 0}, 9, 0, 4, c); } }
	else if (k == "fan") { for (int i = -2; i <= 2; ++i) { const float a = .3f * static_cast<float>(i); m.Leaf({0, 0, 0}, {std::cos(a - .15f) * 58, std::sin(a - .15f) * 58, 0}, {std::cos(a + .15f) * 58, std::sin(a + .15f) * 58, 0}, i % 2 ? c : kWhite); } }
	else if (k == "wrench") { m.Tube({-16, 0, 0}, {44, 0, 0}, 6, 6, 6, c); for (const float s : {-1.f, 1.f}) m.Box({56, s * 11, 0}, {28, 9, 12}, kSteel); m.Box({44, 0, 0}, {12, 32, 12}, kSteel); }
	else return Shot(k, c, evolution);
	return m;
}

Mesh Shot(const std::string& k, uint32_t c, int evolution)
{
	Mesh m;
	const float grow = 1.f + .08f * static_cast<float>(evolution);
	const auto star = [&](int points, float r) { m.Cone({0, 0, -4}, r * .4f, 8, points, c, r * .4f); for (int i = 0; i < points; ++i) { const Vec2 d = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / static_cast<float>(points)) * r; m.Tube({0, 0, 0}, {d.x, d.y, 0}, r * .3f, 0, 4, c); } };
	if (k == "dagger") { m.Tube({-26, 0, 0}, {-8, 0, 0}, 4, 4, 5, kWood); m.Box({-6, 0, 0}, {5, 18, 6}, kGold); m.Tube({-4, 0, 0}, {34, 0, 0}, 8, 0, 4, c); }
	else if (k == "crossbow" || k == "bow") { m.Tube({-44, 0, 0}, {28, 0, 0}, 3, 3, 4, kWood); m.Tube({28, 0, 0}, {50, 0, 0}, 9, 0, 4, c); for (const float s : {-1.f, 1.f}) m.Leaf({-44, 0, 0}, {-58, s * 12, 0}, {-28, 0, 0}, c); }
	else if (k == "pistol" || k == "wrench") m.Tube({-14, 0, 0}, {16, 0, 0}, 8, 4, 5, c);
	else if (k == "axe") { m.Tube({-34, 0, 0}, {36, 0, 0}, 4, 4, 5, kWood); for (const float s : {-1.f, 1.f}) { m.Leaf({20, 0, 0}, {40, s * 34, 0}, {4, s * 34, 0}, c); m.Box({22, s * 12, 0}, {18, 22, 5}, c); } }
	else if (k == "shuriken") star(4, 36);
	else if (k == "mace") { m.Ball({0, 0, 0}, {27, 27, 27}, c); for (int i = 0; i < 6; ++i) { const Vec2 d = Vec2::FromAngle(kPi / 3 * static_cast<float>(i)) * 42; m.Tube({0, 0, 0}, {d.x, d.y, 0}, 13, 0, 4, c); } m.Cone({0, 0, 20}, 10, 20, 4, c); }
	else if (k == "rock") m.Ball({0, 0, 0}, {42, 38, 34}, c, .22f, 5);
	else if (k == "fan") { for (int i = 0; i < 3; ++i) m.Leaf({26.f - 22.f * static_cast<float>(i), -40, 0}, {40.f - 22.f * static_cast<float>(i), 0, 0}, {-8.f - 12.f * static_cast<float>(i), 40, 0}, i % 2 ? kWhite : c); }
	else if (k == "bomb") { m.Ball({0, 0, 0}, {28, 28, 28}, c); m.Tube({0, 0, 24}, {8, 0, 44}, 5, 3, 4, kWood); m.Ball({9, 0, 48}, {7, 7, 8}, 0xffb02a); }
	else if (k == "meteor") { m.Ball({0, 0, 0}, {46, 46, 46}, 0x5a3a32, .2f, 8); m.Cone({0, 0, 10}, 40, 110, 6, c); }
	else if (k == "trap") { Mesh r; r.Ring(26, 36, 0, 8, 2 * kPi, 9, c); m.Append(r, {}); for (int i = 0; i < 9; ++i) { const Vec2 d = Vec2::FromAngle(.7f * static_cast<float>(i)) * 31; m.Cone({d.x, d.y, 6}, 6, 20, 4, kSteel); } }
	else if (k == "rune") { m.Ring(34, 44, 0, 4, 2 * kPi, 10, c); for (int i = 0; i < 3; ++i) { Mesh b; b.Box({0, 0, 2}, {8, 56, 4}, c); m.Append(b, {}, kPi / 3 * static_cast<float>(i)); } }
	else if (k == "spirit" || k == "skullstaff") { m = Creature(k == "spirit" ? "ghost" : "humanoid", k == "spirit" ? c : 0xe8e4d0, k == "spirit" ? kWhite : c, false); }
	else { m.Ball({0, 0, 0}, {26, 26, 26}, c, .06f, 2); m.Tube({-10, 0, 0}, {-62, 0, 0}, 19, 0, 5, Shade(c, 1.25f)); }
	Mesh scaled;
	scaled.Append(m, {}, 0, k == "spirit" || k == "skullstaff" ? .6f * grow : grow);
	return scaled;
}

const std::vector<std::string>& CreatureBodies()
{
	static const std::vector<std::string> bodies = {"slime", "wolf", "spider", "scorpion", "crab", "beetle", "bat", "golem", "humanoid", "mushroom", "ghost", "serpent", "plant", "crystal", "fish", "eye", "robot", "dragon"};
	return bodies;
}

Mesh Merchant()
{
	Mesh m;
	HeroLook k;
	k.primary = 0x7a4a2a; k.secondary = 0xd8b070; k.accent = 0x3a2a20; k.skin = 0xe0ac7e; k.feature = "beard"; k.backModel = "backpack"; k.backColor = 0x9a6a3a; k.hatModel = "cap"; k.hatColor = 0xb03a3a;
	m.Append(HeroBody(k), {});
	for (const float s : {-1.f, 1.f}) m.Append(HeroLeg(0x4a3a30, kDark), {0, s * 14, 60});
	m.Cone({70, 60, 0}, 20, 30, 7, 0x4a4a52, 14); m.Box({70, 60, 40}, {64, 28, 20}, 0x5f6570); m.Tube({100, 60, 42}, {128, 60, 42}, 9, 0, 5, 0x5f6570);
	for (const float s : {-1.f, 1.f}) m.Tube({-70, s * 90, 0}, {-70, s * 90, 200}, 5, 5, 5, kWood);
	for (int i = 0; i < 6; ++i) { const float y = -90 + 30 * static_cast<float>(i); const uint32_t c = i % 2 ? 0xf0e8d8 : 0xc83a3a; m.Leaf({-80, y, 206}, {-80, y + 30, 206}, {30, y, 180}, c); m.Leaf({-80, y + 30, 206}, {30, y + 30, 180}, {30, y, 180}, c); }
	return m;
}
}
}
