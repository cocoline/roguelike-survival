// Règles du jeu en C++ standard : aucune dépendance à Unreal, testables hors moteur (voir Tests/).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Les textes accentués restent en UTF-8 dans l'exécutable, quelle que soit la langue de Windows.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma execution_character_set("utf-8")
#endif

namespace rs
{
constexpr float kPi = 3.14159265f;

struct Vec2
{
	float x = 0, y = 0;
	Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
	Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
	Vec2 operator*(float s) const { return {x * s, y * s}; }
	Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
	float Dot(Vec2 o) const { return x * o.x + y * o.y; }
	float Len() const { return std::sqrt(x * x + y * y); }
	Vec2 Norm() const { const float l = Len(); return l > 1e-4f ? Vec2{x / l, y / l} : Vec2{}; }
	float Angle() const { return std::atan2(y, x); }
	static Vec2 FromAngle(float a) { return {std::cos(a), std::sin(a)}; }
};

struct Vec3
{
	float x = 0, y = 0, z = 0;
	Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
	float Dot(Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
	Vec3 Cross(Vec3 o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
	Vec3 Norm() const { const float l = std::sqrt(Dot(*this)); return l > 1e-6f ? *this * (1.f / l) : Vec3{0, 0, 1}; }
};

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/** Ramène un angle dans [-pi, pi]. */
inline float WrapAngle(float a) { return std::atan2(std::sin(a), std::cos(a)); }

/** Générateur déterministe : même graine, même partie sur toutes les plateformes. */
class Rng
{
public:
	explicit Rng(uint64_t seed = 1) : state(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
	uint32_t Next()
	{
		state += 0x9E3779B97F4A7C15ull;
		uint64_t z = state;
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
		return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
	}
	float Unit() { return static_cast<float>(Next() >> 8) / 16777216.f; }
	float Range(float a, float b) { return a + (b - a) * Unit(); }
	int Int(int n) { return n > 0 ? static_cast<int>(Next() % static_cast<uint32_t>(n)) : 0; }

private:
	uint64_t state;
};
}
