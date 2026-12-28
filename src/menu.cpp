// The menu: its own small window over the game, painted in software, so it stays sharp and smooth
// no matter how the game renders. Looks like the other "Visual" programs: glass, a two-colour theme, snow.
#include "common.h"
#include <windowsx.h>
#include <dwmapi.h>
#include "canvas.h"
#include "assets.h"
using namespace cv;

namespace ico { const wchar_t Rocket = 0xf135, Image = 0xf03e, Broom = 0xf51a, Pin = 0xf3c5, Eye = 0xf06e, Palette = 0xf53f, Paw = 0xf1b0, Skull = 0xf54c, Box = 0xf49e, Mountain = 0xf6fc, Friends = 0xf500, Target = 0xf05b,
    Compass = 0xf14e, Note = 0xf249, Magic = 0xf0d0, Bolt = 0xf0e7, Sun = 0xf185, Moon = 0xf186, Cloud = 0xf0c2, Leaf = 0xf06c, Seed = 0xf4d8, Tree = 0xf1bb, Rain = 0xf73d, Cube = 0xf1b2, Speed = 0xf3fd, Close = 0xf00d, Bin = 0xf2ed, Snow = 0xf2dc, Film = 0xf008, Star = 0xf005, Heat = 0xf06d, Sliders = 0xf1de, Folder = 0xf07b, Again = 0xf2f1, Disk = 0xf0c7, Pen = 0xf304, Up = 0xf077, Down = 0xf078; }

static const float WIN_W = 860, WIN_H = 640, SIDE = 234, HEAD = 100, MARGIN = 64, BELOW = 86, PAD = 20;   // PAD: from the edge of a card to everything on it
static HWND g_wnd, g_owner; static HINSTANCE g_inst; static bool g_shown, g_dirty, g_base, g_moving, g_broken;
static float g_fade, g_dt, g_mx, g_my, g_appear = 1; static double g_now; static int g_x, g_y, g_tab;   // g_x, g_y: the painted window on screen, in pixels
static bool g_down, g_clicked, g_dragging, g_waitKey; static POINT g_grab;
static std::string g_active, g_focus, g_press; static int g_step;
static std::map<std::string, float> g_anim; struct Stop { std::string key; float x, y, w, h; bool slider; }; static std::vector<Stop> g_stops;
static std::vector<UINT> g_back, g_still;   // the empty window, and the window with everything that does not move by itself
static std::wstring g_field, g_text, g_sure, g_over; static bool g_done; static int g_from;   // the open text field and what is in it; sets waiting for a second click; the first row shown
static Gdiplus::Bitmap* g_logo; static HCURSOR g_cursor;
static Settings S; static Visuals V; static Style Y; static GameStatus G;   // copies for the frame being painted

static float Clamp(float v, float a = 0, float b = 1) { return v < a ? a : v > b ? b : v; }
static Rgb Acc(float t) { return Accent(Y.palette, t, (float)fmod(g_now, 6000), Y.move); }
static Rgb Dark() { Rgb c = Acc(0.5f); return c.r * 0.3f + c.g * 0.59f + c.b * 0.11f < 88 ? kWhite : Rgb{ 28, 20, 22 }; }   // text on a bright fill
static float Anim(const std::string& key, float to, float speed = 14) {
    auto i = g_anim.find(key); if (i == g_anim.end()) { g_anim[key] = to; return to; }
    float& v = i->second; if (fabsf(to - v) < 0.003f) v = to; else { v += (to - v) * (std::min)(1.f, g_dt * speed); g_moving = true; } return v;
}
static bool Over(float x, float y, float w, float h) { return g_shown && !g_dragging && g_mx >= x && g_my >= y && g_mx < x + w && g_my < y + h; }
static float Hot(const std::string& key, bool on) { return Anim("hot " + key, on ? 1.f : 0.f); }
// A place that can be clicked or reached with the arrow keys.
static bool Click(const std::string& key, float x, float y, float w, float h, bool slider = false) {
    g_stops.push_back({ key, x, y, w, h, slider }); return (g_clicked && Over(x, y, w, h)) || (!slider && g_press == key);
}

// ---- Parts ----
static void Candy(float x, float y, float w, float h, float r, float on) {   // coloured glass: theme fill, a sheen on top, light on the rim
    if (on < 0.01f) return; Halo(x, y, w, h, r, 14, A(Acc(0.6f), 85 * on)); RoundH(x, y, w, h, r, A(Acc(0), 235 * on), A(Acc(1), 235 * on));
    Sheen(x + 1.5f, y + 1.5f, w - 3, h - 3, r - 1.5f, on); Rim(x, y, w, h, r, on);
}
static void Card(float x, float y, float w, float h) { RoundV(x, y, w, h, 26, A(kNight, 62), A(kNight, 44)); RoundV(x, y, w, h, 26, A(kWhite, 26), A(kWhite, 8)); Rim(x, y, w, h, 26, 0.42f); }
static void Knob(float x, float y, float w, float h) { Shadow(x, y, w, h, h / 2, 5, 2, A(kBlack, 70)); RoundV(x, y, w, h, h / 2, Solid(kWhite), Solid({ 234, 236, 240 })); }
static void Switch(const std::string& key, float x, float y, bool state, float hot) {
    float on = Anim("on " + key, state ? 1.f : 0.f), kw = 32 + 40 * on * (1 - on); Round(x, y, 58, 28, 14, A(kWhite, 42 + 24 * hot)); if (on < 0.99f) Rim(x, y, 58, 28, 14, 0.4f * (1 - on));
    Candy(x, y, 58, 28, 14, on); Knob(x + 3 + (52 - kw) * on, y + 3, kw, 22);   // the knob stretches on its way like a drop
}
static void Badge(const std::string& key, wchar_t icon, float cx, float cy, bool state) {
    float on = Anim("badge " + key, state ? 1.f : 0.f, 12); Disc(cx, cy, 21, A(kWhite, 30)); Candy(cx - 21, cy - 21, 42, 42, 21, on); IconAt(20, cx, cy, Solid(Mix(kWhite, Dark(), on)), icon);
}
static const float LINE = 22;   // from the middle of a title to the middle of the line under it
static void Titles(float x, float cy, Ink c, const wchar_t* label, const wchar_t* hint) { Pair(Bold + 17, 14, x, cy, LINE, c, label, Solid(kMuted), hint); }
static void Row(const char* id, wchar_t icon, const wchar_t* label, const wchar_t* hint, int& v, float x, float y, float w, float h = 74) {   // a wide card with one switch
    std::string key = id; float hot = Hot(key, Over(x, y, w, h)), cy = y + h / 2; if (Click(key, x, y, w, h)) v ^= 1; Card(x, y, w, h); Badge(key, icon, x + PAD + 21, cy, v != 0);
    Titles(x + PAD + 58, cy, Solid(Mix(kText, Acc(0), hot * 0.6f)), label, hint); Switch(key, x + w - PAD - 58, cy - 14, v != 0, hot);
}
static void Cell(const char* id, wchar_t icon, const wchar_t* label, const wchar_t* hint, int& v, float x, float y, float w, float h) {   // the same as a tile
    std::string key = id; float hot = Hot(key, Over(x, y, w, h)), cy = y + 39; if (Click(key, x, y, w, h)) v ^= 1; Card(x, y, w, h); Badge(key, icon, x + PAD + 21, cy, v != 0); Switch(key, x + w - PAD - 58, cy - 14, v != 0, hot);
    TextMid(Bold + 17, x + PAD, y + h - 24 - LINE, Solid(Mix(kText, Acc(0), hot * 0.6f)), label); TextMid(14, x + PAD, y + h - 24, Solid(kMuted), Fit(14, hint, w - PAD * 1.5f));
}
static void Slide(const char* id, const wchar_t* label, int lo, int hi, int step, int& v, const std::wstring& value, float x, float y, float w, bool off = false) {
    std::string key = id; float before = Alpha; if (off) Alpha *= 0.45f;
    if (!off) {
        if (Click(key, x - 6, y, w + 12, 48, true)) g_active = key;
        if (g_active == key) v = (std::max)(lo, (std::min)(hi, lo + (int)floorf((hi - lo) * Clamp((g_mx - x) / w) / step + 0.5f) * step));
        if (g_step && g_focus == key) v = (std::max)(lo, (std::min)(hi, v + g_step * step));
    }
    float part = Anim("pos " + key, Clamp((v - lo) / float(hi - lo)), g_active == key ? 60.f : 16.f), hot = Hot("s " + key, !off && (g_active == key || Over(x, y, w, 48)));
    TextMid(14, x, y + 12, Solid(kMuted), label); TextRight(Bold + 15, x + w, y + 12, Solid(kText), value);   // painted from y + 7 to y + 44, a hint sits at y + 56
    float by = y + 31, fill = (std::max)(7.f, w * part); Round(x, by, w, 7, 3.5f, A(kWhite, 38)); Halo(x, by, fill, 7, 3.5f, 8, A(Acc(0.4f), 70)); RoundH(x, by, fill, 7, 3.5f, Solid(Acc(0)), Solid(Acc(0.25f + 0.75f * part)));
    float kw = 26 + 6 * hot, kh = 17 + 3 * hot; Knob(x + (w - kw) * part, by + 3.5f - kh / 2, kw, kh); Alpha = before;
}
static void Hint(float x, float y, const wchar_t* t) { TextMid(14, x, y + 56, A(kMuted, 170), t); }   // y: of the slider above
static bool Press(const char* id, wchar_t icon, const wchar_t* label, float x, float y, float w, float h, bool bright) {
    std::string key = id; float hot = Hot(key, Over(x, y, w, h)); if (bright) Candy(x, y, w, h, h / 2, 0.82f + 0.18f * hot); else { Round(x, y, w, h, h / 2, A(kWhite, 26 + 30 * hot)); Rim(x, y, w, h, h / 2, 0.5f + 0.4f * hot); }
    Ink c = Solid(bright ? Dark() : kWhite); float tx = x + (w - Width(Bold + 15, label) - (icon ? 26 : 0)) / 2; if (icon) { IconAt(16, tx + 8, y + h / 2, c, icon); tx += 26; } TextMid(Bold + 15, tx, y + h / 2, c, label); return Click(key, x, y, w, h);
}
static void Pick(const char* id, std::initializer_list<const wchar_t*> names, int& v, float x, float y, float w, float h) {
    int n = (int)names.size(), i = 0; float one = (w - 6 * (n - 1)) / n;
    for (const wchar_t* t : names) { std::string key = id + std::to_string(i); if (Click(key, x, y, one, h)) v = i; float on = Anim("pick " + key, v == i ? 1.f : 0.f), hot = Hot(key, Over(x, y, one, h));
        Round(x, y, one, h, h / 2, A(kWhite, 26 + 22 * hot)); Rim(x, y, one, h, h / 2, 0.4f); Candy(x, y, one, h, h / 2, on); TextCenter(14, x + one / 2, y + h / 2, Solid(Mix(kText, Dark(), on)), t); x += one + 6; i++; }
}
static void Swatch(int i, float x, float y, float r, bool on, float hot) {
    r += 1.5f * hot; if (on) Border(x - r - 4, y - r - 4, (r + 4) * 2, (r + 4) * 2, r + 4, Solid(kWhite), 2);
    Rgb a = Accent(i, 0), b = Accent(i, kPalettes[i].rainbow ? 0.25f : 0.5f), c = Accent(i, kPalettes[i].rainbow ? 0.55f : 1), d = kPalettes[i].rainbow ? Accent(i, 0.8f) : b;
    Round(x - r, y - r, r * 2, r * 2, r, Solid(a), Solid(b), Solid(c), Solid(d)); Rim(x - r, y - r, r * 2, r * 2, r, 0.9f);
}
static std::wstring Num(const wchar_t* f, int v) { wchar_t b[64]; swprintf_s(b, f, v); return b; }

// ---- Tabs ----
static void TabModes(float x, float y, float w) {
    static const wchar_t* n[] = { L"Оригинал", L"Performance", L"Potato" }; static const wchar_t* a[] = { L"графика как в игре", L"быстрее, но без мыла", L"мыло, зато макс. FPS" }; static const wchar_t ic[] = { ico::Star, ico::Rocket, ico::Bolt };
    float tw = (w - 20) / 3, th = 128;
    for (int i = 0; i < 3; i++) {
        std::string key = "mode" + std::to_string(i); float tx = x + i * (tw + 10); if (Click(key, tx, y, tw, th)) { int b = S.boost, u = S.noBlur; S = Preset(i); S.boost = b; S.noBlur = u; }
        float on = Anim(key, S.mode == i ? 1.f : 0.f), hot = Hot(key, Over(tx, y, tw, th)), g = 12 * hot; if (on > 0.01f) Halo(tx, y, tw, th, 22, 14, A(Acc(0.6f), 95 * on)); RoundV(tx, y, tw, th, 22, A(kNight, 70), A(kNight, 40));
        Round(tx, y, tw, th, 22, A(Acc(0), g + 58 * on), A(Acc(0.5f), g + 30 * on), A(Acc(1), g + 80 * on), A(Acc(0.5f), g + 40 * on)); Rim(tx, y, tw, th, 22, 0.4f + 0.3f * hot); if (on > 0.01f) Border(tx + 1, y + 1, tw - 2, th - 2, 22, A(Mix(Acc(0.3f), kWhite, 0.25f), 245 * on), 2);
        IconAt(26, tx + tw / 2, y + 38, Solid(Mix(kMuted, kWhite, on)), ic[i]); TextCenter(Bold + 17, tx + tw / 2, y + 75, Solid(kWhite), n[i]); TextCenter(14, tx + tw / 2, y + 98, Solid(kMuted), a[i]);
    }
    float text = x + PAD + 58, button = x + w - PAD - 114;
    y += th + 11; Card(x, y, w, 150); Badge("tune", ico::Magic, x + PAD + 21, y + 41, true); Titles(text, y + 41, Solid(kText), L"Подобрать лучшее под мой ПК", L"Встань там, где лагает, и 2 минуты не двигайся."); if (Press("tune go", 0, L"Начать", button, y + 23, 114, 36, true)) RequestTune();
    std::wstring r = TuneReport(); Wrap(14, x + PAD, y + 88, w - PAD * 2, 20, Solid(r.empty() ? kMuted : kText), r.empty() ? L"Программа измерит FPS с каждым отключением и оставит только те, что правда помогают именно тебе." : r);
    y += 161; Row("boost", ico::Speed, L"Приоритет игре", L"Фоновые программы меньше мешают игре", S.boost, x, y, w);
    y += 85; Card(x, y, w, 74); Badge("clean", ico::Bin, x + PAD + 21, y + 37, false); Titles(text, y + 37, Solid(kText), L"Вычистить мод из игры", L"Вернёт всё как было. Подключить можно снова");
    if (Press("clean go", 0, L"Вычистить", button, y + 19, 114, 36, false)) RequestUnload();
}
static void TabQuality(float x, float y, float w) {
    float sw = w - PAD * 2, left = x + PAD, one = y + 11, two = one + 78, three = two + 78; Card(x, y, w, 246);
    int lo = (std::max)(20, (std::min)(95, (G.scaleMin + 4) / 5 * 5)), pos = S.scale ? (std::max)(S.scale, lo) : lo - 5; bool off = G.ready && !G.upscaler;
    Slide("tex", L"Размытие текстур мира", 0, 6, 1, S.tex, S.tex ? Num(L"1/%d размера", 1 << S.tex) : L"как в игре", left, one, sw); Hint(left, one, L"Земля, камни, кора. Книга, карты и надписи всегда чёткие");
    Slide("dist", L"Дальность объектов", 30, 100, 5, S.dist, S.dist == 100 ? L"как в игре" : Num(L"%d%%", S.dist), left, two, sw); Hint(left, two, L"Меньше: дальние деревья и камни упрощаются раньше");
    int was = pos; Slide("scale", L"Разрешение рендера", lo - 5, 100, 5, pos, off ? L"включи FSR в игре" : pos < lo ? L"решает игра" : Num(L"%d%%", pos), left, three, sw, off); if (pos != was) S.scale = pos < lo ? 0 : pos;
    Hint(left, three, L"100%: чётче всего. Ниже: быстрее, но весь экран мягче");
    Row("blur", ico::Film, L"Без размытия экрана", L"Картинка не мылится, когда бегаешь или крутишь камеру", S.noBlur, x, y + 257, w);
}
static void TabClean(float x, float y, float w) {
    struct T { const char* id; wchar_t icon; const wchar_t* name; const wchar_t* hint; int Settings::* f; } static const t[] = {
        { "leaves", ico::Leaf, L"Листва деревьев", L"Стволы остаются, рубить можно", &Settings::noLeaves }, { "bushes", ico::Tree, L"Лиственные кусты", L"Ягоды и травы для аптечек остаются", &Settings::noBushes },
        { "grass", ico::Seed, L"Трава", L"Вся трава под ногами", &Settings::noGrass }, { "rain", ico::Rain, L"Дождь", L"Пропадают только капли", &Settings::noRain },
        { "shadows", ico::Sun, L"Тени", L"Картинка станет более плоской", &Settings::noShadows }, { "clouds", ico::Cloud, L"Облака", L"Само небо остаётся", &Settings::noClouds },
        { "fx", ico::Magic, L"Эффекты", L"Свечение, туман, отражения", &Settings::noFx }, { "low", ico::Cube, L"Детали моделей", L"Рельеф земли и мелкие детали", &Settings::lowModels } };
    float cw = (w - 10) / 2, ch = 121; for (int i = 0; i < 8; i++) Cell(t[i].id, t[i].icon, t[i].name, t[i].hint, S.*t[i].f, x + i % 2 * (cw + 10), y + i / 2 * (ch + 10), cw, ch);
}
static void TabMarks(float x, float y, float w) {
    float cw = (w - 10) / 2, ch = 121; auto at = [&](int i, const char* id, wchar_t ic, const wchar_t* n, const wchar_t* h, int& v) { Cell(id, ic, n, h, v, x + i % 2 * (cw + 10), y + i / 2 * (ch + 10), cw, ch); };
    at(0, "enemies", ico::Skull, L"Враги", L"Рамка, здоровье и расстояние", V.enemies); at(1, "animals", ico::Paw, L"Животные", L"Олени, белки, птицы", V.animals); at(2, "loot", ico::Box, L"Полезный лут", L"Всё полезное, без палок и камней", V.loot);
    at(3, "caves", ico::Mountain, L"Входы в пещеры", L"Видно издалека", V.caves); at(4, "friends", ico::Friends, L"Друзья и Кельвин", L"Чтобы не терять друг друга", V.friends);
    float cx = x + cw + 10, cy = y + 2 * (ch + 10); Card(cx, cy, cw, ch); Slide("range", L"Дальность меток", 50, 300, 25, V.range, Num(L"%d м", V.range), cx + PAD, cy + 27, cw - PAD * 2); Hint(cx + PAD, cy + 27, L"Дальше этого метки не видны");
}
static std::wstring KeyName(int k) {
    switch (k) { case VK_MENU: return L"Alt"; case VK_CONTROL: return L"Ctrl"; case VK_SHIFT: return L"Shift"; case VK_MBUTTON: return L"Колёсико"; case VK_XBUTTON1: return L"Мышь 4"; case VK_XBUTTON2: return L"Мышь 5"; }
    wchar_t b[32] = L"?"; UINT sc = MapVirtualKeyW(k, MAPVK_VK_TO_VSC); if (k >= VK_PRIOR && k <= VK_DELETE) sc |= 0x100; GetKeyNameTextW(sc << 16, b, 32); return b;
}
static void TabScreen(float x, float y, float w) {
    Row("cross", ico::Target, L"Прицел", L"Маленький крестик посередине экрана", V.crosshair, x, y, w, 70); Row("hud", ico::Compass, L"Компас и время", L"Стороны света, день, время и FPS вверху", V.hud, x, y + 80, w, 70);
    Row("note", ico::Note, L"Чёткий блокнот Кельвина", L"Команды крупным текстом вместо мелкого", V.note, x, y + 160, w, 70);
    y += 240; float sw = w - PAD * 2, left = x + PAD, one = y + 11; Card(x, y, w, 190); Slide("night", L"Ночное зрение (ночь и пещеры)", 0, 10, 1, V.night, V.night ? Num(L"%d%%", V.night * 10) : L"выключено", left, one, sw);
    Slide("color", L"Сочные цвета", 0, 10, 1, V.color, V.color ? Num(L"+%d%%", V.color * 4) : L"как в игре", left, one + 58, sw);
    int z = V.zoom ? V.zoom - 1 : 0; Slide("zoom", L"Зум, пока держишь клавишу", 0, 5, 1, z, z ? Num(L"×%d", z + 1) : L"выключено", left, one + 116, sw - 146); V.zoom = z ? z + 1 : 0;
    std::wstring name = g_waitKey ? L"нажми…" : KeyName(V.zoomKey); if (Press("zoom key", 0, name.c_str(), x + w - PAD - 124, one + 116 + 8.5f, 124, 34, g_waitKey)) g_waitKey = !g_waitKey;
}
static void TabStyle(float x, float y, float w) {
    Card(x, y, w, 176); TextMid(Bold + 17, x + PAD, y + 26, Solid(kText), L"Цвет меню и панелей"); float cell = (w - 28) / 8;
    for (int i = 0; i < kPaletteCount; i++) { float cx = x + 14 + cell * (i % 8 + 0.5f), cy = y + 66 + i / 8 * 58; std::string key = "theme" + std::to_string(i); if (Click(key, cx - cell / 2, cy - 20, cell, 56)) Y.palette = i;
        Swatch(i, cx, cy, 13, Y.palette == i, Hot(key, Over(cx - cell / 2, cy - 20, cell, 56))); TextCenter(14, cx, cy + 28, Solid(Y.palette == i ? kWhite : kMuted), kPalettes[i].name); }
    y += 186; Card(x, y, w, 146); TextMid(14, x + PAD, y + 22, Solid(kMuted), L"Движение цвета"); Pick("move", { L"Стоит", L"Перелив", L"Дышит" }, Y.move, x + 20, y + 36, w - 40, 32);
    float sw = (w - 64) / 2; Slide("dark", L"Плотность стекла", 0, 100, 5, Y.dark, Num(L"%d%%", Y.dark), x + 20, y + 84, sw); Slide("size", L"Размер меню", 80, 125, 5, Y.size, Num(L"%d%%", Y.size), x + 44 + sw, y + 84, sw);
    Row("snow", ico::Snow, L"Зимнее настроение", L"Снежинки в меню и снег по краям окна", Y.snow, x, y + 156, w);
}

static bool Caret() { return GetTickCount64() % 1000 < 550; }
static void OpenField(const std::wstring& field, const std::wstring& text) { g_field = field; g_text = text; g_done = false; }
static void Field(const char* id, const std::wstring& field, float x, float y, float w, float h, const wchar_t* hint) {
    std::string key = id; bool on = g_field == field, over = Over(x, y, w, h); if (!on && Click(key, x, y, w, h)) { OpenField(field, L""); on = true; } else if (on) g_stops.push_back({ key, x, y, w, h, false });
    float hot = Hot(key, over), cy = y + h / 2, line = Caps(15).cap / K; Round(x, y, w, h, h / 2, A(kNight, 110)); Rim(x, y, w, h, h / 2, 0.5f + 0.3f * hot); if (on) Border(x, y, w, h, h / 2, Solid(Acc(0.3f)), 1.8f);
    TextMid(15, x + 18, cy, Solid(on ? kWhite : kMuted), on ? g_text : hint); if (on && Caret()) Round(x + 20 + Width(15, g_text), cy - line / 2 - 4, 1.8f, line + 8, 0.9f, Solid(kWhite));
}
static bool Small(const std::string& key, wchar_t icon, float cx, float cy, Rgb c) {   // a round button
    float r = 16, hot = Hot(key, Over(cx - r, cy - r, r * 2, r * 2)); Disc(cx, cy, r, A(c, 46 + 70 * hot)); Rim(cx - r, cy - r, r * 2, r * 2, r, 0.5f + 0.4f * hot); IconAt(14, cx, cy, Solid(kWhite), icon); return Click(key, cx - r, cy - r, r * 2, r * 2);
}
static const int ROWS = 6;
static void TabConfigs(float x, float y, float w) {
    float bh = 42, gap = 10, rh = 50, left = x + PAD, by = y + 44; Card(x, y, w, 106); TextMid(Bold + 17, left, y + 25, Solid(kText), L"Сохранить то, что настроено сейчас");
    Field("new", L"new", left, by, w - PAD * 2 - 160, bh, L"Нажми и напиши название"); bool typed = g_field == L"new";
    if (Press("config save", ico::Disk, L"Сохранить", x + w - PAD - 150, by, 150, bh, true) || (typed && g_done)) { ConfigSave(typed ? g_text : L"", S, V, Y, false); g_field.clear(); g_from = 0; for (int i = 0; i < (int)g_configs.size(); i++) if (g_configs[i] == g_configName) g_from = i; }
    y += 116; Card(x, y, w, 24 + ROWS * rh); int count = (int)g_configs.size(); g_from = (std::max)(0, (std::min)(g_from, count - ROWS)); float mid = y + 12 + ROWS * rh / 2;
    if (!count) { TextCenter(Bold + 17, x + w / 2, mid - 26, Solid(kText), L"Пока ничего не сохранено"); TextCenter(14, x + w / 2, mid, Solid(kMuted), L"Настрой всё под себя, напиши название и нажми «Сохранить»."); TextCenter(14, x + w / 2, mid + 22, Solid(kMuted), L"Файл конфига можно отдать другу: он кладёт его в свою папку configs."); }
    for (int i = 0; i < ROWS && g_from + i < count; i++) {
        std::wstring name = g_configs[g_from + i], field = L"name " + name; std::string n = std::to_string(i); float h = rh - 6, ry = y + 15 + i * rh, cy = ry + h / 2, rx = left, bin = x + w - PAD - 16 - (count > ROWS ? 44 : 0), pen = bin - 38, disk = pen - 38, room = disk - 28 - rx;
        if (g_field == field) {
            Field(("config" + n).c_str(), field, rx, ry, room, h, L""); if (g_done || (g_clicked && !Over(rx, ry, room, h))) { std::wstring to = g_text; g_field.clear(); ConfigRename(name, to); g_clicked = false; break; }   // Enter or a click elsewhere keeps the new name
        } else {
            bool mine = g_configName == name; std::string key = "config" + n; if (Click(key, rx, ry, room, h)) { ConfigLoad(name, S, V, Y); g_sure.clear(); g_over.clear(); break; }
            float on = Anim("mine " + key, mine ? 1.f : 0.f), hot = Hot(key, Over(rx, ry, room, h)); Round(rx, ry, room, h, h / 2, A(kWhite, 12 + 26 * hot)); Candy(rx, ry, room, h, h / 2, on); Rgb c = Mix(kText, Dark(), on);
            const wchar_t* state = g_sure == name ? L"Удалить? Нажми ещё раз" : g_over == name ? L"Перезаписать? Нажми ещё раз" : mine ? L"Загружен" : hot > 0.5f ? L"Загрузить" : L"";
            IconAt(16, rx + 24, cy, Solid(c), ico::Sliders); TextMid(Bold + 15, rx + 46, cy, Solid(c), Fit(Bold + 15, name, room - 76 - Width(14, state))); TextRight(14, rx + room - 18, cy, Solid(mine ? c : g_sure == name ? Rgb{ 255, 120, 110 } : g_over == name ? Rgb{ 255, 206, 90 } : c), state);
        }
        if (Small("disk" + n, ico::Disk, disk, cy, g_over == name ? Rgb{ 255, 176, 58 } : kWhite)) { g_sure.clear(); if (g_over != name) g_over = name; else { g_over.clear(); ConfigSave(name, S, V, Y, true); break; } }
        if (Small("pen" + n, ico::Pen, pen, cy, kWhite)) { g_sure.clear(); g_over.clear(); OpenField(field, name); }
        if (Small("bin" + n, ico::Bin, bin, cy, g_sure == name ? Rgb{ 255, 60, 60 } : kWhite)) { g_over.clear(); if (g_sure != name) g_sure = name; else { g_sure.clear(); ConfigDelete(name); break; } }
    }
    if (count > ROWS) for (int i = 0; i < 2; i++) if (Small(i ? "config down" : "config up", i ? ico::Down : ico::Up, x + w - PAD - 16, y + 15 + (i ? ROWS - 1 : 0) * rh + (rh - 6) / 2, kWhite)) g_from = (std::max)(0, (std::min)(count - ROWS, g_from + (i ? ROWS : -ROWS)));
    y += 34 + ROWS * rh; float bw = (w - gap * 2) / 3; if (Press("config folder", ico::Folder, L"Открыть папку", x, y, bw, bh, false)) ConfigFolder();
    if (Press("config scan", ico::Again, L"Обновить", x + bw + gap, y, bw, bh, false)) { g_configNote.clear(); ConfigScan(); }
    TextMid(14, x + (bw + gap) * 2 + 6, y + bh / 2, Solid(Mix(Acc(0.2f), kWhite, 0.2f)), Fit(14, g_configNote, bw - 10));
}

// ---- Window ----
static float Bump(float t) { return 0.5f + 0.27f * sinf(t * 1.7f + 1) + 0.23f * sinf(t * 4.1f); }
static float Arc(float dx, float w, float r) { dx = (std::min)(dx, w - dx); return dx >= r ? 0 : r - sqrtf((std::max)(0.f, r * r - (r - dx) * (r - dx))); }   // how far the rounded edge steps back
static void Base() {   // everything that stays still: kept as a ready picture
    memset(px, 0, (size_t)W * H * 4); float before = Alpha, d = Y.dark / 50.f, r = 44; Alpha = 1; auto mixed = [](float t, float s) { return Mix(kNight, Accent(Y.palette, t), s); };
    Shadow(0, 0, WIN_W, WIN_H, r, 60, 22, A(kBlack, 120)); Glass(0, 0, WIN_W, WIN_H, r, 34, g_x, g_y);
    Round(0, 0, WIN_W, WIN_H, r, A(mixed(0, 0.34f), 112 * d), A(mixed(1, 0.12f), 124 * d), A(mixed(1, 0.42f), 128 * d), A(kNight, 136 * d)); Rim(0, 0, WIN_W, WIN_H, r, 1);
    if (Y.snow) {
        Snow(r * 0.3f, WIN_W - r * 0.3f, { 244, 249, 255 }, 215, { 186, 208, 242 }, 150, [&](float x, float& t, float& e) { float q = (x - r * 0.3f) / (WIN_W - r * 0.6f) * 70; e = WIN_H - Arc(x, WIN_W, r) - 1; t = e - (5 + 11 * Bump(x / 70)) * sqrtf((std::min)(1.f, (std::max)(0.f, (std::min)(q, 70 - q)) / 8)); });
        float from = r * 0.35f, span = WIN_W - from * 2; Snow(from, WIN_W - from, kWhite, 250, { 198, 218, 246 }, 240, [&](float x, float& t, float& e) { float q = Clamp((x - from) / span), end = sqrtf((std::min)(1.f, (std::min)(q, 1 - q) * 7)), edge = Arc(x, WIN_W, r), h = 13 * end * (0.45f + 0.75f * Bump(x / 26)); t = edge - h; e = edge + h * (0.25f + 0.55f * Bump(x / 11 + 3)); });
    }
    RoundV(12, 12, 200, WIN_H - 24, 33, A(kWhite, 24), A(kWhite, 10)); Rim(12, 12, 200, WIN_H - 24, 33, 0.5f);
    g_back.assign(px, px + (size_t)W * H); Alpha = before; g_base = false;
}
static const struct { const wchar_t* name; const wchar_t* about; wchar_t icon; void (*paint)(float, float, float); } kTabs[] = {
    { L"Режимы", L"Готовый набор или подбор именно под твой ПК", ico::Rocket, TabModes }, { L"Качество", L"Сколько деталей отдать за FPS", ico::Image, TabQuality }, { L"Убрать лишнее", L"Включённое пропадает из игры, и лес меньше лагает", ico::Broom, TabClean },
    { L"Метки", L"Видны сквозь стены и деревья, только тебе", ico::Pin, TabMarks }, { L"Экран", L"Прицел, компас, ночное зрение и зум", ico::Eye, TabScreen }, { L"Стиль меню", L"Цвет, стекло, снег и размер", ico::Palette, TabStyle }, { L"Конфиги", L"Твои наборы настроек. Текущие сохраняются сами", ico::Folder, TabConfigs } };
static const int TABS = sizeof kTabs / sizeof *kTabs, STYLE = 5, CONFIGS = 6;
static void OpenTab(int i) { if (i != g_tab) { g_tab = i; g_appear = 0; g_waitKey = false; g_field.clear(); g_sure.clear(); g_over.clear(); g_configNote.clear(); if (i == CONFIGS) ConfigScan(); } }
static void Sidebar() {
    float x = 12, y = 12, w = 200; Glow(x + 48, y + 46, 46, A(Acc(0.4f), 60));
    Pair(Bold + 22, 15, x + 98, 59, 24, Solid(kWhite), L"SOTF", Solid(Mix(Acc(0), kWhite, 0.35f)), L"Visual");   // 59: the middle of the logo
    float top = 112, step = 55, tx = x + 12, tw = w - 24, th = 46; Candy(tx, top + Anim("tab", (float)g_tab) * step, tw, th, th / 2, 1);   // the drop moves to the chosen tab
    for (int i = 0; i < TABS; i++) {
        float ty = top + i * step; std::string key = "tab" + std::to_string(i); if (Click(key, tx, ty, tw, th)) OpenTab(i); bool on = g_tab == i; float hot = Hot(key, !on && Over(tx, ty, tw, th)); if (hot > 0.01f) Round(tx, ty, tw, th, th / 2, A(kWhite, 34 * hot));
        Ink c = Solid(on ? Dark() : Mix(kMuted, kWhite, hot)); IconAt(16, tx + 25, ty + th / 2, c, kTabs[i].icon); TextMid(on ? Bold + 15 : 15, tx + 47, ty + th / 2, c, kTabs[i].name);
    }
    float ly = 536, sx = x + w / 2 - 72; std::wstring name = std::wstring(L"Цвет: ") + kPalettes[Y.palette].name; float more = Hot("colors", Over(x, ly - 6, w, 26)); if (g_clicked && Over(x, ly - 6, w, 26)) OpenTab(STYLE);
    TextCenter(14, x + w / 2, ly + 8, Solid(Mix(kMuted, kWhite, more)), name);
    for (int q = 0; q < 5; q++, sx += 36) { int i = q == 4 && Y.palette > 4 ? Y.palette : q; bool over = Over(sx - 16, 582 - 16, 32, 32); if (g_clicked && over) Y.palette = i; Swatch(i, sx, 582, 11, Y.palette == i, Hot("quick" + std::to_string(q), over)); }
}
static void Alive() {   // what moves by itself: the logo and 60 snowflakes. Drawn over the still picture, so an idle menu costs next to nothing
    if (g_logo) { float lh = 84, lw = lh * g_logo->GetWidth() / g_logo->GetHeight(), bob = Y.snow || Y.move ? 1.5f * sinf((float)fmod(g_now, 6000) * 1.6f) : 0; gfx->DrawImage(g_logo, Gdiplus::RectF((62 - lw / 2 + OX) * K, (59 - lh / 2 + bob + OY) * K, lw * K, lh * K)); }
    if (Y.snow) for (int i = 0; i < 60; i++) {
        float speed = 16.f + i * 37 % 26, size = 1 + i * 13 % 17 / 8.f, dx = fmodf(i * 97.3f + 14 * sinf((float)fmod(g_now, 6000) * 0.7f + i) + WIN_W, WIN_W), dy = (float)fmod(i * 61.7 + g_now * speed, WIN_H);
        if (dy < Arc(dx, WIN_W, 44) + 4 || dy > WIN_H - Arc(dx, WIN_W, 44) - 4 || (dx < 110 && dy < 106)) continue; float a = 70.f + i * 29 % 90;
        Edge(Place(dx - size, dy - size, size * 2, size * 2, size, 1), 1e6f, 0.5f, [&](UINT* p, int, int, float d, float, float) {   // falls behind letters, icons and switches
            size_t n = p - px; UINT u = g_still[n], v = g_back[n]; int diff = 0; for (int b = 0; b < 24; b += 8) diff += abs((int)(u >> b & 255) - (int)(v >> b & 255)); float q = Clamp((130.f - diff) / 60); if (q > 0) Dot(p, A(kWhite, a).c, q * (std::min)(1.f, 0.5f - d)); });
    }
}
static void Paint() {
    g_stops.clear(); g_moving = false; OX = OY = MARGIN; if (g_base) Base(); memcpy(px, g_back.data(), (size_t)W * H * 4);
    float hot = Hot("close", Over(WIN_W - 64, 22, 42, 42)), cx = WIN_W - 43; Round(cx - 21, 22, 42, 42, 21, A(kWhite, 26 + 40 * hot)); Rim(cx - 21, 22, 42, 42, 21, 0.6f + 0.4f * hot); IconAt(16, cx, 43, A(kWhite, 215 + 40 * hot), ico::Close);
    if (G.ready && G.fps > 0) { std::wstring f = Num(L"%d FPS", (int)(G.fps + 0.5f)); float fw = Width(Bold + 17, f) + 30; Round(cx - 33 - fw, 25, fw, 36, 18, A(kWhite, 22)); Rim(cx - 33 - fw, 25, fw, 36, 18, 0.4f); TextMid(Bold + 17, cx - 18 - fw, 43, Solid(Mix(Acc(0), kWhite, 0.3f)), f); }
    Sidebar(); g_appear += (1 - g_appear) * (std::min)(1.f, g_dt * 11); if (g_appear > 0.995f) g_appear = 1; else g_moving = true;
    bool warn = !G.ready || G.safeMode || g_waitKey; TextMid(Bold + 34, SIDE + 4, 43, Solid(kWhite), kTabs[g_tab].name);   // the same line as the FPS and the cross
    TextMid(15, SIDE + 6, 75, warn ? Solid(Mix(Acc(0), kWhite, 0.2f)) : A(kWhite, 215), g_waitKey ? L"Нажми клавишу для зума. Esc: отменить" : !G.ready ? L"Игра ещё загружается…" : G.safeMode ? L"Прошлый запуск оборвался, поэтому всё выключено" : kTabs[g_tab].about);
    Alpha = g_appear; OY = MARGIN + (1 - g_appear) * 16; kTabs[g_tab].paint(SIDE, HEAD, WIN_W - SIDE - 22); Alpha = 1; OY = MARGIN;
    for (const Stop& s : g_stops) if (s.key == g_focus) Border(s.x - 2, s.y - 2, s.w + 4, s.h + 4, (std::min)(s.h / 2 + 2, 24.f), Solid(kWhite), 1.8f);
    if (Y.move) g_moving = true; g_still.assign(px, px + (size_t)W * H); Alive();
}
static float Scale() {
    RECT r; GetWindowRect(g_owner, &r); float h = float(r.bottom - r.top), k = (std::max)(0.8f, h / 1080) * Y.size / 100, fit = (std::min)(h * 0.97f / (WIN_H + 20), (r.right - r.left) * 0.98f / WIN_W); return (std::max)(0.55f, (std::min)(k, fit));
}
static void Show() {   // hands the finished picture to Windows
    POINT at{ g_x, g_y + (int)((1 - g_fade) * 18 * K) }, from{}; SIZE sz{ W, H }; BLENDFUNCTION b{ AC_SRC_OVER, 0, (BYTE)(255 * g_fade), AC_SRC_ALPHA }; UpdateLayeredWindow(g_wnd, nullptr, &at, &sz, dc, &from, 0, &b, ULW_ALPHA);
}
static void Render() {
    static LARGE_INTEGER fr, last; LARGE_INTEGER t; QueryPerformanceCounter(&t); if (!fr.QuadPart) QueryPerformanceFrequency(&fr); g_dt = last.QuadPart ? (std::min)(0.05f, float(t.QuadPart - last.QuadPart) / fr.QuadPart) : 0.016f; last = t; g_now += g_dt;
    { std::lock_guard<std::mutex> l(g_lock); S = g_settings; V = g_visuals; Y = g_style; G = g_status; } Settings s0 = S; Visuals v0 = V; Style y0 = Y;
    Paint(); g_dirty = false;
    bool sc = memcmp(&S, &s0, sizeof S) != 0, vc = memcmp(&V, &v0, sizeof V) != 0, yc = memcmp(&Y, &y0, sizeof Y) != 0;
    if (sc && S.mode == s0.mode) { Settings a = S, b = s0; a.boost = b.boost; a.noBlur = b.noBlur; if (memcmp(&a, &b, sizeof a)) S.mode = 3; }
    if (sc || vc || yc) { { std::lock_guard<std::mutex> l(g_lock); if (sc) g_settings = S; if (vc) g_visuals = V; if (yc) g_style = Y; } MenuSettingsChanged(); g_dirty = true; if (yc) g_base = true; }
}
static void Resize() {   // a new size keeps the middle of the menu in place
    float k = Scale(); int cx = g_x + W / 2, cy = g_y + H / 2; if (k == K && px) return; if (!Open(k, WIN_W + MARGIN * 2, WIN_H + MARGIN + BELOW)) return; g_x = cx - W / 2; g_y = cy - H / 2; g_base = true; g_dirty = true;
}
static void Quit() { if (!g_shown) return; g_shown = false; g_active.clear(); g_field.clear(); g_sure.clear(); g_over.clear(); g_waitKey = g_dragging = g_down = false; if (GetCapture() == g_wnd) ReleaseCapture(); SetWindowLongPtrW(g_wnd, GWL_EXSTYLE, GetWindowLongPtrW(g_wnd, GWL_EXSTYLE) | WS_EX_TRANSPARENT); MenuClosed(g_owner); }
// Called all the time by the mod's thread; paints only when something changes.
void MenuFrame() {
    static ULONGLONG at; if (g_broken || !px || (!g_shown && g_fade <= 0)) return; ULONGLONG now = GetTickCount64(); bool fading = g_fade != (g_shown ? 1.f : 0.f);
    if (!g_field.empty()) { static bool blink; bool b = Caret(); if (b != blink) { blink = b; g_dirty = true; } if (!g_shown) g_field.clear(); }
    bool full = g_dirty || g_moving || fading; if (!full && !(Y.snow && now - at >= 40)) return; if (now - at < (g_active.empty() && !g_dragging && Y.move && !g_dirty ? 40u : 12u)) return;
    try {
        if (!full) { g_now += (now - at) / 1000.0; at = now; memcpy(px, g_still.data(), (size_t)W * H * 4); Alive(); Show(); return; }
        at = now;
        if (g_active != "size") Resize();
        Render(); if (fading) { g_fade += g_shown ? g_dt * 7 : -g_dt * 9; g_fade = Clamp(g_fade); if (!g_shown && g_fade < 0.03f) { g_fade = 0; ShowWindow(g_wnd, SW_HIDE); return; } if (g_fade > 0.98f && g_shown) g_fade = 1; }
        Show();
    } catch (...) { g_broken = true; Log("menu stopped after an error"); Quit(); g_fade = 0; ShowWindow(g_wnd, SW_HIDE); }
}
static void TakeKey(int k) { g_waitKey = false; { std::lock_guard<std::mutex> l(g_lock); g_visuals.zoomKey = k; } MenuSettingsChanged(); g_dirty = true; }
static void Now() { try { Render(); } catch (...) { g_broken = true; Log("menu stopped after an error"); } g_clicked = g_done = false; g_press.clear(); g_step = 0; g_dirty = true; }
static void Move(int d) {
    if (g_stops.empty()) return; int n = (int)g_stops.size(), i = -1; for (int q = 0; q < n; q++) if (g_stops[q].key == g_focus) i = q; if (i < 0) for (int q = 0; q < n; q++) if (g_stops[q].key == "tab" + std::to_string(g_tab)) i = q - d;
    g_focus = g_stops[((i + d) % n + n) % n].key; g_dirty = true;
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP) { g_mx = GET_X_LPARAM(l) / K - MARGIN; g_my = GET_Y_LPARAM(l) / K - MARGIN; g_dirty = true; }
    switch (m) {
    case WM_SETCURSOR: SetCursor(g_cursor ? g_cursor : LoadCursor(nullptr, IDC_ARROW)); return TRUE;
    case WM_MOUSEMOVE:
        if (g_dragging) { POINT p; GetCursorPos(&p); g_x += p.x - g_grab.x; g_y += p.y - g_grab.y; g_grab = p; g_base = true; }
        { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: if (!g_down) { g_mx = g_my = -1000; g_dirty = true; } return 0;
    case WM_LBUTTONDOWN:
        if (!g_shown) return 0; g_focus.clear(); g_down = true; SetCapture(h);
        if (g_mx >= WIN_W - 64 && g_mx < WIN_W - 22 && g_my >= 22 && g_my < 64) { ReleaseCapture(); g_down = false; MenuToggle(g_owner); return 0; }
        if (g_my >= 0 && g_my < 92 && g_mx >= 0 && g_mx < WIN_W) { g_dragging = true; GetCursorPos(&g_grab); return 0; }
        g_clicked = true; Now(); return 0;
    case WM_LBUTTONUP: case WM_CAPTURECHANGED: if (g_down) { g_down = g_dragging = false; g_active.clear(); if (m == WM_LBUTTONUP) ReleaseCapture(); g_dirty = true; } return 0;
    case WM_MBUTTONDOWN: if (g_waitKey) TakeKey(VK_MBUTTON); return 0;
    case WM_XBUTTONDOWN: if (g_waitKey) TakeKey(HIWORD(w) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2); return TRUE;
    case WM_SYSKEYDOWN: if (g_waitKey) { TakeKey((int)w); return 0; } break;
    case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_KEYMENU) return 0; break;   // a lone Alt must not start menu mode
    case WM_KEYDOWN:
        if (!g_shown) return 0;
        if (g_waitKey) { if (w == VK_ESCAPE) { g_waitKey = false; g_dirty = true; } else if (!(GetKeyState(VK_RSHIFT) < 0)) TakeKey((int)w); return 0; }
        if (!g_field.empty()) { if (w == VK_ESCAPE) { g_field.clear(); g_dirty = true; } else if (w == VK_RETURN) { g_done = true; Now(); } return 0; }
        if (w == VK_ESCAPE) { MenuToggle(g_owner); return 0; }
        if (w == VK_DOWN || w == VK_TAB) Move(1); else if (w == VK_UP) Move(-1);
        else if (w == VK_LEFT || w == VK_RIGHT) { bool s = false; for (auto& q : g_stops) if (q.key == g_focus) s = q.slider; if (s) { g_step = w == VK_RIGHT ? 1 : -1; Now(); } else Move(w == VK_RIGHT ? 1 : -1); }
        else if ((w == VK_RETURN || w == VK_SPACE) && !g_focus.empty()) { g_press = g_focus; Now(); }
        return 0;
    case WM_CHAR:
        if (g_field.empty() || !g_shown) return 0; if (w == 8) { if (!g_text.empty()) g_text.pop_back(); } else if (ConfigLetter((wchar_t)w) && g_text.size() < 28 && !(w == L' ' && g_text.empty())) g_text += (wchar_t)w; g_dirty = true; return 0;
    case WM_MOUSEWHEEL: if (g_shown && g_tab == CONFIGS && g_field.empty()) { g_from += GET_WHEEL_DELTA_WPARAM(w) < 0 ? 1 : -1; g_sure.clear(); g_over.clear(); g_dirty = true; } return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) Quit(); return 0;
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---- Life ----
static HGLOBAL Resource(int id, void** data, DWORD* size) { HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(id), RT_RCDATA); HGLOBAL h = r ? LoadResource(g_inst, r) : nullptr; *data = h ? LockResource(h) : nullptr; *size = r ? SizeofResource(g_inst, r) : 0; return h; }
static void MakeCursor(float k) {   // the same arrow the other menus draw, as a real Windows cursor so it never lags
    if (g_cursor) { DestroyCursor(g_cursor); g_cursor = nullptr; } int n = 40; Gdiplus::Bitmap b(n, n, PixelFormat32bppARGB); { Gdiplus::Graphics g(&b); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); g.TranslateTransform(4, 4); g.ScaleTransform(k, k);
        Gdiplus::PointF p[] = { { 0, 0 }, { 0, 20 }, { 5.2f, 15.4f }, { 14.6f, 14.6f } }; Rgb a = Accent(Y.palette, 0.5f); for (int i = 4; i > 0; i--) { Gdiplus::Pen glow(Gdiplus::Color(26, (BYTE)a.r, (BYTE)a.g, (BYTE)a.b), i * 2.2f); glow.SetLineJoin(Gdiplus::LineJoinRound); g.DrawPolygon(&glow, p, 4); }
        Gdiplus::SolidBrush f(Gdiplus::Color(255, 255, 255, 255)); g.FillPolygon(&f, p, 4); Gdiplus::Pen e(Gdiplus::Color(255, 13, 14, 18), 1.6f); e.SetLineJoin(Gdiplus::LineJoinRound); g.DrawPolygon(&e, p, 4); }
    HICON ic = nullptr; if (b.GetHICON(&ic) != Gdiplus::Ok) return; ICONINFO ii; GetIconInfo(ic, &ii); ii.fIcon = FALSE; ii.xHotspot = ii.yHotspot = 4; g_cursor = (HCURSOR)CreateIconIndirect(&ii); DeleteObject(ii.hbmColor); DeleteObject(ii.hbmMask); DestroyIcon(ic);
}
static ULONG_PTR g_gdip;
void MenuDestroy(HINSTANCE inst) {
    g_shown = false; g_fade = 0; if (g_wnd) DestroyWindow(g_wnd); g_wnd = nullptr; delete g_logo; g_logo = nullptr; Shutdown(); if (g_cursor) DestroyCursor(g_cursor); g_cursor = nullptr; g_back.clear(); g_anim.clear(); g_stops.clear();
    UnregisterClassW(L"SotfVisualMenu", inst); if (g_gdip) Gdiplus::GdiplusShutdown(g_gdip); g_gdip = 0;
}
void MenuCreate(HINSTANCE inst) {
    g_inst = inst; g_broken = false; Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&g_gdip, &in, nullptr); void* p; DWORD n;
    if (Resource(RES_ICONS, &p, &n), p) { icons = new Gdiplus::PrivateFontCollection; icons->AddMemoryFont(p, n); }
    if (Resource(RES_LOGO, &p, &n), p) if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n)) {   // scaled down once, so drawing it every frame is cheap
        memcpy(GlobalLock(h), p, n); GlobalUnlock(h); IStream* s = nullptr; if (SUCCEEDED(CreateStreamOnHGlobal(h, TRUE, &s))) { Gdiplus::Bitmap full(s); int lh = 168, lw = full.GetHeight() ? (int)(lh * full.GetWidth() / full.GetHeight()) : 0;
            if (lw) { g_logo = new Gdiplus::Bitmap(lw, lh, PixelFormat32bppPARGB); Gdiplus::Graphics g(g_logo); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality); g.DrawImage(&full, Gdiplus::RectF(0, 0, (float)lw, (float)lh)); } s->Release(); }
    }
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = L"SotfVisualMenu"; RegisterClassW(&c);
    g_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, c.lpszClassName, L"SOTF Visual", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, inst, nullptr);
}
HWND MenuWindow() { return g_wnd; }
bool MenuVisible() { return g_shown; }
bool MenuTyping() { return g_shown && !g_field.empty(); }
void MenuRefresh() { g_dirty = true; }
static bool Prepare(HWND game) {
    g_owner = game; { std::lock_guard<std::mutex> l(g_lock); Y = g_style; } RECT r; GetWindowRect(game, &r); if (!Open(Scale(), WIN_W + MARGIN * 2, WIN_H + MARGIN + BELOW)) return false;
    g_x = (r.left + r.right - (int)(WIN_W * K)) / 2 - (int)(MARGIN * K); g_y = (r.top + r.bottom - (int)(WIN_H * K)) / 2 - (int)(MARGIN * K); g_base = g_dirty = true; g_focus.clear(); g_mx = g_my = -1000; g_appear = 0; if (g_tab == CONFIGS) ConfigScan(); return true;
}
void MenuToggle(HWND game) {
    if (g_shown) { SetForegroundWindow(game); Quit(); return; }
    if (g_broken) return; RECT r; GetWindowRect(game, &r); if (g_fade <= 0) Capture(r);   // the picture behind the glass, taken before the menu covers it
    if (!Prepare(game)) return; MakeCursor((std::max)(1.f, K)); MenuOpened(game); SetWindowLongPtrW(g_wnd, GWL_EXSTYLE, GetWindowLongPtrW(g_wnd, GWL_EXSTYLE) & ~WS_EX_TRANSPARENT);
    g_shown = true; g_fade = (std::max)(g_fade, 0.05f); Now(); if (g_broken) { Quit(); return; } Show();
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); SetForegroundWindow(g_wnd); SetFocus(g_wnd);
    ClipCursor(nullptr); SetCursorPos(g_x + (int)((MARGIN + SIDE - 60) * K), g_y + (int)((MARGIN + 135) * K));
}
#ifdef MENU_TEST   // test.cpp paints single frames without a visible window
void MenuShot(HWND game, const UINT* picture, int w, int h, int tab, float mx, float my, bool click, std::vector<UINT>& out, int& ow, int& oh) {
    GetWindowRect(game, &shot); if (picture) SetPicture(picture, w, h); if (!px) { Prepare(game); g_shown = true; g_fade = 1; } if (tab >= 0) OpenTab(tab); g_mx = mx; g_my = my; g_clicked = click; Render(); g_clicked = false; for (int i = 0; i < 40; i++) { Sleep(12); Render(); } out.assign(px, px + (size_t)W * H); ow = W; oh = H;
}
double MenuCost(bool idle) { LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); for (int i = 0; i < 50; i++) if (idle) { memcpy(px, g_still.data(), (size_t)W * H * 4); Alive(); } else Render(); QueryPerformanceCounter(&b); return double(b.QuadPart - a.QuadPart) * 1000 / f.QuadPart / 50; }
#endif
