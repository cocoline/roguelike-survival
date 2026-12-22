#include "RsAudio.h"
#include <algorithm>
#include <cmath>

namespace rs
{
namespace
{
constexpr float kRate = static_cast<float>(kSampleRate);
constexpr size_t kBlock = 64;

float Pitch(float midi) { return 440 * std::pow(2.f, (midi - 69) / 12); }

/** Table de sinus : bien plus rapide que std::sin pour des millions d'échantillons. */
struct SineTable
{
	std::array<float, 4097> v{};
	SineTable() { for (size_t i = 0; i < v.size(); ++i) v[i] = std::sin(2 * kPi * static_cast<float>(i) / 4096); }
	float At(float phase) const // phase dans [0, 1[
	{
		const float x = phase * 4096;
		const size_t i = static_cast<size_t>(x) & 4095;
		return v[i] + (v[i + 1] - v[i]) * (x - std::floor(x));
	}
};
const SineTable& Sine() { static const SineTable t; return t; }

enum class Tone { Flute, Bell, Pluck, Marimba, Square, Brass, Organ, Choir, Reed, Strings, Bass, Growl };
struct Timbre
{
	std::array<float, 8> amp, ratio;
	float attack, decay /* 0 : tenu */, release, vibrato, damp /* les aigus s'éteignent plus vite */, detune;
};
const Timbre& TimbreOf(Tone t)
{
	constexpr std::array<float, 8> whole{1, 2, 3, 4, 5, 6, 7, 8}, odd{1, 3, 5, 7, 9, 11, 13, 15};
	static const Timbre all[] = {
		{{1, .22f, .1f, .03f}, whole, .05f, 0, .12f, .005f, 0, 0},                                              // Flute
		{{1, .55f, .32f, .2f, .1f}, {1, 2.01f, 3.02f, 4.24f, 5.43f, 1, 1, 1}, .002f, 1.3f, .5f, 0, .8f, 0},      // Bell
		{{1, .6f, .42f, .26f, .17f, .1f, .06f, .04f}, whole, .002f, .55f, .15f, 0, .7f, .0008f},                 // Pluck
		{{1, .05f, .32f, .1f}, {1, 2, 3.98f, 9.2f, 1, 1, 1, 1}, .002f, .3f, .1f, 0, 1.2f, 0},                    // Marimba
		{{1, .3f, .17f, .1f, .06f, .03f}, odd, .006f, 0, .06f, .003f, 0, 0},                                     // Square
		{{1, .75f, .55f, .36f, .22f, .13f, .07f, .04f}, whole, .045f, 0, .1f, .003f, 0, .0015f},                 // Brass
		{{1, .5f, .32f, .24f, .05f, .12f, 0, .1f}, whole, .02f, 0, .12f, .0015f, 0, 0},                          // Organ
		{{1, .55f, .28f, .1f, .05f}, whole, .22f, 0, .45f, .004f, 0, .003f},                                     // Choir
		{{1, .12f, .5f, .08f, .22f, .05f, .1f}, whole, .03f, 0, .08f, .004f, 0, 0},                              // Reed
		{{1, .5f, .33f, .22f, .13f, .08f, .04f}, whole, .18f, 0, .4f, .002f, 0, .0025f},                         // Strings
		{{1, .42f, .18f, .08f}, whole, .006f, .9f, .06f, 0, .5f, 0},                                             // Bass
		{{1, .8f, .62f, .5f, .4f, .3f, .2f, .12f}, whole, .006f, .7f, .05f, 0, .3f, .004f}};                     // Growl
	return all[static_cast<size_t>(t)];
}

/** Ajoute une note ; at() reçoit l'indice et la valeur. */
template <class Add> void Note(Tone tone, float freq, float seconds, float gain, const Add& add)
{
	const Timbre& t = TimbreOf(tone);
	const SineTable& sine = Sine();
	const size_t length = static_cast<size_t>((seconds + t.release) * kRate);
	const int copies = t.detune > 0 ? 2 : 1;
	for (size_t k = 0; k < 8; ++k)
	{
		if (t.amp[k] <= 0 || freq * t.ratio[k] > kRate * .4f) continue;
		for (int c = 0; c < copies; ++c)
		{
			const float base = freq * t.ratio[k] * (1 + (c ? t.detune : -t.detune)) / kRate, speed = 1 + t.damp * (t.ratio[k] - 1);
			float phase = std::fmod(.37f * static_cast<float>(k) + .5f * static_cast<float>(c), 1.f);
			const auto envelope = [&](size_t i)
			{
				const float s = static_cast<float>(i) / kRate;
				float e = std::min(1.f, s / t.attack);
				if (t.decay > 0) e *= std::exp(-2.2f * s * speed / t.decay);
				if (s > seconds) e *= std::max(0.f, 1 - (s - seconds) / t.release);
				return e * t.amp[k] * gain / static_cast<float>(copies);
			};
			float level = envelope(0);
			for (size_t i = 0; i < length; i += kBlock)
			{
				const size_t n = std::min(kBlock, length - i);
				const float next = envelope(i + n), slope = (next - level) / static_cast<float>(n), time = static_cast<float>(i) / kRate;
				const float step = base * (1 + t.vibrato * std::min(1.f, time * 3) * sine.At(std::fmod(time * 5.3f, 1.f)));
				if (level > 1e-5f || next > 1e-5f)
					for (size_t j = 0; j < n; ++j)
					{
						add(i + j, sine.At(phase) * (level + slope * static_cast<float>(j)));
						phase += step;
						if (phase >= 1) phase -= 1;
					}
				level = next;
			}
		}
	}
}

/** Atelier des bruitages : on y superpose glissandos, souffles et notes. */
struct Take
{
	std::vector<float> d;
	Rng rng{4242};
	enum Shape { Sin, Tri, Sqr, Saw };

	float& At(size_t i) { if (i >= d.size()) d.resize(i + 1); return d[i]; }
	static float Envelope(float s, float dur, float attack, float curve) { return std::min(1.f, s / attack) * std::exp(-curve * s / dur) * std::min(1.f, (dur - s) / (dur * .1f)); }

	Take& Slide(float start, float dur, float f0, float f1, float gain, Shape shape = Sin, float attack = .003f, float curve = 4)
	{
		const size_t from = static_cast<size_t>(start * kRate), n = static_cast<size_t>(dur * kRate);
		float phase = 0;
		At(from + n);
		for (size_t i = 0; i < n; ++i)
		{
			const float s = static_cast<float>(i) / kRate;
			phase = std::fmod(phase + f0 * std::pow(f1 / f0, s / dur) / kRate, 1.f);
			const float tri = 4 * std::fabs(phase - .5f) - 1;
			const float w = shape == Sin ? Sine().At(phase) : (shape == Tri ? tri : (shape == Sqr ? Clamp(tri * 5, -1, 1) * .6f : (2 * phase - 1) * .6f));
			d[from + i] += w * gain * Envelope(s, dur, attack, curve);
		}
		return *this;
	}
	/** Bruit filtré autour d'une fréquence qui glisse. */
	Take& Hiss(float start, float dur, float f0, float f1, float gain, float width = .5f, float attack = .003f, float curve = 4)
	{
		const size_t from = static_cast<size_t>(start * kRate), n = static_cast<size_t>(dur * kRate);
		float low = 0, band = 0;
		At(from + n);
		for (size_t i = 0; i < n; ++i)
		{
			const float s = static_cast<float>(i) / kRate, f = 2 * std::sin(kPi * std::min(7500.f, f0 * std::pow(f1 / f0, s / dur)) / kRate);
			low += f * band;
			band += f * (rng.Range(-1, 1) - low - width * band);
			d[from + i] += band * width * 1.6f * gain * Envelope(s, dur, attack, curve);
		}
		return *this;
	}
	Take& Play(float start, Tone tone, float midi, float dur, float gain)
	{
		const size_t from = static_cast<size_t>(start * kRate);
		At(from + static_cast<size_t>((dur + 1) * kRate));
		Note(tone, Pitch(midi), dur, gain, [&](size_t i, float v) { d[from + i] += v; });
		return *this;
	}
	Take& Run(Tone tone, std::initializer_list<float> notes, float step, float dur, float gain) { float s = 0; for (const float n : notes) { Play(s, tone, n, dur, gain); s += step; } return *this; }
	std::vector<float> Done(float peak)
	{
		while (!d.empty() && std::fabs(d.back()) < 1e-4f) d.pop_back();
		float mean = 0, top = 1e-6f;
		for (const float v : d) mean += v;
		mean /= static_cast<float>(std::max<size_t>(1, d.size()));
		for (float& v : d) { v -= mean; top = std::max(top, std::fabs(v)); }
		const size_t edge = std::min<size_t>(d.size() / 4, 240);
		for (float& v : d) v *= peak / top;
		for (size_t i = 0; i < edge; ++i) d[d.size() - 1 - i] *= static_cast<float>(i) / static_cast<float>(edge);
		if (!d.empty()) d.front() = 0;
		return std::move(d);
	}
};
}

Sfx SoundOf(const Weapon& w)
{
	static const std::map<std::string, Sfx> byModel = {
		{"sword", Sfx::Swing}, {"scythe", Sfx::Swing}, {"whip", Sfx::Swing}, {"spear", Sfx::Swing}, {"mace", Sfx::Swing}, {"bow", Sfx::Bow}, {"crossbow", Sfx::Bow},
		{"dagger", Sfx::Throw}, {"axe", Sfx::Throw}, {"shuriken", Sfx::Throw}, {"pistol", Sfx::Gun}, {"wrench", Sfx::Gun}, {"fireorb", Sfx::Fire}, {"orb", Sfx::Fire}, {"meteor", Sfx::Fire}, {"bomb", Sfx::Throw},
		{"icestaff", Sfx::Ice}, {"snow", Sfx::Ice}, {"bolt", Sfx::Zap}, {"hammer", Sfx::Zap}, {"cloud", Sfx::Poison}, {"rock", Sfx::Rock}, {"starstaff", Sfx::Magic}, {"wand", Sfx::Magic}, {"rune", Sfx::Magic}, {"spirit", Sfx::Magic},
		{"skullstaff", Sfx::Dark}, {"hole", Sfx::Dark}, {"fan", Sfx::Wind}, {"trap", Sfx::Trap}};
	const auto it = byModel.find(w.model);
	return it != byModel.end() ? it->second : (w.type == "sort" ? Sfx::Magic : Sfx::Swing);
}

std::vector<float> Synthesize(Sfx sound)
{
	Take t;
	switch (sound)
	{
	case Sfx::Move: return t.Slide(0, .045f, 900, 1050, 1, Take::Tri).Done(.22f);
	case Sfx::Click: return t.Slide(0, .07f, 620, 940, 1, Take::Tri).Play(.02f, Tone::Marimba, 84, .08f, .8f).Done(.42f);
	case Sfx::Back: return t.Slide(0, .1f, 760, 420, 1, Take::Tri).Done(.36f);
	case Sfx::Denied: return t.Slide(0, .1f, 210, 190, 1, Take::Sqr, .004f, 1).Slide(.12f, .16f, 160, 140, 1, Take::Sqr, .004f, 2).Done(.36f);
	case Sfx::Buy: return t.Run(Tone::Bell, {83, 88}, .08f, .25f, 1).Hiss(0, .06f, 5000, 6500, .5f).Done(.5f);
	case Sfx::Learn: return t.Run(Tone::Bell, {72, 76, 79, 84}, .06f, .25f, 1).Done(.5f);
	case Sfx::Place: return t.Slide(0, .12f, 240, 90, 1).Hiss(0, .07f, 1400, 600, .5f).Done(.5f);
	case Sfx::Erase: return t.Hiss(0, .14f, 900, 3200, 1, .4f, .02f, 2).Done(.4f);

	case Sfx::Swing: return t.Hiss(0, .2f, 700, 3400, 1, .35f, .05f, 2.5f).Hiss(.05f, .1f, 5000, 6500, .35f, .2f).Done(.45f);
	case Sfx::Bow: return t.Slide(0, .13f, 340, 170, 1, Take::Tri).Hiss(.01f, .16f, 2600, 5200, .6f, .3f, .01f, 3).Done(.45f);
	case Sfx::Throw: return t.Hiss(0, .13f, 1800, 4800, 1, .3f, .02f, 3).Slide(0, .1f, 1300, 1900, .25f).Done(.38f);
	case Sfx::Gun: return t.Hiss(0, .22f, 2600, 300, 1, 1.2f, .001f, 7).Slide(0, .16f, 260, 55, 1, Take::Sin, .001f, 5).Done(.55f);
	case Sfx::Fire: return t.Hiss(0, .38f, 420, 1500, 1, .7f, .04f, 3).Hiss(.04f, .3f, 2400, 900, .4f, .6f, .03f).Slide(0, .3f, 130, 70, .6f).Done(.5f);
	case Sfx::Ice: return t.Run(Tone::Bell, {91, 95, 98, 103}, .028f, .16f, .7f).Hiss(0, .3f, 6200, 3600, .5f, .3f, .02f, 3).Done(.42f);
	case Sfx::Zap: { for (int i = 0; i < 7; ++i) t.Slide(.028f * static_cast<float>(i), .05f, t.rng.Range(900, 2600), t.rng.Range(120, 500), .7f, Take::Saw, .001f, 2); return t.Hiss(0, .24f, 5200, 2200, .6f, .8f).Done(.48f); }
	case Sfx::Poison: { for (int i = 0; i < 6; ++i) { const float f = t.rng.Range(180, 420); t.Slide(.05f * static_cast<float>(i) + t.rng.Range(0, .02f), .09f, f, f * 2.1f, .8f, Take::Sin, .01f, 2); } return t.Hiss(0, .4f, 900, 500, .3f, .6f, .06f, 3).Done(.45f); }
	case Sfx::Rock: return t.Hiss(0, .2f, 500, 180, 1, .8f, .002f, 5).Slide(0, .2f, 120, 48, 1, Take::Sin, .002f, 4).Done(.6f);
	case Sfx::Magic: return t.Slide(0, .3f, 520, 1560, .7f, Take::Sin, .02f, 2.5f).Slide(.02f, .28f, 784, 2340, .35f, Take::Sin, .02f, 3).Run(Tone::Bell, {88, 93}, .07f, .16f, .3f).Done(.42f);
	case Sfx::Dark: return t.Slide(0, .5f, 210, 62, 1, Take::Tri, .04f, 2).Slide(0, .5f, 217, 65, .8f, Take::Tri, .04f, 2).Hiss(0, .42f, 300, 900, .4f, .5f, .1f, 2).Done(.5f);
	case Sfx::Wind: return t.Hiss(0, .4f, 500, 1900, 1, .25f, .12f, 2).Hiss(.05f, .3f, 1500, 700, .6f, .25f, .1f, 2).Done(.42f);
	case Sfx::Trap: return t.Hiss(0, .03f, 3800, 3000, 1, .5f, .001f).Hiss(.06f, .05f, 2400, 1700, 1, .4f, .001f).Slide(.06f, .08f, 520, 380, .6f, Take::Sqr, .001f).Done(.42f);

	case Sfx::Hit: return t.Hiss(0, .06f, 1500, 500, 1, .8f, .001f, 5).Slide(0, .06f, 240, 110, 1, Take::Tri, .001f).Done(.5f);
	case Sfx::Crit: return t.Hiss(0, .1f, 3000, 600, 1, .8f, .001f, 5).Slide(0, .12f, 420, 90, 1, Take::Tri, .001f).Play(0, Tone::Bell, 90, .08f, .35f).Done(.6f);
	case Sfx::Kill: return t.Slide(0, .16f, 520, 95, 1, Take::Tri, .002f, 3).Hiss(.02f, .16f, 1300, 350, .7f, .7f, .004f, 4).Done(.5f);
	case Sfx::BossKill: return t.Slide(0, 1.1f, 190, 28, 1.2f, Take::Tri, .003f, 3).Hiss(0, 1.4f, 1600, 90, 1, .9f, .003f, 4).Hiss(.22f, .9f, 700, 90, .8f, .8f, .01f, 4).Run(Tone::Brass, {60, 67, 72, 76}, .13f, .34f, .3f).Done(.85f);
	case Sfx::Blast: return t.Hiss(0, .5f, 1100, 90, 1, 1, .002f, 5).Slide(0, .42f, 150, 34, 1.1f, Take::Sin, .002f, 4).Done(.65f);
	case Sfx::EnemyShot: return t.Slide(0, .16f, 760, 260, 1, Take::Sqr, .004f, 3).Done(.3f);
	case Sfx::Dash: return t.Hiss(0, .26f, 700, 4600, 1, .35f, .03f, 3).Slide(0, .2f, 220, 640, .35f, Take::Tri, .02f, 3).Done(.5f);
	case Sfx::Hurt: return t.Slide(0, .2f, 330, 120, 1, Take::Sqr, .002f, 3).Hiss(0, .12f, 1100, 400, .8f, .8f, .001f).Done(.6f);
	case Sfx::Revive: return t.Run(Tone::Choir, {60, 64, 67, 72, 76}, .09f, .7f, .7f).Run(Tone::Bell, {84, 88, 91, 96}, .11f, .4f, .5f).Done(.65f);

	case Sfx::Coin: return t.Run(Tone::Square, {83, 88}, .055f, .06f, 1).Done(.3f);
	case Sfx::Loot: return t.Run(Tone::Marimba, {76, 81}, .05f, .1f, 1).Done(.36f);
	case Sfx::Rare: return t.Run(Tone::Bell, {79, 83, 86, 91, 95}, .065f, .35f, .8f).Hiss(0, .5f, 5200, 7000, .15f, .3f, .1f, 2).Done(.6f);
	case Sfx::LevelUp: return t.Run(Tone::Brass, {67, 72, 76, 79}, .085f, .14f, .8f).Run(Tone::Bell, {79, 84, 88, 91}, .085f, .3f, .5f).Done(.62f);
	case Sfx::Evolve: return t.Run(Tone::Brass, {60, 64, 67, 72}, .13f, .2f, .8f).Play(.52f, Tone::Brass, 72, .8f, .7f).Play(.52f, Tone::Brass, 76, .8f, .6f).Play(.52f, Tone::Brass, 79, .8f, .6f).Play(.52f, Tone::Bell, 96, .8f, .5f).Slide(.5f, .5f, 98, 65, .8f).Done(.75f);
	case Sfx::WeaponUp: return t.Run(Tone::Square, {72, 79, 84}, .06f, .08f, 1).Done(.34f);
	case Sfx::Blocked: return t.Run(Tone::Reed, {67, 66, 61}, .12f, .12f, 1).Done(.42f);
	case Sfx::Unlock: return t.Run(Tone::Bell, {72, 76, 79, 84, 88, 91}, .08f, .5f, .7f).Play(.45f, Tone::Strings, 72, .5f, .35f).Play(.45f, Tone::Strings, 79, .5f, .3f).Done(.62f);
	case Sfx::BossSpawn: return t.Play(0, Tone::Growl, 36, .5f, 1).Play(.55f, Tone::Growl, 37, 1, 1).Play(0, Tone::Brass, 48, .4f, .7f).Play(.55f, Tone::Brass, 49, .9f, .7f).Play(.55f, Tone::Brass, 55, .9f, .5f).Slide(0, .4f, 95, 38, 1).Slide(.55f, .6f, 95, 32, 1).Done(.82f);
	case Sfx::WaveStart: return t.Slide(0, .22f, 130, 52, 1).Slide(.2f, .32f, 130, 46, 1).Play(.2f, Tone::Brass, 62, .28f, .5f).Play(.2f, Tone::Brass, 69, .28f, .4f).Done(.58f);
	case Sfx::WaveClear: return t.Run(Tone::Brass, {67, 71, 74}, .11f, .1f, .7f).Play(.33f, Tone::Brass, 79, .5f, .7f).Play(.33f, Tone::Brass, 74, .5f, .5f).Play(.33f, Tone::Bell, 91, .5f, .4f).Done(.62f);
	case Sfx::Defeat: return t.Run(Tone::Strings, {67, 63, 60, 55}, .32f, .34f, .9f).Play(1.28f, Tone::Strings, 48, 1.1f, 1).Play(1.28f, Tone::Choir, 63, 1.1f, .5f).Slide(1.28f, .9f, 90, 34, 1).Done(.7f);
	case Sfx::Count: break;
	}
	return {};
}

namespace
{
constexpr std::array<int, 7> kMajor{0, 2, 4, 5, 7, 9, 11}, kMinor{0, 2, 3, 5, 7, 8, 10}, kHarmonic{0, 2, 3, 5, 7, 8, 11}, kDorian{0, 2, 3, 5, 7, 9, 10}, kHijaz{0, 1, 4, 5, 7, 8, 10}, kLydian{0, 2, 4, 6, 7, 9, 11};

/**
 * Une partition : deux parties de huit mesures, jouées A A B A. Mélodie en croches, un caractère par croche : degré de la
 * gamme (0 = tonique, a = 10, b = 11, c = 12, y = -1), « - » tient la note, « . » se tait. Accords : degré de la fondamentale.
 */
struct Song
{
	const char* key;
	float bpm, root;
	const std::array<int, 7>& scale;
	Tone lead, arp, pad, bass;
	/** Batterie par double croche : grosse caisse, caisse claire, charleston. */
	const char* kick; const char* snare; const char* hat;
	const char* chordsA; const char* melodyA; const char* chordsB; const char* melodyB;
};
const Song kSongs[] = {
	{"menu", 108, 62, kMajor, Tone::Brass, Tone::Pluck, Tone::Strings, Tone::Bass, "x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.",
		"04530434", "4--45-4- 1--12-4- 5--54-2- 3---2-1- 4--45-7- 8-7-4-1- 3-4-5-3- 4-------", "53045344", "7---5-7- 7-8-7-5- 4---2-4- 4---1--- 7---5-7- 7-8-7-5- 8-7-6-8- 4-------"},
	{"creative", 96, 60, kMajor, Tone::Marimba, Tone::Pluck, Tone::Choir, Tone::Bass, "x.........x.....", "", "..x...x...x...x.",
		"34253400", "5-7-5-3- 4-6-8-6- 9---6-4- 7---5--- 5-7-9-7- 8-6-4-6- 7---4-2- 4-------", "14051400", "5--53-5- 6--64-6- 7--74-2- 5---7--- 8--85-3- 6--68-6- 7------- 7-------"},
	{"foret", 122, 67, kMajor, Tone::Flute, Tone::Pluck, Tone::Strings, Tone::Bass, "x.....x.x.......", "....x.......x..x", "x.xxx.x.x.xxx.x.",
		"05340534", "2-4-7-4- 5-4-2-0- 3-5-7-5- 4---1--- 2-4-7-8- 9-7-5-4- 3-5-4-3- 1---4---", "30345144", "5--57-5- 4--42-4- 5--57-8- 8---6-4- 9--97-5- 8--85-3- 4-6-8-6- 8-------"},
	{"desert", 104, 62, kHijaz, Tone::Reed, Tone::Pluck, Tone::Strings, Tone::Bass, "x..x....x.......", "......x.....x.x.", "x.x.x.xxx.x.x.x.",
		"00100610", "0-1-2-1- 0-----y- 1-3-5-4- 2-1-0--- 4-5-4-2- 3-2-1-y- 1-2-3-1- 0-------", "30103060", "7--75-3- 4-2-4--- 5-4-3-1- 2---0--- 7--78-7- 4-5-4-2- 3-1-y-1- 0-------"},
	{"toundra", 92, 69, kMinor, Tone::Bell, Tone::Marimba, Tone::Choir, Tone::Bass, "x.........x.....", "........x.......", "..x...x...x...x.",
		"05260534", "4---7--- 7---5-4- 6---4--- 8---6--- 7---4-2- 5---4-2- 3---5--- 4-------", "56005644", "7---9--- 8---6--- 7-4-2--- 4------- 9---7-5- 8---9-8- 8---6--- 4-------"},
	{"marais", 96, 64, kDorian, Tone::Reed, Tone::Marimba, Tone::Organ, Tone::Bass, "x.....x...x.....", "....x.......x...", "x..xx..xx..xx..x",
		"00300634", "0--0--2- 4--3--2- 3--5--3- 2--1--0- 0--0--4- 6--4--3- 5--3--5- 4-------", "30306344", "7--7--5- 4--2--4- 5--3--5- 4------- 6--8--6- 5--7--5- 4--6--8- 4-------"},
	{"volcan", 146, 60, kHarmonic, Tone::Brass, Tone::Square, Tone::Strings, Tone::Growl, "x...x...x...x.x.", "....x.......x..x", "x.x.x.x.x.x.x.x.",
		"00540354", "0-0-2-4- 7---4--- 5-5-7-5- 4---6--- 7-7-8-9- a-9-7-5- 5-7-9-7- 8---6---", "30345544", "a---9-7- 7---4-2- 3-5-7-9- 8---6-4- 9---7-5- 5-7-9-a- b-a-8-6- 8-------"},
	{"necropole", 100, 62, kHarmonic, Tone::Organ, Tone::Bell, Tone::Choir, Tone::Bass, "x...........", "....x...x...", "x...x...x...",
		"03405340", "7---4- 7-9-7- 8---6- 7----- 9---7- a---9- 8-6-4- 0-----", "30403044", "a-a-9- 9---7- 8-8-6- 7---4- a-b-a- 9---7- 6---8- 4-----"},
	{"abysses", 80, 65, kLydian, Tone::Choir, Tone::Bell, Tone::Strings, Tone::Bass, "x...............", "", "....x.......x...",
		"01015104", "4---7--- 8---5--- 4---2--- 3---5--- 9---7--- 8---a--- 9---7--- 8-------", "54015411", "7---9--- 8---6--- 7---4--- 5---3--- 9-7-5--- 8-6-4--- 5---8--- a-------"},
	{"cite", 128, 64, kMinor, Tone::Square, Tone::Marimba, Tone::Organ, Tone::Growl, "x...x...x...x...", "....x.......x...", "x.xxx.xxx.xxx.xx",
		"00560034", "0-4-0-4- 7-4-2-4- 5-7-5-7- 8-6-4-6- 0-4-0-4- 7-9-7-4- 5-3-5-7- 8-6-4---", "56025644", "9--97-5- 8--86-4- 7--74-2- 4--46-8- 9--9a-9- 8--89-8- 8-6-8-9- b-------"},
	{"cavernes", 100, 59, kDorian, Tone::Pluck, Tone::Bell, Tone::Choir, Tone::Bass, "x.......x..x....", "....x.......x...", "x...x...x...x...",
		"03060360", "4-7-9-7- 5-7-a-7- 4-7-9-b- a-8-6--- 4-7-9-7- 5-7-a-9- 8-6-3-6- 7-------", "26302644", "9---6-9- 8---6-3- 7---5-3- 4---2--- 9---b-9- a---8-6- 8---6-4- 8-------"},
	{"astral", 118, 66, kMinor, Tone::Square, Tone::Bell, Tone::Strings, Tone::Bass, "x...x...x...x...", "....x.......x...", "..x...x...x...x.",
		"56005624", "7---5-7- 8---6-8- 9---7-4- 7------- 9---7-9- a---8-6- 9---6-4- 8---6---", "34563466", "7-5-3-5- 8-6-4-6- 9-7-5-7- a-8-6-8- a---9-7- 8---9-b- a---8--- 6-------"},
	{"boss", 160, 64, kHarmonic, Tone::Brass, Tone::Square, Tone::Choir, Tone::Growl, "x..x..x.x..x..x.", "....x.......x.xx", "x.x.x.x.x.x.x.x.",
		"00100514", "0-0-0-2- 4-4-4-2- 3-3-3-5- 4---2-0- 7-7-7-9- 9-7-5-7- 8-5-3-5- 6---8---", "53045344", "9--97-5- a--a9-7- 9--97-4- 8--86-4- 9--9b-9- a--ac-a- b-a-8-6- 8---4---"}};

struct Bus
{
	std::vector<float> l, r, wet;
	std::map<std::array<float, 3>, std::vector<float>> played; // une même note revient souvent : elle n'est calculée qu'une fois
	explicit Bus(size_t n) : l(n), r(n), wet(n) {}
	/** Tout boucle : la fin d'une note jouée à la dernière mesure résonne sur la première. */
	void Add(size_t at, float v, float pan, float send) { at %= l.size(); l[at] += v * (1 - pan); r[at] += v * (1 + pan); wet[at] += v * send; }
	void Play(size_t at, Tone tone, float midi, float seconds, float gain, float pan, float send) 
	{
		std::vector<float>& s = played[{static_cast<float>(tone), midi, seconds}];
		if (s.empty())
		{
			s.resize(static_cast<size_t>((seconds + TimbreOf(tone).release) * kRate) + kBlock);
			Note(tone, Pitch(midi), seconds, 1, [&s](size_t i, float v) { s[i] += v; });
		}
		Sample(at, s, gain, pan, send);
	}
	void Sample(size_t at, const std::vector<float>& s, float gain, float pan, float send) { for (size_t i = 0; i < s.size(); ++i) Add(at + i, s[i] * gain, pan, send); }
};
int Degree(char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'c' ? c - 'a' + 10 : (c == 'y' ? -1 : 99)); }

/** Réverbération de Schroeder, passée deux fois pour que sa queue boucle aussi. */
void Reverb(Bus& b)
{
	constexpr size_t comb[4] = {1687, 1601, 2053, 2251};
	for (size_t side = 0; side < 2; ++side)
	{
		std::vector<float>& out = side ? b.r : b.l;
		std::array<std::vector<float>, 6> line;
		std::array<size_t, 6> at{};
		std::array<float, 4> dull{};
		for (size_t k = 0; k < 4; ++k) line[k].assign(comb[k] + side * 37, 0);
		line[4].assign(347 + side * 11, 0);
		line[5].assign(113 + side * 7, 0);
		for (int pass = 0; pass < 2; ++pass)
			for (size_t i = 0; i < out.size(); ++i)
			{
				float sum = 0;
				for (size_t k = 0; k < 4; ++k)
				{
					float& cell = line[k][at[k]];
					sum += cell;
					dull[k] += .45f * (cell - dull[k]);
					cell = b.wet[i] + dull[k] * .8f;
					if (++at[k] == line[k].size()) at[k] = 0;
				}
				for (size_t k = 4; k < 6; ++k)
				{
					float& cell = line[k][at[k]];
					const float delayed = cell;
					cell = sum + delayed * .6f;
					sum = delayed - cell * .6f;
					if (++at[k] == line[k].size()) at[k] = 0;
				}
				if (pass) out[i] += sum * .25f;
			}
	}
}
}

std::vector<std::string> TrackKeys()
{
	std::vector<std::string> keys;
	for (const Song& s : kSongs) keys.push_back(s.key);
	return keys;
}
std::string TrackOf(const World& w, const Content& content)
{
	const auto known = [](const std::string& key) { for (const Song& s : kSongs) if (key == s.key) return true; return false; };
	if (known(w.id)) return w.id;
	for (const World& theme : content.worlds) if (theme.ground == w.ground && known(theme.id)) return theme.id;
	return "foret";
}

std::shared_ptr<const Track> Compose(const std::string& key)
{
	const Song* found = &kSongs[0];
	for (const Song& s : kSongs) if (key == s.key) found = &s;
	const Song& s = *found;
	const size_t steps = std::string(s.kick).size(), perBar = steps / 2; // doubles croches et croches par mesure
	const size_t step = static_cast<size_t>(kRate * 15 / s.bpm), bar = step * steps;
	Bus bus(bar * 32);
	const auto midi = [&s](int degree) { const int octave = degree >= 0 ? degree / 7 : -((6 - degree) / 7); return s.root + static_cast<float>(12 * octave + s.scale[static_cast<size_t>(degree - 7 * octave)]); };
	const float eighth = 2 * static_cast<float>(step) / kRate, barTime = static_cast<float>(bar) / kRate;

	Take k, n, h, c;
	const auto kick = k.Slide(0, .28f, 150, 44, 1, Take::Sin, .002f, 4).Hiss(0, .02f, 2500, 1500, .3f).Done(1);
	const auto snare = n.Hiss(0, .2f, 2600, 1700, 1, 1.1f, .001f, 5).Slide(0, .12f, 230, 160, .7f, Take::Tri, .001f).Done(1);
	const auto hat = h.Hiss(0, .06f, 7400, 7400, 1, .6f, .001f, 5).Done(1);
	const auto crash = c.Hiss(0, 1.5f, 6400, 4800, 1, 1.2f, .002f, 4).Done(1);

	for (size_t b = 0; b < 32; ++b)
	{
		const size_t part = b / 8, in = b % 8, start = b * bar;
		const bool second = part == 2;
		const int chord = (second ? s.chordsB : s.chordsA)[in] - '0';
		// Nappe : l'accord, resserré autour de la tonique
		for (int i = 0; i < 3; ++i)
		{
			int d = chord + 2 * i;
			while (d > 6) d -= 7;
			bus.Play(start, s.pad, midi(d) - (s.root > 63 ? 12.f : 0.f), barTime * .96f, .085f, .35f * static_cast<float>(i - 1), .35f);
		}
		// Basse : fondamentale et quinte, plus nerveuse avec un timbre saturé
		const float low = midi(chord > 4 ? chord - 7 : chord) - 24;
		const bool busy = s.bass == Tone::Growl;
		for (size_t e = 0; e < perBar; e += busy ? 1 : 2)
		{
			const bool fifth = e == perBar - 2 && in % 2 == 1;
			bus.Play(start + e * 2 * step, s.bass, low + (fifth ? 7.f : 0.f), eighth * (busy ? .7f : 1.6f), busy ? .15f : .3f, 0, .02f);
		}
		// Arpège, discret au premier passage
		for (size_t e = 0; e < perBar; ++e)
		{
			if (part == 0 && e % 2) continue;
			constexpr int shape[8] = {0, 2, 4, 7, 4, 2, 4, 2};
			bus.Play(start + e * 2 * step, s.arp, midi(chord + shape[e]), eighth * .8f, part == 0 ? .05f : .062f, e % 2 ? .45f : -.45f, .3f);
		}
		// Mélodie
		const std::string line = (second ? s.melodyB : s.melodyA);
		for (size_t e = 0; e < perBar; ++e)
		{
			const int d = Degree(line[in * (perBar + 1) + e]);
			if (d == 99) continue;
			size_t held = 1;
			while (e + held < perBar && line[in * (perBar + 1) + e + held] == '-') ++held;
			const float seconds = eighth * static_cast<float>(held) * .94f, accent = e == 0 ? 1.f : .86f;
			bus.Play(start + e * 2 * step, s.lead, midi(d), seconds, .15f * accent, -.08f, .3f);
			if (part == 3) bus.Play(start + e * 2 * step, s.pad, midi(d) - 12, seconds, .05f, .3f, .3f); // doublée pour le final
		}
		// Batterie : elle entre à la cinquième mesure du morceau
		if (b < 4) continue;
		const bool fill = in == 7;
		for (size_t q = 0; q < steps; ++q)
		{
			const size_t at = start + q * step;
			const auto on = [q](const char* p) { const std::string row = p; return q < row.size() && row[q] == 'x'; };
			if (on(s.kick)) bus.Sample(at, kick, .34f, 0, .01f);
			if (on(s.snare) || (fill && *s.snare && q >= steps - 3)) bus.Sample(at, snare, q >= steps - 3 && fill ? .13f : .17f, .05f, .08f);
			if (on(s.hat)) bus.Sample(at, hat, q % 4 ? .035f : .055f, -.3f, .02f);
		}
		if (in == 0 && *s.snare) bus.Sample(start, crash, .06f, .3f, .1f);
	}
	Reverb(bus);

	// Même volume ressenti pour tous les morceaux, crêtes arrondies.
	double power = 0;
	for (size_t i = 0; i < bus.l.size(); ++i) power += static_cast<double>(bus.l[i] * bus.l[i] + bus.r[i] * bus.r[i]);
	const float gain = .13f / std::max(1e-6f, static_cast<float>(std::sqrt(power / static_cast<double>(2 * bus.l.size()))));
	auto track = std::make_shared<Track>();
	track->key = key;
	track->samples.resize(bus.l.size() * 2);
	for (size_t i = 0; i < bus.l.size(); ++i)
	{
		track->samples[2 * i] = static_cast<int16_t>(std::tanh(bus.l[i] * gain) * 32000);
		track->samples[2 * i + 1] = static_cast<int16_t>(std::tanh(bus.r[i] * gain) * 32000);
	}
	return track;
}

std::shared_ptr<const SoundBank> MakeSoundBank()
{
	auto bank = std::make_shared<SoundBank>();
	for (size_t i = 0; i < bank->size(); ++i) (*bank)[i] = Synthesize(static_cast<Sfx>(i));
	return bank;
}

void Mixer::SetBank(std::shared_ptr<const SoundBank> b) { const std::lock_guard<std::mutex> lock(guard); voices.clear(); bank = std::move(b); }
void Mixer::SetTrack(std::shared_ptr<const Track> t)
{
	const std::lock_guard<std::mutex> lock(guard);
	old = std::move(track);
	oldAt = trackAt;
	track = std::move(t);
	trackAt = 0;
	fade = old ? 0.f : 1.f;
}
void Mixer::SetVolumes(float m, float s, float level)
{
	const std::lock_guard<std::mutex> lock(guard);
	m = Clamp(m, 0, 1); s = Clamp(s, 0, 1);
	// Au carré : l'oreille perçoit alors un réglage régulier.
	musicGoal = m * m * level;
	soundGoal = s * s;
}
void Mixer::Play(const SoundCue& cue)
{
	const std::lock_guard<std::mutex> lock(guard);
	const size_t i = static_cast<size_t>(cue.sound);
	if (!bank || i >= bank->size() || (*bank)[i].empty()) return;
	// Une rafale ne devient pas un vacarme : plus un son est long, plus on l'espace.
	if (now - last[i] < std::clamp(.35 * static_cast<double>((*bank)[i].size()) / kSampleRate, .045, .3)) return;
	size_t same = 0;
	for (const Voice& v : voices) same += v.sound == cue.sound;
	if (same >= 4 || voices.size() >= 24) return;
	last[i] = now;
	const bool jingle = cue.sound >= Sfx::Rare || cue.sound == Sfx::BossKill || cue.sound == Sfx::Revive || cue.sound < Sfx::Swing;
	voices.push_back({cue.sound, 0, jingle ? 1.0 : static_cast<double>(rng.Range(.92f, 1.09f)), cue.volume});
}
void Mixer::Mix(int16_t* out, size_t frames)
{
	const std::lock_guard<std::mutex> lock(guard);
	bool loud = false;
	for (const Voice& v : voices) loud |= v.sound == Sfx::BossSpawn || v.sound == Sfx::Evolve || v.sound == Sfx::Defeat || v.sound == Sfx::BossKill || v.sound == Sfx::Revive;
	for (size_t i = 0; i < frames; ++i)
	{
		music += (musicGoal - music) * .0004f;
		duck += ((loud ? .4f : 1.f) - duck) * .0002f;
		fade = std::min(1.f, fade + 1.f / (1.2f * kRate));
		float l = 0, r = 0;
		const auto read = [&](const std::shared_ptr<const Track>& t, size_t& at, float gain)
		{
			if (!t || t->samples.size() < 2) return;
			l += static_cast<float>(t->samples[at]) / 32768 * gain;
			r += static_cast<float>(t->samples[at + 1]) / 32768 * gain;
			at = at + 3 < t->samples.size() ? at + 2 : 0;
		};
		read(track, trackAt, std::sqrt(fade) * music * duck);
		if (fade < 1) read(old, oldAt, std::sqrt(1 - fade) * music * duck);
		for (Voice& v : voices)
		{
			const std::vector<float>& s = (*bank)[static_cast<size_t>(v.sound)];
			const size_t at = static_cast<size_t>(v.at);
			if (at + 1 >= s.size()) continue;
			const float t = static_cast<float>(v.at - static_cast<double>(at)), value = (s[at] + (s[at + 1] - s[at]) * t) * v.gain * soundGoal;
			l += value; r += value;
			v.at += v.step;
		}
		// Limiteur doux : rien ne sature même quand tout sonne à la fois.
		const auto soft = [](float x) { const float a = std::fabs(x); return a < .7f ? x : std::copysign(.7f + .3f * std::tanh((a - .7f) / .3f), x); };
		out[2 * i] = static_cast<int16_t>(soft(l) * 32000);
		out[2 * i + 1] = static_cast<int16_t>(soft(r) * 32000);
	}
	if (fade >= 1) old.reset();
	if (bank) voices.erase(std::remove_if(voices.begin(), voices.end(), [this](const Voice& v) { return static_cast<size_t>(v.at) + 1 >= (*bank)[static_cast<size_t>(v.sound)].size(); }), voices.end());
	now += static_cast<double>(frames) / kSampleRate;
}
}
