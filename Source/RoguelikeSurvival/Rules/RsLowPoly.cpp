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

void Mesh::Block(Vec3 o, Vec3 s, float bevel, uint32_t color, float top)
{
	const Vec3 h = s * .5f;
	const float b = std::min(bevel, .95f * std::min({h.x, h.y, h.z}));
	// Trois points par coin : un sur chaque face adjacente.
	const auto point = [&](int sx, int sy, int sz, int axis)
	{
		Vec3 v{static_cast<float>(sx) * (h.x - (axis == 0 ? 0 : b)), static_cast<float>(sy) * (h.y - (axis == 1 ? 0 : b)), static_cast<float>(sz) * (h.z - (axis == 2 ? 0 : b))};
		const float t = 1 + (top - 1) * (v.z + h.z) / (2 * h.z);
		return o + Vec3{v.x * t, v.y * t, v.z};
	};
	const auto quad = [&](Vec3 a, Vec3 c, Vec3 d, Vec3 e) { Face(a, c, d, o, color); Face(a, d, e, o, color); };
	for (const int i : {-1, 1})
	{
		quad(point(i, -1, -1, 0), point(i, 1, -1, 0), point(i, 1, 1, 0), point(i, -1, 1, 0));
		quad(point(-1, i, -1, 1), point(1, i, -1, 1), point(1, i, 1, 1), point(-1, i, 1, 1));
		quad(point(-1, -1, i, 2), point(1, -1, i, 2), point(1, 1, i, 2), point(-1, 1, i, 2));
		for (const int j : {-1, 1})
		{
			quad(point(i, j, -1, 0), point(i, j, 1, 0), point(i, j, 1, 1), point(i, j, -1, 1));
			quad(point(i, -1, j, 0), point(i, 1, j, 0), point(i, 1, j, 2), point(i, -1, j, 2));
			quad(point(-1, i, j, 1), point(1, i, j, 1), point(1, i, j, 2), point(-1, i, j, 2));
			for (const int k : {-1, 1}) Face(point(i, j, k, 0), point(i, j, k, 1), point(i, j, k, 2), o, color);
		}
	}
}
void Mesh::Lathe(Vec3 base, const std::vector<Vec2>& p, int sides, uint32_t color, float flat)
{
	const auto at = [&](Vec2 q, int i) { const Vec2 d = Vec2::FromAngle(2 * kPi * (static_cast<float>(i) + .5f) / static_cast<float>(sides)) * q.x; return base + Vec3{d.x * flat, d.y, q.y}; };
	for (size_t k = 0; k + 1 < p.size(); ++k)
	{
		// Un point de référence sur l'axe, décalé selon la pente : valable aussi pour les couronnes presque plates.
		const Vec2 a = p[k], b = p[k + 1];
		const float slope = (a.x - b.x), rise = b.y - a.y, mid = (a.x + b.x) / 2;
		const Vec2 n = Vec2{rise, slope}.Norm() * std::max(1.f, mid * .5f);
		for (int i = 0; i < sides; ++i)
		{
			const Vec3 v0 = at(a, i), v1 = at(a, i + 1), v2 = at(b, i + 1), v3 = at(b, i);
			const Vec2 d = Vec2::FromAngle(2 * kPi * static_cast<float>(i + 1) / static_cast<float>(sides));
			const Vec3 inside = (v0 + v1 + v2 + v3) * .25f - Vec3{d.x * n.x * flat, d.y * n.x, n.y};
			Face(v0, v1, v2, inside, color);
			Face(v0, v2, v3, inside, color);
		}
	}
	for (int i = 0; i < sides; ++i)
	{
		if (p.front().x > 0) Face(base + Vec3{0, 0, p.front().y}, at(p.front(), i), at(p.front(), i + 1), base + Vec3{0, 0, p.front().y + 1}, color);
		if (p.back().x > 0) Face(base + Vec3{0, 0, p.back().y}, at(p.back(), i), at(p.back(), i + 1), base + Vec3{0, 0, p.back().y - 1}, color);
	}
}
void Mesh::Path(const std::vector<Vec3>& p, float r1, float r2, int sides, uint32_t color)
{
	const size_t last = p.size() - 1;
	std::vector<Vec3> u(p.size()), w(p.size());
	Vec3 side = (p[1] - p[0]).Norm().Cross(std::fabs((p[1] - p[0]).Norm().z) > .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}).Norm();
	for (size_t i = 0; i <= last; ++i)
	{
		const Vec3 t = (p[std::min(last, i + 1)] - p[i ? i - 1 : 0]).Norm();
		side = (side - t * side.Dot(t)).Norm(); // transporté le long du tube, donc sans torsion
		u[i] = side; w[i] = t.Cross(side);
	}
	const auto at = [&](size_t i, int k)
	{
		const float a = 2 * kPi * static_cast<float>(k) / static_cast<float>(sides), r = r1 + (r2 - r1) * static_cast<float>(i) / static_cast<float>(last);
		return p[i] + (u[i] * std::cos(a) + w[i] * std::sin(a)) * r;
	};
	for (int k = 0; k < sides; ++k)
	{
		for (size_t i = 0; i < last; ++i)
		{
			const Vec3 mid = (p[i] + p[i + 1]) * .5f;
			Face(at(i, k), at(i, k + 1), at(i + 1, k + 1), mid, color);
			Face(at(i, k), at(i + 1, k + 1), at(i + 1, k), mid, color);
		}
		Face(p[0], at(0, k), at(0, k + 1), p[1], color);
		Face(p[last], at(last, k), at(last, k + 1), p[last - 1], color);
	}
}
void Mesh::Grade(uint32_t color, float low, float high)
{
	float lo = 1e9f, hi = -1e9f;
	const auto middle = [](const Tri& t) { return (t.a.z + t.b.z + t.c.z) / 3; };
	for (const Tri& t : tris) if (t.color == color) { lo = std::min(lo, middle(t)); hi = std::max(hi, middle(t)); }
	if (hi - lo < 1) return;
	for (Tri& t : tris)
		if (t.color == color)
		{
			const float h = (middle(t) - lo) / (hi - lo);
			if (h < .34f) t.color = Shade(color, low);
			else if (h > .7f) t.color = Shade(color, high);
		}
}
Mesh Mesh::Fitted(float size, bool grounded) const
{
	Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	for (const Tri& t : tris) for (const Vec3& v : {t.a, t.b, t.c}) { lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}; hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)}; }
	const Vec3 d = hi - lo;
	const float scale = size / std::max({d.x, d.y, d.z, 1.f});
	Mesh out;
	out.Append(*this, Vec3{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, grounded ? lo.z : (lo.z + hi.z) / 2} * -scale, 0, scale);
	return out;
}

namespace models
{
namespace
{
constexpr uint32_t kWood = 0x8a5a32, kGold = 0xf0c040, kDark = 0x26262e, kWhite = 0xffffff;
void Eyes(Mesh& m, Vec3 at, float gap, float size, uint32_t color)
{
	for (const float s : {-1.f, 1.f}) m.Box(at + Vec3{0, s * gap, 0}, {size * .6f, size, size * 1.3f}, color);
}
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
}
}
