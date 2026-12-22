#include "RsContent.h"
#include "RsLowPoly.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace rs
{
namespace
{
const char* const kStatIds[] = {"damage", "attack_speed", "max_hp", "armor", "regen", "move_speed", "crit_chance", "crit_damage", "area", "projectiles", "lifesteal", "pickup", "gold", "xp", "dodge", "unique_damage", "boss_damage", "thorns", "duration", "revive"};
const char* const kParamIds[] = {"damage", "cooldown", "range", "speed", "radius", "duration", "count", "pierce", "arc", "chain", "burn", "poison", "slow", "stun", "knockback", "splash", "split", "leech", "pull", "crit", "homing"};
const char* const kPatternIds[] = {"projectile", "boomerang", "arc", "orbit", "nova", "zone", "chain", "strike", "beam", "summon", "turret", "trap"};
const char* const kBehaviorIds[] = {"chaser", "swarm", "tank", "ranged", "charger", "exploder", "teleporter", "boss"};
const char* const kAttackIds[] = {"slam", "radial", "charge", "summon", "spiral", "rain"};
const char* const kRarityIds[] = {"commun", "rare", "ultra"};
static_assert(sizeof(kStatIds) / sizeof(*kStatIds) == static_cast<size_t>(Stat::Count), "noms de stats");
static_assert(sizeof(kParamIds) / sizeof(*kParamIds) == static_cast<size_t>(Param::Total), "noms de paramètres");

template <size_t N>
int IndexOf(const char* const (&names)[N], const std::string& s)
{
	for (size_t i = 0; i < N; ++i) if (s == names[i]) return static_cast<int>(i);
	return -1;
}

using Errors = std::vector<std::string>;
void Report(Errors* errors, const std::string& message) { if (errors) errors->push_back(message); }

template <typename Block, size_t N>
void ReadBlock(const JsonValue& j, const char* const (&names)[N], Block& out, Errors* errors, const std::string& where)
{
	for (const auto& f : j.Fields())
	{
		const int i = IndexOf(names, f.first);
		if (i < 0) Report(errors, where + " : champ inconnu " + f.first);
		else out.v[static_cast<size_t>(i)] = f.second.F();
	}
}
ParamMods ReadMods(const JsonValue& j, Errors* errors, const std::string& where)
{
	ParamMods m;
	ReadBlock(j["add"], kParamIds, m.add, errors, where);
	ReadBlock(j["mul"], kParamIds, m.mul, errors, where);
	return m;
}
Condition ReadCondition(const JsonValue& j)
{
	Condition c;
	c.type = j["type"].S();
	c.target = j["target"].S();
	c.value = j["value"].I();
	return c;
}
Weapon ReadWeapon(const JsonValue& j, Errors* errors)
{
	Weapon w;
	w.id = j["id"].S(); w.name = j["name"].S(); w.type = j["type"].S(); w.model = j["model"].S(); w.description = j["description"].S();
	const int p = IndexOf(kPatternIds, j["pattern"].S());
	if (p < 0) Report(errors, w.id + " : motif inconnu");
	else w.pattern = static_cast<Pattern>(p);
	ReadBlock(j["base"], kParamIds, w.base, errors, w.id);
	for (const auto& e : j["evolutions"].Items())
	{
		WeaponEvolution ev;
		ev.name = e["name"].S();
		ev.color = ParseColor(e["color"].S());
		ev.mods = ReadMods(e, errors, w.id);
		ev.gold = e["cost"]["gold"].I();
		for (const auto& r : e["cost"]["resources"].Items()) ev.cost.push_back({r["id"].S(), r["count"].I()});
		w.evolutions.push_back(ev);
	}
	return w;
}
Monster ReadMonster(const JsonValue& j, Errors* errors)
{
	Monster m;
	m.id = j["id"].S(); m.name = j["name"].S(); m.body = j["body"].S();
	m.color1 = ParseColor(j["color1"].S()); m.color2 = ParseColor(j["color2"].S());
	m.size = Clamp(j["size"].F(1), .3f, 6.f);
	m.hp = std::max(1.f, j["hp"].F(10)); m.damage = std::max(0.f, j["damage"].F(5));
	m.speed = Clamp(j["speed"].F(200), 20.f, 900.f); m.xp = std::max(0.f, j["xp"].F(1)); m.gold = std::max(0, j["gold"].I(1));
	const int b = IndexOf(kBehaviorIds, j["behavior"].S());
	if (b < 0) Report(errors, m.id + " : comportement inconnu");
	else m.behavior = static_cast<Behavior>(b);
	for (const auto& a : j["attacks"].Items())
	{
		const int i = IndexOf(kAttackIds, a.S());
		if (i < 0) Report(errors, m.id + " : attaque inconnue " + a.S());
		else m.attacks.push_back(static_cast<Attack>(i));
	}
	const auto& r = j["resources"].Items();
	if (r.size() != 3) Report(errors, m.id + " : il faut 3 ressources");
	for (size_t i = 0; i < 3 && i < r.size(); ++i) m.resources[i] = r[i].S();
	return m;
}
std::string ColorText(uint32_t c)
{
	char buf[8];
	std::snprintf(buf, sizeof(buf), "#%06x", c & 0xffffffu);
	return buf;
}
JsonValue WriteMonster(const Monster& m)
{
	JsonValue j = JsonValue::MakeObject();
	j.Set("id", m.id); j.Set("name", m.name); j.Set("body", m.body);
	j.Set("color1", ColorText(m.color1)); j.Set("color2", ColorText(m.color2));
	j.Set("size", m.size); j.Set("hp", m.hp); j.Set("damage", m.damage); j.Set("speed", m.speed); j.Set("xp", m.xp); j.Set("gold", m.gold);
	j.Set("behavior", BehaviorId(m.behavior));
	JsonValue attacks = JsonValue::MakeArray();
	for (const Attack a : m.attacks) attacks.Push(AttackId(a));
	j.Set("attacks", attacks);
	JsonValue res = JsonValue::MakeArray();
	for (const auto& r : m.resources) res.Push(r);
	j.Set("resources", res);
	return j;
}
std::string Short(float v)
{
	char buf[24];
	std::snprintf(buf, sizeof(buf), "%.2f", static_cast<double>(v));
	std::string s(buf);
	while (s.back() == '0') s.pop_back();
	if (s.back() == '.') s.pop_back();
	return s;
}
std::string Signed(float v, bool percent)
{
	return std::string(v >= 0 ? "+" : "") + Short(percent ? v * 100 : v) + (percent ? " %" : "");
}
void Join(std::string& out, const std::string& part) { if (!out.empty()) out += ", "; out += part; }

template <typename T>
const T* FindIn(const std::vector<T>& list, const std::string& id)
{
	for (const T& t : list) if (t.id == id) return &t;
	return nullptr;
}
}

uint32_t ParseColor(const std::string& hex)
{
	return hex.size() == 7 ? static_cast<uint32_t>(std::strtoul(hex.c_str() + 1, nullptr, 16)) : 0xff00ffu;
}
const char* BehaviorId(Behavior b) { return b == Behavior::Invalid ? "chaser" : kBehaviorIds[static_cast<int>(b)]; }
const char* AttackId(Attack a) { return a == Attack::Invalid ? "slam" : kAttackIds[static_cast<int>(a)]; }

bool Flies(const std::string& body)
{
	for (const char* b : {"bat", "bird", "mosquito", "ghost", "jellyfish", "eye", "drone"}) if (body == b) return true;
	return false;
}
const char* Content::StatId(Stat s) { return kStatIds[static_cast<size_t>(s)]; }
const char* Content::ParamId(Param p) { return kParamIds[static_cast<size_t>(p)]; }
std::string Content::SymbolOf(const StatBlock& s, const ParamMods* weapon)
{
	if (weapon) for (size_t i = 0; i < weapon->add.v.size(); ++i) if (weapon->add.v[i] != 0 || weapon->mul.v[i] != 1) return kParamIds[i];
	for (size_t i = 0; i < s.v.size(); ++i) if (s.v[i] != 0) return kStatIds[i];
	return {};
}

float PropRadius(const std::string& kind)
{
	static const std::map<std::string, float> radii = {
		{"pine", 45.f}, {"oak", 50.f}, {"rock", 75.f}, {"stump", 40.f}, {"cactus", 40.f}, {"sandstone", 90.f}, {"obelisk", 60.f}, {"snowpine", 45.f},
		{"icecrystal", 60.f}, {"snowman", 55.f}, {"deadtree", 40.f}, {"giantmushroom", 45.f}, {"lavarock", 80.f}, {"vent", 80.f}, {"obsidian", 60.f},
		{"tombstone", 45.f}, {"pillar", 50.f}, {"lantern", 20.f}, {"coral", 55.f}, {"shell", 60.f}, {"gear", 65.f}, {"pipe", 60.f}, {"crate", 60.f},
		{"chimney", 65.f}, {"crystal", 60.f}, {"stalagmite", 50.f}, {"asteroid", 80.f}, {"portal", 90.f}};
	const auto it = radii.find(kind);
	return it == radii.end() ? 0.f : it->second;
}

void ParamMods::ApplyTo(ParamBlock& p, int times) const
{
	for (size_t i = 0; i < p.v.size(); ++i) p.v[i] = p.v[i] * std::pow(mul.v[i], static_cast<float>(times)) + add.v[i] * static_cast<float>(times);
}
ParamBlock Weapon::At(int evolution) const
{
	ParamBlock p = base;
	for (int i = 0; i <= evolution && i < static_cast<int>(evolutions.size()); ++i) evolutions[static_cast<size_t>(i)].mods.ApplyTo(p);
	return p;
}
const SkillNode* Hero::FindNode(const std::string& key) const { return FindIn(tree, key); }
const Skin* Hero::FindSkin(const std::string& key) const { return FindIn(skins, key); }

std::vector<PlacedProp> World::Layout() const
{
	if (custom || props.empty()) return placed;
	std::vector<PlacedProp> out;
	float total = 0;
	for (const Prop& p : props) total += p.weight;
	Rng rng(seed);
	for (int tries = 0; tries < propCount * 8 && static_cast<int>(out.size()) < propCount; ++tries)
	{
		const Vec2 pos = Vec2::FromAngle(rng.Range(0, 2 * kPi)) * (kArenaRadius * std::sqrt(rng.Range(.03f, .95f)));
		float pick = rng.Unit() * total;
		size_t k = 0;
		while (k + 1 < props.size() && pick >= props[k].weight) pick -= props[k++].weight;
		const float yaw = rng.Range(0, 2 * kPi), scale = rng.Range(.8f, 1.35f);
		bool ok = pos.Len() > 420;
		for (const PlacedProp& o : out) ok = ok && (o.pos - pos).Len() > 230;
		if (ok) out.push_back({props[k].kind, pos, yaw, scale});
	}
	return out;
}

World ReadWorld(const JsonValue& j, std::vector<std::string>* errors)
{
	World w;
	w.id = j["id"].S(); w.name = j["name"].S(); w.description = j["description"].S();
	const auto& g = j["ground"].Items();
	for (size_t i = 0; i < 3 && i < g.size(); ++i) w.ground[i] = ParseColor(g[i].S());
	w.fog = ParseColor(j["fog"].S()); w.light = ParseColor(j["light"].S());
	w.seed = static_cast<uint64_t>(std::max(0, j["seed"].I(1)));
	w.propCount = j["propCount"].I();
	w.custom = j["custom"].B();
	w.unlock = ReadCondition(j["unlock"]);
	for (const auto& p : j["props"].Items()) w.props.push_back({p["kind"].S(), p["weight"].F(1)});
	for (const auto& p : j["placed"].Items())
		w.placed.push_back({p["kind"].S(), {p["x"].F(), p["y"].F()}, p["yaw"].F(), Clamp(p["scale"].F(1), .3f, 4.f)});
	for (const auto& m : j["monsters"].Items()) if (w.monsters.size() < kMaxMonsters) w.monsters.push_back(ReadMonster(m, errors));
	for (const auto& m : j["bosses"].Items()) if (w.bosses.size() < kMaxBosses) w.bosses.push_back(ReadMonster(m, errors));
	return w;
}

JsonValue WriteWorld(const World& w)
{
	JsonValue j = JsonValue::MakeObject();
	j.Set("id", w.id); j.Set("name", w.name); j.Set("description", w.description);
	JsonValue ground = JsonValue::MakeArray();
	for (const uint32_t c : w.ground) ground.Push(ColorText(c));
	j.Set("ground", ground); j.Set("fog", ColorText(w.fog)); j.Set("light", ColorText(w.light));
	j.Set("seed", static_cast<double>(w.seed)); j.Set("propCount", w.propCount); j.Set("custom", w.custom);
	JsonValue placed = JsonValue::MakeArray();
	for (const PlacedProp& p : w.placed)
	{
		JsonValue o = JsonValue::MakeObject();
		o.Set("kind", p.kind); o.Set("x", p.pos.x); o.Set("y", p.pos.y); o.Set("yaw", p.yaw); o.Set("scale", p.scale);
		placed.Push(o);
	}
	j.Set("placed", placed);
	JsonValue monsters = JsonValue::MakeArray(), bosses = JsonValue::MakeArray();
	for (const Monster& m : w.monsters) monsters.Push(WriteMonster(m));
	for (const Monster& m : w.bosses) bosses.Push(WriteMonster(m));
	j.Set("monsters", monsters); j.Set("bosses", bosses);
	return j;
}

bool Content::Load(const std::function<std::string(const char*)>& readFile)
{
	*this = Content();
	std::map<std::string, JsonValue> files; // garde les documents en vie pendant les parcours ci-dessous
	const auto open = [&](const char* name) -> const JsonValue&
	{
		JsonValue& j = files[name];
		std::string error;
		if (!JsonValue::Parse(readFile(name), j, error)) errors.push_back(std::string(name) + ".json : " + error);
		return j;
	};
	for (const auto& j : open("worlds").Items()) worlds.push_back(ReadWorld(j, &errors));
	for (const auto& j : open("weapons").Items()) weapons.push_back(ReadWeapon(j, &errors));
	for (const auto& j : open("resources").Items())
	{
		Resource r{j["id"].S(), j["name"].S(), j["source"].S(), j["world"].S(), j["shape"].S(), IndexOf(kRarityIds, j["rarity"].S()), ParseColor(j["color"].S())};
		if (const Monster* m = FindMonster(r.source)) r.second = m->color2 == r.color ? m->color1 : m->color2;
		resources.push_back(r);
	}
	for (const auto& j : open("accessories").Items())
	{
		Accessory a;
		a.id = j["id"].S(); a.name = j["name"].S(); a.slot = j["slot"].S(); a.model = j["model"].S();
		a.color = ParseColor(j["color"].S()); a.price = j["price"].I();
		ReadBlock(j["stats"], kStatIds, a.stats, &errors, a.id);
		accessories.push_back(a);
	}
	for (const auto& j : open("boons").Items())
	{
		Boon b;
		b.id = j["id"].S(); b.name = j["name"].S();
		ReadBlock(j["stats"], kStatIds, b.stats, &errors, b.id);
		boons.push_back(b);
	}
	for (const auto& j : open("heroes").Items())
	{
		Hero h;
		h.id = j["id"].S(); h.name = j["name"].S(); h.title = j["title"].S(); h.description = j["description"].S(); h.head = j["head"].S();
		h.hp = j["hp"].F(100); h.speed = j["speed"].F(400); h.armor = j["armor"].F();
		h.unlock = ReadCondition(j["unlock"]);
		h.weapon = ReadWeapon(j["weapon"], &errors);
		for (const auto& e : j["evolutions"].Items())
		{
			HeroEvolution ev;
			ev.name = e["name"].S();
			ReadBlock(e["stats"], kStatIds, ev.stats, &errors, h.id);
			h.evolutions.push_back(ev);
		}
		for (const auto& s : j["skins"].Items())
		{
			Skin k;
			k.id = s["id"].S(); k.name = s["name"].S(); k.feature = s["feature"].S(); k.unlock = ReadCondition(s["unlock"]);
			const auto& c = s["colors"].Items();
			for (size_t i = 0; i < 4 && i < c.size(); ++i) k.colors[i] = ParseColor(c[i].S());
			h.skins.push_back(k);
		}
		for (const auto& b : j["branches"].Items()) h.branches.push_back(b.S());
		for (const auto& n : j["tree"].Items())
		{
			SkillNode node;
			node.id = n["id"].S(); node.name = n["name"].S(); node.branch = n["branch"].I(); node.tier = n["tier"].I();
			node.maxRank = n["maxRank"].I(1); node.cost = n["cost"].I(1); node.requiresAny = n["requiresAny"].B();
			for (const auto& r : n["requires"].Items()) node.needs.push_back(r.S());
			ReadBlock(n["stats"], kStatIds, node.stats, &errors, node.id);
			node.weapon = ReadMods(n["weapon"], &errors, node.id);
			h.tree.push_back(node);
		}
		heroes.push_back(h);
	}
	const JsonValue& labels = open("labels");
	for (const auto& f : labels["stats"].Fields())
	{
		const int i = IndexOf(kStatIds, f.first);
		if (i >= 0) statLabels[static_cast<size_t>(i)] = {f.second["name"].S(), f.second["percent"].Num() != 0};
	}
	for (const auto& f : labels["params"].Fields())
	{
		const int i = IndexOf(kParamIds, f.first);
		if (i >= 0) paramLabels[static_cast<size_t>(i)] = {f.second["name"].S(), f.second["percent"].Num() != 0};
	}
	for (const auto& f : labels["conditions"].Fields()) conditionLabels[f.first] = f.second.S();
	CheckRules();
	return errors.empty();
}

void Content::CheckCondition(const Condition& c, const std::string& where)
{
	if (c.Free()) return;
	const auto label = conditionLabels.find(c.type);
	if (label == conditionLabels.end()) errors.push_back(where + " : condition inconnue " + c.type);
	else if (label->second.find("{t}") != std::string::npos && TargetName(c).empty()) errors.push_back(where + " : cible inconnue " + c.target);
	if (c.value <= 0) errors.push_back(where + " : valeur de condition invalide");
}

/** Les contraintes du cahier des charges, vérifiées à chaque chargement. */
void Content::CheckRules()
{
	const auto expect = [this](bool ok, const std::string& message) { if (!ok) errors.push_back(message); };
	std::set<std::string> ids, evolutionNames, usedResources;
	const auto unique = [&](const std::string& id) { expect(!id.empty() && ids.insert(id).second, "identifiant vide ou en double : " + id); };
	const auto weaponRules = [&](const Weapon& w)
	{
		unique(w.id);
		expect(w.evolutions.size() == kEvolutions, w.id + " : 5 évolutions attendues");
		for (size_t i = 0; i < w.evolutions.size(); ++i)
		{
			expect(evolutionNames.insert(w.evolutions[i].name).second, w.id + " : évolution en double " + w.evolutions[i].name);
			for (size_t k = 0; k < i; ++k) expect(!(w.evolutions[i].mods == w.evolutions[k].mods), w.id + " : deux évolutions identiques");
		}
	};
	expect(heroes.size() == 10, "10 héros attendus");
	expect(weapons.size() == 20, "20 armes ou sorts communs attendus");
	expect(worlds.size() == 10, "10 mondes attendus");
	int freeHeroes = 0, freeWorlds = 0;
	const auto known = [](const std::vector<std::string>& names, const std::string& name) { return std::find(names.begin(), names.end(), name) != names.end(); };
	for (const Resource& r : resources) { unique(r.id); expect(r.rarity >= 0, r.id + " : rareté inconnue"); expect(known(models::ItemShapes(), r.shape), r.id + " : forme inconnue " + r.shape); }
	for (const Weapon& w : weapons)
	{
		weaponRules(w);
		for (size_t i = 1; i < w.evolutions.size(); ++i)
		{
			expect(w.evolutions[i].gold > 0 && !w.evolutions[i].cost.empty(), w.id + " : coût d'évolution manquant");
			for (const ResourceCost& c : w.evolutions[i].cost) expect(FindResource(c.id) && c.count > 0, w.id + " : ressource inconnue " + c.id);
		}
	}
	for (const Hero& h : heroes)
	{
		unique(h.id);
		weaponRules(h.weapon);
		freeHeroes += h.unlock.Free();
		CheckCondition(h.unlock, h.id);
		expect(h.evolutions.size() == kEvolutions, h.id + " : 5 évolutions attendues");
		expect(h.skins.size() == 10, h.id + " : 10 skins attendus");
		expect(h.branches.size() == 3 && !h.tree.empty(), h.id + " : arbre de compétences incomplet");
		for (size_t i = 0; i < h.skins.size(); ++i)
		{
			unique(h.skins[i].id);
			CheckCondition(h.skins[i].unlock, h.skins[i].id);
			expect(h.skins[i].unlock.Free() == (i == 0), h.skins[i].id + " : seul le premier skin est offert");
		}
		for (const SkillNode& n : h.tree)
		{
			unique(n.id);
			for (const auto& r : n.needs) expect(h.FindNode(r) != nullptr, n.id + " : prérequis inconnu " + r);
		}
	}
	for (const World& w : worlds)
	{
		unique(w.id);
		freeWorlds += w.unlock.Free();
		CheckCondition(w.unlock, w.id);
		expect(w.monsters.size() == kMaxMonsters && w.bosses.size() == kMaxBosses, w.id + " : 5 monstres et 3 boss attendus");
		const auto creature = [&](const Monster& m, bool boss)
		{
			unique(m.id);
			expect(known(models::CreatureBodies(), m.body), m.id + " : corps inconnu " + m.body);
			expect(m.IsBoss() == boss && (!boss || !m.attacks.empty()), m.id + " : comportement incohérent");
			for (int i = 0; i < 3; ++i)
			{
				const Resource* r = FindResource(m.resources[static_cast<size_t>(i)]);
				expect(r && r->rarity == i, m.id + " : ressource absente ou de mauvaise rareté");
				expect(usedResources.insert(m.resources[static_cast<size_t>(i)]).second, m.id + " : ressource partagée");
			}
		};
		for (const Monster& m : w.monsters) creature(m, false);
		for (const Monster& m : w.bosses) creature(m, true);
	}
	for (const Accessory& a : accessories) { unique(a.id); expect(a.price > 0, a.id + " : prix manquant"); }
	for (const Boon& b : boons) unique(b.id);
	expect(freeHeroes == 1, "un seul héros de base attendu");
	expect(freeWorlds == 1, "un seul monde de base attendu");
}

const Hero* Content::FindHero(const std::string& id) const { return FindIn(heroes, id); }
const World* Content::FindWorld(const std::string& id) const { return FindIn(worlds, id); }
const Resource* Content::FindResource(const std::string& id) const { return FindIn(resources, id); }
const Accessory* Content::FindAccessory(const std::string& id) const { return FindIn(accessories, id); }
const Weapon* Content::FindWeapon(const std::string& id) const
{
	if (const Weapon* w = FindIn(weapons, id)) return w;
	for (const Hero& h : heroes) if (h.weapon.id == id) return &h.weapon;
	return nullptr;
}
const Monster* Content::FindMonster(const std::string& id) const
{
	for (const World& w : worlds)
	{
		if (const Monster* m = FindIn(w.monsters, id)) return m;
		if (const Monster* m = FindIn(w.bosses, id)) return m;
	}
	return nullptr;
}
std::vector<std::string> Content::PropKinds() const
{
	std::vector<std::string> out;
	for (const World& w : worlds)
		for (const Prop& p : w.props)
			if (std::find(out.begin(), out.end(), p.kind) == out.end()) out.push_back(p.kind);
	return out;
}

std::string Content::Describe(const StatBlock& s) const
{
	std::string out;
	for (size_t i = 0; i < s.v.size(); ++i)
		if (s.v[i] != 0) Join(out, Signed(s.v[i], statLabels[i].percent) + " " + statLabels[i].name);
	return out;
}
std::string Content::Describe(const ParamMods& m) const
{
	std::string out;
	for (size_t i = 0; i < m.add.v.size(); ++i)
	{
		if (m.mul.v[i] != 1.f) Join(out, Signed(m.mul.v[i] - 1.f, true) + " " + paramLabels[i].name);
		if (m.add.v[i] != 0.f)
			Join(out, i == static_cast<size_t>(Param::Homing) ? paramLabels[i].name : Signed(m.add.v[i], paramLabels[i].percent) + " " + paramLabels[i].name);
	}
	return out;
}
std::string Content::TargetName(const Condition& c) const
{
	if (const Hero* h = FindHero(c.target)) return h->name;
	if (const World* w = FindWorld(c.target)) return w->name;
	if (const Weapon* w = FindWeapon(c.target)) return w->name;
	if (const Monster* m = FindMonster(c.target)) return m->name;
	return {};
}
std::string Content::Describe(const Condition& c) const
{
	const auto it = conditionLabels.find(c.type);
	if (it == conditionLabels.end()) return {};
	std::string s = it->second;
	const auto replace = [&s](const char* key, const std::string& with)
	{
		const size_t at = s.find(key);
		if (at != std::string::npos) s.replace(at, 3, with);
	};
	replace("{n}", std::to_string(c.value));
	replace("{t}", TargetName(c));
	return s;
}
}
