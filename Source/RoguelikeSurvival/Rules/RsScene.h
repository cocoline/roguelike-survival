#pragma once
#include "RsBattle.h"
#include "RsLowPoly.h"
#include <memory>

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
	/** Sol, relief et décor fusionnés en un seul maillage. */
	static Mesh WorldMesh(const World& world, const std::vector<PlacedProp>& layout);

private:
	std::map<std::string, std::unique_ptr<Mesh>> library;
	template <typename F> const Mesh* Get(const std::string& key, F make)
	{
		auto& slot = library[key];
		if (!slot) slot = std::make_unique<Mesh>(make());
		return slot.get();
	}
	const Mesh* CreatureMesh(const Monster& m);
	const Mesh* ShotMesh(const std::string& model, uint32_t color, int evolution);
	void HeroParts(const Content& content, const Profile& profile, const rs::Hero& hero, const HeroState& s, std::vector<SceneItem>& out);
};
}
