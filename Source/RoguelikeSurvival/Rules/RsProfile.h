#pragma once
#include "RsContent.h"
#include <map>
#include <set>

namespace rs
{
struct HeroProgress
{
	int level = 1;
	double xp = 0;
	std::string skin;
	std::map<std::string, int> skills;
	/** Emplacement (tete, dos, bijou) -> accessoire. */
	std::map<std::string, std::string> equipment;
	int Evolution() const { return (level - 1) / kLevelsPerEvolution; }
};
struct WeaponProgress
{
	int level = 1;
	double xp = 0;
	int evolution = 0;
	int Cap() const { return (evolution + 1) * kLevelsPerEvolution; }
	/** Au plafond : plus aucun gain d'expérience tant que le PNJ n'a pas fait évoluer l'arme. */
	bool Blocked() const { return level >= Cap(); }
};

double HeroXpToNext(int level);
double WeaponXpToNext(int level);

/** Tout ce qui persiste entre les parties. */
class Profile
{
public:
	double gold = 0;
	std::map<std::string, int> resources;
	std::map<std::string, HeroProgress> heroes;
	std::map<std::string, WeaponProgress> weapons;
	std::set<std::string> unlocked; // héros, skins et mondes
	std::set<std::string> accessories;
	std::map<std::string, double> counters;
	std::vector<World> customWorlds;
	std::string selectedHero, selectedWorld;
	/** Réglages de volume, de 0 à 1. */
	float musicVolume = .65f, soundVolume = .85f;
	/** Qualité graphique : 0 fluide, 1 équilibrée, 2 élevée. */
	int quality = 2;

	/** Complète le profil avec le contenu de base (nouvelle partie, ou contenu ajouté depuis). */
	void Prepare(const Content& content);
	std::string Save() const;
	bool Load(const std::string& text, const Content& content);

	bool IsUnlocked(const std::string& id) const { return unlocked.count(id) > 0; }
	double Counter(const std::string& key) const;
	void Count(const std::string& key, double amount = 1) { counters[key] += amount; }
	void CountMax(const std::string& key, double value) { counters[key] = std::max(counters[key], value); }
	double Progress(const Condition& c, const Content& content) const;
	/** Débloque tout ce qui est mérité et renvoie les noms des nouveautés. */
	std::vector<std::string> RefreshUnlocks(const Content& content);

	/** Renvoient le nombre de niveaux gagnés. */
	int AddHeroXp(const std::string& hero, double xp);
	int AddWeaponXp(const std::string& weapon, double xp);
	void AddGold(double amount);
	void AddResource(const Resource& r, int count);

	bool CanEvolve(const Weapon& w) const;
	bool Evolve(const Weapon& w);

	int SkillPointsLeft(const Hero& h) const;
	bool CanLearn(const Hero& h, const SkillNode& n) const;
	bool Learn(const Hero& h, const SkillNode& n);
	void ResetSkills(const Hero& h);
	int SkillRank(const std::string& hero, const std::string& node) const;

	bool Buy(const Accessory& a);
	/** Équipe, ou retire si l'accessoire est déjà porté. */
	bool ToggleEquip(const std::string& hero, const Accessory& a);
	bool SetSkin(const Hero& h, const Skin& s);

	StatBlock HeroStats(const Content& content, const Hero& h) const;
	/** Arme telle qu'elle sera utilisée (évolution, niveau, arbre de compétences). */
	ParamBlock WeaponParams(const Weapon& w, const Hero& h) const;
	int WeaponLevel(const Weapon& w, const Hero& h) const;
	int WeaponEvolution(const Weapon& w, const Hero& h) const;

	World& CreateWorld(const World& theme, const Content& content);
	World* FindCustomWorld(const std::string& id);
	bool DeleteWorld(const std::string& id);
};

/** Garantit les règles du mode créatif : 5 monstres et 3 boss max, ressources de la bonne rareté, stats bornées, récompenses proportionnelles. */
void SanitizeCustomWorld(World& w, const Content& content);
Monster MakeCustomMonster(const Monster& model, int number);
}
