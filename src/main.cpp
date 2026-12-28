#include "common.h"
#include <stdio.h>
#include <stdarg.h>
#include <time.h>

std::mutex g_lock;
Settings g_settings;
Visuals g_visuals;
Style g_style;
std::vector<std::wstring> g_banner;
HWND g_game;
GameStatus g_status;
static wchar_t g_ini[MAX_PATH], g_logPath[MAX_PATH];
static WNDPROC g_oldProc; static UINT g_msg;
static volatile LONG g_pending; static volatile bool g_ready;
static HINSTANCE g_inst; volatile LONG g_inside;
static volatile LONG g_started; static volatile bool g_cleaned, g_subclassed; static HANDLE g_evUnload, g_evReady, g_evVersion; static volatile ULONGLONG g_guardUntil;

void Log(const char* fmt, ...) {
    static std::mutex m; std::lock_guard<std::mutex> l(m);
    FILE* f = _wfopen(g_logPath, L"a"); if (!f) return;
    time_t t = time(nullptr); tm lt; localtime_s(&lt, &t);
    fprintf(f, "%02d:%02d:%02d ", lt.tm_hour, lt.tm_min, lt.tm_sec);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

static void IniSet(const wchar_t* sec, const wchar_t* key, int v) { wchar_t b[16]; swprintf_s(b, L"%d", v); WritePrivateProfileStringW(sec, key, b, g_ini); }
static void Load() {
    Settings s; Visuals v; Style y; ConfigRead(g_ini, s, v, y);
    if (GetPrivateProfileIntW(L"run", L"applying", 0, g_ini)) {   // the last start died while settings were being applied
        s = Settings(); s.noBlur = 0; v.enemies = v.animals = v.loot = v.caves = v.friends = v.crosshair = v.hud = v.note = v.night = v.color = v.zoom = 0;
        g_status.safeMode = true; IniSet(L"run", L"applying", 0);
        Log("previous start did not finish, starting with original graphics and no visuals");
    }
    g_settings = s; g_visuals = v; g_style = y;
}
static volatile ULONGLONG g_saveAt;   // a dragged slider changes many times a second, the file is written once it rests
static void Save() {
    Settings s; Visuals v; Style y; { std::lock_guard<std::mutex> l(g_lock); s = g_settings; v = g_visuals; y = g_style; } g_saveAt = 0;
    static bool told; if (!ConfigWrite(g_ini, s, v, y, g_guardUntil ? 1 : 0) && !told) { told = true; Log("settings could not be saved, error %lu", GetLastError()); }
}
void MenuSettingsChanged() {
    { std::lock_guard<std::mutex> l(g_lock); g_status.safeMode = false; }
    g_saveAt = GetTickCount64() + 500; if (g_game && g_ready) PostMessageW(g_game, g_msg, 0, 0);
}

// Runs inside the game's window procedure, so on Unity's main thread.
static void OnMainThread(WPARAM what) {
    static bool busy; if (busy) return;
    busy = true;
    try {
        if (!g_ready) {
            if (EngineInit(GetModuleHandleW(L"GameAssembly.dll"))) { g_ready = true; SetEvent(g_evReady); std::lock_guard<std::mutex> l(g_lock); g_status.ready = true; }
        } else if (what == 0) {
            Settings s; { std::lock_guard<std::mutex> l(g_lock); s = g_settings; }
            EngineTick(s);
        } else EngineMenu(what == 1);
    } catch (...) { static int n; if (n++ < 10) Log("exception on the main thread"); }
    busy = false;
}
static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l);
// Everything the mod changed goes back, on the main thread. Each step is independent: one failing must not skip the rest.
static void CleanUp(HWND h) {
    if (g_ready) {
        try { VisualsShutdown(); } catch (...) { Log("clean-up: visuals failed"); }
        try { EngineShutdown(); } catch (...) { Log("clean-up: settings failed"); }
    }
    g_ready = false;
    if ((WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC) == GameProc) { SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)g_oldProc); g_subclassed = false; }
    g_cleaned = true;
}
static LRESULT CALLBACK GameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Inside guard;
    if (m == g_msg && w == 3) { if (!g_cleaned) CleanUp(h); return 0; }
    if (m == g_msg) { if (w == 0) InterlockedExchange(&g_pending, 0); OnMainThread(w); return 0; }
    WNDPROC old = g_oldProc;
    if (m == WM_NCDESTROY) { SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)old); g_subclassed = false; g_game = nullptr; }
    return CallWindowProcW(old, h, m, w, l);
}
void RequestUnload() { SetEvent(g_evUnload); }
void EnginePoke() { if (g_game && g_ready) PostMessageW(g_game, g_msg, 0, 0); }
static volatile bool g_tuneAsked;
void RequestTune() { g_tuneAsked = true; }
void MenuOpened(HWND game) { DWORD_PTR r; if (g_ready) SendMessageTimeoutW(game, g_msg, 1, 0, SMTO_ABORTIFHUNG, 500, &r); }
void MenuClosed(HWND game) { if (g_ready) PostMessageW(game, g_msg, 2, 0); }

static BOOL CALLBACK FindGame(HWND h, LPARAM out) {
    DWORD pid; GetWindowThreadProcessId(h, &pid); wchar_t c[64];
    if (pid == GetCurrentProcessId() && IsWindowVisible(h) && GetClassNameW(h, c, 64) && !wcscmp(c, L"UnityWndClass")) { *(HWND*)out = h; return FALSE; }
    return TRUE;
}
// A short tap on right Shift. Keys already held (running with W) are fine, but a key pressed
// during the tap means the player is typing capital letters in chat, so that does nothing.
static bool ShiftTapped() {
    static bool down, clean, held[255]; static ULONGLONG at;
    bool now = GetAsyncKeyState(VK_RSHIFT) < 0;
    if (now && !down) { down = clean = true; at = GetTickCount64(); for (int k = 1; k < 255; k++) held[k] = GetAsyncKeyState(k) < 0; return false; }
    if (now && clean) for (int k = 1; k < 255; k++)
        if (k != VK_SHIFT && k != VK_RSHIFT && k != VK_LSHIFT && !held[k] && GetAsyncKeyState(k) < 0) { clean = false; break; }
    if (!now && down) { down = false; return clean && GetTickCount64() - at < 500; }
    return false;
}

static HANDLE NamedEvent(const wchar_t* what) { wchar_t n[64]; swprintf_s(n, L"Local\\SonsOptimizer.%s.%lu", what, GetCurrentProcessId()); return CreateEventW(nullptr, TRUE, FALSE, n); }
static ULONGLONG ProcessAgeMs() {
    FILETIME c, x, now; GetProcessTimes(GetCurrentProcess(), &c, &x, &x, &x); GetSystemTimeAsFileTime(&now);
    return (((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - ((ULONGLONG)c.dwHighDateTime << 32 | c.dwLowDateTime)) / 10000;
}
static void Attach(HWND game) {
    g_game = game;
    if (!g_subclassed) { g_oldProc = (WNDPROC)GetWindowLongPtrW(game, GWLP_WNDPROC); g_subclassed = true; SetWindowLongPtrW(game, GWLP_WNDPROC, (LONG_PTR)GameProc); }
    Log("attached to the game window");
}

static DWORD WINAPI ModThread(void*) {
    g_cleaned = false; g_pending = 0; Load(); Log("SOTF Visual 3.2 connected, mode %d", g_settings.mode);
    if (ProcessAgeMs() < 30000) WaitForSingleObject(g_evUnload, 4000);   // let a game that is just starting settle first
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_msg = RegisterWindowMessageW(L"SonsOptimizer.Tick");
    MenuCreate(g_inst); OverlayInstall();
    ULONGLONG lastTick = 0; bool guarded = false;
    while (WaitForSingleObject(g_evUnload, 0) != WAIT_OBJECT_0) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (!g_game && GetModuleHandleW(L"GameAssembly.dll")) { HWND w = nullptr; EnumWindows(FindGame, (LPARAM)&w); if (w) Attach(w); }
        ULONGLONG now = GetTickCount64();
        if (g_game && now - lastTick > (MenuVisible() ? 400u : 1000u) && !InterlockedCompareExchange(&g_pending, 1, 0)) {
            lastTick = now;
            if (!guarded) { guarded = true; if (g_settings.active() || g_visuals.any()) { IniSet(L"run", L"applying", 1); g_guardUntil = now + 15000; } }
            if (!PostMessageW(g_game, g_msg, 0, 0)) InterlockedExchange(&g_pending, 0);
            if (MenuVisible()) MenuRefresh();
        }
        if (g_guardUntil && now > g_guardUntil && !g_pending) { g_guardUntil = 0; IniSet(L"run", L"applying", 0); }
        HWND fg = GetForegroundWindow();
        bool tap = ShiftTapped();
        if (tap && TuneRunning()) TuneStop(L"Тест отменён, настройки возвращены.");
        else if (tap && g_game && (fg == g_game || fg == MenuWindow()) && !MenuTyping()) MenuToggle(g_game);
        if (g_tuneAsked && g_ready) { g_tuneAsked = false; if (MenuVisible()) MenuToggle(g_game); TuneStart(); }
        TuneStep(GetForegroundWindow() == g_game);
        if (g_saveAt && now > g_saveAt) Save();
        MenuFrame();
        if (g_ready) { bool b; { std::lock_guard<std::mutex> l(g_lock); b = g_settings.boost != 0; } BoostSet(b); }
        MsgWaitForMultipleObjects(1, &g_evUnload, FALSE, 12, QS_ALLINPUT);
    }

    // ---- Leaving: undo everything on the game's main thread, then the drawing, then the module itself ----
    Log("disconnecting"); TuneStop(L""); BoostSet(false); if (g_saveAt) Save();
    if (MenuVisible()) MenuToggle(g_game);
    ULONGLONG asked = 0;
    while (g_game && !g_cleaned) {   // the main thread can be busy loading, so wait as long as it takes
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (GetTickCount64() - asked > 1000) { asked = GetTickCount64(); PostMessageW(g_game, g_msg, 3, 0); }
        Sleep(15);
    }
    bool free = OverlayRemove() && !g_subclassed;
    MenuDestroy(g_inst);
    if (g_guardUntil) { g_guardUntil = 0; IniSet(L"run", L"applying", 0); }
    for (int i = 0; i < 500 && g_inside; i++) Sleep(10);
    if (g_inside) free = false;
    Sleep(300);   // the last few instructions after the counter drops
    Log(free ? "removed from the game completely" : "switched off; another overlay is hooked on top, so the idle module stays until the game closes");
    g_game = nullptr; CloseHandle(g_evReady); CloseHandle(g_evVersion); CloseHandle(g_evUnload); InterlockedExchange(&g_started, 0);
    if (free) FreeLibraryAndExitThread(g_inst, 0);
    return 0;
}

// The launcher installs this as an ordinary Windows message hook on the game's main thread; Windows itself loads the DLL there.
extern "C" __declspec(dllexport) LRESULT CALLBACK SonsHook(int code, WPARAM w, LPARAM l) {
    Inside guard;
    if (g_logPath[0] && !InterlockedCompareExchange(&g_started, 1, 0)) {
        HMODULE self;   // every session holds the module once and releases only its own hold, so reconnecting right away is safe
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&SonsHook, &self);
        g_evUnload = NamedEvent(L"Unload"); g_evReady = NamedEvent(L"Ready"); g_evVersion = NamedEvent(L"v32");
        if (HANDLE t = CreateThread(nullptr, 0, ModThread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return CallNextHookEx(nullptr, code, w, l);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, void*) {
    if (why == DLL_PROCESS_DETACH && g_guardUntil) IniSet(L"run", L"applying", 0);   // normal exit, not a crash
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    g_inst = inst;
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    wchar_t* slash = wcsrchr(p, L'\\');
    if (!slash || _wcsicmp(slash + 1, L"SonsOfTheForest.exe")) return TRUE;   // loaded by the launcher itself: do nothing
    GetModuleFileNameW(inst, p, MAX_PATH); slash = wcsrchr(p, L'\\'); slash[1] = 0; std::wstring here = p; wchar_t data[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"APPDATA", data, MAX_PATH);
    if (n && n < MAX_PATH - 60) { g_folder = std::wstring(data) + L"\\MultiVisuals"; CreateDirectoryW(g_folder.c_str(), nullptr); g_folder += L"\\SotfVisual\\"; CreateDirectoryW(g_folder.c_str(), nullptr); }
    if (g_folder.empty() || GetFileAttributesW(g_folder.c_str()) == INVALID_FILE_ATTRIBUTES) g_folder = here;   // no such folder on this computer: stay next to the program
    swprintf_s(g_ini, L"%sSotfVisual.ini", g_folder.c_str()); swprintf_s(g_logPath, L"%sSotfVisual.log", g_folder.c_str());
    if (g_folder != here) CopyFileW((here + L"SotfVisual.ini").c_str(), g_ini, TRUE);   // the first start brings the settings kept next to the program until 3.1
    wchar_t old[MAX_PATH]; swprintf_s(old, L"%sSotfVisual.old.log", g_folder.c_str()); MoveFileExW(g_logPath, old, MOVEFILE_REPLACE_EXISTING);
    return TRUE;
}
