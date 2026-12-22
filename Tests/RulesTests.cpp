#include "Common.h"
#include <set>
using namespace rs;

static int failures = 0;
#define EXPECT(x) do { if (!(x)) { ++failures; std::printf("ECHEC %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static Content content;

static Profile NewProfile() { Profile p; p.Prepare(content); return p; }

static void ContentMatchesTheBrief()
{
	for (const auto& e : content.errors) std::printf("contenu : %s\n", e.c_str());
	EXPECT(content.errors.empty());
	EXPECT(content.resources.size() == 10 * (5 + 3) * 3);
	EXPECT(std::fabs(kDropRates[0] - .75f) < 1e-6f && std::fabs(kDropRates[1] - .2f) < 1e-6f && std::fabs(kDropRates[2] - .05f) < 1e-6f);
	// Toute ressource sert à au moins une évolution.
	std::set<std::string> used;
	for (const Weapon& w : content.weapons) for (const auto& e : w.evolutions) for (const auto& c : e.cost) used.insert(c.id);
	EXPECT(used.size() == content.resources.size());
	// Un modèle inconnu donnerait le cube magenta.
	for (const auto& k : content.PropKinds())
		for (const Tri& t : models::Prop(k).tris) if (t.color == 0xff00ff) { EXPECT(!"décor sans modèle"); break; }
}

static void EverythingCanBeUnlocked()
{
	// Point fixe : à partir du héros et du monde de base, tout doit devenir accessible, sans dépendance circulaire.
	std::set<std::string> open;
	const auto reachable = [&](const Condition& c)
	{
		if (c.Free()) return true;
		if (content.FindHero(c.target) || content.FindWorld(c.target)) return open.count(c.target) > 0;
		if (content.FindMonster(c.target))
		{
			for (const World& w : content.worlds)
			{
				for (const Monster& m : w.monsters) if (m.id == c.target) return open.count(w.id) > 0;
				for (const Monster& m : w.bosses) if (m.id == c.target) return open.count(w.id) > 0;
			}
			return false;
		}
		if (c.type == "worlds_unlocked") { int n = 0; for (const World& w : content.worlds) n += open.count(w.id) > 0; return n >= c.value; }
		if (c.type == "hero_level") return c.value <= kMaxLevel;
		return true;
	};
	for (bool changed = true; changed;)
	{
		changed = false;
		for (const World& w : content.worlds) if (reachable(w.unlock)) changed |= open.insert(w.id).second;
		for (const Hero& h : content.heroes) if (reachable(h.unlock)) changed |= open.insert(h.id).second;
	}
	EXPECT(open.size() == 20);
	int skins = 0;
	for (const Hero& h : content.heroes) for (const Skin& s : h.skins) { const bool ok = reachable(s.unlock); skins += ok; if (!ok) std::printf("skin inaccessible %s\n", s.id.c_str()); }
	EXPECT(skins == 100);
	Profile p = NewProfile();
	EXPECT(p.unlocked.size() == 1 + 1 + 10);
	EXPECT(!p.SetSkin(content.heroes[0], content.heroes[0].skins[1]));
	p.CountMax("world_wave:foret", 10);
	EXPECT(p.RefreshUnlocks(content).size() == 2); // désert + Lyra
	EXPECT(p.IsUnlocked("desert") && p.IsUnlocked("lyra") && p.RefreshUnlocks(content).empty());
}

static void WeaponsStopAtTheirCapUntilEvolved()
{
	Profile p = NewProfile();
	const Weapon& w = content.weapons[0];
	p.AddWeaponXp(w.id, 1e9);
	EXPECT(p.weapons[w.id].level == 20 && p.weapons[w.id].Blocked());
	EXPECT(p.AddWeaponXp(w.id, 1e9) == 0 && p.weapons[w.id].level == 20);
	EXPECT(!p.Evolve(w));
	for (int e = 1; e < kEvolutions; ++e)
	{
		const auto& next = w.evolutions[static_cast<size_t>(e)];
		p.gold = next.gold;
		for (const auto& c : next.cost) p.resources[c.id] = c.count;
		p.resources[next.cost[0].id]--;
		EXPECT(!p.Evolve(w)); // il manque une ressource
		p.resources[next.cost[0].id]++;
		EXPECT(p.Evolve(w));
		EXPECT(p.gold == 0 && p.resources[next.cost[0].id] == 0);
		p.AddWeaponXp(w.id, 1e9);
		EXPECT(p.weapons[w.id].level == 20 * (e + 1));
	}
	EXPECT(p.weapons[w.id].level == kMaxLevel && !p.CanEvolve(w));
}

static void HeroesEvolveAlone()
{
	Profile p = NewProfile();
	const Hero& h = content.heroes[0];
	for (int guard = 0; p.heroes[h.id].level < 21 && guard < 100000; ++guard) p.AddHeroXp(h.id, 5);
	EXPECT(p.heroes[h.id].Evolution() == 1 && p.WeaponEvolution(h.weapon, h) == 1);
	p.AddHeroXp(h.id, 1e9);
	EXPECT(p.heroes[h.id].level == kMaxLevel && p.heroes[h.id].Evolution() == 4);
}

static void SkillTreesWork()
{
	for (const Hero& h : content.heroes)
	{
		Profile p = NewProfile();
		EXPECT(!p.Learn(h, h.tree[0]));
		p.AddHeroXp(h.id, 1e9);
		EXPECT(p.SkillPointsLeft(h) == 99);
		EXPECT(!p.CanLearn(h, h.tree[1]) && !p.CanLearn(h, h.tree.back()));
		for (bool any = true; any;) { any = false; for (const SkillNode& n : h.tree) any |= p.Learn(h, n); }
		EXPECT(p.SkillPointsLeft(h) >= 0 && p.SkillPointsLeft(h) < 5);
		int total = 0;
		for (const SkillNode& n : h.tree)
		{
			total += n.maxRank * n.cost;
			EXPECT(!(content.Describe(n.stats) + content.Describe(n.weapon)).empty());
		}
		EXPECT(total > 99); // il faut faire des choix
		p.ResetSkills(h);
		EXPECT(p.SkillPointsLeft(h) == 99);
	}
}

static void ShopWorks()
{
	Profile p = NewProfile();
	const Accessory& a = content.accessories[0];
	EXPECT(!p.Buy(a) && !p.ToggleEquip("aldric", a));
	p.gold = a.price;
	EXPECT(p.Buy(a) && p.gold == 0 && !p.Buy(a));
	const float before = p.HeroStats(content, content.heroes[0])[Stat::MaxHp];
	EXPECT(p.ToggleEquip("aldric", a) && p.HeroStats(content, content.heroes[0])[Stat::MaxHp] > before);
	EXPECT(p.ToggleEquip("aldric", a) && p.HeroStats(content, content.heroes[0])[Stat::MaxHp] == before);
}

static void CreativeWorldsRespectTheLimits()
{
	Profile p = NewProfile();
	for (int i = 0; i < 200; ++i) p.CreateWorld(content.worlds[static_cast<size_t>(i % 10)], content);
	std::set<std::string> ids;
	for (const World& w : p.customWorlds) ids.insert(w.id);
	EXPECT(ids.size() == 200);
	World& w = p.customWorlds[0];
	for (int i = 0; i < 9; ++i) { w.monsters.push_back(content.worlds[3].monsters[0]); w.bosses.push_back(content.worlds[3].bosses[0]); }
	const std::string common = w.monsters[0].resources[0];
	w.monsters[0].resources = {w.bosses[0].resources[2], common, common}; // ultra rare en case commune
	w.monsters[0].hp = 1e9f;
	SanitizeCustomWorld(w, content);
	EXPECT(w.monsters.size() == 5 && w.bosses.size() == 3 && w.monsters[0].hp <= 1500);
	for (const Monster& m : w.monsters) for (int r = 0; r < 3; ++r) EXPECT(content.FindResource(m.resources[static_cast<size_t>(r)])->rarity == r);
	w.monsters[0].hp = 20; // jouable par un héros débutant
	w.placed.push_back({"pine", {500, 300}, 1, 1});
	const size_t before = p.unlocked.size();
	Battle b(content, p, content.heroes[0], w, 4);
	Play(b, 12);
	EXPECT(b.summary.kills > 20 && p.Counter("kills") == 0 && p.Counter("world_wave:" + w.id) == 0);
	EXPECT(p.unlocked.size() >= before);
}

static void SaveRoundTrips()
{
	Profile p = NewProfile();
	p.CreateWorld(content.worlds[4], content).name = "L'été \"chaud\" \\ 日本";
	p.customWorlds[0].placed.push_back({"vent", {-120.5f, 44}, .5f, 1.2f});
	Battle b(content, p, content.heroes[0], content.worlds[0], 9);
	Play(b, 9);
	Profile q;
	EXPECT(q.Load(p.Save(), content));
	EXPECT(q.Save() == p.Save() && q.customWorlds[0].name == p.customWorlds[0].name && q.customWorlds[0].placed.size() == 1);
	for (const char* bad : {"", "{", "[]", "{}", "nul", "{\"version\":1,\"gold\":1e999}"}) { Profile r; EXPECT(!r.Load(bad, content)); }
	Profile hostile;
	EXPECT(hostile.Load("{\"version\":1,\"gold\":-5,\"hero\":\"x\",\"heroes\":{\"aldric\":{\"level\":9999,\"skills\":{\"aldric_00\":99}}},\"weapons\":{\"dague\":{\"level\":77,\"evolution\":0}}}", content));
	EXPECT(hostile.gold == 0 && hostile.heroes["aldric"].level == 100 && hostile.weapons["dague"].level == 20 && hostile.selectedHero == "aldric");
}

static void DropRatesAreRight()
{
	Profile p = NewProfile();
	p.AddHeroXp("aldric", 1e9); // assez fort pour tuer beaucoup
	std::array<double, 3> n{};
	for (uint64_t s = 0; s < 14; ++s)
	{
		Battle b(content, p, content.heroes[0], content.worlds[0], s);
		Play(b, 18);
		b.Abandon();
		for (const auto& r : b.summary.resources) n[static_cast<size_t>(content.FindResource(r.first)->rarity)] += r.second;
	}
	const double total = n[0] + n[1] + n[2];
	std::printf("  drops sur %.0f : %.1f %% / %.1f %% / %.1f %%\n", total, 100 * n[0] / total, 100 * n[1] / total, 100 * n[2] / total);
	EXPECT(total > 3000 && std::fabs(n[0] / total - .75) < .02 && std::fabs(n[1] / total - .2) < .02 && std::fabs(n[2] / total - .05) < .01);
}

static void WavesAndBosses()
{
	Profile p = NewProfile();
	p.AddHeroXp("aldric", 1e9);
	Battle b(content, p, content.heroes[0], content.worlds[0], 3);
	std::set<int> bossWaves;
	std::set<std::string> bosses;
	size_t maxWeapons = 0;
	int last = 0;
	while (b.phase != Phase::Over && b.wave < 27)
	{
		if (b.phase == Phase::Choosing) { EXPECT(!b.choices.empty()); b.Choose(0); }
		if (b.phase == Phase::Merchant) { EXPECT(b.wave % 5 == 0); b.LeaveMerchant(); }
		b.hero.hp = b.hero.maxHp;
		b.Tick(1.f / 60, Bot(b));
		EXPECT(b.wave == last || b.wave == last + 1);
		last = b.wave;
		for (const auto& e : b.TakeEvents()) if (e.kind == EventKind::BossSpawn) { bossWaves.insert(b.wave); bosses.insert(e.name); }
		maxWeapons = std::max(maxWeapons, b.weapons.size());
	}
	EXPECT((bossWaves == std::set<int>{5, 10, 15, 20, 25}) && bosses.size() == 3 && maxWeapons == 5);
	b.hero.hp = 1; b.hero.revives = 0;
	while (b.phase == Phase::Choosing) b.Choose(-1);
	if (b.phase == Phase::Merchant) b.LeaveMerchant();
	for (int i = 0; i < 60 * 600 && b.phase != Phase::Over; ++i) { b.hero.hp = std::min(b.hero.hp, 1.f); b.Tick(1.f / 60, {}); if (b.phase == Phase::Choosing) b.Choose(-1); if (b.phase == Phase::Merchant) b.LeaveMerchant(); }
	EXPECT(b.phase == Phase::Over);
}

/** Chaque arme, à chaque évolution, doit infliger des dégâts et tuer. */
static void EveryWeaponKills()
{
	SceneBuilder scene;
	std::vector<SceneItem> items;
	const auto run = [&](const Hero& h, const Weapon* common, int evolution)
	{
		Profile p = NewProfile();
		if (!common) p.heroes[h.id].level = evolution * 20 + 10;
		else { p.weapons[common->id].evolution = evolution; p.weapons[common->id].level = evolution * 20 + 10; }
		Battle b(content, p, h, content.worlds[0], 11);
		if (common) b.choices.assign(1, Choice{common, nullptr});
		b.Choose(common ? 0 : -1);
		for (int i = 0; i < 60 * 60 && b.phase != Phase::Over; ++i)
		{
			if (b.phase == Phase::Choosing) b.Choose(-1);
			b.hero.hp = b.hero.maxHp;
			if (common) b.weapons[0].timer = 1; // seule l'arme testée agit
			b.Tick(1.f / 60, Bot(b));
			if (i % 20 == 0)
			{
				items.clear();
				scene.Battle(b, items);
				std::set<uint64_t> ids;
				for (const SceneItem& it : items) { EXPECT(it.mesh && !it.mesh->tris.empty() && std::isfinite(it.pos.x + it.yaw + it.scale.x)); EXPECT(ids.insert(it.id).second); }
			}
		}
		const RunWeapon& w = b.weapons[common ? 1 : 0];
		if (w.kills == 0) std::printf("  %s évolution %d ne tue rien (%.0f dégâts)\n", w.def->id.c_str(), evolution + 1, w.damage);
		EXPECT(w.kills > 0);
	};
	for (int e = 0; e < kEvolutions; ++e)
	{
		for (const Weapon& w : content.weapons) run(content.heroes[0], &w, e);
		for (const Hero& h : content.heroes) run(h, nullptr, e);
	}
}

static void EveryWorldRuns()
{
	for (const World& w : content.worlds)
	{
		Profile p = NewProfile();
		p.AddHeroXp("aldric", 1e9);
		Battle b(content, p, content.heroes[0], w, 5);
		for (int i = 0; i < 60 * 2400 && b.wave < 17 && b.phase != Phase::Over; ++i)
		{
			if (b.phase == Phase::Choosing) b.Choose(0);
			if (b.phase == Phase::Merchant) b.LeaveMerchant();
			b.hero.hp = b.hero.maxHp;
			b.Tick(1.f / 60, Bot(b));
		}
		if (b.wave < 17) std::printf("  %s bloqué vague %d\n", w.id.c_str(), b.wave);
		EXPECT(b.wave >= 17 && b.summary.bosses >= 3);
		EXPECT(w.Layout().size() > 40 && SceneBuilder::WorldMesh(w, w.Layout()).tris.size() > 1000);
	}
}

int main()
{
	content.Load(ReadData);
	struct { const char* name; void (*run)(); } tests[] = {
		{"contenu conforme au cahier des charges", ContentMatchesTheBrief}, {"tout est déblocable", EverythingCanBeUnlocked},
		{"armes plafonnées sans évolution", WeaponsStopAtTheirCapUntilEvolved}, {"héros : évolution automatique", HeroesEvolveAlone},
		{"arbres de compétences", SkillTreesWork}, {"boutique", ShopWorks}, {"mode créatif", CreativeWorldsRespectTheLimits},
		{"sauvegarde", SaveRoundTrips}, {"taux de drop", DropRatesAreRight}, {"vagues et boss", WavesAndBosses},
		{"toutes les armes tuent", EveryWeaponKills}, {"tous les mondes se jouent", EveryWorldRuns}};
	for (const auto& t : tests)
	{
		const int before = failures;
		t.run();
		std::printf("[%s] %s\n", failures == before ? "ok" : "KO", t.name);
		std::fflush(stdout);
	}
	std::printf("%d échec(s)\n", failures);
	return failures ? 1 : 0;
}
