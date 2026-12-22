#include "RsGame.h"

namespace rs
{
namespace
{
constexpr size_t kMaxPlaced = 400;
constexpr float kDegree = kPi / 180;
}

Game::Game(const Content& c, Profile& p, uint64_t seed) : content(c), profile(p), rng(seed)
{
	shownHero = profile.selectedHero;
	shownWeapon = content.weapons.front().id;
	brush = content.PropKinds().front();
	ShowHub();
}

void Game::Say(const std::string& icon, const std::string& text, uint32_t color)
{
	toasts.push_back({icon, text, color, clock + 5});
	if (toasts.size() > 6) toasts.erase(toasts.begin());
}
const rs::Hero& Game::Shown() const
{
	const rs::Hero* h = content.FindHero(shownHero);
	return h ? *h : content.heroes.front();
}
Monster* Game::EditedMonster() const
{
	World* w = Edited();
	if (!w) return nullptr;
	auto& list = editedBoss ? w->bosses : w->monsters;
	return editedIndex >= 0 && editedIndex < static_cast<int>(list.size()) ? &list[static_cast<size_t>(editedIndex)] : nullptr;
}
int Game::Owned(const std::string& resource) const
{
	const auto it = profile.resources.find(resource);
	return it == profile.resources.end() ? 0 : it->second;
}
std::string Game::IconOf(const std::string& name) const
{
	for (const rs::Hero& h : content.heroes)
	{
		if (h.name == name || h.name + " " + h.title == name) return "bust:" + h.id + ":" + h.skins.front().id + ":0";
		for (const Skin& s : h.skins) if (s.name == name || h.name + " : " + s.name == name) return "bust:" + h.id + ":" + s.id + ":0";
		if (h.weapon.name == name) return "weapon:" + h.weapon.id + ":0";
	}
	for (const World& w : content.worlds) if (w.name == name) return "world:" + w.id;
	for (const Weapon& w : content.weapons) if (w.name == name) return "weapon:" + w.id + ":" + std::to_string(profile.weapons[w.id].evolution);
	return "sym:trophy";
}
void Game::ShowHub()
{
	const World* w = content.FindWorld(profile.selectedWorld);
	ShowStage(w ? *w : content.worlds.front());
}
void Game::ShowHero(const std::string& id)
{
	shownHero = id;
	if (profile.IsUnlocked(id)) profile.selectedHero = id;
}

void Game::Open(Screen next)
{
	const auto field = [](Screen s) { return s == Screen::WorldEditor || s == Screen::CreatureEditor || s == Screen::Results; };
	const bool wasField = field(screen);
	if (World* w = Edited(); w && wasField) SanitizeCustomWorld(*w, content);
	if (screen == Screen::Results && next != Screen::Results) battle.reset();
	screen = next;
	onField = false;
	tryOn.clear();
	if (wasField && !field(next) && next != Screen::Battle) ShowHub();
	if (screen == Screen::Battle) return;
	// Accessoires ou succès obtenus dans les menus : ils peuvent débloquer des skins.
	for (const auto& name : profile.RefreshUnlocks(content)) Say(IconOf(name), "Débloqué : " + name, ui::color::kGold);
	Save();
}
void Game::StartBattle()
{
	const rs::Hero* h = content.FindHero(profile.selectedHero);
	World* custom = profile.FindCustomWorld(profile.selectedWorld);
	if (custom) SanitizeCustomWorld(*custom, content);
	const World* w = custom ? custom : content.FindWorld(profile.selectedWorld);
	if (!h || !w || !Battle::Playable(*w) || !(custom || profile.IsUnlocked(w->id)))
	{
		Cue(Sfx::Denied);
		Say("sym:skullsign", "Ce monde a besoin d'au moins un monstre.", ui::color::kRed);
		return;
	}
	battle.reset();
	battle = std::make_unique<Battle>(content, profile, *h, *w, (static_cast<uint64_t>(rng.Next()) << 32) | rng.Next());
	ShowStage(battle->world);
	upcoming = scene.Preload(battle->world, content);
	paused = forging = false;
	loots.clear();
	screen = Screen::Battle;
}
void Game::EditWorld(const std::string& id)
{
	editedWorld = id;
	editorCenter = {};
	if (const World* w = Edited()) ShowStage(*w);
	Open(Screen::WorldEditor);
}
void Game::EditCreature(bool boss, int index)
{
	editedBoss = boss;
	editedIndex = index;
	Open(Screen::CreatureEditor);
}
bool Game::Evolve(const Weapon& w)
{
	if (!profile.Evolve(w)) return false;
	Cue(Sfx::Evolve);
	const int e = profile.weapons[w.id].evolution;
	Say("weapon:" + w.id + ":" + std::to_string(e), "Évolution : " + w.evolutions[static_cast<size_t>(e)].name, ui::color::kGold);
	if (battle) battle->RefreshStats();
	Save();
	return true;
}

std::array<std::string, 2> Game::Music() const
{
	if ((screen == Screen::Battle || screen == Screen::Results) && battle)
	{
		const std::string world = TrackOf(battle->world, content);
		if (screen == Screen::Results) return {world, "menu"};
		if (battle->IsBossWave() && battle->phase == Phase::Fighting) return {"boss", world};
		return {world, "boss"};
	}
	const World* custom = profile.FindCustomWorld(profile.selectedWorld);
	const World* w = custom ? custom : content.FindWorld(profile.selectedWorld);
	const bool making = screen == Screen::Creative || screen == Screen::WorldEditor || screen == Screen::CreatureEditor;
	return {making ? "creative" : "menu", w ? TrackOf(*w, content) : "foret"};
}
float Game::MusicLevel() const
{
	return screen == Screen::Battle && battle && (paused || forging || battle->phase == Phase::Choosing) ? .45f : 1.f;
}

void Game::Frame(const GameInput& input, float dt, float width, float height)
{
	clock += dt;
	sounds.clear();
	toasts.erase(std::remove_if(toasts.begin(), toasts.end(), [this](const Toast& t) { return t.until < clock; }), toasts.end());
	loots.erase(std::remove_if(loots.begin(), loots.end(), [this](const Loot& l) { return l.until < clock; }), loots.end());

	ui::Input in = input.ui;
	const bool field = screen == Screen::WorldEditor && onField && naming == Naming::None && question.empty();
	const bool fighting = screen == Screen::Battle && battle && !paused && !forging && battle->phase != Phase::Choosing;
	const auto a = static_cast<size_t>(ui::Button::A);
	const bool stamp = field && in.pressed[a] && in.device != ui::Device::Mouse;
	if (field || fighting) in.nav = {}; // la direction déplace le curseur ou le héros
	if (field) in.pressed[a] = false;
	const bool window = screen == Screen::Battle && battle && (paused || forging || battle->phase == Phase::Choosing);
	const int layers = (Typing() || !question.empty() ? 1 : 0) + (window ? 1 : 0);
	ui.Begin(in, dt, width, height, ScreenName(), layers);
	const bool wasPaused = paused;
	Draw();
	ui.End();
	if (paused != wasPaused) ui.feedback = paused ? ui::Ui::Feedback::Clicked : ui::Ui::Feedback::Back;
	// Un achat ou une évolution a déjà son propre son.
	using Heard = ui::Ui::Feedback;
	if (sounds.empty() && ui.feedback != Heard::None) Cue(ui.feedback == Heard::Moved ? Sfx::Move : (ui.feedback == Heard::Back ? Sfx::Back : (ui.feedback == Heard::Denied ? Sfx::Denied : Sfx::Click)));
	// L'état peut avoir changé pendant Draw : la suite se fie à l'écran courant.
	items.clear();
	if (stamp) Stamp(editorCenter);
	TickScene(input, dt);
}

void Game::TickScene(const GameInput& input, float dt)
{
	if ((screen == Screen::Battle || screen == Screen::Results) && battle)
	{
		TickBattle(input, dt);
		return;
	}
	if (screen == Screen::WorldEditor)
	{
		TickEditor(input, dt, naming == Naming::None && question.empty());
		return;
	}
	if (screen == Screen::CreatureEditor)
	{
		if (const Monster* m = EditedMonster())
		{
			World only;
			only.bosses.push_back(*m);
			scene.Lineup(only, {-250, 480}, clock, items);
			const float d = 260 + 210 * m->size;
			camera = {{-d, -.36f * d, .75f * d}, -28 * kDegree, 0, 60};
		}
		return;
	}
	// Le héros affiché pose à droite de l'écran, le menu occupe la gauche.
	const rs::Hero& h = Shown();
	Profile dressed; // copie légère : l'essayage de la boutique ne modifie pas le vrai profil
	dressed.heroes[h.id] = profile.heroes[h.id];
	if (const Accessory* a = content.FindAccessory(tryOn)) dressed.heroes[h.id].equipment[a->slot] = a->id;
	if (screen != Screen::Bag && screen != Screen::Forge) scene.Hero(content, dressed, h, {}, kPi + .35f * std::sin(clock * .6f), clock, items);
	const bool wide = screen == Screen::Heroes || screen == Screen::Shop || screen == Screen::Play;
	camera = {{-430, wide ? -150.f : -115.f, 172}, -10 * kDegree, 0, 60};
}

void Game::TickEditor(const GameInput& input, float dt, bool active)
{
	World* w = Edited();
	if (!w) return;
	const bool mouse = input.ui.device == ui::Device::Mouse;
	if (active && (onField || mouse)) editorCenter += input.move * (1400.f * dt);
	if (editorCenter.Len() > kArenaRadius) editorCenter = editorCenter.Norm() * kArenaRadius;
	camera = {{editorCenter.x - 1250, editorCenter.y - 380, 2100}, -59 * kDegree, 0, 70};
	scene.Lineup(*w, {}, clock, items);
	if (!active) return;
	if (onField) scene.Cursor(eraser ? "" : brush, editorCenter, brushScale, items);
	else if (mouse && input.aiming && !ui.MouseOverPanel())
	{
		scene.Cursor(eraser ? "" : brush, input.ground, brushScale, items);
		if (input.ui.mousePressed) Stamp(input.ground);
	}
}
void Game::Stamp(Vec2 at)
{
	World* w = Edited();
	if (!w) return;
	if (eraser)
	{
		size_t best = w->placed.size();
		float distance = 200;
		for (size_t i = 0; i < w->placed.size(); ++i)
			if (const float d = (w->placed[i].pos - at).Len(); d < distance) { distance = d; best = i; }
		if (best == w->placed.size()) return;
		Cue(Sfx::Erase);
		w->placed.erase(w->placed.begin() + static_cast<std::ptrdiff_t>(best));
	}
	else
	{
		if (at.Len() > kArenaRadius - 100 || at.Len() < 250) { Cue(Sfx::Denied); Say("sym:palette", "Le centre et les bords doivent rester libres.", ui::color::kRed); return; }
		if (w->placed.size() >= kMaxPlaced) { Cue(Sfx::Denied); Say("sym:palette", "Limite de 400 décors atteinte.", ui::color::kRed); return; }
		Cue(Sfx::Place);
		w->placed.push_back({brush, at, rng.Range(0, 2 * kPi), brushScale});
	}
	ShowStage(*w);
}

void Game::TickBattle(const GameInput& input, float dt)
{
	if (screen == Screen::Battle)
	{
		const bool running = !paused && !forging && question.empty();
		// Le bouton qui valide une carte sert aussi à la ruée : il doit d'abord être relâché.
		if (!running || battle->phase == Phase::Choosing) dashReady = false;
		else if (!input.dash) dashReady = true;
		if (running)
		{
			BattleInput in;
			in.move = input.move;
			in.dash = input.dash && dashReady && !(input.ui.device == ui::Device::Pad && battle->NearMerchant());
			battle->Tick(dt, in);
			TickEvents();
			for (const SoundCue& s : battle->TakeSounds()) sounds.push_back(s);
		}
		if (battle->phase != Phase::Merchant) forging = false;
		if (battle->phase == Phase::Over)
		{
			screen = Screen::Results;
			paused = forging = false;
			Save();
		}
	}
	scene.Battle(*battle, items);
	camera = {{battle->hero.pos.x - 980, battle->hero.pos.y, 1560}, -57 * kDegree, 0, 68};
}

void Game::TickEvents()
{
	using namespace ui::color;
	const std::string bust = "bust:" + battle->heroDef.id + ":" + profile.heroes[battle->heroDef.id].skin + ":" + std::to_string(profile.heroes[battle->heroDef.id].Evolution());
	for (const BattleEvent& e : battle->TakeEvents())
	{
		const std::string n = std::to_string(e.value);
		switch (e.kind)
		{
		case EventKind::HeroLevel: Cue(Sfx::LevelUp, .8f); Say(bust, e.name + " : niveau " + n + " (+1 point)"); break;
		case EventKind::HeroEvolved: Cue(Sfx::Evolve); Say(bust, "ÉVOLUTION : " + e.name + " !", kGold); break;
		case EventKind::WeaponLevel: Cue(Sfx::WeaponUp, .6f); Say(IconOf(e.name), e.name + " : niveau " + n); break;
		case EventKind::WeaponBlocked: Cue(Sfx::Blocked); Say(IconOf(e.name), e.name + " doit évoluer chez le forgeron", kRed); break;
		case EventKind::Unlocked: Cue(Sfx::Unlock); Say(IconOf(e.name), "Débloqué : " + e.name, kGold); break;
		case EventKind::BossSpawn: Cue(Sfx::BossSpawn); Say("sym:boss", "BOSS : " + e.name, kRed); break;
		case EventKind::Loot:
			if (const Resource* r = content.FindResource(e.name))
			{
				const auto same = std::find_if(loots.begin(), loots.end(), [r](const Loot& l) { return l.resource == r; });
				if (same != loots.end()) { same->count += e.value; same->until = clock + 4; }
				else loots.push_back({r, e.value, clock + 4});
				if (loots.size() > 6) loots.erase(loots.begin());
				if (r->rarity == 2) Say("res:" + r->id, "Ultra rare ! " + r->name, kGold);
			}
			break;
		case EventKind::WaveCleared: Cue(Sfx::WaveClear); Save(); break;
		case EventKind::Revived: Cue(Sfx::Revive); Say("sym:revive", "Résurrection !", kGold); break;
		case EventKind::WaveStart: if (!battle->IsBossWave()) Cue(Sfx::WaveStart); break;
		case EventKind::HeroHit: Cue(Sfx::Hurt); break;
		case EventKind::Died: Cue(Sfx::Defeat); break;
		}
	}
}
}
