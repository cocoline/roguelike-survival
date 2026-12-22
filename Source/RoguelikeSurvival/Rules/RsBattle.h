#pragma once
#include "RsAudio.h"
#include "RsProfile.h"

namespace rs
{
enum class Phase { Choosing, Fighting, Merchant, Over };
enum class FxKind { Arc, Nova, Beam, Bolt, Blast, Puff };
enum class EventKind { HeroLevel, HeroEvolved, WeaponLevel, WeaponBlocked, Unlocked, BossSpawn, Loot, WaveStart, WaveCleared, Revived, HeroHit, Died };

struct BattleEvent { EventKind kind; std::string name; int value = 0; };

struct RunWeapon
{
	const Weapon* def = nullptr;
	ParamBlock p;
	int evolution = 0;
	bool unique = false;
	Sfx sound = Sfx::Swing;
	float timer = 0, spin = 0;
	int kills = 0;
	double damage = 0;
	uint32_t Color() const { return def->evolutions[static_cast<size_t>(evolution)].color; }
};
struct Enemy
{
	uint32_t id = 0;
	const Monster* def = nullptr;
	Vec2 pos, push, dir{1, 0}, chargeDir;
	float hp = 1, maxHp = 1, damage = 1, radius = 40;
	float burn = 0, burnTime = 0, poison = 0, poisonTime = 0, slow = 0, slowTime = 0, stun = 0, stunGuard = 0;
	float timer = 0, windup = 0, charge = 0, spiral = 0, spiralTick = 0, touch = 0, flash = 0, age = 0;
	int dotWeapon = -1;
	size_t attack = 0;
	bool dead = false, minion = false;
	std::array<float, kCommonSlots + 1> orbitCooldown{};
};
struct Projectile
{
	uint32_t id = 0;
	int weapon = -1; // -1 : tir ennemi
	Vec2 pos, vel, origin;
	float radius = 10, damage = 0, life = 1;
	int pierce = 0;
	bool returning = false, fragment = false, boomerang = false;
	uint32_t color = 0;
	std::vector<uint32_t> hit;
};
struct Zone { uint32_t id = 0; int weapon = 0; Vec2 pos; float radius = 0, life = 0, total = 0, tick = 0; };
struct Strike { uint32_t id = 0; int weapon = -1; Vec2 pos; float radius = 0, delay = 0, total = 0, damage = 0; };
struct Trap { uint32_t id = 0; int weapon = 0; Vec2 pos; float radius = 0, life = 0; };
struct Ally { uint32_t id = 0; int weapon = 0; Vec2 pos, dir{1, 0}; float life = 0, timer = 0; bool turret = false; };
struct Pickup { uint32_t id = 0; Vec2 pos; int gold = 0, count = 0; const Resource* resource = nullptr; bool pulled = false; float age = 0; };
struct Fx { uint32_t id = 0; FxKind kind = FxKind::Puff; Vec2 a, b; float radius = 0, angle = 0, arc = 0, age = 0, life = .2f; uint32_t color = 0; };
struct DamageText { Vec2 pos; int amount = 0; bool crit = false, onHero = false; float age = 0; };
struct Choice { const Weapon* weapon = nullptr; const Boon* boon = nullptr; };
struct Obstacle { Vec2 pos; float radius = 0; };
struct HeroState
{
	Vec2 pos, dir{1, 0};
	float hp = 100, maxHp = 100, invulnerable = 0, dash = 0, dashCooldown = 0, walk = 0, swing = 0, flash = 0;
	int revives = 0;
};
struct RunSummary { int wave = 0, kills = 0, bosses = 0, heroLevels = 0; double gold = 0; std::map<std::string, int> resources; float time = 0; };
struct BattleInput { Vec2 move; bool dash = false; };

/** Une partie complète : vagues infinies, un boss toutes les 5 vagues, fin à la mort du héros. */
class Battle
{
public:
	Battle(const Content& content, Profile& profile, const Hero& hero, const World& world, uint64_t seed);

	static bool Playable(const World& w) { return !w.monsters.empty(); }

	void Tick(float dt, const BattleInput& input);
	/** Choisit une carte (index < 0 = passer, le héros récupère un peu de vie). */
	void Choose(int index);
	/** Quitte le marchand et lance la vague suivante. */
	void LeaveMerchant();
	/** À appeler après un achat au PNJ ou un changement d'arbre : recalcule stats et armes. */
	void RefreshStats();
	void Abandon();
	std::vector<BattleEvent> TakeEvents();
	/** Bruits produits depuis le dernier appel, au plus un de chaque sorte. */
	std::vector<SoundCue> TakeSounds();

	const Content& content;
	Profile& profile;
	const Hero& heroDef;
	const World world; // copie : l'éditeur peut modifier l'original sans danger

	Phase phase = Phase::Choosing;
	int wave = 0;
	HeroState hero;
	StatBlock stats;
	RunSummary summary;
	std::vector<Choice> choices;
	std::vector<RunWeapon> weapons; // [0] = arme unique
	std::vector<const Boon*> boons;
	std::vector<Enemy> enemies;
	std::vector<Projectile> projectiles;
	std::vector<Zone> zones;
	std::vector<Strike> strikes;
	std::vector<Trap> traps;
	std::vector<Ally> allies;
	std::vector<Pickup> pickups;
	std::vector<Fx> effects;
	std::vector<DamageText> texts;
	std::vector<Obstacle> obstacles;
	std::vector<PlacedProp> layout;
	Vec2 merchantPos{0, 260};

	bool IsBossWave() const { return wave > 0 && wave % kBossEvery == 0; }
	int EnemiesLeft() const { return toSpawn + static_cast<int>(enemies.size()); }
	bool NearMerchant() const { return phase == Phase::Merchant && (hero.pos - merchantPos).Len() < 220; }

private:
	struct Repeat { float delay; int weapon; float angle; float scale; };
	Rng rng;
	uint32_t nextId = 1;
	int toSpawn = 0;
	float spawnTimer = 0, spawnEvery = 1, unlockTimer = 0, healBudget = 0, waveTime = 0;
	bool hitThisWave = false;
	std::vector<size_t> bossOrder;
	std::vector<Repeat> repeats;
	std::vector<Enemy> newEnemies;
	std::vector<Projectile> newProjectiles;
	std::vector<BattleEvent> events;
	std::array<float, static_cast<size_t>(Sfx::Count)> noise{}; // volume de chaque son à jouer

	void Emit(EventKind k, const std::string& name = {}, int value = 0) { events.push_back({k, name, value}); }
	void Noise(Sfx s, float volume) { float& v = noise[static_cast<size_t>(s)]; v = std::max(v, volume); }
	void OfferChoices();
	void StartWave();
	void FinishWave();
	void AddWeapon(const Weapon& w);
	void Spawn(const Monster& m, Vec2 pos, bool minion);
	Vec2 SpawnPoint();

	void TickHero(float dt, const BattleInput& input);
	void TickEnemies(float dt);
	void TickBoss(Enemy& e, float dt, Vec2 toHero, float distance);
	void TickWeapons(float dt);
	void TickProjectiles(float dt);
	void TickFields(float dt);
	void TickAllies(float dt);
	void TickPickups(float dt);
	void TickCosmetics(float dt);
	void Fire(int weapon);
	void Swing(int weapon, float angle);
	void Pulse(int weapon, float scale);
	void Shoot(int weapon, Vec2 from, float angle, bool boomerang);
	void EnemyShot(const Enemy& e, float angle, float speed);

	int Nearest(Vec2 from, float range) const;
	int CountOf(const RunWeapon& w) const;
	float AreaScale() const { return 1.f + stats[Stat::Area]; }
	float DurationScale() const { return 1.f + stats[Stat::Duration]; }
	void Hit(Enemy& e, int weapon, float scale, bool secondary);
	void HitArea(Vec2 at, float radius, int weapon, float scale, bool secondary, uint32_t except = 0);
	void ChainFrom(Vec2 from, int weapon, int jumps, float scale, uint32_t except);
	void Hurt(Enemy& e, float amount, int weapon, bool crit, bool silent);
	void Kill(Enemy& e, int weapon);
	void HurtHero(float amount, Enemy* source);
	void Heal(float amount);
	void Collect(const Pickup& p);
	void PushOut(Vec2& pos, float radius) const;
	void AddFx(FxKind k, Vec2 a, Vec2 b, float radius, float angle, float arc, float life, uint32_t color);
	void GainHeroXp(float xp);
};
}
