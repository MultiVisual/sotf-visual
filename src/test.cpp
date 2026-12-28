// Build check, not shipped: `test.exe engine <game folder>` resolves every symbol against the real GameAssembly.dll,
// `test.exe menu <folder>` and `test.exe overlay <folder>` save pictures of the menu and the markers.
#include "common.h"
#include <stdio.h>
#include <stdarg.h>
#include <gdiplus.h>
std::mutex g_lock; Settings g_settings; GameStatus g_status; Visuals g_visuals; Style g_style; HWND g_game; volatile LONG g_inside; void RequestUnload() {} void RequestTune() {} void EnginePoke() {} std::vector<std::wstring> g_banner;
#include <d3d11.h>
void OverlayDraw(IDXGISwapChain*, const Frame&);
void MenuShot(HWND, const UINT*, int, int, int, float, float, bool, std::vector<UINT>&, int&, int&); double MenuCost(bool);
#include "engine.cpp"
void Log(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); fflush(stdout); }
void MenuSettingsChanged() { printf("mode=%d tex=%d dist=%d scale=%d fx=%d sh=%d gr=%d cl=%d lo=%d\n", g_settings.mode, g_settings.tex, g_settings.dist, g_settings.scale, g_settings.noFx, g_settings.noShadows, g_settings.noGrass, g_settings.noClouds, g_settings.lowModels); fflush(stdout); }
void MenuOpened(HWND) {} void MenuClosed(HWND) { puts("closed"); fflush(stdout); }
static LONG CALLBACK OnCrash(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    void* st[24]; int n = CaptureStackBackTrace(0, 24, st, nullptr);
    printf("CRASH reading %p\n", (void*)e->ExceptionRecord->ExceptionInformation[1]);
    for (int i = 0; i < n; i++) { HMODULE m = nullptr; char f[MAX_PATH] = ""; GetModuleHandleExA(6, (LPCSTR)st[i], &m); GetModuleFileNameA(m, f, MAX_PATH); printf("  %s+%llx\n", strrchr(f, '\\') ? strrchr(f, '\\') + 1 : "?", (UINT64)st[i] - (UINT64)m); }
    fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); return 0;
}
static int g_fail;
#define CHECK(x) do { bool r_ = (x); if (!r_) g_fail++; printf("%s %s\n", r_ ? "ok  " : "FAIL", #x); fflush(stdout); } while (0)
static void Objects(HMODULE h) {
    auto New = (Obj* (*)(Class*))GetProcAddress(h, "il2cpp_object_new");
    auto NewArr = (Obj* (*)(Class*, uintptr_t))GetProcAddress(h, "il2cpp_array_new");
    auto SetStatic = (void (*)(Field*, void*))GetProcAddress(h, "il2cpp_field_static_set_value");
    auto Collect = (void (*)(int))GetProcAddress(h, "il2cpp_gc_collect");
    Settings off, potato = Preset(2); off.noBlur = 0;
    const char* HD = "UnityEngine.Rendering.HighDefinition";

    // camera: overrides reach the game's own FrameSettings.Override and everything comes back
    Class* fsc = FindClass(HD, "FrameSettings"); size_t fsN = 0x40, total = G.hdMask + 16;
    Obj* cam = New(FindClass(HD, "HDAdditionalCameraData"));
    At<UINT64>(cam, G.hdFs) = ~0ull; At<UINT64>(cam, G.hdFs + 8) = ~0ull; At<UINT64>(cam, G.hdMask) = 0x4;   // stale mask bit, custom settings off
    std::vector<char> before((char*)cam + 0x20, (char*)cam + total);
    ApplyCamera(cam, potato, true); ApplyCamera(cam, potato, true);
    char base[0x40] = {}; *(UINT64*)base = ~0ull; *(UINT64*)(base + 8) = ~0ull;
    void* a[] = { base, (char*)cam + G.hdFs, (char*)cam + G.hdMask };
    Method* ov = nullptr; { void* it = 0; while (Method* m = il2cpp_class_get_methods(fsc, &it)) if (!strcmp(il2cpp_method_get_name(m), "Override")) ov = m; }
    Invoke(ov, nullptr, a);
    auto bit = [&](const char* n) { int v = EnumVal(FindClass(HD, "FrameSettingsField"), n); return (((UINT64*)base)[v >> 6] >> (v & 63)) & 1; };
    CHECK(!bit("ShadowMaps")); CHECK(!bit("SSAO")); CHECK(!bit("VolumetricClouds")); CHECK(bit("OpaqueObjects")); CHECK(bit("TransparentObjects")); CHECK(bit("Postprocess")); CHECK(bit("CustomPass"));
    CHECK(*(float*)(base + G.fsBias) == 0.5f); CHECK(*(int*)(base + G.fsBiasMode) == 1); CHECK(*(int*)(base + G.fsMaxLod) == 1);
    CHECK(At<BYTE>(cam, G.hdCustom) == 1);
    ApplyCamera(cam, off, false);
    CHECK(!memcmp(before.data(), (char*)cam + 0x20, before.size())); CHECK(g_patches.empty());

    // grass
    // Managers whose static constructors need the real engine are stood in for by a block of managed memory.
    auto Fake = [&] { return NewArr(FindClass("System", "Object"), 256); };
    Obj* grass = Fake(); At<BYTE>(grass, G.grassDraw) = 1; SetStatic(G.grassInst, grass);
    ApplyGrass(potato); CHECK(At<BYTE>(grass, G.grassDraw) == 0); ApplyGrass(off); CHECK(At<BYTE>(grass, G.grassDraw) == 1);

    // object distances: trees shrink, loot does not, the game's own later change is respected
    Class *ltc = FindClass("Sons.Lodding", "LodSettingsTypeEnum");
    Obj *mgr = Fake(), *list = Fake(), *arr = NewArr(FindClass("System", "Object"), 2), *def[2];
    for (int i = 0; i < 2; i++) {
        Obj *ls = Fake(), *lr = Fake(); def[i] = Fake(); for (size_t o = 0x20; o < 0x200; o += 8) At<UINT64>(def[i], o) = At<UINT64>(lr, o) = At<UINT64>(ls, o) = 0; At<UINT64>(lr, 0x18) = 0;   /* the array length sits where _lod01 lives */ At<float>(def[i], G.def[4]) = 200; At<float>(def[i], G.def[0]) = 10;
        At<Obj*>(lr, G.r2) = def[i]; At<Obj*>(ls, G.lodRanges) = lr; At<int>(ls, G.lodType) = EnumVal(ltc, i ? "PickUps" : "Trees"); ArrAt<Obj*>(arr, i) = ls;
    }
    At<Obj*>(list, 0x10) = arr; At<int>(list, 0x18) = 2; At<Obj*>(mgr, G.lodList) = list; SetStatic(G.lodInst, mgr);
    ApplyDistances(potato); ApplyDistances(potato);
    CHECK(At<float>(def[0], G.def[4]) == 100); CHECK(At<float>(def[0], G.def[0]) == 10); CHECK(At<float>(def[1], G.def[4]) == 200);
    At<float>(def[0], G.def[4]) = 300; ApplyDistances(potato); CHECK(At<float>(def[0], G.def[4]) == 150);
    Collect(2); PrunePatches();
    ApplyDistances(off); CHECK(At<float>(def[0], G.def[4]) == 300);

    // render scale
    il2cpp_runtime_class_init(G.scaler); Obj* sc = Fake(); At<BYTE>(sc, G.scActive) = 1; At<float>(sc, G.scOverVal) = 0.25f; SetStatic(G.scalerInst, sc);
    ApplyScale(potato); float lo, hi; il2cpp_field_static_get_value(G.scalerMin, &lo); il2cpp_field_static_get_value(G.scalerMax, &hi);
    printf("scale range %.0f..%.0f, override %d value %.3f\n", lo, hi, At<BYTE>(sc, G.scOver), At<float>(sc, G.scOverVal));
    CHECK(At<BYTE>(sc, G.scOver) == 1);
    ApplyScale(off); CHECK(At<BYTE>(sc, G.scOver) == 0); CHECK(At<float>(sc, G.scOverVal) == 0.25f); CHECK(g_patches.empty());

    // leaf-only bushes lose their models and get the very same objects back; berries are untouched
    static std::map<Obj*, const char*> names; auto str = (Obj* (*)(const char*))GetProcAddress(h, "il2cpp_string_new");
    static auto mk = str; G.name = [](Obj* o) -> Obj* { auto i = names.find(o); return mk(i == names.end() ? "?" : i->second); };
    auto Live = [&] { Obj* o = Fake(); At<void*>(o, 0x10) = (void*)1; return o; };
    Obj *man = Live(), *cache = Live(), *dl = Fake(), *da = NewArr(FindClass("System", "Object"), 3), *plant[3], *model[3]; const char* pn[3] = { "LaurelBushALocatorData", "BlueberryBushALocatorData", "FernALocatorData" };
    for (int i = 0; i < 3; i++) { plant[i] = Live(); model[i] = Live(); for (size_t o : G.lodT) At<Obj*>(plant[i], o) = model[i]; names[plant[i]] = pn[i]; ArrAt<Obj*>(da, i) = plant[i]; }
    At<Obj*>(dl, 0x10) = da; At<int>(dl, 0x18) = 3; At<Obj*>(cache, G.cacheData) = dl; At<Obj*>(man, G.locCache) = cache; At<Obj*>(man, G.locBillboards) = nullptr; SetStatic(G.locInst, man);
    ApplyBushes(potato); Collect(2);
    CHECK(!At<Obj*>(plant[0], G.lodT[0]) && !At<Obj*>(plant[0], G.lodT[2]) && !At<Obj*>(plant[2], G.lodT[1])); CHECK(At<Obj*>(plant[1], G.lodT[0]) == model[1]);
    CHECK(g_bushes.size() == 6); CHECK(g_bushPulse > GetTickCount64());
    ApplyBushes(off); CHECK(At<Obj*>(plant[0], G.lodT[0]) == model[0] && At<Obj*>(plant[2], G.lodT[2]) == model[2]); CHECK(g_bushes.empty()); g_bushPulse = 0;
    CHECK(Leafy("FernYoungALocatorData") && !Leafy("YarrowALocatorData") && !Leafy("SalmonberryALocatorData") && !Leafy("TreeMapleALocatorData") && !Leafy("ArrowLeafBalsamRootALocatorData"));

    // textures: the world shrinks, readable things stay, book pages get full size, everything comes back
    struct Tx { int mips, loaded, req; bool stream, ignore; float bias; }; static std::map<Obj*, Tx> tx; static Obj *texArr, *arrArr, *pageArr; static bool clearedAll = true;
    G.mips = [](Obj* o) { return tx[o].mips; }; G.loaded = [](Obj* o) { return tx[o].req >= 0 ? tx[o].req : tx[o].loaded; }; G.streams = [](Obj* o) { return tx[o].stream; };
    G.request = [](Obj* o, int v) { tx[o].req = v; }; G.clearRequest = [](Obj* o) { tx[o].req = -1; }; G.getIgnore = [](Obj* o) { return tx[o].ignore; }; G.setIgnore = [](Obj* o, bool b) { tx[o].ignore = b; };
    G.getBias = [](Obj* o) { return tx[o].bias; }; G.setBias = [](Obj* o, float b) { tx[o].bias = b; }; G.streamCount = []() -> UINT64 { return 7; };
    const char* tn[5] = { "RockAAlbedo", "RockJaggedDetailMapNAS", "UIIconAxe", "LeanToImage", "NSOTextureArray" }; Obj* to[5]; Class* oc = FindClass("System", "Object");
    for (int i = 0; i < 5; i++) { to[i] = Live(); At<void*>(to[i], 0x10) = (void*)(UINT64)(0x1000 + i * 16); names[to[i]] = tn[i]; tx[to[i]] = { 12, 3, -1, i != 1 && i != 4, false, 0 }; }
    texArr = NewArr(oc, 4); for (int i = 0; i < 4; i++) ArrAt<Obj*>(texArr, i) = to[i]; arrArr = NewArr(oc, 1); ArrAt<Obj*>(arrArr, 0) = to[4];
    Obj *book = Live(), *pl = Fake(), *pa = NewArr(oc, 1), *pd = Fake(); At<Obj*>(pd, G.pageImage[0]) = to[3]; ArrAt<Obj*>(pa, 0) = pd; At<Obj*>(pl, 0x10) = pa; At<int>(pl, 0x18) = 1; At<Obj*>(book, G.bookPages[0]) = pl; pageArr = NewArr(oc, 1); ArrAt<Obj*>(pageArr, 0) = book;
    CHECK(G.pageImage[0] && G.pageImage[1] && G.bookPages[0] && G.bookPages[1]);
    g_testAll = [](Obj* type) -> Obj* { return type == G.tex2dType ? texArr : type == G.arrayType ? arrArr : type == G.bookType[0] ? pageArr : nullptr; };
    ApplyTextures(potato); CHECK(tx[to[0]].req == 5); CHECK(tx[to[2]].req == -1 && tx[to[3]].req == -1); CHECK(tx[to[3]].ignore && !tx[to[2]].ignore); CHECK(tx[to[4]].bias == 5); CHECK(tx[to[1]].bias == 0);
    Sleep(4100); ApplyTextures(potato); CHECK(tx[to[1]].bias == 2); CHECK(tx[to[0]].bias == 0 && tx[to[2]].bias == 0);
    ApplyTextures(off); for (Obj* o : to) if (tx[o].req != -1 || tx[o].ignore || tx[o].bias) clearedAll = false; CHECK(clearedAll); CHECK(g_tex.empty()); g_testAll = nullptr;

    // leaves: every pass that was on goes off and exactly those come back; bark, berries and healing plants stay
    static std::map<std::pair<Obj*, std::wstring>, bool> ps; static Obj* mats; G.getPass = [](Obj* m, Obj* p) { return ps[{ m, Str(p) }]; }; G.setPass = [](Obj* m, Obj* p, bool b) { ps[{ m, Str(p) }] = b; };
    Obj* mt[3]; const char* mn[3] = { "TreeMapleABranchesAutumn", "TreeMapleABark", "TreeMapleABranchesAutumn (Instance)" }; mats = NewArr(oc, 3);
    for (int i = 0; i < 3; i++) { mt[i] = Live(); names[mt[i]] = mn[i]; ArrAt<Obj*>(mats, i) = mt[i]; ps[{ mt[i], L"GBuffer" }] = ps[{ mt[i], L"DepthOnly" }] = true; }
    auto ps0 = ps; g_testAll = [](Obj*) -> Obj* { return mats; };
    ApplyLeaves(potato); CHECK((!ps[{ mt[0], L"GBuffer" }] && !ps[{ mt[2], L"DepthOnly" }] && ps[{ mt[1], L"GBuffer" }]));
    ApplyLeaves(off); { bool same = true; for (auto& e : ps0) if (ps[e.first] != e.second) same = false; CHECK(same); } CHECK((!ps[{ mt[0], L"MotionVectors" }])); g_testAll = nullptr;
    CHECK(IsLeaf("VineMapleSapling") && IsLeaf("TreeSpruce30MASnow") && !IsLeaf("ArrowleafBalsamroot") && !IsLeaf("BlueBerryBushOptimized") && !IsLeaf("TreeSpruceABark") && !IsLeaf("LaurelBushALeafPile") && !IsLeaf("TreeSpruceCanopyACustomBillboard") && !IsLeaf("LeafArmorA"));

    // rain: only what was on is switched off, and only that comes back
    static std::map<Obj*, bool> active; G.go = [](Obj* o) { return o; }; G.goActive = [](Obj* o) { return active[o]; }; G.goSet = [](Obj* o, bool b) { active[o] = b; };
    Obj *drop = Live(), *idle = Live(); active[drop] = true; active[idle] = false; HideObject(drop); HideObject(idle);
    CHECK(!active[drop] && g_rainOff.size() == 1); ApplyRain(off); CHECK(active[drop] && !active[idle]);
    printf("carousel layout: options %zx target %zx text %zx, pad %zx menus %zx\n", Off(FindClass("Sons.Gui", "TextCarousel"), "_optionsList"), Off(FindClass("Sons.Gui", "TextCarousel"), "_currentTarget"), Off(FindClass("TMPro", "TMP_Text"), "m_text"), Off(FindClass("Sons.Gameplay", "PlayerRobbyInteraction"), "_tactiPad"), Off(FindClass("Sons.Gui", "RobbyWorldUi"), "_carouselMenus"));
    printf("failures: %d\n", g_fail); fflush(stdout);
}
int main(int c, char** v) {
    if (c > 2 && !strcmp(v[1], "overlay")) {   // draws a sample frame at the player's own resolution
        HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1128, 634, 0, 0, 0, 0); DXGI_SWAP_CHAIN_DESC d{}; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferDesc.Width = 1128; d.BufferDesc.Height = 634; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 1; d.OutputWindow = w; d.Windowed = TRUE;
        auto create = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(LoadLibraryA("d3d11.dll"), "D3D11CreateDeviceAndSwapChain"); IDXGISwapChain* sc; ID3D11Device* dev; ID3D11DeviceContext* ctx;
        if (FAILED(create(0, D3D_DRIVER_TYPE_WARP, 0, 0, 0, 0, D3D11_SDK_VERSION, &d, &sc, &dev, 0, &ctx))) return 1;
        ID3D11Texture2D *bb, *st; sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb); ID3D11RenderTargetView* rt; dev->CreateRenderTargetView(bb, 0, &rt); float col[4] = { .30f, .38f, .31f, 1 }; ctx->ClearRenderTargetView(rt, col);
        Frame f; f.id = 1; f.hud = f.crosshair = true; f.heading = 0.5f; f.day = 12; f.hour = 21; f.minute = 7;
        auto add = [&](float x, float y, float h, float wd, float dist, float hp, UINT c, const wchar_t* n, bool vis, float turn, bool danger) { Mark m; m.x = x; m.y = y; m.h = h; m.w = h * wd; m.dist = dist; m.hp = hp; m.color = c; m.name = n; m.visible = vis; m.turn = turn; m.danger = danger; f.marks.push_back(m); };
        add(.28f, .38f, .34f, .5f, 11, .8f, 0xFF6B5C, L"Каннибал", true, -.4f, true); add(.72f, .45f, .16f, .5f, 26, .2f, 0xD08BFF, L"Близнецы", true, .4f, true); add(.62f, .56f, .05f, 1.1f, 48, 1, 0x9BD982, L"Олень", true, .2f, false);
        add(.40f, .74f, 0, 0, 7, -1, 0xF0B65A, L"Верёвка ×3", true, 0, false); add(.55f, .70f, 0, 0, 12, -1, 0xF0B65A, L"Rope", true, 0, false); add(.88f, .50f, 0, 0, 210, -1, 0x7FC1FF, L"Пещера", true, .6f, false); add(.12f, .50f, 0, 0, 95, -1, 0x63E2CB, L"Друг", true, -.7f, false);
        add(0, 0, 0, 0, 9, 1, 0xFF6B5C, L"", false, 2.4f, true); add(0, 0, 0, 0, 34, 1, 0xFF6B5C, L"", false, -1.7f, true);
        NoteMenu done; done.options = { L"Взять", L"Построить" }; f.note.push_back(done); NoteMenu nm; nm.current = true; nm.selected = 1; nm.options = { L"Взять одежду", L"Иди за мной", L"Возьми палки", L"Построй укрытие", L"Оставайся здесь" }; f.note.push_back(nm); f.noteX = .5f; f.noteY = .62f; f.banner = { L"Готово: было 21 FPS, ещё ЁЪъЫыЭэ стало 29 FPS", L"Отключено только то, что дало прирост: эффекты +9%, рельеф и модели +12%, тени +7%, дальность 70% +6%, разрешение 75% +8%" };
        OverlayDraw(sc, f); D3D11_TEXTURE2D_DESC t; bb->GetDesc(&t); t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; dev->CreateTexture2D(&t, 0, &st); ctx->CopyResource(st, bb); D3D11_MAPPED_SUBRESOURCE m; ctx->Map(st, 0, D3D11_MAP_READ, 0, &m);
        Gdiplus::GdiplusStartupInput in; ULONG_PTR tk; Gdiplus::GdiplusStartup(&tk, &in, 0); Gdiplus::Bitmap b(t.Width, t.Height, PixelFormat32bppRGB);
        for (UINT y = 0; y < t.Height; y++) for (UINT x = 0; x < t.Width; x++) { BYTE* p = (BYTE*)m.pData + y * m.RowPitch + x * 4; b.SetPixel(x, y, Gdiplus::Color(p[0], p[1], p[2])); }
        CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png); wchar_t fn[MAX_PATH]; swprintf_s(fn, L"%hs\\overlay.png", v[2]); printf("save %d\n", b.Save(fn, &png, nullptr)); fflush(stdout); TerminateProcess(GetCurrentProcess(), 0);
    }
    if (c > 2 && !strcmp(v[1], "engine")) {
        AddVectoredExceptionHandler(1, OnCrash);
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        char p[MAX_PATH]; sprintf_s(p, "%s\\GameAssembly.dll", v[2]);
        HMODULE h = LoadLibraryExA(p, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        sprintf_s(p, "%s\\SonsOfTheForest_Data\\il2cpp_data", v[2]);
        ((void (*)(const char*))GetProcAddress(h, "il2cpp_set_data_dir"))(p);
        ((int (*)(const char*))GetProcAddress(h, "il2cpp_init"))("test");
        bool ok = EngineInit(h); printf("init=%d missing=%d\n", ok, EngineMissing()); fflush(stdout);
        if (ok) Objects(h);
        TerminateProcess(GetCurrentProcess(), ok ? 0 : 1);
    }
    if (c > 3 && !strcmp(v[1], "menu")) {   // test.exe menu <folder> <screenshot>: paints every tab over a real picture of the game, shows no window
        AddVectoredExceptionHandler(1, OnCrash);
        HWND w = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"dummy", WS_POPUP, 0, 0, 1920, 1080, 0, 0, 0, 0); RECT wr; GetWindowRect(w, &wr); printf("window %ld x %ld\n", wr.right, wr.bottom); MenuCreate(GetModuleHandleW(0));
        g_status.ready = true; g_status.fps = 57; g_status.upscaler = true; g_status.scaleMin = 50;
        int GW = wr.right, GH = wr.bottom, qw = GW / 4, qh = GH / 4; wchar_t src[MAX_PATH]; swprintf_s(src, L"%hs", v[3]); Gdiplus::Bitmap pic(src), big(GW, GH, PixelFormat32bppRGB), q(qw, qh, PixelFormat32bppRGB);
        { Gdiplus::Graphics g(&big); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.DrawImage(&pic, 0, 0, GW, GH); Gdiplus::Graphics h(&q); h.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); h.DrawImage(&big, 0, 0, qw, qh); }
        std::vector<UINT> quarter(qw * qh); for (int y = 0; y < qh; y++) for (int x = 0; x < qw; x++) { Gdiplus::Color k; q.GetPixel(x, y, &k); quarter[y * qw + x] = k.GetValue(); }
        CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
        auto shot = [&](int n, int tab, float mx, float my, bool click) {
            std::vector<UINT> p; int ow, oh; MenuShot(w, quarter.data(), qw, qh, tab, mx, my, click, p, ow, oh); Gdiplus::Bitmap out(GW, GH, PixelFormat32bppRGB); { Gdiplus::Graphics g(&out); g.DrawImage(&big, 0, 0, GW, GH); Gdiplus::Bitmap m(ow, oh, ow * 4, PixelFormat32bppPARGB, (BYTE*)p.data()); g.DrawImage(&m, (GW - 860 * ow / 988) / 2 - 64 * ow / 988, (GH - 640 * ow / 988) / 2 - 64 * ow / 988, ow, oh); }
            wchar_t f[MAX_PATH]; swprintf_s(f, L"%hs\\menu%d.png", v[2], n); out.Save(f, &png, nullptr); };
        auto lines = [&](const char* t) { printf("%s: mode %d tex %d dist %d scale %d leaves %d boost %d blur %d | enemies %d range %d zoom %d night %d | palette %d move %d dark %d snow %d\n", t, g_settings.mode, g_settings.tex, g_settings.dist, g_settings.scale, g_settings.noLeaves, g_settings.boost, g_settings.noBlur, g_visuals.enemies, g_visuals.range, g_visuals.zoom, g_visuals.night, g_style.palette, g_style.move, g_style.dark, g_style.snow); fflush(stdout); };
        g_folder = std::wstring(src).substr(0, std::wstring(src).find_last_of(L'\\') + 1) + L"cfg\\"; CreateDirectoryW(g_folder.c_str(), nullptr); if (c > 4) g_style.snow = 0;   // a fifth word: no snow, for measuring
        shot(0, 0, 545, 160, true); lines("performance"); shot(1, 1, 440, 230, false); shot(2, 2, 300, 150, true); lines("leaves on"); shot(3, 3, 300, 150, true); lines("enemies off"); shot(4, 4, 700, 380, true); lines("night"); shot(5, 5, 300, 200, false);
        shot(6, 0, 300, 160, true); lines("original"); g_style.palette = 5; g_style.snow = 0; shot(7, 2, -1000, -1000, false); ConfigScan(); for (auto n : std::vector<std::wstring>(g_configs)) ConfigDelete(n); g_style.palette = 0; g_style.snow = c > 4 ? 0 : 1; shot(8, 6, -1000, -1000, false); CHECK(g_configs.empty());
        Settings s = g_settings; Visuals v = g_visuals; Style y = g_style; auto save = [&](const wchar_t* n) { ConfigSave(n, s, v, y, false); }; save(L""); save(L"Лес без лагов"); save(L"Ночь: пещеры?"); save(L"CON"); save(L"Для друга"); CHECK(g_configs.size() == 5); shot(9, 6, 400, 300, false);
        ConfigRename(L"Для друга", L"для друга 2"); CHECK(g_configName == L"для друга 2"); ConfigRename(L"CON_", L"Конфиг 1"); CHECK(g_configs.size() == 5); s = Preset(2); s.mode = 3; s.dist = 55; v.range = 225; y.palette = 9; ConfigSave(L"Лес без лагов", s, v, y, false); { Settings a; Visuals b; Style q; ConfigLoad(L"Лес без лагов", a, b, q); CHECK(a.dist != 55); }
        ConfigSave(L"Лес без лагов", s, v, y, true); { Settings a; Visuals b; Style q; ConfigLoad(L"Лес без лагов", a, b, q); CHECK(!memcmp(&a, &s, sizeof a) && !memcmp(&b, &v, sizeof b) && !memcmp(&q, &y, sizeof q)); ConfigLoad(L"нет такого", a, b, q); CHECK(a.dist == 55); }
        save(L"Конфиг с очень длинным названием"); save(L"Potato"); save(L"Ещё один"); CHECK(g_configs.size() == 8); shot(10, 6, 800, 253, true); g_status.fps = 57;
        MenuCost(false); printf("full frame %.2f ms, idle frame %.2f ms\n", MenuCost(false), MenuCost(true)); fflush(stdout); return 0;
    }
}
