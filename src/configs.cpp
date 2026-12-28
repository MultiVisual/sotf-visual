// Settings files. Everything lives in %AppData%\MultiVisuals\SotfVisual: SotfVisual.ini is what is set right now,
// the folder "configs" holds named sets, one file each, which can be handed to a friend.
#include "common.h"
#include <algorithm>

std::wstring g_folder, g_configNote, g_configName; std::vector<std::wstring> g_configs;

static const struct { const wchar_t* key; int Settings::* f; int lo, hi; } kKeys[] = {
    { L"mode", &Settings::mode, 0, 3 }, { L"texture_blur", &Settings::tex, 0, 6 }, { L"distance", &Settings::dist, 30, 100 },
    { L"render_scale", &Settings::scale, 0, 100 }, { L"no_shadows", &Settings::noShadows, 0, 1 }, { L"no_grass", &Settings::noGrass, 0, 1 },
    { L"no_clouds", &Settings::noClouds, 0, 1 }, { L"no_effects", &Settings::noFx, 0, 1 }, { L"low_models", &Settings::lowModels, 0, 1 },
    { L"no_rain", &Settings::noRain, 0, 1 }, { L"no_leaf_bushes", &Settings::noBushes, 0, 1 }, { L"no_leaves", &Settings::noLeaves, 0, 1 }, { L"game_priority", &Settings::boost, 0, 1 }, { L"no_screen_blur", &Settings::noBlur, 0, 1 } };
static const struct { const wchar_t* key; int Visuals::* f; int lo, hi; } kVis[] = {
    { L"enemies", &Visuals::enemies, 0, 1 }, { L"animals", &Visuals::animals, 0, 1 }, { L"loot", &Visuals::loot, 0, 1 }, { L"caves", &Visuals::caves, 0, 1 },
    { L"friends", &Visuals::friends, 0, 1 }, { L"range", &Visuals::range, 50, 300 }, { L"crosshair", &Visuals::crosshair, 0, 1 }, { L"hud", &Visuals::hud, 0, 1 }, { L"notepad", &Visuals::note, 0, 1 },
    { L"night_vision", &Visuals::night, 0, 10 }, { L"vivid_colors", &Visuals::color, 0, 10 }, { L"zoom", &Visuals::zoom, 0, 6 }, { L"zoom_key", &Visuals::zoomKey, 1, 254 } };
static const struct { const wchar_t* key; int Style::* f; int lo, hi; } kStyle[] = {
    { L"palette", &Style::palette, 0, 14 }, { L"color_move", &Style::move, 0, 2 }, { L"glass_density", &Style::dark, 0, 100 }, { L"menu_size", &Style::size, 80, 125 }, { L"winter", &Style::snow, 0, 1 } };

template <class T, class K> static void ReadPart(const wchar_t* section, const K& keys, T& to, const std::wstring& file) {   // a missing or broken value becomes the usual one
    for (auto& k : keys) to.*k.f = (std::max)(k.lo, (std::min)(k.hi, (int)GetPrivateProfileIntW(section, k.key, to.*k.f, file.c_str())));
}
bool ConfigRead(const std::wstring& file, Settings& s, Visuals& v, Style& y) {
    wchar_t any[8]; if (!GetPrivateProfileSectionW(L"settings", any, 8, file.c_str()) && !GetPrivateProfileSectionW(L"visuals", any, 8, file.c_str())) return false;
    s = Settings(); v = Visuals(); y = Style(); ReadPart(L"settings", kKeys, s, file); ReadPart(L"visuals", kVis, v, file); ReadPart(L"style", kStyle, y, file);
    if (s.mode < 3) { int b = s.boost, u = s.noBlur; s = Preset(s.mode); s.boost = b; s.noBlur = u; } return true;
}
template <class T, class K> static void WritePart(std::string& out, const char* section, const K& keys, const T& from) {
    out += "["; out += section; out += "]\r\n"; for (auto& k : keys) { char b[96]; sprintf_s(b, "%ls=%d\r\n", k.key, from.*k.f); out += b; }
}
// Written next to the old file and then swapped in, so a crash or a full disk never leaves half a file.
bool ConfigWrite(const std::wstring& file, const Settings& s, const Visuals& v, const Style& y, int applying) {
    std::string t; if (applying >= 0) t = "[run]\r\napplying=" + std::to_string(applying) + "\r\n"; WritePart(t, "settings", kKeys, s); WritePart(t, "visuals", kVis, v); WritePart(t, "style", kStyle, y);
    std::wstring part = file + L".part"; HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; bool ok = WriteFile(h, t.data(), (DWORD)t.size(), &n, nullptr) && n == t.size(); CloseHandle(h); if (ok) ok = MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0; if (!ok) { DWORD e = GetLastError(); DeleteFileW(part.c_str()); SetLastError(e); } return ok;
}

// ---- Named sets ----
static std::wstring Dir() { return g_folder + L"configs"; }
static std::wstring At(const std::wstring& name) { return Dir() + L"\\" + name + L".ini"; }
static bool Same(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
static bool Failed() { DWORD e = GetLastError(); g_configNote = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? L"Файла уже нет" : e == ERROR_DISK_FULL ? L"На диске нет места" : L"Не получилось, ошибка " + std::to_wstring(e); Log("config file error %lu", e); return false; }
bool ConfigLetter(wchar_t c) { return c >= 32 && c != 127 && !wcschr(L"<>:\"/\\|?*.", c); }
static std::wstring CleanName(const std::wstring& name) {
    std::wstring s; for (wchar_t c : name) if (ConfigLetter(c)) s += c; while (!s.empty() && s.back() == L' ') s.pop_back(); while (!s.empty() && s[0] == L' ') s.erase(0, 1);
    for (const wchar_t* t : { L"CON", L"PRN", L"AUX", L"NUL" }) if (Same(s, t)) return s + L"_";   // names Windows keeps for itself
    if (s.size() == 4 && s[3] >= L'0' && s[3] <= L'9' && (Same(s.substr(0, 3), L"COM") || Same(s.substr(0, 3), L"LPT"))) s += L"_"; return s;
}
void ConfigScan() {
    g_configs.clear(); CreateDirectoryW(Dir().c_str(), nullptr); WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((Dir() + L"\\*.ini").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;
    do { std::wstring n = d.cFileName; if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > 4 && Same(n.substr(n.size() - 4), L".ini")) g_configs.push_back(n.substr(0, n.size() - 4)); } while (FindNextFileW(h, &d) && g_configs.size() < 500); FindClose(h);
    std::sort(g_configs.begin(), g_configs.end(), [](const std::wstring& a, const std::wstring& b) { return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, a.c_str(), -1, b.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN; });
}
static bool Known(const std::wstring& name) { for (auto& n : g_configs) if (Same(n, name)) return true; return false; }
void ConfigSave(std::wstring name, const Settings& s, const Visuals& v, const Style& y, bool replace) {
    name = CleanName(name); ConfigScan(); if (name.empty()) for (int i = 1; name.empty() || Known(name); i++) name = L"Конфиг " + std::to_wstring(i);
    if (!replace && Known(name)) { g_configNote = L"«" + name + L"» уже есть"; return; }
    if (!ConfigWrite(At(name), s, v, y, -1)) { Failed(); return; } g_configName = name; g_configNote = L"«" + name + L"» сохранён"; ConfigScan();
}
void ConfigLoad(const std::wstring& name, Settings& s, Visuals& v, Style& y) {
    if (GetFileAttributesW(At(name).c_str()) == INVALID_FILE_ATTRIBUTES) { Failed(); ConfigScan(); return; }
    if (!ConfigRead(At(name), s, v, y)) { g_configNote = L"Это не конфиг SOTF Visual"; return; } g_configName = name; g_configNote = L"«" + name + L"» загружен";
}
void ConfigRename(const std::wstring& from, std::wstring to) {
    to = CleanName(to); if (to.empty() || to == from) return; if (!Same(from, to) && GetFileAttributesW(At(to).c_str()) != INVALID_FILE_ATTRIBUTES) { g_configNote = L"«" + to + L"» уже есть"; return; }
    if (!MoveFileW(At(from).c_str(), At(to).c_str())) Failed(); else { if (g_configName == from) g_configName = to; g_configNote = L"Теперь это «" + to + L"»"; } ConfigScan();
}
void ConfigDelete(const std::wstring& name) {
    if (!DeleteFileW(At(name).c_str())) Failed(); else { if (g_configName == name) g_configName.clear(); g_configNote = L"«" + name + L"» удалён"; } ConfigScan();
}
void ConfigFolder() {
    CreateDirectoryW(Dir().c_str(), nullptr); wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); std::wstring exe = std::wstring(w) + L"\\explorer.exe", cmd = L"\"" + exe + L"\" \"" + Dir() + L"\"";
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi; AllowSetForegroundWindow(ASFW_ANY); if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { Failed(); return; } CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}
