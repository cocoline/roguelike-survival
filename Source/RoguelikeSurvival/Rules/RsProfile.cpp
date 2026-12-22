#include "RsProfile.h"

namespace rs
{
double HeroXpToNext(int level) { return 14.0 + 7.0 * std::pow(static_cast<double>(level), 1.45); }
double WeaponXpToNext(int level) { return 8.0 + 3.0 * std::pow(static_cast<double>(level), 1.4); }

void Profile::Prepare(const Content& content)
{
	for (const Hero& h : content.heroes)
	{
		HeroProgress& p = heroes[h.id];
		if (h.unlock.Free()) unlocked.insert(h.id);
		for (const Skin& s : h.skins) if (s.unlock.Free()) unlocked.insert(s.id);
		if (!h.FindSkin(p.skin) || !IsUnlocked(p.skin)) p.skin = h.skins.empty() ? std::string() : h.skins.front().id;
	}
	for (const Weapon& w : content.weapons) weapons[w.id];
	for (const World& w : content.worlds) if (w.unlock.Free()) unlocked.insert(w.id);
	if (!content.FindHero(selectedHero) || !IsUnlocked(selectedHero))
		for (const Hero& h : content.heroes) if (h.unlock.Free()) selectedHero = h.id;
	if (!FindCustomWorld(selectedWorld) && !(content.FindWorld(selectedWorld) && IsUnlocked(selectedWorld)))
		for (const World& w : content.worlds) if (w.unlock.Free()) selectedWorld = w.id;
}

std::string Profile::Save() const
{
	JsonValue j = JsonValue::MakeObject();
	j.Set("version", 1);
	j.Set("gold", gold);
	j.Set("hero", selectedHero);
	j.Set("world", selectedWorld);
	j.Set("music", static_cast<double>(musicVolume));
	j.Set("sounds", static_cast<double>(soundVolume));
	j.Set("quality", quality);
	JsonValue res = JsonValue::MakeObject(), hs = JsonValue::MakeObject(), ws = JsonValue::MakeObject(), cs = JsonValue::MakeObject();
	for (const auto& r : resources) res.Set(r.first, r.second);
	for (const auto& h : heroes)
	{
		JsonValue o = JsonValue::MakeObject(), sk = JsonValue::MakeObject(), eq = JsonValue::MakeObject();
		o.Set("level", h.second.level); o.Set("xp", h.second.xp); o.Set("skin", h.second.skin);
		for (const auto& s : h.second.skills) sk.Set(s.first, s.second);
		for (const auto& e : h.second.equipment) eq.Set(e.first, e.second);
		o.Set("skills", sk); o.Set("equipment", eq);
		hs.Set(h.first, o);
	}
	for (const auto& w : weapons)
	{
		JsonValue o = JsonValue::MakeObject();
		o.Set("level", w.second.level); o.Set("xp", w.second.xp); o.Set("evolution", w.second.evolution);
		ws.Set(w.first, o);
	}
	for (const auto& c : counters) cs.Set(c.first, c.second);
	JsonValue un = JsonValue::MakeArray(), ac = JsonValue::MakeArray(), cw = JsonValue::MakeArray();
	for (const auto& u : unlocked) un.Push(u);
	for (const auto& a : accessories) ac.Push(a);
	for (const World& w : customWorlds) cw.Push(WriteWorld(w));
	j.Set("resources", res); j.Set("heroes", hs); j.Set("weapons", ws); j.Set("counters", cs);
	j.Set("unlocked", un); j.Set("accessories", ac); j.Set("customWorlds", cw);
	return j.Dump();
}

bool Profile::Load(const std::string& text, const Content& content)
{
	JsonValue j;
	std::string error;
	if (!JsonValue::Parse(text, j, error) || !j.IsObject() || !j.Has("version")) return false;
	*this = Profile();
	gold = std::max(0.0, j["gold"].Num());
	selectedHero = j["hero"].S();
	selectedWorld = j["world"].S();
	if (j.Has("music")) musicVolume = Clamp(static_cast<float>(j["music"].Num()), 0, 1);
	if (j.Has("quality")) quality = std::clamp(j["quality"].I(), 0, 2);
	if (j.Has("sounds")) soundVolume = Clamp(static_cast<float>(j["sounds"].Num()), 0, 1);
	for (const auto& f : j["resources"].Fields()) if (content.FindResource(f.first)) resources[f.first] = std::max(0, f.second.I());
	for (const auto& u : j["unlocked"].Items()) unlocked.insert(u.S());
	for (const auto& a : j["accessories"].Items()) if (content.FindAccessory(a.S())) accessories.insert(a.S());
	for (const auto& f : j["counters"].Fields()) counters[f.first] = f.second.Num();
	for (const auto& f : j["heroes"].Fields())
	{
		const Hero* h = content.FindHero(f.first);
		if (!h) continue;
		HeroProgress& p = heroes[f.first];
		p.level = std::min(kMaxLevel, std::max(1, f.second["level"].I(1)));
		p.xp = std::max(0.0, f.second["xp"].Num());
		p.skin = f.second["skin"].S();
		for (const auto& s : f.second["skills"].Fields())
			if (const SkillNode* n = h->FindNode(s.first)) p.skills[s.first] = std::min(n->maxRank, std::max(0, s.second.I()));
		if (SkillPointsLeft(*h) < 0) p.skills.clear();
		for (const auto& e : f.second["equipment"].Fields())
		{
			const Accessory* a = content.FindAccessory(e.second.S());
			if (a && a->slot == e.first && accessories.count(a->id)) p.equipment[e.first] = a->id;
		}
	}
	for (const auto& f : j["weapons"].Fields())
	{
		if (!content.FindWeapon(f.first)) continue;
		WeaponProgress& p = weapons[f.first];
		p.evolution = std::min(kEvolutions - 1, std::max(0, f.second["evolution"].I()));
		p.level = std::min(p.Cap(), std::max(p.evolution * kLevelsPerEvolution, std::max(1, f.second["level"].I(1))));
		p.xp = std::max(0.0, f.second["xp"].Num());
	}
	for (const auto& w : j["customWorlds"].Items())
	{
		customWorlds.push_back(ReadWorld(w, nullptr));
		SanitizeCustomWorld(customWorlds.back(), content);
	}
	Prepare(content);
	return true;
}

double Profile::Counter(const std::string& key) const
{
	const auto it = counters.find(key);
	return it == counters.end() ? 0 : it->second;
}

double Profile::Progress(const Condition& c, const Content& content) const
{
	if (c.type == "hero_level" || c.type == "hero_evolution")
	{
		const auto it = heroes.find(c.target);
		if (it == heroes.end() || !IsUnlocked(c.target)) return 0;
		return c.type == "hero_level" ? it->second.level : it->second.Evolution() + 1;
	}
	if (c.type == "weapon_level")
	{
		const auto it = weapons.find(c.target);
		return it == weapons.end() ? 0 : it->second.level;
	}
	if (c.type == "accessories") return static_cast<double>(accessories.size());
	if (c.type == "worlds_unlocked")
	{
		int n = 0;
		for (const World& w : content.worlds) n += IsUnlocked(w.id);
		return n;
	}
	return Counter(c.target.empty() ? c.type : c.type + ":" + c.target);
}

std::vector<std::string> Profile::RefreshUnlocks(const Content& content)
{
	std::vector<std::string> news;
	// Appelé chaque seconde en combat : le libellé n'est composé que pour une vraie nouveauté.
	const auto consider = [&](const std::string& id, const Condition& c, const auto& label)
	{
		if (IsUnlocked(id) || Progress(c, content) < c.value) return;
		unlocked.insert(id);
		news.push_back(label());
	};
	for (const World& w : content.worlds) consider(w.id, w.unlock, [&] { return w.name; });
	for (const Hero& h : content.heroes)
	{
		consider(h.id, h.unlock, [&] { return h.name + " " + h.title; });
		for (const Skin& s : h.skins) consider(s.id, s.unlock, [&] { return h.name + " : " + s.name; });
	}
	return news;
}

int Profile::AddHeroXp(const std::string& hero, double xp)
{
	HeroProgress& p = heroes[hero];
	const int before = p.level;
	p.xp += xp;
	while (p.level < kMaxLevel && p.xp >= HeroXpToNext(p.level)) { p.xp -= HeroXpToNext(p.level); ++p.level; }
	if (p.level >= kMaxLevel) p.xp = 0;
	return p.level - before;
}
int Profile::AddWeaponXp(const std::string& weapon, double xp)
{
	WeaponProgress& p = weapons[weapon];
	if (p.Blocked()) return 0;
	const int before = p.level;
	p.xp += xp;
	while (!p.Blocked() && p.xp >= WeaponXpToNext(p.level)) { p.xp -= WeaponXpToNext(p.level); ++p.level; }
	if (p.Blocked()) p.xp = 0;
	return p.level - before;
}
void Profile::AddGold(double amount) { gold += amount; Count("gold_earned", amount); }
void Profile::AddResource(const Resource& r, int count)
{
	resources[r.id] += count;
	if (r.rarity == 2) Count("ultra_resources", count);
}

bool Profile::CanEvolve(const Weapon& w) const
{
	const auto it = weapons.find(w.id);
	if (it == weapons.end() || !it->second.Blocked() || it->second.evolution + 1 >= static_cast<int>(w.evolutions.size())) return false;
	const auto& next = w.evolutions[static_cast<size_t>(it->second.evolution + 1)];
	if (gold < next.gold) return false;
	for (const ResourceCost& c : next.cost)
	{
		const auto r = resources.find(c.id);
		if (r == resources.end() || r->second < c.count) return false;
	}
	return true;
}
bool Profile::Evolve(const Weapon& w)
{
	if (!CanEvolve(w)) return false;
	WeaponProgress& p = weapons[w.id];
	++p.evolution;
	const auto& paid = w.evolutions[static_cast<size_t>(p.evolution)];
	gold -= paid.gold;
	for (const ResourceCost& c : paid.cost) resources[c.id] -= c.count;
	Count("weapon_evolutions");
	return true;
}

int Profile::SkillRank(const std::string& hero, const std::string& node) const
{
	const auto h = heroes.find(hero);
	if (h == heroes.end()) return 0;
	const auto n = h->second.skills.find(node);
	return n == h->second.skills.end() ? 0 : n->second;
}
int Profile::SkillPointsLeft(const Hero& h) const
{
	const auto it = heroes.find(h.id);
	if (it == heroes.end()) return 0;
	int left = it->second.level - 1;
	for (const SkillNode& n : h.tree) left -= SkillRank(h.id, n.id) * n.cost;
	return left;
}
bool Profile::CanLearn(const Hero& h, const SkillNode& n) const
{
	if (SkillRank(h.id, n.id) >= n.maxRank || SkillPointsLeft(h) < n.cost) return false;
	if (n.needs.empty()) return true;
	// Un palier s'ouvre quand le précédent est à moitié rempli.
	size_t met = 0;
	for (const auto& id : n.needs)
	{
		const SkillNode* need = h.FindNode(id);
		if (need && SkillRank(h.id, id) * 2 >= need->maxRank) ++met;
	}
	return n.requiresAny ? met > 0 : met == n.needs.size();
}
bool Profile::Learn(const Hero& h, const SkillNode& n)
{
	if (!CanLearn(h, n)) return false;
	++heroes[h.id].skills[n.id];
	return true;
}
void Profile::ResetSkills(const Hero& h) { heroes[h.id].skills.clear(); }

bool Profile::Buy(const Accessory& a)
{
	if (accessories.count(a.id) || gold < a.price) return false;
	gold -= a.price;
	accessories.insert(a.id);
	return true;
}
bool Profile::ToggleEquip(const std::string& hero, const Accessory& a)
{
	if (!accessories.count(a.id)) return false;
	std::string& slot = heroes[hero].equipment[a.slot];
	slot = slot == a.id ? std::string() : a.id;
	return true;
}
bool Profile::SetSkin(const Hero& h, const Skin& s)
{
	if (!IsUnlocked(s.id) || !h.FindSkin(s.id)) return false;
	heroes[h.id].skin = s.id;
	return true;
}

StatBlock Profile::HeroStats(const Content& content, const Hero& h) const
{
	StatBlock s;
	const auto it = heroes.find(h.id);
	if (it == heroes.end()) return s;
	const HeroProgress& p = it->second;
	s[Stat::Damage] += .015f * static_cast<float>(p.level - 1);
	s[Stat::MaxHp] += .02f * static_cast<float>(p.level - 1);
	s[Stat::Armor] += h.armor;
	for (int i = 0; i <= p.Evolution() && i < static_cast<int>(h.evolutions.size()); ++i) s.Add(h.evolutions[static_cast<size_t>(i)].stats);
	for (const SkillNode& n : h.tree) s.Add(n.stats, static_cast<float>(SkillRank(h.id, n.id)));
	for (const auto& e : p.equipment) if (const Accessory* a = content.FindAccessory(e.second)) s.Add(a->stats);
	return s;
}
int Profile::WeaponLevel(const Weapon& w, const Hero& h) const
{
	if (w.id == h.weapon.id) { const auto it = heroes.find(h.id); return it == heroes.end() ? 1 : it->second.level; }
	const auto it = weapons.find(w.id);
	return it == weapons.end() ? 1 : it->second.level;
}
int Profile::WeaponEvolution(const Weapon& w, const Hero& h) const
{
	if (w.id == h.weapon.id) return (WeaponLevel(w, h) - 1) / kLevelsPerEvolution;
	const auto it = weapons.find(w.id);
	return it == weapons.end() ? 0 : it->second.evolution;
}
ParamBlock Profile::WeaponParams(const Weapon& w, const Hero& h) const
{
	ParamBlock p = w.At(WeaponEvolution(w, h));
	const float growth = 1.f + .03f * static_cast<float>(WeaponLevel(w, h) - 1);
	p[Param::Damage] *= growth;
	p[Param::Burn] *= growth;
	p[Param::Poison] *= growth;
	if (w.id == h.weapon.id)
		for (const SkillNode& n : h.tree)
			if (const int rank = SkillRank(h.id, n.id)) n.weapon.ApplyTo(p, rank);
	return p;
}

World& Profile::CreateWorld(const World& theme, const Content& content)
{
	World w = theme;
	Count("worlds_created");
	const std::string number = std::to_string(static_cast<int>(Counter("worlds_created")));
	w.custom = true;
	w.id = "custom_" + number;
	w.name = "Monde " + number;
	w.description = theme.name;
	w.unlock = Condition();
	w.placed.clear();
	w.monsters.clear();
	w.bosses.clear();
	if (!theme.monsters.empty()) w.monsters.push_back(MakeCustomMonster(theme.monsters.front(), 1));
	if (!theme.bosses.empty()) w.bosses.push_back(MakeCustomMonster(theme.bosses.front(), 1));
	SanitizeCustomWorld(w, content);
	customWorlds.push_back(w);
	return customWorlds.back();
}
World* Profile::FindCustomWorld(const std::string& id)
{
	for (World& w : customWorlds) if (w.id == id) return &w;
	return nullptr;
}
bool Profile::DeleteWorld(const std::string& id)
{
	for (size_t i = 0; i < customWorlds.size(); ++i)
		if (customWorlds[i].id == id) { customWorlds.erase(customWorlds.begin() + static_cast<std::ptrdiff_t>(i)); return true; }
	return false;
}

Monster MakeCustomMonster(const Monster& model, int number)
{
	Monster m = model;
	m.id = (model.IsBoss() ? "boss_" : "monstre_") + std::to_string(number);
	return m;
}

void SanitizeCustomWorld(World& w, const Content& content)
{
	w.custom = true;
	w.unlock = Condition();
	if (w.monsters.size() > kMaxMonsters) w.monsters.resize(kMaxMonsters);
	if (w.bosses.size() > kMaxBosses) w.bosses.resize(kMaxBosses);
	const auto fix = [&content](Monster& m, bool boss, size_t index)
	{
		m.id = (boss ? "boss_" : "monstre_") + std::to_string(index + 1);
		if (boss) m.behavior = Behavior::Boss;
		else if (m.IsBoss() || m.behavior == Behavior::Invalid) m.behavior = Behavior::Chaser;
		if (boss && m.attacks.empty()) m.attacks.push_back(Attack::Slam);
		if (!boss) m.attacks.clear();
		m.size = Clamp(m.size, boss ? 1.5f : .5f, boss ? 5.f : 2.5f);
		m.hp = Clamp(m.hp, boss ? 300.f : 5.f, boss ? 20000.f : 1500.f);
		m.damage = Clamp(m.damage, 3.f, 200.f);
		m.speed = Clamp(m.speed, 80.f, 500.f);
		// Récompenses déduites de la difficulté réelle : un monstre trivial ne rapporte presque rien.
		m.gold = static_cast<int>(boss ? 20 + std::pow(m.hp, .6f) : 1 + m.hp / 25);
		m.xp = boss ? 10 + std::pow(m.hp, .55f) : .5f + m.hp / 25;
		for (int i = 0; i < 3; ++i)
		{
			// La rareté de l'emplacement est imposée : c'est ce qui rend le taux de drop non modifiable.
			const Resource* r = content.FindResource(m.resources[static_cast<size_t>(i)]);
			if (r && r->rarity == i) continue;
			for (const Resource& o : content.resources) if (o.rarity == i) { m.resources[static_cast<size_t>(i)] = o.id; break; }
		}
	};
	for (size_t i = 0; i < w.monsters.size(); ++i) fix(w.monsters[i], false, i);
	for (size_t i = 0; i < w.bosses.size(); ++i) fix(w.bosses[i], true, i);
}
}
