// Markers, night vision, colours and zoom. Everything here runs on Unity's main thread, right before a frame is rendered,
// so positions match the picture exactly. Only what this player sees changes, nothing is sent to other players.
#include "il2cpp.h"
#include <map>
#include <unordered_map>
#include <set>
#include <algorithm>
#include <cmath>

struct Vec3 { float x, y, z; };
struct Mat4 { float m[16]; };   // column-major, like Unity

static struct {
    void (*pos)(Obj*, Vec3*); Obj* (*transform)(Obj*); bool (*enabled)(Obj*);
    float (*getFov)(Obj*); void (*setFov)(Obj*, float);
    void (*view)(Obj*, Mat4*); void (*proj)(Obj*, Mat4*);
    int (*lockState)(); int (*frame)(); float (*dt)();
    Field *mainCam, *actorMgr, *inCaves; size_t actorList, actorType;
    Method *isDead, *health, *maxHealth, *typeName, *classOf, *isNight, *timeOfDay, *find, *itemById;
    Obj *pickupType, *caveType, *friendType; Class* gatherable;
    size_t itemId, itemName, itemUi, uiTitle, friendName;
    Field* robbyUse; size_t pad, padCanvas, padMenus, padPrev, padSel, carOptions, carTarget, tmpText;
    int cannibal, creepy, animal, robby, virginia;
    // volume with our own colour settings
    Class *goClass; Method *goCtor, *addComp, *keep, *destroy, *createSo, *setGlobal, *setProfile, *addOverride, *getComponent;
    Obj *volType, *profType, *colorType, *lightType, *hdCamType;
    size_t volPrio, pOverride, pValue, pExposure, pContrast, pSaturation, pIndirect, camMask;
} V;

static bool g_visualsOk;
// If one feature fails, only that feature is switched off and the game goes on.
enum Stage { ST_CAMERA, ST_COLOR, ST_HUD, ST_ACTORS, ST_FRIENDS, ST_CAVES, ST_LOOT, ST_NOTE, ST_COUNT };
static const char* kStage[] = { "camera", "colours", "hud", "creatures", "friends", "caves", "loot", "notepad" };
static int g_stage; static UINT g_broken;
static Method* g_loopMethod;
typedef void (*RenderLoop)(void*, void*, void*, void*);
static RenderLoop g_loop;

struct Meta { int kind; float hp; std::wstring name; UINT color; float tall, wide; bool danger; };
struct Spot { Obj* obj; Vec3 pos; std::wstring name; int count; };
struct SpotList { std::vector<Spot> items; uintptr_t hold = 0; ULONGLONG next = 0; };   // `hold` keeps the found objects alive
static std::unordered_map<Obj*, Meta> g_actors; static ULONGLONG g_actorsNext;
static SpotList g_loot, g_caves, g_friends;

static const UINT cEnemy = 0xFF6B5C, cCreepy = 0xD08BFF, cAnimal = 0x9BD982, cLoot = 0xF0B65A, cCave = 0x7FC1FF, cFriend = 0x63E2CB;

static std::wstring Localize(const std::wstring& n) {
    static const std::map<std::wstring, const wchar_t*> t = {
        { L"Rabbit", L"Кролик" }, { L"Squirrel", L"Белка" }, { L"Turtle", L"Черепаха" }, { L"LandTurtle", L"Черепаха" }, { L"Shark", L"Акула" },
        { L"Seagull", L"Чайка" }, { L"Eagle", L"Орёл" }, { L"Duck", L"Утка" }, { L"Moose", L"Лось" }, { L"Salmon", L"Лосось" }, { L"Bat", L"Летучая мышь" },
        { L"Deer", L"Олень" }, { L"Bluebird", L"Птичка" }, { L"Hummingbird", L"Колибри" }, { L"KillerWhale", L"Косатка" }, { L"Raccoon", L"Енот" },
        { L"Skunk", L"Скунс" }, { L"Robby", L"Кельвин" }, { L"Virginia", L"Вирджиния" }, { L"MuddyMale", L"Каннибал" }, { L"MuddyFemale", L"Каннибалка" },
        { L"HeavyMale", L"Здоровяк" }, { L"FatMale", L"Толстяк" }, { L"FatFemale", L"Толстуха" }, { L"PaintedMale", L"Раскрашенный" },
        { L"PaintedFemale", L"Раскрашенная" }, { L"FacelessMale", L"Безликий" }, { L"Demon", L"Демон" }, { L"DemonBoss", L"Демон-бос" },
        { L"BossMutant", L"Мутант-бос" }, { L"Baby", L"Младенец-мутант" }, { L"Twins", L"Близнецы" }, { L"GoldMask", L"Золотая маска" } };
    auto i = t.find(n); return i == t.end() ? n : i->second;
}

static void __fastcall RenderHook(void* pipe, void* loop, void* request, void* method);

void VisualsInit() {
    const char *UE = "UnityEngine", *UR = "UnityEngine.Rendering", *HD = "UnityEngine.Rendering.HighDefinition", *AI = "Sons.Ai.Vail";
    int before = g_missing;
    V.pos = Icall<decltype(V.pos)>("UnityEngine.Transform::get_position_Injected");
    V.transform = Icall<decltype(V.transform)>("UnityEngine.Component::get_transform");
    V.enabled = Icall<decltype(V.enabled)>("UnityEngine.Behaviour::get_isActiveAndEnabled");
    V.getFov = Icall<decltype(V.getFov)>("UnityEngine.Camera::get_fieldOfView");
    V.setFov = Icall<decltype(V.setFov)>("UnityEngine.Camera::set_fieldOfView");
    V.view = Icall<decltype(V.view)>("UnityEngine.Camera::get_worldToCameraMatrix_Injected");
    V.proj = Icall<decltype(V.proj)>("UnityEngine.Camera::get_projectionMatrix_Injected");
    V.lockState = Icall<decltype(V.lockState)>("UnityEngine.Cursor::get_lockState");
    V.frame = Icall<decltype(V.frame)>("UnityEngine.Time::get_frameCount");
    V.dt = Icall<decltype(V.dt)>("UnityEngine.Time::get_unscaledDeltaTime");

    V.mainCam = FindField(FindClass("TheForest.Utils", "LocalPlayer"), "<MainCam>k__BackingField");
    Class* mgr = FindClass(AI, "VailActorManager"); V.actorMgr = FindField(mgr, "_instance"); V.actorList = Off(mgr, "_activeActors");
    Class* act = FindClass(AI, "VailActor"); V.actorType = Off(act, "_id");
    V.isDead = FindMethod(act, "IsDead"); V.health = FindMethod(act, "GetHealth"); V.maxHealth = FindMethod(act, "GetMaxHealth");
    Class* types = FindClass(AI, "VailTypes"); V.classOf = FindMethod(types, "GetActorClass", { "Sons.Ai.Vail.VailActorTypeId" });
    V.typeName = FindMethod(types, "ToString", { "Sons.Ai.Vail.VailActorTypeId" });
    Class *cls = FindClass(AI, "VailActorClassId"), *ids = FindClass(AI, "VailActorTypeId");
    V.cannibal = EnumVal(cls, "Cannibal"); V.creepy = EnumVal(cls, "Creepy"); V.animal = EnumVal(cls, "Animal");
    V.robby = EnumVal(ids, "Robby"); V.virginia = EnumVal(ids, "Virginia");

    Class* tod = FindClass("Sons.Environment", "TimeOfDayHolder"); V.isNight = FindMethod(tod, "IsNight"); V.timeOfDay = FindMethod(tod, "GetTimeOfDay");
    V.inCaves = FindField(FindClass("Sons.Areas", "CaveEntranceManager"), "_isInCaves");
    V.find = FindMethod(FindClass(UE, "Object"), "FindObjectsByType", { "System.Type", "UnityEngine.FindObjectsSortMode" });
    Class* pick = FindClass("Sons.Gameplay", "PickUp"); V.pickupType = TypeObj(pick); V.itemId = Off(pick, "_itemId");
    V.gatherable = FindClass("Sons.Gameplay", "GatherablePickup");
    V.caveType = TypeObj(FindClass("Sons.Areas", "CaveEntrance"));
    Class* fr = FindClass("Sons.Multiplayer.Client", "CoopPlayerRemoteSetup"); V.friendType = TypeObj(fr); V.friendName = Off(fr, "_cachedPlayerName");
    V.itemById = FindMethod(FindClass("Sons.Items.Core", "ItemDatabaseManager"), "ItemById", { "System.Int32" });
    Class* item = FindClass("Sons.Items.Core", "ItemData"); V.itemName = Off(item, "_name"); V.itemUi = Off(item, "_uiData");
    V.uiTitle = Off(FindClass("", "ItemUiData"), "_title");

    V.robbyUse = FindField(FindClass("TheForest.Utils", "LocalPlayer"), "<RobbyInteraction>k__BackingField");
    V.pad = Off(FindClass("Sons.Gameplay", "PlayerRobbyInteraction"), "_tactiPad");
    Class* ui = FindClass("Sons.Gui", "RobbyWorldUi"); V.padCanvas = Off(ui, "_canvas"); V.padMenus = Off(ui, "_carouselMenus"); V.padPrev = Off(ui, "_previousMenus"); V.padSel = Off(ui, "_selectedCarousel");
    Class* car = FindClass("Sons.Gui", "TextCarousel"); V.carOptions = Off(car, "_optionsList"); V.carTarget = Off(car, "_currentTarget"); V.tmpText = Off(FindClass("TMPro", "TMP_Text"), "m_text");

    V.goClass = FindClass(UE, "GameObject"); V.goCtor = FindMethod(V.goClass, ".ctor", { "System.String" });
    V.addComp = FindMethod(V.goClass, "AddComponent", { "System.Type" });
    V.destroy = FindMethod(FindClass(UE, "Object"), "Destroy", { "UnityEngine.Object" });
    V.keep = FindMethod(FindClass(UE, "Object"), "DontDestroyOnLoad", { "UnityEngine.Object" });
    V.createSo = FindMethod(FindClass(UE, "ScriptableObject"), "CreateInstance", { "System.Type" });
    V.getComponent = FindMethod(FindClass(UE, "Component"), "GetComponent", { "System.Type" });
    Class *vol = FindClass(UR, "Volume"), *prof = FindClass(UR, "VolumeProfile"), *ca = FindClass(HD, "ColorAdjustments"), *il = FindClass(HD, "IndirectLightingController");
    V.volType = TypeObj(vol); V.profType = TypeObj(prof); V.colorType = TypeObj(ca); V.lightType = TypeObj(il);
    V.setGlobal = FindMethod(vol, "set_isGlobal", { "System.Boolean" }); V.volPrio = Off(vol, "priority");
    V.setProfile = FindMethod(vol, "set_profile", { "UnityEngine.Rendering.VolumeProfile" });
    V.addOverride = FindMethod(prof, "Add", { "System.Type", "System.Boolean" });
    Class* fp = FindClass(UR, "FloatParameter"); V.pOverride = Off(fp, "m_OverrideState"); V.pValue = Off(fp, "m_Value");
    V.pExposure = Off(ca, "postExposure"); V.pContrast = Off(ca, "contrast"); V.pSaturation = Off(ca, "saturation"); V.pIndirect = Off(il, "indirectDiffuseLightingMultiplier");
    Class* hc = FindClass(HD, "HDAdditionalCameraData"); V.hdCamType = TypeObj(hc); V.camMask = Off(hc, "volumeLayerMask");

    g_visualsOk = V.pos && V.transform && V.enabled && V.getFov && V.setFov && V.view && V.proj && V.lockState && V.frame && V.dt && V.mainCam;
    // The render loop is called through its MethodInfo; its first field is the function to call.
    Method* m = FindMethod(FindClass(UR, "RenderPipelineManager"), "DoRenderLoop_Internal", { "UnityEngine.Rendering.RenderPipelineAsset", "System.IntPtr", "UnityEngine.Object" });
    if (m && *(RenderLoop*)m != (RenderLoop)RenderHook) { g_loopMethod = m; g_loop = *(RenderLoop*)m; InterlockedExchangePointer((void**)m, (void*)RenderHook); }
    Log("visuals ready: %d, missing %d", g_visualsOk, g_missing - before);
}

// ---- Collecting what to mark ----
static float Dist(const Vec3& a, const Vec3& b) { float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return sqrtf(x * x + y * y + z * z); }
static bool Position(Obj* component, Vec3& out) {
    Obj* t = Alive(component) ? V.transform(component) : nullptr;
    if (!t) return false;
    V.pos(t, &out); return true;
}
static Obj* ListItems(Obj* list, int& n) {
    Obj* items = list ? At<Obj*>(list, 0x10) : nullptr;
    n = items ? (std::min)(At<int>(list, 0x18), ArrLen(items)) : 0; return items;
}
static bool Describe(Obj* a, const Visuals& v, Meta& m) {
    int type = At<int>(a, V.actorType);
    static std::map<int, int> classes;   // asked once per kind; the game fills its own table on the first request
    void* arg[] = { &type }; auto known = classes.find(type);
    int cls = known != classes.end() ? known->second : Unbox<int>(Invoke(V.classOf, nullptr, arg), -1);
    if (cls >= 0) classes[type] = cls;
    bool pal = type == V.robby || type == V.virginia;
    m.danger = !pal && (cls == V.cannibal || cls == V.creepy);
    if (pal ? !v.friends : m.danger ? !v.enemies : cls == V.animal ? !v.animals : true) return false;
    if (Unbox<BYTE>(Invoke(V.isDead, a), 0)) return false;
    float hp = Unbox<float>(Invoke(V.health, a), -1), top = Unbox<float>(Invoke(V.maxHealth, a), 0);
    m.hp = top > 0 && hp >= 0 ? (std::min)(1.f, hp / top) : -1;
    std::wstring raw = Str(Invoke(V.typeName, nullptr, arg));
    m.name = Localize(raw);
    m.color = pal ? cFriend : cls == V.cannibal ? cEnemy : cls == V.creepy ? cCreepy : cAnimal;
    bool big = raw == L"Moose", mid = raw == L"Deer" || raw == L"Shark" || raw == L"KillerWhale";
    m.tall = cls == V.animal && !pal ? (big ? 2.2f : mid ? 1.4f : 0.5f) : 1.85f;
    m.wide = cls == V.animal && !pal ? 1.1f : 0.5f;
    return true;
}
static void ScanActors(const Visuals& v) {
    g_actors.clear();
    Obj* mgr = V.actorMgr ? StaticObj(V.actorMgr) : nullptr; if (!Alive(mgr) || !V.actorList) return;
    int n; Obj* items = ListItems(At<Obj*>(mgr, V.actorList), n);
    for (int i = 0; i < n; i++) { Obj* a = ArrAt<Obj*>(items, i); Meta m; if (Alive(a) && Describe(a, v, m)) g_actors[a] = m; }
}
static bool Common(std::wstring n) {   // things lying around everywhere would only bury the useful loot
    static const std::set<std::wstring> skip = { L"stick", L"sticks", L"rock", L"rocks", L"stone", L"stones", L"leaf", L"leaves", L"log", L"logs", L"twig", L"plank", L"branch" };
    for (auto& c : n) c = c == L'_' ? L' ' : towlower(c);
    for (size_t a = 0; a < n.size();) { size_t b = n.find(L' ', a); if (b == n.npos) b = n.size(); if (skip.count(n.substr(a, b - a))) return true; a = b + 1; }
    return false;
}
static const std::wstring& ItemName(int id) {   // empty = not worth a marker
    static std::map<int, std::wstring> cache;
    auto i = cache.find(id); if (i != cache.end()) return i->second;
    void* a[] = { &id }; Obj* d = id > 0 ? Invoke(V.itemById, nullptr, a) : nullptr;
    std::wstring raw = d ? Str(At<Obj*>(d, V.itemName)) : L"", title;
    if (Obj* ui = d ? At<Obj*>(d, V.itemUi) : nullptr) title = Str(At<Obj*>(ui, V.uiTitle));
    return cache[id] = Common(raw) ? L"" : title.empty() ? raw : title;
}
template <class F> static void Scan(SpotList& l, Obj* type, ULONGLONG every, const Vec3& eye, float range, F name) {
    ULONGLONG now = GetTickCount64(); if (now < l.next) return;
    l.next = now + every; l.items.clear();
    if (l.hold) { il2cpp_gchandle_free(l.hold); l.hold = 0; }
    if (!type) return;
    int sort = 0; void* a[] = { type, &sort };
    Obj* arr = Invoke(V.find, nullptr, a); if (!arr) return;
    l.hold = il2cpp_gchandle_new(arr, false);
    for (int i = 0, n = ArrLen(arr); i < n; i++) {
        Obj* o = ArrAt<Obj*>(arr, i); Vec3 p;
        if (!Position(o, p) || Dist(p, eye) > range) continue;
        std::wstring s = name(o); if (s.empty()) continue;
        bool merged = false;   // a pile of the same thing is one marker
        for (auto& e : l.items) if (e.name == s && Dist(e.pos, p) < 2.5f) { e.count++; merged = true; break; }
        if (!merged) l.items.push_back({ o, p, s, 1 });
    }
}
static void Drop(SpotList& l) { l.items.clear(); l.next = 0; if (l.hold) { il2cpp_gchandle_free(l.hold); l.hold = 0; } }

// ---- Projection ----
struct View { Mat4 v, p; Vec3 eye, fwd; };
static bool Project(const View& c, const Vec3& w, float& x, float& y, float* turn = nullptr) {
    const float *v = c.v.m, *p = c.p.m;
    float cx = v[0] * w.x + v[4] * w.y + v[8] * w.z + v[12], cy = v[1] * w.x + v[5] * w.y + v[9] * w.z + v[13], cz = v[2] * w.x + v[6] * w.y + v[10] * w.z + v[14];
    if (turn) *turn = atan2f(cx, -cz);
    if (cz > -0.1f) return false;
    x = 0.5f + 0.5f * (p[0] * cx + p[8] * cz) / -cz; y = 0.5f - 0.5f * (p[5] * cy + p[9] * cz) / -cz;
    return true;
}
static Mark MakeMark(const View& c, Vec3 foot, float tall, float wide, float dist, const std::wstring& name, UINT color) {
    Mark m; m.dist = dist; m.name = name; m.color = color;
    Vec3 head = foot; head.y += tall; float fx, fy;
    m.visible = Project(c, head, m.x, m.y, &m.turn) && m.x > -0.05f && m.x < 1.05f && m.y > -0.05f && m.y < 1.05f;
    if (m.visible && wide > 0 && Project(c, foot, fx, fy) && fy > m.y) { m.h = fy - m.y; m.w = m.h * wide; }
    return m;
}

// ---- Night vision and colours: a global volume of our own on top of the game's ----
static struct { uintptr_t go = 0, params[4] = {}; float fade = 0; ULONGLONG nextTry = 0; bool dark = false; } g_vol;
static void SetParam(int i, float value, float neutral) {
    Obj* p = g_vol.params[i] ? il2cpp_gchandle_get_target(g_vol.params[i]) : nullptr; if (!p) return;
    At<float>(p, V.pValue) = value; At<BYTE>(p, V.pOverride) = fabsf(value - neutral) > 0.001f;
}
static bool CreateVolume(Obj* cam) {
    if (!V.goCtor || !V.addComp || !V.createSo || !V.setGlobal || !V.setProfile || !V.addOverride || !V.pValue || !V.volType) return false;
    int layer = 0; void* t[] = { V.hdCamType };
    if (Obj* d = Invoke(V.getComponent, cam, t)) { UINT mask = At<UINT>(d, V.camMask); while (layer < 31 && mask && !(mask >> layer & 1)) layer++; }
    Obj* go = il2cpp_object_new(V.goClass); if (!go) return false;
    void* n[] = { il2cpp_string_new("SonsOptimizerVolume") }; Invoke(V.goCtor, go, n);
    if (!Alive(go)) return false;
    uintptr_t h = il2cpp_gchandle_new(go, false);
    void* g[] = { go }; Invoke(V.keep, nullptr, g);
    if (auto setLayer = Icall<void (*)(Obj*, int)>("UnityEngine.GameObject::set_layer")) setLayer(go, layer);
    void* vt[] = { V.volType }; Obj* vol = Invoke(V.addComp, go, vt);
    void* pt[] = { V.profType }; Obj* prof = Invoke(V.createSo, nullptr, pt);
    BYTE yes = 1, no = 0;
    void *ct[] = { V.colorType, &no }, *lt[] = { V.lightType, &no };
    Obj *col = prof ? Invoke(V.addOverride, prof, ct) : nullptr, *light = prof ? Invoke(V.addOverride, prof, lt) : nullptr;
    if (!vol || !col || !light) { il2cpp_gchandle_free(h); Log("could not create the colour volume"); return false; }
    void* a[] = { &yes }; Invoke(V.setGlobal, vol, a);
    void* b[] = { prof }; Invoke(V.setProfile, vol, b);
    At<float>(vol, V.volPrio) = 100000.f;
    Obj* p[4] = { At<Obj*>(col, V.pExposure), At<Obj*>(col, V.pContrast), At<Obj*>(col, V.pSaturation), At<Obj*>(light, V.pIndirect) };
    for (int i = 0; i < 4; i++) { if (g_vol.params[i]) il2cpp_gchandle_free(g_vol.params[i]); g_vol.params[i] = p[i] ? il2cpp_gchandle_new(p[i], false) : 0; }
    if (g_vol.go) il2cpp_gchandle_free(g_vol.go);
    g_vol.go = h; Log("colour volume created on layer %d", layer);
    return true;
}
static void UpdateColors(Obj* cam, const Visuals& v, float dt) {
    ULONGLONG now = GetTickCount64();
    bool have = g_vol.go && Alive(il2cpp_gchandle_get_target(g_vol.go));
    if (!have) {
        if ((!v.night && !v.color) || now < g_vol.nextTry) return;
        g_vol.nextTry = now + 5000; if (!CreateVolume(cam)) return;
    }
    static ULONGLONG check; if (now > check) {   // brighten only at night and in caves, daylight stays normal
        check = now + 500; BYTE cave = 0; if (V.inCaves) il2cpp_field_static_get_value(V.inCaves, &cave);
        g_vol.dark = cave || Unbox<BYTE>(Invoke(V.isNight), 0);
    }
    float want = g_vol.dark ? v.night / 10.f : 0; g_vol.fade += (want - g_vol.fade) * (std::min)(1.f, dt * 3); if (fabsf(want - g_vol.fade) < 0.002f) g_vol.fade = want;
    SetParam(0, g_vol.fade * 5.f, 0); SetParam(3, 1 + g_vol.fade * 3.f, 1);
    SetParam(1, v.color * 1.2f, 0); SetParam(2, v.color * 4.f, 0);
}

// ---- The companion's notepad: its small 3D text is unreadable at a low resolution, so the same choices are drawn again on top ----
static NoteMenu ReadMenu(Obj* carousel) {
    NoteMenu m; int n = 0; Obj* items = ListItems(At<Obj*>(carousel, V.carOptions), n);
    for (int i = 0; i < n && i < 40; i++) {
        Obj* t = ArrAt<Obj*>(items, i); std::wstring s = Alive(t) ? Str(At<Obj*>(t, V.tmpText)) : L"", clean; bool tag = false;
        for (wchar_t c : s) { if (c == L'<') tag = true; else if (c == L'>') tag = false; else if (!tag && c >= 32) clean += c; }
        m.options.push_back(clean);
    }
    if (n > 0) { int t = At<int>(carousel, V.carTarget) % n; m.selected = t < 0 ? t + n : t; }
    return m;
}
static void ReadNote(const View& c, Frame& f) {
    Obj* use = V.robbyUse ? StaticObj(V.robbyUse) : nullptr; Obj* pad = Alive(use) && V.pad ? At<Obj*>(use, V.pad) : nullptr;
    if (!Alive(pad) || !V.enabled(pad) || !V.padCanvas || !V.padMenus || !V.carOptions || !V.carTarget || !V.tmpText) return;
    Obj* canvas = At<Obj*>(pad, V.padCanvas); if (!Alive(canvas) || !V.enabled(canvas)) return;
    // Dictionary<int, MenuInfo>: entries { hash, next, key, padding, carousel, list }
    struct Entry { int hash, next, key, pad; Obj* carousel; Obj* nextMenus; };
    Obj* dict = At<Obj*>(pad, V.padMenus); Obj* entries = dict ? At<Obj*>(dict, 0x18) : nullptr; int count = entries ? (std::min)(At<int>(dict, 0x20), ArrLen(entries)) : 0;
    std::vector<int> order; int n = 0;
    if (Obj* prev = At<Obj*>(pad, V.padPrev)) if (Obj* ids = At<Obj*>(prev, 0x10)) { n = (std::min)(At<int>(prev, 0x18), ArrLen(ids)); for (int i = 0; i < n; i++) order.push_back(ArrAt<int>(ids, i)); }
    int current = At<int>(pad, V.padSel); order.erase(std::remove(order.begin(), order.end(), current), order.end()); order.push_back(current);
    for (int id : order) for (int i = 0; i < count; i++) {
        Entry& e = ArrAt<Entry>(entries, i); if (e.hash < 0 || e.key != id || !Alive(e.carousel)) continue;
        NoteMenu m = ReadMenu(e.carousel); m.current = id == current; if (!m.options.empty()) f.note.push_back(std::move(m));
    }
    Vec3 p; float x, y; if (Position(canvas, p) && Project(c, p, x, y)) { f.noteX = x; f.noteY = y; }
}

// ---- The frame itself ----
static bool GameFocused() { return g_game && GetForegroundWindow() == g_game; }
static void BuildFrame(Obj* cam, const Visuals& v, Frame& f) {
    if (V.lockState() == 0 && !MenuVisible()) return;   // the player is in some game menu
    View c; V.view(cam, &c.v); V.proj(cam, &c.p);
    c.fwd = { -c.v.m[2], -c.v.m[6], -c.v.m[10] };
    const float* m = c.v.m;   // camera position from the inverse of the view matrix
    c.eye = { -(m[0] * m[12] + m[1] * m[13] + m[2] * m[14]), -(m[4] * m[12] + m[5] * m[13] + m[6] * m[14]), -(m[8] * m[12] + m[9] * m[13] + m[10] * m[14]) };
    g_stage = ST_NOTE; if (v.note) ReadNote(c, f);
    g_stage = ST_HUD;
    f.crosshair = v.crosshair != 0; f.hud = v.hud != 0; f.heading = atan2f(c.fwd.x, c.fwd.z);
    if (v.hud) {
        static ULONGLONG next; static int t[3] = { -1 };
        if (GetTickCount64() > next) { next = GetTickCount64() + 1000; if (Obj* b = Invoke(V.timeOfDay)) memcpy(t, il2cpp_object_unbox(b), sizeof t); }
        f.day = t[0]; f.hour = t[1]; f.minute = t[2];
    }
    float range = (float)v.range, lootRange = (std::min)(range, 80.f);
    g_stage = ST_ACTORS;
    if (v.enemies || v.animals || v.friends) {
        ULONGLONG now = GetTickCount64(); if (now > g_actorsNext) { g_actorsNext = now + 250; ScanActors(v); }
        // Walk the game's live list every frame: a remembered pointer could belong to a creature that is already gone.
        Obj* mgr = V.actorMgr ? StaticObj(V.actorMgr) : nullptr; int n = 0;
        Obj* items = Alive(mgr) && V.actorList ? ListItems(At<Obj*>(mgr, V.actorList), n) : nullptr;
        for (int i = 0; i < n; i++) {
            Obj* a = ArrAt<Obj*>(items, i); auto e = g_actors.find(a); Vec3 p;
            if (e == g_actors.end() || !Position(a, p)) continue;
            const Meta& t = e->second; float d = Dist(p, c.eye); if (d > range) continue;
            Mark k = MakeMark(c, p, t.tall, t.wide, d, t.name, t.color);
            k.hp = t.hp; k.danger = t.danger; f.marks.push_back(std::move(k));
        }
    } else g_actors.clear();
    g_stage = ST_FRIENDS;
    if (v.friends) {
        Scan(g_friends, V.friendType, 3000, c.eye, 5000, [](Obj* o) { std::wstring n = Str(At<Obj*>(o, V.friendName)); return n.empty() ? std::wstring(L"Игрок") : n; });
        for (auto& s : g_friends.items) { Vec3 p; if (Position(s.obj, p)) f.marks.push_back(MakeMark(c, p, 1.9f, 0, Dist(p, c.eye), s.name, cFriend)); }
    } else Drop(g_friends);
    g_stage = ST_CAVES;
    if (v.caves) {
        Scan(g_caves, V.caveType, 15000, c.eye, 5000, [](Obj*) { return std::wstring(L"Пещера"); });
        for (auto& s : g_caves.items) { float d = Dist(s.pos, c.eye); if (d < range * 3) f.marks.push_back(MakeMark(c, s.pos, 2, 0, d, s.name, cCave)); }
    } else Drop(g_caves);
    g_stage = ST_LOOT;
    if (v.loot) {
        Scan(g_loot, V.pickupType, 3000, c.eye, lootRange + 15, [](Obj* o) { return il2cpp_class_has_parent(il2cpp_object_get_class(o), V.gatherable) ? std::wstring() : ItemName(At<int>(o, V.itemId)); });
        std::vector<std::pair<float, Spot*>> near_;
        for (auto& s : g_loot.items) { float d = Dist(s.pos, c.eye); if (d < lootRange && Alive(s.obj) && V.enabled(s.obj)) near_.push_back({ d, &s }); }
        std::sort(near_.begin(), near_.end()); if (near_.size() > 40) near_.resize(40);
        for (auto& e : near_) f.marks.push_back(MakeMark(c, e.second->pos, 0.25f, 0, e.first, e.second->count > 1 ? e.second->name + L" ×" + std::to_wstring(e.second->count) : e.second->name, cLoot));
    } else Drop(g_loot);
    std::sort(f.marks.begin(), f.marks.end(), [](const Mark& a, const Mark& b) { return a.dist > b.dist; });   // near ones on top
}
static float g_zoom = 1;
static void __fastcall RenderHook(void* pipe, void* loop, void* request, void* method) {
    Inside guard; static int faults; static bool seen;
    Obj* cam = nullptr; float fov = 0;
    if (g_visualsOk && faults < 12) try {
        g_stage = ST_CAMERA;
        if (!seen) { seen = true; Log("render hook is running"); }
        Visuals v; { std::lock_guard<std::mutex> l(g_lock); v = g_visuals; }
        if (g_broken) {
            auto off = [](Stage s) { return (g_broken >> s & 1) != 0; };
            if (off(ST_COLOR)) v.night = v.color = 0; if (off(ST_HUD)) v.hud = 0; if (off(ST_ACTORS)) v.enemies = v.animals = v.friends = 0;
            if (off(ST_FRIENDS)) v.friends = 0; if (off(ST_CAVES)) v.caves = 0; if (off(ST_LOOT)) v.loot = 0; if (off(ST_NOTE)) v.note = 0;
        }
        static int last = -1; int id = V.frame(); bool first = id != last; last = id;
        Frame f; f.id = id;
        cam = StaticObj(V.mainCam);
        if (Alive(cam) && V.enabled(cam)) {
            float dt = V.dt();
            if (first) {
                float want = v.zoom && GameFocused() && V.lockState() != 0 && GetAsyncKeyState(v.zoomKey) < 0 ? (float)v.zoom : 1.f;
                g_zoom += (want - g_zoom) * (std::min)(1.f, dt * 12); if (fabsf(want - g_zoom) < 0.01f) g_zoom = want;
                g_stage = ST_COLOR; if (!(g_broken >> ST_COLOR & 1)) UpdateColors(cam, v, dt); g_stage = ST_CAMERA;
            }
            if (g_zoom != 1) { fov = V.getFov(cam); V.setFov(cam, 2 * atanf(tanf(fov * 0.00872665f) / g_zoom) / 0.0174533f); }
            BuildFrame(cam, v, f);
        } else cam = nullptr;
        { std::lock_guard<std::mutex> l(g_lock); f.banner = g_banner; }
        OverlayPush(std::move(f));
    } catch (...) { faults++; g_broken |= 1u << g_stage; Log("error in %s, this feature is now off", kStage[g_stage]); }
    // The game's own field of view is back in place before any game code can read it.
    try { g_loop(pipe, loop, request, method); } catch (...) { if (fov) V.setFov(cam, fov); throw; }
    if (fov) V.setFov(cam, fov);
}

void VisualsShutdown() {
    if (g_loopMethod && *(RenderLoop*)g_loopMethod == (RenderLoop)RenderHook) InterlockedExchangePointer((void**)g_loopMethod, (void*)g_loop);
    if (g_vol.go) {
        for (int i = 0; i < 4; i++) SetParam(i, i == 3 ? 1.f : 0.f, i == 3 ? 1.f : 0.f);
        Obj* go = il2cpp_gchandle_get_target(g_vol.go); void* a[] = { go }; if (Alive(go)) Invoke(V.destroy, nullptr, a);
        il2cpp_gchandle_free(g_vol.go); for (auto& p : g_vol.params) { if (p) il2cpp_gchandle_free(p); p = 0; }
        g_vol.go = 0; g_vol.fade = 0;
    }
    Drop(g_loot); Drop(g_caves); Drop(g_friends); g_actors.clear(); g_zoom = 1;
}
