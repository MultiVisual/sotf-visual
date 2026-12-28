// The colours shared with the other "Visual" programs: a two-colour theme over dark night glass.
#pragma once
#include <algorithm>
#include <cmath>

struct Rgb { float r, g, b; };
inline Rgb Mix(Rgb a, Rgb b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
struct Palette { const wchar_t* name; Rgb from, to; bool rainbow; };
static const Palette kPalettes[] = {
    { L"Закат", { 255, 176, 58 }, { 255, 56, 124 } }, { L"Агава", { 206, 255, 84 }, { 18, 196, 146 } }, { L"Лёд", { 236, 246, 255 }, { 104, 160, 255 } }, { L"Радуга", {}, {}, true },
    { L"Сакура", { 255, 214, 232 }, { 255, 104, 172 } }, { L"Океан", { 96, 240, 255 }, { 24, 104, 255 } }, { L"Огонь", { 255, 226, 70 }, { 255, 48, 20 } }, { L"Изумруд", { 150, 255, 176 }, { 0, 176, 92 } },
    { L"Аметист", { 226, 170, 255 }, { 122, 66, 255 } }, { L"Золото", { 255, 238, 160 }, { 226, 152, 30 } }, { L"Неон", { 40, 246, 255 }, { 255, 40, 214 } }, { L"Мята", { 224, 255, 240 }, { 96, 226, 196 } },
    { L"Кровь", { 255, 104, 92 }, { 176, 10, 34 } }, { L"Серебро", { 255, 255, 255 }, { 150, 160, 178 } }, { L"Космос", { 126, 132, 255 }, { 232, 78, 200 } } };
static const int kPaletteCount = sizeof kPalettes / sizeof *kPalettes;
static const Rgb kNight{ 13, 14, 18 }, kWhite{ 255, 255, 255 }, kText{ 255, 250, 244 }, kMuted{ 216, 217, 222 }, kBlack{ 0, 0, 0 };

inline Rgb Hue(float h) {
    auto ch = [&](float o) { float k = fmodf(o + h * 6, 6.f); return 255 * (1 - 0.65f * (std::max)(0.f, (std::min)(1.f, (std::min)(k, 4 - k)))); };
    return { ch(5), ch(3), ch(1) };
}
// t: 0 is the first colour of the theme, 1 the second. phase moves the colour, move: 0 still, 1 flows, 2 breathes
inline Rgb Accent(int palette, float t, float phase = 0, int move = 0) {
    const Palette& p = kPalettes[palette]; if (p.rainbow) return Hue(fmodf(t + (move ? phase * 0.15f : 0), 1.f));
    if (move == 1) t = 0.5f - 0.5f * cosf((t + phase * 0.3f) * 3.14159265f);
    Rgb c = Mix(p.from, p.to, t); if (move == 2) { float k = 0.8f + 0.2f * sinf(phase * 2.4f); c = { c.r * k, c.g * k, c.b * k }; } return c;
}
inline unsigned Hex(Rgb c) { return (unsigned)c.r << 16 | (unsigned)c.g << 8 | (unsigned)c.b; }
