#include "Common.h"
#include "RsAudio.h"
#include <set>
#include <thread>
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

static float Loudness(const std::vector<int16_t>& s)
{
	double sum = 0;
	for (const int v : s) sum += static_cast<double>(v) * v;
	return static_cast<float>(std::sqrt(sum / static_cast<double>(std::max<size_t>(1, s.size())))) / 32768;
}
static void SoundsAreClean()
{
	std::set<std::vector<float>> different;
	for (size_t i = 0; i < static_cast<size_t>(Sfx::Count); ++i)
	{
		const std::vector<float> s = Synthesize(static_cast<Sfx>(i));
		float top = 0;
		bool sane = true;
		for (const float v : s) { sane = sane && std::isfinite(v); top = std::max(top, std::fabs(v)); }
		if (!sane || top < .15f || top > 1 || s.size() < 1000 || s.size() > 4 * kSampleRate || std::fabs(s.front()) > .05f || std::fabs(s.back()) > .05f) { ++failures; std::printf("ECHEC son %d : crête %.2f, %zu échantillons\n", static_cast<int>(i), static_cast<double>(top), s.size()); }
		different.insert(s);
	}
	EXPECT(different.size() == static_cast<size_t>(Sfx::Count));
}
static void EveryWorldHasItsMusic()
{
	const std::vector<std::string> keys = TrackKeys();
	std::set<std::string> used{"menu", "creative", "boss"};
	for (const World& w : content.worlds) used.insert(TrackOf(w, content));
	EXPECT(used.size() == content.worlds.size() + 3 && used == std::set<std::string>(keys.begin(), keys.end()));
	Profile p = NewProfile();
	EXPECT(TrackOf(p.CreateWorld(content.worlds[4], content), content) == content.worlds[4].id); // l'ambiance choisie amène sa musique

	std::vector<std::shared_ptr<const Track>> tracks(keys.size());
	std::vector<std::thread> workers;
	for (size_t k = 0; k < 4; ++k) workers.emplace_back([&, k] { for (size_t i = k; i < keys.size(); i += 4) tracks[i] = Compose(keys[i]); });
	for (std::thread& w : workers) w.join();
	for (const auto& t : tracks)
	{
		const std::vector<int16_t>& s = t->samples;
		const float seconds = static_cast<float>(s.size()) / 2 / kSampleRate, level = Loudness(s);
		int top = 0, jump = 0;
		for (size_t i = 2; i < s.size(); ++i) { top = std::max(top, std::abs(static_cast<int>(s[i]))); jump = std::max(jump, std::abs(s[i] - s[i - 2])); }
		const int seam = std::max(std::abs(s[0] - s[s.size() - 2]), std::abs(s[1] - s[s.size() - 1]));
		bool silent = false; // aucun trou de plus d'une seconde
		for (size_t i = 0; i + 2 * kSampleRate < s.size(); i += 2 * kSampleRate) silent |= Loudness({s.begin() + static_cast<std::ptrdiff_t>(i), s.begin() + static_cast<std::ptrdiff_t>(i) + 2 * kSampleRate}) < .01f;
		if (seconds < 40 || seconds > 120 || level < .1f || level > .15f || top > 31000 || seam > jump || silent) { ++failures; std::printf("ECHEC morceau %s : %.0f s, niveau %.3f, crête %d, raccord %d/%d, silence %d\n", t->key.c_str(), static_cast<double>(seconds), static_cast<double>(level), top, seam, jump, silent); }
	}
}
static void TheMixerBehaves()
{
	const auto tone = [](const char* key, int16_t value) { auto t = std::make_shared<Track>(); t->key = key; t->samples.assign(9600, value); return t; };
	std::vector<int16_t> out(2 * kSampleRate);
	Mixer m;
	m.Mix(out.data(), kSampleRate);
	EXPECT(Loudness(out) == 0); // rien à jouer : silence, pas de bruit
	m.SetVolumes(1, 1, 1);
	m.SetTrack(tone("a", 8000));
	for (int i = 0; i < 2; ++i) m.Mix(out.data(), kSampleRate);
	EXPECT(std::abs(out.back() - 7800) < 100);
	m.SetTrack(tone("b", -8000));
	m.Mix(out.data(), 4800);
	EXPECT(out[9599] > 0); // le morceau précédent s'efface progressivement
	for (int i = 0; i < 2; ++i) m.Mix(out.data(), kSampleRate);
	EXPECT(std::abs(out.back() + 7800) < 100);
	m.SetVolumes(0, 1, 1);
	for (int i = 0; i < 2; ++i) m.Mix(out.data(), kSampleRate);
	EXPECT(Loudness(out) < .001f);

	m.SetBank(MakeSoundBank());
	m.Play({Sfx::Blast, 1});
	m.Play({Sfx::Blast, 1});
	EXPECT(m.Voices() == 1); // deux explosions simultanées n'en font qu'une
	m.Mix(out.data(), kSampleRate);
	EXPECT(Loudness(out) > .02f);
	EXPECT(m.Voices() == 0);
	m.SetVolumes(0, 0, 1);
	m.Play({Sfx::Blast, 1});
	m.Mix(out.data(), kSampleRate);
	EXPECT(Loudness(out) < .001f);

	// Tout à la fois, pendant qu'un autre fil déclenche des sons : jamais de saturation ni d'accès concurrent.
	m.SetVolumes(1, 1, 1);
	m.SetTrack(tone("c", 20000));
	std::thread game([&m, &tone] { for (int i = 0; i < 3000; ++i) { m.Play({static_cast<Sfx>(i % static_cast<int>(Sfx::Count)), 1}); if (i % 500 == 0) m.SetTrack(tone("d", 20000)); } });
	int top = 0;
	for (int i = 0; i < 300; ++i) { m.Mix(out.data(), 512); for (size_t k = 0; k < 1024; ++k) top = std::max(top, std::abs(static_cast<int>(out[k]))); m.Play({static_cast<Sfx>(i % static_cast<int>(Sfx::Count)), 1}); }
	game.join();
	EXPECT(top > 20000 && top <= 32000);
	EXPECT(m.Voices() <= 24);
}
static void FightsMakeNoise()
{
	// Chaque arme s'entend, et une partie complète emploie toute la palette du combat.
	std::set<Sfx> heard;
	Profile p = NewProfile();
	for (const Hero& h : content.heroes)
	{
		p.unlocked.insert(h.id);
		Battle b(content, p, h, content.worlds[static_cast<size_t>(&h - content.heroes.data())], 5);
		std::set<Sfx> now;
		for (int i = 0; i < 60 * 60 * 3 && b.phase != Phase::Over; ++i)
		{
			if (b.phase == Phase::Choosing) b.Choose(0);
			if (b.phase == Phase::Merchant) b.LeaveMerchant();
			b.hero.hp = b.hero.maxHp;
			BattleInput in = Bot(b);
			in.dash = i % 300 == 0;
			b.Tick(1.f / 60, in);
			for (const SoundCue& s : b.TakeSounds()) { now.insert(s.sound); EXPECT(s.volume > 0 && s.volume <= 1); }
		}
		if (!now.count(SoundOf(h.weapon)) && h.weapon.pattern != Pattern::Summon) { ++failures; std::printf("ECHEC %s : arme muette\n", h.id.c_str()); }
		heard.insert(now.begin(), now.end());
	}
	for (const Sfx s : {Sfx::Hit, Sfx::Crit, Sfx::Kill, Sfx::BossKill, Sfx::Blast, Sfx::EnemyShot, Sfx::Dash, Sfx::Coin, Sfx::Loot, Sfx::Rare}) if (!heard.count(s)) { ++failures; std::printf("ECHEC : bruit %d jamais entendu\n", static_cast<int>(s)); }
}
static void NothingIsBuiltDuringTheFight()
{
	// Créatures et butin d'un monde sont préparés avant la première vague.
	for (const World& w : content.worlds)
	{
		Profile p = NewProfile();
		SceneBuilder scene;
		const std::vector<const Mesh*> list = scene.Preload(w, content);
		const std::set<const Mesh*> ready(list.begin(), list.end());
		EXPECT(ready.size() == 8 + 24);
		Battle b(content, p, content.heroes[0], w, 3);
		for (int i = 0; i < 60 * 60; ++i)
		{
			if (b.phase == Phase::Choosing) b.Choose(0);
			if (b.phase == Phase::Merchant) b.LeaveMerchant();
			b.hero.hp = b.hero.maxHp;
			b.Tick(1.f / 60, Bot(b));
			if (i % 20) continue;
			std::vector<SceneItem> items;
			scene.Battle(b, items);
			for (const SceneItem& x : items) if ((x.id >> 40 == 2 || x.id >> 40 == 9) && !ready.count(x.mesh)) { EXPECT(!"modèle non préparé"); return; }
		}
	}
}
static void VolumesAreSaved()
{
	Profile p = NewProfile(), q;
	p.musicVolume = .2f; p.soundVolume = 0; p.quality = 1;
	EXPECT(q.Load(p.Save(), content) && std::fabs(q.musicVolume - .2f) < 1e-4f && q.soundVolume == 0 && q.quality == 1);
	std::string old = p.Save();
	for (const char* key : {"\"music\"", "\"sounds\""}) old.replace(old.find(key), 3, "\"zz"); // sauvegarde d'avant les sons
	Profile r;
	EXPECT(r.Load(old, content) && r.musicVolume == Profile().musicVolume && r.soundVolume == Profile().soundVolume);
}

int main()
{
	content.Load(ReadData);
	struct { const char* name; void (*run)(); } tests[] = {
		{"contenu conforme au cahier des charges", ContentMatchesTheBrief}, {"tout est déblocable", EverythingCanBeUnlocked},
		{"armes plafonnées sans évolution", WeaponsStopAtTheirCapUntilEvolved}, {"héros : évolution automatique", HeroesEvolveAlone},
		{"arbres de compétences", SkillTreesWork}, {"boutique", ShopWorks}, {"mode créatif", CreativeWorldsRespectTheLimits},
		{"sauvegarde", SaveRoundTrips}, {"taux de drop", DropRatesAreRight}, {"vagues et boss", WavesAndBosses},
		{"toutes les armes tuent", EveryWeaponKills}, {"tous les mondes se jouent", EveryWorldRuns},
		{"bruitages propres", SoundsAreClean}, {"une musique par monde", EveryWorldHasItsMusic}, {"mélangeur", TheMixerBehaves},
		{"les combats s'entendent", FightsMakeNoise}, {"options enregistrées", VolumesAreSaved}, {"modèles préparés avant le combat", NothingIsBuiltDuringTheFight}};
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
