#include "RsScene.h"
#include <string_view>

namespace rs
{
namespace
{
enum : uint64_t { kGroupHero = 1, kGroupEnemy, kGroupShot, kGroupOrbit, kGroupZone, kGroupStrike, kGroupTrap, kGroupAlly, kGroupPickup, kGroupFx, kGroupMerchant, kGroupStrikeFill, kGroupMeteor };
uint64_t Id(uint64_t group, uint64_t n) { return (group << 40) | n; }

/** Empreinte FNV-1a 64 bits d'une suite de textes et de nombres : aucune chaîne à fabriquer à chaque image. */
struct Print
{
	uint64_t value = 14695981039346656037ull;
	void Byte(uint64_t b) { value = (value ^ b) * 1099511628211ull; }
	void Add(std::string_view s) { for (const char c : s) Byte(static_cast<unsigned char>(c)); Byte(0x1ff); }
	void Add(uint64_t n) { for (int i = 0; i < 64; i += 8) Byte((n >> i) & 0xff); }
	void Add(uint32_t n) { Add(static_cast<uint64_t>(n)); }
	void Add(int n) { Add(static_cast<uint64_t>(static_cast<uint32_t>(n))); }
};
template <typename... Parts> uint64_t Key(std::string_view kind, const Parts&... parts)
{
	Print p;
	p.Add(kind);
	(p.Add(parts), ...);
	return p.value;
}

float Hop(float time, float speed, float height) { return std::fabs(std::sin(time * speed)) * height; }

Mesh Shards(uint32_t color)
{
	Mesh m;
	Rng rng(7);
	for (int i = 0; i < 9; ++i)
	{
		const Vec2 d = Vec2::FromAngle(.7f * static_cast<float>(i)) * rng.Range(.35f, 1.f);
		const float s = rng.Range(.1f, .24f);
		m.Ball({d.x, d.y, rng.Range(.1f, .9f)}, {s, s, s}, i % 3 ? color : Shade(color, 1.35f));
	}
	return m;
}
Mesh FlatRing(uint32_t color, float inner) { Mesh m; m.Ring(inner, 1, 0, .02f, 2 * kPi, 28, color); return m; }
}

const Mesh* SceneBuilder::CreatureMesh(const Monster& m)
{
	return Get(Key("creature", m.body, m.color1, m.color2, m.IsBoss() ? 1 : 0), [&]
	{
		Mesh mesh = models::Creature(m.body, m.color1, m.color2, m.IsBoss());
		// Cercle d'éclats au sol : un boss se repère de loin.
		for (int i = 0; i < 8 && m.IsBoss(); ++i) { const Vec2 d = Vec2::FromAngle(kPi / 4 * static_cast<float>(i)) * 80; mesh.Path({{d.x, d.y, 0}, {d.x * 1.14f, d.y * 1.14f, i % 2 ? 14.f : 26.f}}, 8, 0, 4, 0xf5c542); }
		return mesh;
	});
}
const Mesh* SceneBuilder::PickupMesh(const Resource* r)
{
	return Get(r ? Key("pickup", r->id) : Key("gold"), [&]
	{
		const int rarity = r ? r->rarity : 0;
		Mesh m = r ? models::Item(r->shape, r->color, r->second).Fitted(48.f + 8 * static_cast<float>(rarity)) : models::Symbol("coin").Fitted(34);
		if (rarity) m.Ring(rarity == 2 ? 36.f : 31.f, rarity == 2 ? 42.f : 35.f, -34, 3, 2 * kPi, 14, rarity == 2 ? 0xffb52a : 0x4a9af0);
		return m;
	});
}
std::vector<const Mesh*> SceneBuilder::Preload(const World& w, const Content& content)
{
	std::vector<const Mesh*> out;
	const auto add = [&](const Monster& m)
	{
		out.push_back(CreatureMesh(m));
		for (const auto& id : m.resources) if (const Resource* r = content.FindResource(id)) out.push_back(PickupMesh(r));
	};
	for (const Monster& m : w.monsters) add(m);
	for (const Monster& m : w.bosses) add(m);
	return out;
}
const Mesh* SceneBuilder::ShotMesh(const std::string& model, uint32_t color, int evolution)
{
	return Get(Key("shot", model, color, evolution), [&] { return models::Shot(model, color, evolution); });
}

void SceneBuilder::HeroParts(const Content& content, const Profile& profile, const rs::Hero& hero, const HeroState& s, float time, std::vector<SceneItem>& out)
{
	const auto it = profile.heroes.find(hero.id);
	if (it == profile.heroes.end()) return;
	const HeroProgress& p = it->second;
	const Skin* skin = hero.FindSkin(p.skin);
	if (!skin) skin = &hero.skins.front();
	const int evolution = p.Evolution();
	Print look;
	look.Add(Key("hero", skin->id, evolution));
	for (const auto& e : p.equipment) look.Add(e.second);
	const Mesh* body = Get(look.value, [&]
	{
		models::HeroLook k;
		k.primary = skin->colors[0]; k.secondary = skin->colors[1]; k.accent = skin->colors[2]; k.skin = skin->colors[3];
		k.head = hero.head; k.feature = skin->feature; k.evolution = evolution;
		for (const auto& e : p.equipment)
		{
			const Accessory* a = content.FindAccessory(e.second);
			if (!a) continue;
			if (a->slot == "tete") { k.hatModel = a->model; k.hatColor = a->color; }
			else if (a->slot == "dos") { k.backModel = a->model; k.backColor = a->color; }
			else { k.jewelModel = a->model; k.jewelColor = a->color; }
		}
		return models::HeroBody(k);
	});
	const uint32_t weaponColor = hero.weapon.evolutions[static_cast<size_t>(evolution)].color;
	models::HeroLook limb;
	limb.primary = skin->colors[0]; limb.secondary = skin->colors[1]; limb.accent = skin->colors[2]; limb.skin = skin->colors[3]; limb.head = hero.head;
	const Mesh* leg = Get(Key("leg", skin->id), [&] { return models::HeroLeg(limb); });
	const Mesh* arm = Get(Key("arm", skin->id), [&] { return models::HeroArm(limb); });
	const Mesh* weapon = Get(Key("held", hero.id, evolution), [&] { return models::Held(hero.weapon.model, weaponColor, evolution); });

	const float yaw = s.dir.Angle(), step = std::sin(s.walk), bob = std::fabs(step) * 5 + 1.5f * std::sin(time * 2.6f) + 1.5f;
	const float lean = s.dash > 0 ? -.45f : -.05f * std::fabs(step);
	const Vec3 feet{s.pos.x, s.pos.y, 0};
	SceneItem i;
	i.flash = s.flash > 0;
	i.yaw = yaw;
	const auto add = [&](uint64_t part, const Mesh* mesh, Vec3 local, float pitch)
	{
		i.id = Id(kGroupHero, part); i.mesh = mesh; i.pitch = pitch; i.pos = Rotate(local, yaw, 0) + feet;
		out.push_back(i);
	};
	add(0, body, {0, 0, bob}, lean);
	for (int k = 0; k < 2; ++k)
	{
		const float side = k ? 1.f : -1.f;
		add(static_cast<uint64_t>(1 + k), leg, {0, side * 12, models::kHip + bob}, step * side * .7f);
	}
	// Bras gauche opposé à la jambe, bras droit tendu vers l'avant pendant l'attaque ; l'arme suit la main.
	const float swing = s.swing > 0 ? std::sin(s.swing / .25f * kPi) : 0.f;
	const float grip = .62f - step * .25f + 1.1f * swing;
	const Vec3 shoulder{2, 27, models::kShoulder + bob};
	add(3, arm, {2, -27, models::kShoulder + bob}, .18f + step * .6f);
	add(4, arm, shoulder, grip);
	i.yaw = yaw + .3f - 1.3f * swing;
	const Vec3 hand = Rotate(shoulder + Vec3{std::sin(grip) * models::kArm, 3, -std::cos(grip) * models::kArm}, yaw, 0);
	i.id = Id(kGroupHero, 5); i.mesh = weapon; i.pitch = 1.25f - 1.2f * swing; i.pos = hand + feet; i.scale = {.82f, .82f, .82f};
	out.push_back(i);
}

void SceneBuilder::Hero(const Content& content, const Profile& profile, const rs::Hero& hero, Vec2 pos, float yaw, float time, std::vector<SceneItem>& out)
{
	HeroState s;
	s.pos = pos;
	s.dir = Vec2::FromAngle(yaw);
	s.swing = std::fmod(time, 2.5f) < .25f ? .25f - std::fmod(time, 2.5f) : 0.f;
	HeroParts(content, profile, hero, s, time, out);
}

void SceneBuilder::Lineup(const World& w, Vec2 center, float time, std::vector<SceneItem>& out)
{
	uint64_t n = 0;
	const auto add = [&](const Monster& m, Vec2 at)
	{
		SceneItem i;
		i.id = Id(kGroupEnemy, n);
		i.mesh = CreatureMesh(m);
		i.pos = {at.x, at.y, Hop(time + static_cast<float>(n), 4, 8)};
		i.yaw = kPi;
		i.scale = {m.size, m.size, m.size};
		out.push_back(i);
		++n;
	};
	for (size_t k = 0; k < w.monsters.size(); ++k) add(w.monsters[k], center + Vec2{-150, (static_cast<float>(k) - 2) * 220});
	for (size_t k = 0; k < w.bosses.size(); ++k) add(w.bosses[k], center + Vec2{250, (static_cast<float>(k) - 1) * 480});
}

void SceneBuilder::Battle(const rs::Battle& b, std::vector<SceneItem>& out)
{
	const float time = b.summary.time;
	HeroParts(b.content, b.profile, b.heroDef, b.hero, time, out);

	SceneItem i;
	i.id = Id(kGroupHero, 6); i.shadow = false;
	i.mesh = Get(Key("herering"), [] { Mesh m; m.Ring(.86f, 1, 0, .02f, 2 * kPi, 28, 0xffe27a); return m; });
	i.pos = {b.hero.pos.x, b.hero.pos.y, 3}; i.scale = {50, 50, 60};
	out.push_back(i);
	for (const Enemy& e : b.enemies)
	{
		const Monster& m = *e.def;
		const bool flies = Flies(m.body);
		const float t = e.age + static_cast<float>(e.id) * .7f, grow = std::min(1.f, .3f + e.age * 3.f);
		const float warn = e.windup > 0 ? 1.f + .12f * std::sin(e.age * 40) : 1.f;
		const float squash = 1.f + (m.body == "slime" || m.body == "toad" || m.body == "jellyfish" ? .12f * std::sin(t * 8) : .03f * std::sin(t * 7));
		i = SceneItem();
		i.id = Id(kGroupEnemy, e.id);
		i.mesh = CreatureMesh(m);
		i.pos = {e.pos.x, e.pos.y, e.stun > 0 ? 0.f : (flies ? 14 + 10 * std::sin(t * 5) : Hop(t, 7, m.IsBoss() ? 6.f : 12.f))};
		i.yaw = e.dir.Angle();
		i.pitch = e.charge > 0 ? -.25f : .06f * std::sin(t * 7);
		i.scale = {m.size * grow * warn, m.size * grow * warn, m.size * grow * squash * warn};
		i.flash = e.flash > 0 && !m.IsBoss(); // touché en continu, un boss resterait blanc
		out.push_back(i);
	}
	for (const Projectile& p : b.projectiles)
	{
		i = SceneItem();
		i.id = Id(kGroupShot, p.id);
		i.shadow = false;
		i.pos = {p.pos.x, p.pos.y, 70};
		i.yaw = p.vel.Angle();
		if (p.weapon < 0)
		{
			i.mesh = ShotMesh("enemy", p.color, 0);
			const float s = p.radius / 24;
			i.scale = {s, s, s};
		}
		else
		{
			const RunWeapon& w = b.weapons[static_cast<size_t>(p.weapon)];
			i.mesh = ShotMesh(w.def->model, p.color, w.evolution);
			const float s = p.radius / std::max(1.f, w.def->base[Param::Radius]) * (p.fragment ? .7f : 1.f);
			i.scale = {s, s, s};
			if (p.boomerang) i.yaw = time * 18;
		}
		out.push_back(i);
	}
	for (size_t k = 0; k < b.weapons.size(); ++k)
	{
		const RunWeapon& w = b.weapons[k];
		if (w.def->pattern != Pattern::Orbit) continue;
		const int n = std::max(1, static_cast<int>(w.p[Param::Count] + 1e-3f) + static_cast<int>(b.stats[Stat::Projectiles] + 1e-3f));
		const float area = 1.f + b.stats[Stat::Area], ring = w.p[Param::Range] * area, s = w.p[Param::Radius] * area / 42;
		for (int j = 0; j < n; ++j)
		{
			const float a = w.spin + 2 * kPi * static_cast<float>(j) / static_cast<float>(n);
			const Vec2 at = b.hero.pos + Vec2::FromAngle(a) * ring;
			i = SceneItem();
			i.id = Id(kGroupOrbit, k * 100 + static_cast<uint64_t>(j));
			i.mesh = ShotMesh(w.def->model, w.Color(), w.evolution);
			i.pos = {at.x, at.y, 62}; i.yaw = a + kPi / 2; i.scale = {s, s, s};
			out.push_back(i);
		}
	}
	for (const Zone& z : b.zones)
	{
		const uint32_t c = b.weapons[static_cast<size_t>(z.weapon)].Color();
		const bool hole = b.weapons[static_cast<size_t>(z.weapon)].p[Param::Pull] > 0;
		const float fade = std::min(1.f, std::min(z.life, z.total - z.life + .1f) * 4);
		i = SceneItem();
		i.id = Id(kGroupZone, z.id); i.shadow = false;
		i.mesh = hole ? Get(Key("hole", c), [&] { Mesh m; m.Ring(0, .55f, .01f, .02f, 2 * kPi, 16, 0x0a0612); for (int k = 0; k < 5; ++k) { Mesh r; r.Ring(.45f + .11f * static_cast<float>(k), .52f + .11f * static_cast<float>(k), .02f, .03f, 1.8f, 7, c); m.Append(r, {}, 1.4f * static_cast<float>(k)); } return m; })
			: Get(Key("cloud", c), [&] { Mesh m; m.Ring(.93f, 1, 0, .02f, 2 * kPi, 24, c); Rng rng(3); for (int k = 0; k < 9; ++k) { const Vec2 d = Vec2::FromAngle(2.4f * static_cast<float>(k)) * (.27f * std::sqrt(static_cast<float>(k))); const float s = rng.Range(.1f, .17f); m.Ball({d.x, d.y, .1f}, {s, s, s * .7f}, k % 2 ? c : Shade(c, .8f), .1f, static_cast<uint32_t>(k)); } return m; });
		i.pos = {z.pos.x, z.pos.y, 3}; i.yaw = time * (hole ? 5.f : .7f);
		i.scale = {z.radius * fade, z.radius * fade, z.radius * fade};
		out.push_back(i);
	}
	for (const Strike& s : b.strikes)
	{
		const bool enemy = s.weapon < 0;
		const uint32_t c = enemy ? 0xff3a3a : b.weapons[static_cast<size_t>(s.weapon)].Color();
		const float t = 1.f - s.delay / std::max(.01f, s.total);
		i = SceneItem();
		i.shadow = false;
		i.id = Id(kGroupStrike, s.id);
		i.mesh = Get(Key("ring", c), [&] { return FlatRing(c, .93f); });
		i.pos = {s.pos.x, s.pos.y, 4}; i.scale = {s.radius, s.radius, 60};
		out.push_back(i);
		if (enemy)
		{
			i.id = Id(kGroupStrikeFill, s.id);
			i.mesh = Get(Key("warn"), [] { return FlatRing(0xd8503f, 0); });
			i.pos.z = 2; i.scale = {s.radius * t, s.radius * t, 60};
			out.push_back(i);
			continue;
		}
		const RunWeapon& w = b.weapons[static_cast<size_t>(s.weapon)];
		i.id = Id(kGroupMeteor, s.id);
		if (w.def->model == "hammer") { i.mesh = Get(Key("storm", w.evolution), [&] { return models::Held("hammer", c, w.evolution); }); i.pitch = -kPi / 2; }
		else i.mesh = ShotMesh(w.def->model, c, w.evolution);
		i.pos = {s.pos.x, s.pos.y, 20 + (1 - t) * 900}; i.scale = {1.2f, 1.2f, 1.2f};
		if (w.def->model == "bomb") { const Vec2 at = b.hero.pos + (s.pos - b.hero.pos) * t; i.pos = {at.x, at.y, 40 + 240 * std::sin(t * kPi)}; }
		out.push_back(i);
	}
	for (const Trap& t : b.traps)
	{
		const RunWeapon& w = b.weapons[static_cast<size_t>(t.weapon)];
		i = SceneItem();
		i.id = Id(kGroupTrap, t.id); i.mesh = ShotMesh(w.def->model, w.Color(), w.evolution); i.pos = {t.pos.x, t.pos.y, 3}; i.shadow = false;
		out.push_back(i);
	}
	for (const Ally& a : b.allies)
	{
		const RunWeapon& w = b.weapons[static_cast<size_t>(a.weapon)];
		i = SceneItem();
		i.id = Id(kGroupAlly, a.id);
		i.pos = {a.pos.x, a.pos.y, a.turret ? 0 : Hop(time + static_cast<float>(a.id), 9, 10)};
		i.yaw = a.dir.Angle();
		i.mesh = a.turret ? Get(Key("turret", w.evolution), [&]
			{
				Mesh m;
				const uint32_t c = w.Color();
				for (int k = 0; k < 3; ++k) { const Vec2 d = Vec2::FromAngle(2.09f * static_cast<float>(k)) * 32; m.Tube({0, 0, 38}, {d.x, d.y, 0}, 6, 5, 4, 0x4a4f58); }
				m.Box({0, 0, 52}, {42, 36, 30}, c, .8f);
				for (const float s : {-1.f, 1.f}) m.Tube({16, s * 8, 54}, {58, s * 8, 54}, 6, 5, 6, 0x9aa2ac);
				m.Ball({-4, 0, 72}, {9, 9, 8}, w.evolution >= 3 ? 0xff4a2a : 0x4affa0);
				return m;
			}) : ShotMesh(w.def->model, w.Color(), w.evolution);
		out.push_back(i);
	}
	for (const Pickup& p : b.pickups)
	{
		i = SceneItem();
		i.id = Id(kGroupPickup, p.id); i.shadow = false;
		// Au sol, une ressource a la même forme que son icône ; un halo indique les plus rares.
		i.mesh = PickupMesh(p.resource);
		i.pos = {p.pos.x, p.pos.y, 44 + 6 * std::sin(p.age * 5)}; i.yaw = p.age * 2.4f;
		out.push_back(i);
	}
	for (const Fx& f : b.effects)
	{
		const float t = Clamp(f.age / f.life, 0, 1);
		i = SceneItem();
		i.id = Id(kGroupFx, f.id); i.shadow = false;
		i.pos = {f.a.x, f.a.y, 45};
		i.yaw = f.angle;
		i.scale = {f.radius, f.radius, f.radius};
		switch (f.kind)
		{
		case FxKind::Arc:
		{
			const int steps = std::max(2, static_cast<int>(f.arc / .26f));
			i.mesh = Get(Key("arc", f.color, steps), [&]
			{
				Mesh m; // croissant : plus épais au centre
				const float arc = .26f * static_cast<float>(steps);
				for (int k = 0; k < steps; ++k)
				{
					const float a = -arc / 2 + .26f * static_cast<float>(k), a2 = a + .26f;
					const auto inner = [&](float x) { return 1.f - .3f * std::cos(x / arc * kPi) - .02f; };
					const Vec3 o{std::cos(a), std::sin(a), 0}, q{std::cos(a2), std::sin(a2), 0};
					m.Leaf(o, q, o * inner(a), f.color); m.Leaf(q, q * inner(a2), o * inner(a), Shade(f.color, .85f));
				}
				return m;
			});
			const float s = f.radius * (.75f + .25f * t);
			i.scale = {s, s, 1};
			i.yaw = f.angle + (t - .5f) * .7f;
			break;
		}
		case FxKind::Nova: i.mesh = Get(Key("nova", f.color), [&] { return FlatRing(f.color, .86f); }); i.scale = {f.radius * t, f.radius * t, 400}; i.pos.z = 12; break;
		case FxKind::Beam:
		{
			const Vec2 d = f.b - f.a;
			i.mesh = Get(Key("beam", f.color), [&] { Mesh m; m.Box({.5f, 0, 0}, {1, 1, 1}, f.color); m.Box({.5f, 0, .12f}, {1, .45f, 1}, 0xffffff); return m; });
			const float w = f.radius * 1.5f * (1 - t);
			i.scale = {d.Len(), w, w * .5f}; i.yaw = d.Angle(); i.pos.z = 66;
			break;
		}
		case FxKind::Bolt:
		{
			const Vec2 d = f.b - f.a;
			i.mesh = Get(Key("bolt", f.color), [&] { Mesh m; Vec3 p; for (int k = 1; k <= 6; ++k) { const Vec3 q{static_cast<float>(k) / 6, k == 6 ? 0.f : (k % 2 ? 1.f : -1.f), 0}; m.Leaf(p + Vec3{0, -.35f, 0}, p + Vec3{0, .35f, 0}, q, f.color); m.Leaf(p + Vec3{0, .35f, 0}, q + Vec3{0, .35f, 0}, q + Vec3{0, -.35f, 0}, f.color); p = q; } return m; });
			i.scale = {d.Len(), 18, 1}; i.yaw = d.Angle(); i.pos.z = 72;
			break;
		}
		case FxKind::Blast: { i.mesh = Get(Key("blast", f.color), [&] { Mesh m = Shards(f.color); m.Ring(.88f, 1, 0, .03f, 2 * kPi, 20, f.color); return m; }); const float s = f.radius * (.4f + .6f * t); i.scale = {s, s, f.radius * .7f * (1 - t * .7f)}; i.pos.z = 6; break; }
		case FxKind::Puff: { i.mesh = Get(Key("puff", f.color), [&] { return Shards(f.color); }); const float s = f.radius * (.5f + t); i.scale = {s, s, f.radius * (1.1f - t)}; i.pos.z = 20; break; }
		}
		out.push_back(i);
	}
	if (b.phase == Phase::Merchant)
	{
		i = SceneItem();
		i.id = Id(kGroupMerchant, 0); i.mesh = Get(Key("merchant"), [] { return models::Merchant(); });
		i.pos = {b.merchantPos.x, b.merchantPos.y, 0}; i.yaw = kPi;
		out.push_back(i);
	}
}

void SceneBuilder::Cursor(const std::string& kind, Vec2 pos, float scale, std::vector<SceneItem>& out)
{
	SceneItem i;
	i.id = Id(kGroupHero, 8); i.shadow = false;
	i.mesh = kind.empty() ? Get(Key("cursor:erase"), [] { return FlatRing(0xff5a5a, .9f); }) : Get(Key("cursor:place"), [] { return FlatRing(0x7affa0, .9f); });
	i.pos = {pos.x, pos.y, 8};
	i.scale = {kind.empty() ? 200.f : 90 * scale, kind.empty() ? 200.f : 90 * scale, 60};
	out.push_back(i);
	if (kind.empty()) return;
	i.id = Id(kGroupHero, 9);
	i.mesh = Get(Key("prop", kind), [&] { return models::Prop(kind); });
	i.pos.z = 14; i.scale = {scale, scale, scale};
	out.push_back(i);
}

Mesh SceneBuilder::WorldMesh(const World& w, const std::vector<PlacedProp>& layout)
{
	Mesh m;
	Rng rng(w.seed + 5);
	const float cell = 220, edge = 5060;
	const int n = static_cast<int>(edge * 2 / cell);
	std::vector<Vec3> v(static_cast<size_t>((n + 1) * (n + 1)));
	const auto at = [&](int x, int y) -> Vec3& { return v[static_cast<size_t>(y * (n + 1) + x)]; };
	for (int y = 0; y <= n; ++y)
		for (int x = 0; x <= n; ++x)
		{
			const Vec2 p{-edge + cell * (static_cast<float>(x) + rng.Range(-.3f, .3f)), -edge + cell * (static_cast<float>(y) + rng.Range(-.3f, .3f))};
			const float out = std::max(0.f, p.Len() - kArenaRadius - 180);
			at(x, y) = {p.x, p.y, std::min(520.f, out * .32f) * rng.Range(.45f, 1.15f)}; // plat dans l'arène, collines autour
		}
	const float drift = static_cast<float>(w.seed % 97);
	const auto ground = [&](Vec3 a, Vec3 b, Vec3 c)
	{
		if ((b - a).Cross(c - a).z < 0) std::swap(b, c);
		// Grandes nappes de couleur plutôt qu'un damier au hasard : le sol reste calme sous l'action.
		const Vec3 p = (a + b + c) * (1.f / 3);
		const float tone = std::sin(p.x * .0021f + drift) + std::sin(p.y * .0026f - drift) + std::sin((p.x + p.y) * .0013f) + rng.Range(-.45f, .45f);
		m.tris.push_back({a, b, c, tone > .75f ? w.ground[2] : (tone < -.75f ? w.ground[1] : w.ground[0])});
	};
	for (int y = 0; y < n; ++y)
		for (int x = 0; x < n; ++x)
		{
			if (rng.Int(2)) { ground(at(x, y), at(x + 1, y), at(x + 1, y + 1)); ground(at(x, y), at(x + 1, y + 1), at(x, y + 1)); }
			else { ground(at(x, y), at(x + 1, y), at(x, y + 1)); ground(at(x + 1, y), at(x + 1, y + 1), at(x, y + 1)); }
		}
	// Rochers en bordure : la limite de l'arène reste lisible.
	const uint32_t cliff = Shade(w.ground[1], .72f);
	for (int i = 0; i < 60; ++i)
	{
		const Vec2 p = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / 60) * (kArenaRadius + 130);
		const float r = rng.Range(90, 170);
		m.Ball({p.x, p.y, r * .3f}, {r, r, r * rng.Range(.7f, 1.3f)}, i % 3 ? cliff : Shade(cliff, 1.15f), .2f, static_cast<uint32_t>(i));
	}
	// Montagnes à l'horizon, fondues dans la brume du monde.
	const auto blend = [](uint32_t a, uint32_t b, float t) { uint32_t o = 0; for (const int k : {16, 8, 0}) o |= static_cast<uint32_t>(static_cast<float>((a >> k) & 255u) * (1 - t) + static_cast<float>((b >> k) & 255u) * t) << k; return o; };
	for (int i = 0; i < 34; ++i)
	{
		const Vec2 p = Vec2::FromAngle(2 * kPi * static_cast<float>(i) / 34 + rng.Range(-.06f, .06f)) * rng.Range(4300, 4900);
		const float r = rng.Range(420, 760), h = rng.Range(620, 1350);
		m.Lathe({p.x, p.y, 40}, {{r, 0}, {r * .62f, h * .45f}, {r * .22f, h * .82f}, {0, h}}, 6, blend(w.ground[static_cast<size_t>(i % 2)], w.fog, i % 2 ? .5f : .38f));
	}
	// Dalles autour du point de départ, puis herbes, cailloux et fleurs semés dans l'arène.
	const uint32_t slab = blend(Shade(w.ground[1], .85f), 0xb0a8b8, .35f), bright = blend(w.ground[2], 0xffffff, .3f), deep = Shade(w.ground[0], .82f);
	for (int ring = 0; ring < 2; ++ring)
		for (int i = 0, n2 = ring ? 16 : 9; i < n2; ++i)
		{
			Mesh stone;
			stone.Ring(ring ? 190.f : 112.f, ring ? 232.f : 172.f, -4, 8, 2 * kPi / static_cast<float>(n2) * .86f, 2, i % 3 ? slab : Shade(slab, 1.1f));
			m.Append(stone, {}, 2 * kPi * static_cast<float>(i) / static_cast<float>(n2));
		}
	for (int i = 0; i < 420; ++i)
	{
		const Vec2 p = Vec2::FromAngle(rng.Range(0, 2 * kPi)) * (kArenaRadius * std::sqrt(rng.Range(.015f, 1)));
		const float a = rng.Range(0, 6), s = rng.Range(1.1f, 2.1f);
		if (i % 7 == 0) m.Ball({p.x, p.y, 4}, {16 * s, 13 * s, 10 * s}, slab, .2f, static_cast<uint32_t>(i));
		else if (i % 7 == 1) { m.Tube({p.x, p.y, 0}, {p.x, p.y, 15 * s}, 1.5f, 1.5f, 3, deep); m.Ball({p.x, p.y, 18 * s}, {7 * s, 7 * s, 5 * s}, i % 2 ? w.light : bright); }
		else for (int k = 0; k < 3; ++k) { const Vec2 d = Vec2::FromAngle(a + 2.1f * static_cast<float>(k)), e{-d.y, d.x}; m.Leaf({p.x + e.x * 5, p.y + e.y * 5, 0}, {p.x - e.x * 5, p.y - e.y * 5, 0}, {p.x + d.x * 15 * s, p.y + d.y * 15 * s, 25 * s}, k ? deep : bright); }
	}
	std::map<std::string, Mesh> props;
	for (const PlacedProp& p : layout)
	{
		if (!props.count(p.kind)) props[p.kind] = models::Prop(p.kind);
		m.Append(props[p.kind], {p.pos.x, p.pos.y, 0}, p.yaw, p.scale);
	}
	return m;
}
}
