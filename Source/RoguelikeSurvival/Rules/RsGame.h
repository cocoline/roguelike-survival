#pragma once
#include "RsIcons.h"
#include "RsUi.h"

namespace rs
{
enum class Screen { Home, Play, Heroes, Forge, Shop, Bag, Creative, WorldEditor, CreatureEditor, Battle, Results, Options };

/** Horizontal : fov en degrés ; angles en radians. */
struct Camera { Vec3 at; float pitch = 0, yaw = 0, fov = 60; };

struct GameInput
{
	ui::Input ui;
	/** Déplacement dans l'arène : x vers le haut de l'écran, y vers la droite. */
	Vec2 move;
	bool dash = false;
	/** Point du sol visé par la souris (éditeur de mondes). */
	bool aiming = false;
	Vec2 ground;
};

/**
 * Le jeu complet hors moteur : écrans, partie en cours, éditeur. Unreal ne fait que fournir les entrées, puis afficher
 * items (scène 3D), camera, stage (décor) et ui.cmds (interface).
 */
class Game
{
public:
	Game(const Content& content, Profile& profile, uint64_t seed);
	/** Quitter en pleine partie garde les gains. */
	~Game() { if (battle) battle->Abandon(); }
	Game(const Game&) = delete;
	Game& operator=(const Game&) = delete;

	std::function<void()> save;
	ui::Ui ui;
	std::vector<SceneItem> items;
	Camera camera;
	World stage;
	/** Change quand le décor doit être reconstruit. */
	int stageRevision = 0;
	bool quit = false;
	/** Modèles dont la partie aura bientôt besoin. */
	std::vector<const Mesh*> upcoming;
	/** Bruitages de l'image en cours. */
	std::vector<SoundCue> sounds;

	void Frame(const GameInput& input, float dt, float width, float height);
	/** Un nom est en cours de saisie : le clavier physique tape du texte. */
	bool Typing() const { return naming != Naming::None; }
	const Battle* CurrentBattle() const { return battle.get(); }
	/** Morceau à jouer, puis celui qui suivra sans doute : le préparer évite un blanc. */
	std::array<std::string, 2> Music() const;
	/** La musique s'efface derrière les fenêtres de la partie. */
	float MusicLevel() const;
	bool Paused() const { return paused; }
	Screen Current() const { return screen; }

	void Open(Screen next);
	void StartBattle();
	void EditWorld(const std::string& id);
	void EditCreature(bool boss, int index);
	void ShowHero(const std::string& id);

private:
	enum class Naming { None, World, Creature };
	struct Toast { std::string icon, text; uint32_t color; float until; };
	struct Loot { const Resource* resource; int count; float until; };

	const Content& content;
	Profile& profile;
	Rng rng;
	SceneBuilder scene;
	std::unique_ptr<Battle> battle;
	Screen screen = Screen::Home;
	float clock = 0;
	std::vector<Toast> toasts;
	std::vector<Loot> loots;

	std::string shownHero, shownWeapon, shownItem, tryOn, editedWorld, brush;
	int heroTab = 0, bagWorld = 0, editorTab = 0, creatureTab = 0, creatureRarity = 0;
	Naming naming = Naming::None;
	std::string draft, question;
	std::function<void()> confirmed;

	bool paused = false, forging = false, dashReady = false;
	float brushScale = 1;
	bool eraser = false, onField = false, editedBoss = false;
	int editedIndex = 0;
	Vec2 editorCenter;

	void Say(const std::string& icon, const std::string& text, uint32_t color = ui::color::kWhite);
	void Ask(const std::string& text, std::function<void()> action) { question = text; confirmed = std::move(action); }
	void Save() { if (save) save(); }
	void ShowStage(const World& w) { stage = w; ++stageRevision; }
	void Cue(Sfx s, float volume = 1) { sounds.push_back({s, volume}); }
	void ShowHub();
	std::string IconOf(const std::string& name) const;

	const rs::Hero& Shown() const;
	World* Edited() const { return profile.FindCustomWorld(editedWorld); }
	Monster* EditedMonster() const;
	int Owned(const std::string& resource) const;
	bool Evolve(const Weapon& w);

	// Avancée (RsGame.cpp)
	void TickBattle(const GameInput& input, float dt);
	void TickEvents();
	void TickEditor(const GameInput& input, float dt, bool fieldInput);
	void Stamp(Vec2 at);
	void TickScene(const GameInput& input, float dt);

	// Écrans (RsMenus.cpp)
	std::string ScreenName() const;
	void Draw();
	void Header(const std::string& icon, const std::string& title);
	bool Footer();
	void Coins(float right, float y);
	void Price(float x, float y, double price, float size);
	void Lock(const ui::Rect& r, const Condition& c, float size = 20);
	void HeroRow(const ui::Rect& r, bool choosing);
	void DrawHome();
	void DrawPlay();
	void DrawHeroes();
	void DrawHeroProfile(const ui::Rect& r, const rs::Hero& h);
	void DrawSkins(const ui::Rect& r, const rs::Hero& h);
	void DrawEquipment(const ui::Rect& r, const rs::Hero& h);
	void DrawSkills(const ui::Rect& r, const rs::Hero& h);
	void DrawForge(const ui::Rect& r, const std::vector<const Weapon*>& list);
	void DrawWeapon(const ui::Rect& r, const Weapon& w);
	void DrawShop();
	void DrawBag();
	void DrawCreative();
	void DrawWorldEditor();
	void DrawCreatureEditor();
	void DrawHud();
	/** Barres de vie et dégâts flottants, accrochés à la scène 3D. */
	void DrawFloating();
	/** Position à l'écran d'un point du monde ; faux s'il est derrière la caméra. */
	bool Project(const Vec3& p, Vec2& out) const;
	void DrawCards();
	void DrawPause();
	void DrawOptions();
	void Volumes(float x, float y, float width);
	void DrawResults();
	void DrawToasts();
	bool ResourceTile(const std::string& id, const ui::Rect& r, const Resource& res, bool on, bool first = false);
	void WeaponIcon(const ui::Rect& r, const Weapon& w, int evolution);
};
}
