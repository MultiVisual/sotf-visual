// Talks to the game through the public IL2CPP API. No game code is patched:
// only settings values are changed, and every original value is kept so it can be put back.
#include "il2cpp.h"
#include <map>
#include <algorithm>

// ---- Memory patches: remember the original, notice when the game changes the value itself ----
struct Patch { uintptr_t handle; size_t off; int size; UINT64 orig, set; };
static std::map<std::pair<Obj*, size_t>, Patch> g_patches;
static UINT64 ReadN(Obj* o, size_t off, int n) { UINT64 v = 0; memcpy(&v, (char*)o + off, n); return v; }
static void WriteN(Obj* o, size_t off, int n, UINT64 v) { memcpy((char*)o + off, &v, n); }
static Patch& Track(Obj* o, size_t off, int size) {
    auto key = std::make_pair(o, off);
    auto it = g_patches.find(key);
    if (it != g_patches.end() && il2cpp_gchandle_get_target(it->second.handle) != o) {   // object died, address was reused
        il2cpp_gchandle_free(it->second.handle);
        g_patches.erase(it); it = g_patches.end();
    }
    UINT64 cur = ReadN(o, off, size);
    if (it == g_patches.end())
        it = g_patches.emplace(key, Patch{ il2cpp_gchandle_new_weakref(o, false), off, size, cur, cur }).first;
    else if (cur != it->second.set) it->second.orig = cur;
    return it->second;
}
template <class T, class F> static void PatchVal(Obj* o, size_t off, F f) {
    if (!o || !off) return;
    Patch& p = Track(o, off, sizeof(T));
    T orig; memcpy(&orig, &p.orig, sizeof(T));
    T val = f(orig);
    p.set = 0; memcpy(&p.set, &val, sizeof(T));
    WriteN(o, off, sizeof(T), p.set);
}
static void Unpatch(Obj* o, size_t off) {
    auto it = g_patches.find({ o, off });
    if (it == g_patches.end()) return;
    Patch& p = it->second;
    if (il2cpp_gchandle_get_target(p.handle) == o && ReadN(o, off, p.size) == p.set) WriteN(o, off, p.size, p.orig);
    il2cpp_gchandle_free(p.handle);
    g_patches.erase(it);
}
static void PrunePatches() {
    for (auto it = g_patches.begin(); it != g_patches.end();)
        if (il2cpp_gchandle_get_target(it->second.handle) != it->first.first) { il2cpp_gchandle_free(it->second.handle); it = g_patches.erase(it); }
        else ++it;
}

// ---- Global Unity integers with the same "remember and put back" rule ----
struct IntProp {
    const char* name; int (*get)() = nullptr; void (*set)(int) = nullptr;
    bool held = false; int orig = 0, val = 0;
    void init(const char* g, const char* s) {
        get = (int (*)())il2cpp_resolve_icall(g); set = (void (*)(int))il2cpp_resolve_icall(s);
        if (!get || !set) { Log("missing icall %s", g); g_missing++; }
    }
    void hold(int want, bool raise) {   // raise: never go below the game's own value, otherwise never above it
        if (!get || !set) return;
        int cur = get();
        if (!held || cur != val) orig = cur;
        int v = raise ? (std::max)(orig, want) : (std::min)(orig, want);
        if (cur != v) { set(v); Log("%s %d -> %d (now %d)", name, cur, v, get()); }
        val = get(); held = true;
    }
    void release() {
        if (!held) return;
        held = false;
        if (get() == val && val != orig) { set(orig); Log("%s back to %d", name, orig); }
    }
};
static IntProp pMip{ "textureMipLimit" }, pSkin{ "skinWeights" }, pAniso{ "anisotropic" };

// ---- Resolved game symbols ----
static struct {
    Method *allCameras, *getComponent, *activeTerrains, *updateCull, *upscaleOption, *getRunBg, *setRunBg, *frameCount;
    Obj* hdCamType;
    Class *grass, *cull, *lod, *scaler;
    Field *grassInst, *cullInst, *lodInst, *scalerInst, *scalerMin, *scalerMax;
    size_t grassDraw, cullAsset, cullArray, cullUse, assetList, layerR, layerS, lodList, lodType, lodRanges, r0, r1, r2, scActive, scOver, scOverVal;
    size_t def[5];
    size_t hdCustom, hdFs, hdMask, hdAA, fsBits, fsBias, fsBiasMode, fsMaxLod, fsMaxLodMode;
    float (*getPixErr)(Obj*); void (*setPixErr)(Obj*, float);
    int typeSkip[6], typeBush[4];
    // ground, rain, bushes
    Method *findAll, *find, *refreshTess, *refreshDetail, *bbActive;
    Obj *arrayType, *rainType; Field *msInst, *locInst;
    size_t msTessMax, msTessMin, msTessShadow, msDetail, rainCtl[3], rainOld[3], rainParts, locCache, cacheData, locBillboards, lodT[3], bbIsActive;
    Obj* tex2dType; int (*loaded)(Obj*); void (*request)(Obj*, int); void (*clearRequest)(Obj*); bool (*streams)(Obj*); bool (*getIgnore)(Obj*); void (*setIgnore)(Obj*, bool); UINT64 (*streamCount)();
    Obj* matType; void (*setPass)(Obj*, Obj*, bool); bool (*getPass)(Obj*, Obj*); uintptr_t pass[12];
    Obj* bookType[2]; size_t bookPages[2], pageImage[2];
    float (*getBias)(Obj*); void (*setBias)(Obj*, float); int (*mips)(Obj*); Obj* (*name)(Obj*); Obj* (*go)(Obj*); bool (*goActive)(Obj*); void (*goSet)(Obj*, bool);
    UINT64 fxBits[2], blurBits[2], shadowBits[2], cloudBits[2], motionBits[2], biasMask[2], lodMask[2];
} G;
static void AddBit(UINT64* b, Class* e, const char* name) { int v = EnumVal(e, name); if (v >= 0 && v < 128) b[v >> 6] |= 1ull << (v & 63); }

static const char* kPasses[12] = { "GBuffer", "GBufferWithPrepass", "DepthOnly", "DepthForwardOnly", "Forward", "ForwardOnly", "ShadowCaster", "MotionVectors",
    "TransparentDepthPrepass", "TransparentDepthPostpass", "TransparentBackface", "DistortionVectors" };
bool EngineInit(HMODULE h) {
#define GET(n) n = (n##_t)GetProcAddress(h, #n); if (!n) { Log("missing export " #n); return false; }
    GET(il2cpp_domain_get) GET(il2cpp_domain_get_assemblies) GET(il2cpp_assembly_get_image) GET(il2cpp_thread_current)
    GET(il2cpp_class_from_name) GET(il2cpp_class_get_parent) GET(il2cpp_class_get_type) GET(il2cpp_type_get_object)
    GET(il2cpp_class_get_methods) GET(il2cpp_method_get_name) GET(il2cpp_method_get_param_count) GET(il2cpp_method_get_param)
    GET(il2cpp_type_get_name) GET(il2cpp_free) GET(il2cpp_class_get_field_from_name) GET(il2cpp_field_get_offset)
    GET(il2cpp_field_static_get_value) GET(il2cpp_runtime_invoke) GET(il2cpp_runtime_class_init) GET(il2cpp_object_unbox)
    GET(il2cpp_resolve_icall) GET(il2cpp_gchandle_new) GET(il2cpp_gchandle_new_weakref) GET(il2cpp_gchandle_get_target) GET(il2cpp_gchandle_free)
    GET(il2cpp_object_get_class) GET(il2cpp_class_has_parent) GET(il2cpp_object_new) GET(il2cpp_string_new) GET(il2cpp_gc_wbarrier_set_field) GET(il2cpp_class_get_nested_types) GET(il2cpp_class_get_name)
    if (!il2cpp_domain_get() || !il2cpp_thread_current()) return false;   // runtime is not up yet, try again later
    g_missing = 0;

    const char *UE = "UnityEngine", *HD = "UnityEngine.Rendering.HighDefinition";
    Class* cam = FindClass(UE, "Camera");
    G.allCameras = FindMethod(cam, "get_allCameras");
    G.getComponent = FindMethod(FindClass(UE, "Component"), "GetComponent", { "System.Type" });
    G.activeTerrains = FindMethod(FindClass(UE, "Terrain"), "get_activeTerrains");
    Class* app = FindClass(UE, "Application");
    G.getRunBg = FindMethod(app, "get_runInBackground");
    G.setRunBg = FindMethod(app, "set_runInBackground", { "System.Boolean" });
    G.frameCount = FindMethod(FindClass(UE, "Time"), "get_frameCount");

    pMip.init("UnityEngine.QualitySettings::get_globalTextureMipmapLimit", "UnityEngine.QualitySettings::set_globalTextureMipmapLimit");
    pSkin.init("UnityEngine.QualitySettings::get_skinWeights", "UnityEngine.QualitySettings::set_skinWeights");
    pAniso.init("UnityEngine.QualitySettings::get_anisotropicFiltering", "UnityEngine.QualitySettings::set_anisotropicFiltering");
    G.getPixErr = (float (*)(Obj*))il2cpp_resolve_icall("UnityEngine.Terrain::get_heightmapPixelError");
    G.setPixErr = (void (*)(Obj*, float))il2cpp_resolve_icall("UnityEngine.Terrain::set_heightmapPixelError");
    if (!G.getPixErr || !G.setPixErr) { Log("missing icall heightmapPixelError"); g_missing++; }

    G.grass = FindClass("AdvancedTerrainGrass", "GrassManager");
    G.grassInst = FindField(G.grass, "_instance"); G.grassDraw = Off(G.grass, "DoRenderGrass");

    G.cull = FindClass("", "CullDistanceManager");
    G.cullInst = FindField(G.cull, "Instance"); G.cullAsset = Off(G.cull, "_settingsAsset");
    G.cullArray = Off(G.cull, "_layerCullDistances"); G.cullUse = Off(G.cull, "useDrawDistanceSetting");
    G.updateCull = FindMethod(G.cull, "UpdateCullDistances");
    G.assetList = Off(FindClass("", "CullDistanceSettings"), "_settings");
    Class* layer = FindClass("", "LayerCullDistanceSetting");
    G.layerR = Off(layer, "Renderer"); G.layerS = Off(layer, "Shadows");

    G.lod = FindClass("Sons.Lodding", "LodManager");
    G.lodInst = FindField(G.lod, "instance"); G.lodList = Off(G.lod, "_lodSettings");
    Class* ls = FindClass("Sons.Lodding", "LodSettings");
    G.lodType = Off(ls, "_settingsType"); G.lodRanges = Off(ls, "_lodRanges");
    Class* lr = FindClass("Sons.Lodding", "LodRange");
    G.r0 = Off(lr, "_lod00"); G.r1 = Off(lr, "_lod01"); G.r2 = Off(lr, "_lod02");
    Class* ld = FindClass("Sons.Lodding", "LodRangeDefinition");
    const char* defs[5] = { "_baseEndRange", "_highQualityEndRange", "_mediumQualityEndRange", "_lowQualityEndRange", "_ultraLowQualityEndRange" };
    for (int i = 0; i < 5; i++) G.def[i] = Off(ld, defs[i]);
    Class* lt = FindClass("Sons.Lodding", "LodSettingsTypeEnum");
    // Never touched: loot, player buildings, caves and cliffs, so nothing you need disappears.
    const char* skip[6] = { "PickUps", "BuiltStructure", "CaveEntrance", "MediumCave", "SmallCave", "Cliffs" };
    for (int i = 0; i < 6; i++) G.typeSkip[i] = EnumVal(lt, skip[i]);

    const char* bush[4] = { "Bush", "SmallBush", "Plant", "Moss" };
    for (int i = 0; i < 4; i++) G.typeBush[i] = EnumVal(lt, bush[i]);

    G.findAll = FindMethod(FindClass(UE, "Resources"), "FindObjectsOfTypeAll", { "System.Type" });
    G.find = FindMethod(FindClass(UE, "Object"), "FindObjectsByType", { "System.Type", "UnityEngine.FindObjectsSortMode" });
    Class* t2 = FindClass(UE, "Texture2D"); G.tex2dType = TypeObj(t2);
    G.loaded = Icall<decltype(G.loaded)>("UnityEngine.Texture2D::get_loadedMipmapLevel");
    G.request = Icall<decltype(G.request)>("UnityEngine.Texture2D::set_requestedMipmapLevel"); G.clearRequest = Icall<decltype(G.clearRequest)>("UnityEngine.Texture2D::ClearRequestedMipmapLevel");
    G.streams = Icall<decltype(G.streams)>("UnityEngine.Texture2D::get_streamingMipmaps"); G.streamCount = Icall<decltype(G.streamCount)>("UnityEngine.Texture::get_streamingTextureCount");
    G.getIgnore = Icall<decltype(G.getIgnore)>("UnityEngine.Texture2D::get_ignoreMipmapLimit"); G.setIgnore = Icall<decltype(G.setIgnore)>("UnityEngine.Texture2D::set_ignoreMipmapLimit");
    G.matType = TypeObj(FindClass(UE, "Material"));
    G.setPass = Icall<decltype(G.setPass)>("UnityEngine.Material::SetShaderPassEnabled"); G.getPass = Icall<decltype(G.getPass)>("UnityEngine.Material::GetShaderPassEnabled");
    for (int i = 0; i < 12; i++) if (!G.pass[i]) G.pass[i] = il2cpp_gchandle_new(il2cpp_string_new(kPasses[i]), false);
    Class* pages = FindClass("Sons.Crafting", "BlueprintBookPages"); G.bookType[0] = TypeObj(pages); G.bookPages[0] = Off(pages, "_pages"); G.pageImage[0] = Off(FindClass("Sons.Crafting", "BlueprintBookPageData"), "_pageImage");
    Class* tut = FindClass("Sons.Weapon", "TutorialBookController"); G.bookType[1] = TypeObj(tut); G.bookPages[1] = Off(tut, "_pages");
    { void* it = nullptr; Class* k = nullptr; while (tut && (k = il2cpp_class_get_nested_types(tut, &it))) if (!strcmp(il2cpp_class_get_name(k), "TutorialPageData")) { G.pageImage[1] = Off(k, "_texture"); break; } }
    G.arrayType = TypeObj(FindClass(UE, "Texture2DArray"));
    G.getBias = Icall<decltype(G.getBias)>("UnityEngine.Texture::get_mipMapBias"); G.setBias = Icall<decltype(G.setBias)>("UnityEngine.Texture::set_mipMapBias");
    G.mips = Icall<decltype(G.mips)>("UnityEngine.Texture::get_mipmapCount"); G.name = Icall<decltype(G.name)>("UnityEngine.Object::GetName");
    G.go = Icall<decltype(G.go)>("UnityEngine.Component::get_gameObject"); G.goActive = Icall<decltype(G.goActive)>("UnityEngine.GameObject::get_activeSelf");
    G.goSet = Icall<decltype(G.goSet)>("UnityEngine.GameObject::SetActive");
    Class* ms = FindClass("", "MSColorMapFeature"); G.msInst = FindField(ms, "<Instance>k__BackingField");
    G.msTessMax = Off(ms, "TerrainTessellationMax"); G.msTessMin = Off(ms, "TerrainTessellationMin"); G.msTessShadow = Off(ms, "TerrainTessellationShadowMax"); G.msDetail = Off(ms, "WetnessDetailDistance");
    G.refreshTess = FindMethod(ms, "RefreshTessellationValues"); G.refreshDetail = FindMethod(ms, "RefreshWetnessDetailDistance");
    Class* rt = FindClass("", "RainTypes"); G.rainType = TypeObj(rt);
    G.rainCtl[0] = Off(rt, "RainHeavy"); G.rainCtl[1] = Off(rt, "RainMedium"); G.rainCtl[2] = Off(rt, "RainLight");
    G.rainOld[0] = Off(rt, "RainHeavyOld"); G.rainOld[1] = Off(rt, "RainMediumOld"); G.rainOld[2] = Off(rt, "RainLightOld");
    G.rainParts = Off(FindClass("Sons.Atmosphere", "RainEffectController"), "_rainParticles");
    Class* wm = FindClass("Sons.TerrainDetail", "WorldObjectLocatorManager"); G.locInst = FindField(wm, "_instance");
    G.locCache = Off(wm, "_groupCache"); G.locBillboards = Off(wm, "_cachedBillboards"); G.cacheData = Off(FindClass("", "WorldObjectLocatorGroupCache"), "_locatorDataAssetCache");
    Class* wd = FindClass("", "WorldObjectLocatorData"); G.lodT[0] = Off(wd, "_lod0Transform"); G.lodT[1] = Off(wd, "_lod1Transform"); G.lodT[2] = Off(wd, "_lod2Transform");
    Class* bb = FindClass("Sons.Lodding", "CustomBillboard"); G.bbIsActive = Off(bb, "_isActive"); G.bbActive = FindMethod(bb, "SetActive", { "System.Boolean" });

    G.scaler = FindClass("Sons.Quality", "DynamicResolutionScaler");
    G.scalerInst = G.scaler ? FindField(il2cpp_class_get_parent(G.scaler), "_instance") : nullptr;
    G.scalerMin = FindField(G.scaler, "_minScreenPercentage"); G.scalerMax = FindField(G.scaler, "_maxScreenPercentage");
    G.scActive = Off(G.scaler, "_active"); G.scOver = Off(G.scaler, "_overrideScaler"); G.scOverVal = Off(G.scaler, "_overrideScalerValue");
    G.upscaleOption = FindMethod(FindClass("Sons.Dlss", "DynamicResUpscaleManager"), "GetDynamicResolutionOption");

    Class* hc = FindClass(HD, "HDAdditionalCameraData");
    G.hdCamType = TypeObj(hc);
    G.hdCustom = Off(hc, "customRenderingSettings"); G.hdFs = Off(hc, "m_RenderingPathCustomFrameSettings");
    G.hdMask = Off(hc, "renderingPathCustomFrameSettingsOverrideMask"); G.hdAA = Off(hc, "antialiasing");
    Class* fs = FindClass(HD, "FrameSettings");   // struct offsets include a 0x10 object header
    G.fsBits = Off(fs, "bitDatas") - 0x10; G.fsBias = Off(fs, "lodBias") - 0x10; G.fsBiasMode = Off(fs, "lodBiasMode") - 0x10;
    G.fsMaxLod = Off(fs, "maximumLODLevel") - 0x10; G.fsMaxLodMode = Off(fs, "maximumLODLevelMode") - 0x10;
    Class* e = FindClass(HD, "FrameSettingsField");
    for (const char* n : { "ContactShadows", "ScreenSpaceShadows", "SSR", "TransparentSSR", "SSAO", "SSGI", "Volumetrics", "ReprojectionForVolumetrics",
        "MotionBlur", "DepthOfField", "Bloom", "ChromaticAberration", "FilmGrain", "Vignette", "LensFlareDataDriven", "LensDistortion",
        "PaniniProjection", "RoughDistortion", "Dithering", "SubsurfaceScattering", "Transmission", "PlanarProbe" }) AddBit(G.fxBits, e, n);
    for (const char* n : { "MotionBlur", "DepthOfField", "ChromaticAberration", "FilmGrain", "LensDistortion", "PaniniProjection" }) AddBit(G.blurBits, e, n);
    AddBit(G.shadowBits, e, "ShadowMaps");
    AddBit(G.cloudBits, e, "VolumetricClouds"); AddBit(G.cloudBits, e, "FullResolutionCloudsForSky");
    AddBit(G.motionBits, e, "ObjectMotionVectors"); AddBit(G.motionBits, e, "TransparentsWriteMotionVector");
    AddBit(G.biasMask, e, "LODBiasMode"); AddBit(G.biasMask, e, "LODBias");
    AddBit(G.lodMask, e, "MaximumLODLevelMode"); AddBit(G.lodMask, e, "MaximumLODLevel");
    VisualsInit();
    Log("engine ready, missing symbols: %d", g_missing);
    return true;
}

// ---- Features ----
static bool CameraWanted(const Settings& s) { return s.noBlur || s.dist != 100 || s.noShadows || s.noClouds || s.noFx || s.lowModels; }
static void ApplyCamera(Obj* d, const Settings& s, bool motionFree);
static void ApplyCameras(const Settings& s) {
    Obj* cams = Invoke(G.allCameras);
    if (!G.hdCamType || !G.hdCustom || !G.hdFs || !G.hdMask) return;
    bool any = CameraWanted(s);
    bool motionFree = false;   // motion vectors are only needed by temporal anti-aliasing and FSR3/DLSS/TAAU
    if (any) {
        if (Obj* str = Invoke(G.upscaleOption)) {
            std::wstring o = Str(str);
            for (auto& c : o) c = towupper(c);
            motionFree = o.find(L'3') == o.npos && o.find(L"DLSS") == o.npos && o.find(L"TAA") == o.npos;
        }
    }
    for (int i = 0, n = ArrLen(cams); i < n; i++) {
        Obj* c = ArrAt<Obj*>(cams, i); if (!c) continue;
        void* a[] = { G.hdCamType };
        if (Obj* d = Invoke(G.getComponent, c, a)) ApplyCamera(d, s, motionFree);
    }
}
static void ApplyCamera(Obj* d, const Settings& s, bool motionFree) {
    size_t bits = G.hdFs + G.fsBits, fs = G.hdFs;
    if (!CameraWanted(s)) {
        for (size_t o : { bits, bits + 8, G.hdMask, G.hdMask + 8, fs + G.fsBias, fs + G.fsBiasMode, fs + G.fsMaxLod, fs + G.fsMaxLodMode, G.hdCustom, G.hdAA }) Unpatch(d, o);
        return;
    }
    UINT64 off[2] = {}, extra[2] = {};
    for (int w = 0; w < 2; w++) {
        if (s.noFx) off[w] |= G.fxBits[w];
        if (s.noBlur) off[w] |= G.blurBits[w];
        if (s.noShadows) off[w] |= G.shadowBits[w];
        if (s.noClouds) off[w] |= G.cloudBits[w];
        if (motionFree && s.noFx && s.noShadows && At<int>(d, G.hdAA) != 2) off[w] |= G.motionBits[w];
        if (s.dist != 100) extra[w] |= G.biasMask[w];
        if (s.lowModels) extra[w] |= G.lodMask[w];
    }
    if (s.noBlur && motionFree) PatchVal<int>(d, G.hdAA, [](int v) { return v == 2 ? 3 : v; });   // temporal anti-aliasing smears in motion, SMAA does not
    else Unpatch(d, G.hdAA);
    bool wasCustom = false;
    PatchVal<BYTE>(d, G.hdCustom, [&](BYTE o) { wasCustom = o != 0; return (BYTE)1; });
    for (int w = 0; w < 2; w++) {
        PatchVal<UINT64>(d, bits + 8 * w, [&](UINT64 o) { return o & ~off[w]; });
        PatchVal<UINT64>(d, G.hdMask + 8 * w, [&](UINT64 o) { return (wasCustom ? o : 0) | off[w] | extra[w]; });
    }
    if (s.dist != 100) {
        PatchVal<int>(d, fs + G.fsBiasMode, [](int) { return 1; });              // scale the game's own quality value
        PatchVal<float>(d, fs + G.fsBias, [&](float) { return s.dist / 100.f; });
    } else { Unpatch(d, fs + G.fsBiasMode); Unpatch(d, fs + G.fsBias); }
    if (s.lowModels) {
        PatchVal<int>(d, fs + G.fsMaxLodMode, [](int) { return 1; });            // skip the most detailed model
        PatchVal<int>(d, fs + G.fsMaxLod, [](int) { return 1; });
    } else { Unpatch(d, fs + G.fsMaxLodMode); Unpatch(d, fs + G.fsMaxLod); }
}
static void ScaleRange(Obj* o, size_t off, float k, float keep) {   // the first `keep` metres are never shortened
    if (k >= 1) Unpatch(o, off);
    else PatchVal<float>(o, off, [&](float v) { return v <= 0 ? v : (std::max)(v * k, (std::min)(v, keep)); });
}
static ULONGLONG g_bushPulse;   // for a few seconds after a switch bushes are "out of range", so the game rebuilds them
static void ApplyDistances(const Settings& s) {
    static bool was = false;
    float k = s.dist / 100.f; bool pulse = GetTickCount64() < g_bushPulse;
    if (k >= 1 && !was && !pulse) return;
    if (Obj* m = StaticObj(G.lodInst)) {
        Obj* list = G.lodList ? At<Obj*>(m, G.lodList) : nullptr;
        Obj* items = list ? At<Obj*>(list, 0x10) : nullptr;
        int n = list ? (std::min)(At<int>(list, 0x18), ArrLen(items)) : 0;
        for (int i = 0; i < n; i++) {
            Obj* e = ArrAt<Obj*>(items, i); if (!e || !G.lodRanges) continue;
            int type = At<int>(e, G.lodType);
            if (std::find(G.typeSkip, G.typeSkip + 6, type) != G.typeSkip + 6) continue;
            Obj* r = At<Obj*>(e, G.lodRanges); if (!r) continue;
            size_t part[3] = { G.r0, G.r1, G.r2 }; float keep[3] = { 12, 18, 30 };
            for (int p = 0; p < 3; p++) if (Obj* d = part[p] ? At<Obj*>(r, part[p]) : nullptr)
                for (size_t o : G.def) if (o) {
                    if (pulse && std::find(G.typeBush, G.typeBush + 4, type) != G.typeBush + 4) PatchVal<float>(d, o, [](float v) { return (std::min)(v, 0.5f); });
                    else ScaleRange(d, o, k, keep[p]);
                }
        }
    }
    if (Obj* m = StaticObj(G.cullInst)) {
        Obj* asset = G.cullAsset ? At<Obj*>(m, G.cullAsset) : nullptr;
        Obj* list = asset && G.assetList ? At<Obj*>(asset, G.assetList) : nullptr;
        Obj* items = list ? At<Obj*>(list, 0x10) : nullptr;
        int n = list ? (std::min)(At<int>(list, 0x18), ArrLen(items)) : 0;
        for (int i = 0; i < n; i++) if (Obj* e = ArrAt<Obj*>(items, i)) { ScaleRange(e, G.layerR, k, 80); ScaleRange(e, G.layerS, k, 20); }
        if (n && At<BYTE>(m, G.cullUse)) Invoke(G.updateCull, m);
    }
    was = k < 1 || pulse;
}
static void ApplyGrass(const Settings& s) {
    Obj* g = StaticObj(G.grassInst); if (!g || !G.grassDraw) return;
    if (s.noGrass) PatchVal<BYTE>(g, G.grassDraw, [](BYTE) { return (BYTE)0; }); else Unpatch(g, G.grassDraw);
}
static void ApplyScale(const Settings& s) {
    Obj* o = StaticObj(G.scalerInst); if (!o || !G.scActive || !G.scOver || !G.scOverVal) return;
    float lo = 0, hi = 100;
    if (G.scalerMin && G.scalerMax) { il2cpp_field_static_get_value(G.scalerMin, &lo); il2cpp_field_static_get_value(G.scalerMax, &hi); }
    { std::lock_guard<std::mutex> l(g_lock); g_status.upscaler = At<BYTE>(o, G.scActive) != 0; g_status.scaleMin = (int)lo; g_status.scaleMax = (int)hi; }
    if (s.scale && hi > lo) {
        float v = (std::min)(1.f, (std::max)(0.f, (s.scale - lo) / (hi - lo)));
        PatchVal<BYTE>(o, G.scOver, [](BYTE) { return (BYTE)1; });
        PatchVal<float>(o, G.scOverVal, [&](float) { return v; });
    } else { Unpatch(o, G.scOver); Unpatch(o, G.scOverVal); }
}
static void ApplyTerrain(const Settings& s) {
    static std::map<Obj*, std::pair<float, float>> held;   // terrain -> original, ours
    if (!G.getPixErr || !G.setPixErr || (s.dist == 100 && held.empty())) return;
    Obj* arr = Invoke(G.activeTerrains);
    std::map<Obj*, std::pair<float, float>> now;
    for (int i = 0, n = ArrLen(arr); i < n; i++) {
        Obj* t = ArrAt<Obj*>(arr, i); if (!t) continue;
        float cur = G.getPixErr(t), orig = cur;
        auto it = held.find(t); if (it != held.end() && it->second.second == cur) orig = it->second.first;
        float want = s.dist == 100 ? orig : (std::max)(orig, s.dist > 60 ? 10.f : 20.f);
        if (want != cur) G.setPixErr(t, want);
        if (s.dist != 100) now[t] = { orig, G.getPixErr(t) };
    }
    held.swap(now);
}

static std::string Name(Obj* o) { std::string r; for (wchar_t c : Str(Alive(o) && G.name ? G.name(o) : nullptr)) r += c < 128 ? (char)c : '?'; return r; }

// Only the world gets smaller textures. Books, maps, notes, icons and the player's hands keep theirs, and book pages even get full size.
//  - most textures are streamed: Unity is asked for a smaller version of each one, which really frees video memory;
//  - ground arrays and tiled rock relief ignore such limits, so a mip bias makes the card read their small versions.
// Textures are remembered by their native address, because Unity throws the managed wrappers away.
struct TexState { bool req = false, page = false, seen = false, world = false; float bias = 0, orig = 0; };
static std::map<void*, TexState> g_tex;
static std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower(c); return s; }
static bool Has(const std::string& s, std::initializer_list<const char*> l) { for (const char* w : l) if (s.find(w) != s.npos) return true; return false; }
static bool Readable(const std::string& low) {
    return !low.compare(0, 2, "ui") || Has(low, { "icon", "book", "page", "blueprint", "tutorial", "note", "paper", "photo", "poster", "magazine", "letter", "document", "email", "gps", "minimap", "worldmap", "tactipad",
        "screen", "font", "logo", "watch", "cursor", "hand", "player", "sleeve", "flashlight", "inventory", "crosshair", "instruction" });
}
static bool World(const std::string& low) { return Has(low, { "rock", "cliff", "stone", "gravel", "pebble", "sand", "moss", "dirt", "ground", "bark", "terrain", "mud", "cave", "boulder", "beach", "detail" }); }
static Obj* (*g_testAll)(Obj*);   // stands in for the engine in test.cpp
static Obj* AllOf(Obj* type) { if (g_testAll) return g_testAll(type); void* a[] = { type }; return type ? Invoke(G.findAll, nullptr, a) : nullptr; }
static void SetBias(Obj* t, TexState& e, float want) { if (!e.bias) e.orig = G.getBias(t); G.setBias(t, want); e.bias = G.getBias(t); }
static void FindPages() {   // the pages themselves, whatever they are called
    for (int k = 0; k < 2; k++) {
        Obj* arr = AllOf(G.bookType[k]);
        for (int i = 0, n = ArrLen(arr); i < n; i++) {
            Obj* o = ArrAt<Obj*>(arr, i); Obj* list = Alive(o) && G.bookPages[k] ? At<Obj*>(o, G.bookPages[k]) : nullptr; Obj* items = list ? At<Obj*>(list, 0x10) : nullptr;
            for (int j = 0, c = list ? (std::min)(At<int>(list, 0x18), ArrLen(items)) : 0; j < c; j++) {
                Obj* p = ArrAt<Obj*>(items, j); Obj* t = p && G.pageImage[k] ? At<Obj*>(p, G.pageImage[k]) : nullptr; if (!Alive(t)) continue;
                TexState& e = g_tex[At<void*>(t, 0x10)]; e.seen = true;
                if (!e.page && G.streams(t) && !G.getIgnore(t)) { G.setIgnore(t, true); e.page = true; }
            }
        }
    }
}
static void ApplyTextures(const Settings& s) {
    static ULONGLONG next, settle; static int applied; static UINT64 count;
    if (!G.getBias || !G.setBias || !G.mips || !G.name || !G.loaded || !G.request || !G.clearRequest || !G.streams || !G.getIgnore || !G.setIgnore) return;
    ULONGLONG now = GetTickCount64();
    if (!s.tex) {
        if (!applied) return;
        for (Obj* arr : { AllOf(G.tex2dType), AllOf(G.arrayType) }) for (int i = 0, n = ArrLen(arr); i < n; i++) {
            Obj* t = ArrAt<Obj*>(arr, i); if (!Alive(t)) continue;
            auto e = g_tex.find(At<void*>(t, 0x10)); if (e == g_tex.end()) continue;
            if (e->second.req) G.clearRequest(t);
            if (e->second.page) G.setIgnore(t, false);
            if (e->second.bias) G.setBias(t, e->second.orig);
        }
        Log("textures are back"); g_tex.clear(); applied = 0; next = settle = 0; return;
    }
    if (applied != s.tex || now > next) {
        next = now + 15000; UINT64 c = G.streamCount ? G.streamCount() : now;
        if (applied != s.tex || c != count) {   // look again only when the game has loaded something new
            bool changed = applied != s.tex; applied = s.tex; count = c; int asked = 0; FindPages();
            Obj* arr = AllOf(G.arrayType);
            for (int i = 0, n = ArrLen(arr); i < n; i++) {
                Obj* t = ArrAt<Obj*>(arr, i); if (!Alive(t) || G.mips(t) < 6) continue;
                TexState& e = g_tex[At<void*>(t, 0x10)]; if (e.seen && !e.world) continue;
                if (!e.seen) { std::string nm = Name(t); e.seen = true; e.world = !Has(Lower(nm), { "light", "noise", "lut" }); if (!e.world) continue; Log("ground textures: %s, %d mips", nm.c_str(), G.mips(t)); }
                SetBias(t, e, (float)s.tex);
            }
            arr = AllOf(G.tex2dType);
            for (int i = 0, n = ArrLen(arr); i < n; i++) {
                Obj* t = ArrAt<Obj*>(arr, i); int m; if (!Alive(t) || (m = G.mips(t)) < 8) continue;
                TexState& e = g_tex[At<void*>(t, 0x10)]; if (e.page || (e.seen && !e.world && !e.req) || (e.seen && !changed)) continue;
                if (!e.seen) { std::string low = Lower(Name(t)); e.seen = true; if (Readable(low)) continue; e.world = World(low); }
                if (G.streams(t)) { G.request(t, (std::min)(s.tex, m - 4)); e.req = true; asked++; }
            }
            if (asked) Log("world textures made smaller: %d of %d", asked, ArrLen(arr));
            settle = now + 4000;
        }
    }
    if (settle && now > settle) {   // what is still sharp by now cannot be made smaller, so it gets the bias
        settle = 0; int fixed = 0; Obj* arr = AllOf(G.tex2dType);
        for (int i = 0, n = ArrLen(arr); i < n; i++) {
            Obj* t = ArrAt<Obj*>(arr, i); if (!Alive(t)) continue;
            auto e = g_tex.find(At<void*>(t, 0x10)); if (e == g_tex.end() || !e->second.world || e->second.page) continue;
            int m = G.mips(t), miss = (std::min)(s.tex, m - 4) - G.loaded(t); if (miss <= 0 && !e->second.bias) continue;
            if (!e->second.bias && fixed++ < 10) Log("sharp texture: %s, %d mips, loaded %d", Name(t).c_str(), m, G.loaded(t));
            SetBias(t, e->second, (float)(std::max)(0, miss));
        }
        if (fixed) Log("sharp textures brought in line: %d", fixed);
    }
}
// Leaves are their own materials, separate from bark. Switching off every drawing pass of such a material costs nothing and
// leaves trunks, branches, collisions and chopping as they are.
static bool IsLeaf(const std::string& n) {
    static const char* p[] = { "TreeArbutusALeaf", "TreeBirchALeaves", "TreeGenericASmallALeaves", "TreeMapleABranches", "TreeOakALeaf", "TreeSpruceABranches", "TreeSpruceBranchesSeedlings",
        "RedMaple", "VineMaple", "BeakedHazel", "LaurelBushA", "CaliforniaLilacBushA", "SitkaWillowBushA", "Rhododendron", "FernALeaf", "FernYoungA", "RockFernALeaf", "DogwoodSeedlingALeaf", "CommonJuniperA", "MAT_FallingLeaves" };
    if (n.find("LeafPile") != n.npos || n.find("Billboard") != n.npos) return false;
    for (const char* s : p) if (!n.compare(0, strlen(s), s)) return true;
    return !n.compare(0, 10, "TreeSpruce") && n.find("Snow") != n.npos;   // snow lying on needles that are no longer there
}
static std::string BaseName(const std::string& n) { return n.substr(0, n.find(" (Instance)")); }
static void ApplyLeaves(const Settings& s) {
    static std::map<std::string, UINT> off;   // material -> passes we switched off
    static ULONGLONG next; static bool on;
    if (!G.setPass || !G.getPass || !G.name || (!s.noLeaves && !on) || (s.noLeaves && GetTickCount64() < next)) return;
    next = GetTickCount64() + 20000; Obj* arr = AllOf(G.matType); int fresh = 0;
    for (int i = 0, n = ArrLen(arr); i < n; i++) {
        Obj* m = ArrAt<Obj*>(arr, i); if (!Alive(m)) continue;
        std::string nm = Name(m); if (!IsLeaf(nm)) continue;
        UINT& mask = off[BaseName(nm)];
        for (int k = 0; k < 12; k++) {
            Obj* pass = il2cpp_gchandle_get_target(G.pass[k]);
            if (!s.noLeaves) { if (mask >> k & 1) G.setPass(m, pass, true); }
            else if (G.getPass(m, pass)) { if (!mask) fresh++; mask |= 1u << k; G.setPass(m, pass, false); }
        }
    }
    if (fresh) Log("leaf materials hidden: %d", fresh);
    if (!s.noLeaves) { Log("leaves are back"); off.clear(); next = 0; }
    on = s.noLeaves != 0;
}
static void ApplyGround(const Settings& s) {
    Obj* m = G.msInst ? StaticObj(G.msInst) : nullptr; static bool flat;
    if (!Alive(m) || (!s.lowModels && !flat)) return;
    int before = At<int>(m, G.msTessMax); float detail = At<float>(m, G.msDetail);
    if (s.lowModels) {   // no tessellation, surface relief only right at your feet
        for (size_t o : { G.msTessMax, G.msTessMin, G.msTessShadow }) PatchVal<int>(m, o, [](int v) { return (std::min)(v, 1); });
        PatchVal<float>(m, G.msDetail, [](float v) { return (std::min)(v, 2.f); });
    } else for (size_t o : { G.msTessMax, G.msTessMin, G.msTessShadow, G.msDetail }) Unpatch(m, o);
    flat = s.lowModels != 0;
    if (before != At<int>(m, G.msTessMax) || detail != At<float>(m, G.msDetail)) { Invoke(G.refreshTess, m); Invoke(G.refreshDetail, m); }
}

static std::vector<uintptr_t> g_rainOff;   // rain objects we switched off
static void HideObject(Obj* go) {
    if (!Alive(go) || !G.goActive(go)) return;
    G.goSet(go, false);
    for (uintptr_t h : g_rainOff) if (il2cpp_gchandle_get_target(h) == go) return;
    g_rainOff.push_back(il2cpp_gchandle_new_weakref(go, false));
}
static void ApplyRain(const Settings& s) {
    static uintptr_t found; static ULONGLONG next;
    if (!G.go || !G.goActive || !G.goSet) return;
    if (!s.noRain) {
        for (uintptr_t h : g_rainOff) { Obj* g = il2cpp_gchandle_get_target(h); if (Alive(g)) G.goSet(g, true); il2cpp_gchandle_free(h); }
        g_rainOff.clear(); if (found) il2cpp_gchandle_free(found); found = 0; next = 0; return;
    }
    if (GetTickCount64() > next) {
        next = GetTickCount64() + 10000; int sort = 0; void* a[] = { G.rainType, &sort };
        Obj* arr = G.rainType ? Invoke(G.find, nullptr, a) : nullptr; if (found) il2cpp_gchandle_free(found); found = arr ? il2cpp_gchandle_new(arr, false) : 0;
    }
    Obj* arr = found ? il2cpp_gchandle_get_target(found) : nullptr;
    for (int i = 0, n = ArrLen(arr); i < n; i++) {
        Obj* r = ArrAt<Obj*>(arr, i); if (!Alive(r)) continue;
        for (size_t o : G.rainOld) if (o) HideObject(At<Obj*>(r, o));
        for (size_t o : G.rainCtl) {
            Obj* c = o ? At<Obj*>(r, o) : nullptr; Obj* list = Alive(c) && G.rainParts ? At<Obj*>(c, G.rainParts) : nullptr; if (!list) continue;
            Obj* items = At<Obj*>(list, 0x10); int k = (std::min)(At<int>(list, 0x18), ArrLen(items));
            for (int j = 0; j < k; j++) { Obj* p = ArrAt<Obj*>(items, j); if (Alive(p)) HideObject(G.go(p)); }
        }
    }
}

// Bushes that only drop leaves. Berries, healing plants, mushrooms and anything that gives sticks or logs stay.
static bool Leafy(const std::string& n) {
    for (const char* p : { "LaurelBush", "CaliforniaLilacBush", "SitkaWillowBush", "Rhododendron", "Fern", "RockFern", "SnowBrush", "CommonJuniper", "Lupine", "WesternButtercup", "GroundCoverPland", "BlueberryGroundCover", "SilverBurweed", "MossPatch" })
        if (!n.compare(0, strlen(p), p)) return true;
    return false;
}
struct Held { uintptr_t owner, value; size_t off; };   // the game's own handling of a missing model is simply "draw nothing"
static std::vector<Held> g_bushes; static std::vector<uintptr_t> g_bushBoards;
static void ApplyBushes(const Settings& s) {
    static ULONGLONG next; static bool on;
    if (!s.noBushes) {
        if (!on) return;
        for (auto& h : g_bushes) {
            Obj *o = il2cpp_gchandle_get_target(h.owner), *v = il2cpp_gchandle_get_target(h.value);
            if (Alive(o) && !At<Obj*>(o, h.off)) il2cpp_gc_wbarrier_set_field(o, &At<void*>(o, h.off), v);
            il2cpp_gchandle_free(h.owner); il2cpp_gchandle_free(h.value);
        }
        for (uintptr_t h : g_bushBoards) { Obj* b = il2cpp_gchandle_get_target(h); BYTE yes = 1; void* a[] = { &yes }; if (Alive(b)) Invoke(G.bbActive, b, a); il2cpp_gchandle_free(h); }
        Log("bushes are back"); g_bushes.clear(); g_bushBoards.clear(); on = false; next = 0; g_bushPulse = GetTickCount64() + 5000; return;
    }
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 5000;
    Obj* m = G.locInst ? StaticObj(G.locInst) : nullptr; if (!Alive(m) || !G.locCache || !G.cacheData || !G.name) return;
    on = true; size_t had = g_bushes.size(); int kinds = 0;
    Obj* cache = At<Obj*>(m, G.locCache); Obj* list = Alive(cache) ? At<Obj*>(cache, G.cacheData) : nullptr; Obj* items = list ? At<Obj*>(list, 0x10) : nullptr;
    for (int i = 0, n = list ? (std::min)(At<int>(list, 0x18), ArrLen(items)) : 0; i < n; i++) {
        Obj* d = ArrAt<Obj*>(items, i); if (!Alive(d) || !Leafy(Name(d))) continue;
        bool any = false;
        for (size_t o : G.lodT) if (Obj* t = o ? At<Obj*>(d, o) : nullptr) {   // the strong handle keeps the original alive until it goes back
            g_bushes.push_back({ il2cpp_gchandle_new_weakref(d, false), il2cpp_gchandle_new(t, false), o }); At<Obj*>(d, o) = nullptr; any = true;
        }
        kinds += any;
    }
    if (g_bushes.size() != had) { Log("bushes hidden: %d kinds", kinds); g_bushPulse = GetTickCount64() + 5000; }
    Obj* bl = G.locBillboards ? At<Obj*>(m, G.locBillboards) : nullptr; Obj* bi = bl ? At<Obj*>(bl, 0x10) : nullptr;
    struct Ref { Obj* board; int id; };
    for (int i = 0, n = bl ? (std::min)(At<int>(bl, 0x18), ArrLen(bi)) : 0; i < n; i++) {
        Obj* b = ArrAt<Ref>(bi, i).board; if (!Alive(b) || !G.bbIsActive || !At<BYTE>(b, G.bbIsActive) || !Leafy(Name(b))) continue;
        BYTE no = 0; void* a[] = { &no }; Invoke(G.bbActive, b, a); g_bushBoards.push_back(il2cpp_gchandle_new_weakref(b, false));
    }
}

// One failing part must not stop the others, and is not tried again.
static void Part(int id, const char* name, const Settings& s, void (*f)(const Settings&)) {
    static UINT broken; if (broken >> id & 1) return;
    try { f(s); } catch (...) { broken |= 1u << id; Log("error in %s, this part is now off", name); }
}
void EngineTick(const Settings& s) {
    static LARGE_INTEGER freq, last; static int lastFrame = -1; static int n;
    if (Obj* b = Invoke(G.frameCount)) {
        int f = *(int*)il2cpp_object_unbox(b); LARGE_INTEGER t; QueryPerformanceCounter(&t);
        if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
        if (lastFrame >= 0 && t.QuadPart > last.QuadPart) {
            std::lock_guard<std::mutex> l(g_lock);
            g_status.fps = (float)((f - lastFrame) * (double)freq.QuadPart / (t.QuadPart - last.QuadPart));
        }
        lastFrame = f; last = t;
    }
    if (s.lowModels) pSkin.hold(2, false); else pSkin.release();
    if (s.noFx) pAniso.hold(0, false); else pAniso.release();
    Part(0, "camera", s, ApplyCameras); Part(1, "bushes", s, ApplyBushes); Part(2, "distances", s, ApplyDistances); Part(3, "grass", s, ApplyGrass);
    Part(4, "render scale", s, ApplyScale); Part(5, "terrain", s, ApplyTerrain); Part(6, "ground", s, ApplyGround); Part(8, "textures", s, ApplyTextures); Part(9, "leaves", s, ApplyLeaves); Part(7, "rain", s, ApplyRain);
    if (++n % 30 == 0) PrunePatches();
    std::lock_guard<std::mutex> l(g_lock);
    g_status.mip = pMip.get ? pMip.get() : -1;
}

// The game must keep drawing while the menu has the focus.
void EngineMenu(bool open) {
    static int saved = -1;
    BYTE v = 1; void* a[] = { &v };
    if (open && saved < 0) {
        Obj* b = Invoke(G.getRunBg); saved = b ? *(BYTE*)il2cpp_object_unbox(b) : 1;
        Invoke(G.setRunBg, nullptr, a);
    } else if (!open && saved >= 0) { v = (BYTE)saved; saved = -1; Invoke(G.setRunBg, nullptr, a); }
}
void EngineShutdown() {
    Settings off; off.noBlur = 0; EngineTick(off); EngineMenu(false); g_bushPulse = 0;
    while (!g_patches.empty()) { auto k = g_patches.begin()->first; Unpatch(k.first, k.second); }   // cameras that are switched off right now
}
int EngineMissing() { return g_missing; }
