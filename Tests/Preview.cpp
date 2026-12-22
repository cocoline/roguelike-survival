// Rendu logiciel des vraies scènes du jeu, sans moteur. Usage : preview <scene> <sortie.ppm>
// scènes : heroes, monsters, bosses, props, icons:<items|weapons|symbols|mobs|heroes|worlds|gear>, battle:<monde>:<graine>:<vague>:<heros>,
// ui:<écran> (écrit aussi <sortie>.ui, à composer avec Tests/compose.py)
#include "Common.h"
#include "RsGame.h"
#include <cstdlib>
using namespace rs;

struct Renderer
{
	static constexpr int W = 1600, H = 900;
	std::vector<float> depth = std::vector<float>(W * H, 1e9f);
	std::vector<uint8_t> rgb = std::vector<uint8_t>(W * H * 3);
	Vec3 eye, fwd, right, up;
	float zoom = 1;

	/** Même convention qu'Unreal : repère main gauche, la droite de la caméra est +Y quand elle regarde +X. */
	void Look(Vec3 from, float yaw, float pitch, float fov)
	{
		eye = from;
		fwd = Rotate({1, 0, 0}, yaw, pitch); right = Rotate({0, 1, 0}, yaw, pitch); up = Rotate({0, 0, 1}, yaw, pitch);
		zoom = W / 2 / std::tan(fov * kPi / 360);
	}
	void Clear(uint32_t c) { for (int i = 0; i < W * H; ++i) for (int k = 0; k < 3; ++k) rgb[static_cast<size_t>(i * 3 + k)] = static_cast<uint8_t>(c >> (16 - 8 * k)); }
	void Draw(const Mesh& m, const SceneItem& it)
	{
		const auto place = [&](Vec3 v) { return Rotate({v.x * it.scale.x, v.y * it.scale.y, v.z * it.scale.z}, it.yaw, it.pitch) + it.pos; };
		for (const Tri& t : m.tris) Fill(place(t.a), place(t.b), place(t.c), it.flash ? 0xffffffu : t.color);
	}
	void Fill(Vec3 a, Vec3 b, Vec3 c, uint32_t color)
	{
		const Vec3 n = (b - a).Cross(c - a).Norm();
		if (n.Dot(a - eye) >= 0) return; // face arrière : révèle toute facette mal orientée
		const float sun = std::max(0.f, n.Dot(Vec3{-.45f, -.35f, .82f}.Norm())), fill = std::max(0.f, n.Dot(Vec3{.6f, .5f, .4f}.Norm()));
		color = Shade(color, .3f + .72f * sun + .22f * fill);
		float sx[3], sy[3], sz[3];
		const Vec3 v[3] = {a, b, c};
		for (int i = 0; i < 3; ++i)
		{
			const Vec3 d = v[i] - eye;
			sz[i] = d.Dot(fwd);
			if (sz[i] < 10) return;
			sx[i] = W / 2 + d.Dot(right) / sz[i] * zoom;
			sy[i] = H / 2 - d.Dot(up) / sz[i] * zoom;
		}
		const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
		if (std::fabs(area) < 1e-6f) return;
		const int x0 = static_cast<int>(Clamp(std::min({sx[0], sx[1], sx[2]}), 0, W - 1)), x1 = static_cast<int>(Clamp(std::max({sx[0], sx[1], sx[2]}) + 1, 0, W - 1));
		const int y0 = static_cast<int>(Clamp(std::min({sy[0], sy[1], sy[2]}), 0, H - 1)), y1 = static_cast<int>(Clamp(std::max({sy[0], sy[1], sy[2]}) + 1, 0, H - 1));
		for (int y = y0; y <= y1; ++y)
			for (int x = x0; x <= x1; ++x)
			{
				const float px = static_cast<float>(x) + .5f, py = static_cast<float>(y) + .5f;
				const float w1 = ((px - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (py - sy[0])) / area;
				const float w2 = ((sx[1] - sx[0]) * (py - sy[0]) - (px - sx[0]) * (sy[1] - sy[0])) / area;
				if (w1 < 0 || w2 < 0 || w1 + w2 > 1) continue;
				const float z = 1 / ((1 - w1 - w2) / sz[0] + w1 / sz[1] + w2 / sz[2]);
				const size_t i = static_cast<size_t>(y * W + x);
				if (z >= depth[i]) continue;
				depth[i] = z;
				for (size_t k = 0; k < 3; ++k) rgb[i * 3 + k] = static_cast<uint8_t>(color >> (16 - 8 * k));
			}
	}
	void Save(const char* path) const
	{
		std::ofstream f(path, std::ios::binary);
		f << "P6 " << W << " " << H << " 255\n";
		f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
	}
};

int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	const std::string what = argv[1];
	static Content content;
	content.Load(ReadData);
	static Profile p;
	p.Prepare(content);
	for (const Hero& h : content.heroes) for (const Skin& s : h.skins) p.unlocked.insert(s.id);
	Renderer r;
	SceneBuilder scene;
	std::vector<SceneItem> items;
	std::vector<std::unique_ptr<Mesh>> own;
	const auto show = [&](Mesh m, Vec3 at, float yaw, float s) { own.push_back(std::make_unique<Mesh>(std::move(m))); SceneItem i; i.mesh = own.back().get(); i.pos = at; i.yaw = yaw; i.scale = {s, s, s}; items.push_back(i); };
	if (what == "heroes" || what.rfind("skins:", 0) == 0)
	{
		r.Clear(0x6d86a0);
		r.Look({-1500, 0, 620}, 0, -.33f, 51);
		for (int row = 0; row < 3; ++row)
			for (int k = 0; k < 10; ++k)
			{
				const Hero& h = what == "heroes" ? content.heroes[static_cast<size_t>(k)] : *content.FindHero(what.substr(6));
				p.heroes[h.id].level = row * 40 + 1;
				p.SetSkin(h, h.skins[what == "heroes" ? static_cast<size_t>(row * 4) : static_cast<size_t>(k)]);
				if (row == 1 && what == "heroes") for (size_t s = 0; s < 3; ++s) { const Accessory& a = content.accessories[static_cast<size_t>(k) + s * 10]; p.accessories.insert(a.id); p.heroes[h.id].equipment[a.slot] = a.id; }
				else p.heroes[h.id].equipment.clear();
				scene.Hero(content, p, h, {}, kPi, 1, items);
				for (size_t i = items.size() - 6; i < items.size(); ++i) items[i].pos = items[i].pos + Vec3{(1.f - static_cast<float>(row)) * -20, (static_cast<float>(k) - 4.5f) * 135, static_cast<float>(1 - row) * 235};
			}
	}
	else if (what == "monsters" || what == "bosses")
	{
		const bool boss = what == "bosses";
		r.Clear(0x6d86a0);
		r.Look({-2300, 0, 1150}, 0, -.46f, 48);
		size_t n = 0;
		for (const World& w : content.worlds)
			for (const Monster& m : boss ? w.bosses : w.monsters)
			{
				const float col = static_cast<float>(n % 10), row = static_cast<float>(n / 10);
				show(models::Creature(m.body, m.color1, m.color2, boss), {(boss ? 350.f : 750.f) - (boss ? 420.f : 330.f) * row, (col - 4.5f) * (boss ? 205.f : 200.f), 0}, kPi * .92f, boss ? 1 : .85f);
				++n;
			}
	}
	else if (what.rfind("icons:", 0) == 0)
	{
		std::vector<std::string> keys;
		const std::string set = what.substr(6);
		if (set == "items") for (const Resource& x : content.resources) keys.push_back("res:" + x.id);
		if (set == "weapons") { for (const Weapon& w : content.weapons) for (int e = 0; e < 5; ++e) keys.push_back("weapon:" + w.id + ":" + std::to_string(e)); for (const Hero& h : content.heroes) for (int e = 0; e < 5; ++e) keys.push_back("weapon:" + h.weapon.id + ":" + std::to_string(e)); }
		if (set == "symbols") for (const auto& x : models::Symbols()) keys.push_back("sym:" + x);
		if (set == "gear") { for (const Accessory& a : content.accessories) keys.push_back("acc:" + a.id); for (const Boon& b : content.boons) keys.push_back("boon:" + b.id); }
		if (set == "worlds") { for (const World& w : content.worlds) keys.push_back("world:" + w.id); for (const auto& k : content.PropKinds()) keys.push_back("prop:" + k); }
		if (set == "heroes") for (const Hero& h : content.heroes) for (const Skin& s : h.skins) keys.push_back("bust:" + h.id + ":" + s.id + ":0");
		if (set == "mobs") for (const World& w : content.worlds) { for (const Monster& m : w.monsters) keys.push_back(IconMaker::MonsterKey(m)); for (const Monster& m : w.bosses) keys.push_back(IconMaker::MonsterKey(m)); }
		int cell = 200;
		while ((Renderer::W / cell) * (Renderer::H / cell) < static_cast<int>(keys.size())) --cell;
		r.Clear(0x3a3560);
		IconMaker icons(content);
		for (size_t k = 0; k < keys.size(); ++k)
		{
			const Image image = icons.Draw(keys[k], cell - 4);
			if (!image.size) { std::printf("icône vide : %s\n", keys[k].c_str()); continue; }
			const int ox = static_cast<int>(k) % (Renderer::W / cell) * cell + 2, oy = static_cast<int>(k) / (Renderer::W / cell) * cell + 2;
			for (int y = 0; y < image.size; ++y)
				for (int x = 0; x < image.size; ++x)
				{
					const uint8_t* src = &image.bgra[static_cast<size_t>((y * image.size + x) * 4)];
					uint8_t* dst = &r.rgb[static_cast<size_t>(((oy + y) * Renderer::W + ox + x) * 3)];
					for (int c = 0; c < 3; ++c) dst[c] = static_cast<uint8_t>((src[2 - c] * src[3] + dst[c] * (255 - src[3])) / 255);
				}
		}
	}
	else if (what.rfind("ui:", 0) == 0)
	{
		// Profil avancé, puis quelques images de jeu réelles jusqu'à l'écran demandé.
		const std::string name = what.substr(3);
		p.gold = 48250;
		for (const Resource& x : content.resources) if (x.name.size() % 3) p.resources[x.id] = static_cast<int>(x.name.size()) * (3 - x.rarity) * 4;
		for (size_t k = 0; k < 6; ++k) { p.unlocked.insert(content.heroes[k].id); p.unlocked.insert(content.worlds[k].id); p.heroes[content.heroes[k].id].level = 47 - 7 * static_cast<int>(k); }
		for (const Hero& h : content.heroes) for (size_t k = 5; k < 10; ++k) p.unlocked.erase(h.skins[k].id);
		int k = 0;
		for (auto& x : p.weapons) { x.second.evolution = k % 4; x.second.level = k % 3 ? x.second.Cap() - 7 : x.second.Cap(); x.second.xp = 40 * k; ++k; }
		for (size_t j = 0; j < 30; j += 2) p.accessories.insert(content.accessories[j].id);
		const Hero& hero = content.heroes[name.size() % 6];
		for (int j = 0; j < 4; ++j) p.Learn(hero, hero.tree[0]);
		p.heroes[hero.id].equipment["dos"] = content.accessories[12].id;
		for (size_t j = 1; j < 5; ++j) { World& w = p.CreateWorld(content.worlds[j], content); w.name = "Mon monde " + std::to_string(j); w.placed = content.worlds[j].Layout(); w.monsters.assign(content.worlds[j].monsters.begin(), content.worlds[j].monsters.begin() + 3); w.bosses.assign(content.worlds[j].bosses.begin(), content.worlds[j].bosses.begin() + 1); }
		static Game game(content, p, 7); // garde ses maillages en vie jusqu'au rendu final
		game.ShowHero(hero.id);
		const auto step = [&](int frames, int button = -1, Vec2 nav = {}, bool fight = false)
		{
			for (int f = 0; f < frames; ++f)
			{
				GameInput in;
				in.ui.device = name.back() == '_' ? ui::Device::Mouse : ui::Device::Pad;
				if (f == 0 && button >= 0) in.ui.pressed[static_cast<size_t>(button)] = true;
				if (f == 0) in.ui.nav = nav;
				if (fight) { const Battle& b = *game.CurrentBattle(); in.move = Bot(b).move; if (b.phase == Phase::Choosing && f % 20 == 0) in.ui.pressed[0] = true; if (b.phase == Phase::Merchant && f % 20 == 0) in.ui.pressed[3] = true; const_cast<Battle&>(b).hero.hp = b.hero.maxHp * .72f; }
				game.Frame(in, 1.f / 60, 1920, 1080);
			}
		};
		const std::map<std::string, Screen> direct = {{"home", Screen::Home}, {"play", Screen::Play}, {"heroes", Screen::Heroes}, {"skins", Screen::Heroes}, {"gear", Screen::Heroes}, {"skills", Screen::Heroes}, {"forge", Screen::Forge}, {"shop", Screen::Shop}, {"bag", Screen::Bag}, {"creative", Screen::Creative}, {"options", Screen::Options}};
		step(3);
		if (direct.count(name)) game.Open(direct.at(name));
		if (name.rfind("world", 0) == 0) game.EditWorld(p.customWorlds.front().id);
		if (name.rfind("creature", 0) == 0) { game.EditWorld(p.customWorlds.front().id); game.EditCreature(name.size() % 2 == 0, 0); }
		step(3);
		const int tabs = name == "skins" ? 1 : (name == "gear" ? 2 : (name == "skills" ? 3 : (std::isdigit(static_cast<unsigned char>(name.back())) ? name.back() - '0' : 0)));
		for (int t = 0; t < tabs; ++t) step(3, 5);
		if (name == "skins" || name == "gear" || name == "skills") { step(2, -1, {0, 1}); step(2, -1, {0, 1}); step(2, -1, {0, 1}); step(2, -1, {1, 0}); }
		if (name == "worldfield") { step(3, 2); }
		if (name == "keyboard") { game.EditWorld(p.customWorlds.front().id); game.EditCreature(false, 0); step(3); step(3, 5); step(3); step(3, 0); }
		if (name == "cards" || name == "hud" || name == "pause" || name == "results" || name == "merchant") { game.StartBattle(); step(4); }
		if (name != "cards" && game.CurrentBattle())
		{
			const int goal = name == "merchant" ? 6 : 5;
			for (int f = 0; f < 60 * 900 && game.CurrentBattle()->wave < goal && !(name == "merchant" && game.CurrentBattle()->phase == Phase::Merchant); ++f) step(1, game.CurrentBattle()->phase == Phase::Choosing && f % 9 == 0 ? 0 : (game.CurrentBattle()->phase == Phase::Merchant && f % 9 == 0 ? 3 : -1), {}, true);
			if (name == "merchant") step(30);
			else step(260, -1, {}, true);
			if (name == "pause" || name == "results") step(3, 6);
			if (name == "results") { step(3, -1, {1, 0}); step(3, 0); step(3, -1, {1, 0}); step(3, 0); step(5); }
		}
		r.Clear(game.stage.fog);
		show(SceneBuilder::WorldMesh(game.stage, game.stage.Layout()), {}, 0, 1);
		items.insert(items.end(), game.items.begin(), game.items.end());
		r.Look(game.camera.at, game.camera.yaw, game.camera.pitch, game.camera.fov);
		IconMaker icons(content);
		std::ofstream out(std::string(argv[2]) + ".ui", std::ios::binary);
		std::set<std::string> done;
		for (const ui::Cmd& c : game.ui.cmds)
		{
			if (c.kind == ui::CmdKind::Image && done.insert(c.text).second)
			{
				const Image image = icons.Draw(c.text, 128);
				if (!image.size) std::printf("icône vide : %s\n", c.text.c_str());
				else { out << "I\t" << c.text << "\t" << image.size << "\n"; out.write(reinterpret_cast<const char*>(image.bgra.data()), static_cast<std::streamsize>(image.bgra.size())); }
			}
			out << "C\t" << static_cast<int>(c.kind) << "\t" << c.r.x << "\t" << c.r.y << "\t" << c.r.w << "\t" << c.r.h << "\t" << c.color << "\t" << c.border << "\t" << c.radius << "\t" << c.stroke << "\t" << c.size << "\t" << c.bold << "\t" << c.text << "\n";
		}
	}
	else if (what == "props")
	{
		r.Clear(0x6d86a0);
		r.Look({-1500, 0, 1300}, 0, -.62f, 62);
		const auto kinds = content.PropKinds();
		for (size_t k = 0; k < kinds.size(); ++k) show(models::Prop(kinds[k]), {500 - 300.f * static_cast<float>(k / 8), -1000 + 290.f * static_cast<float>(k % 8), 0}, kPi * .85f, 1);
	}
	else
	{
		std::stringstream s(what);
		std::string part, world, seed, wave, hero;
		std::getline(s, part, ':'); std::getline(s, world, ':'); std::getline(s, seed, ':'); std::getline(s, wave, ':'); std::getline(s, hero, ':');
		const World& w = *content.FindWorld(world);
		p.AddHeroXp(hero, 60000);
		for (auto& x : p.weapons) { x.second.evolution = 3; x.second.level = 70; }
		static Battle b(content, p, *content.FindHero(hero), w, static_cast<uint64_t>(std::atoi(seed.c_str())));
		const int goal = std::atoi(wave.c_str());
		float inWave = 0;
		while (inWave < 6 && b.phase != Phase::Over)
		{
			if (b.phase == Phase::Choosing) b.Choose(0);
			if (b.phase == Phase::Merchant) b.LeaveMerchant();
			b.hero.hp = b.hero.maxHp;
			b.Tick(1.f / 60, Bot(b));
			if (b.wave >= goal) inWave += 1.f / 60;
		}
		r.Clear(w.fog);
		show(SceneBuilder::WorldMesh(w, b.layout), {}, 0, 1);
		scene.Battle(b, items);
		r.Look({b.hero.pos.x - 980, b.hero.pos.y, 1560}, 0, -57 * kPi / 180, 68); // caméra de SurvivalPawn
		std::printf("%zu objets, %zu ennemis\n", items.size(), b.enemies.size());
	}
	for (const SceneItem& i : items) r.Draw(*i.mesh, i);
	r.Save(argv[2]);
	return 0;
}
