#include "RsIcons.h"
#include <algorithm>
#include <cstdlib>

namespace rs
{
namespace
{
struct View
{
	float yaw = 0, pitch = 0;
	/** Part de la hauteur gardée en partant du haut (portraits en buste). */
	float crop = 1;
};
std::vector<std::string> Split(const std::string& s, char sep)
{
	std::vector<std::string> out(1);
	for (const char c : s) { if (c == sep) out.emplace_back(); else out.back() += c; }
	return out;
}

/** Rendu orthographique suréchantillonné, cadré automatiquement, avec liseré sombre autour de la silhouette. */
Image Rasterize(const std::vector<Tri>& tris, int size, View view)
{
	const int over = size <= 96 ? 4 : (size <= 192 ? 3 : 2), n = size * over;
	const Vec3 fwd = Rotate({1, 0, 0}, view.yaw, view.pitch), right = Rotate({0, 1, 0}, view.yaw, view.pitch), up = Rotate({0, 0, 1}, view.yaw, view.pitch);
	struct Point { float x, y, z; };
	const auto project = [&](Vec3 v) { return Point{v.Dot(right), -v.Dot(up), v.Dot(fwd)}; };
	float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
	for (const Tri& t : tris) for (const Vec3& v : {t.a, t.b, t.c}) { const Point p = project(v); x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
	if (view.crop < 1)
	{
		y1 = y0 + (y1 - y0) * view.crop;
		const float half = (y1 - y0) * .5f; // un buste se cadre sur l'axe du corps, pas sur l'arme ou les ailes
		x0 = -half; x1 = half;
	}
	const float border = .04f * static_cast<float>(size), scale = (static_cast<float>(size) - 2 * border) * static_cast<float>(over) / std::max({x1 - x0, y1 - y0, 1.f});
	const float ox = static_cast<float>(n) / 2 - (x0 + x1) / 2 * scale, oy = static_cast<float>(n) / 2 - (y0 + y1) / 2 * scale;

	std::vector<float> depth(static_cast<size_t>(n * n), 1e9f);
	std::vector<Vec3> color(static_cast<size_t>(n * n));
	const Vec3 sun = Rotate(Vec3{-.62f, -.5f, .75f}.Norm(), view.yaw, view.pitch), fill = Rotate(Vec3{-.4f, .8f, .1f}.Norm(), view.yaw, view.pitch);
	for (const Tri& t : tris)
	{
		const Vec3 normal = (t.b - t.a).Cross(t.c - t.a).Norm();
		const float facing = -normal.Dot(fwd);
		if (facing <= 0) continue;
		const float light = .46f + .62f * std::max(0.f, normal.Dot(sun)) + .16f * std::max(0.f, normal.Dot(fill)) + (facing < .4f && normal.Dot(up) > 0 ? .14f : 0.f);
		const auto channel = [&t](int shift) { return static_cast<float>((t.color >> shift) & 255u); };
		// Ombres légèrement bleutées, lumières légèrement chaudes.
		const Vec3 shade{std::min(255.f, channel(16) * light * 1.03f), std::min(255.f, channel(8) * light), std::min(255.f, channel(0) * (light + (1 - light) * .14f))};
		Point p[3] = {project(t.a), project(t.b), project(t.c)};
		for (Point& q : p) { q.x = q.x * scale + ox; q.y = q.y * scale + oy; }
		const float area = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y);
		if (std::fabs(area) < 1e-6f) continue;
		const auto bound = [n](float v) { return static_cast<int>(Clamp(v, 0, static_cast<float>(n - 1))); };
		const int bx0 = bound(std::min({p[0].x, p[1].x, p[2].x})), bx1 = bound(std::max({p[0].x, p[1].x, p[2].x}) + 1);
		const int by0 = bound(std::min({p[0].y, p[1].y, p[2].y})), by1 = bound(std::max({p[0].y, p[1].y, p[2].y}) + 1);
		for (int y = by0; y <= by1; ++y)
			for (int x = bx0; x <= bx1; ++x)
			{
				const float px = static_cast<float>(x) + .5f, py = static_cast<float>(y) + .5f;
				const float w1 = ((px - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (py - p[0].y)) / area;
				const float w2 = ((p[1].x - p[0].x) * (py - p[0].y) - (px - p[0].x) * (p[1].y - p[0].y)) / area;
				if (w1 < 0 || w2 < 0 || w1 + w2 > 1) continue;
				const float z = p[0].z + w1 * (p[1].z - p[0].z) + w2 * (p[2].z - p[0].z);
				const size_t i = static_cast<size_t>(y * n + x);
				if (z >= depth[i]) continue;
				depth[i] = z;
				color[i] = shade;
			}
	}

	// Réduction, puis liseré : couverture maximale dans un petit disque autour du pixel.
	const size_t count = static_cast<size_t>(size * size);
	std::vector<float> cover(count);
	std::vector<Vec3> small(count);
	const float samples = static_cast<float>(over * over);
	for (int y = 0; y < size; ++y)
		for (int x = 0; x < size; ++x)
		{
			Vec3 sum;
			int hit = 0;
			for (int sy = 0; sy < over; ++sy)
				for (int sx = 0; sx < over; ++sx)
				{
					const size_t i = static_cast<size_t>((y * over + sy) * n + x * over + sx);
					if (depth[i] < 1e8f) { sum = sum + color[i]; ++hit; }
				}
			const size_t o = static_cast<size_t>(y * size + x);
			cover[o] = static_cast<float>(hit) / samples;
			if (hit) small[o] = sum * (1.f / static_cast<float>(hit));
		}
	Image image;
	image.size = size;
	image.bgra.resize(count * 4);
	const float reach = std::max(1.f, static_cast<float>(size) * .02f);
	const int r = static_cast<int>(std::ceil(reach));
	const Vec3 ink{22, 18, 42};
	// Voisins du plus influent au moins influent : la recherche s'arrête dès qu'aucun ne peut plus rien apporter.
	struct Neighbour { int dx, dy; float fade; };
	std::vector<Neighbour> disc;
	for (int dy = -r; dy <= r; ++dy)
		for (int dx = -r; dx <= r; ++dx)
			if (const float fade = Clamp(reach + .5f - std::sqrt(static_cast<float>(dx * dx + dy * dy)), 0, 1); fade > 0) disc.push_back({dx, dy, fade});
	std::stable_sort(disc.begin(), disc.end(), [](const Neighbour& a, const Neighbour& b) { return a.fade > b.fade; });
	// Somme cumulée des pixels couverts : dit d'un coup si un voisinage est vide.
	const size_t row = static_cast<size_t>(size + 1);
	std::vector<int> filled(row * row);
	for (size_t y = 1; y < row; ++y)
		for (size_t x = 1; x < row; ++x) filled[y * row + x] = (cover[(y - 1) * (row - 1) + x - 1] > 0) + filled[(y - 1) * row + x] + filled[y * row + x - 1] - filled[(y - 1) * row + x - 1];
	const auto empty = [&](int x, int y)
	{
		const size_t ax = static_cast<size_t>(std::max(0, x - r)), bx = static_cast<size_t>(std::min(size, x + r + 1)), ay = static_cast<size_t>(std::max(0, y - r)), by = static_cast<size_t>(std::min(size, y + r + 1));
		return filled[by * row + bx] - filled[ay * row + bx] - filled[by * row + ax] + filled[ay * row + ax] == 0;
	};
	for (int y = 0; y < size; ++y)
		for (int x = 0; x < size; ++x)
		{
			const size_t o = static_cast<size_t>(y * size + x);
			float edge = cover[o];
			if (edge < 1 && !empty(x, y))
				for (const Neighbour& k : disc)
				{
					if (k.fade <= edge) break;
					if (x + k.dx < 0 || y + k.dy < 0 || x + k.dx >= size || y + k.dy >= size) continue;
					edge = std::max(edge, cover[static_cast<size_t>((y + k.dy) * size + x + k.dx)] * k.fade);
				}
			const Vec3 c = edge > 0 ? small[o] * (cover[o] / edge) + ink * (1 - cover[o] / edge) : ink;
			image.bgra[o * 4] = static_cast<uint8_t>(c.z); image.bgra[o * 4 + 1] = static_cast<uint8_t>(c.y); image.bgra[o * 4 + 2] = static_cast<uint8_t>(c.x);
			image.bgra[o * 4 + 3] = static_cast<uint8_t>(edge * 255 + .5f);
		}
	return image;
}
/** Dégradés blancs, teintés par l'interface : halo, fondus horizontal et vertical, rayons. */
Image Effect(const std::string& name, int size)
{
	Image image;
	image.size = size;
	image.bgra.resize(static_cast<size_t>(size * size * 4), 255);
	for (int y = 0; y < size; ++y)
		for (int x = 0; x < size; ++x)
		{
			const float u = (static_cast<float>(x) + .5f) / static_cast<float>(size), v = (static_cast<float>(y) + .5f) / static_cast<float>(size);
			const Vec2 d{u * 2 - 1, v * 2 - 1};
			float a = 0;
			if (name == "fadeh") a = 1 - u;
			else if (name == "fadev") a = 1 - v;
			else if (name == "fadeup") a = v;
			else if (name == "rays") a = Clamp(1 - d.Len(), 0, 1) * (std::sin(d.Angle() * 12) > 0 ? .9f : .35f);
			else { a = Clamp(1 - d.Len(), 0, 1); a = a * a * (3 - 2 * a); }
			image.bgra[static_cast<size_t>((y * size + x) * 4 + 3)] = static_cast<uint8_t>(a * 255);
		}
	return image;
}
void Place(std::vector<Tri>& out, const Mesh& m, const SceneItem& i)
{
	const auto at = [&i](Vec3 v) { return Rotate({v.x * i.scale.x, v.y * i.scale.y, v.z * i.scale.z}, i.yaw, i.pitch) + i.pos; };
	for (const Tri& t : m.tris) out.push_back({at(t.a), at(t.b), at(t.c), t.color});
}
uint32_t Number(const std::string& s) { return static_cast<uint32_t>(std::strtoul(s.c_str(), nullptr, 10)); }
}

std::string IconMaker::MonsterKey(const Monster& m) { return "mob:" + m.body + ":" + std::to_string(m.color1) + ":" + std::to_string(m.color2) + (m.IsBoss() ? ":1" : ":0"); }
std::string IconMaker::WorldKey(const World& w)
{
	std::string key = "world:" + std::to_string(w.ground[0]) + ":" + std::to_string(w.ground[1]) + ":" + std::to_string(w.ground[2]) + ":";
	std::vector<std::string> kinds;
	for (const Prop& p : w.props) kinds.push_back(p.kind);
	for (const PlacedProp& p : w.placed) if (std::find(kinds.begin(), kinds.end(), p.kind) == kinds.end()) kinds.push_back(p.kind);
	if (kinds.size() > 5) kinds.resize(5);
	for (const auto& k : kinds) key += k + ",";
	return key;
}

Image IconMaker::Draw(const std::string& key, int size)
{
	std::vector<std::string> part = Split(key, ':');
	const std::string kind = part[0];
	part.resize(6);
	std::vector<Tri> tris;
	const auto show = [&](const Mesh& m, float yaw, float pitch = 0) { SceneItem i; i.yaw = yaw; i.pitch = pitch; Place(tris, m, i); };
	View front{.42f, -.3f, 1}; // légèrement de côté et d'en haut
	if (kind == "fx") return Effect(part[1], size);
	if (kind == "sym") { show(models::Symbol(part[1]), kPi + .12f); front.yaw = 0; front.pitch = -.12f; }
	else if (kind == "boon")
	{
		for (const Boon& b : content.boons) if (b.id == part[1]) show(models::Symbol(b.id == "pacte_de_sang" ? "pact" : Content::SymbolOf(b.stats)), kPi + .12f);
		front.yaw = 0; front.pitch = -.12f;
	}
	else if (kind == "res")
	{
		if (const Resource* r = content.FindResource(part[1])) show(models::Item(r->shape, r->color, r->second), kPi + .2f);
		front.yaw = 0; front.pitch = -.22f;
	}
	else if (kind == "acc")
	{
		if (const Accessory* a = content.FindAccessory(part[1])) show(models::Accessory(a->slot, a->model, a->color), a->slot == "dos" ? .35f : kPi - .45f); // un objet de dos se montre côté dos
		front.yaw = 0;
	}
	else if (kind == "weapon")
	{
		const Weapon* w = content.FindWeapon(part[1]);
		for (const Hero& h : content.heroes) if (h.weapon.id == part[1]) w = &h.weapon;
		const size_t e = std::min<size_t>(Number(part[2]), kEvolutions - 1);
		if (w && w->evolutions.size() == kEvolutions)
		{
			show(models::Held(w->model, w->evolutions[e].color, static_cast<int>(e)), w->model == "spirit" || w->model == "bomb" ? kPi : kPi / 4);
			// Les objets à plat se regardent du dessus, pointe en haut à droite ; un esprit ou une bombe, de face.
			front = w->model == "spirit" || w->model == "bomb" ? View{.3f, -.2f, 1} : View{0, -1.2f, 1};
		}
	}
	else if (kind == "mob") show(models::Creature(part[1], Number(part[2]), Number(part[3]), part[4] == "1"), kPi);
	else if (kind == "npc") { show(models::Merchant(), kPi); front = {.3f, -.1f, .7f}; }
	else if (kind == "prop") show(models::Prop(part[1]), kPi);
	else if (kind == "hero" || kind == "bust")
	{
		if (const Hero* h = content.FindHero(part[1]))
		{
			Profile p; // profil jetable : l'icône ne dépend que de la clé
			HeroProgress& progress = p.heroes[h->id];
			progress.skin = part[2];
			progress.level = static_cast<int>(std::min<uint32_t>(Number(part[3]), kEvolutions - 1)) * kLevelsPerEvolution + 1;
			std::vector<SceneItem> items;
			scene.Hero(content, p, *h, {}, kPi, 1, items);
			if (kind == "bust" && !items.empty()) items.pop_back(); // sans l'arme
			for (const SceneItem& i : items) Place(tris, *i.mesh, i);
		}
		if (kind == "bust") front = {.32f, -.1f, .66f};
		else front.pitch = -.15f;
	}
	else if (kind == "world")
	{
		std::string about = key;
		if (const World* w = content.FindWorld(part[1])) about = WorldKey(*w);
		part = Split(about, ':');
		part.resize(6);
		Mesh m;
		const uint32_t g[3] = {Number(part[1]), Number(part[2]), Number(part[3])};
		// Une petite île flottante.
		m.Lathe({0, 0, -170}, {{0, 0}, {70, 40}, {150, 110}, {200, 150}, {212, 170}}, 11, Shade(g[1], .62f));
		for (int i = 0; i < 11; ++i)
		{
			const auto rim = [](int k, float r) { const Vec2 d = Vec2::FromAngle(2 * kPi * (static_cast<float>(k) + .5f) / 11) * r; return Vec3{d.x, d.y, r > 150 ? 0.f : 10.f}; };
			m.tris.push_back({{0, 0, 14}, rim(i, 120), rim(i + 1, 120), g[i % 3]});
			m.tris.push_back({rim(i, 120), rim(i, 222), rim(i + 1, 222), g[(i + 1) % 3]});
			m.tris.push_back({rim(i, 120), rim(i + 1, 222), rim(i + 1, 120), g[(i + 2) % 3]});
			m.tris.push_back({rim(i, 222), rim(i, 200) - Vec3{0, 0, 26}, rim(i + 1, 222), g[i % 3]});
			m.tris.push_back({rim(i + 1, 222), rim(i, 200) - Vec3{0, 0, 26}, rim(i + 1, 200) - Vec3{0, 0, 26}, Shade(g[i % 3], .85f)});
		}
		const std::vector<std::string> kinds = Split(part[4], ',');
		const Vec3 spots[6] = {{110, -20, 5}, {40, 120, 5}, {20, -130, 5}, {-110, 80, 5}, {-120, -60, 5}, {-20, 10, 8}};
		const float tall[6] = {190, 160, 150, 90, 80, 100};
		for (size_t i = 0; i < 6 && kinds.size() > 1; ++i)
		{
			const Mesh prop = models::Prop(kinds[i % (kinds.size() - 1)]);
			float top = 1, wide = 1;
			for (const Tri& t : prop.tris) for (const Vec3& v : {t.a, t.b, t.c}) { top = std::max(top, v.z); wide = std::max(wide, std::fabs(v.y)); }
			m.Append(prop, spots[i], .9f * static_cast<float>(i) + 2.6f, std::min(tall[i] / top, tall[i] * .5f / wide));
		}
		show(m, 0);
		front.pitch = -.36f;
	}
	if (tris.empty()) return {};
	return Rasterize(tris, size, front);
}
}
