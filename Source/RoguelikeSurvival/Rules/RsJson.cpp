#include "RsJson.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace rs
{
class JsonParser
{
public:
	JsonParser(const std::string& source, std::string& errorOut) : src(source), error(errorOut) {}

	bool Run(JsonValue& out)
	{
		if (src.compare(0, 3, "\xEF\xBB\xBF") == 0) pos = 3;
		if (!Value(out, 0)) return false;
		Skip();
		return pos == src.size() || Fail("contenu en trop");
	}

private:
	const std::string& src;
	std::string& error;
	size_t pos = 0;

	bool Fail(const char* why)
	{
		error = std::string(why) + " (octet " + std::to_string(pos) + ")";
		return false;
	}
	void Skip()
	{
		while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\n' || src[pos] == '\r' || src[pos] == '\t')) ++pos;
	}
	bool Eat(char c)
	{
		Skip();
		if (pos < src.size() && src[pos] == c) { ++pos; return true; }
		return false;
	}
	bool Word(const char* w)
	{
		const std::string s(w);
		if (src.compare(pos, s.size(), s) != 0) return Fail("valeur inconnue");
		pos += s.size();
		return true;
	}
	static void Utf8(unsigned c, std::string& out)
	{
		if (c < 0x80) out += static_cast<char>(c);
		else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 63)); }
		else if (c < 0x10000) { out += static_cast<char>(0xE0 | (c >> 12)); out += static_cast<char>(0x80 | ((c >> 6) & 63)); out += static_cast<char>(0x80 | (c & 63)); }
		else { out += static_cast<char>(0xF0 | (c >> 18)); out += static_cast<char>(0x80 | ((c >> 12) & 63)); out += static_cast<char>(0x80 | ((c >> 6) & 63)); out += static_cast<char>(0x80 | (c & 63)); }
	}
	bool Hex4(unsigned& out)
	{
		if (pos + 4 > src.size()) return Fail("\\u incomplet");
		out = static_cast<unsigned>(std::strtoul(src.substr(pos, 4).c_str(), nullptr, 16));
		pos += 4;
		return true;
	}
	bool Text(std::string& out)
	{
		if (!Eat('"')) return Fail("guillemet attendu");
		while (pos < src.size() && src[pos] != '"')
		{
			char c = src[pos++];
			if (c != '\\') { out += c; continue; }
			if (pos >= src.size()) break;
			c = src[pos++];
			if (c == 'n') out += '\n';
			else if (c == 't') out += '\t';
			else if (c == 'r') out += '\r';
			else if (c == 'b') out += '\b';
			else if (c == 'f') out += '\f';
			else if (c == 'u')
			{
				unsigned code = 0;
				if (!Hex4(code)) return false;
				if (code >= 0xD800 && code < 0xDC00 && src.compare(pos, 2, "\\u") == 0)
				{
					pos += 2;
					unsigned low = 0;
					if (!Hex4(low)) return false;
					code = 0x10000 + ((code - 0xD800) << 10) + (low & 0x3FF);
				}
				Utf8(code, out);
			}
			else out += c;
		}
		return Eat('"') || Fail("texte non fermé");
	}
	bool Value(JsonValue& out, int depth)
	{
		if (depth > 64) return Fail("trop de niveaux");
		Skip();
		if (pos >= src.size()) return Fail("fin inattendue");
		const char c = src[pos];
		if (c == '{')
		{
			++pos;
			out = JsonValue::MakeObject();
			if (Eat('}')) return true;
			do
			{
				std::string key;
				JsonValue v;
				if (!Text(key)) return false;
				if (!Eat(':')) return Fail("':' attendu");
				if (!Value(v, depth + 1)) return false;
				out.Set(key, std::move(v));
			} while (Eat(','));
			return Eat('}') || Fail("'}' attendu");
		}
		if (c == '[')
		{
			++pos;
			out = JsonValue::MakeArray();
			if (Eat(']')) return true;
			do
			{
				JsonValue v;
				if (!Value(v, depth + 1)) return false;
				out.Push(std::move(v));
			} while (Eat(','));
			return Eat(']') || Fail("']' attendu");
		}
		if (c == '"') { out = JsonValue(""); return Text(out.text); }
		if (c == 't') { out = JsonValue(true); return Word("true"); }
		if (c == 'f') { out = JsonValue(false); return Word("false"); }
		if (c == 'n') { out = JsonValue(); return Word("null"); }
		const char* start = src.c_str() + pos;
		char* end = nullptr;
		const double number = std::strtod(start, &end);
		if (end == start || !std::isfinite(number)) return Fail("nombre invalide");
		pos += static_cast<size_t>(end - start);
		out = JsonValue(number);
		return true;
	}
};

bool JsonValue::Parse(const std::string& source, JsonValue& out, std::string& error)
{
	return JsonParser(source, error).Run(out);
}

const JsonValue& JsonValue::operator[](const char* key) const
{
	static const JsonValue none;
	for (const auto& f : fields) if (f.first == key) return f.second;
	return none;
}

int JsonValue::I(int fallback) const
{
	const double v = Num(fallback);
	if (v > 2000000000.0) return 2000000000;
	if (v < -2000000000.0) return -2000000000;
	return static_cast<int>(std::lround(v));
}

std::string JsonValue::Dump() const
{
	std::string out;
	Write(out);
	return out;
}

static void WriteText(const std::string& s, std::string& out)
{
	out += '"';
	for (const char c : s)
	{
		if (c == '"' || c == '\\') { out += '\\'; out += c; }
		else if (static_cast<unsigned char>(c) < 0x20)
		{
			char buf[8];
			std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
			out += buf;
		}
		else out += c;
	}
	out += '"';
}

void JsonValue::Write(std::string& out) const
{
	switch (kind)
	{
	case Kind::Null: out += "null"; break;
	case Kind::Bool: out += number != 0 ? "true" : "false"; break;
	case Kind::Number:
	{
		char buf[40];
		std::snprintf(buf, sizeof(buf), "%.17g", number);
		out += buf;
		break;
	}
	case Kind::String: WriteText(text, out); break;
	case Kind::Array:
	{
		out += '[';
		bool first = true;
		for (const auto& v : items) { if (!first) out += ','; first = false; v.Write(out); }
		out += ']';
		break;
	}
	case Kind::Object:
	{
		out += '{';
		bool first = true;
		for (const auto& f : fields) { if (!first) out += ','; first = false; WriteText(f.first, out); out += ':'; f.second.Write(out); }
		out += '}';
		break;
	}
	}
}
}
