// Simule une progression complète avec le bot pour équilibrer les données. Usage : balance [parties]
#include "Common.h"
#include <cstdlib>
using namespace rs;

int main(int argc, char** argv)
{
	const int runs = argc > 1 ? std::atoi(argv[1]) : 60;
	Content content;
	content.Load(ReadData);
	Profile p;
	p.Prepare(content);
	double minutes = 0;
	for (int r = 0; r < runs; ++r)
	{
		// Monde le plus avancé une partie sur deux, héros débloqués à tour de rôle.
		std::vector<const World*> ws;
		std::vector<const Hero*> hs;
		for (const World& w : content.worlds) if (p.IsUnlocked(w.id)) ws.push_back(&w);
		for (const Hero& h : content.heroes) if (p.IsUnlocked(h.id)) hs.push_back(&h);
		const World& w = *ws[r % 2 ? static_cast<size_t>(r / 2) % ws.size() : ws.size() - 1];
		const Hero& h = *hs[r % 3 ? 0 : static_cast<size_t>(r / 3) % hs.size()];
		for (bool any = true; any;) { any = false; for (const SkillNode& n : h.tree) any |= p.Learn(h, n); }
		int evolved = 0;
		for (const Weapon& x : content.weapons) evolved += p.Evolve(x);
		Battle b(content, p, h, w, static_cast<uint64_t>(r + 1));
		Play(b, 80, 2400);
		b.Abandon();
		minutes += static_cast<double>(b.summary.time) / 60;
		std::printf("%3d %-10s niv %3d  %-10s vague %3d  %4d tués  or %6.0f (+%5.0f)  evo %d  %.1f min (total %.1f h)  mondes %zu héros %zu\n", r + 1, h.id.c_str(), p.heroes[h.id].level, w.id.c_str(), b.wave, b.summary.kills, p.gold, b.summary.gold, evolved, static_cast<double>(b.summary.time) / 60, minutes / 60, ws.size(), hs.size());
	}
	int maxed = 0, blocked = 0;
	for (const auto& w : p.weapons) { maxed += w.second.evolution; blocked += w.second.Blocked(); }
	std::printf("évolutions d'armes %d, armes bloquées %d, déblocages %zu/120\n", maxed, blocked, p.unlocked.size());
}
