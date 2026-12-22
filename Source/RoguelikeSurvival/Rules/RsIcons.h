#pragma once
#include "RsScene.h"

namespace rs
{
/** Image carrée BGRA à alpha direct, prête à devenir une texture. */
struct Image
{
	int size = 0;
	std::vector<uint8_t> bgra;
};

/**
 * Dessine l'icône de n'importe quel objet du jeu à partir de son vrai modèle 3D : rien n'est stocké sur disque.
 * Clés : weapon:id:évolution, hero:id:skin:évolution, bust:id:skin:évolution, acc:id, res:id, mob:corps:couleur1:couleur2:boss,
 * world:id (ou les couleurs et décors d'un monde créatif, voir WorldKey), prop:type, boon:id, sym:nom, fx:nom.
 */
class IconMaker
{
public:
	explicit IconMaker(const Content& c) : content(c) {}
	/** Image vide (size = 0) si la clé ne correspond à rien. */
	Image Draw(const std::string& key, int size);

	static std::string MonsterKey(const Monster& m);
	static std::string WorldKey(const World& w);

private:
	const Content& content;
	SceneBuilder scene;
};
}
