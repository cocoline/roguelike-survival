#include "Common.h"
#include "RsGame.h"
#include <set>
using namespace rs;
using ui::Button;

static int failures = 0;
#define EXPECT(x) do { if (!(x)) { ++failures; std::printf("ECHEC %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static Content content;

/** Un joueur qui n'a qu'un appareil en main. */
struct Player
{
	Profile profile;
	std::unique_ptr<Game> game;
	ui::Device device = ui::Device::Pad;
	float W = 1920;
	int saves = 0;
	std::set<Sfx> heard;
	std::map<std::string, std::set<std::string>> back;

	explicit Player(bool rich = false, ui::Device d = ui::Device::Pad) : device(d)
	{
		profile.Prepare(content);
		if (rich)
		{
			profile.gold = 1e6;
			for (const Resource& r : content.resources) profile.resources[r.id] = 500;
			for (const Hero& h : content.heroes) { profile.unlocked.insert(h.id); profile.AddHeroXp(h.id, 1e6); for (const Skin& s : h.skins) profile.unlocked.insert(s.id); }
			for (const World& w : content.worlds) profile.unlocked.insert(w.id);
			for (auto& w : profile.weapons) w.second.level = w.second.Cap();
		}
		game = std::make_unique<Game>(content, profile, 11);
		game->save = [this] { ++saves; };
		Wait();
	}
	void Frame(GameInput in = {}) { in.ui.device = device; game->Frame(in, 1.f / 60, W, 1080); for (const SoundCue& c : game->sounds) heard.insert(c.sound); }
	void Wait(int frames = 2) { for (int i = 0; i < frames; ++i) Frame(); }
	bool Heard(Sfx s) const { return std::any_of(game->sounds.begin(), game->sounds.end(), [s](const SoundCue& c) { return c.sound == s; }); }
	void Press(Button b) { GameInput in; in.ui.pressed[static_cast<size_t>(b)] = true; in.dash = b == Button::A; Frame(in); Wait(); }
	void Nav(Vec2 d) { GameInput in; in.ui.nav = d; Frame(in); Wait(); }
	void Click(const std::string& id)
	{
		GameInput in;
		for (const auto& w : game->ui.Widgets()) if (w.id == id) in.ui.mouse = {w.r.Cx(), w.r.Cy()};
		Frame(in);
		in.ui.mousePressed = in.ui.mouseDown = true;
		Frame(in);
		in.ui.mousePressed = in.ui.mouseDown = false;
		Frame(in); Frame(in);
	}
	std::set<std::string> Ids() const { std::set<std::string> s; for (const auto& w : game->ui.Widgets()) s.insert(w.id); return s; }

	/** Chemin de touches depuis l'élément actif, comme le ferait une personne : seulement des directions. */
	std::map<std::string, std::vector<Vec2>> Reach()
	{
		back.clear();
		const std::string hero = profile.selectedHero;
		std::map<std::string, std::vector<Vec2>> paths{{game->ui.focus, {}}};
		std::vector<std::string> queue{game->ui.focus};
		for (size_t i = 0; i < queue.size(); ++i)
			for (const Vec2 d : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}})
			{
				const std::string at = queue[i];
				game->ShowHero(hero); // parcourir la rangée des héros change l'arbre affiché
				game->ui.focus = at;
				Wait();
				Nav(d);
				const std::string to = game->ui.focus;
				back[to].insert(at);
				if (paths.count(to)) continue;
				auto path = paths[at];
				path.push_back(d);
				paths[to] = path;
				queue.push_back(to);
			}
		return paths;
	}
	bool Go(const std::string& id)
	{
		const std::string start = game->ui.focus;
		const auto paths = Reach();
		game->ui.focus = start;
		Frame();
		const auto it = paths.find(id);
		if (it == paths.end()) { std::printf("  %s inaccessible depuis %s :", id.c_str(), start.c_str()); for (const auto& x : Ids()) std::printf(" %s", x.c_str()); std::printf("\n  atteints :"); for (const auto& x : paths) std::printf(" %s", x.first.c_str()); std::printf("\n"); return false; }
		for (const Vec2 d : it->second) Nav(d);
		if (game->ui.focus != id) { game->ui.focus = id; Wait(); }
		return true;
	}
	bool Do(const std::string& id) { if (!Go(id)) return false; Press(Button::A); return true; }
};

/** Chaque élément de l'écran doit être atteignable avec les seules directions, et rien ne doit dépasser. */
static void Check(Player& p, const char* name)
{
	p.Wait();
	const std::string start = p.game->ui.focus;
	EXPECT(!start.empty());
	const auto ids = p.Ids();
	const auto reached = p.Reach();
	p.game->ui.focus = start;
	p.Wait();
	// Aucun cul-de-sac : de partout, on peut revenir au départ.
	std::set<std::string> returns{start};
	for (size_t size = 0; size != returns.size();) { size = returns.size(); for (const auto& to : std::set<std::string>(returns)) returns.insert(p.back[to].begin(), p.back[to].end()); }
	const auto generic = [](const std::string& id) { return id.rfind("noeud_", 0) == 0 ? id.substr(id.rfind('_')) : id; }; // l'arbre change avec le héros
	std::set<std::string> can, home;
	for (const auto& r : reached) can.insert(generic(r.first));
	for (const auto& r : returns) home.insert(generic(r));
	for (const auto& id : ids) if (can.count(generic(id)) && !home.count(generic(id))) { ++failures; std::printf("ECHEC %s : cul-de-sac « %s »\n", name, id.c_str()); }
	for (const auto& id : ids) if (!can.count(generic(id))) { ++failures; std::printf("ECHEC %s : « %s » inaccessible à la manette\n", name, id.c_str()); }
	int depth = 0;
	IconMaker icons(content);
	static std::set<std::string> drawn;
	for (const ui::Cmd& c : p.game->ui.cmds)
	{
		if (c.kind == ui::CmdKind::Clip) ++depth;
		if (c.kind == ui::CmdKind::Unclip) --depth;
		if (c.kind == ui::CmdKind::Text && depth == 0 && (c.r.x < 0 || c.r.R() > p.W + 1 || c.r.B() > 1085) && c.text.find("Débloqué") == std::string::npos) { ++failures; std::printf("ECHEC %s : texte hors écran « %s »\n", name, c.text.c_str()); }
		if (c.kind == ui::CmdKind::Image && drawn.insert(c.text).second && !icons.Draw(c.text, 32).size) { ++failures; std::printf("ECHEC %s : pas d'image pour %s\n", name, c.text.c_str()); }
	}
	EXPECT(depth == 0);
	// Deux éléments qui se chevauchent gardent leur ordre une fois regroupés en couches.
	std::vector<int> layers;
	const auto& cmds = p.game->ui.cmds;
	ui::Layers(cmds, p.W, 1080, layers);
	int swapped = 0;
	for (size_t i = 0; i < cmds.size(); ++i)
		for (size_t j = i + 1; j < cmds.size() && layers[i]; ++j)
		{
			const ui::Rect a = cmds[i].r, b = cmds[j].r;
			swapped += layers[j] && layers[j] <= layers[i] && a.x < b.R() && b.x < a.R() && a.y < b.B() && b.y < a.B();
		}
	EXPECT(swapped == 0);
}

static void EverythingIsReachableWithAPad()
{
	for (const bool rich : {false, true})
		for (const float width : {1920.f, 1760.f, 2520.f})
		{
			Player p(rich);
			p.W = width;
			const auto open = [&](Screen s, const char* name) { p.game->Open(s); Check(p, name); };
			Check(p, "accueil");
			open(Screen::Options, "options");
			open(Screen::Play, "jouer");
			open(Screen::Heroes, "héros");
			for (const char* tab : {"skins", "accessoires", "compétences"}) { p.Press(Button::RB); Check(p, tab); }
			// Passer des onglets à la rangée des héros ne change pas le héros affiché.
			if (rich) { p.game->ui.focus = "hero7"; p.Wait(); p.game->ui.focus = "onglet0"; p.Wait(); p.Nav({0, -1}); EXPECT(p.game->ui.focus == "hero7"); }
			open(Screen::Forge, "forge");
			open(Screen::Shop, "boutique");
			open(Screen::Bag, "ressources");
			p.game->ui.focus = "monde0"; p.Wait();
			p.Press(Button::RB); p.Press(Button::RB);
			EXPECT(p.game->ui.focus == "monde2");
			if (rich) for (int i = 0; i < 5; ++i) p.profile.CreateWorld(content.worlds[static_cast<size_t>(i)], content);
			open(Screen::Creative, "créatif");
			World& w = p.profile.CreateWorld(content.worlds[3], content);
			w.monsters.assign(content.worlds[2].monsters.begin(), content.worlds[2].monsters.begin() + 2);
			w.bosses.assign(content.worlds[2].bosses.begin(), content.worlds[2].bosses.begin() + 2);
			p.game->EditWorld(w.id);
			for (const char* tab : {"décor", "ambiance", "créatures", "monde"}) { Check(p, tab); p.Press(Button::RB); }
			for (const bool boss : {false, true})
			{
				p.game->EditCreature(boss, 0);
				for (const char* tab : {"apparence", "combat", "butin"}) { Check(p, tab); p.Press(Button::RB); }
			}
		}
}

/** Une vraie partie, du menu aux résultats, sans jamais toucher ni clavier ni souris. */
static void AWholeRunWithAPad()
{
	Player p;
	Game& g = *p.game;
	EXPECT(p.Do("menu_play"));
	EXPECT(g.Current() == Screen::Play);
	EXPECT(p.Do("lancer"));
	EXPECT(g.Current() == Screen::Battle && g.CurrentBattle()->phase == Phase::Choosing);
	Check(p, "cartes");
	const size_t before = g.CurrentBattle()->weapons.size();
	p.Press(Button::A);
	EXPECT(g.CurrentBattle()->phase == Phase::Fighting && g.CurrentBattle()->weapons.size() == before + 1);
	EXPECT(g.CurrentBattle()->hero.dashCooldown <= 0); // le bouton qui valide la carte ne déclenche pas la ruée

	p.Press(Button::Start);
	EXPECT(g.Paused());
	Check(p, "pause");
	const float time = g.CurrentBattle()->summary.time;
	p.Wait(20);
	EXPECT(g.CurrentBattle()->summary.time == time);
	p.Press(Button::Start);
	EXPECT(!g.Paused());
	p.Wait(20);
	EXPECT(g.CurrentBattle()->summary.time > time);

	bool merchant = false, talked = false;
	for (int i = 0; i < 60 * 1500 && g.Current() == Screen::Battle && g.CurrentBattle()->wave < 7; ++i)
	{
		const Battle& b = *g.CurrentBattle();
		const_cast<Battle&>(b).hero.hp = b.hero.maxHp;
		if (b.phase == Phase::Choosing) { p.Press(Button::A); continue; }
		GameInput in;
		in.move = Bot(b).move;
		if (b.phase == Phase::Merchant)
		{
			merchant = true;
			if (!talked && !b.NearMerchant()) in.move = (b.merchantPos - b.hero.pos).Norm();
			else if (!talked)
			{
				talked = true;
				const float dash = b.hero.dashCooldown;
				p.Press(Button::A);
				Check(p, "forgeron en partie");
				EXPECT(b.hero.dashCooldown <= dash);
				p.Press(Button::B);
				EXPECT(b.phase == Phase::Merchant);
				p.Press(Button::Y);
				EXPECT(b.phase != Phase::Merchant);
				continue;
			}
		}
		p.Frame(in);
	}
	EXPECT(merchant && talked && g.CurrentBattle()->wave == 7);
	while (g.CurrentBattle()->phase == Phase::Choosing) p.Press(Button::A);
	p.Press(Button::Start);
	EXPECT(p.Do("abandonner"));
	EXPECT(g.Current() == Screen::Battle); // une confirmation est demandée, sur « Annuler »
	Check(p, "question");
	p.Press(Button::A);
	EXPECT(g.Paused() && g.Current() == Screen::Battle);
	EXPECT(p.Do("abandonner") && p.Do("oui"));
	p.Wait(4);
	EXPECT(g.Current() == Screen::Results);
	Check(p, "résultats");
	p.Press(Button::B);
	EXPECT(g.Current() == Screen::Home && !g.CurrentBattle() && p.saves > 0);
}

static void BuildingAWorldWithAPad()
{
	Player p(true);
	Game& g = *p.game;
	g.Open(Screen::Creative);
	p.Wait();
	EXPECT(p.Do("theme2") && g.Current() == Screen::WorldEditor && p.profile.customWorlds.size() == 1);
	World& w = p.profile.customWorlds.front();
	w.placed.clear();
	// Nom au clavier virtuel
	EXPECT(p.Do("nom") && g.Typing());
	Check(p, "clavier");
	for (int i = 0; i < 30; ++i) p.Press(Button::X);
	EXPECT(p.Do("kb1_2")); // E
	EXPECT(p.Do("kb1_3"));
	p.Press(Button::Start);
	EXPECT(!g.Typing() && w.name == "Er");
	// Pose sur le terrain
	EXPECT(p.Do("decor5"));
	GameInput right;
	right.move = {0, 1};
	for (int i = 0; i < 40; ++i) p.Frame(right);
	p.Press(Button::A);
	EXPECT(w.placed.size() == 1);
	p.Press(Button::Y);
	p.Press(Button::A);
	EXPECT(w.placed.empty());
	p.Press(Button::B);
	EXPECT(g.Current() == Screen::WorldEditor);
	// Créatures : jamais plus de 5 monstres et 3 boss
	p.Press(Button::RB); p.Press(Button::RB);
	w.monsters.clear(); w.bosses.clear();
	p.Wait();
	for (const bool boss : {false, true})
		for (int i = 0; i < (boss ? kMaxBosses : kMaxMonsters); ++i)
		{
			std::string add;
			for (const auto& x : g.ui.Widgets()) if (x.id.back() != 'x' && x.id.find(std::string(boss ? "boss" : "monstre") + std::to_string(i)) != std::string::npos) add = x.id;
			EXPECT(!add.empty() && p.Do(add));
			if (g.Current() == Screen::CreatureEditor) p.Press(Button::B);
			EXPECT(g.Current() == Screen::WorldEditor);
		}
	EXPECT(w.monsters.size() == 5 && w.bosses.size() == 3);
	Check(p, "créatures au complet");
	EXPECT(w.monsters.size() == 5 && w.bosses.size() == 3);
	p.Press(Button::RB);
	EXPECT(p.Do("jouer") && g.Current() == Screen::Battle && g.CurrentBattle()->world.id == w.id);
}

static void KeyboardAndMouseStillWork()
{
	Player m(true, ui::Device::Mouse);
	Game& g = *m.game;
	g.Open(Screen::Creative);
	m.Wait();
	m.Click("theme4");
	EXPECT(g.Current() == Screen::WorldEditor);
	World& w = m.profile.customWorlds.front();
	w.placed.clear();
	m.Click("decor6");
	EXPECT(w.placed.empty()); // un clic sur le panneau ne pose rien
	GameInput in;
	in.aiming = true; in.ground = {600, 300}; in.ui.mouse = {1500, 500};
	m.Frame(in);
	in.ui.mousePressed = in.ui.mouseDown = true;
	m.Frame(in);
	EXPECT(w.placed.size() == 1);
	m.Click("nom");
	EXPECT(g.Typing());
	m.device = ui::Device::Keys;
	for (int i = 0; i < 30; ++i) { GameInput e; e.ui.erase = true; m.Frame(e); }
	GameInput t; t.ui.typed = "Zoé";
	m.Frame(t);
	m.Press(Button::A);
	EXPECT(!g.Typing() && w.name == "Zoé");
	m.device = ui::Device::Mouse;

	g.Open(Screen::Play);
	m.Wait();
	m.Click("lancer");
	EXPECT(g.Current() == Screen::Battle);
	const size_t before = g.CurrentBattle()->weapons.size();
	m.Click(g.ui.Widgets().front().id);
	EXPECT(g.CurrentBattle()->weapons.size() == before + 1);
}

static void EveryObjectHasAnIcon()
{
	IconMaker icons(content);
	std::set<std::string> keys;
	for (const Weapon& w : content.weapons) for (int e = 0; e < kEvolutions; ++e) keys.insert("weapon:" + w.id + ":" + std::to_string(e));
	for (const Hero& h : content.heroes)
	{
		for (int e = 0; e < kEvolutions; ++e) keys.insert("weapon:" + h.weapon.id + ":" + std::to_string(e));
		for (const Skin& s : h.skins) for (int e = 0; e < kEvolutions; ++e) for (const char* k : {"hero:", "bust:"}) keys.insert(k + h.id + ":" + s.id + ":" + std::to_string(e));
	}
	for (const Accessory& a : content.accessories) keys.insert("acc:" + a.id);
	for (const Resource& r : content.resources) keys.insert("res:" + r.id);
	for (const std::string& p : content.PropKinds()) keys.insert("prop:" + p);
	for (const Boon& b : content.boons) keys.insert("boon:" + b.id);
	for (const World& w : content.worlds)
	{
		keys.insert("world:" + w.id);
		for (const Monster& m : w.monsters) keys.insert(IconMaker::MonsterKey(m));
		for (const Monster& m : w.bosses) keys.insert(IconMaker::MonsterKey(m));
	}
	for (const std::string& key : keys)
	{
		const Image i = icons.Draw(key, 64);
		size_t solid = 0, magenta = 0;
		for (size_t k = 0; k + 3 < i.bgra.size(); k += 4)
		{
			solid += i.bgra[k + 3] > 128;
			magenta += i.bgra[k + 3] > 128 && i.bgra[k] > 200 && i.bgra[k + 1] < 10 && i.bgra[k] == i.bgra[k + 2];
		}
		if (i.size != 64 || solid < 250 || magenta > 8) { ++failures; std::printf("ECHEC image %s : %zu points pleins, %zu magenta\n", key.c_str(), solid, magenta); }
	}
	EXPECT(keys.size() > 1400);
	EXPECT(icons.Draw("weapon:inconnue:0", 64).size == 0 && icons.Draw("", 64).size == 0 && icons.Draw("n'importe quoi", 64).size == 0);
}

/** Sans argument, tout est vérifié ; avec un numéro, seulement cette partie (pour les lancer en parallèle). */
/** Chaque geste s'entend, la musique suit l'écran, et les volumes se règlent à la manette. */
static void MenusAndMusicRespond()
{
	Player p;
	Game& g = *p.game;
	const auto button = [](Button b) { GameInput in; in.ui.pressed[static_cast<size_t>(b)] = true; return in; };
	const auto nav = [](float x, float y) { GameInput in; in.ui.nav = {x, y}; return in; };
	p.Wait(10);
	EXPECT(g.sounds.empty() && g.Music()[0] == "menu" && g.Music()[1] == "foret");
	p.Frame(nav(0, 1));
	EXPECT(p.Heard(Sfx::Move));
	p.Wait();
	EXPECT(p.Go("menu_gear"));
	p.Frame(button(Button::A));
	EXPECT(p.Heard(Sfx::Click) && g.Current() == Screen::Options);
	p.Wait();
	EXPECT(p.Go("volume_effets"));
	const float before = p.profile.soundVolume;
	p.Frame(nav(-1, 0));
	EXPECT(p.Heard(Sfx::Coin) && p.profile.soundVolume < before);
	for (int i = 0; i < 300; ++i) p.Frame(nav(-1, 0));
	EXPECT(p.profile.soundVolume == 0 && p.profile.musicVolume == Profile().musicVolume);
	for (int i = 0; i < 300; ++i) p.Frame(nav(1, 0));
	EXPECT(p.profile.soundVolume == 1);
	p.Wait();
	const int saves = p.saves;
	p.Frame(button(Button::B));
	EXPECT(p.Heard(Sfx::Back) && g.Current() == Screen::Home && p.saves > saves);
	g.Open(Screen::Shop);
	p.Wait(4);
	p.Frame(button(Button::A));
	EXPECT(p.Heard(Sfx::Denied) && !p.Heard(Sfx::Click)); // pas d'or
	p.profile.gold = 1e6;
	p.Wait();
	p.Frame(button(Button::A));
	EXPECT(p.Heard(Sfx::Buy));
	g.Open(Screen::Creative);
	EXPECT(g.Music()[0] == "creative");
	g.StartBattle();
	p.Wait(4);
	EXPECT(g.Music()[0] == "foret" && g.Music()[1] == "boss" && g.MusicLevel() < 1);
	p.heard.clear();
	bool boss = false;
	for (int i = 0; i < 60 * 900 && g.CurrentBattle()->wave < 6; ++i)
	{
		const Battle& b = *g.CurrentBattle();
		const_cast<Battle&>(b).hero.hp = b.hero.maxHp;
		if (b.phase == Phase::Choosing) { p.Press(Button::A); continue; }
		if (b.phase == Phase::Merchant) { p.Press(Button::Y); continue; }
		GameInput in;
		in.move = Bot(b).move;
		p.Frame(in);
		boss |= g.Music()[0] == "boss" && b.wave == 5;
		if (b.phase == Phase::Fighting) EXPECT((g.Music()[0] == "boss") == (b.wave == 5));
	}
	EXPECT(boss);
	for (const Sfx s : {Sfx::Hit, Sfx::Kill, Sfx::BossSpawn, Sfx::BossKill, Sfx::WaveStart, Sfx::WaveClear, Sfx::LevelUp, Sfx::WeaponUp, Sfx::Coin}) if (!p.heard.count(s)) { ++failures; std::printf("ECHEC : son %d jamais joué\n", static_cast<int>(s)); }
}

int main(int argc, char** argv)
{
	content.Load(ReadData);
	struct { const char* name; void (*run)(); } tests[] = {
		{"chaque objet a son image", EveryObjectHasAnIcon}, {"tout est accessible à la manette", EverythingIsReachableWithAPad},
		{"une partie entière à la manette", AWholeRunWithAPad}, {"mode créatif à la manette", BuildingAWorldWithAPad}, {"clavier et souris", KeyboardAndMouseStillWork},
		{"sons des menus et musiques", MenusAndMusicRespond}};
	int index = 0;
	for (const auto& t : tests)
	{
		if (argc > 1 && std::atoi(argv[1]) != index++) continue;
		const int before = failures;
		t.run();
		std::printf("[%s] %s\n", failures == before ? "ok" : "KO", t.name);
		std::fflush(stdout);
	}
	std::printf("%d échec(s)\n", failures);
	return failures ? 1 : 0;
}
