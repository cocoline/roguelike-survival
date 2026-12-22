#pragma once
#include "RsMath.h"
#include <string>
#include <vector>

namespace rs
{
struct Tri { Vec3 a, b, c; uint32_t color = 0; };

/** Maillage à facettes, une couleur par triangle. Repère : X devant, Y à droite, Z en haut, en cm. */
struct Mesh
{
	std::vector<Tri> tris;

	void Box(Vec3 center, Vec3 size, uint32_t color, float topScale = 1);
	/** Tronc de cône vertical posé sur base. */
	void Cone(Vec3 base, float radius, float height, int sides, uint32_t color, float topRadius = 0);
	void Tube(Vec3 from, Vec3 to, float radiusFrom, float radiusTo, int sides, uint32_t color);
	void Ball(Vec3 center, Vec3 radii, uint32_t color, float jitter = 0, uint32_t seed = 1, bool smooth = false);
	/** Anneau plat (arc en radians, centré sur +X). */
	void Ring(float inner, float outer, float z, float thickness, float arc, int segments, uint32_t color);
	/** Triangle visible des deux côtés (ailes, capes). */
	void Leaf(Vec3 a, Vec3 b, Vec3 c, uint32_t color);
	void Append(const Mesh& m, Vec3 offset, float yaw = 0, float scale = 1, float pitch = 0);
	/** Pavé aux arêtes biseautées : la brique de base du style du jeu. */
	void Block(Vec3 center, Vec3 size, float bevel, uint32_t color, float topScale = 1);
	/** Volume de révolution vertical ; profile = {rayon, hauteur} de bas en haut, flat = écrasement en X. */
	void Lathe(Vec3 base, const std::vector<Vec2>& profile, int sides, uint32_t color, float flat = 1);
	/** Tube continu suivant des points (cornes, queues, tentacules). */
	void Path(const std::vector<Vec3>& points, float radiusFrom, float radiusTo, int sides, uint32_t color);
	/** Dégradé vertical en trois tons sur les facettes d'une couleur : du volume même sans texture. */
	void Grade(uint32_t color, float low, float high);
	/** Remet le modèle à la taille voulue, posé à l'origine ou centré. */
	Mesh Fitted(float size, bool grounded = false) const;

private:
	void Face(Vec3 a, Vec3 b, Vec3 c, Vec3 inside, uint32_t color);
};

uint32_t Shade(uint32_t color, float factor);
Vec3 Rotate(Vec3 v, float yaw, float pitch);

namespace models
{
struct HeroLook
{
	uint32_t primary, secondary, accent, skin;
	std::string head, feature;
	int evolution = 0;
	/** Modèle d'accessoire porté, vide si aucun. */
	std::string hatModel, backModel, jewelModel;
	uint32_t hatColor = 0, backColor = 0, jewelColor = 0;
};
/** Hauteurs communes au corps, aux membres et à l'animation. */
constexpr float kHip = 44, kShoulder = 86, kHead = 126, kArm = 34;
Mesh HeroBody(const HeroLook& look);
Mesh HeroLeg(const HeroLook& look);
/** Bras pendant sous l'épaule (origine). */
Mesh HeroArm(const HeroLook& look);
Mesh Creature(const std::string& body, uint32_t c1, uint32_t c2, bool boss);
Mesh Prop(const std::string& kind);
/** Arme tenue en main : poignée à l'origine, pointe vers +X. */
Mesh Held(const std::string& model, uint32_t color, int evolution);
/** Projectile, piège ou invocation affiché en combat. */
Mesh Shot(const std::string& model, uint32_t color, int evolution);
/** Accessoire de la boutique, seul. */
Mesh Accessory(const std::string& slot, const std::string& model, uint32_t color);
/** Ressource récoltée ; second = couleur du monstre d'origine. */
Mesh Item(const std::string& shape, uint32_t color, uint32_t second);
/** Pictogrammes 3D des menus, des statistiques et des bénédictions. */
Mesh Symbol(const std::string& name);
Mesh Merchant();
const std::vector<std::string>& ItemShapes();
const std::vector<std::string>& Symbols();
const std::vector<std::string>& CreatureBodies();
}
}
