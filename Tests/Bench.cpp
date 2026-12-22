// Mesure du temps passé par image dans une partie avancée, hors moteur : Tests/build/bench
#include "Common.h"
#include "RsGame.h"
#include <chrono>
#include <set>
using namespace rs;
using Clock = std::chrono::steady_clock;
static double Ms(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

int main(int argc, char** argv)
{
	static Content content;
	content.Load(ReadData);
	const int goal = argc > 1 ? std::atoi(argv[1]) : 30;
	double loading = 0;
	size_t triangles = 0;
	for (const World& w : content.worlds)
	{
		const auto t = Clock::now();
		triangles = std::max(triangles, SceneBuilder::WorldMesh(w, w.Layout()).tris.size());
		loading = std::max(loading, Ms(t));
	}
	std::printf("décor : %.1f ms au pire, %zu triangles\n", loading, triangles);

	static Profile profile;
	profile.Prepare(content);
	for (auto& w : profile.weapons) { w.second.evolution = kEvolutions - 1; w.second.level = kMaxLevel; }
	for (const Hero& h : content.heroes) profile.AddHeroXp(h.id, 1e7);
	static Game game(content, profile, 11);
	game.StartBattle();
	std::vector<double> times;
	size_t items = 0, sections = 0, unique = 0, layers = 0, groups = 0, cmds = 0, enemies = 0;
	const Battle* b = game.CurrentBattle();
	for (int f = 0; f < 60 * 3000 && b->wave < goal; ++f)
	{
		GameInput in;
		in.ui.device = ui::Device::Pad;
		in.move = Bot(*b).move;
		in.ui.pressed[0] = b->phase == Phase::Choosing && f % 9 == 0;
		in.ui.pressed[3] = b->phase == Phase::Merchant && f % 9 == 0;
		const_cast<Battle*>(b)->hero.hp = b->hero.maxHp;
		const auto t = Clock::now();
		game.Frame(in, 1.f / 60, 1920, 1080);
		if (b->wave < goal - 6 || b->phase != Phase::Fighting) continue;
		times.push_back(Ms(t));
		if (game.items.size() > items)
		{
			items = game.items.size(); enemies = b->enemies.size(); cmds = game.ui.cmds.size(); sections = 0;
			std::set<std::pair<const Mesh*, uint32_t>> shared;
			for (const SceneItem& i : game.items) { std::set<uint32_t> colors; for (const Tri& x : i.mesh->tris) { colors.insert(x.color); shared.insert({i.mesh, x.color}); } sections += colors.size(); }
			unique = shared.size();
			std::vector<int> layer;
			ui::Layers(game.ui.cmds, 1920, 1080, layer);
			std::set<std::string> batches; // boîtes arrondies à part : chacune a ses propres paramètres
			size_t boxes = 0;
			for (size_t k = 0; k < layer.size(); ++k)
			{
				const ui::Cmd& c = game.ui.cmds[k];
				if (c.kind == ui::CmdKind::Box) ++boxes;
				else batches.insert(std::to_string(layer[k]) + (c.kind == ui::CmdKind::Text ? "texte" : c.text));
			}
			layers = static_cast<size_t>(*std::max_element(layer.begin(), layer.end()));
			groups = boxes + batches.size();
		}
	}
	std::sort(times.begin(), times.end());
	double sum = 0;
	for (const double t : times) sum += t;
	const auto at = [&times](double q) { return times[static_cast<size_t>(q * static_cast<double>(times.size() - 1))]; };
	std::printf("vague %d, %zu images : moyenne %.3f ms, 99 %% %.3f, pire %.3f\n", b->wave, times.size(), sum / static_cast<double>(times.size()), at(.99), at(1));
	std::printf("image la plus chargée : %zu ennemis, %zu objets, %zu sections de couleur, %zu avec partage ; %zu commandes d'interface, %zu dessins, %zu couches\n", enemies, items, sections, unique, cmds, groups, layers);
}
