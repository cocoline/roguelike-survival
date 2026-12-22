#include "RsUi.h"
#include "RsLowPoly.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rs::ui
{
using namespace color;
namespace
{
/** Largeurs de Roboto (millièmes de la taille), caractères 32 à 126. */
constexpr short kRegular[95] = {248,258,320,616,562,732,622,174,342,348,430,566,196,276,264,412,562,562,562,562,562,562,562,562,562,562,242,212,508,548,522,472,898,652,622,650,656,568,552,682,712,272,552,626,538,874,712,688,630,688,616,594,596,648,636,888,626,600,598,266,410,266,418,452,310,544,562,524,564,530,348,562,550,242,238,506,242,876,552,570,562,568,338,516,326,552,484,752,496,474,496,338,244,338,680};
size_t Step(const std::string& s, size_t i) { ++i; while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xc0) == 0x80) ++i; return i; }
float RobotoWidth(const std::string& s, float size, bool bold)
{
	float sum = 0;
	for (size_t i = 0; i < s.size(); i = Step(s, i))
	{
		const unsigned char c = static_cast<unsigned char>(s[i]);
		sum += c >= 32 && c < 127 ? kRegular[c - 32] : (c >= 0xe2 ? 780.f : 560.f);
	}
	return sum * size / 1000 * (bold ? 1.02f : 1.f);
}
Rect Cross(Rect a, Rect b)
{
	const float x = std::max(a.x, b.x), y = std::max(a.y, b.y);
	return {x, y, std::max(0.f, std::min(a.R(), b.R()) - x), std::max(0.f, std::min(a.B(), b.B()) - y)};
}
constexpr const char* kKeyRows[2][5] = {{"1234567890", "AZERTYUIOP", "QSDFGHJKLM", "WXCVBN'-!?", "ÉÈÀÇÊÔÛÎ&+"}, {"1234567890", "azertyuiop", "qsdfghjklm", "wxcvbn'-!?", "éèàçêôûî&+"}};
}

void Layers(const std::vector<Cmd>& cmds, float width, float height, std::vector<int>& out)
{
	constexpr float cell = 32;
	const int columns = static_cast<int>(width / cell) + 1, rows = static_cast<int>(height / cell) + 1;
	std::vector<int> top(static_cast<size_t>(columns * rows), 0); // couche la plus haute déjà posée dans chaque case
	out.assign(cmds.size(), 0);
	for (size_t i = 0; i < cmds.size(); ++i)
	{
		const Cmd& c = cmds[i];
		if (c.kind == CmdKind::Clip || c.kind == CmdKind::Unclip) continue;
		// Marge : contours et lettres dépassent un peu de leur rectangle.
		const auto index = [](float v, int count) { return static_cast<int>(Clamp(v / cell, 0, static_cast<float>(count - 1))); };
		const int x0 = index(c.r.x - 4, columns), x1 = index(c.r.R() + 4, columns), y0 = index(c.r.y - 4, rows), y1 = index(c.r.B() + 4, rows);
		int layer = 0;
		for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) layer = std::max(layer, top[static_cast<size_t>(y * columns + x)]);
		out[i] = ++layer;
		for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) top[static_cast<size_t>(y * columns + x)] = layer;
	}
}

const char* KeyName(Button b)
{
	constexpr const char* names[] = {"Entrée", "Échap", "F", "R", "C", "V", "P"};
	return names[static_cast<size_t>(b)];
}
size_t Letters(const std::string& s) { size_t n = 0; for (size_t i = 0; i < s.size(); i = Step(s, i)) ++n; return n; }
void EraseLetter(std::string& s)
{
	while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xc0) == 0x80) s.pop_back();
	if (!s.empty()) s.pop_back();
}

Ui::Ui() : measure(RobotoWidth) {}

const Ui::Widget* Ui::Find(const std::string& id) const
{
	for (const Widget& w : widgets) if (w.id == id) return &w;
	return nullptr;
}
Rect Ui::Visible(const Widget& w) const { return w.region.empty() ? w.r : Cross(w.r, regions.at(w.region).r); }

void Ui::Reveal(const Widget& w)
{
	if (w.region.empty()) return;
	Region& g = regions[w.region];
	const float margin = 24;
	if (w.r.y < g.r.y + margin) g.offset -= g.r.y + margin - w.r.y;
	else if (w.r.B() > g.r.B() - margin) g.offset += w.r.B() - g.r.B() + margin;
	g.offset = Clamp(g.offset, 0, std::max(0.f, g.content - g.r.h));
}

/**
 * Cherche le meilleur voisin dans une direction. Dans la même zone de défilement, tous les éléments comptent, même
 * hors écran ; on n'en sort que s'il n'y a plus rien, vers un élément visible. Un voisin dans l'axe l'emporte toujours sur un voisin en biais.
 */
void Ui::Navigate(Vec2 dir)
{
	const Widget* from = Find(focus);
	if (!from) return;
	const auto search = [&](bool same) -> const Widget*
	{
		const Rect a = same ? from->r : Visible(*from);
		const Widget* best = nullptr;
		float score = 1e9f;
		for (const Widget& w : widgets)
		{
			if (&w == from || (!from->region.empty() && (w.region == from->region) != same)) continue;
			const Rect b = same && w.region == from->region ? w.r : Visible(w);
			if (b.w < 4 || b.h < 4) continue;
			const bool side = dir.x != 0;
			const float ahead = side ? (dir.x > 0 ? b.x - a.R() : a.x - b.R()) : (dir.y > 0 ? b.y - a.B() : a.y - b.B());
			const float centre = side ? (b.Cx() - a.Cx()) * dir.x : (b.Cy() - a.Cy()) * dir.y;
			if (ahead < -6 || centre <= 1) continue;
			const float gap = side ? std::max({0.f, b.y - a.B(), a.y - b.B()}) : std::max({0.f, b.x - a.R(), a.x - b.R()});
			const float offset = side ? std::fabs(b.Cy() - a.Cy()) : std::fabs(b.Cx() - a.Cx());
			if (side && gap > 4 && same) continue; // gauche/droite reste sur la même rangée dans une grille
			const float s = std::max(0.f, ahead) + offset * .3f + gap * 1.5f + (gap > 4 ? 900.f : 0.f);
			if (s < score) { score = s; best = &w; }
		}
		return best;
	};
	const Widget* next = search(true);
	if (!next) next = search(false);
	if (!next) return;
	for (const auto& g : groups)
		if (next->id.rfind(g.first, 0) == 0 && from->id.rfind(g.first, 0) != 0)
			if (const Widget* chosen = Find(g.second)) next = chosen;
	focus = next->id;
	Heard(Feedback::Moved);
	Reveal(*next);
}

void Ui::Begin(const Input& input, float dt, float width, float height, const std::string& name, int layers)
{
	const auto cover = [&]
	{
		muted = layers;
		if (!layers) return;
		heldInput = in; heldActivated = activated;
		in.pressed.fill(false); in.typed.clear(); in.erase = false; activated.clear(); hintClicked.fill(false);
	};
	in = input;
	W = width; H = height;
	time += dt;
	++frame;
	cmds.clear();
	hints.clear();
	activated.clear();
	feedback = Feedback::None;
	nudge = 0;
	hintClicked.fill(false);
	if (name != screen)
	{
		memory[screen] = focus;
		screen = name;
		// Un nom terminé par « ! » repart toujours de l'élément conseillé.
		focus = memory.count(name) && name.back() != '!' ? memory[name] : std::string();
		lastFocus = {};
		dragging.clear();
		in.pressed.fill(false); // une même pression ne traverse pas deux écrans
		in.mousePressed = false;
		widgets.clear();
		oldBlockers.clear();
		hintRects.clear();
		cover();
		return;
	}
	if (!wanted.empty()) { if (const Widget* w = Find(wanted)) { focus = wanted; Reveal(*w); wanted.clear(); } }
	overPanel = false;
	for (const Rect& r : oldBlockers) overPanel |= r.Has(in.mouse);

	if (!Find(focus) && !widgets.empty())
	{
		// L'élément a disparu : reprendre le plus proche, ou l'élément conseillé à l'ouverture.
		const Widget* best = nullptr;
		float score = 1e9f;
		for (const Widget& w : widgets)
		{
			const float d = lastFocus.w > 0 ? Vec2{w.r.Cx() - lastFocus.Cx(), w.r.Cy() - lastFocus.Cy()}.Len() : (w.first ? -1.f : 1.f);
			if (d < score) { score = d; best = &w; }
		}
		focus = best->id;
	}

	if (in.device == Device::Mouse)
	{
		const Widget* over = nullptr;
		for (const Widget& w : widgets) if (Visible(w).Has(in.mouse)) over = &w;
		if (over && ((in.mouse - lastMouse).Len() > .5f || in.mousePressed) && focus != over->id) { focus = over->id; Heard(Feedback::Moved); }
		if (over && in.mousePressed) { activated = over->id; if (over->slider) dragging = over->id; }
		for (const auto& h : hintRects) if (in.mousePressed && h.first.Has(in.mouse)) hintClicked[static_cast<size_t>(h.second)] = true;
		for (auto& g : regions) if (g.second.frame + 1 == frame && g.second.r.Has(in.mouse)) g.second.offset = Clamp(g.second.offset - in.wheel * 90, 0, std::max(0.f, g.second.content - g.second.r.h));
	}
	if (!in.mouseDown) dragging.clear();
	lastMouse = in.mouse;

	// Direction maintenue : un premier pas immédiat, puis répétition.
	Vec2 dir;
	if (std::fabs(in.nav.x) > .5f || std::fabs(in.nav.y) > .5f) dir = std::fabs(in.nav.x) > std::fabs(in.nav.y) ? Vec2{in.nav.x > 0 ? 1.f : -1.f, 0} : Vec2{0, in.nav.y > 0 ? 1.f : -1.f};
	const Widget* current = Find(focus);
	const bool adjust = current && current->slider && dir.x != 0;
	if (dir.x == 0 && dir.y == 0) repeat = 0;
	else
	{
		const bool start = repeat == 0;
		repeat += dt;
		if (start || repeat > .36f)
		{
			if (!start) repeat -= adjust ? .04f : .11f;
			if (adjust) nudge = dir.x;
			else Navigate(dir);
		}
	}
	if (in.Hit(Button::A) && in.device != Device::Mouse) activated = focus;
	if (std::fabs(in.scroll) > .2f)
		if (const Widget* w = Find(focus); w && !w->region.empty()) { Region& g = regions[w->region]; g.offset = Clamp(g.offset + in.scroll * dt * 1500, 0, std::max(0.f, g.content - g.r.h)); }
	if (const Widget* w = Find(focus)) lastFocus = w->r;
	groups.clear();
	widgets.clear();
	oldBlockers.clear();
	hintRects.clear();
	cover();
}
void Ui::End()
{
	oldBlockers.swap(blockers);
	blockers.clear();
	if (lastFocus.w > 0 && !Find(focus) && widgets.empty()) focus.clear();
}

void Ui::Box(Rect r, uint32_t fill, float radius, uint32_t border, float stroke)
{
	Cmd c;
	c.r = r; c.color = fill; c.radius = std::min({radius, r.w / 2, r.h / 2}); c.border = border; c.stroke = stroke;
	cmds.push_back(c);
}
void Ui::Image(Rect r, const std::string& key, uint32_t tint)
{
	Cmd c;
	c.kind = CmdKind::Image; c.r = r; c.color = tint; c.text = key;
	cmds.push_back(c);
}
void Ui::Text(float x, float y, const std::string& text, float size, uint32_t tint, bool bold, float align, float maxWidth)
{
	if (text.empty()) return;
	float width = measure(text, size, bold);
	if (maxWidth > 0 && width > maxWidth) { size *= maxWidth / width; width = maxWidth; }
	Cmd c;
	c.kind = CmdKind::Text; c.r = {x - width * align, y, width, size * 1.17f}; c.color = tint; c.size = size; c.bold = bold; c.text = text;
	cmds.push_back(c);
}
float Ui::Paragraph(Rect r, const std::string& text, float size, uint32_t tint, bool bold, float align, int maxLines)
{
	float y = r.y;
	std::string line;
	int lines = 0;
	const auto flush = [&] { if (lines < maxLines) Text(r.x + r.w * align, y, line, size, tint, bold, align); ++lines; y += size * 1.3f; line.clear(); };
	for (size_t i = 0; i < text.size();)
	{
		size_t end = i;
		while (end < text.size() && text[end] != ' ' && text[end] != '\n') ++end;
		const std::string word = text.substr(i, end - i);
		const size_t before = line.size();
		if (before > 0) line += ' ';
		line += word;
		if (before > 0 && measure(line, size, bold) > r.w) { line.resize(before); flush(); line = word; }
		if (end < text.size() && text[end] == '\n') flush();
		i = end + 1;
	}
	if (!line.empty()) flush();
	return static_cast<float>(std::min(lines, maxLines)) * size * 1.3f;
}
void Ui::Bar(Rect r, float value, uint32_t c, uint32_t back)
{
	Box(r, back, r.h / 2);
	const float w = (r.w - 4) * Clamp(value, 0, 1);
	if (w > 1) { Box({r.x + 2, r.y + 2, std::max(w, r.h - 4), r.h - 4}, c, r.h / 2); Box({r.x + 4, r.y + 3, std::max(w, r.h - 4) - 4, (r.h - 4) * .35f}, 0x38ffffff, r.h / 5); }
}
void Ui::Panel(Rect r, uint32_t fill, float radius) { blockers.push_back(r); Box({r.x + 4, r.y + 8, r.w, r.h}, 0x50000010, radius); Box(r, fill, radius, 0xff544c98, 2); }

void Ui::Frame(Rect r, float radius)
{
	const float pulse = .5f + .5f * std::sin(time * 5);
	Box({r.x - 7, r.y - 7, r.w + 14, r.h + 14}, 0, radius + 7, Fade(kGold, .22f + .25f * pulse), 5);
	Box({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, 0, radius + 3, kGold, 3);
}
bool Ui::Item(const std::string& id, Rect r, bool first)
{
	widgets.push_back({id, region, r, first, false});
	if (activated == id) Heard(Feedback::Clicked);
	return activated == id;
}
bool Ui::Tile(const std::string& id, Rect r, bool on, bool first, uint32_t fill)
{
	const bool hit = Item(id, r, first);
	const bool hot = focus == id;
	Box({r.x + 2, r.y + 5, r.w, r.h}, 0x48000010, 18);
	Box(r, hot && fill == kCard ? kCardHot : fill, 18, on ? kGreen : kLine, on ? 3.f : 1.5f);
	if (hot) Frame(r, 18);
	return hit;
}
bool Ui::Push(const std::string& id, Rect r, const std::string& label, const std::string& icon, uint32_t fill, bool enabled, bool first, float size)
{
	const bool hit = Item(id, r, first);
	if (hit && !enabled) Heard(Feedback::Denied);
	const bool hot = focus == id;
	const uint32_t body = enabled ? (hot ? Shade(fill & 0xffffffu, 1.22f) | 0xff000000u : fill) : 0xff2c2948;
	Box({r.x, r.y + 5, r.w, r.h}, enabled ? Shade(fill & 0xffffffu, .55f) | 0xff000000u : 0xff1c1a30, 18);
	Box(r, body, 18);
	if (enabled) Box({r.x + 6, r.y + 4, r.w - 12, r.h * .36f}, 0x1cffffff, 13);
	const float pad = r.h * .1f, side = r.h - 2 * pad, gap = icon.empty() ? 0 : side + 12;
	const float text = std::min(measure(label, size, true), r.w - gap - 28), x = r.x + (r.w - text - gap) / 2;
	if (!icon.empty()) Image({x, r.y + pad, side, side}, icon, enabled ? kWhite : 0x80ffffff);
	Text(x + gap, r.Cy() - size * .6f, label, size, enabled ? kWhite : kFaint, true, 0, text + 1);
	if (hot) Frame(r, 18);
	return hit && enabled;
}
bool Ui::Slider(const std::string& id, Rect r, const std::string& label, float& value, float min, float max, bool decimals)
{
	widgets.push_back({id, region, r, false, true});
	const float before = value;
	const Rect track{r.x + 20, r.y + r.h - 24, r.w - 40, 12};
	if (focus == id && nudge != 0) value += nudge * (max - min) / 60;
	if (dragging == id) value = min + (max - min) * Clamp((in.mouse.x - track.x) / track.w, 0, 1);
	value = Clamp(value, min, max);
	char number[32];
	std::snprintf(number, sizeof number, decimals ? "%.2f" : "%.0f", static_cast<double>(value));
	Box(r, focus == id ? kCardHot : kCard, 16, kLine, 1.5f);
	Text(r.x + 20, r.y + 10, label, 21, kSoft);
	Text(r.R() - 20, r.y + 10, number, 21, kWhite, true, 1);
	const float t = (value - min) / (max - min);
	Bar(track, t, 0xff5aa8ff);
	Box({track.x + track.w * t - 13, track.Cy() - 13, 26, 26}, kWhite, 13, 0xff5aa8ff, 4);
	if (focus == id) Frame(r, 16);
	if (value != before) Heard(Feedback::Moved);
	return value != before;
}
bool Ui::Tabs(const std::string& id, Rect r, const std::vector<std::pair<std::string, std::string>>& tabs, int& current)
{
	const int n = static_cast<int>(tabs.size()), before = current;
	if (in.Hit(Button::LB)) current = (current + n - 1) % n;
	if (in.Hit(Button::RB)) current = (current + 1) % n;
	if (current != before) Heard(Feedback::Clicked);
	const float edge = in.device == Device::Mouse ? 0.f : 52.f, w = (r.w - 2 * edge) / static_cast<float>(n);
	if (edge > 0) { Glyph(r.x, r.Cy() - 17, Button::LB); Glyph(r.R() - 42, r.Cy() - 17, Button::RB); }
	for (int i = 0; i < n; ++i)
	{
		const Rect t{r.x + edge + w * static_cast<float>(i) + 4, r.y, w - 8, r.h};
		const std::string key = id + std::to_string(i);
		if (Item(key, t)) current = i;
		const bool on = current == i;
		Box(t, on ? 0xff5a4fc0 : 0xff28244e, 16, on ? 0xff9a90ff : 0xff3d386e, 2);
		const auto& tab = tabs[static_cast<size_t>(i)];
		const float icon = tab.first.empty() ? 0 : r.h * .74f, text = std::min(measure(tab.second, 22, true), t.w - icon - 20), x = t.Cx() - (text + icon + (icon > 0 && text > 0 ? 8 : 0)) / 2;
		if (icon > 0) Image({x, t.y + r.h * .13f, icon, icon}, tab.first);
		if (text > 0) Text(x + icon + (icon > 0 ? 8 : 0), t.Cy() - 13, tab.second, 22, on ? kWhite : kSoft, true, 0, text + 1);
		if (focus == key) Frame(t, 16);
	}
	return current != before;
}
void Ui::Glyph(float x, float y, Button b, float s)
{
	if (in.device == Device::Pad)
	{
		constexpr uint32_t tint[] = {0xff3fae49, 0xffd23c3c, 0xff2f7fe0, 0xffe0b020, 0xff55507a, 0xff55507a, 0xff55507a};
		constexpr const char* name[] = {"A", "B", "X", "Y", "LB", "RB", "≡"};
		const size_t i = static_cast<size_t>(b);
		const bool wide = b == Button::LB || b == Button::RB;
		const Rect r{x, y, wide ? s * 1.25f : s, s};
		Box({r.x, r.y + 3, r.w, r.h}, 0xff14122a, wide ? 10 : s / 2);
		Box(r, tint[i], wide ? 10 : s / 2, 0x60ffffff, 2);
		if (b == Button::Start) for (int k = 0; k < 3; ++k) Box({r.x + s * .28f, r.y + s * (.3f + .16f * static_cast<float>(k)), s * .44f, s * .08f}, kWhite, 1);
		else Text(r.Cx(), r.Cy() - s * .34f, name[i], s * .58f, kWhite, true, .5f);
		return;
	}
	const std::string key = KeyName(b);
	const float w = std::max(s, measure(key, s * .5f, true) + 18);
	Box({x, y + 4, w, s}, 0xff14122a, 8);
	Box({x, y, w, s}, 0xffe8e6f8, 8);
	Text(x + w / 2, y + s * .2f, key, s * .5f, 0xff2a2654, true, .5f);
}
bool Ui::Hint(Button b, const std::string& label)
{
	hints.emplace_back(b, label);
	const bool hit = in.Hit(b) || hintClicked[static_cast<size_t>(b)];
	if (hit && (b != Button::A || in.device == Device::Mouse)) Heard(b == Button::B ? Feedback::Back : Feedback::Clicked);
	return hit;
}
void Ui::Hints(float right, float y)
{
	const size_t bar = cmds.size();
	if (!hints.empty()) Box({}, 0xc8141030, 24);
	const float edge = right;
	for (size_t i = hints.size(); i-- > 0;)
	{
		const auto& h = hints[i];
		const float key = in.device == Device::Pad ? (h.first == Button::LB || h.first == Button::RB ? 42.f : 34.f) : std::max(34.f, measure(KeyName(h.first), 17, true) + 18);
		const float w = key + 10 + measure(h.second, 21, true);
		right -= w;
		const Rect r{right, y, w, 38};
		if (in.device == Device::Mouse && r.Has(in.mouse)) Box({r.x - 8, r.y - 5, r.w + 16, r.h + 8}, 0x30ffffff, 12);
		Glyph(right, y, h.first);
		Text(right + key + 10, y + 4, h.second, 21, kWhite, true);
		hintRects.emplace_back(r, h.first);
		blockers.push_back(r);
		right -= 34;
	}
	if (!hints.empty()) { cmds[bar].r = {right + 16, y - 9, edge - right + 2, 54}; cmds[bar].radius = 24; }
	hints.clear();
}

void Ui::BeginScroll(const std::string& id, Rect r)
{
	Region& g = regions[id];
	if (g.frame + 1 < frame) g.offset = 0;
	g.r = r;
	g.frame = frame;
	region = id;
	Cmd c;
	c.kind = CmdKind::Clip; c.r = {r.x - 12, r.y, r.w + 24, r.h};
	cmds.push_back(c);
}
void Ui::EndScroll(float bottom)
{
	Region& g = regions[region];
	g.content = bottom - g.r.y + g.offset + 14;
	const float hidden = g.content - g.r.h;
	g.offset = Clamp(g.offset, 0, std::max(0.f, hidden));
	Cmd c;
	c.kind = CmdKind::Unclip;
	cmds.push_back(c);
	if (hidden > 1)
	{
		const float size = std::max(50.f, g.r.h * g.r.h / g.content);
		Box({g.r.R() + 16, g.r.y, 7, g.r.h}, 0x40000000, 4);
		Box({g.r.R() + 16, g.r.y + (g.r.h - size) * g.offset / hidden, 7, size}, 0xff7a70d0, 4);
	}
	region.clear();
}

void Ui::Modal(float shade)
{
	widgets.clear();
	hintRects.clear();
	hints.clear();
	blockers.push_back({0, 0, W, H});
	Box({0, 0, W, H}, Fade(0xff0a0820, shade), 0);
	if (muted > 0 && --muted == 0) { in = heldInput; activated = heldActivated; }
}
int Ui::Keyboard(const std::string& title, std::string& value, size_t maxLetters)
{
	Modal(.75f);
	// Au clavier physique, Entrée valide le nom ; les lettres arrivent telles quelles.
	const bool enter = in.device == Device::Keys && in.Hit(Button::A);
	if (enter) activated.clear();
	const float key = 78, gap = 10, w = 10 * (key + gap) + 70, h = 700;
	const Rect p{(W - w) / 2, (H - h) / 2, w, h};
	Panel(p);
	Text(p.Cx(), p.y + 24, title, 30, kGold, true, .5f);
	const Rect field{p.x + 40, p.y + 76, p.w - 80, 66};
	Box(field, 0xff100e24, 16, 0xff8a80f0, 3);
	const std::string caret = std::fmod(time, 1.f) < .5f ? "|" : "";
	Text(field.x + 22, field.y + 15, value + caret, 30, kWhite, true, 0, field.w - 40);
	const auto add = [&](const std::string& s) { if (Letters(value) + Letters(s) <= maxLetters) value += s; };
	const float x0 = p.x + 40, y0 = p.y + 164;
	for (int row = 0; row < 5; ++row)
	{
		const std::string line = kKeyRows[upper ? 0 : 1][row];
		int col = 0;
		for (size_t i = 0; i < line.size(); i = Step(line, i), ++col)
		{
			const std::string letter = line.substr(i, Step(line, i) - i);
			const Rect r{x0 + static_cast<float>(col) * (key + gap), y0 + static_cast<float>(row) * (key - 8 + gap), key, key - 8};
			if (Tile("kb" + std::to_string(row) + "_" + std::to_string(col), r, false, row == 1 && col == 0)) { add(letter); if (upper) upper = false; }
			Text(r.Cx(), r.Cy() - 17, letter, 28, kWhite, true, .5f);
		}
	}
	const float y = y0 + 5 * (key - 8 + gap);
	if (Push("kb_shift", {x0, y, 190, 66}, upper ? "minuscules" : "MAJUSCULES")) upper = !upper;
	if (Push("kb_space", {x0 + 204, y, 230, 66}, "Espace")) add(" ");
	if (Push("kb_erase", {x0 + 448, y, 170, 66}, "Effacer", {}, kDanger) || in.Hit(Button::X)) EraseLetter(value);
	const bool done = Push("kb_ok", {x0 + 632, y, 238, 66}, "Valider", "sym:check", kPrimary);
	if (!in.typed.empty()) add(in.typed);
	if (in.erase) EraseLetter(value);
	if (done || enter || in.Hit(Button::Start)) return 1;
	return in.Hit(Button::B) ? -1 : 0;
}
}
