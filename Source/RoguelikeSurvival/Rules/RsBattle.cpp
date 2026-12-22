#include "RsBattle.h"

namespace rs
{
namespace
{
constexpr size_t kMaxAlive = 90;
constexpr size_t kMaxProjectiles = 260;
constexpr size_t kMaxPickups = 120;
constexpr float kHeroRadius = 38.f;
constexpr float kDegToRad = kPi / 180.f;

float WaveHealth(int wave)
{
	const float w = static_cast<float>(wave - 1);
	return (1.f + .14f * w + .02f * w * w) * std::pow(1.05f, std::max(0.f, w - 19.f));
}
float WaveDamage(int wave)
{
	const float w = static_cast<float>(wave - 1);
	return (1.f + .09f * w) * std::pow(1.03f, std::max(0.f, w - 19.f));
}

/** Décalage angulaire du tir i parmi n, réparti sur un éventail (ou un cercle complet). */
float Fan(int i, int n, float arcDegrees, float minimumStep)
{
	if (n < 2) return 0;
	const float arc = std::max(arcDegrees, minimumStep * static_cast<float>(n - 1)) * kDegToRad;
	if (arc >= 300.f * kDegToRad) return 2 * kPi * static_cast<float>(i) / static_cast<float>(n);
	return -arc / 2 + arc * static_cast<float>(i) / static_cast<float>(n - 1);
}
template <typename T, typename F>
void Remove(std::vector<T>& list, F dead) { list.erase(std::remove_if(list.begin(), list.end(), dead), list.end()); }
}

Battle::Battle(const Content& c, Profile& p, const Hero& h, const World& w, uint64_t seed)
	: content(c), profile(p), heroDef(h), world(w), layout(w.Layout()), rng(seed)
{
	for (const PlacedProp& o : layout) if (const float r = PropRadius(o.kind); r > 0) obstacles.push_back({o.pos, r * o.scale});
	for (size_t i = 0; i < world.bosses.size(); ++i) bossOrder.push_back(i);
	for (size_t i = bossOrder.size(); i > 1; --i) std::swap(bossOrder[i - 1], bossOrder[static_cast<size_t>(rng.Int(static_cast<int>(i)))]);
	AddWeapon(heroDef.weapon);
	RefreshStats();
	hero.hp = hero.maxHp;
	hero.revives = static_cast<int>(stats[Stat::Revive]);
	profile.Count("runs");
	OfferChoices();
}

std::vector<BattleEvent> Battle::TakeEvents()
{
	std::vector<BattleEvent> out;
	out.swap(events);
	return out;
}

void Battle::RefreshStats()
{
	const float ratio = hero.maxHp > 0 ? hero.hp / hero.maxHp : 1.f;
	stats = profile.HeroStats(content, heroDef);
	for (const Boon* b : boons) stats.Add(b->stats);
	hero.maxHp = std::max(1.f, heroDef.hp * (1.f + stats[Stat::MaxHp]));
	hero.hp = hero.maxHp * ratio;
	for (RunWeapon& w : weapons)
	{
		w.p = profile.WeaponParams(*w.def, heroDef);
		w.evolution = std::min(static_cast<int>(w.def->evolutions.size()) - 1, profile.WeaponEvolution(*w.def, heroDef));
	}
}

void Battle::AddWeapon(const Weapon& w)
{
	RunWeapon r;
	r.def = &w;
	r.unique = weapons.empty();
	r.sound = SoundOf(w);
	r.timer = .4f;
	weapons.push_back(r);
}

std::vector<SoundCue> Battle::TakeSounds()
{
	std::vector<SoundCue> out;
	for (size_t i = 0; i < noise.size(); ++i) if (noise[i] > 0) out.push_back({static_cast<Sfx>(i), noise[i]});
	noise.fill(0);
	return out;
}

void Battle::OfferChoices()
{
	phase = Phase::Choosing;
	choices.clear();
	std::vector<Choice> pool;
	const auto draw = [&](size_t n)
	{
		for (; n > 0 && !pool.empty(); --n)
		{
			const size_t i = static_cast<size_t>(rng.Int(static_cast<int>(pool.size())));
			choices.push_back(pool[i]);
			pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(i));
		}
	};
	const bool freeSlot = weapons.size() < kCommonSlots + 1;
	if (freeSlot)
	{
		for (const Weapon& w : content.weapons)
		{
			bool owned = false;
			for (const RunWeapon& r : weapons) owned = owned || r.def == &w;
			if (!owned) pool.push_back({&w, nullptr});
		}
		draw(wave == 0 ? 3 : 2);
		pool.clear();
	}
	if (wave > 0)
	{
		for (const Boon& b : content.boons) pool.push_back({nullptr, &b});
		draw(freeSlot ? 1 : 3);
	}
}

void Battle::Choose(int index)
{
	if (phase != Phase::Choosing) return;
	if (index >= static_cast<int>(choices.size())) return;
	if (index < 0) hero.hp = std::min(hero.maxHp, hero.hp + hero.maxHp * .25f);
	else
	{
		const Choice c = choices[static_cast<size_t>(index)];
		if (c.weapon) AddWeapon(*c.weapon);
		if (c.boon) { boons.push_back(c.boon); if (c.boon->stats[Stat::Revive] > 0) ++hero.revives; }
		RefreshStats();
	}
	choices.clear();
	if (IsBossWave())
	{
		phase = Phase::Merchant;
		merchantPos = hero.pos.Len() < 400 ? Vec2{0, 700} : Vec2{};
		PushOut(merchantPos, 60);
	}
	else StartWave();
}

void Battle::LeaveMerchant() { if (phase == Phase::Merchant) StartWave(); }

void Battle::StartWave()
{
	++wave;
	phase = Phase::Fighting;
	hitThisWave = false;
	waveTime = 0;
	if (!world.custom)
	{
		profile.CountMax("world_wave:" + world.id, wave);
		profile.CountMax("hero_wave:" + heroDef.id, wave);
	}
	toSpawn = std::min(130, 10 + 3 * wave);
	if (IsBossWave() && !bossOrder.empty())
	{
		toSpawn = toSpawn * 2 / 3;
		const int number = wave / kBossEvery - 1;
		const int bosses = wave >= 30 ? 2 : 1;
		for (int i = 0; i < bosses; ++i)
		{
			const Monster& m = world.bosses[bossOrder[static_cast<size_t>(number + i) % bossOrder.size()]];
			Spawn(m, SpawnPoint(), false);
			Emit(EventKind::BossSpawn, m.name);
		}
	}
	spawnEvery = std::max(.12f, 16.f / static_cast<float>(toSpawn));
	spawnTimer = .5f;
	Emit(EventKind::WaveStart, {}, wave);
}

void Battle::FinishWave()
{
	summary.wave = wave;
	for (const Pickup& p : pickups) Collect(p);
	pickups.clear();
	projectiles.clear();
	strikes.clear();
	repeats.clear();
	if (!world.custom && !hitThisWave) profile.Count("no_hit_waves");
	for (const auto& n : profile.RefreshUnlocks(content)) Emit(EventKind::Unlocked, n);
	hero.hp = std::min(hero.maxHp, hero.hp + hero.maxHp * .1f);
	Emit(EventKind::WaveCleared, {}, wave);
	OfferChoices();
}

void Battle::Abandon()
{
	if (phase == Phase::Over) return;
	for (const Pickup& p : pickups) Collect(p);
	pickups.clear();
	phase = Phase::Over;
}

Vec2 Battle::SpawnPoint()
{
	Vec2 p;
	for (int i = 0; i < 12; ++i)
	{
		p = hero.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(1000, 1300);
		if (p.Len() < kArenaRadius - 80) return p;
	}
	return p.Norm() * (kArenaRadius - 80);
}

void Battle::Spawn(const Monster& m, Vec2 pos, bool minion)
{
	Enemy e;
	e.id = nextId++;
	e.def = &m;
	e.pos = pos;
	e.minion = minion;
	const int level = std::max(1, wave);
	// Le premier boss arrive vague 5 : ses PV affichés dans les données valent à ce moment-là.
	e.maxHp = e.hp = m.hp * (m.IsBoss() ? WaveHealth(level) / WaveHealth(kBossEvery) : WaveHealth(level));
	e.damage = m.damage * WaveDamage(level);
	e.radius = (m.IsBoss() ? 45.f : 38.f) * m.size;
	e.timer = m.IsBoss() ? 2.f : rng.Range(.8f, 2.2f);
	newEnemies.push_back(e);
}

void Battle::Tick(float dt, const BattleInput& input)
{
	dt = Clamp(dt, 0, .05f);
	TickCosmetics(dt);
	if (phase == Phase::Choosing || phase == Phase::Over) return;
	summary.time += dt;
	TickHero(dt, input);
	TickPickups(dt);
	if (phase == Phase::Merchant) return;

	if (toSpawn > 0 && enemies.size() < kMaxAlive && (spawnTimer -= dt) <= 0)
	{
		spawnTimer = spawnEvery;
		--toSpawn;
		const int kinds = std::min(static_cast<int>(world.monsters.size()), 1 + wave / 2 + (wave > 1));
		Spawn(world.monsters[static_cast<size_t>(rng.Int(std::max(1, kinds)))], SpawnPoint(), false);
	}
	healBudget = std::min(hero.maxHp * .08f, healBudget + hero.maxHp * .08f * dt);
	waveTime += dt;
	TickEnemies(dt);
	TickWeapons(dt);
	TickAllies(dt);
	TickProjectiles(dt);
	TickFields(dt);

	Remove(enemies, [](const Enemy& e) { return e.dead; });
	for (Enemy& e : newEnemies) enemies.push_back(e);
	newEnemies.clear();
	for (Projectile& p : newProjectiles) if (projectiles.size() < kMaxProjectiles) projectiles.push_back(p);
	newProjectiles.clear();

	if ((unlockTimer -= dt) <= 0)
	{
		unlockTimer = 1;
		for (const auto& n : profile.RefreshUnlocks(content)) Emit(EventKind::Unlocked, n);
	}
	if (phase == Phase::Fighting && toSpawn == 0 && enemies.empty()) FinishWave();
}

void Battle::PushOut(Vec2& pos, float radius) const
{
	for (const Obstacle& o : obstacles)
	{
		const Vec2 d = pos - o.pos;
		const float gap = o.radius + radius, l = d.Len();
		if (l >= gap) continue;
		// Légère rotation pour contourner l'obstacle au lieu de rester bloqué en face.
		const Vec2 n = l > 1.f ? d * (1.f / l) : Vec2{1, 0};
		pos = o.pos + (n + Vec2{-n.y, n.x} * .03f).Norm() * gap;
	}
	if (pos.Len() > kArenaRadius - radius) pos = pos.Norm() * (kArenaRadius - radius);
}

void Battle::TickHero(float dt, const BattleInput& input)
{
	Vec2 move = input.move;
	if (move.Len() > 1) move = move.Norm();
	hero.invulnerable = std::max(0.f, hero.invulnerable - dt);
	hero.dashCooldown = std::max(0.f, hero.dashCooldown - dt);
	hero.dash = std::max(0.f, hero.dash - dt);
	if (input.dash && hero.dashCooldown <= 0)
	{
		Noise(Sfx::Dash, .8f);
		hero.dash = .2f;
		hero.dashCooldown = 2.f;
		hero.invulnerable = std::max(hero.invulnerable, .3f);
	}
	if (move.Len() > .1f) { hero.dir = move.Norm(); hero.walk += dt * 11.f; }
	const float speed = heroDef.speed * (1.f + stats[Stat::MoveSpeed]);
	hero.pos += hero.dash > 0 ? hero.dir * (1500.f * dt) : move * (speed * dt);
	PushOut(hero.pos, kHeroRadius);
	hero.hp = std::min(hero.maxHp, hero.hp + (.4f + stats[Stat::Regen]) * dt);
}

void Battle::HurtHero(float amount, Enemy* source)
{
	if (hero.invulnerable > 0 || phase != Phase::Fighting) return;
	if (rng.Unit() < std::min(.6f, stats[Stat::Dodge])) { hero.invulnerable = .25f; return; }
	const float taken = std::max(1.f, amount * 30.f / (30.f + std::max(0.f, stats[Stat::Armor])));
	hero.hp -= taken;
	hero.invulnerable = .45f;
	hero.flash = .15f;
	hitThisWave = true;
	texts.push_back({hero.pos, static_cast<int>(std::ceil(taken)), false, true, 0});
	Emit(EventKind::HeroHit);
	if (source && stats[Stat::Thorns] > 0) Hurt(*source, stats[Stat::Thorns] * (1.f + stats[Stat::Damage]), -1, false, false);
	if (hero.hp > 0) return;
	if (hero.revives > 0)
	{
		--hero.revives;
		hero.hp = hero.maxHp * .5f;
		hero.invulnerable = 2.5f;
		AddFx(FxKind::Nova, hero.pos, hero.pos, 500, 0, 0, .5f, 0xfff0a0);
		for (Enemy& e : enemies) if (!e.def->IsBoss()) e.push += (e.pos - hero.pos).Norm() * 900.f;
		Emit(EventKind::Revived);
		return;
	}
	hero.hp = 0;
	summary.wave = std::max(summary.wave, wave);
	Abandon();
	for (const auto& n : profile.RefreshUnlocks(content)) Emit(EventKind::Unlocked, n);
	Emit(EventKind::Died, {}, wave);
}

void Battle::Heal(float amount)
{
	amount = std::min(amount, healBudget); // plafonné, sinon le vol de vie rend immortel
	healBudget -= amount;
	hero.hp = std::min(hero.maxHp, hero.hp + amount);
}

void Battle::TickEnemies(float dt)
{
	// Vague qui s'éternise : les retardataires accélèrent et ne sont plus arrêtés par le décor.
	const float late = Clamp((waveTime - 40.f) / 40.f, 0, 3);
	const float pace = 1.f + std::min(.45f, .012f * static_cast<float>(wave)) + late * .6f;
	for (size_t i = 0; i < enemies.size() && phase == Phase::Fighting; ++i)
	{
		Enemy& e = enemies[i];
		if (e.dead) continue;
		e.age += dt;
		e.flash = std::max(0.f, e.flash - dt);
		e.touch = std::max(0.f, e.touch - dt);
		e.stunGuard = std::max(0.f, e.stunGuard - dt);
		for (float& t : e.orbitCooldown) t = std::max(0.f, t - dt);
		if (e.burnTime > 0) { e.burnTime -= dt; Hurt(e, e.burn * dt, e.dotWeapon, false, true); }
		if (!e.dead && e.poisonTime > 0) { e.poisonTime -= dt; Hurt(e, e.poison * dt, e.dotWeapon, false, true); }
		if (e.dead) continue;
		if (e.slowTime > 0) e.slowTime -= dt; else e.slow = 0;
		e.pos += e.push * dt;
		e.push = e.push * std::max(0.f, 1.f - 7.f * dt);

		// Semé trop loin : il réapparaît en bordure de l'écran.
		if (!e.def->IsBoss() && (hero.pos - e.pos).Len() > 1900) { e.pos = SpawnPoint(); e.age = 0; }
		const Vec2 delta = hero.pos - e.pos;
		const float distance = delta.Len();
		const Vec2 to = delta.Norm();
		if (e.stun > 0) e.stun -= dt;
		else
		{
			float speed = e.def->speed * pace * (1.f - Clamp(e.slow, 0, .8f));
			Vec2 move = to;
			switch (e.def->behavior)
			{
			case Behavior::Swarm:
				move = (to + Vec2{-to.y, to.x} * (.7f * std::sin(e.age * 4.f + static_cast<float>(e.id)))).Norm();
				break;
			case Behavior::Ranged:
				if (distance < 420 && late < 1) move = to * -1.f;
				else if (distance < 620 && late < 1) move = Vec2{-to.y, to.x} * (e.id % 2 ? .6f : -.6f);
				if (distance < 800 && (e.timer -= dt) <= 0) { e.timer = 2.4f; EnemyShot(e, to.Angle(), 480); }
				break;
			case Behavior::Charger:
				if (e.charge > 0) { e.charge -= dt; move = e.chargeDir; speed *= 3.6f; }
				else if (e.windup > 0)
				{
					speed = 0;
					if ((e.windup -= dt) <= 0) { e.charge = .55f; e.chargeDir = to; }
				}
				else if (distance < 560 && (e.timer -= dt) <= 0) { e.timer = 2.6f; e.windup = .55f; }
				break;
			case Behavior::Exploder:
				if (e.windup > 0)
				{
					speed = 0;
					if ((e.windup -= dt) <= 0)
					{
						Noise(Sfx::Blast, .7f);
						AddFx(FxKind::Blast, e.pos, e.pos, 190, 0, 0, .35f, 0xff7a2a);
						if (distance < 190 + kHeroRadius) HurtHero(e.damage, nullptr);
						if (phase != Phase::Fighting) return;
						Kill(e, -1);
						continue;
					}
				}
				else if (distance < 130) e.windup = .6f;
				break;
			case Behavior::Teleporter:
				if ((e.timer -= dt) <= 0)
				{
					e.timer = rng.Range(2.6f, 3.6f);
					if (distance > 260)
					{
						AddFx(FxKind::Puff, e.pos, e.pos, 60, 0, 0, .3f, e.def->color2);
						e.pos = hero.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * std::min(distance * .6f, 420.f);
						AddFx(FxKind::Puff, e.pos, e.pos, 60, 0, 0, .3f, e.def->color2);
					}
				}
				break;
			case Behavior::Boss:
				if (e.charge > 0) { e.charge -= dt; move = e.chargeDir; speed = 1000; }
				else if (e.windup > 0)
				{
					speed = 0;
					if ((e.windup -= dt) <= 0) { e.charge = .7f; e.chargeDir = to; }
				}
				else TickBoss(e, dt, to, distance);
				break;
			case Behavior::Chaser: case Behavior::Tank: case Behavior::Invalid: break;
			}
			if (move.Len() > .1f) e.dir = (e.dir + move * (10.f * dt)).Norm();
			if (distance > e.radius + 10 || move.Dot(to) < 0) e.pos += move * (speed * dt);
		}
		for (size_t k = i + 1; k < enemies.size(); ++k)
		{
			Enemy& o = enemies[k];
			const Vec2 d = o.pos - e.pos;
			const float gap = (e.radius + o.radius) * .85f, l = d.Len();
			if (l >= gap || o.dead) continue;
			const Vec2 n = l > 1.f ? d * (1.f / l) : Vec2::FromAngle(static_cast<float>(e.id));
			const float overlap = (gap - l) * std::min(1.f, 12.f * dt);
			const float share = e.def->IsBoss() == o.def->IsBoss() ? .5f : (e.def->IsBoss() ? 0.f : 1.f);
			e.pos += n * (-overlap * share);
			o.pos += n * (overlap * (1.f - share));
		}
		if (e.def->IsBoss() || late > 0 || Flies(e.def->body)) { if (e.pos.Len() > kArenaRadius) e.pos = e.pos.Norm() * kArenaRadius; }
		else PushOut(e.pos, e.radius * .7f);
		if (e.touch <= 0 && e.stun <= 0 && e.def->behavior != Behavior::Exploder && (hero.pos - e.pos).Len() < e.radius + kHeroRadius)
		{
			e.touch = .8f;
			HurtHero(e.damage, &e);
		}
	}
}

void Battle::TickBoss(Enemy& e, float dt, Vec2 to, float distance)
{
	const bool enraged = e.hp < e.maxHp * .5f;
	if (e.spiral > 0)
	{
		e.spiral -= dt;
		if ((e.spiralTick -= dt) <= 0)
		{
			e.spiralTick = .11f;
			for (int k = 0; k < 3; ++k) EnemyShot(e, e.age * 2.4f + 2 * kPi * static_cast<float>(k) / 3, 420);
		}
		return;
	}
	if ((e.timer -= dt) > 0 || e.def->attacks.empty()) return;
	e.timer = enraged ? 1.9f : 2.8f;
	const auto strike = [&](Vec2 at, float radius, float delay)
	{
		strikes.push_back({nextId++, -1, at, radius, delay, delay, e.damage * 1.2f});
	};
	switch (e.def->attacks[e.attack++ % e.def->attacks.size()])
	{
	case Attack::Slam:
		strike(hero.pos, 260, .95f);
		if (distance < 500) strike(e.pos, e.radius + 170, .7f);
		break;
	case Attack::Radial:
	{
		const int n = enraged ? 20 : 14;
		for (int k = 0; k < n; ++k) EnemyShot(e, to.Angle() + 2 * kPi * static_cast<float>(k) / static_cast<float>(n), 440);
		break;
	}
	case Attack::Charge: e.windup = .7f; break;
	case Attack::Summon:
		if (waveTime > 90) { strike(hero.pos, 260, .95f); break; } // pas de sbires à l'infini à exploiter
		for (int k = 0; k < (enraged ? 6 : 4) && enemies.size() + newEnemies.size() < kMaxAlive; ++k)
			Spawn(world.monsters[static_cast<size_t>(rng.Int(static_cast<int>(world.monsters.size())))], e.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * (e.radius + 90), true);
		break;
	case Attack::Spiral: e.spiral = enraged ? 2.4f : 1.6f; break;
	case Attack::Rain:
		for (int k = 0; k < (enraged ? 10 : 6); ++k)
			strike(hero.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(0, 520), 150, rng.Range(.8f, 1.6f));
		break;
	case Attack::Invalid: break;
	}
}

void Battle::EnemyShot(const Enemy& e, float angle, float speed)
{
	Noise(Sfx::EnemyShot, .5f);
	Projectile p;
	p.id = nextId++;
	p.pos = p.origin = e.pos + Vec2::FromAngle(angle) * e.radius;
	p.vel = Vec2::FromAngle(angle) * speed;
	p.radius = e.def->IsBoss() ? 26.f : 18.f;
	p.damage = e.damage * .8f;
	p.life = 3.2f;
	p.color = 0xff3a5a;
	newProjectiles.push_back(p);
}

int Battle::Nearest(Vec2 from, float range) const
{
	int best = -1;
	float bestDistance = range;
	for (size_t i = 0; i < enemies.size(); ++i)
	{
		if (enemies[i].dead) continue;
		const float d = (enemies[i].pos - from).Len() - enemies[i].radius;
		if (d < bestDistance) { bestDistance = d; best = static_cast<int>(i); }
	}
	return best;
}

int Battle::CountOf(const RunWeapon& w) const
{
	return std::max(1, static_cast<int>(w.p[Param::Count] + 1e-3f) + static_cast<int>(stats[Stat::Projectiles] + 1e-3f));
}

void Battle::TickWeapons(float dt)
{
	for (size_t i = 0; i < repeats.size(); ++i)
	{
		if ((repeats[i].delay -= dt) > 0) continue;
		const Repeat r = repeats[i];
		if (weapons[static_cast<size_t>(r.weapon)].def->pattern == Pattern::Arc) Swing(r.weapon, r.angle);
		else Pulse(r.weapon, r.scale);
	}
	Remove(repeats, [](const Repeat& r) { return r.delay <= 0; });

	for (size_t i = 0; i < weapons.size(); ++i)
	{
		RunWeapon& w = weapons[i];
		if (w.def->pattern == Pattern::Orbit)
		{
			w.spin += w.p[Param::Speed] * dt;
			const int n = CountOf(w);
			const float ring = w.p[Param::Range] * AreaScale(), size = w.p[Param::Radius] * AreaScale();
			for (int k = 0; k < n; ++k)
			{
				const Vec2 at = hero.pos + Vec2::FromAngle(w.spin + 2 * kPi * static_cast<float>(k) / static_cast<float>(n)) * ring;
				for (Enemy& e : enemies)
				{
					if (e.dead || e.orbitCooldown[i] > 0 || (e.pos - at).Len() > size + e.radius) continue;
					e.orbitCooldown[i] = w.p[Param::Cooldown] / (1.f + stats[Stat::AttackSpeed]);
					Noise(w.sound, w.unique ? .5f : .35f);
					Hit(e, static_cast<int>(i), 1, false);
				}
			}
			continue;
		}
		if (w.def->pattern == Pattern::Summon || w.def->pattern == Pattern::Turret) continue; // gérés par TickAllies
		if ((w.timer -= dt) > 0) continue;
		Fire(static_cast<int>(i));
	}
}

void Battle::Fire(int index)
{
	RunWeapon& w = weapons[static_cast<size_t>(index)];
	const ParamBlock& p = w.p;
	const int n = CountOf(w);
	const Pattern pattern = w.def->pattern;
	const float reach = pattern == Pattern::Arc || pattern == Pattern::Nova
		? (pattern == Pattern::Arc ? p[Param::Range] : p[Param::Radius]) * AreaScale()
		: p[Param::Range];
	const int target = Nearest(hero.pos, reach);
	if (target < 0 && pattern != Pattern::Trap) { w.timer = .1f; return; }
	w.timer = p[Param::Cooldown] / (1.f + stats[Stat::AttackSpeed]);
	const Vec2 at = target >= 0 ? enemies[static_cast<size_t>(target)].pos : hero.pos;
	const float angle = (at - hero.pos).Angle();
	Noise(w.sound, w.unique ? .75f : .5f);
	if (w.unique) hero.swing = .25f;

	switch (pattern)
	{
	case Pattern::Projectile: case Pattern::Boomerang:
		for (int i = 0; i < n; ++i) Shoot(index, hero.pos, angle + Fan(i, n, p[Param::Arc], 8), pattern == Pattern::Boomerang);
		break;
	case Pattern::Arc:
		Swing(index, angle);
		for (int i = 1; i < n; ++i) repeats.push_back({.18f * static_cast<float>(i), index, angle + (i % 2 ? kPi : 0), 1});
		break;
	case Pattern::Nova:
		Pulse(index, 1);
		for (int i = 1; i < n; ++i) repeats.push_back({.28f * static_cast<float>(i), index, 0, 1.f + .15f * static_cast<float>(i)});
		break;
	case Pattern::Chain:
		for (int i = 0; i < n; ++i) ChainFrom(hero.pos, index, 1 + static_cast<int>(p[Param::Chain]), 1, 0);
		break;
	case Pattern::Beam:
		for (int i = 0; i < n; ++i)
		{
			const Vec2 dir = Vec2::FromAngle(angle + Fan(i, n, p[Param::Arc], 14));
			const float width = p[Param::Radius] * AreaScale();
			AddFx(FxKind::Beam, hero.pos, hero.pos + dir * p[Param::Range], width, 0, 0, .22f, w.Color());
			for (Enemy& e : enemies)
			{
				const Vec2 d = e.pos - hero.pos;
				const float along = d.Dot(dir);
				if (!e.dead && along > 0 && along < p[Param::Range] + e.radius && std::fabs(d.x * dir.y - d.y * dir.x) < width + e.radius) Hit(e, index, 1, false);
			}
		}
		break;
	case Pattern::Strike: case Pattern::Zone:
		for (int i = 0; i < n; ++i)
		{
			// Le premier vise la cible la plus proche, les suivants des ennemis au hasard.
			Vec2 spot = at;
			if (i > 0)
			{
				const Enemy& o = enemies[static_cast<size_t>(rng.Int(static_cast<int>(enemies.size())))];
				spot = !o.dead && (o.pos - hero.pos).Len() < p[Param::Range] ? o.pos : at + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(80, 260);
			}
			if (pattern == Pattern::Strike) strikes.push_back({nextId++, index, spot, p[Param::Radius] * AreaScale(), p[Param::Duration], p[Param::Duration], 0});
			else { const float life = p[Param::Duration] * DurationScale(); zones.push_back({nextId++, index, spot, p[Param::Radius] * AreaScale(), life, life, 0}); }
		}
		break;
	case Pattern::Trap:
		for (int i = 0; i < n && traps.size() < 40; ++i)
			traps.push_back({nextId++, index, hero.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(20, p[Param::Range]), p[Param::Radius] * AreaScale(), p[Param::Duration] * DurationScale()});
		break;
	case Pattern::Orbit: case Pattern::Summon: case Pattern::Turret: case Pattern::Invalid: break;
	}
}

void Battle::Shoot(int index, Vec2 from, float angle, bool boomerang)
{
	const RunWeapon& w = weapons[static_cast<size_t>(index)];
	Projectile p;
	p.id = nextId++;
	p.weapon = index;
	p.pos = p.origin = from;
	p.vel = Vec2::FromAngle(angle) * w.p[Param::Speed];
	p.radius = w.p[Param::Radius];
	p.pierce = static_cast<int>(w.p[Param::Pierce] + 1e-3f);
	p.life = boomerang ? 6.f : w.p[Param::Range] / std::max(1.f, w.p[Param::Speed]);
	p.boomerang = boomerang;
	p.color = w.Color();
	newProjectiles.push_back(p);
}

void Battle::Swing(int index, float angle)
{
	const RunWeapon& w = weapons[static_cast<size_t>(index)];
	const float range = w.p[Param::Range] * AreaScale(), arc = std::min(360.f, w.p[Param::Arc]) * kDegToRad;
	AddFx(FxKind::Arc, hero.pos, hero.pos, range, angle, arc, .22f, w.Color());
	for (Enemy& e : enemies)
	{
		const Vec2 d = e.pos - hero.pos;
		if (e.dead || d.Len() > range + e.radius || std::fabs(WrapAngle(d.Angle() - angle)) > arc / 2 + .15f) continue;
		Hit(e, index, 1, false);
	}
}

void Battle::Pulse(int index, float scale)
{
	const RunWeapon& w = weapons[static_cast<size_t>(index)];
	const float radius = w.p[Param::Radius] * AreaScale() * scale;
	AddFx(FxKind::Nova, hero.pos, hero.pos, radius, 0, 0, .35f, w.Color());
	HitArea(hero.pos, radius, index, 1, false);
}

void Battle::ChainFrom(Vec2 from, int weapon, int jumps, float scale, uint32_t except)
{
	std::vector<uint32_t> done{except};
	const float first = weapons[static_cast<size_t>(weapon)].p[Param::Range];
	const uint32_t color = weapons[static_cast<size_t>(weapon)].Color();
	for (int j = 0; j < jumps; ++j)
	{
		Enemy* best = nullptr;
		float bestDistance = j == 0 && except == 0 ? first : 380.f;
		for (Enemy& e : enemies)
		{
			const float d = (e.pos - from).Len() - e.radius;
			if (e.dead || d >= bestDistance || std::find(done.begin(), done.end(), e.id) != done.end()) continue;
			bestDistance = d;
			best = &e;
		}
		if (!best) return;
		AddFx(FxKind::Bolt, from, best->pos, 10, 0, 0, .18f, color);
		from = best->pos;
		done.push_back(best->id);
		Hit(*best, weapon, scale, true);
		scale *= .88f;
	}
}

void Battle::HitArea(Vec2 at, float radius, int weapon, float scale, bool secondary, uint32_t except)
{
	for (Enemy& e : enemies)
		if (!e.dead && e.id != except && (e.pos - at).Len() < radius + e.radius) Hit(e, weapon, scale, secondary);
}

/** secondary : dégâts dérivés (explosion, rebond), qui ne redéclenchent pas d'effets en cascade. */
void Battle::Hit(Enemy& e, int index, float scale, bool secondary)
{
	RunWeapon& w = weapons[static_cast<size_t>(index)];
	const ParamBlock& p = w.p;
	const bool boss = e.def->IsBoss();
	const float power = (1.f + stats[Stat::Damage]) * (w.unique ? 1.f + stats[Stat::UniqueDamage] : 1.f) * (boss ? 1.f + stats[Stat::BossDamage] : 1.f);
	const bool crit = rng.Unit() < .05f + stats[Stat::CritChance] + p[Param::Crit];
	const float amount = p[Param::Damage] * scale * power * (crit ? 1.75f + stats[Stat::CritDamage] : 1.f) * rng.Range(.92f, 1.08f);

	e.dotWeapon = index;
	if (p[Param::Burn] > 0) { e.burn = std::max(e.burnTime > 0 ? e.burn : 0.f, p[Param::Burn] * power); e.burnTime = 3; }
	if (p[Param::Poison] > 0)
	{
		const float dose = p[Param::Poison] * power;
		e.poison = std::min((e.poisonTime > 0 ? e.poison : 0.f) + dose, dose * 4);
		e.poisonTime = 4;
	}
	if (p[Param::Slow] > 0) { e.slow = std::max(e.slow, std::min(.8f, p[Param::Slow]) * (boss ? .4f : 1.f)); e.slowTime = 1.6f; }
	if (p[Param::Stun] > 0 && e.stunGuard <= 0)
	{
		e.stun = std::min(2.f, p[Param::Stun]) * (boss ? .25f : 1.f);
		e.stunGuard = e.stun + (boss ? 4.f : 1.2f);
	}
	if (p[Param::Knockback] > 0 && !boss) e.push += (e.pos - hero.pos).Norm() * (p[Param::Knockback] * 3.f / std::max(1.f, e.def->size));
	if (const float leech = p[Param::Leech] + stats[Stat::Lifesteal]; leech > 0) Heal(std::min(amount, e.hp) * leech);

	const Vec2 at = e.pos;
	const uint32_t id = e.id;
	Hurt(e, amount, index, crit, false);
	if (secondary) return;
	if (p[Param::Splash] > 0)
	{
		const float radius = p[Param::Splash] * AreaScale();
		Noise(Sfx::Blast, .3f);
		AddFx(FxKind::Blast, at, at, radius, 0, 0, .28f, w.Color());
		HitArea(at, radius, index, scale * .6f, true, id);
	}
	if (p[Param::Chain] > 0 && w.def->pattern != Pattern::Chain) ChainFrom(at, index, static_cast<int>(p[Param::Chain]), scale * .5f, id);
}

void Battle::Hurt(Enemy& e, float amount, int weapon, bool crit, bool silent)
{
	if (e.dead) return;
	const float dealt = std::min(amount, e.hp);
	e.hp -= amount;
	if (weapon >= 0) weapons[static_cast<size_t>(weapon)].damage += static_cast<double>(dealt);
	if (!silent)
	{
		e.flash = .09f;
		Noise(crit ? Sfx::Crit : Sfx::Hit, crit ? .5f : .35f);
		if (texts.size() < 60) texts.push_back({e.pos, static_cast<int>(std::ceil(amount)), crit, false, 0});
	}
	if (e.hp <= 0) Kill(e, weapon);
}

void Battle::GainHeroXp(float xp)
{
	const HeroProgress& progress = profile.heroes[heroDef.id];
	const int before = progress.Evolution();
	const int gained = profile.AddHeroXp(heroDef.id, static_cast<double>(xp * (1.f + stats[Stat::Xp])));
	if (gained == 0) return;
	summary.heroLevels += gained;
	const float missing = hero.maxHp - hero.hp;
	RefreshStats();
	hero.hp = std::max(1.f, hero.maxHp - missing);
	Emit(EventKind::HeroLevel, heroDef.name, progress.level);
	if (progress.Evolution() > before)
	{
		hero.hp = hero.maxHp;
		AddFx(FxKind::Nova, hero.pos, hero.pos, 420, 0, 0, .6f, 0xffe27a);
		Emit(EventKind::HeroEvolved, heroDef.evolutions[static_cast<size_t>(progress.Evolution())].name, progress.Evolution() + 1);
	}
}

void Battle::Kill(Enemy& e, int weapon)
{
	if (e.dead) return;
	e.dead = true;
	const Monster& m = *e.def;
	const bool boss = m.IsBoss();
	Noise(boss ? Sfx::BossKill : Sfx::Kill, boss ? 1.f : .5f);
	++summary.kills;
	summary.bosses += boss;
	AddFx(FxKind::Puff, e.pos, e.pos, e.radius * 1.3f, 0, 0, .35f, m.color1);
	if (!world.custom)
	{
		profile.Count("kills");
		profile.Count("monster_kills:" + m.id);
		profile.Count("hero_kills:" + heroDef.id);
		if (boss) { profile.Count("boss_kills"); profile.Count("hero_boss_kills:" + heroDef.id); }
	}
	GainHeroXp(m.xp);
	if (weapon >= 0)
	{
		RunWeapon& w = weapons[static_cast<size_t>(weapon)];
		++w.kills;
		if (!w.unique && profile.AddWeaponXp(w.def->id, static_cast<double>(m.xp)) > 0)
		{
			const WeaponProgress& wp = profile.weapons[w.def->id];
			w.p = profile.WeaponParams(*w.def, heroDef);
			Emit(wp.Blocked() && wp.level < kMaxLevel ? EventKind::WeaponBlocked : EventKind::WeaponLevel, w.def->name, wp.level);
		}
	}
	// Chaque tirage donne exactement une ressource : 75 % commune, 20 % rare, 5 % ultra rare.
	std::array<int, 3> counts{};
	for (int i = 0; i < (boss ? 10 : 1); ++i)
	{
		const float roll = rng.Unit();
		++counts[roll < kDropRates[0] ? 0 : (roll < kDropRates[0] + kDropRates[1] ? 1 : 2)];
	}
	int gold = m.gold;
	for (size_t r = 0; r < 3; ++r)
	{
		if (counts[r] == 0) continue;
		const Pickup p{nextId++, e.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(0, boss ? 160.f : 30.f), gold, counts[r], content.FindResource(m.resources[r]), false, 0};
		gold = 0;
		if (pickups.size() < kMaxPickups) pickups.push_back(p);
		else Collect(p);
	}
}

void Battle::Collect(const Pickup& p)
{
	const double gold = std::ceil(static_cast<double>(static_cast<float>(p.gold) * (1.f + stats[Stat::Gold])));
	if (gold > 0) { profile.AddGold(gold); summary.gold += gold; Noise(Sfx::Coin, .5f); }
	if (!p.resource || p.count <= 0) return;
	profile.AddResource(*p.resource, p.count);
	summary.resources[p.resource->id] += p.count;
	if (p.resource->rarity > 0) Noise(p.resource->rarity == 2 ? Sfx::Rare : Sfx::Loot, p.resource->rarity == 2 ? 1.f : .7f);
	Emit(EventKind::Loot, p.resource->id, p.count);
}

void Battle::TickPickups(float dt)
{
	const float reach = 170.f * (1.f + stats[Stat::Pickup]);
	for (Pickup& p : pickups)
	{
		p.age += dt;
		const Vec2 d = hero.pos - p.pos;
		if (d.Len() < reach) p.pulled = true;
		if (p.pulled) p.pos += d.Norm() * std::min(d.Len(), 1100.f * dt);
		if ((hero.pos - p.pos).Len() < 45) { Collect(p); p.count = -1; }
	}
	Remove(pickups, [](const Pickup& p) { return p.count < 0; });
}

void Battle::TickProjectiles(float dt)
{
	for (Projectile& p : projectiles)
	{
		if (phase != Phase::Fighting) return;
		p.life -= dt;
		if (p.weapon < 0)
		{
			p.pos += p.vel * dt;
			if ((p.pos - hero.pos).Len() < p.radius + kHeroRadius * .8f) { p.life = 0; HurtHero(p.damage, nullptr); }
			continue;
		}
		const RunWeapon& w = weapons[static_cast<size_t>(p.weapon)];
		if (p.boomerang)
		{
			const float speed = w.p[Param::Speed];
			if (!p.returning && (p.pos - p.origin).Len() > w.p[Param::Range]) { p.returning = true; p.hit.clear(); }
			if (p.returning)
			{
				const Vec2 back = hero.pos - p.pos;
				p.vel = back.Norm() * speed;
				if (back.Len() < 60) p.life = 0;
			}
		}
		else if (w.p[Param::Homing] > 0)
		{
			const int t = Nearest(p.pos, 700);
			if (t >= 0)
			{
				const float speed = p.vel.Len();
				p.vel = (p.vel.Norm() + (enemies[static_cast<size_t>(t)].pos - p.pos).Norm() * (6.f * dt)).Norm() * speed;
			}
		}
		p.pos += p.vel * dt;
		for (Enemy& e : enemies)
		{
			if (p.life <= 0) break;
			if (e.dead || (e.pos - p.pos).Len() > p.radius + e.radius || std::find(p.hit.begin(), p.hit.end(), e.id) != p.hit.end()) continue;
			p.hit.push_back(e.id);
			Hit(e, p.weapon, p.fragment ? .5f : 1.f, false);
			const int split = static_cast<int>(w.p[Param::Split] + 1e-3f);
			if (split > 0 && !p.fragment)
				for (int k = 0; k < split + 1; ++k)
				{
					Shoot(p.weapon, e.pos, rng.Range(0, 2 * kPi), false);
					Projectile& f = newProjectiles.back();
					f.fragment = true;
					f.life = .35f;
					f.radius *= .8f;
					f.hit.push_back(e.id);
				}
			if (p.pierce-- <= 0) p.life = 0;
		}
	}
	Remove(projectiles, [](const Projectile& p) { return p.life <= 0 || p.pos.Len() > kArenaRadius + 400; });
}

void Battle::TickFields(float dt)
{
	for (Zone& z : zones)
	{
		z.life -= dt;
		const float pull = weapons[static_cast<size_t>(z.weapon)].p[Param::Pull];
		if (pull > 0)
			for (Enemy& e : enemies)
			{
				const Vec2 d = z.pos - e.pos;
				if (!e.def->IsBoss() && d.Len() < z.radius * 1.4f) e.pos += d.Norm() * std::min(d.Len(), pull * dt);
			}
		if ((z.tick -= dt) <= 0) { z.tick = .5f; HitArea(z.pos, z.radius, z.weapon, 1, false); }
	}
	Remove(zones, [](const Zone& z) { return z.life <= 0; });

	// Copie : HurtHero ou la fin de partie peuvent vider la liste pendant le parcours.
	std::vector<Strike> landing;
	for (Strike& s : strikes) if ((s.delay -= dt) <= 0) landing.push_back(s);
	Remove(strikes, [](const Strike& s) { return s.delay <= 0; });
	for (const Strike& s : landing)
	{
		Noise(Sfx::Blast, s.weapon >= 0 ? .55f : .8f);
		AddFx(FxKind::Blast, s.pos, s.pos, s.radius, 0, 0, .35f, s.weapon >= 0 ? weapons[static_cast<size_t>(s.weapon)].Color() : 0xff3a3au);
		if (s.weapon >= 0) HitArea(s.pos, s.radius, s.weapon, 1, false);
		else if ((hero.pos - s.pos).Len() < s.radius + kHeroRadius * .5f) HurtHero(s.damage, nullptr);
	}

	for (Trap& t : traps)
	{
		t.life -= dt;
		bool triggered = false;
		for (const Enemy& e : enemies) triggered = triggered || (!e.dead && (e.pos - t.pos).Len() < 45 + e.radius);
		if (!triggered) continue;
		t.life = 0;
		Noise(Sfx::Blast, .5f);
		AddFx(FxKind::Blast, t.pos, t.pos, t.radius, 0, 0, .3f, weapons[static_cast<size_t>(t.weapon)].Color());
		HitArea(t.pos, t.radius, t.weapon, 1, false);
	}
	Remove(traps, [](const Trap& t) { return t.life <= 0; });
}

void Battle::TickAllies(float dt)
{
	for (size_t i = 0; i < weapons.size(); ++i)
	{
		const RunWeapon& w = weapons[i];
		const bool turret = w.def->pattern == Pattern::Turret;
		if (!turret && w.def->pattern != Pattern::Summon) continue;
		int alive = 0;
		for (const Ally& a : allies) alive += a.weapon == static_cast<int>(i);
		for (; alive < CountOf(w); ++alive)
		{
			Ally a;
			a.id = nextId++;
			a.weapon = static_cast<int>(i);
			a.turret = turret;
			a.pos = hero.pos + Vec2::FromAngle(rng.Range(0, 2 * kPi)) * rng.Range(90, 190);
			a.life = turret ? w.p[Param::Duration] * DurationScale() * rng.Range(.85f, 1.15f) : 1.f;
			Noise(w.sound, .5f);
			AddFx(FxKind::Puff, a.pos, a.pos, 60, 0, 0, .3f, w.Color());
			allies.push_back(a);
		}
	}
	for (Ally& a : allies)
	{
		const RunWeapon& w = weapons[static_cast<size_t>(a.weapon)];
		a.timer -= dt;
		if (a.turret)
		{
			a.life -= dt;
			if ((a.pos - hero.pos).Len() > 1100) a.life = 0;
			const int t = Nearest(a.pos, w.p[Param::Range]);
			if (t < 0) continue;
			a.dir = (enemies[static_cast<size_t>(t)].pos - a.pos).Norm();
			if (a.timer > 0) continue;
			a.timer = w.p[Param::Cooldown] / (1.f + stats[Stat::AttackSpeed]);
			Noise(w.sound, .4f);
			Shoot(a.weapon, a.pos + a.dir * 40.f, a.dir.Angle(), false);
			continue;
		}
		int t = Nearest(a.pos, w.p[Param::Range]);
		if (t >= 0 && (enemies[static_cast<size_t>(t)].pos - hero.pos).Len() > w.p[Param::Range]) t = -1;
		const Vec2 goal = t >= 0 ? enemies[static_cast<size_t>(t)].pos : hero.pos + Vec2::FromAngle(static_cast<float>(a.id) * 2.4f) * 130.f;
		const Vec2 d = goal - a.pos;
		const float stop = t >= 0 ? enemies[static_cast<size_t>(t)].radius + 30 : 20.f;
		if (d.Len() > stop) { a.dir = d.Norm(); a.pos += a.dir * std::min(d.Len() - stop, w.p[Param::Speed] * dt); }
		if (t < 0 || a.timer > 0 || d.Len() > stop + w.p[Param::Radius]) continue;
		a.timer = w.p[Param::Cooldown] / (1.f + stats[Stat::AttackSpeed]);
		Noise(Sfx::Swing, .35f);
		AddFx(FxKind::Arc, a.pos, a.pos, w.p[Param::Radius] + 30, a.dir.Angle(), 1.8f, .16f, w.Color());
		Hit(enemies[static_cast<size_t>(t)], a.weapon, 1, false);
	}
	Remove(allies, [](const Ally& a) { return a.life <= 0; });
}

void Battle::AddFx(FxKind k, Vec2 a, Vec2 b, float radius, float angle, float arc, float life, uint32_t color)
{
	if (effects.size() >= 120) return;
	Fx f;
	f.id = nextId++; f.kind = k; f.a = a; f.b = b; f.radius = radius; f.angle = angle; f.arc = arc; f.life = life; f.color = color;
	effects.push_back(f);
}

void Battle::TickCosmetics(float dt)
{
	for (Fx& f : effects) f.age += dt;
	Remove(effects, [](const Fx& f) { return f.age >= f.life; });
	for (DamageText& t : texts) t.age += dt;
	Remove(texts, [](const DamageText& t) { return t.age > .7f; });
	hero.swing = std::max(0.f, hero.swing - dt);
	hero.flash = std::max(0.f, hero.flash - dt);
}
}
