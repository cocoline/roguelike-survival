#pragma once
#include <string>
#include <utility>
#include <vector>

namespace rs
{
/** JSON minimal (UTF-8), sans exception : toute lecture d'un champ absent renvoie une valeur par défaut. */
class JsonValue
{
public:
	enum class Kind { Null, Bool, Number, String, Array, Object };

	JsonValue() = default;
	JsonValue(bool v) : kind(Kind::Bool), number(v ? 1 : 0) {}
	JsonValue(double v) : kind(Kind::Number), number(v) {}
	JsonValue(float v) : JsonValue(static_cast<double>(v)) {}
	JsonValue(int v) : JsonValue(static_cast<double>(v)) {}
	JsonValue(const std::string& v) : kind(Kind::String), text(v) {}
	JsonValue(const char* v) : kind(Kind::String), text(v) {}
	static JsonValue MakeArray() { JsonValue v; v.kind = Kind::Array; return v; }
	static JsonValue MakeObject() { JsonValue v; v.kind = Kind::Object; return v; }

	static bool Parse(const std::string& source, JsonValue& out, std::string& error);
	std::string Dump() const;

	bool IsNull() const { return kind == Kind::Null; }
	bool IsArray() const { return kind == Kind::Array; }
	bool IsObject() const { return kind == Kind::Object; }
	bool Has(const char* key) const { return !(*this)[key].IsNull(); }
	const JsonValue& operator[](const char* key) const;
	const std::vector<JsonValue>& Items() const { return items; }
	const std::vector<std::pair<std::string, JsonValue>>& Fields() const { return fields; }

	double Num(double fallback = 0) const { return kind == Kind::Number ? number : fallback; }
	float F(float fallback = 0) const { return static_cast<float>(Num(fallback)); }
	/** Borné : une sauvegarde abîmée ne doit pas provoquer de dépassement. */
	int I(int fallback = 0) const;
	bool B(bool fallback = false) const { return kind == Kind::Bool ? number != 0 : fallback; }
	const std::string& S() const { return text; }

	void Push(JsonValue v) { items.push_back(std::move(v)); }
	void Set(const std::string& key, JsonValue v) { fields.emplace_back(key, std::move(v)); }

private:
	Kind kind = Kind::Null;
	double number = 0;
	std::string text;
	std::vector<JsonValue> items;
	std::vector<std::pair<std::string, JsonValue>> fields;
	void Write(std::string& out) const;
	friend class JsonParser;
};
}
