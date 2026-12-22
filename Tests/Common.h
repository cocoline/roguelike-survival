#pragma once
#include "RsScene.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

inline std::string ReadData(const char* name)
{
	std::ifstream f(std::string(DATA_DIR) + "/" + name + ".json", std::ios::binary);
	std::stringstream s;
	s << f.rdbuf();
	return s.str();
}

/** Joueur automatique : fuit les menaces proches, tourne autour de la mêlée, esquive les zones rouges. */
inline rs::BattleInput Bot(const rs::Battle& b)
{
	using namespace rs;
	Vec2 flee;
	for (const Enemy& e : b.enemies)
	{
		const Vec2 d = b.hero.pos - e.pos;
		const float l = std::max(1.f, d.Len() - e.radius);
		if (l < 420) flee += d.Norm() * (60.f / l);
	}
	for (const Strike& s : b.strikes)
	{
		const Vec2 d = b.hero.pos - s.pos;
		if (s.weapon < 0 && d.Len() < s.radius + 60) flee += (d.Len() > 1 ? d.Norm() : Vec2{1, 0}) * 3.f;
	}
	for (const Projectile& p : b.projectiles)
	{
		const Vec2 d = b.hero.pos - p.pos;
		if (p.weapon < 0 && d.Len() < 260 && d.Dot(p.vel) > 0) flee += Vec2{-p.vel.y, p.vel.x}.Norm() * 1.2f;
	}
	const Vec2 center = b.hero.pos * (-1.f / kArenaRadius);
	Vec2 move = flee + center * (b.hero.pos.Len() > 1500 ? 1.6f : .2f) + Vec2{-b.hero.pos.y, b.hero.pos.x}.Norm() * .3f;
	return {move.Norm(), flee.Len() > 2.5f};
}
/** Joue jusqu'à la mort ou maxWave ; prend toujours la première carte. */
inline void Play(rs::Battle& b, int maxWave, float maxSeconds = 3600)
{
	using namespace rs;
	while (b.phase != Phase::Over && b.wave <= maxWave && b.summary.time < maxSeconds)
	{
		if (b.phase == Phase::Choosing) b.Choose(0);
		else if (b.phase == Phase::Merchant)
		{
			for (const RunWeapon& w : b.weapons) if (!w.unique && b.profile.Evolve(*w.def)) b.RefreshStats();
			b.LeaveMerchant();
		}
		b.Tick(1.f / 60, Bot(b));
	}
}
