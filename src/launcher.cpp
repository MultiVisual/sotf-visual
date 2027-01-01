// SotfVisual.exe: connects the mod to a game that is already running and takes it out again.
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include "assets.h"
#include "measure.h"
#include "brands.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <stdlib.h>
#include <stdio.h>
#include <string>
using namespace Gdiplus;

struct Game { HWND wnd = nullptr; DWORD pid = 0, tid = 0; };
static DWORD g_onlyPid;   // tests only
static BOOL CALLBACK Find(HWND h, LPARAM out) {
    wchar_t c[64]; if (!IsWindowVisible(h) || !GetClassNameW(h, c, 64) || wcscmp(c, L"UnityWndClass")) return TRUE;
    Game g; g.wnd = h; g.tid = GetWindowThreadProcessId(h, &g.pid); if (g_onlyPid && g.pid != g_onlyPid) return TRUE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, g.pid); if (!p) return TRUE;
    wchar_t e[MAX_PATH] = L""; DWORD n = MAX_PATH; QueryFullProcessImageNameW(p, 0, e, &n); CloseHandle(p);
    const wchar_t* s = wcsrchr(e, L'\\'); if (!s || _wcsicmp(s + 1, L"SonsOfTheForest.exe")) return TRUE;
    *(Game*)out = g; return FALSE;
}
static Game FindGame() { Game g; EnumWindows(Find, (LPARAM)&g); return g; }
static HANDLE Event(const wchar_t* what, DWORD pid) { wchar_t n[64]; swprintf_s(n, L"Local\\SonsOptimizer.%s.%lu", what, pid); return OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, n); }
static bool Exists(const wchar_t* what, DWORD pid) { HANDLE h = Event(what, pid); if (h) CloseHandle(h); return h != nullptr; }
static bool Ready(DWORD pid) { HANDLE h = Event(L"Ready", pid); bool r = h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0; if (h) CloseHandle(h); return r; }

static bool Mine(DWORD pid) { return Exists(L"v33", pid); }   // every version leaves its own mark
// %AppData%\\MultiVisuals\\SotfVisual\\, made if needed; empty when Windows gives no such folder.
static std::wstring DataFolder() {
    wchar_t d[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"APPDATA", d, MAX_PATH); if (!n || n > MAX_PATH - 80) return L"";
    std::wstring f = std::wstring(d) + L"\\MultiVisuals"; CreateDirectoryW(f.c_str(), nullptr); f += L"\\SotfVisual\\"; CreateDirectoryW(f.c_str(), nullptr); return f;
}
static bool Holds(const std::wstring& file, const void* data, DWORD size) {
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    std::string b(size + 1, 0); DWORD got = 0; bool same = ReadFile(h, &b[0], size + 1, &got, nullptr) && got == size && !memcmp(b.data(), data, size); CloseHandle(h); return same;
}
// Windows loads a hook only from a file, so the mod carried inside this program is written out first.
static std::wstring ModFile() {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(RES_DLL), RT_RCDATA); HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr; if (!g) return L"";
    const void* data = LockResource(g); DWORD size = SizeofResource(nullptr, r);
    std::wstring dir = DataFolder(); if (dir.empty()) { wchar_t t[MAX_PATH]; if (!GetTempPathW(MAX_PATH, t)) return L""; dir = t; }
    for (int i = 0; i < 5; i++) {   // a different build may still be loaded in a game and keep its file locked
        std::wstring f = dir + L"SotfVisual-3.3" + (i ? L"-" + std::to_wstring(i) : L"") + L".dll";
        if (Holds(f, data, size)) return f;
        HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) continue;
        DWORD put = 0; bool ok = WriteFile(h, data, size, &put, nullptr) && put == size; CloseHandle(h); if (ok) return f;
    }
    return L"";
}
// Up to 3.1 the settings lay next to the program; the mod looks for them in the data folder.
static void BringSettings() {
    std::wstring dir = DataFolder(); wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); wchar_t* s = wcsrchr(p, L'\\'); if (dir.empty() || !s) return; s[1] = 0;
    CopyFileW((std::wstring(p) + L"SotfVisual.ini").c_str(), (dir + L"SotfVisual.ini").c_str(), TRUE);
}
static std::wstring Clean();
static std::wstring Connect() {   // empty = fine
    Game g = FindGame(); if (!g.wnd) return L"Игра не запущена.";
    if (Exists(L"Unload", g.pid)) { if (Mine(g.pid)) return L""; std::wstring e = Clean(); if (!e.empty()) return e; Sleep(300); }   // an older version makes room first
    BringSettings(); std::wstring file = ModFile();
    HMODULE m = file.empty() ? nullptr : LoadLibraryW(file.c_str()); if (!m) return L"Не получилось распаковать мод. Возможно, его заблокировал антивирус.";
    HHOOK h = SetWindowsHookExW(WH_GETMESSAGE, (HOOKPROC)GetProcAddress(m, "SonsHook"), m, g.tid);
    DWORD err = GetLastError(); bool ok = false;
    if (h) {
        for (int i = 0; i < 200 && !(ok = Exists(L"Unload", g.pid)) && IsWindow(g.wnd); i++) { PostMessageW(g.wnd, WM_NULL, 0, 0); Sleep(50); }
        UnhookWindowsHookEx(h); PostMessageW(g.wnd, WM_NULL, 0, 0);
    }
    FreeLibrary(m);
    if (ok) return L"";
    return err == ERROR_ACCESS_DENIED ? L"Игра запущена от администратора. Запусти так же и эту программу." : L"Игра не отвечает. Подожди, пока она загрузится, и попробуй ещё раз.";
}
static std::wstring Clean() {
    Game g = FindGame(); if (!g.wnd) return L"";
    HANDLE h = Event(L"Unload", g.pid); if (!h) return L"";
    SetEvent(h); CloseHandle(h);
    for (int i = 0; i < 600; i++) { if (!Exists(L"Unload", g.pid)) return L""; Sleep(50); }
    return L"Игра занята загрузкой. Мод уберётся, как только она освободится.";
}

// ---- Links ----
static const wchar_t* const kDiscordUrl = L"https://discord.com/invite/PhByFpv6pc";
static const wchar_t* const kProfileUrl = L"https://github.com/MultiVisual";
static const wchar_t* const kRepoUrl = L"https://github.com/MultiVisual/sotf-visual";
static void Open(const wchar_t* url) { ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL); }
// The very first connect on this computer shows the Discord server and the profile, once. The mark is an empty file.
static void Welcome() {
    std::wstring f = DataFolder(); if (f.empty()) return; f += L"welcome";
    HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return;   // shown before
    CloseHandle(h); Open(kDiscordUrl); Open(kProfileUrl);
}

// ---- Window: a warm sunset behind a glass card, the same as in the other "Visual" programs ----
static const int W = 460, H = 424; static float K = 1; static HWND g_wnd; static Bitmap* g_logo;
static int g_hot, g_pressed, g_focus;   // 0 nothing, 1 the main button, 2 Discord, 3 GitHub
static ULONGLONG g_shownAt; static volatile LONG g_busy; static bool g_leaving; static std::wstring g_note; static int g_state = -1;   // 0 no game, 1 game found, 2 connecting, 3 connected, 4 another version is in the game
static const RectF kButton(40, 334, 380, 50), kDiscordButton(40, 285, 186, 39), kGitHubButton(234, 285, 186, 39); static const Color cSun(255, 255, 176, 58), cDusk(255, 255, 56, 124), cMuted(255, 196, 198, 205);

static void Round(GraphicsPath& p, float x, float y, float w, float h, float r) { float d = (std::min)(r * 2, (std::min)(w, h)); p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure(); }
static void Rim(Graphics& g, float x, float y, float w, float h, float r, int a) {   // brighter at the top left and the bottom right
    GraphicsPath p; Round(p, x + 0.5f, y + 0.5f, w - 1, h - 1, r); LinearGradientBrush b(RectF(x - 1, y - 1, w + 2, h + 2), Color(255, 255, 255, 255), Color(255, 255, 255, 255), 55.f, FALSE);
    Color c[] = { Color((BYTE)a, 255, 255, 255), Color((BYTE)(a / 6), 255, 255, 255), Color((BYTE)(a / 8), 255, 255, 255), Color((BYTE)(a / 2), 255, 255, 255) }; REAL at[] = { 0, 0.4f, 0.7f, 1 }; b.SetInterpolationColors(c, at, 4); Pen n(&b, 1.3f); g.DrawPath(&n, &p);
}
static void Light(Graphics& g, float x, float y, float r, Color c) { GraphicsPath p; p.AddEllipse(x - r, y - r, r * 2, r * 2); PathGradientBrush b(&p); b.SetCenterColor(c); Color none(0, c.GetR(), c.GetG(), c.GetB()); int n = 1; b.SetSurroundColors(&none, &n); b.SetBlendBellShape(1.f); g.FillPath(&b, &p); }
// Text stands with the middle of its capital letters on cy: the centre of the button, dot or logo it belongs to.
static FontFamily& Face() { static FontFamily a(L"Bahnschrift"), b(L"Segoe UI"); return a.IsAvailable() ? a : b; }
static CapLine Caps(float size) { static float s[8]; static CapLine c[8]; static int n; for (int i = 0; i < n; i++) if (s[i] == size) return c[i]; Font f(&Face(), size, FontStyleRegular, UnitPixel); CapLine r = MeasureCaps(f, size, K); r.mid /= K; r.cap /= K; if (n < 8) { s[n] = size; c[n++] = r; } return r; }
static float Wide(Graphics& g, const std::wstring& t, float size) { Font f(&Face(), size, FontStyleRegular, UnitPixel); RectF r; g.MeasureString(t.c_str(), -1, &f, PointF(0, 0), StringFormat::GenericTypographic(), &r); return r.Width; }
static void Write(Graphics& g, const std::wstring& t, float size, Color c, float x, float cy, bool center = false) {
    Font f(&Face(), size, FontStyleRegular, UnitPixel); SolidBrush b(c); if (center) x -= Wide(g, t, size) / 2; g.DrawString(t.c_str(), -1, &f, PointF(floorf(x * K + 0.5f) / K, floorf((cy - Caps(size).mid) * K + 0.5f) / K), StringFormat::GenericTypographic(), &b);
}
static void Lines(Graphics& g, const std::wstring& t, float size, Color c, float x, float cy, float w, float step) {
    std::wstring line; for (size_t a = 0; a < t.size();) { size_t b = t.find(L' ', a); if (b == std::wstring::npos) b = t.size(); std::wstring word = t.substr(a, b - a), next = line.empty() ? word : line + L" " + word; if (!line.empty() && Wide(g, next, size) > w) { Write(g, line, size, c, x, cy); cy += step; line = word; } else line = next; a = b + 1; } Write(g, line, size, c, x, cy);
}
static void Button(Graphics& g, const wchar_t* text, bool on, bool bright) {
    float in = g_pressed == 1 && on ? 2.f : 0.f, x = kButton.X + in, y = kButton.Y + in, w = kButton.Width - in * 2, h = kButton.Height - in * 2, r = h / 2;
    { GraphicsPath p; Round(p, x + 0.5f, y + 0.5f, w - 1, h - 1, r); Color a = !on ? Color(34, 255, 255, 255) : bright ? cSun : Color(56, 255, 255, 255), b = on && bright ? cDusk : a; LinearGradientBrush f(RectF(x - 1, y, w + 2, h), a, b, LinearGradientModeHorizontal); g.FillPath(&f, &p); }
    if (on) { GraphicsPath p; Round(p, x + r * 0.42f, y + 2, w - r * 0.84f, h * 0.46f, h * 0.23f); LinearGradientBrush f(RectF(x, y - 1, w, h * 0.5f + 4), Color(g_hot == 1 ? 120 : 76, 255, 255, 255), Color(6, 255, 255, 255), LinearGradientModeVertical); g.FillPath(&f, &p); }
    Rim(g, x, y, w, h, r, on ? 220 : 90); if (g_focus == 1 && on) { GraphicsPath p; Round(p, x + 5, y + 5, w - 10, h - 10, r); Pen n(Color(255, 255, 255, 255)); g.DrawPath(&n, &p); }
    Write(g, text, 19, !on ? Color(255, 150, 152, 160) : bright ? Color(255, 38, 18, 14) : Color(255, 250, 248, 244), x + w / 2, y + h / 2, true);
}
static void Mark(Graphics& g, const char* d, float x, float y, float size, Color c) {   // a 24 x 24 path, its box starting at x, y
    GraphicsPath p(FillModeWinding); const float k = size / 24; const char* s = d; PointF at, start; p.SetFillMode(FillModeAlternate);
    auto num = [&] { char* e; float v = strtof(s, &e); s = e; return v; };
    auto point = [&] { float a = num(), b = num(); return PointF(x + a * k, y + b * k); };
    while (*s) {
        char op = *s++;
        if (op == 'M') { p.StartFigure(); at = start = point(); }
        else if (op == 'L') { PointF to = point(); p.AddLine(at, to); at = to; }
        else if (op == 'C') { PointF a = point(), b = point(), to = point(); p.AddBezier(at, a, b, to); at = to; }
        else if (op == 'Z') { p.CloseFigure(); at = start; }
    }
    SolidBrush b(c); g.FillPath(&b, &p);
}
static void Link(Graphics& g, const RectF& box, int id, const wchar_t* text, const char* mark) {
    float in = g_pressed == id ? 2.f : 0.f, x = box.X + in, y = box.Y + in, w = box.Width - in * 2, h = box.Height - in * 2, r = h / 2;
    { GraphicsPath p; Round(p, x + 0.5f, y + 0.5f, w - 1, h - 1, r); bool hot = g_hot == id, dc = id == 2; Color a = dc ? hot ? Color(255, 88, 101, 226) : Color(255, 65, 71, 162) : hot ? Color(255, 62, 66, 78) : Color(255, 47, 48, 58), b = dc ? hot ? Color(255, 66, 78, 192) : Color(255, 49, 56, 126) : hot ? Color(255, 50, 52, 62) : Color(255, 39, 38, 48);
      LinearGradientBrush f(RectF(x, y - 1, w, h + 2), a, b, LinearGradientModeVertical); g.FillPath(&f, &p); }
    Rim(g, x, y, w, h, r, g_hot == id ? 220 : 130); if (g_focus == id) { GraphicsPath p; Round(p, x + 5, y + 5, w - 10, h - 10, r); Pen n(Color(255, 255, 255, 255)); g.DrawPath(&n, &p); }
    const float icon = 20, gap = 9; float left = x + (w - icon - gap - Wide(g, text, 16)) / 2, cy = y + h / 2; Color c(255, 250, 248, 244);
    Mark(g, mark, left, cy - icon / 2, icon, c); Write(g, text, 16, c, left + icon + gap, cy);
}
static bool Enabled() { return !g_busy && g_state > 0 && g_state != 2; }
static void Paint(HDC dc) {
    Graphics g(dc); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); g.ScaleTransform(K, K); g.Clear(Color(255, 17, 18, 22));
    Light(g, W * 0.86f, H * 0.05f, W * 0.62f, Color(235, 255, 150, 48)); Light(g, W * 0.08f, H * 0.30f, W * 0.52f, Color(200, 238, 44, 96)); Light(g, W * 0.92f, H * 1.02f, W * 0.60f, Color(170, 240, 60, 72)); Light(g, W * 0.30f, H * 1.10f, W * 0.40f, Color(120, 255, 170, 60));
    float x = 18, y = 156, w = W - 36.f, h = H - 174.f, r = 34; for (int i = 6; i > 0; i--) { GraphicsPath p; Round(p, x - i, y - i + 3, w + i * 2, h + i * 2, r + i); SolidBrush b(Color(9, 0, 0, 0)); g.FillPath(&b, &p); }
    { GraphicsPath p; Round(p, x, y, w, h, r); LinearGradientBrush b(RectF(x, y - 1, w, h + 2), Color(158, 22, 22, 27), Color(188, 13, 14, 18), LinearGradientModeVertical); g.FillPath(&b, &p); } Rim(g, x, y, w, h, r, 210);
    if (g_logo) { g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(PixelOffsetModeHighQuality); g.DrawImage(g_logo, RectF(16, 6, 140.f * g_logo->GetWidth() / g_logo->GetHeight(), 140)); g.SetPixelOffsetMode(PixelOffsetModeDefault); }
    float gap = 36, first = 76 - (gap + (Caps(15).cap - Caps(32).cap) / 2) / 2;   // both lines as one block on the middle of the logo
    Write(g, L"SOTF Visual", 32, Color(255, 255, 255, 255), 176, first); Write(g, L"Визуалы для Sons Of The Forest, 3.3", 15, Color(255, 255, 238, 226), 176, first + gap);
    static const wchar_t* title[] = { L"Игра не запущена", L"Игра найдена", L"Подключаюсь…", L"Визуалы работают", L"В игре другая версия" };
    static const wchar_t* hint[] = { L"Запусти Sons Of The Forest, и кнопка станет активной.", L"Зайди в мир и нажми кнопку ниже. Перезапускать игру не нужно.", L"Подожди несколько секунд.", L"В игре коротко нажми правый Shift, откроется меню. Это окно можно закрыть, визуалы будут работать дальше.", L"Нажми кнопку, и вместо неё включится эта. Перезапускать игру не нужно." };
    int s = g_state < 0 ? 0 : g_state; SolidBrush d(s == 0 ? cMuted : s == 3 ? Color(255, 150, 214, 110) : cSun); g.FillEllipse(&d, 40.f, 180.5f, 11.f, 11.f);
    Write(g, title[s], 19, Color(255, 250, 248, 244), 62, 186); Lines(g, g_note.empty() ? hint[s] : g_note, 15, g_note.empty() ? cMuted : Color(255, 255, 150, 138), 40, 220, 380, 20);
    Button(g, g_busy ? g_leaving ? L"Вычищаю…" : L"Подключаю…" : s == 3 ? L"Вычистить мод из игры" : s == 4 ? L"Подключить эту версию" : L"Подключить к игре", Enabled(), s != 3);
    Link(g, kDiscordButton, 2, L"Discord", kDiscord); Link(g, kGitHubButton, 3, L"GitHub", kGitHub);
}
static DWORD WINAPI Work(void* clean) { std::wstring* r = new std::wstring(clean ? Clean() : Connect()); if (!clean && r->empty()) Welcome(); PostMessageW(g_wnd, WM_APP, 0, (LPARAM)r); return 0; }
static void Refresh() {
    static DWORD pid; Game g = FindGame(); if (g.pid != pid) { pid = g.pid; if (!g_busy && !g_note.empty()) { g_note.clear(); g_state = -1; } }
    int s = !g.wnd ? 0 : !Exists(L"Unload", g.pid) ? 1 : !Mine(g.pid) ? 4 : Ready(g.pid) ? 3 : 2; if (s != g_state) { g_state = s; InvalidateRect(g_wnd, nullptr, FALSE); }
}
static void Go() { if (!Enabled() || InterlockedExchange(&g_busy, 1)) return; g_note.clear(); g_leaving = g_state == 3; CloseHandle(CreateThread(nullptr, 0, Work, g_leaving ? (void*)1 : nullptr, 0, nullptr)); InvalidateRect(g_wnd, nullptr, FALSE); }
static int At(LPARAM l) {
    float x = GET_X_LPARAM(l) / K, y = GET_Y_LPARAM(l) / K;
    return kDiscordButton.Contains(x, y) ? 2 : kGitHubButton.Contains(x, y) ? 3 : Enabled() && kButton.Contains(x, y) ? 1 : 0;
}
static void Press(int id) { if (id == 1) Go(); else if (id == 2) Open(kDiscordUrl); else if (id == 3) { Open(kProfileUrl); Open(kRepoUrl); } }
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ o = SelectObject(mem, bm);
        Paint(mem); BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY); SelectObject(mem, o); DeleteObject(bm); DeleteDC(mem); EndPaint(h, &p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: Refresh(); return 0;
    case WM_APP: { auto r = (std::wstring*)l; g_note = *r; delete r; InterlockedExchange(&g_busy, 0); g_state = -1; Refresh(); return 0; }
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(nullptr, g_hot ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
    case WM_MOUSEMOVE: { int n = At(l); if (n != g_hot) { g_hot = n; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: g_hot = g_pressed = 0; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: g_focus = 0; g_pressed = GetTickCount64() - g_shownAt > 700 ? At(l) : 0; InvalidateRect(h, nullptr, FALSE); return 0;   // ignore a click meant for the game when the window has only just appeared
    case WM_LBUTTONUP: { int go = g_pressed && At(l) == g_pressed ? g_pressed : 0; g_pressed = 0; InvalidateRect(h, nullptr, FALSE); Press(go); return 0; }
    case WM_KEYDOWN: if (w == VK_ESCAPE) DestroyWindow(h); else if (w == VK_TAB) { g_focus = g_focus % 3 + 1; InvalidateRect(h, nullptr, FALSE); } else if ((w == VK_RETURN || w == VK_SPACE) && g_focus) Press(g_focus); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void LoadLogo(HINSTANCE inst) {
    HRSRC r = FindResourceW(inst, MAKEINTRESOURCEW(RES_LOGO), RT_RCDATA); HGLOBAL d = r ? LoadResource(inst, r) : nullptr; if (!d) return; DWORD n = SizeofResource(inst, r);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n); if (!h) return; memcpy(GlobalLock(h), LockResource(d), n); GlobalUnlock(h); IStream* s = nullptr; if (SUCCEEDED(CreateStreamOnHGlobal(h, TRUE, &s))) g_logo = new Bitmap(s);   // the picture needs the stream while it lives
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
#ifndef LAUNCHER_TEST
    if (__argc == 2) return 2;
    if (__argc > 2) {   // SotfVisual.exe connect|clean <process id>
        g_onlyPid = _wtoi(__wargv[2]); bool c = !wcscmp(__wargv[1], L"connect"); if (!g_onlyPid) return 2; return (c ? Connect() : Clean()).empty() ? 0 : 1;
    }
    CreateMutexW(nullptr, FALSE, L"Local\\SotfVisual.Window"); if (GetLastError() == ERROR_ALREADY_EXISTS) if (HWND o = FindWindowW(L"SotfVisualLauncher", nullptr)) { ShowWindow(o, SW_RESTORE); SetForegroundWindow(o); return 0; }
#endif
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR tok; GdiplusStartupInput in; GdiplusStartup(&tok, &in, nullptr); LoadLogo(inst); K = GetDpiForSystem() / 96.f; int w = (int)(W * K), h = (int)(H * K);
#ifdef LAUNCHER_TEST   // saves a picture of every state and shows nothing
    for (int i = 0; i < 5; i++) { g_state = i; g_hot = i == 1 ? 1 : i == 3 ? 2 : 0; Bitmap b(w, h, PixelFormat32bppRGB); { Graphics g(&b); HDC d = g.GetHDC(); Paint(d); g.ReleaseHDC(d); } CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png); wchar_t f[MAX_PATH]; swprintf_s(f, L"%s\\launcher%d.png", __wargv[1], i); b.Save(f, &png, nullptr); } return 0;
#endif
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = inst; c.lpszClassName = L"SotfVisualLauncher"; c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP)); RegisterClassW(&c);
    DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; RECT r{ 0, 0, w, h }; AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForSystem()); w = r.right - r.left; h = r.bottom - r.top;
    g_wnd = CreateWindowExW(0, c.lpszClassName, L"SOTF Visual", st, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    BOOL dark = TRUE; DwmSetWindowAttribute(g_wnd, 20 /* dark title bar */, &dark, sizeof dark); SendMessageW(g_wnd, WM_SETICON, ICON_SMALL, (LPARAM)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    SetTimer(g_wnd, 1, 700, nullptr); Refresh(); ShowWindow(g_wnd, SW_SHOW); g_shownAt = GetTickCount64();
    MSG m; while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
