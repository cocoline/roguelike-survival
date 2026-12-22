#include "RsGame.h"
#include <cstdio>

// Tous les écrans du jeu. Chaque objet y est montré par son icône, tirée de son modèle 3D.
namespace rs
{
using namespace ui;
using namespace ui::color;
namespace
{
constexpr uint32_t kRarity[3] = {0xffa9b4cc, 0xff4aa8ff, 0xffffb52a};
constexpr const char* kRarityName[3] = {"Commun (75 %)", "Rare (20 %)", "Ultra rare (5 %)"};
constexpr uint32_t kSwatches[24] = {
	0xe0483a, 0xf08a3a, 0xf0d04a, 0x9ad03a, 0x4aa84a, 0x2a6a4a, 0x3ad0c0, 0x4ab0f0, 0x3a5ad0, 0x6a3ad0, 0xb05ae0, 0xf07ac0,
	0xa02a45, 0x7a4a2a, 0xc8a070, 0xf0e0c0, 0xffffff, 0xb8c0c8, 0x7a828c, 0x3f4652, 0x1c1c26, 0x8affd8, 0xff5a2a, 0x5a1020};
struct Named { const char* name; const char* icon; };
constexpr Named kBehaviors[7] = {{"Poursuivant", "damage"}, {"Essaim", "projectiles"}, {"Colosse", "armor"}, {"Tireur", "range"}, {"Chargeur", "move_speed"}, {"Explosif", "splash"}, {"Téléporteur", "pull"}};
constexpr Named kAttacks[6] = {{"Impact", "knockback"}, {"Tir en cercle", "area"}, {"Charge", "move_speed"}, {"Invocation", "skullsign"}, {"Spirale", "pull"}, {"Pluie", "splash"}};

std::string PropName(const std::string& id)
{
	static const std::map<std::string, std::string> names = {
		{"pine", "Sapin"}, {"oak", "Chêne"}, {"bush", "Buisson"}, {"rock", "Rocher"}, {"stump", "Souche"}, {"cactus", "Cactus"}, {"sandstone", "Grès"}, {"bones", "Ossements"},
		{"obelisk", "Obélisque"}, {"snowpine", "Sapin enneigé"}, {"icecrystal", "Glace"}, {"snowman", "Bonhomme de neige"}, {"deadtree", "Arbre mort"}, {"reed", "Roseaux"},
		{"giantmushroom", "Champignon géant"}, {"lavarock", "Roche de lave"}, {"vent", "Cheminée de lave"}, {"obsidian", "Obsidienne"}, {"tombstone", "Tombe"}, {"pillar", "Colonne"},
		{"lantern", "Lanterne"}, {"coral", "Corail"}, {"seaweed", "Algues"}, {"shell", "Coquillage"}, {"gear", "Engrenage"}, {"pipe", "Tuyau"}, {"crate", "Caisses"},
		{"chimney", "Cheminée"}, {"crystal", "Cristal"}, {"stalagmite", "Stalagmite"}, {"asteroid", "Astéroïde"}, {"portal", "Portail"}};
	const auto it = names.find(id);
	return it == names.end() ? id : it->second;
}
/** Nom et couleurs d'exemple de chaque corps, pour la palette de l'éditeur. */
struct BodyInfo { std::string name; uint32_t c1, c2; };
BodyInfo Body(const std::string& id)
{
	static const std::map<std::string, BodyInfo> all = {
		{"slime", {"Gelée", 0x7ad03a, 0x4a9a2a}}, {"toad", {"Crapaud", 0x7a9a3a, 0xd8c860}}, {"wolf", {"Loup", 0x7a828c, 0xe8e8f0}}, {"mammoth", {"Mammouth", 0x7a4a2a, 0xf0e0c0}},
		{"spider", {"Araignée", 0x5a4a6a, 0xd04a4a}}, {"scorpion", {"Scorpion", 0xc8803a, 0xe0b04a}}, {"crab", {"Crabe", 0xe0683a, 0xf0b080}}, {"beetle", {"Scarabée", 0x3a8ad0, 0x2a4a8a}},
		{"bat", {"Chauve-souris", 0x6a5a9a, 0x9a6ad0}}, {"bird", {"Oiseau", 0x8a5a3a, 0xf0a83a}}, {"mosquito", {"Moustique", 0x5a5a6a, 0xd05a6a}}, {"golem", {"Golem", 0x8a8a96, 0xffa03a}},
		{"yeti", {"Yéti", 0xe8f0f8, 0x4a90c8}}, {"snowman", {"Bonhomme de neige", 0xf4f8ff, 0xe04a4a}}, {"crystal", {"Cristal", 0x7ad8f0, 0x3a8ad0}}, {"humanoid", {"Humanoïde", 0x6a9a6a, 0x4a5a6a}},
		{"skeleton", {"Squelette", 0xf0e8d0, 0xd05a4a}}, {"mummy", {"Momie", 0xe0d0a8, 0x3ad0c0}}, {"demon", {"Démon", 0xd03a3a, 0x3a1a22}}, {"witch", {"Sorcière", 0x5a3a8a, 0x8ad03a}},
		{"knight", {"Chevalier", 0x4a5060, 0xc83a3a}}, {"pharaoh", {"Pharaon", 0xe8b83a, 0x2a5ab0}}, {"queen", {"Reine", 0x9adcf0, 0x6a4ad0}}, {"lich", {"Liche", 0x4a3a7a, 0x4ae0b0}},
		{"mushroom", {"Champignon", 0xd84a3a, 0xf4e8d8}}, {"ghost", {"Fantôme", 0xd8e0f8, 0x6a80d0}}, {"jellyfish", {"Méduse", 0xe08ae0, 0x7ae4ff}}, {"kraken", {"Kraken", 0x9a4aa8, 0xf0b0d0}},
		{"serpent", {"Serpent", 0x4aa84a, 0xf0d04a}}, {"worm", {"Ver géant", 0xb87a4a, 0xf0c080}}, {"plant", {"Plante", 0xc83a7a, 0x4aa84a}}, {"treant", {"Homme-arbre", 0x7a4a2a, 0x4aa84a}},
		{"fish", {"Poisson", 0xe0683a, 0xf0d04a}}, {"eye", {"Œil", 0xf0e8e0, 0x9a4ad0}}, {"robot", {"Robot", 0xa8b4c0, 0x3a8ad0}}, {"drone", {"Drone", 0x7a8490, 0xe04a4a}},
		{"dragon", {"Dragon", 0xd04a2a, 0xf0b04a}}, {"hydra", {"Hydre", 0x4a8a4a, 0xd8c040}}};
	const auto it = all.find(id);
	return it == all.end() ? BodyInfo{id, 0x9a9aa8, 0x5a5a6a} : it->second;
}
std::string Num(double value)
{
	std::string s = std::to_string(static_cast<long long>(std::floor(value)));
	for (int i = static_cast<int>(s.size()) - 3; i > (s[0] == '-' ? 1 : 0); i -= 3) s.insert(static_cast<size_t>(i), " ");
	return s;
}
std::string N(int v) { return std::to_string(v); }
std::string Sym(const std::string& name) { return "sym:" + name; }
std::string Bust(const rs::Hero& h, const std::string& skin, int evolution) { return "bust:" + h.id + ":" + skin + ":" + N(evolution); }
std::string WeaponKey(const Weapon& w, int evolution) { return "weapon:" + w.id + ":" + N(evolution); }
std::string Join(const std::string& a, const std::string& b) { return a.empty() ? b : (b.empty() ? a : a + ", " + b); }
}

std::string Game::ScreenName() const
{
	static constexpr const char* names[] = {"home", "play", "heroes", "forge", "shop", "bag", "creative", "world", "creature", "battle", "results", "options"};
	std::string n = names[static_cast<size_t>(screen)];
	if (Typing()) return n + "/clavier!";
	if (!question.empty()) return n + "/question!";
	if (screen == Screen::Battle && battle)
	{
		if (paused) return n + "/pause!";
		if (forging) return n + "/forge";
		if (battle->phase == Phase::Choosing) return n + "/cartes" + N(battle->wave) + "!";
	}
	if (screen == Screen::WorldEditor && onField) return n + "/terrain";
	return n;
}

void Game::Draw()
{
	const bool menu = screen != Screen::Battle && screen != Screen::Results && screen != Screen::WorldEditor;
	if (menu)
	{
		ui.Image({0, 0, ui.W * .95f, ui.H}, "fx:fadeh", 0xe6141030);
		ui.Image({0, ui.H * .6f, ui.W, ui.H * .4f}, "fx:fadeup", 0xb0141030);
	}
	switch (screen)
	{
	case Screen::Home: DrawHome(); break;
	case Screen::Play: DrawPlay(); break;
	case Screen::Heroes: DrawHeroes(); break;
	case Screen::Forge:
	{
		Header(Sym("anvil"), "Brom, le forgeron");
		std::vector<const Weapon*> all;
		for (const Weapon& w : content.weapons) all.push_back(&w);
		DrawForge({40, 124, ui.W - 80, 872}, all);
		if (Footer()) Open(Screen::Home);
		break;
	}
	case Screen::Shop: DrawShop(); break;
	case Screen::Bag: DrawBag(); break;
	case Screen::Creative: DrawCreative(); break;
	case Screen::WorldEditor: DrawWorldEditor(); break;
	case Screen::CreatureEditor: DrawCreatureEditor(); break;
	case Screen::Battle: DrawHud(); break;
	case Screen::Results: DrawResults(); break;
	case Screen::Options: DrawOptions(); break;
	}
	DrawToasts();
	if (Typing())
	{
		const int answer = ui.Keyboard(naming == Naming::World ? "Nom du monde" : "Nom de la créature", draft, 28);
		if (answer > 0 && !draft.empty())
		{
			if (World* w = Edited(); w && naming == Naming::World) w->name = draft;
			if (Monster* m = EditedMonster(); m && naming == Naming::Creature) m->name = draft;
		}
		if (answer != 0) naming = Naming::None;
	}
	else if (!question.empty())
	{
		ui.Modal();
		const Rect p{(ui.W - 760) / 2, 380, 760, 270};
		ui.Panel(p);
		ui.Paragraph({p.x + 40, p.y + 40, p.w - 80, 100}, question, 28, kWhite, true, .5f);
		const bool no = ui.Push("non", {p.x + 40, p.B() - 100, 320, 68}, "Annuler", {}, kNeutral, true, true);
		const bool yes = ui.Push("oui", {p.x + 400, p.B() - 100, 320, 68}, "Confirmer", Sym("check"), kDanger);
		if (no || yes || ui.in.Hit(Button::B))
		{
			question.clear();
			const auto action = std::move(confirmed);
			confirmed = nullptr;
			if (yes && action) action();
		}
	}
}

// ---------------------------------------------------------------- Éléments communs

void Game::Coins(float right, float y)
{
	const std::string n = Num(profile.gold);
	const float w = ui.TextWidth(n, 30, true) + 84;
	ui.Box({right - w, y, w, 56}, 0xd81b1838, 28, 0xff6a5a2a, 2);
	ui.Image({right - w + 6, y + 5, 46, 46}, Sym("coin"));
	ui.Text(right - 20, y + 10, n, 30, kGold, true, 1);
}
void Game::Price(float x, float y, double price, float size)
{
	ui.Image({x, y - size * .12f, size * 1.4f, size * 1.4f}, Sym("coin"));
	ui.Text(x + size * 1.6f, y, Num(price), size, profile.gold >= price ? kGold : kRed, true);
}
void Game::Header(const std::string& icon, const std::string& title)
{
	ui.Image({40, 22, 84, 84}, icon);
	ui.Text(142, 34, title, 48, kWhite, true);
	Coins(ui.W - 40, 34);
}
bool Game::Footer()
{
	if (ui.in.device != Device::Mouse) ui.Hint(ui::Button::A, "Valider");
	const bool back = ui.Hint(ui::Button::B, "Retour");
	ui.Hints(ui.W - 44, 1020);
	return back;
}
/** Condition de déblocage avec sa progression, dans une bande de deux lignes. */
void Game::Lock(const Rect& r, const Condition& c, float size)
{
	const double now = std::min(profile.Progress(c, content), static_cast<double>(c.value));
	ui.Image({r.x, r.y, size * 2, size * 2}, Sym("lock"));
	const float x = r.x + size * 2.4f, w = r.w - size * 2.4f;
	ui.Text(x, r.y, content.Describe(c) + "  (" + Num(now) + "/" + Num(c.value) + ")", size, kSoft, true, 0, w);
	ui.Bar({x, r.y + size * 1.4f, w, 14}, static_cast<float>(now / std::max(1, c.value)), 0xff8a80f0);
}
void Game::WeaponIcon(const Rect& r, const Weapon& w, int evolution) { ui.Image(r, WeaponKey(w, evolution)); }
bool Game::ResourceTile(const std::string& id, const Rect& r, const Resource& res, bool on, bool first)
{
	const bool hit = ui.Tile(id, r, on, first);
	ui.Box({r.x + 10, r.B() - 8, r.w - 20, 4}, kRarity[res.rarity], 2);
	ui.Image(r.Inset(r.w * .1f), "res:" + res.id);
	return hit;
}
void Game::HeroRow(const Rect& r, bool choosing)
{
	const float w = r.w / static_cast<float>(content.heroes.size());
	for (size_t i = 0; i < content.heroes.size(); ++i)
	{
		const rs::Hero& h = content.heroes[i];
		const bool open = profile.IsUnlocked(h.id);
		const Rect t{r.x + w * static_cast<float>(i) + 5, r.y, w - 10, r.h};
		const std::string id = "hero" + N(static_cast<int>(i));
		const bool chosen = choosing ? profile.selectedHero == h.id : shownHero == h.id;
		ui.Tile(id, t, chosen, chosen);
		if (ui.Picked(id)) ShowHero(h.id);
		if (chosen) ui.Group("hero", id);
		const HeroProgress& p = profile.heroes[h.id];
		const float s = std::min(t.w - 8, t.h - 26);
		ui.Image({t.Cx() - s / 2, t.y + 2, s, s}, Bust(h, p.skin, p.Evolution()), open ? kWhite : 0xff4a4668);
		if (!open) ui.Image({t.Cx() - 20, t.y + s * .4f, 40, 40}, Sym("lock"));
		ui.Text(t.Cx(), t.B() - 27, open ? h.name : "???", 18, open ? kWhite : kFaint, true, .5f, t.w - 8);
		if (open) { ui.Box({t.x + 4, t.y + 4, 34, 24}, 0xe01b1838, 10); ui.Text(t.x + 21, t.y + 6, N(p.level), 16, kGold, true, .5f); }
	}
}

// ---------------------------------------------------------------- Accueil et choix de partie

void Game::DrawHome()
{
	Coins(ui.W - 40, 34);
	ui.Image({30, 30, 560, 230}, "fx:glow", 0x606a5aff);
	ui.Text(78, 58, "POLY", 104, 0xff0c0a1c, true);
	ui.Text(72, 50, "POLY", 104, kWhite, true);
	ui.Text(78, 146, "BRAVES", 104, 0xff0c0a1c, true);
	ui.Text(72, 138, "BRAVES", 104, kGold, true);
	struct Entry { const char* name; const char* detail; const char* icon; Screen target; };
	constexpr Entry entries[] = {
		{"Jouer", "Choisir un héros et un monde", "play", Screen::Play}, {"Héros", "Skins, accessoires, compétences", "hero", Screen::Heroes},
		{"Forgeron", "Faire évoluer armes et sorts", "anvil", Screen::Forge}, {"Boutique", "Accessoires pour vos héros", "shop", Screen::Shop},
		{"Ressources", "Butin de chaque monstre", "bag", Screen::Bag}, {"Mode créatif", "Construire ses propres mondes", "palette", Screen::Creative}, {"Options", "", "gear", Screen::Options}, {"Quitter", "", "door", Screen::Home}};
	float y = 268;
	for (const Entry& e : entries)
	{
		const bool play = e.target == Screen::Play, leave = e.target == Screen::Home, narrow = leave || e.target == Screen::Options;
		const float h = play ? 112.f : (narrow ? 74.f : 94.f);
		const Rect r{leave ? 380.f : 64.f, y, narrow ? 304.f : 620.f, h};
		const std::string id = std::string("menu_") + e.icon;
		if (ui.Tile(id, r, false, play, play ? 0xff2f9e5a : 0xe62a2654)) { if (leave) { Save(); quit = true; } else { Open(e.target); return; } }
		ui.Image({r.x + 18, r.y + 9, h - 18, h - 18}, Sym(e.icon));
		if (narrow) ui.Text(r.x + h + 24, r.Cy() - 17, e.name, 28, kWhite, true);
		else { ui.Text(r.x + h + 24, r.Cy() - 37, e.name, play ? 40.f : 30.f, kWhite, true); ui.Text(r.x + h + 24, r.Cy() + (play ? 12.f : 5.f), e.detail, 20, play ? 0xffd8ffe4 : kSoft); }
		if (e.target != Screen::Options) y += h + 12; // Options et Quitter partagent la dernière ligne
	}
	const rs::Hero& h = Shown();
	const HeroProgress& p = profile.heroes[h.id];
	const Rect card{ui.W - 600, 846, 560, 140};
	ui.Panel(card);
	WeaponIcon({card.x + 20, card.y + 20, 100, 100}, h.weapon, p.Evolution());
	ui.Text(card.x + 140, card.y + 18, h.name + " " + h.title, 30, kWhite, true, 0, 390);
	ui.Text(card.x + 140, card.y + 58, h.evolutions[static_cast<size_t>(p.Evolution())].name + " — niveau " + N(p.level), 21, kGold, true, 0, 390);
	ui.Bar({card.x + 140, card.y + 96, 390, 20}, p.level >= kMaxLevel ? 1.f : static_cast<float>(p.xp / HeroXpToNext(p.level)), 0xff5aa8ff);
	if (ui.in.device != Device::Mouse) ui.Hint(ui::Button::A, "Choisir");
	ui.Hints(ui.W - 44, 1020);
}

void Game::DrawPlay()
{
	Header(Sym("play"), "Nouvelle partie");
	const Rect p{40, 124, 1240, 872};
	ui.Panel(p);
	ui.Text(p.x + 30, p.y + 16, "Votre héros", 26, kGold, true);
	HeroRow({p.x + 25, p.y + 54, p.w - 50, 136}, true);
	const rs::Hero& h = Shown();
	if (!profile.IsUnlocked(h.id)) Lock({p.x + 230, p.y + 12, p.w - 260, 40}, h.unlock, 17);
	ui.Text(p.x + 30, p.y + 206, "Le monde", 26, kGold, true);
	const Rect view{p.x + 25, p.y + 244, p.w - 50, 412};
	std::vector<const World*> worlds;
	for (const World& w : content.worlds) worlds.push_back(&w);
	for (const World& w : profile.customWorlds) worlds.push_back(&w);
	const World* selected = profile.FindCustomWorld(profile.selectedWorld);
	if (!selected) selected = content.FindWorld(profile.selectedWorld);
	const World* shown = selected;
	bool launch = false;
	ui.BeginScroll("mondes", view);
	const float cw = view.w / 5, ch = 200;
	float bottom = view.y;
	for (size_t i = 0; i < worlds.size(); ++i)
	{
		const World& w = *worlds[i];
		const bool open = w.custom ? Battle::Playable(w) : profile.IsUnlocked(w.id);
		const Rect t{view.x + cw * static_cast<float>(i % 5) + 6, ui.ScrollY() + ch * static_cast<float>(i / 5) + 8, cw - 12, ch - 16};
		const std::string id = "monde" + N(static_cast<int>(i));
		const bool chosen = &w == selected;
		if (ui.Tile(id, t, chosen, false) && open)
		{
			if (chosen) launch = true; // valider une seconde fois lance la partie
			else { profile.selectedWorld = w.id; if (!w.custom) ShowHub(); }
		}
		if (chosen) ui.Group("monde", id);
		if (ui.Focused(id)) shown = &w;
		ui.Image({t.Cx() - 68, t.y + 4, 136, 136}, w.custom ? IconMaker::WorldKey(w) : "world:" + w.id, open ? kWhite : 0xff4a4668);
		if (!open) ui.Image({t.Cx() - 28, t.y + 46, 56, 56}, Sym("lock"));
		ui.Text(t.Cx(), t.B() - 38, w.name, 20, open ? kWhite : kFaint, true, .5f, t.w - 14);
		bottom = std::max(bottom, t.B());
	}
	ui.EndScroll(bottom);
	if (shown)
	{
		const Rect d{p.x + 25, p.y + 672, p.w - 50, 184};
		ui.Box(d, 0xff211d44, 18);
		const bool open = shown->custom || profile.IsUnlocked(shown->id);
		ui.Text(d.x + 24, d.y + 14, shown->name, 28, kWhite, true);
		if (open)
		{
			ui.Text(d.x + 24, d.y + 52, shown->custom ? "Monde créatif" : shown->description, 20, kSoft, false, 0, d.w - 300);
			ui.Image({d.R() - 250, d.y + 12, 44, 44}, Sym("trophy"));
			ui.Text(d.R() - 198, d.y + 20, "Record : vague " + Num(profile.Counter("world_wave:" + shown->id)), 20, kGold, true, 0, 180);
		}
		else Lock({d.x + 24, d.y + 50, 700, 40}, shown->unlock, 18);
		float x = d.x + 20;
		const auto face = [&](const Monster& m)
		{
			ui.Box({x, d.y + 92, 82, 82}, m.IsBoss() ? 0xff4a2444 : kCard, 14, m.IsBoss() ? 0xffd05a7a : kLine, 2);
			ui.Image({x + 4, d.y + 96, 74, 74}, IconMaker::MonsterKey(m), open ? kWhite : 0xff28243c);
			x += 92;
		};
		for (const Monster& m : shown->monsters) face(m);
		x += 24;
		for (const Monster& m : shown->bosses) face(m);
	}
	const float side = ui.W - p.R() - 80;
	launch |= ui.Push("lancer", {p.R() + 40, 886, side, 104}, "Lancer la partie", Sym("play"), kPrimary, true, true, 34);
	launch |= ui.Hint(ui::Button::Start, "Lancer");
	if (Footer()) { Open(Screen::Home); return; }
	if (launch) StartBattle();
}

// ---------------------------------------------------------------- Héros

void Game::DrawHeroes()
{
	Header(Sym("hero"), "Héros");
	const Rect p{40, 124, 1240, 872};
	ui.Panel(p);
	HeroRow({p.x + 20, p.y + 16, p.w - 40, 136}, false);
	const rs::Hero& h = Shown();
	const HeroProgress& progress = profile.heroes[h.id];
	const int points = profile.SkillPointsLeft(h);
	ui.Text(p.x + 30, p.y + 162, h.name + " " + h.title, 32, kWhite, true);
	if (profile.IsUnlocked(h.id)) ui.Text(p.R() - 30, p.y + 168, h.evolutions[static_cast<size_t>(progress.Evolution())].name + " — niveau " + N(progress.level) + "/100", 24, kGold, true, 1);
	else Lock({p.x + 480, p.y + 160, 730, 40}, h.unlock, 18);
	ui.Tabs("onglet", {p.x + 20, p.y + 212, p.w - 40, 60}, {{Sym("book"), "Profil"}, {Sym("palette"), "Skins"}, {Sym("bag"), "Accessoires"}, {Sym("skill"), "Compétences" + (points > 0 ? " (" + N(points) + ")" : "")}}, heroTab);
	const Rect body{p.x + 20, p.y + 288, p.w - 40, p.h - 304};
	if (heroTab == 0) DrawHeroProfile(body, h);
	else if (heroTab == 1) DrawSkins(body, h);
	else if (heroTab == 2) DrawEquipment(body, h);
	else DrawSkills(body, h);
	if (heroTab == 3 && ui.Hint(ui::Button::X, "Réinitialiser")) Ask("Reprendre tous les points de compétence de " + h.name + " ? C'est gratuit.", [this, &h] { profile.ResetSkills(h); Save(); });
	if (screen == Screen::Heroes && Footer()) Open(Screen::Home);
}
void Game::DrawHeroProfile(const Rect& r, const rs::Hero& h)
{
	const HeroProgress& progress = profile.heroes[h.id];
	const int evolution = progress.Evolution();
	ui.Bar({r.x + 10, r.y + 2, r.w - 20, 22}, progress.level >= kMaxLevel ? 1.f : static_cast<float>(progress.xp / HeroXpToNext(progress.level)), 0xff5aa8ff);
	ui.Paragraph({r.x + 12, r.y + 36, r.w - 24, 30}, h.description, 21, kSoft, false, 0, 1);
	const Rect w{r.x, r.y + 74, r.w, 130};
	ui.Box(w, kCard, 20, kLine, 2);
	WeaponIcon({w.x + 16, w.y + 12, 106, 106}, h.weapon, evolution);
	ui.Text(w.x + 142, w.y + 18, h.weapon.name, 28, kWhite, true);
	ui.Text(w.R() - 24, w.y + 22, h.weapon.type == "arme" ? "Arme unique" : "Sort unique", 20, kGold, true, 1);
	ui.Paragraph({w.x + 142, w.y + 58, w.w - 170, 60}, h.weapon.description, 21, kSoft, false, 0, 2);
	ui.Text(r.x + 12, r.y + 220, "Évolutions (automatiques, tous les 20 niveaux)", 22, kGold, true);
	const float cw = r.w / 5;
	for (int e = 0; e < kEvolutions; ++e)
	{
		const HeroEvolution& evo = h.evolutions[static_cast<size_t>(e)];
		const bool reached = e <= evolution;
		const Rect t{r.x + cw * static_cast<float>(e) + 5, r.y + 256, cw - 10, r.h - 260};
		ui.Box(t, e == evolution ? 0xff3b3578 : kCard, 18, e == evolution ? kGold : kLine, 2);
		ui.Image({t.Cx() - 74, t.y + 6, 148, 148}, "hero:" + h.id + ":" + progress.skin + ":" + N(e), reached ? kWhite : 0xff3a3658);
		ui.Text(t.Cx(), t.y + 160, evo.name, 21, reached ? kWhite : kSoft, true, .5f, t.w - 16);
		ui.Text(t.Cx(), t.y + 188, "Niveau " + N(e * kLevelsPerEvolution + 1), 18, reached ? kGold : kFaint, true, .5f);
		ui.Paragraph({t.x + 10, t.y + 214, t.w - 20, 80}, content.Describe(evo.stats), 17, kSoft, false, .5f, 4);
	}
}
void Game::DrawSkins(const Rect& r, const rs::Hero& h)
{
	HeroProgress& progress = profile.heroes[h.id];
	const float cw = r.w / 5, ch = (r.h - 70) / 2;
	for (size_t i = 0; i < h.skins.size(); ++i)
	{
		const Skin& s = h.skins[i];
		const bool has = profile.IsUnlocked(s.id), worn = progress.skin == s.id;
		const Rect t{r.x + cw * static_cast<float>(i % 5) + 5, r.y + ch * static_cast<float>(i / 5), cw - 10, ch - 10};
		const std::string id = "skin" + N(static_cast<int>(i));
		if (ui.Tile(id, t, worn, worn) && has) { profile.SetSkin(h, s); Save(); }
		const float size = t.h - 42;
		ui.Image({t.Cx() - size / 2, t.y + 4, size, size}, Bust(h, s.id, progress.Evolution()), has ? kWhite : 0xff5a5678);
		if (!has) ui.Image({t.R() - 52, t.y + 8, 44, 44}, Sym("lock"));
		if (worn) ui.Image({t.R() - 48, t.y + 8, 40, 40}, Sym("check"));
		ui.Text(t.Cx(), t.B() - 34, s.name, 20, has ? kWhite : kSoft, true, .5f, t.w - 14);
		if (ui.Focused(id))
		{
			if (has) ui.Text(r.x + 12, r.B() - 52, s.name + (worn ? " — porté" : " — valider pour le porter"), 24, worn ? kGreen : kWhite, true);
			else Lock({r.x + 12, r.B() - 56, r.w - 24, 50}, s.unlock, 22);
		}
	}
}
void Game::DrawEquipment(const Rect& r, const rs::Hero& h)
{
	constexpr const char* slots[3] = {"tete", "dos", "bijou"};
	constexpr const char* names[3] = {"Tête", "Dos", "Bijoux et compagnons"};
	const HeroProgress& progress = profile.heroes[h.id];
	tryOn.clear();
	const float ch = (r.h - 62) / 3;
	for (int row = 0; row < 3; ++row)
	{
		const float y = r.y + ch * static_cast<float>(row);
		ui.Text(r.x + 10, y, names[row], 21, kGold, true);
		int col = 0;
		for (const Accessory& a : content.accessories)
		{
			if (a.slot != slots[row]) continue;
			const Rect t{r.x + r.w / 10 * static_cast<float>(col) + 5, y + 30, r.w / 10 - 10, ch - 42};
			const std::string id = "acc" + N(row) + "_" + N(col);
			const bool has = profile.accessories.count(a.id) > 0;
			const auto worn = progress.equipment.find(a.slot);
			const bool on = worn != progress.equipment.end() && worn->second == a.id;
			if (ui.Tile(id, t, on))
			{
				if (has) { profile.ToggleEquip(h.id, a); Save(); }
				else if (profile.IsUnlocked(h.id)) { shownItem = a.id; Open(Screen::Shop); return; }
			}
			const float s = std::min(t.w, t.h) - 14;
			ui.Image({t.Cx() - s / 2, t.Cy() - s / 2, s, s}, "acc:" + a.id, has ? kWhite : 0xff4a4668);
			if (!has) ui.Image({t.R() - 36, t.y + 4, 32, 32}, Sym("lock"));
			if (ui.Focused(id))
			{
				tryOn = a.id;
				ui.Text(r.x + 12, r.B() - 54, a.name, 24, kWhite, true);
				ui.Text(r.x + 12, r.B() - 26, content.Describe(a.stats), 20, kSoft);
				ui.Text(r.R() - 12, r.B() - 44, has ? (on ? "Équipé — valider pour retirer" : "Valider pour équiper") : "En vente à la boutique", 21, on ? kGreen : kGold, true, 1);
			}
			++col;
		}
	}
}
void Game::DrawSkills(const Rect& r, const rs::Hero& h)
{
	const float cw = r.w / 3, ch = 84;
	const auto node = [&](const SkillNode& n, Rect t, bool first)
	{
		const int rank = profile.SkillRank(h.id, n.id);
		const bool can = profile.CanLearn(h, n), full = rank >= n.maxRank;
		const std::string id = "noeud_" + n.id;
		if (ui.Tile(id, t, full, first, rank > 0 ? 0xff37307a : kCard)) { if (profile.Learn(h, n)) { Cue(Sfx::Learn); Save(); } else Cue(Sfx::Denied); }
		ui.Box({t.x + 8, t.y + 8, t.h - 16, t.h - 16}, 0xff1b1838, 14);
		ui.Image({t.x + 11, t.y + 11, t.h - 22, t.h - 22}, Sym(Content::SymbolOf(n.stats, &n.weapon)), rank > 0 || can ? kWhite : 0xff5a5678);
		ui.Text(t.x + t.h + 6, t.y + 12, n.name, 22, rank > 0 || can ? kWhite : kFaint, true, 0, t.w - t.h - 16);
		for (int k = 0; k < n.maxRank; ++k) ui.Box({t.x + t.h + 6 + 20 * static_cast<float>(k), t.B() - 28, 15, 11}, k < rank ? kGold : 0xff141129, 4);
		if (can) ui.Text(t.R() - 16, t.B() - 34, "+", 26, kGreen, true, 1);
		if (!ui.Focused(id)) return;
		std::string effect = content.Describe(n.stats);
		const std::string onWeapon = content.Describe(n.weapon);
		if (!onWeapon.empty()) effect = Join(effect, onWeapon + " (" + h.weapon.name + ")");
		ui.Text(r.x + 12, r.B() - 60, n.name + "  " + N(rank) + "/" + N(n.maxRank), 24, kWhite, true);
		ui.Text(r.x + 12, r.B() - 28, effect + (n.maxRank > 1 ? " par rang" : ""), 21, kSoft, false, 0, r.w - 24);
		const std::string state = full ? "Maximum atteint" : (can ? "Valider pour apprendre (" + N(n.cost) + " pt)" : (n.tier == 4 ? "Une branche doit atteindre son 4e palier" : "Palier précédent ou points insuffisants"));
		ui.Text(r.R() - 12, r.B() - 58, state, 21, can ? kGreen : kGold, true, 1);
	};
	for (int branch = 0; branch < static_cast<int>(h.branches.size()); ++branch)
	{
		const float x = r.x + cw * static_cast<float>(branch);
		ui.Text(x + cw / 2, r.y - 2, h.branches[static_cast<size_t>(branch)], 23, kGold, true, .5f);
		ui.Box({x + 48, r.y + 40, 6, ch * 4 - 30}, 0xff5a4fa0, 3);
		for (const SkillNode& n : h.tree)
			if (n.branch == branch && n.tier < 4) node(n, {x + 7, r.y + 30 + ch * static_cast<float>(n.tier), cw - 14, ch - 10}, branch == 0 && n.tier == 0);
	}
	for (const SkillNode& n : h.tree)
		if (n.tier == 4) node(n, {r.x + cw * .75f, r.y + 38 + ch * 4, cw * 1.5f, ch + 6}, false);
}

// ---------------------------------------------------------------- Forgeron, boutique, ressources

void Game::DrawForge(const Rect& r, const std::vector<const Weapon*>& list)
{
	const Rect left{r.x, r.y, 880, r.h}, right{r.x + 900, r.y, r.w - 900, r.h};
	ui.Panel(left);
	ui.Panel(right);
	const Weapon* shown = nullptr;
	for (const Weapon* w : list) if (w->id == shownWeapon) shown = w;
	if (!shown && !list.empty()) { shown = list.front(); shownWeapon = shown->id; }
	ui.Image({left.x + 20, left.y + 14, 84, 84}, "npc:brom");
	ui.Paragraph({left.x + 120, left.y + 22, left.w - 150, 80}, "« Apporte-moi de l'or et des ressources, et je ferai évoluer ton équipement. Sans évolution, il ne progressera plus. »", 21, kSoft, false, 0, 3);
	float y = left.y + 112;
	for (const char* type : {"arme", "sort"})
	{
		int i = 0;
		for (const Weapon* w : list)
		{
			if (w->type != type) continue;
			if (i == 0) { ui.Text(left.x + 26, y, std::string(type) == "arme" ? "Armes" : "Sorts", 24, kGold, true); y += 36; }
			const float cw = (left.w - 40) / 5;
			const Rect t{left.x + 20 + cw * static_cast<float>(i % 5) + 5, y + 164 * static_cast<float>(i / 5), cw - 10, 152};
			const WeaponProgress& p = profile.weapons[w->id];
			const std::string id = "arme_" + w->id;
			if (ui.Tile(id, t, w == shown, w == shown)) { shownWeapon = w->id; shown = w; ui.Focus("evoluer"); }
			else if (ui.Picked(id)) { shownWeapon = w->id; shown = w; }
			WeaponIcon({t.Cx() - 48, t.y + 6, 96, 96}, *w, p.evolution);
			ui.Text(t.Cx(), t.B() - 48, w->name, 17, kWhite, true, .5f, t.w - 10);
			ui.Bar({t.x + 14, t.B() - 22, t.w - 28, 13}, p.Blocked() ? 1.f : static_cast<float>(p.xp / WeaponXpToNext(p.level)), p.Blocked() && p.level < kMaxLevel ? 0xffff7a5a : 0xff5aa8ff);
			ui.Box({t.x + 5, t.y + 5, 38, 26}, 0xe01b1838, 10);
			ui.Text(t.x + 24, t.y + 8, N(p.level), 17, kGold, true, .5f);
			if (profile.CanEvolve(*w)) ui.Image({t.R() - 46, t.y + 4, 42, 42}, Sym("anvil"));
			++i;
		}
		if (i) y += 164 * static_cast<float>((i + 4) / 5) + 6;
	}
	if (shown) DrawWeapon(right.Inset(24), *shown);
	else ui.Text(right.Cx(), right.Cy() - 20, "Aucune arme ou sort commun", 26, kSoft, true, .5f);
}
void Game::DrawWeapon(const Rect& r, const Weapon& w)
{
	const WeaponProgress& p = profile.weapons[w.id];
	const size_t current = static_cast<size_t>(p.evolution);
	ui.Image({r.x - 20, r.y - 24, 190, 190}, "fx:glow", 0x70000000u | w.evolutions[current].color);
	WeaponIcon({r.x, r.y - 4, 150, 150}, w, p.evolution);
	ui.Text(r.x + 170, r.y, w.name, 34, kWhite, true, 0, r.w - 170);
	ui.Paragraph({r.x + 170, r.y + 44, r.w - 170, 50}, w.description, 20, kSoft, false, 0, 2);
	ui.Text(r.x + 170, r.y + 100, "Niveau " + N(p.level) + "/100", 20, kGold, true);
	ui.Bar({r.x + 330, r.y + 104, r.w - 330, 18}, p.Blocked() ? 1.f : static_cast<float>(p.xp / WeaponXpToNext(p.level)), p.Blocked() && p.level < kMaxLevel ? 0xffff7a5a : 0xff5aa8ff);
	float y = r.y + 154;
	for (size_t e = 0; e < w.evolutions.size(); ++e)
	{
		const Rect t{r.x, y, r.w, 72};
		const bool reached = e <= current;
		ui.Box(t, e == current ? 0xff3b3578 : 0xff211d44, 16, e == current ? kGold : 0xff35305e, 2);
		WeaponIcon({t.x + 10, t.y + 5, 62, 62}, w, static_cast<int>(e));
		ui.Text(t.x + 86, t.y + 9, w.evolutions[e].name, 22, reached ? kWhite : kSoft, true, 0, t.w - 150);
		ui.Text(t.x + 86, t.y + 40, e == 0 ? "Forme de base" : content.Describe(w.evolutions[e].mods), 18, reached ? kSoft : kFaint, false, 0, t.w - 110);
		if (reached) ui.Image({t.R() - 42, t.y + 8, 30, 30}, Sym("check"));
		y += 80;
	}
	if (current + 1 >= w.evolutions.size())
	{
		ui.Image({r.Cx() - 60, y + 30, 120, 120}, Sym("trophy"));
		ui.Text(r.Cx(), y + 160, "Évolution finale atteinte", 26, kGold, true, .5f);
		return;
	}
	const WeaponEvolution& next = w.evolutions[current + 1];
	const float cw = r.w / static_cast<float>(next.cost.size() + 1), top = y + 4, h = r.B() - 92 - top;
	const auto cell = [&](int i, const std::string& icon, const std::string& name, const std::string& count, bool enough, uint32_t border) -> Rect
	{
		const Rect t{r.x + cw * static_cast<float>(i) + (i ? 6.f : 0.f), top, cw - (i ? 6.f : 0.f), h};
		ui.Box(t, 0xff211d44, 16, border, 2);
		ui.Image({t.x + 10, t.y + 10, 78, 78}, icon);
		ui.Paragraph({t.x + 96, t.y + 10, t.w - 102, 48}, name, 18, kWhite, true, 0, 2);
		ui.Text(t.x + 96, t.y + 62, count, 21, enough ? kGreen : kRed, true, 0, t.w - 100);
		return t;
	};
	cell(0, Sym("coins"), "Or", Num(next.gold), profile.gold >= next.gold, 0xff8a6a2a);
	for (size_t i = 0; i < next.cost.size(); ++i)
	{
		const Resource* res = content.FindResource(next.cost[i].id);
		if (!res) continue;
		const int have = Owned(res->id);
		const Rect t = cell(static_cast<int>(i) + 1, "res:" + res->id, res->name, N(have) + "/" + N(next.cost[i].count), have >= next.cost[i].count, kRarity[res->rarity]);
		if (const Monster* m = content.FindMonster(res->source)) { ui.Image({t.x + 12, t.B() - 50, 44, 44}, IconMaker::MonsterKey(*m)); ui.Text(t.x + 62, t.B() - 38, m->name, 17, kSoft, false, 0, t.w - 70); }
	}
	const std::string label = p.Blocked() ? "Faire évoluer : " + next.name : "Niveau " + N(p.Cap()) + " requis";
	if (ui.Push("evoluer", {r.x, r.B() - 76, r.w, 72}, label, Sym("anvil"), kPrimary, profile.CanEvolve(w), false, 26)) Evolve(w);
}

void Game::DrawShop()
{
	Header(Sym("shop"), "Boutique");
	const Rect p{40, 124, 1240, 872};
	ui.Panel(p);
	constexpr const char* slots[3] = {"tete", "dos", "bijou"};
	constexpr const char* names[3] = {"Tête", "Dos", "Bijoux et compagnons"};
	const rs::Hero& h = Shown();
	tryOn.clear();
	const float ch = 238, cw = (p.w - 40) / 10;
	for (int row = 0; row < 3; ++row)
	{
		const float y = p.y + 16 + ch * static_cast<float>(row);
		ui.Text(p.x + 30, y, names[row], 24, kGold, true);
		int col = 0;
		for (const Accessory& a : content.accessories)
		{
			if (a.slot != slots[row]) continue;
			const bool has = profile.accessories.count(a.id) > 0;
			const Rect t{p.x + 20 + cw * static_cast<float>(col) + 5, y + 36, cw - 10, ch - 52};
			const std::string id = "acc" + N(row) + "_" + N(col);
			if (ui.Tile(id, t, has, shownItem.empty() ? row == 0 && col == 0 : a.id == shownItem))
			{
				if (has) Say("acc:" + a.id, "Déjà acheté : il s'équipe dans l'écran Héros.");
				else if (profile.Buy(a))
				{
					// L'achat est porté tout de suite par le héros affiché.
					profile.ToggleEquip(h.id, a);
					Cue(Sfx::Buy);
					Say("acc:" + a.id, "Acheté : " + a.name, kGold);
					Save();
				}
				else { Cue(Sfx::Denied); Say(Sym("coin"), "Pas assez d'or.", kRed); }
			}
			ui.Image({t.x + 5, t.y + 14, t.w - 10, t.w - 10}, "acc:" + a.id);
			if (has) { ui.Image({t.Cx() - 17, t.B() - 44, 34, 34}, Sym("check")); }
			else
			{
				const float w = ui.TextWidth(N(a.price), 20, true) + 32;
				Price(t.Cx() - w / 2, t.B() - 38, a.price, 20);
			}
			if (ui.Focused(id))
			{
				tryOn = a.id;
				const Rect d{p.x + 25, p.B() - 122, p.w - 50, 104};
				ui.Box(d, 0xff211d44, 18, kLine, 2);
				ui.Image({d.x + 14, d.y + 8, 88, 88}, "acc:" + a.id);
				ui.Text(d.x + 122, d.y + 18, a.name, 28, kWhite, true);
				ui.Text(d.x + 122, d.y + 58, content.Describe(a.stats), 22, kSoft);
				if (has) ui.Text(d.R() - 28, d.y + 36, "Possédé", 26, kGreen, true, 1);
				else { ui.Text(d.R() - 28, d.y + 58, profile.gold >= a.price ? "Valider pour acheter" : "Pas assez d'or", 21, profile.gold >= a.price ? kGreen : kRed, true, 1); Price(d.R() - 40 - ui.TextWidth(Num(a.price), 28, true) - 34, d.y + 18, a.price, 28); }
			}
			++col;
		}
	}
	ui.Text(ui.W - 40, 940, "Essayé par " + h.name, 22, kSoft, true, 1);
	if (Footer()) { shownItem.clear(); Open(Screen::Home); }
}

void Game::DrawBag()
{
	Header(Sym("bag"), "Ressources");
	const Rect left{40, 124, 380, 872}, right{440, 124, ui.W - 480, 872};
	ui.Panel(left);
	ui.Panel(right);
	for (size_t i = 0; i < content.worlds.size(); ++i)
	{
		const World& w = content.worlds[i];
		const Rect t{left.x + 16, left.y + 16 + 84.5f * static_cast<float>(i), left.w - 32, 76};
		const std::string id = "monde" + N(static_cast<int>(i));
		const bool on = bagWorld == static_cast<int>(i);
		ui.Tile(id, t, on, on);
		if (ui.Picked(id)) bagWorld = static_cast<int>(i);
		ui.Image({t.x + 8, t.y + 2, 72, 72}, "world:" + w.id);
		ui.Text(t.x + 92, t.Cy() - 14, w.name, 22, on ? kWhite : kSoft, true, 0, t.w - 104);
	}
	const int before = bagWorld;
	if (ui.Hint(ui::Button::LB, "Monde précédent")) bagWorld = (bagWorld + 9) % 10;
	if (ui.Hint(ui::Button::RB, "Monde suivant")) bagWorld = (bagWorld + 1) % 10;
	if (bagWorld != before) ui.Focus("monde" + N(bagWorld));
	const World& w = content.worlds[static_cast<size_t>(bagWorld)];
	std::vector<const Monster*> all;
	for (const Monster& m : w.monsters) all.push_back(&m);
	for (const Monster& m : w.bosses) all.push_back(&m);
	const float cw = (right.w - 40) / 2, ch = (right.h - 32) / 4;
	for (size_t i = 0; i < all.size(); ++i)
	{
		const Monster& m = *all[i];
		const Rect t{right.x + 20 + cw * static_cast<float>(i % 2) + 6, right.y + 16 + ch * static_cast<float>(i / 2) + 5, cw - 12, ch - 10};
		ui.Box(t, m.IsBoss() ? 0xff402348 : kCard, 20, m.IsBoss() ? 0xffd05a7a : kLine, 2);
		ui.Image({t.x + 8, t.y + 8, 142, 142}, IconMaker::MonsterKey(m));
		ui.Text(t.x + 79, t.B() - 38, m.name, 20, m.IsBoss() ? kGold : kWhite, true, .5f, 148);
		for (int k = 0; k < 3; ++k)
		{
			const Resource* res = content.FindResource(m.resources[static_cast<size_t>(k)]);
			if (!res) continue;
			const float w3 = (t.w - 172) / 3;
			const Rect c{t.x + 164 + w3 * static_cast<float>(k), t.y + 12, w3 - 8, t.h - 24};
			const int have = Owned(res->id);
			ui.Box(c, 0xff1b1838, 14, kRarity[k], 2);
			ui.Image({c.Cx() - 46, c.y + 6, 92, 92}, "res:" + res->id, have ? kWhite : 0xff6a6688);
			ui.Paragraph({c.x + 6, c.y + 102, c.w - 12, 44}, res->name, 16, kSoft, true, .5f, 2);
			ui.Text(c.Cx(), c.B() - 32, "× " + N(have), 22, have ? kWhite : kFaint, true, .5f);
		}
	}
	for (int k = 0; k < 3; ++k) { ui.Box({460 + 220.f * static_cast<float>(k), 1032, 18, 18}, kRarity[k], 9); ui.Text(486 + 220.f * static_cast<float>(k), 1028, kRarityName[k], 20, kSoft, true); }
	if (Footer()) Open(Screen::Home);
}

// ---------------------------------------------------------------- Mode créatif

void Game::DrawCreative()
{
	Header(Sym("palette"), "Mode créatif");
	const Rect p{40, 124, ui.W - 80, 872};
	ui.Panel(p);
	ui.Text(p.x + 30, p.y + 18, "Nouveau monde : choisissez une ambiance", 26, kGold, true);
	const float cw = (p.w - 50) / 10;
	for (size_t i = 0; i < content.worlds.size(); ++i)
	{
		const World& theme = content.worlds[i];
		const Rect t{p.x + 25 + cw * static_cast<float>(i) + 5, p.y + 58, cw - 10, 196};
		if (ui.Tile("theme" + N(static_cast<int>(i)), t, false, i == 0)) { const std::string id = profile.CreateWorld(theme, content).id; EditWorld(id); return; }
		ui.Image({t.x + 6, t.y + 6, t.w - 12, t.w - 12}, "world:" + theme.id);
		ui.Image({t.R() - 46, t.y + 6, 40, 40}, Sym("plus"));
		ui.Text(t.Cx(), t.B() - 34, theme.name, 18, kWhite, true, .5f, t.w - 12);
	}
	ui.Text(p.x + 30, p.y + 272, "Mes mondes (" + N(static_cast<int>(profile.customWorlds.size())) + ")", 26, kGold, true);
	const Rect view{p.x + 30, p.y + 312, p.w - 70, 510};
	ui.BeginScroll("mes_mondes", view);
	float y = ui.ScrollY() + 8;
	if (profile.customWorlds.empty()) ui.Text(view.Cx(), y + 190, "Aucun monde pour l'instant : créez le premier !", 26, kSoft, true, .5f);
	for (const World& w : profile.customWorlds)
	{
		const Rect t{view.x + 6, y, view.w - 12, 130};
		ui.Box(t, kCard, 20, kLine, 2);
		ui.Image({t.x + 10, t.y + 5, 120, 120}, IconMaker::WorldKey(w));
		ui.Text(t.x + 146, t.y + 16, w.name, 28, kWhite, true, 0, 480);
		ui.Text(t.x + 146, t.y + 54, N(static_cast<int>(w.placed.size())) + " décors", 20, kSoft);
		float x = t.x + 146;
		for (const auto* list : {&w.monsters, &w.bosses}) for (const Monster& m : *list) { ui.Image({x, t.y + 78, 48, 48}, IconMaker::MonsterKey(m)); x += 54; }
		const std::string id = w.id;
		if (ui.Push("jouer_" + id, {t.R() - 760, t.y + 32, 240, 66}, "Jouer", Sym("play"), kPrimary, Battle::Playable(w))) { profile.selectedWorld = id; Open(Screen::Play); return ui.EndScroll(y); }
		if (ui.Push("modifier_" + id, {t.R() - 505, t.y + 32, 240, 66}, "Modifier", Sym("palette"))) { EditWorld(id); return ui.EndScroll(y); }
		if (ui.Push("effacer_" + id, {t.R() - 250, t.y + 32, 230, 66}, "Supprimer", Sym("trash"), kDanger)) Ask("Supprimer définitivement « " + w.name + " » ?", [this, id] { profile.DeleteWorld(id); profile.Prepare(content); Save(); });
		y += 144;
	}
	ui.EndScroll(y);
	ui.Text(p.x + 30, p.B() - 38, "Vos mondes rapportent expérience, or et ressources, mais ne comptent pas pour les déblocages.", 20, kSoft);
	if (Footer()) Open(Screen::Home);
}

void Game::DrawWorldEditor()
{
	World* w = Edited();
	if (!w) { Open(Screen::Creative); return; }
	const bool pad = ui.in.device != Device::Mouse;
	const std::vector<std::string> kinds = content.PropKinds();
	if (onField)
	{
		// Pose au stick : l'interface s'efface pour laisser voir le terrain.
		size_t at = 0;
		for (size_t i = 0; i < kinds.size(); ++i) if (kinds[i] == brush) at = i;
		if (ui.Hint(ui::Button::LB, "Décor précédent")) { brush = kinds[(at + kinds.size() - 1) % kinds.size()]; eraser = false; }
		if (ui.Hint(ui::Button::RB, "Décor suivant")) { brush = kinds[(at + 1) % kinds.size()]; eraser = false; }
		if (ui.Hint(ui::Button::Y, eraser ? "Pinceau" : "Gomme")) eraser = !eraser;
		ui.Hint(ui::Button::A, eraser ? "Effacer" : "Poser"); // traité par Game::Frame
		const bool leave = ui.Hint(ui::Button::B, "Menu");
		const Rect t{40, 40, 420, 120};
		ui.Panel(t);
		ui.Image({t.x + 12, t.y + 10, 100, 100}, eraser ? Sym("eraser") : "prop:" + brush);
		ui.Text(t.x + 128, t.y + 26, eraser ? "Gomme" : PropName(brush), 26, kWhite, true, 0, 270);
		ui.Text(t.x + 128, t.y + 64, N(static_cast<int>(w->placed.size())) + "/400 décors", 20, kSoft);
		ui.Box({0, 1004, ui.W, 76}, 0xb0141030, 0);
		ui.Hints(ui.W - 44, 1020);
		if (leave || ui.in.device == Device::Mouse) onField = false;
		return;
	}
	const Rect p{30, 30, 620, 960};
	ui.Panel(p);
	if (ui.Tile("nom", {p.x + 20, p.y + 18, p.w - 40, 74}, false, false)) { naming = Naming::World; draft = w->name; }
	ui.Image({p.x + 28, p.y + 23, 64, 64}, Sym("book"));
	ui.Text(p.x + 104, p.y + 38, w->name, 28, kWhite, true, 0, p.w - 160);
	ui.Tabs("edit", {p.x + 16, p.y + 106, p.w - 32, 58}, {{Sym("palette"), ""}, {"world:" + content.worlds.front().id, ""}, {Sym("skullsign"), ""}, {Sym("play"), ""}}, editorTab);
	const Rect r{p.x + 20, p.y + 180, p.w - 40, p.h - 200};
	bool field = false;
	if (editorTab == 0)
	{
		ui.Text(r.x + 4, r.y, eraser ? "Décor : gomme" : "Décor : " + PropName(brush), 24, kGold, true);
		const Rect view{r.x, r.y + 38, r.w - 14, 430};
		ui.BeginScroll("decors", view);
		const float cw = view.w / 5;
		float bottom = view.y;
		for (size_t i = 0; i <= kinds.size(); ++i)
		{
			const Rect t{view.x + cw * static_cast<float>(i % 5) + 5, ui.ScrollY() + 8 + cw * static_cast<float>(i / 5), cw - 10, cw - 10};
			const bool rub = i == 0;
			if (ui.Tile("decor" + N(static_cast<int>(i)), t, rub ? eraser : !eraser && brush == kinds[i - 1], i == 1))
			{
				eraser = rub;
				if (!rub) brush = kinds[i - 1];
				field = pad; // à la manette, choisir un décor passe directement à la pose
			}
			ui.Image(t.Inset(8), rub ? Sym("eraser") : "prop:" + kinds[i - 1]);
			bottom = t.B();
		}
		ui.EndScroll(bottom);
		ui.Slider("taille", {r.x, r.y + 482, r.w, 76}, "Taille du décor", brushScale, .5f, 2.5f, true);
		if (ui.Push("hasard", {r.x, r.y + 574, r.w / 2 - 6, 66}, "Au hasard", Sym("shuffle")))
			for (const World& theme : content.worlds)
				if (theme.ground == w->ground)
				{
					World random = theme;
					random.seed = rng.Next();
					w->placed = random.Layout();
					ShowStage(*w);
				}
		if (ui.Push("vider", {r.x + r.w / 2 + 6, r.y + 574, r.w / 2 - 6, 66}, "Tout effacer", Sym("trash"), kDanger)) { w->placed.clear(); ShowStage(*w); }
		if (pad) field |= ui.Push("terrain", {r.x, r.y + 654, r.w, 70}, "Placer sur le terrain", Sym("palette"), kPrimary);
		else ui.Paragraph({r.x + 4, r.y + 660, r.w, 60}, "Cliquez sur le terrain pour poser ou effacer. ZQSD : déplacer la vue.", 20, kSoft, false, 0, 2);
	}
	else if (editorTab == 1)
	{
		ui.Text(r.x + 4, r.y, "Ambiance", 24, kGold, true);
		for (size_t i = 0; i < content.worlds.size(); ++i)
		{
			const World& theme = content.worlds[i];
			const Rect t{r.x + r.w / 2 * static_cast<float>(i % 2) + 5, r.y + 42 + 140 * static_cast<float>(i / 2), r.w / 2 - 10, 128};
			if (ui.Tile("ambiance" + N(static_cast<int>(i)), t, theme.ground == w->ground, i == 0)) { w->ground = theme.ground; w->fog = theme.fog; w->light = theme.light; w->description = theme.name; ShowStage(*w); }
			ui.Image({t.x + 6, t.y + 8, 112, 112}, "world:" + theme.id);
			ui.Paragraph({t.x + 124, t.y + 38, t.w - 130, 60}, theme.name, 20, kWhite, true, 0, 2);
		}
	}
	else if (editorTab == 2)
	{
		float y = r.y;
		for (const bool boss : {false, true})
		{
			auto& list = boss ? w->bosses : w->monsters;
			const int limit = boss ? kMaxBosses : kMaxMonsters;
			ui.Text(r.x + 4, y, (boss ? "Boss " : "Monstres ") + N(static_cast<int>(list.size())) + "/" + N(limit), 24, kGold, true);
			y += 38;
			for (int i = 0; i < limit; ++i)
			{
				const Rect t{r.x, y, r.w - 78, 72};
				const std::string id = (boss ? "boss" : "monstre") + N(i);
				if (i < static_cast<int>(list.size()))
				{
					const Monster& m = list[static_cast<size_t>(i)];
					if (ui.Tile(id, t, false, !boss && i == 0)) { EditCreature(boss, i); return; }
					ui.Image({t.x + 8, t.y + 3, 66, 66}, IconMaker::MonsterKey(m));
					ui.Text(t.x + 88, t.y + 22, m.name, 23, kWhite, true, 0, 230);
					for (int k = 0; k < 3; ++k) ui.Image({t.R() - 160 + 50 * static_cast<float>(k), t.y + 13, 46, 46}, "res:" + m.resources[static_cast<size_t>(k)]);
					if (ui.Push(id + "x", {r.R() - 68, y + 2, 68, 64}, "", Sym("trash"), kDanger)) { list.erase(list.begin() + i); break; }
				}
				else if (i == static_cast<int>(list.size()))
				{
					if (ui.Push(id, t, boss ? "Ajouter un boss" : "Ajouter un monstre", Sym("plus"), 0xff33507a, true, !boss && i == 0))
					{
						// Modèle de départ différent à chaque ajout.
						const World& source = content.worlds[static_cast<size_t>(rng.Int(static_cast<int>(content.worlds.size())))];
						const auto& models = boss ? source.bosses : source.monsters;
						list.push_back(MakeCustomMonster(models[static_cast<size_t>(rng.Int(static_cast<int>(models.size())))], i + 1));
						SanitizeCustomWorld(*w, content);
						break;
					}
				}
				y += 80;
			}
			y += 12;
		}
	}
	else
	{
		ui.Image({r.Cx() - 150, r.y, 300, 300}, IconMaker::WorldKey(*w));
		ui.Text(r.Cx(), r.y + 310, N(static_cast<int>(w->placed.size())) + " décors, " + N(static_cast<int>(w->monsters.size())) + " monstres, " + N(static_cast<int>(w->bosses.size())) + " boss", 22, kSoft, true, .5f);
		if (ui.Push("jouer", {r.x, r.y + 370, r.w, 90}, "Jouer ce monde", Sym("play"), kPrimary, Battle::Playable(*w), true, 30)) { profile.selectedWorld = w->id; StartBattle(); return; }
		if (ui.Push("supprimer", {r.x, r.y + 480, r.w, 70}, "Supprimer le monde", Sym("trash"), kDanger))
			Ask("Supprimer définitivement « " + w->name + " » ?", [this] { profile.DeleteWorld(editedWorld); profile.Prepare(content); Open(Screen::Creative); });
	}
	if (pad) field |= ui.Hint(ui::Button::X, "Terrain");
	if (field) onField = true;
	if (Footer()) Open(Screen::Creative);
}

void Game::DrawCreatureEditor()
{
	Monster* m = EditedMonster();
	if (!m) { Open(Screen::WorldEditor); return; }
	Header(IconMaker::MonsterKey(*m), editedBoss ? "Éditeur de boss" : "Éditeur de monstre");
	const Rect p{40, 124, 1080, 872};
	ui.Panel(p);
	ui.Tabs("fiche", {p.x + 16, p.y + 16, p.w - 32, 62}, {{Sym("palette"), "Apparence"}, {Sym("damage"), "Combat"}, {Sym("bag"), "Butin"}}, creatureTab);
	const Rect r{p.x + 24, p.y + 96, p.w - 48, p.h - 116};
	if (creatureTab == 0)
	{
		const auto& bodies = models::CreatureBodies();
		std::string label = "Corps : " + Body(m->body).name;
		const float cw = r.w / 10;
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			const BodyInfo info = Body(bodies[i]);
			const Rect t{r.x + cw * static_cast<float>(i % 10) + 4, r.y + 38 + cw * static_cast<float>(i / 10), cw - 8, cw - 8};
			const std::string id = "corps" + N(static_cast<int>(i));
			if (ui.Tile(id, t, m->body == bodies[i], m->body == bodies[i])) m->body = bodies[i];
			if (ui.Focused(id)) label = "Corps : " + info.name;
			ui.Image(t.Inset(5), "mob:" + bodies[i] + ":" + std::to_string(info.c1) + ":" + std::to_string(info.c2) + ":0");
		}
		ui.Text(r.x + 4, r.y, label, 24, kGold, true);
		for (int which = 0; which < 2; ++which)
		{
			const float y = r.y + 50 + cw * 4 + 142 * static_cast<float>(which);
			uint32_t& target = which ? m->color2 : m->color1;
			ui.Text(r.x + 4, y, which ? "Couleur secondaire" : "Couleur principale", 22, kGold, true);
			for (int i = 0; i < 24; ++i)
			{
				const Rect t{r.x + r.w / 12 * static_cast<float>(i % 12) + 5, y + 32 + 52 * static_cast<float>(i / 12), r.w / 12 - 10, 44};
				const std::string id = "teinte" + N(which) + "_" + N(i);
				if (ui.Tile(id, t, target == kSwatches[i], false, 0xff000000u | kSwatches[i])) target = kSwatches[i];
			}
		}
	}
	else if (creatureTab == 1)
	{
		if (ui.Tile("nom", {r.x, r.y, r.w, 76}, false, true)) { naming = Naming::Creature; draft = m->name; }
		ui.Image({r.x + 10, r.y + 6, 64, 64}, Sym("book"));
		ui.Text(r.x + 90, r.y + 20, m->name, 28, kWhite, true);
		const float half = r.w / 2 - 8;
		ui.Slider("taille", {r.x, r.y + 96, half, 84}, "Taille", m->size, editedBoss ? 1.5f : .5f, editedBoss ? 5.f : 2.5f, true);
		if (ui.Slider("vie", {r.x + half + 16, r.y + 96, half, 84}, "Points de vie (vague 1)", m->hp, editedBoss ? 300.f : 5.f, editedBoss ? 20000.f : 1500.f, false)) m->hp = std::round(m->hp);
		if (ui.Slider("degats", {r.x, r.y + 196, half, 84}, "Dégâts", m->damage, 3, 200, false)) m->damage = std::round(m->damage);
		if (ui.Slider("vitesse", {r.x + half + 16, r.y + 196, half, 84}, "Vitesse", m->speed, 80, 500, false)) m->speed = std::round(m->speed);
		ui.Text(r.x + 4, r.y + 308, editedBoss ? "Attaques (enchaînées dans l'ordre choisi)" : "Comportement", 24, kGold, true);
		const int count = editedBoss ? 6 : 7;
		for (int i = 0; i < count; ++i)
		{
			const Named& info = editedBoss ? kAttacks[i] : kBehaviors[i];
			const Rect t{r.x + r.w / 4 * static_cast<float>(i % 4) + 5, r.y + 350 + 186 * static_cast<float>(i / 4), r.w / 4 - 10, 174};
			const Attack attack = static_cast<Attack>(i);
			const auto found = std::find(m->attacks.begin(), m->attacks.end(), attack);
			const bool on = editedBoss ? found != m->attacks.end() : m->behavior == static_cast<Behavior>(i);
			if (ui.Tile("tactique" + N(i), t, on))
			{
				if (!editedBoss) m->behavior = static_cast<Behavior>(i);
				else if (!on) m->attacks.push_back(attack);
				else if (m->attacks.size() > 1) m->attacks.erase(found);
			}
			ui.Image({t.Cx() - 54, t.y + 10, 108, 108}, Sym(info.icon));
			ui.Text(t.Cx(), t.B() - 42, info.name, 22, kWhite, true, .5f, t.w - 12);
		}
	}
	else
	{
		ui.Text(r.x + 4, r.y, "Une ressource par rareté ; les taux ne changent jamais", 22, kGold, true);
		for (int k = 0; k < 3; ++k)
		{
			const Resource* res = content.FindResource(m->resources[static_cast<size_t>(k)]);
			const Rect t{r.x + r.w / 3 * static_cast<float>(k) + 5, r.y + 38, r.w / 3 - 10, 108};
			if (ui.Tile("rarete" + N(k), t, creatureRarity == k, k == 0)) creatureRarity = k;
			if (res) { ui.Image({t.x + 10, t.y + 9, 90, 90}, "res:" + res->id); ui.Paragraph({t.x + 112, t.y + 44, t.w - 120, 60}, res->name, 20, kWhite, true, 0, 2); }
			ui.Text(t.x + 112, t.y + 14, kRarityName[k], 19, kRarity[k], true, 0, t.w - 120);
		}
		const Rect view{r.x, r.y + 162, r.w - 14, r.h - 224};
		const Resource* seen = content.FindResource(m->resources[static_cast<size_t>(creatureRarity)]);
		ui.BeginScroll("butin" + N(creatureRarity), view);
		const float cw = view.w / 9;
		float bottom = view.y;
		int i = 0;
		for (const Resource& res : content.resources)
		{
			if (res.rarity != creatureRarity) continue;
			const Rect t{view.x + cw * static_cast<float>(i % 9) + 5, ui.ScrollY() + 8 + cw * static_cast<float>(i / 9), cw - 10, cw - 10};
			const std::string id = "butin_" + res.id;
			std::string& slot = m->resources[static_cast<size_t>(creatureRarity)];
			if (ResourceTile(id, t, res, slot == res.id)) slot = res.id;
			if (ui.Focused(id)) seen = &res;
			bottom = t.B();
			++i;
		}
		ui.EndScroll(bottom);
		if (seen) { ui.Image({r.x + 4, r.B() - 52, 52, 52}, "res:" + seen->id); ui.Text(r.x + 68, r.B() - 40, seen->name, 24, kWhite, true); }
	}
	ui.Text(ui.W - 60, 940, m->name, 30, kWhite, true, 1);
	if (Footer()) Open(Screen::WorldEditor);
}

// ---------------------------------------------------------------- En partie

void Game::DrawToasts()
{
	float y = screen == Screen::Battle ? 190.f : 128.f;
	for (const Toast& t : toasts)
	{
		const float life = t.until - clock, w = std::min(520.f, ui.TextWidth(t.text, 22, true) + 92), slide = Clamp((4.75f - life) * 6 + 1, 0, 1), alpha = std::min(1.f, life * 2);
		const Rect r{ui.W - 30 - w * slide, y, w, 60};
		ui.Box(r, Fade(0xf0211d44, alpha), 18, Fade(t.color == kWhite ? 0xff5a52a0 : t.color, alpha), 2);
		ui.Image({r.x + 7, r.y + 4, 52, 52}, t.icon, Fade(kWhite, alpha));
		ui.Text(r.x + 70, r.y + 17, t.text, 22, Fade(t.color, alpha), true, 0, w - 84);
		y += 70;
	}
}

bool Game::Project(const Vec3& p, Vec2& out) const
{
	const float x = p.x - camera.at.x, z = p.z - camera.at.z, c = std::cos(camera.pitch), s = std::sin(camera.pitch);
	const float depth = x * c + z * s;
	if (depth < 50) return false;
	const float unit = ui.W / 2 / std::tan(camera.fov * kPi / 360) / depth;
	out = {ui.W / 2 + (p.y - camera.at.y) * unit, ui.H / 2 - (z * c - x * s) * unit};
	return true;
}

void Game::DrawFloating()
{
	Vec2 at;
	for (const Enemy& e : battle->enemies)
	{
		if (e.hp >= e.maxHp || e.def->IsBoss() || !Project({e.pos.x, e.pos.y, 130 * e.def->size + 30}, at)) continue;
		const float w = 46 + 14 * e.def->size;
		ui.Bar({at.x - w / 2, at.y, w, 10}, e.hp / e.maxHp, 0xffff5a5a, 0xc0100e24);
	}
	for (const DamageText& t : battle->texts)
	{
		if (!Project({t.pos.x, t.pos.y, 150 + 130 * t.age}, at)) continue;
		// Taille par paliers : chaque nouvelle taille oblige le moteur à redessiner tous les chiffres de la police.
		const float alpha = Clamp(2 - t.age * 2.8f, 0, 1), size = (t.crit || t.onHero ? 34.f : 24.f) * (1 + .125f * std::ceil(4 * std::max(0.f, 1 - t.age * 8)));
		const std::string n = N(t.amount);
		ui.Text(at.x + 2, at.y + 2, n, size, Fade(0xff100e24, alpha), true, .5f);
		ui.Text(at.x, at.y, n, size, Fade(t.onHero ? 0xffff5a5a : (t.crit ? kGold : kWhite), alpha), true, .5f);
	}
}

void Game::DrawHud()
{
	if (!battle) return;
	Battle& b = *battle;
	DrawFloating();
	const HeroProgress& p = profile.heroes[b.heroDef.id];
	const uint32_t glass = 0xb81b1838;

	// Héros
	ui.Box({30, 30, 470, 136}, glass, 24, 0xff544c98, 2);
	ui.Box({40, 40, 116, 116}, 0xff3b3578, 20, kGold, 2);
	ui.Image({44, 42, 108, 108}, Bust(b.heroDef, p.skin, p.Evolution()));
	ui.Text(172, 42, b.heroDef.name, 26, kWhite, true);
	ui.Text(486, 46, "Niv. " + N(p.level), 21, kGold, true, 1);
	const float life = Clamp(b.hero.hp / std::max(1.f, b.hero.maxHp), 0, 1);
	ui.Bar({172, 78, 314, 32}, life, life < .3f ? 0xffff5a4a : 0xffe8455a);
	ui.Text(329, 82, N(static_cast<int>(std::ceil(b.hero.hp))) + " / " + N(static_cast<int>(std::ceil(b.hero.maxHp))), 20, kWhite, true, .5f);
	ui.Bar({172, 118, 250, 14}, p.level >= kMaxLevel ? 1.f : static_cast<float>(p.xp / HeroXpToNext(p.level)), 0xff5aa8ff);
	const bool ready = b.hero.dashCooldown <= 0;
	ui.Image({440, 112, 46, 46}, Sym("move_speed"), ready ? kWhite : 0x70ffffff);
	ui.Text(172, 138, ready ? "Ruée prête" : "Ruée...", 17, ready ? kGreen : kFaint, true);

	// Vague et boss
	const Rect wave{ui.W / 2 - 190, 24, 380, 84};
	ui.Box(wave, b.IsBossWave() ? 0xc84a1430 : glass, 24, b.IsBossWave() ? 0xffff6a7a : 0xff544c98, 2);
	ui.Image({wave.x + 12, wave.y + 8, 68, 68}, Sym(b.IsBossWave() ? "boss" : "wave"));
	ui.Text(wave.x + 96, wave.y + 10, "Vague " + N(b.wave), 34, kGold, true);
	ui.Text(wave.x + 96, wave.y + 52, b.phase == Phase::Fighting ? N(b.EnemiesLeft()) + " ennemis restants" : (b.phase == Phase::Merchant ? "Le forgeron est là" : ""), 19, kSoft, true);
	float y = 120;
	for (const Enemy& e : b.enemies)
	{
		if (!e.def->IsBoss() || e.minion || y > 260) continue;
		const Rect r{ui.W / 2 - 340, y, 680, 62};
		ui.Box(r, 0xc84a1430, 22, 0xffff6a7a, 2);
		ui.Image({r.x + 4, r.y - 6, 72, 72}, IconMaker::MonsterKey(*e.def));
		ui.Text(r.x + 86, r.y + 6, e.def->name, 21, kWhite, true);
		ui.Text(r.R() - 20, r.y + 8, Num(std::ceil(std::max(0.f, e.hp))), 19, kSoft, true, 1);
		ui.Bar({r.x + 86, r.y + 34, r.w - 106, 18}, e.hp / std::max(1.f, e.maxHp), 0xffe83a6a);
		y += 72;
	}

	// Butin
	const Rect gain{ui.W - 330, 30, 300, 128};
	ui.Box(gain, glass, 24, 0xff544c98, 2);
	ui.Image({gain.x + 14, gain.y + 10, 50, 50}, Sym("coins"));
	ui.Text(gain.x + 78, gain.y + 18, "+ " + Num(b.summary.gold), 28, kGold, true);
	ui.Image({gain.x + 14, gain.y + 66, 50, 50}, Sym("skullsign"));
	ui.Text(gain.x + 78, gain.y + 74, Num(b.summary.kills), 28, kWhite, true);
	y = 200;
	for (const Loot& l : loots)
	{
		const float alpha = std::min(1.f, (l.until - clock) * 2);
		ui.Box({30, y, 330, 58}, Fade(glass, alpha), 16, Fade(kRarity[l.resource->rarity], alpha), 2);
		ui.Image({36, y + 3, 52, 52}, "res:" + l.resource->id, Fade(kWhite, alpha));
		ui.Text(98, y + 17, l.resource->name, 19, Fade(kWhite, alpha), true, 0, 200);
		ui.Text(348, y + 16, "×" + N(l.count), 21, Fade(kGold, alpha), true, 1);
		y += 66;
	}

	// Armes
	constexpr int slots = kCommonSlots + 1;
	const float x0 = ui.W / 2 - 110.f * slots / 2;
	for (int i = 0; i < slots; ++i)
	{
		const Rect t{x0 + 110 * static_cast<float>(i) + 4, ui.H - 138, 102, 112};
		const bool full = i < static_cast<int>(b.weapons.size());
		ui.Box(t, full ? 0xd02a2654 : 0x701b1838, 20, i == 0 ? kGold : 0xff544c98, 2);
		if (!full) continue;
		const RunWeapon& w = b.weapons[static_cast<size_t>(i)];
		const int level = profile.WeaponLevel(*w.def, b.heroDef);
		WeaponIcon({t.x + 10, t.y + 4, 82, 82}, *w.def, w.evolution);
		float fill = 1;
		bool blocked = false;
		if (w.unique) { if (level < kMaxLevel) fill = static_cast<float>(p.xp / HeroXpToNext(level)); }
		else { const WeaponProgress& wp = profile.weapons[w.def->id]; blocked = wp.Blocked() && level < kMaxLevel; if (!wp.Blocked()) fill = static_cast<float>(wp.xp / WeaponXpToNext(level)); }
		ui.Bar({t.x + 10, t.B() - 22, t.w - 20, 13}, fill, blocked ? 0xffff7a5a : 0xff5aa8ff);
		ui.Box({t.x + 4, t.y + 4, 36, 25}, 0xe01b1838, 10);
		ui.Text(t.x + 22, t.y + 7, N(level), 16, kGold, true, .5f);
		if (blocked) ui.Image({t.R() - 40, t.y + 2, 38, 38}, Sym("anvil"));
	}
	float x = 34;
	for (const Boon* boon : b.boons)
	{
		if (x > x0 - 60) break;
		ui.Box({x, ui.H - 82, 54, 54}, glass, 14, 0xff544c98, 1.5f);
		ui.Image({x + 4, ui.H - 78, 46, 46}, "boon:" + boon->id);
		x += 60;
	}

	if (paused) { DrawPause(); return; }
	if (forging)
	{
		ui.Modal();
		std::vector<const Weapon*> list;
		for (const RunWeapon& w : b.weapons) if (!w.unique) list.push_back(w.def);
		Coins(ui.W - 40, 24);
		DrawForge({40, 110, ui.W - 80, 872}, list);
		if (Footer() || ui.in.Hit(ui::Button::Start)) forging = false;
		return;
	}
	if (b.phase == Phase::Choosing) { DrawCards(); return; }
	if (ui.Hint(ui::Button::Start, "Pause") || ui.in.Hit(ui::Button::B)) paused = true;
	if (b.phase == Phase::Merchant)
	{
		const bool close = b.NearMerchant();
		const Rect r{ui.W / 2 - 380, ui.H - 300, 760, 130};
		ui.Panel(r);
		ui.Image({r.x + 16, r.y + 10, 110, 110}, "npc:brom");
		ui.Paragraph({r.x + 142, r.y + 34, r.w - 160, 80}, close ? "Brom peut faire évoluer vos armes et vos sorts." : "Le forgeron est arrivé ! Approchez-vous de son étal, ou passez à la vague suivante.", 24, kWhite, true, 0, 2);
		if (close && (ui.Hint(ui::Button::A, "Parler au forgeron"))) forging = true;
		if (ui.Hint(ui::Button::Y, "Vague suivante")) b.LeaveMerchant();
	}
	ui.Hints(ui.W - 34, ui.H - 60);
}

void Game::DrawCards()
{
	Battle& b = *battle;
	ui.Modal(.45f);
	ui.Text(ui.W / 2, 150, b.wave == 0 ? "Choisissez votre première arme ou sort" : "Vague " + N(b.wave) + " terminée !", 46, kGold, true, .5f);
	ui.Text(ui.W / 2, 208, "Armes et sorts communs : " + N(static_cast<int>(b.weapons.size()) - 1) + "/" + N(kCommonSlots), 24, kSoft, true, .5f);
	const int n = static_cast<int>(b.choices.size());
	const float cw = 390, x0 = ui.W / 2 - cw * static_cast<float>(n) / 2;
	int picked = -2;
	for (int i = 0; i < n; ++i)
	{
		const Choice& c = b.choices[static_cast<size_t>(i)];
		const std::string id = "carte" + N(i);
		const float lift = ui.Focused(id) ? 12.f : 0.f;
		const Rect t{x0 + cw * static_cast<float>(i) + 14, 262 - lift, cw - 28, 520};
		if (ui.Tile(id, t, false, i == 0)) picked = i;
		uint32_t tint = 0x8a80f0;
		std::string icon, name, kind, detail;
		if (c.weapon)
		{
			const WeaponProgress& wp = profile.weapons[c.weapon->id];
			const WeaponEvolution& e = c.weapon->evolutions[static_cast<size_t>(wp.evolution)];
			tint = e.color; icon = WeaponKey(*c.weapon, wp.evolution); name = c.weapon->name;
			kind = (c.weapon->type == "arme" ? "Arme" : "Sort") + std::string(" — niveau ") + N(wp.level);
			detail = c.weapon->description;
		}
		else if (c.boon) { icon = "boon:" + c.boon->id; name = c.boon->name; kind = "Bénédiction"; detail = content.Describe(c.boon->stats); }
		ui.Image({t.Cx() - 180, t.y - 20, 360, 340}, "fx:glow", 0x80000000u | tint);
		ui.Image({t.Cx() - 170, t.y - 20, 340, 340}, "fx:rays", 0x38000000u | tint);
		ui.Image({t.Cx() - 110, t.y + 36, 220, 220}, icon);
		ui.Text(t.Cx(), t.y + 296, name, 30, kWhite, true, .5f, t.w - 30);
		ui.Text(t.Cx(), t.y + 338, kind, 22, kGold, true, .5f);
		ui.Paragraph({t.x + 26, t.y + 380, t.w - 52, 120}, detail, 22, kSoft, false, .5f, 4);
	}
	if (ui.Push("passer", {ui.W / 2 - 210, 820, 420, 70}, "Passer (+25 % PV)", Sym("max_hp"))) picked = -1;
	if (picked > -2) b.Choose(picked);
}

void Game::DrawPause()
{
	const Battle& b = *battle;
	ui.Modal();
	const Rect p{ui.W / 2 - 520, 100, 1040, 880};
	ui.Panel(p);
	ui.Text(p.Cx(), p.y + 26, "Pause", 48, kGold, true, .5f);
	const float half = 480;
	if (ui.Push("reprendre", {p.x + 40, p.y + 110, half - 20, 84}, "Reprendre", Sym("play"), kPrimary, true, true, 30) || ui.in.Hit(ui::Button::B) || ui.in.Hit(ui::Button::Start)) paused = false;
	if (ui.Push("abandonner", {p.x + half + 60, p.y + 110, half - 20, 84}, "Abandonner la partie", Sym("door"), kDanger, true, false, 26)) Ask("Abandonner la partie ? L'or et les ressources gagnés sont conservés.", [this] { paused = false; if (battle) battle->Abandon(); });
	ui.Text(p.x + 40, p.y + 220, "Équipement", 24, kGold, true);
	for (size_t i = 0; i < b.weapons.size(); ++i)
	{
		const RunWeapon& w = b.weapons[i];
		const Rect t{p.x + 40 + 194 * static_cast<float>(i), p.y + 258, 184, 190};
		ui.Box(t, kCard, 18, i == 0 ? kGold : kLine, 2);
		WeaponIcon({t.Cx() - 55, t.y + 6, 110, 110}, *w.def, w.evolution);
		ui.Text(t.Cx(), t.y + 120, w.def->name, 18, kWhite, true, .5f, t.w - 12);
		ui.Text(t.Cx(), t.y + 146, w.def->evolutions[static_cast<size_t>(w.evolution)].name, 16, kSoft, false, .5f, t.w - 12);
	}
	ui.Text(p.x + 40, p.y + 466, "Bénédictions", 24, kGold, true);
	if (b.boons.empty()) ui.Text(p.x + 40, p.y + 512, "Aucune pour l'instant", 21, kSoft);
	for (size_t i = 0; i < b.boons.size() && i < 22; ++i)
	{
		const Rect t{p.x + 40 + 88 * static_cast<float>(i % 11), p.y + 504 + 86 * static_cast<float>(i / 11), 78, 78};
		ui.Box(t, kCard, 14, kLine, 2);
		ui.Image(t.Inset(6), "boon:" + b.boons[i]->id);
	}
	Volumes(p.x + 40, p.y + 690, p.w - 80);
}

void Game::Volumes(float x, float y, float width)
{
	// L'un sous l'autre : à la manette, gauche et droite règlent la valeur, haut et bas changent de curseur.
	const auto slider = [&](const char* id, const char* icon, const char* label, float at, float& volume)
	{
		ui.Image({x, at + 2, 72, 72}, Sym(icon));
		float percent = std::round(volume * 100);
		if (!ui.Slider(id, {x + 88, at, width - 88, 76}, label, percent, 0, 100, false)) return false;
		volume = std::round(percent) / 100;
		return true;
	};
	slider("volume_musique", "music", "Musique", y, profile.musicVolume);
	if (slider("volume_effets", "sound", "Effets sonores", y + 90, profile.soundVolume)) Cue(Sfx::Coin);
}
void Game::DrawOptions()
{
	Header(Sym("gear"), "Options");
	const Rect p{64, 220, 900, 480};
	ui.Panel(p);
	ui.Text(p.x + 50, p.y + 34, "Volume", 32, kGold, true);
	Volumes(p.x + 50, p.y + 104, p.w - 100);
	ui.Text(p.x + 50, p.y + 306, "Qualité graphique", 32, kGold, true);
	ui.Tabs("qualite", {p.x + 50, p.y + 366, p.w - 100, 70}, {{"", "Fluide"}, {"", "Équilibrée"}, {"", "Élevée"}}, profile.quality);
	if (Footer()) Open(Screen::Home);
}

void Game::DrawResults()
{
	if (!battle) { Open(Screen::Home); return; }
	const Battle& b = *battle;
	const RunSummary& s = b.summary;
	ui.Box({0, 0, ui.W, ui.H}, 0x90100c28, 0);
	const Rect p{ui.W / 2 - 720, 50, 1440, 930};
	ui.Panel(p);
	ui.Image({p.x + 30, p.y + 20, 150, 150}, Bust(b.heroDef, profile.heroes[b.heroDef.id].skin, profile.heroes[b.heroDef.id].Evolution()));
	ui.Text(p.x + 200, p.y + 34, "Partie terminée", 50, kGold, true);
	ui.Text(p.x + 200, p.y + 100, b.heroDef.name + " — " + b.world.name, 26, kSoft, true);
	struct Line { const char* icon; std::string name, value; };
	char time[16];
	std::snprintf(time, sizeof time, "%d:%02d", static_cast<int>(s.time) / 60, static_cast<int>(s.time) % 60);
	const Line lines[] = {{"wave", "Vague atteinte", N(b.wave)}, {"skullsign", "Éliminations", Num(s.kills)}, {"boss", "Boss vaincus", N(s.bosses)}, {"coins", "Or gagné", Num(s.gold)}, {"xp", "Niveaux de héros", "+" + N(s.heroLevels)}, {"clock", "Durée", time}};
	const float cw = (p.w - 60) / 6;
	for (int i = 0; i < 6; ++i)
	{
		const Rect t{p.x + 30 + cw * static_cast<float>(i) + 5, p.y + 186, cw - 10, 170};
		ui.Box(t, kCard, 18, kLine, 2);
		ui.Image({t.Cx() - 40, t.y + 10, 80, 80}, Sym(lines[i].icon));
		ui.Text(t.Cx(), t.y + 92, lines[i].value, 32, kWhite, true, .5f, t.w - 10);
		ui.Text(t.Cx(), t.y + 134, lines[i].name, 19, kSoft, true, .5f, t.w - 10);
	}
	double most = 1;
	for (const RunWeapon& w : b.weapons) most = std::max(most, w.damage);
	ui.Text(p.x + 36, p.y + 374, "Dégâts par arme", 24, kGold, true);
	for (size_t i = 0; i < b.weapons.size(); ++i)
	{
		const RunWeapon& w = b.weapons[i];
		const float y = p.y + 412 + 78 * static_cast<float>(i);
		WeaponIcon({p.x + 34, y, 68, 68}, *w.def, w.evolution);
		ui.Text(p.x + 116, y + 6, w.def->name, 21, kWhite, true, 0, 300);
		ui.Text(p.x + 660, y + 6, Num(w.damage), 21, kSoft, true, 1);
		ui.Bar({p.x + 116, y + 38, 544, 18}, static_cast<float>(w.damage / most), 0xff000000u | w.Color());
	}
	const Rect view{p.x + 720, p.y + 412, 660, 390};
	ui.Text(view.x, p.y + 374, "Ressources récoltées", 24, kGold, true);
	ui.BeginScroll("recolte", view);
	int i = 0;
	float bottom = view.y;
	for (const auto& entry : s.resources)
	{
		const Resource* res = content.FindResource(entry.first);
		if (!res) continue;
		const Rect t{view.x + 110 * static_cast<float>(i % 6) + 3, ui.ScrollY() + 8 + 128 * static_cast<float>(i / 6), 104, 118};
		ui.Tile("recolte" + N(i), t);
		ui.Image({t.x + 10, t.y + 4, 84, 84}, "res:" + res->id);
		ui.Text(t.Cx(), t.B() - 30, "× " + N(entry.second), 20, kRarity[res->rarity], true, .5f);
		bottom = t.B();
		++i;
	}
	if (i == 0) ui.Text(view.x, view.y + 20, "Rien cette fois-ci", 21, kSoft);
	ui.EndScroll(bottom);
	const bool again = ui.Push("rejouer", {p.x + 36, p.B() - 104, 670, 80}, "Rejouer", Sym("play"), kPrimary, true, true, 30);
	const bool home = ui.Push("menu", {p.x + 734, p.B() - 104, 670, 80}, "Menu principal", Sym("door"), kNeutral, true, false, 30);
	const bool back = Footer();
	if (again) StartBattle();
	else if (home || back) Open(Screen::Home);
}
}
