#include "RsScene.h"

namespace rs
{
namespace
{
enum : uint64_t { kGroupHero = 1, kGroupEnemy, kGroupShot, kGroupOrbit, kGroupZone, kGroupStrike, kGroupTrap, kGroupAlly, kGroupPickup, kGroupFx, kGroupMerchant, kGroupStrikeFill, kGroupMeteor };
uint64_t Id(uint64_t group, uint64_t n) { return (group << 40) | n; }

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
	const std::string key = "creature:" + m.body + ":" + std::to_string(m.color1) + ":" + std::to_string(m.color2) + (m.IsBoss() ? ":b" : "");
	return Get(key, [&] { return models::Creature(m.body, m.color1, m.color2, m.IsBoss()); });
}
const Mesh* SceneBuilder::ShotMesh(const std::string& model, uint32_t color, int evolution)
{
	return Get("shot:" + model + ":" + std::to_string(color) + ":" + std::to_string(evolution), [&] { return models::Shot(model, color, evolution); });
}

void SceneBuilder::HeroParts(const Content& content, const Profile& profile, const rs::Hero& hero, const HeroState& s, std::vector<SceneItem>& out)
{
	const auto it = profile.heroes.find(hero.id);
	if (it == profile.heroes.end()) return;
	const HeroProgress& p = it->second;
	const Skin* skin = hero.FindSkin(p.skin);
	if (!skin) skin = &hero.skins.front();
	const int evolution = p.Evolution();
	std::string key = "hero:" + skin->id + ":" + std::to_string(evolution);
	for (const auto& e : p.equipment) key += ":" + e.second;
	const Mesh* body = Get(key, [&]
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
	const Mesh* leg = Get("leg:" + skin->id, [&] { return models::HeroLeg(skin->colors[1], Shade(skin->colors[1], .55f)); });
	const Mesh* weapon = Get("held:" + hero.id + std::to_string(evolution), [&] { return models::Held(hero.weapon.model, weaponColor, evolution); });

	const float yaw = s.dir.Angle(), step = std::sin(s.walk), bob = std::fabs(step) * 5;
	const float lean = s.dash > 0 ? -.45f : 0.f;
	SceneItem i;
	i.flash = s.flash > 0;
	i.yaw = yaw;
	i.id = Id(kGroupHero, 0); i.mesh = body; i.pos = {s.pos.x, s.pos.y, bob}; i.pitch = lean;
	out.push_back(i);
	for (int k = 0; k < 2; ++k)
	{
		const float side = k ? 1.f : -1.f;
		i.id = Id(kGroupHero, static_cast<uint64_t>(1 + k)); i.mesh = leg; i.pitch = step * side * .7f;
		i.pos = Rotate({0, side * 14, 60 + bob}, yaw, 0) + Vec3{s.pos.x, s.pos.y, 0};
		out.push_back(i);
	}
	const float swing = s.swing > 0 ? s.swing / .25f : 0.f;
	i.id = Id(kGroupHero, 3); i.mesh = weapon;
	i.pos = Rotate({18, 44, 70 + bob}, yaw, 0) + Vec3{s.pos.x, s.pos.y, 0};
	i.pitch = .9f - 1.3f * std::sin(swing * kPi); i.yaw = yaw - 1.2f * std::sin(swing * kPi);
	out.push_back(i);
}

void SceneBuilder::Hero(const Content& content, const Profile& profile, const rs::Hero& hero, Vec2 pos, float yaw, float time, std::vector<SceneItem>& out)
{
	HeroState s;
	s.pos = pos;
	s.dir = Vec2::FromAngle(yaw);
	s.swing = std::fmod(time, 2.5f) < .25f ? .25f - std::fmod(time, 2.5f) : 0.f;
	HeroParts(content, profile, hero, s, out);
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
	HeroParts(b.content, b.profile, b.heroDef, b.hero, out);

	SceneItem i;
	for (const Enemy& e : b.enemies)
	{
		const Monster& m = *e.def;
		const bool flies = m.body == "bat" || m.body == "ghost" || m.body == "eye";
		const float t = e.age + static_cast<float>(e.id) * .7f, grow = std::min(1.f, .3f + e.age * 3.f);
		const float warn = e.windup > 0 ? 1.f + .12f * std::sin(e.age * 40) : 1.f;
		const float squash = 1.f + (m.body == "slime" ? .14f * std::sin(t * 8) : 0.f);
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
		i.mesh = hole ? Get("hole:" + std::to_string(c), [&] { Mesh m; m.Ring(0, .55f, .01f, .02f, 2 * kPi, 16, 0x0a0612); for (int k = 0; k < 5; ++k) { Mesh r; r.Ring(.45f + .11f * static_cast<float>(k), .52f + .11f * static_cast<float>(k), .02f, .03f, 1.8f, 7, c); m.Append(r, {}, 1.4f * static_cast<float>(k)); } return m; })
			: Get("cloud:" + std::to_string(c), [&] { Mesh m; m.Ring(.93f, 1, 0, .02f, 2 * kPi, 24, c); Rng rng(3); for (int k = 0; k < 9; ++k) { const Vec2 d = Vec2::FromAngle(2.4f * static_cast<float>(k)) * (.27f * std::sqrt(static_cast<float>(k))); const float s = rng.Range(.1f, .17f); m.Ball({d.x, d.y, .1f}, {s, s, s * .7f}, k % 2 ? c : Shade(c, .8f), .1f, static_cast<uint32_t>(k)); } return m; });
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
		i.mesh = Get("ring:" + std::to_string(c), [&] { return FlatRing(c, .93f); });
		i.pos = {s.pos.x, s.pos.y, 4}; i.scale = {s.radius, s.radius, 60};
		out.push_back(i);
		if (enemy)
		{
			i.id = Id(kGroupStrikeFill, s.id);
			i.mesh = Get("warn", [] { return FlatRing(0xd8503f, 0); });
			i.pos.z = 2; i.scale = {s.radius * t, s.radius * t, 60};
			out.push_back(i);
			continue;
		}
		const RunWeapon& w = b.weapons[static_cast<size_t>(s.weapon)];
		i.id = Id(kGroupMeteor, s.id);
		if (w.def->model == "hammer") { i.mesh = Get("held:storm" + std::to_string(w.evolution), [&] { return models::Held("hammer", c, w.evolution); }); i.pitch = -kPi / 2; }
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
		i.mesh = a.turret ? Get("turret:" + std::to_string(w.evolution), [&]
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
		const int rarity = p.resource ? p.resource->rarity : 0;
		const uint32_t c = p.resource ? p.resource->color : 0xf0c040;
		i = SceneItem();
		i.id = Id(kGroupPickup, p.id); i.shadow = false;
		i.mesh = Get("pickup:" + std::to_string(rarity) + ":" + std::to_string(c), [&]
		{
			Mesh m;
			const float r = 11.f + 4.f * static_cast<float>(rarity);
			m.Cone({0, 0, 0}, r, r * 1.5f, 5, c); m.Cone({0, 0, -r}, 0, r, 5, Shade(c, .75f), r);
			if (rarity == 2) m.Ring(24, 29, 0, 3, 2 * kPi, 10, 0xffffff);
			return m;
		});
		i.pos = {p.pos.x, p.pos.y, 26 + 6 * std::sin(p.age * 5)}; i.yaw = p.age * 3;
		out.push_back(i);
	}
	for (const Fx& f : b.effects)
	{
		const float t = Clamp(f.age / f.life, 0, 1);
		const std::string c = std::to_string(f.color);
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
			i.mesh = Get("arc:" + c + ":" + std::to_string(steps), [&]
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
		case FxKind::Nova: i.mesh = Get("nova:" + c, [&] { return FlatRing(f.color, .86f); }); i.scale = {f.radius * t, f.radius * t, 400}; i.pos.z = 12; break;
		case FxKind::Beam:
		{
			const Vec2 d = f.b - f.a;
			i.mesh = Get("beam:" + c, [&] { Mesh m; m.Box({.5f, 0, 0}, {1, 1, 1}, f.color); m.Box({.5f, 0, .12f}, {1, .45f, 1}, 0xffffff); return m; });
			const float w = f.radius * 1.5f * (1 - t);
			i.scale = {d.Len(), w, w * .5f}; i.yaw = d.Angle(); i.pos.z = 66;
			break;
		}
		case FxKind::Bolt:
		{
			const Vec2 d = f.b - f.a;
			i.mesh = Get("bolt:" + c, [&] { Mesh m; Vec3 p; for (int k = 1; k <= 6; ++k) { const Vec3 q{static_cast<float>(k) / 6, k == 6 ? 0.f : (k % 2 ? 1.f : -1.f), 0}; m.Leaf(p + Vec3{0, -.35f, 0}, p + Vec3{0, .35f, 0}, q, f.color); m.Leaf(p + Vec3{0, .35f, 0}, q + Vec3{0, .35f, 0}, q + Vec3{0, -.35f, 0}, f.color); p = q; } return m; });
			i.scale = {d.Len(), 18, 1}; i.yaw = d.Angle(); i.pos.z = 72;
			break;
		}
		case FxKind::Blast: { i.mesh = Get("blast:" + c, [&] { Mesh m = Shards(f.color); m.Ring(.88f, 1, 0, .03f, 2 * kPi, 20, f.color); return m; }); const float s = f.radius * (.4f + .6f * t); i.scale = {s, s, f.radius * .7f * (1 - t * .7f)}; i.pos.z = 6; break; }
		case FxKind::Puff: { i.mesh = Get("puff:" + c, [&] { return Shards(f.color); }); const float s = f.radius * (.5f + t); i.scale = {s, s, f.radius * (1.1f - t)}; i.pos.z = 20; break; }
		}
		out.push_back(i);
	}
	if (b.phase == Phase::Merchant)
	{
		i = SceneItem();
		i.id = Id(kGroupMerchant, 0); i.mesh = Get("merchant", [] { return models::Merchant(); });
		i.pos = {b.merchantPos.x, b.merchantPos.y, 0}; i.yaw = kPi;
		out.push_back(i);
	}
}

Mesh SceneBuilder::WorldMesh(const World& w, const std::vector<PlacedProp>& layout)
{
	Mesh m;
	Rng rng(w.seed + 5);
	const float cell = 300, edge = 5100;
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
	const auto ground = [&](Vec3 a, Vec3 b, Vec3 c)
	{
		if ((b - a).Cross(c - a).z < 0) std::swap(b, c);
		m.tris.push_back({a, b, c, w.ground[static_cast<size_t>(rng.Int(3))]});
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
	std::map<std::string, Mesh> props;
	for (const PlacedProp& p : layout)
	{
		if (!props.count(p.kind)) props[p.kind] = models::Prop(p.kind);
		m.Append(props[p.kind], {p.pos.x, p.pos.y, 0}, p.yaw, p.scale);
	}
	return m;
}
}
