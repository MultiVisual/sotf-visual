// Measures in the player's own scene what every switch is really worth, and keeps only the ones that pay off.
// Each switch is compared off/on/off/on, so slow drifts (time of day, background programs) cancel out.
#include "common.h"
#include <algorithm>
#include <cmath>

struct Try { const wchar_t* name; void (*set)(Settings&); int settle; float need; bool upscaler; };   // need: smallest gain worth the loss in looks
static const Try kTries[] = {
    { L"эффекты", [](Settings& s) { s.noFx = 1; }, 500, 0.03f, false },
    { L"рельеф и модели", [](Settings& s) { s.lowModels = 1; }, 700, 0.03f, false },
    { L"облака", [](Settings& s) { s.noClouds = 1; }, 500, 0.03f, false },
    { L"трава", [](Settings& s) { s.noGrass = 1; }, 500, 0.03f, false },
    { L"тени", [](Settings& s) { s.noShadows = 1; }, 500, 0.04f, false },
    { L"листва деревьев", [](Settings& s) { s.noLeaves = 1; }, 900, 0.05f, false },
    { L"дальность 70%", [](Settings& s) { s.dist = 70; }, 2200, 0.03f, false },
    { L"дальность 45%", [](Settings& s) { s.dist = 45; }, 2200, 0.05f, false },
    { L"размытие текстур", [](Settings& s) { s.tex = 4; }, 3200, 0.05f, false },
    { L"разрешение 75%", [](Settings& s) { s.scale = 75; }, 600, 0.08f, true },
    { L"разрешение 50%", [](Settings& s) { s.scale = 50; }, 600, 0.10f, true },
};
static const int N = sizeof kTries / sizeof *kTries, SAMPLE = 1200;
static int g_i = -2, g_sub; static bool g_run, g_sampling; static ULONGLONG g_at, g_hideAt, g_lost;
static Settings g_saved, g_cur; static float g_t[4], g_before; static std::wstring g_report;

static void Say(const std::vector<std::wstring>& l) { std::lock_guard<std::mutex> k(g_lock); g_banner = l; }
static void Use(const Settings& s) { { std::lock_guard<std::mutex> l(g_lock); g_settings = s; } EnginePoke(); }
bool TuneRunning() { return g_run; }
std::wstring TuneReport() { std::lock_guard<std::mutex> l(g_lock); return g_report; }
void TuneStart() {
    if (g_run) return;
    { std::lock_guard<std::mutex> l(g_lock); g_saved = g_settings; g_report.clear(); }
    g_cur = Settings(); g_cur.mode = 3; g_cur.noRain = g_saved.noRain; g_cur.noBushes = g_saved.noBushes; g_cur.boost = g_saved.boost; g_cur.noBlur = g_saved.noBlur; g_cur.scale = 100;
    g_run = true; g_sampling = false; g_i = -2; g_sub = 0; g_at = GetTickCount64() + 1500; g_hideAt = g_lost = 0;
    Say({ L"Начинаю тест. Стой на месте и не двигай камеру.", L"Правый Shift: отменить" }); Log("tune: start");
}
void TuneStop(const wchar_t* why) {
    if (!g_run) return;
    g_run = false; OverlaySample(false); Use(g_saved); Say({ why }); g_hideAt = GetTickCount64() + 5000; Log("tune: cancelled");
}
static void Begin(int settle) { g_sampling = false; g_at = GetTickCount64() + settle; }
static void Finish(float after) {
    g_run = false; { std::lock_guard<std::mutex> l(g_lock); g_settings = g_cur; }
    MenuSettingsChanged(); wchar_t b[160]; swprintf_s(b, L"Готово: было %.0f FPS, стало %.0f FPS", 1000 / g_before, 1000 / after);
    std::wstring rest = L"Отключено только то, что дало прирост:"; bool any = false;
    { std::lock_guard<std::mutex> l(g_lock); any = !g_report.empty(); g_report = any ? rest + L" " + g_report : L"Ни одно отключение не дало прироста, поэтому графика осталась красивой."; rest = g_report; }
    Say({ b, rest }); g_hideAt = GetTickCount64() + 15000; Log("tune: done, %.1f ms -> %.1f ms", g_before, after);
}
void TuneStep(bool focused) {
    ULONGLONG now = GetTickCount64();
    if (!g_run) { if (g_hideAt && now > g_hideAt) { g_hideAt = 0; Say({}); } return; }
    if (!focused) {   // right after the menu closes Windows needs a moment to hand the focus back
        if (!g_lost) g_lost = now; if (now - g_lost > 3000) { TuneStop(L"Тест отменён: игра свёрнута или не в фокусе."); return; }
        if (g_sampling) { g_sampling = false; OverlaySample(false); } g_at = (std::max)(g_at, now + 600); return;
    }
    g_lost = 0;
    if (now < g_at) return;
    if (!g_sampling) { g_sampling = true; OverlaySample(true); g_at = now + SAMPLE; return; }
    float ms = OverlaySample(false); if (ms <= 0) { TuneStop(L"Тест отменён: нет кадров."); return; }
    if (g_i == -2) { g_before = ms; g_i = -1; Use(g_cur); Begin(3000); return; }        // the player's own settings first
    if (g_i == -1) { Log("tune: own settings %.1f ms, full quality %.1f ms", g_before, ms); g_i = 0; g_sub = 0; Begin(0); }
    else if (g_i >= N) { Finish(ms); return; }
    else {
        const Try& t = kTries[g_i]; g_t[g_sub++] = ms;
        if (g_sub < 4) { Settings s = g_cur; if (g_sub & 1) t.set(s); Use(s); Begin(t.settle); return; }
        float a = (g_t[0] + g_t[2]) / 2, b = (g_t[1] + g_t[3]) / 2, gain = (a - b) / a, noise = fabsf(g_t[0] - g_t[2]) / a;
        bool keep = gain > t.need && gain > noise * 0.6f;
        char nm[64]; WideCharToMultiByte(CP_UTF8, 0, t.name, -1, nm, 64, nullptr, nullptr); Log("tune: %s: %.1f -> %.1f ms, gain %.0f%%, noise %.0f%%: %s", nm, a, b, gain * 100, noise * 100, keep ? "kept" : "not worth it");
        if (keep) { t.set(g_cur); wchar_t w[80]; swprintf_s(w, L"%s%s +%.0f%%", g_report.empty() ? L"" : L", ", t.name, (a / b - 1) * 100); std::lock_guard<std::mutex> l(g_lock); g_report += w; }
        g_i++; g_sub = 0;
    }
    bool up; { std::lock_guard<std::mutex> l(g_lock); up = g_status.upscaler; }
    while (g_i < N && kTries[g_i].upscaler && !up) g_i++;
    if (g_i < N) { wchar_t w[96]; swprintf_s(w, L"Тест %d из %d: %s", g_i + 1, N, kTries[g_i].name); Say({ w, L"Стой на месте. Правый Shift: отменить" }); Use(g_cur); Begin(kTries[g_i].settle); }
    else { Say({ L"Последний замер…" }); Use(g_cur); Begin(2500); }
}
