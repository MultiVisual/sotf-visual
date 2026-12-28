#pragma once
#include <windows.h>
#include <mutex>
#include <string>
#include <vector>

// What the player asked for. Neutral values mean "leave the game as it is".
struct Settings {
    int mode = 0;          // 0 original, 1 performance, 2 potato, 3 custom
    int tex = 0;           // minimum texture mip drop: 0 = untouched, 6 = 1/64
    int dist = 100;        // object / LOD distance, percent
    int scale = 0;         // fixed render scale in percent, 0 = the game decides
    int noShadows = 0, noGrass = 0, noClouds = 0, noFx = 0, lowModels = 0, noRain = 0, noBushes = 0, noLeaves = 0;
    int noBlur = 1;        // no motion blur, focus blur or other smearing of the whole screen
    int boost = 1;         // keep the game ahead of background programs, does not change the picture
    bool active() const { return tex || dist != 100 || scale || noShadows || noGrass || noClouds || noFx || lowModels || noRain || noBushes || noLeaves || noBlur; }
};
inline Settings Preset(int mode) {
    Settings s; s.mode = mode;
    if (mode == 1) { s.dist = 75; s.scale = 100; s.noFx = s.lowModels = s.noClouds = 1; }   // faster, but nothing gets blurry
    if (mode == 2) { s.tex = 5; s.dist = 50; s.scale = 60; s.noShadows = s.noGrass = s.noClouds = s.noFx = s.lowModels = s.noRain = s.noBushes = s.noLeaves = 1; }
    return s;
}

// Extra visuals. Presets never touch these.
struct Visuals {
    int enemies = 1, animals = 0, loot = 0, caves = 0, friends = 0;   // markers
    int range = 150;                  // marker distance in metres
    int crosshair = 0, hud = 1;
    int note = 1;                     // readable copy of the companion's notepad
    int night = 0, color = 0;         // strength 0..10, 0 = off
    int zoom = 3, zoomKey = VK_MENU;  // magnification while the key is held, 0 = off
    bool any() const { return enemies || animals || loot || caves || friends || note || crosshair || hud || night || color || zoom; }
};

// How the menu and the panels look.
struct Style {
    int palette = 0, move = 0;        // colour theme (theme.h) and how it moves
    int dark = 50, size = 100;        // density of the glass, menu size in percent
    int snow = 1;
};

// One frame of overlay content, built on the main thread and drawn on the render thread.
struct Mark {
    float x = 0, y = 0;        // top centre on screen, 0..1
    float h = 0, w = 0;        // box size as a part of screen height, 0 = no box
    float dist = 0, hp = -1;   // hp 0..1, -1 = unknown
    float turn = 0;            // direction from the view centre in radians, right is positive
    bool visible = false, danger = false;
    UINT color = 0;            // 0xRRGGBB
    std::wstring name;
};
struct NoteMenu { std::vector<std::wstring> options; int selected = 0; bool current = false; };
struct Frame {
    int id = 0; bool hud = false, crosshair = false;
    float heading = 0; int day = -1, hour = 0, minute = 0;
    std::vector<Mark> marks; std::vector<std::wstring> banner;
    std::vector<NoteMenu> note; float noteX = 0.5f, noteY = 0.5f;   // centre of the notepad on screen
};

// What the game reports back, shown in the menu.
struct GameStatus {
    float fps = 0;
    int mip = -1;                       // real texture limit read back from Unity
    int scaleMin = 0, scaleMax = 100;   // range the game's upscaler allows
    bool upscaler = false;              // render scale only works with an upscaler on
    bool ready = false, safeMode = false;
};

extern std::mutex g_lock;
extern Settings g_settings;
extern Visuals g_visuals;
extern Style g_style;
extern HWND g_game;
extern std::vector<std::wstring> g_banner;   // message in the middle of the screen, guarded by g_lock
extern GameStatus g_status;

void Log(const char* fmt, ...);

// Counts threads that are currently inside our code, so the module is never removed under their feet.
extern volatile LONG g_inside;
struct Inside { Inside() { InterlockedIncrement(&g_inside); } ~Inside() { InterlockedDecrement(&g_inside); } };

// configs.cpp: settings files, only used from the mod's own thread
extern std::wstring g_folder;                      // where they live, with a slash at the end
extern std::vector<std::wstring> g_configs;        // names of the saved sets
extern std::wstring g_configName, g_configNote;    // the set loaded last, and what happened last
bool ConfigRead(const std::wstring& file, Settings& s, Visuals& v, Style& y);
bool ConfigWrite(const std::wstring& file, const Settings& s, const Visuals& v, const Style& y, int applying);   // applying: -1 leaves the crash mark out
bool ConfigLetter(wchar_t c);
void ConfigScan();
void ConfigSave(std::wstring name, const Settings& s, const Visuals& v, const Style& y, bool replace);   // an empty name picks a free one
void ConfigLoad(const std::wstring& name, Settings& s, Visuals& v, Style& y);
void ConfigRename(const std::wstring& from, std::wstring to);
void ConfigDelete(const std::wstring& name);
void ConfigFolder();

// engine.cpp, only call on Unity's main thread
bool EngineInit(HMODULE gameAssembly);
void EngineTick(const Settings& s);
void EngineMenu(bool open);
void EnginePoke();       // any thread: apply the settings on the next frame (main.cpp)
void EngineShutdown();   // puts every changed value back

// visuals.cpp: markers, night vision, zoom. Hooks the start of Unity's render loop.
void VisualsInit();
void VisualsShutdown();

// overlay.cpp: draws frames into the game's own picture
bool OverlayInstall();
bool OverlayRemove();    // false: another program hooked on top of us, our code has to stay
void OverlayPush(Frame&& f);
float OverlayFps();
float OverlaySample(bool start);   // start, or stop and return the typical frame time in ms

// boost.cpp
void BoostSet(bool on);

// tune.cpp: automatic test of what helps on this computer
void TuneStart();
void TuneStop(const wchar_t* why);
void TuneStep(bool focused);
bool TuneRunning();
std::wstring TuneReport();

// menu.cpp, runs on its own thread
void MenuCreate(HINSTANCE inst);
void MenuDestroy(HINSTANCE inst);
void MenuToggle(HWND game);
bool MenuVisible();
bool MenuTyping();   // a name is being typed
HWND MenuWindow();
void MenuRefresh();
void MenuFrame();              // call often: paints when something moved
void MenuSettingsChanged();   // implemented by main.cpp
void RequestUnload();
void RequestTune();
void MenuOpened(HWND game);
void MenuClosed(HWND game);
