#pragma once
#include "RsJson.h"
#include "RsMath.h"
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace rs
{
constexpr int kEvolutions = 5;
constexpr int kLevelsPerEvolution = 20;
constexpr int kMaxLevel = kEvolutions * kLevelsPerEvolution;
constexpr int kMaxMonsters = 5;
constexpr int kMaxBosses = 3;
constexpr int kCommonSlots = 4;
constexpr int kBossEvery = 5;
constexpr float kArenaRadius = 2600.f;
/** Commun, rare, ultra rare : constantes de compilation, donc jamais modifiables par le mode créatif. */
constexpr std::array<float, 3> kDropRates = {0.75f, 0.20f, 0.05f};

enum class Stat { Damage, AttackSpeed, MaxHp, Armor, Regen, MoveSpeed, CritChance, CritDamage, Area, Projectiles, Lifesteal, Pickup, Gold, Xp, Dodge, UniqueDamage, BossDamage, Thorns, Duration, Revive, Count };
enum class Param { Damage, Cooldown, Range, Speed, Radius, Duration, Count, Pierce, Arc, Chain, Burn, Poison, Slow, Stun, Knockback, Splash, Split, Leech, Pull, Crit, Homing, Total };
enum class Pattern { Projectile, Boomerang, Arc, Orbit, Nova, Zone, Chain, Strike, Beam, Summon, Turret, Trap, Invalid };
enum class Behavior { Chaser, Swarm, Tank, Ranged, Charger, Exploder, Teleporter, Boss, Invalid };
enum class Attack { Slam, Radial, Charge, Summon, Spiral, Rain, Invalid };

template <typename E, size_t N>
struct EnumBlock
{
	std::array<float, N> v{};
	float& operator[](E e) { return v[static_cast<size_t>(e)]; }
	float operator[](E e) const { return v[static_cast<size_t>(e)]; }
};
struct StatBlock : EnumBlock<Stat, static_cast<size_t>(Stat::Count)>
{
	void Add(const StatBlock& o, float times = 1) { for (size_t i = 0; i < v.size(); ++i) v[i] += o.v[i] * times; }
};
using ParamBlock = EnumBlock<Param, static_cast<size_t>(Param::Total)>;

struct ParamMods
{
	ParamBlock add;
	ParamBlock mul;
	ParamMods() { mul.v.fill(1.f); }
	void ApplyTo(ParamBlock& p, int times = 1) const;
	bool operator==(const ParamMods& o) const { return add.v == o.add.v && mul.v == o.mul.v; }
};

struct Condition
{
	std::string type;
	std::string target;
	int value = 0;
	/** Vide = disponible dès le départ. */
	bool Free() const { return type.empty(); }
};
struct ResourceCost { std::string id; int count = 0; };
struct WeaponEvolution
{
	std::string name;
	uint32_t color = 0;
	ParamMods mods;
	int gold = 0;
	std::vector<ResourceCost> cost;
};
struct Weapon
{
	std::string id, name, type, model, description;
	Pattern pattern = Pattern::Invalid;
	ParamBlock base;
	std::vector<WeaponEvolution> evolutions;
	/** Paramètres cumulés jusqu'à l'évolution donnée (0 à 4). */
	ParamBlock At(int evolution) const;
};
struct SkillNode
{
	std::string id, name;
	int branch = 0, tier = 0, maxRank = 1, cost = 1;
	bool requiresAny = false;
	std::vector<std::string> needs;
	StatBlock stats;
	ParamMods weapon;
};
struct Skin { std::string id, name, feature; std::array<uint32_t, 4> colors{}; Condition unlock; };
struct HeroEvolution { std::string name; StatBlock stats; };
struct Hero
{
	std::string id, name, title, description, head;
	float hp = 100, speed = 400, armor = 0;
	Condition unlock;
	std::vector<HeroEvolution> evolutions;
	std::vector<Skin> skins;
	std::vector<std::string> branches;
	std::vector<SkillNode> tree;
	Weapon weapon;
	const SkillNode* FindNode(const std::string& id) const;
	const Skin* FindSkin(const std::string& id) const;
};
struct Monster
{
	std::string id, name, body;
	uint32_t color1 = 0, color2 = 0;
	float size = 1, hp = 10, damage = 5, speed = 200, xp = 1;
	int gold = 1;
	Behavior behavior = Behavior::Chaser;
	std::vector<Attack> attacks;
	std::array<std::string, 3> resources;
	bool IsBoss() const { return behavior == Behavior::Boss; }
};
struct Prop { std::string kind; float weight = 1; };
struct PlacedProp { std::string kind; Vec2 pos; float yaw = 0, scale = 1; };
struct World
{
	std::string id, name, description;
	std::array<uint32_t, 3> ground{};
	uint32_t fog = 0, light = 0xffffff;
	uint64_t seed = 1;
	int propCount = 0;
	bool custom = false;
	std::vector<Prop> props;
	std::vector<PlacedProp> placed;
	std::vector<Monster> monsters, bosses;
	Condition unlock;
	/** Décor final : placement manuel (créatif) ou tirage déterministe (mondes du jeu). */
	std::vector<PlacedProp> Layout() const;
};
/** shape = modèle 3D (models::Item) ; second = teinte reprise du monstre d'origine. */
struct Resource { std::string id, name, source, world, shape; int rarity = 0; uint32_t color = 0, second = 0; };
struct Accessory { std::string id, name, slot, model; uint32_t color = 0; int price = 0; StatBlock stats; };
struct Boon { std::string id, name; StatBlock stats; };

class Content
{
public:
	std::vector<Hero> heroes;
	std::vector<Weapon> weapons;
	std::vector<World> worlds;
	std::vector<Resource> resources;
	std::vector<Accessory> accessories;
	std::vector<Boon> boons;
	std::vector<std::string> errors;

	/** readFile("worlds") doit renvoyer le texte de Content/Data/worlds.json. */
	bool Load(const std::function<std::string(const char*)>& readFile);

	const Hero* FindHero(const std::string& id) const;
	const Weapon* FindWeapon(const std::string& id) const;
	const World* FindWorld(const std::string& id) const;
	const Resource* FindResource(const std::string& id) const;
	const Accessory* FindAccessory(const std::string& id) const;
	const Monster* FindMonster(const std::string& id) const;
	/** Tous les types de décor du jeu, sans doublon (palette du mode créatif). */
	std::vector<std::string> PropKinds() const;

	/** Identifiants "damage", "max_hp"... : ce sont aussi les noms des pictogrammes. */
	static const char* StatId(Stat s);
	static const char* ParamId(Param p);
	/** Pictogramme représentatif d'un bonus ("" si le bloc est vide). */
	static std::string SymbolOf(const StatBlock& s, const ParamMods* weapon = nullptr);
	std::string Describe(const StatBlock& s) const;
	std::string Describe(const ParamMods& m) const;
	std::string Describe(const Condition& c) const;

private:
	struct Label { std::string name; bool percent = false; };
	std::array<Label, static_cast<size_t>(Stat::Count)> statLabels;
	std::array<Label, static_cast<size_t>(Param::Total)> paramLabels;
	std::map<std::string, std::string> conditionLabels;
	void CheckRules();
	void CheckCondition(const Condition& c, const std::string& where);
	std::string TargetName(const Condition& c) const;
};

/** Rayon de collision d'un décor (0 = traversable). */
float PropRadius(const std::string& kind);
/** Les corps volants passent au-dessus des obstacles. */
bool Flies(const std::string& body);
const char* BehaviorId(Behavior b);
const char* AttackId(Attack a);
World ReadWorld(const JsonValue& j, std::vector<std::string>* errors);
JsonValue WriteWorld(const World& w);
uint32_t ParseColor(const std::string& hex);
}
