// Rendu logiciel des vraies scènes du jeu, sans moteur. Usage : preview <scene> <sortie.ppm>
// scènes : heroes, monsters, props, battle:<monde>:<graine>:<vague>:<heros>
#include "Common.h"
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
	Content content;
	content.Load(ReadData);
	Profile p;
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
				for (size_t i = items.size() - 4; i < items.size(); ++i) items[i].pos = items[i].pos + Vec3{(1.f - static_cast<float>(row)) * -20, (static_cast<float>(k) - 4.5f) * 135, static_cast<float>(1 - row) * 235};
			}
	}
	else if (what == "monsters")
	{
		r.Clear(0x6d86a0);
		r.Look({-2100, 0, 1500}, 0, -.6f, 58);
		for (size_t w = 0; w < 10; ++w)
		{
			for (size_t k = 0; k < 5; ++k) { const Monster& m = content.worlds[w].monsters[k]; show(models::Creature(m.body, m.color1, m.color2, false), {700 - 175.f * static_cast<float>(w), -1080 + 210.f * static_cast<float>(k), 0}, kPi * .9f, m.size); }
			for (size_t k = 0; k < 3; ++k) { const Monster& m = content.worlds[w].bosses[k]; show(models::Creature(m.body, m.color1, m.color2, true), {700 - 175.f * static_cast<float>(w), 130 + 340.f * static_cast<float>(k), 0}, kPi * .9f, m.size * .42f); }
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
