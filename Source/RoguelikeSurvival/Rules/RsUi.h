#pragma once
#include "RsMath.h"
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

/**
 * Interface en mode immédiat, sans dépendance au moteur : les écrans produisent une liste de commandes de dessin
 * et la navigation (manette, clavier, souris) se teste hors d'Unreal. Unité : pixel sur un écran de 1080 de haut.
 */
namespace rs::ui
{
struct Rect
{
	float x = 0, y = 0, w = 0, h = 0;
	float R() const { return x + w; }
	float B() const { return y + h; }
	float Cx() const { return x + w / 2; }
	float Cy() const { return y + h / 2; }
	bool Has(Vec2 p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
	Rect Inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
};
enum class CmdKind { Box, Image, Text, Clip, Unclip };
/** Couleurs en 0xAARRGGBB. Un texte se place par son coin haut gauche, déjà aligné. */
struct Cmd
{
	CmdKind kind = CmdKind::Box;
	Rect r;
	uint32_t color = 0xffffffff, border = 0;
	float radius = 0, stroke = 0, size = 0;
	bool bold = false;
	std::string text; // texte, ou clé d'icône
};

enum class Device { Mouse, Keys, Pad };
/** Boutons nommés d'après la manette Xbox ; voir KeyName pour leur équivalent clavier. */
enum class Button { A, B, X, Y, LB, RB, Start, Count };
struct Input
{
	Device device = Device::Mouse;
	Vec2 mouse;
	bool mousePressed = false, mouseDown = false;
	float wheel = 0;
	/** Direction maintenue : x vers la droite, y vers le bas. */
	Vec2 nav;
	/** Défilement au stick droit (positif vers le bas). */
	float scroll = 0;
	std::array<bool, static_cast<size_t>(Button::Count)> pressed{};
	/** Saisie au clavier physique pendant l'édition d'un nom. */
	std::string typed;
	bool erase = false;
	bool Hit(Button b) const { return pressed[static_cast<size_t>(b)]; }
};

namespace color
{
constexpr uint32_t kWhite = 0xffffffff, kSoft = 0xffb4b0d8, kFaint = 0xff8580ad, kGold = 0xffffcf5a, kGreen = 0xff6fe08a, kRed = 0xffff7a78;
constexpr uint32_t kPanel = 0xe81b1838, kCard = 0xff2a2654, kCardHot = 0xff3b3578, kLine = 0xff453f80;
constexpr uint32_t kPrimary = 0xff2f9e5a, kDanger = 0xffa83a50, kNeutral = 0xff3f3a78;
}
/** Même teinte avec une autre opacité (0 à 1). */
inline uint32_t Fade(uint32_t c, float alpha) { return (c & 0xffffffu) | static_cast<uint32_t>(Clamp(alpha, 0, 1) * static_cast<float>(c >> 24)) << 24; }

class Ui
{
public:
	/** Largeur d'un texte en pixels ; remplacée par la mesure exacte du moteur dans le jeu. */
	std::function<float(const std::string&, float size, bool bold)> measure;
	float W = 1920, H = 1080, time = 0;
	Input in;
	std::vector<Cmd> cmds;

	Ui();
	/** layers : nombre de fenêtres à venir ; aucune commande ne doit agir avant le dernier appel à Modal(). */
	void Begin(const Input& input, float dt, float width, float height, const std::string& screen, int layers = 0);
	void End();

	// Dessin
	void Box(Rect r, uint32_t fill, float radius = 16, uint32_t border = 0, float stroke = 0);
	void Image(Rect r, const std::string& key, uint32_t tint = color::kWhite);
	/** align : 0 gauche, .5 centré, 1 droite. maxWidth réduit la taille si nécessaire. */
	void Text(float x, float y, const std::string& text, float size, uint32_t c = color::kWhite, bool bold = false, float align = 0, float maxWidth = 0);
	/** Texte sur plusieurs lignes ; renvoie sa hauteur. */
	float Paragraph(Rect r, const std::string& text, float size, uint32_t c = color::kSoft, bool bold = false, float align = 0, int maxLines = 99);
	void Bar(Rect r, float value, uint32_t c, uint32_t back = 0xff15122c);
	/** Panneau : les clics de souris ne le traversent pas. */
	void Panel(Rect r, uint32_t fill = color::kPanel, float radius = 26);

	// Éléments interactifs : renvoient vrai quand ils sont activés
	bool Item(const std::string& id, Rect r, bool first = false);
	bool Focused(const std::string& id) const { return focus == id; }
	/** Parcouru au clavier ou à la manette, ou activé : sélectionne sans que le survol de la souris suffise. */
	bool Picked(const std::string& id) const { return (focus == id && in.device != Device::Mouse) || activated == id; }
	bool Tile(const std::string& id, Rect r, bool on = false, bool first = false, uint32_t fill = color::kCard);
	bool Push(const std::string& id, Rect r, const std::string& label, const std::string& icon = {}, uint32_t fill = color::kNeutral, bool enabled = true, bool first = false, float size = 24);
	bool Slider(const std::string& id, Rect r, const std::string& label, float& value, float min, float max, bool decimals);
	/** Onglets : LB/RB ou clic. */
	bool Tabs(const std::string& id, Rect r, const std::vector<std::pair<std::string, std::string>>& iconAndName, int& current);
	/** Aide de commande cliquable ; renvoie vrai si le bouton est pressé. */
	void Hints(float right, float y);
	bool Hint(Button b, const std::string& label);
	/** Rangée où le parcours suffit à choisir (héros, mondes) : y entrer mène à l'élément déjà choisi. */
	void Group(const std::string& prefix, const std::string& chosen) { groups[prefix] = chosen; }
	void Glyph(float x, float y, Button b, float size = 34);

	void BeginScroll(const std::string& id, Rect r);
	/** Position verticale du contenu dans la zone ouverte. */
	float ScrollY() const { return region.empty() ? 0 : regions.at(region).r.y - regions.at(region).offset; }
	void EndScroll(float contentBottom);

	/** Fenêtre au premier plan : tout ce qui a été posé avant devient inerte. */
	void Modal(float shade = .62f);
	/** Clavier à l'écran. Renvoie 1 si validé, -1 si annulé, 0 sinon. */
	int Keyboard(const std::string& title, std::string& value, size_t maxLetters);
	void Focus(const std::string& id) { wanted = id; }
	/** Ce que l'image en cours doit faire entendre ; le plus important l'emporte. */
	enum class Feedback { None, Moved, Back, Clicked, Denied };
	Feedback feedback = Feedback::None;
	bool MouseOverPanel() const { return overPanel; }
	float TextWidth(const std::string& text, float size, bool bold) const { return measure(text, size, bold); }

	std::string focus;
	/** Rectangles actifs de la dernière image : servent à la navigation et aux tests. */
	struct Widget { std::string id, region; Rect r; bool first = false, slider = false; };
	const std::vector<Widget>& Widgets() const { return widgets; }

private:
	struct Region { Rect r; float offset = 0, content = 0; uint64_t frame = 0; };
	std::vector<Widget> widgets;
	std::vector<Rect> blockers, oldBlockers;
	std::map<std::string, Region> regions;
	std::map<std::string, std::string> groups;
	std::map<std::string, std::string> memory; // dernier focus de chaque écran
	std::string region, activated, heldActivated, wanted, screen, dragging;
	Input heldInput;
	std::vector<std::pair<Button, std::string>> hints, oldHints;
	std::array<bool, static_cast<size_t>(Button::Count)> hintClicked{};
	std::vector<std::pair<Rect, Button>> hintRects;
	Rect lastFocus;
	Vec2 lastMouse;
	uint64_t frame = 0;
	float repeat = 0, nudge = 0;
	bool upper = true, overPanel = false;
	int muted = 0;

	void Heard(Feedback f) { feedback = std::max(feedback, f); }
	void Navigate(Vec2 dir);
	void Reveal(const Widget& w);
	Rect Visible(const Widget& w) const;
	const Widget* Find(const std::string& id) const;
	void Frame(Rect r, float radius);
};

/**
 * Couche de dessin de chaque commande : deux éléments qui se touchent gardent leur ordre, les autres partagent une couche,
 * ce qui permet au moteur de les dessiner ensemble.
 */
void Layers(const std::vector<Cmd>& cmds, float width, float height, std::vector<int>& out);
const char* KeyName(Button b);
/** Nombre de lettres (et non d'octets) d'un texte UTF-8, et retrait de la dernière. */
size_t Letters(const std::string& s);
void EraseLetter(std::string& s);
}
