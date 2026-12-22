#pragma once
#include "RsContent.h"
#include <memory>
#include <mutex>

/**
 * Sons et musiques entièrement synthétisés : aucun fichier audio. Le mélangeur produit un seul flux stéréo que le moteur
 * se contente de lire, ce qui permet de tout vérifier hors d'Unreal.
 */
namespace rs
{
constexpr int kSampleRate = 48000;

enum class Sfx
{
	Move, Click, Back, Denied, Buy, Learn, Place, Erase,
	Swing, Bow, Throw, Gun, Fire, Ice, Zap, Poison, Rock, Magic, Dark, Wind, Trap,
	Hit, Crit, Kill, BossKill, Blast, EnemyShot, Dash, Hurt, Revive,
	Coin, Loot, Rare, LevelUp, Evolve, WeaponUp, Blocked, Unlock, BossSpawn, WaveStart, WaveClear, Defeat, Count
};
struct SoundCue { Sfx sound; float volume = 1; };

/** Son d'une arme quand elle attaque. */
Sfx SoundOf(const Weapon& w);
/** Mono, entre -1 et 1. */
std::vector<float> Synthesize(Sfx sound);

struct Track { std::string key; std::vector<int16_t> samples; /* stéréo entrelacé, en boucle */ };
/** Morceaux : menu, creative, boss et un par monde. */
std::vector<std::string> TrackKeys();
/** Morceau d'un monde ; un monde créatif reprend celui de l'ambiance choisie. */
std::string TrackOf(const World& w, const Content& content);
/** Calcul long (quelques secondes) : à lancer en tâche de fond. Clé inconnue : morceau du menu. */
std::shared_ptr<const Track> Compose(const std::string& key);

using SoundBank = std::array<std::vector<float>, static_cast<size_t>(Sfx::Count)>;
std::shared_ptr<const SoundBank> MakeSoundBank();

/** Appelable depuis deux fils : le jeu déclenche, le moteur audio lit. */
class Mixer
{
public:
	void SetBank(std::shared_ptr<const SoundBank> b);
	/** Fondu enchaîné vers un autre morceau. */
	void SetTrack(std::shared_ptr<const Track> t);
	/** Volumes entre 0 et 1 ; level atténue la musique (pause). */
	void SetVolumes(float music, float sounds, float level);
	void Play(const SoundCue& cue);
	/** Écrit frames × 2 échantillons. */
	void Mix(int16_t* out, size_t frames);
	size_t Voices() const { return voices.size(); }

private:
	struct Voice { Sfx sound; double at = 0, step = 1; float gain = 1; };
	std::mutex guard;
	std::shared_ptr<const SoundBank> bank;
	std::shared_ptr<const Track> track, old;
	size_t trackAt = 0, oldAt = 0;
	float fade = 1, musicGoal = .5f, soundGoal = .6f, music = 0, duck = 1;
	std::vector<Voice> voices;
	std::array<double, static_cast<size_t>(Sfx::Count)> last{};
	double now = 1;
	Rng rng{77};
};
}
