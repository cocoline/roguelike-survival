#pragma once
#include "RsBattle.h"
#include "RsLowPoly.h"
#include <memory>
#include <unordered_map>

namespace rs
{
/** Un objet à afficher. Le moteur associe id -> composant et mesh -> géométrie partagée. */
struct SceneItem
{
	uint64_t id = 0;
	const Mesh* mesh = nullptr;
	Vec3 pos;
	float yaw = 0, pitch = 0;
	Vec3 scale{1, 1, 1};
	bool flash = false, shadow = true;
};

/** Traduit l'état du jeu en objets 3D, sans rien connaître du moteur de rendu. */
class SceneBuilder
{
public:
	void Battle(const rs::Battle& battle, std::vector<SceneItem>& out);
	void Hero(const Content& content, const Profile& profile, const rs::Hero& hero, Vec2 pos, float yaw, float time, std::vector<SceneItem>& out);
	/** Monstres d'un monde créatif, alignés devant la caméra de l'éditeur. */
	void Lineup(const World& world, Vec2 center, float time, std::vector<SceneItem>& out);
	/** Repère de pose de l'éditeur : décor en aperçu dans un cercle (kind vide = gomme). */
	void Cursor(const std::string& kind, Vec2 pos, float scale, std::vector<SceneItem>& out);
	/** Sol, relief et décor fusionnés en un seul maillage. */
	static Mesh WorldMesh(const World& world, const std::vector<PlacedProp>& layout);

	/** Modèles qu'une partie dans ce monde va demander : les construire d'avance évite les à-coups en plein combat. */
	std::vector<const Mesh*> Preload(const World& world, const Content& content);

private:
	/** Modèles déjà construits, retrouvés par l'empreinte de ce qui les définit. */
	std::unordered_map<uint64_t, std::unique_ptr<Mesh>> library;
	template <typename F> const Mesh* Get(uint64_t key, F make)
	{
		auto& slot = library[key];
		if (!slot) slot = std::make_unique<Mesh>(make());
		return slot.get();
	}
	const Mesh* CreatureMesh(const Monster& m);
	const Mesh* PickupMesh(const Resource* r);
	const Mesh* ShotMesh(const std::string& model, uint32_t color, int evolution);
	void HeroParts(const Content& content, const Profile& profile, const rs::Hero& hero, const HeroState& s, float time, std::vector<SceneItem>& out);
};
}
