// Draws the markers and HUD straight into the game's picture, just before it is shown.
// One draw call per frame; the game's own Direct3D state is swapped out and back as a whole.
#include "common.h"
#include "theme.h"
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <deque>
#include <cmath>
#include <algorithm>
#include "out/overlay_vs.h"
#include "out/overlay_ps.h"

template <class T> static void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }

// ---- Frame queue: main thread -> render thread, one entry per rendered frame ----
static std::mutex q_lock; static std::deque<Frame> q_frames;
void OverlayPush(Frame&& f) {
    std::lock_guard<std::mutex> l(q_lock);
    if (!q_frames.empty() && q_frames.back().id == f.id) q_frames.back() = std::move(f);
    else q_frames.push_back(std::move(f));
    while (q_frames.size() > 3) q_frames.pop_front();
}

// ---- Drawing ----
struct Vtx { float x, y, u, v; UINT c; };
static std::vector<Vtx> g_v; static float g_sw, g_sh;
static const int A = 1024;                    // atlas size
struct Glyph { short x, y, w, h; float adv; };
struct FontData { Glyph g[0x500]; float line, mid, cap; } static g_font[2];
struct Sprite { float x, y, s; } static const sWhite{ 4, 4, 4 }, sDisc{ 16, 0, 64 }, sArrow{ 84, 0, 64 }, sRing{ 150, 0, 64 };
static UINT Col(UINT rgb, float a) { return (rgb >> 16 & 255) | (rgb & 0xFF00) | (rgb & 255) << 16 | (UINT)(255 * (std::max)(0.f, (std::min)(1.f, a))) << 24; }
static void Vert(float x, float y, float u, float v, UINT c) { g_v.push_back({ x / g_sw * 2 - 1, 1 - y / g_sh * 2, u / A, v / A, c }); }
static void Quad(float x, float y, float w, float h, float u, float v, float uw, float vh, UINT c) {
    Vert(x, y, u, v, c); Vert(x + w, y, u + uw, v, c); Vert(x, y + h, u, v + vh, c);
    Vert(x + w, y, u + uw, v, c); Vert(x + w, y + h, u + uw, v + vh, c); Vert(x, y + h, u, v + vh, c);
}
static void Rect_(float x, float y, float w, float h, UINT c) { Quad(x, y, w, h, sWhite.x + 1, sWhite.y + 1, 1, 1, c); }
static void Disc(float cx, float cy, float r, UINT c) { Quad(cx - r, cy - r, 2 * r, 2 * r, sDisc.x, sDisc.y, sDisc.s, sDisc.s, c); }
static void Pill(float x, float y, float w, float h, UINT c) {
    float r = h / 2, s = sDisc.s;
    Quad(x, y, r, h, sDisc.x, sDisc.y, s / 2, s, c); Rect_(x + r, y, w - h, h, c); Quad(x + w - r, y, r, h, sDisc.x + s / 2, sDisc.y, s / 2, s, c);
}
// Rounded panel in the style of the menu: night glass tinted with the theme, light on the rim. Corners clockwise from the top left.
static void Nine(const Sprite& s, float x, float y, float w, float h, float r, const UINT c[4], bool middle) {
    float X[4] = { x, x + r, x + w - r, x + w }, Y[4] = { y, y + r, y + h - r, y + h }, U[4] = { 0, .5f, .5f, 1 };
    auto col = [&](int i, int j) { UINT o = 0; float u = (X[i] - x) / w, v = (Y[j] - y) / h; for (int b = 0; b < 32; b += 8) { auto q = [&](int n) { return float(c[n] >> b & 255); }; o |= (UINT)((q(0) * (1 - u) + q(1) * u) * (1 - v) + (q(3) * (1 - u) + q(2) * u) * v) << b; } return o; };
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if ((middle || i != 1 || j != 1) && X[i + 1] > X[i] && Y[j + 1] > Y[j]) {
        auto P = [&](int a, int b) { Vert(X[a], Y[b], s.x + U[a] * s.s, s.y + U[b] * s.s, col(a, b)); }; P(i, j); P(i + 1, j); P(i, j + 1); P(i + 1, j); P(i + 1, j + 1); P(i, j + 1); }
}
static Style g_look; static float g_phase; static UINT g_acc, g_acc2;   // copied once per frame
static UINT Paint(Rgb c, float a) { return Col(Hex(c), a); }
static void Panel(float x, float y, float w, float h, float r, float dense) {
    dense *= 0.6f + g_look.dark / 125.f; r = (std::min)(r, (std::min)(w, h) / 2); auto mix = [](float t, float s) { return Mix(kNight, Accent(g_look.palette, t), s); };
    UINT soft[4], fill[4] = { Paint(mix(0, 0.30f), dense), Paint(mix(1, 0.10f), dense), Paint(mix(1, 0.34f), dense), Paint(kNight, dense) }, rim[4] = { Paint(kWhite, 0.75f), Paint(kWhite, 0.22f), Paint(kWhite, 0.42f), Paint(kWhite, 0.16f) };
    for (int i = 3; i > 0; i--) { for (UINT& c : soft) c = Col(0, 0.07f); Nine(sDisc, x - i * 1.5f, y - i * 1.5f + 2, w + i * 3, h + i * 3, r + i * 1.5f, soft, true); }
    Nine(sDisc, x, y, w, h, r, fill, true); Nine(sRing, x, y, w, h, r, rim, false);
}
static void Candy(float x, float y, float w, float h, float r) {
    UINT a = Paint(Accent(g_look.palette, 0, g_phase, g_look.move), 0.94f), b = Paint(Accent(g_look.palette, 1, g_phase, g_look.move), 0.94f), c[4] = { a, b, b, a }, s0 = Paint(kWhite, 0.34f), s1 = Paint(kWhite, 0.03f), s[4] = { s0, s0, s1, s1 }, rim[4] = { Paint(kWhite, 0.8f), Paint(kWhite, 0.3f), Paint(kWhite, 0.45f), Paint(kWhite, 0.2f) };
    r = (std::min)(r, h / 2); Nine(sDisc, x, y, w, h, r, c, true); Nine(sDisc, x + 2, y + 1.5f, w - 4, h * 0.5f, (std::min)(r, h * 0.25f), s, true); Nine(sRing, x, y, w, h, r, rim, false);
}
static void Arrow(float cx, float cy, float r, float ang, UINT c) {   // points up at angle 0
    float s = sinf(ang), k = cosf(ang); auto P = [&](float x, float y, float u, float v) { Vert(cx + (x * k - y * s) * r, cy + (x * s + y * k) * r, sArrow.x + u * sArrow.s, sArrow.y + v * sArrow.s, c); };
    P(-1, -1, 0, 0); P(1, -1, 1, 0); P(-1, 1, 0, 1); P(1, -1, 1, 0); P(1, 1, 1, 1); P(-1, 1, 0, 1);
}
static float Width(const std::wstring& t, int f) { float w = 0; for (wchar_t c : t) if (c < 0x500) w += g_font[f].g[c].adv; return w; }
static void Run(const std::wstring& t, float x, float y, int f, UINT c) {
    for (wchar_t ch : t) { if (ch >= 0x500) continue; const Glyph& g = g_font[f].g[ch]; if (g.w) Quad(x - 2, y, g.w, g.h, g.x, g.y, g.w, g.h, c); x += g.adv; }
}
static void Text(const std::wstring& t, float x, float cy, int f, UINT rgb, float a, int align = 0) {   // cy: the middle of the row; align 0 left, 1 centre
    float y = cy - g_font[f].mid;    if (align) x -= Width(t, f) / 2;
    x = floorf(x + 0.5f); y = floorf(y + 0.5f); UINT sh = Col(0x0B0C10, a * 0.75f);
    Run(t, x - 1, y, f, sh); Run(t, x + 1, y, f, sh); Run(t, x, y - 1, f, sh); Run(t, x, y + 1, f, sh);
    Run(t, x, y, f, Col(rgb, a));
}

static float g_fps; float OverlayFps() { return g_fps; }
static std::mutex s_lock; static std::vector<float> s_ms; static bool s_on;
float OverlaySample(bool start) {
    std::lock_guard<std::mutex> l(s_lock); s_on = start; if (start) { s_ms.clear(); return 0; }
    if (s_ms.size() < 4) return 0;
    std::sort(s_ms.begin(), s_ms.end()); size_t cut = s_ms.size() / 8; double t = 0; for (size_t i = cut; i < s_ms.size() - cut; i++) t += s_ms[i];   // without the odd hitch
    return float(t / (s_ms.size() - 2 * cut));
}
static void Build(const Frame& f, float u) {
    const float cx = g_sw / 2, cy = g_sh / 2, PI = 3.14159265f, cap = g_font[0].cap;
    for (const Mark& m : f.marks) {
        float a = m.dist < 60 ? 1.f : (std::max)(0.55f, 1 - (m.dist - 60) / 400);
        if (!m.visible) continue;
        float x = m.x * g_sw, y = m.y * g_sh, h = m.h * g_sh, w = m.w * g_sh;
        if (h > 14 * u && h < g_sh * 1.5f) {   // corner frame
            float t = (std::max)(1.f, floorf(1.6f * u + 0.5f)), l = floorf(x - w / 2), r = floorf(x + w / 2), top = floorf(y), b = floorf(y + h), n = floorf((std::min)(w, h) * 0.24f);
            for (int pass = 0; pass < 2; pass++) {
                float e = pass ? 0.f : 1.f; UINT c = pass ? Col(m.color, a) : Col(0x0B0C10, a * 0.55f);
                for (float yy : { top, b - t }) { Rect_(l - e, yy - e, n + 2 * e, t + 2 * e, c); Rect_(r - n - e, yy - e, n + 2 * e, t + 2 * e, c); }
                for (float xx : { l, r - t }) { Rect_(xx - e, top - e, t + 2 * e, n + 2 * e, c); Rect_(xx - e, b - n - e, t + 2 * e, n + 2 * e, c); }
            }
        } else { Disc(x, y, 4.2f * u, Col(0x0B0C10, a * 0.7f)); Disc(x, y, 3 * u, Col(m.color, a)); }
        wchar_t d[24]; swprintf_s(d, L"  %.0f м", m.dist);
        float ty = y - cap / 2 - (m.hp >= 0 && m.dist < 80 ? 15 : 10) * u, wn = Width(m.name, 0), wd = Width(d, 0);
        Text(m.name, x - (wn + wd) / 2, ty, 0, m.color, a); Text(d, x - (wn + wd) / 2 + wn, ty, 0, 0xD8D9DE, a * 0.9f);
        if (m.hp >= 0 && m.dist < 80) {
            float bw = 46 * u, bh = (std::max)(3.f, 4 * u), by = y - 8 * u;
            Pill(x - bw / 2 - 1, by - 1, bw + 2, bh + 2, Col(0x0B0C10, a * 0.7f));
            if (m.hp > 0.02f) Pill(x - bw / 2, by, (std::max)(bh, bw * m.hp), bh, Col(m.hp > 0.5f ? 0x9BD982 : m.hp > 0.25f ? 0xF0B65A : 0xFF6B5C, a));
        }
    }
    for (const Mark& m : f.marks) if (m.danger && !m.visible && m.dist < 45) {   // enemy close by but out of sight
        float r = 118 * u, k = 1 - m.dist / 45, px = cx + sinf(m.turn) * r, py = cy - cosf(m.turn) * r;
        Arrow(px, py, 12.5f * u, m.turn, Col(0x0B0C10, 0.3f + 0.4f * k)); Arrow(px, py, 10.5f * u, m.turn, Col(m.color, 0.45f + 0.55f * k));
    }
    if (f.crosshair) for (int p = 0; p < 2; p++) {
        UINT c = p ? Col(0xF4F6F1, 0.95f) : Col(0x0B0C10, 0.6f); float e = p ? 0.f : 1.f, t = (std::max)(1.f, floorf(1.5f * u + 0.5f)), g = 5 * u, n = 6 * u, X = floorf(cx - t / 2), Y = floorf(cy - t / 2);
        Rect_(X - g - n - e, Y - e, n + 2 * e, t + 2 * e, c); Rect_(X + t + g - e, Y - e, n + 2 * e, t + 2 * e, c);
        Rect_(X - e, Y - g - n - e, t + 2 * e, n + 2 * e, c); Rect_(X - e, Y + t + g - e, t + 2 * e, n + 2 * e, c); Rect_(X - e, Y - e, t + 2 * e, t + 2 * e, c);
    }
    if (f.hud) {
        float w = 440 * u, h = 30 * u, x = cx - w / 2, y = 12 * u, span = PI;   // the strip shows half a turn
        Panel(x, y, w, h, h / 2, 0.62f);
        auto at = [&](float ang, float& px, float& a) { float d = remainderf(ang - f.heading, 2 * PI), k = fabsf(d) / (span / 2); px = cx + d / (span / 2) * (w / 2 - 20 * u); a = 1 - k * k * k; return k < 1; };
        static const wchar_t* names[] = { L"С", L"СВ", L"В", L"ЮВ", L"Ю", L"ЮЗ", L"З", L"СЗ" }; float px, a;
        for (int i = 0; i < 24; i++) {
            if (!at(i * PI / 12, px, a)) continue;
            if (i % 3) Rect_(floorf(px), y + h / 2 - 3 * u, 1, 6 * u, Col(0xD8D9DE, a * 0.5f));
            else Text(names[i / 3], px, y + h / 2, 0, i % 6 ? 0xB9BBC4 : i ? 0xFFFAF4 : g_acc, a, 1);
        }
        for (const Mark& m : f.marks) if (m.danger && at(f.heading + m.turn, px, a)) Disc(px, y + h - 4 * u, 2.6f * u, Col(m.color, a));
        Arrow(cx, y - 1 * u, 5 * u, PI, Col(g_acc, 1));
        wchar_t b[64] = L""; if (f.day >= 0) swprintf_s(b, L"День %d   %02d:%02d   %.0f FPS", f.day, f.hour, f.minute, g_fps); else swprintf_s(b, L"%.0f FPS", g_fps);
        Text(b, cx, y + h + 8 * u + cap / 2, 0, 0xD8D9DE, 0.95f, 1);
    }
}

static void BuildNote(const Frame& f, float u) {
    float line = floorf(g_font[1].line * 1.12f), pad = 16 * u, w = 0; int rows = 0;
    struct Row { std::wstring text; bool on, done; }; std::vector<Row> list;
    for (const NoteMenu& m : f.note) {
        int n = (int)m.options.size();
        if (!m.current) { list.push_back({ m.options[m.selected], false, true }); continue; }   // choices already made
        int from = (std::max)(0, (std::min)(m.selected - 4, n - 9)); for (int i = from; i < n && i < from + 9; i++) list.push_back({ m.options[i], i == m.selected, false });
    }
    for (Row& r : list) { w = (std::max)(w, Width(r.text, 1)); rows++; }
    if (!rows) return;
    w += pad * 2 + 22 * u; float h = rows * line + pad * 1.5f;
    float x = floorf((std::max)(12 * u, (std::min)(f.noteX * g_sw - w / 2, g_sw - w - 12 * u))), y = floorf((std::max)(70 * u, (std::min)(f.noteY * g_sh - h / 2, g_sh - h - 12 * u)));
    Panel(x, y, w, h, 20 * u, 0.93f);
    float ty = y + pad * 0.75f;
    for (Row& r : list) {
        if (r.on) { Candy(x + 7 * u, ty, w - 14 * u, line, line / 2); Run(r.text, floorf(x + pad + 10 * u + 0.5f), floorf(ty + line / 2 - g_font[1].mid + 0.5f), 1, Col(g_acc2, 1)); }
        else Text(r.text, x + pad + (r.done ? 0 : 10 * u), ty + line / 2, 1, r.done ? g_acc : 0xFFFAF4, r.done ? 0.9f : 1);
        ty += line;
    }
}

static void BuildBanner(const Frame& f, float u) {
    std::vector<std::wstring> lines; float limit = g_sw * 0.8f, w = 0;   // long lines wrap at spaces
    for (size_t i = 0; i < f.banner.size(); i++) {
        int font = i ? 0 : 1; std::wstring line;
        for (size_t a = 0; a < f.banner[i].size();) { size_t b = f.banner[i].find(L' ', a); if (b == std::wstring::npos) b = f.banner[i].size(); std::wstring word = f.banner[i].substr(a, b - a), next = line.empty() ? word : line + L" " + word;
            if (!line.empty() && Width(next, font) > limit) { lines.push_back((i ? L"0" : L"1") + line); line = word; } else line = next; a = b + 1; }
        lines.push_back((i ? L"0" : L"1") + line);
    }
    float h = 0, last = 0; for (auto& l : lines) { int font = l[0] - L'0'; float cap = g_font[font].cap; w = (std::max)(w, Width(l.substr(1), font)); h += cap + (last ? 13 * u : 0); last = cap; }   // from the top of the first capital to the foot of the last one
    float p = 18 * u, x = floorf(g_sw / 2 - w / 2 - p), y = floorf(g_sh * 0.16f); Panel(x, y, w + 2 * p, h + 2 * p, 24 * u, 0.95f);
    y += p; for (auto& l : lines) { int font = l[0] - L'0'; float cap = g_font[font].cap; Text(l.substr(1), g_sw / 2, y + cap / 2, font, font ? g_acc : 0xD8D9DE, 1, 1); y += cap + 13 * u; }
}

// ---- Atlas: glyphs are drawn once with Windows' own font renderer ----
static void MakeAtlas(std::vector<BYTE>& px, float u) {
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), A, -A, 1, 32, BI_RGB }; void* bits;
    HDC dc = CreateCompatibleDC(nullptr); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0); HGDIOBJ old = SelectObject(dc, bm);
    memset(bits, 0, A * A * 4); SetTextColor(dc, 0xFFFFFF); SetBkMode(dc, TRANSPARENT);
    int x = 0, y = 70; const int sizes[2] = { (std::max)(13, (int)(18 * u + 0.5f)), (std::max)(18, (int)(26 * u + 0.5f)) };
    for (int f = 0; f < 2; f++) {
        HFONT font = nullptr; HGDIOBJ of = nullptr;
        for (const wchar_t* face : { L"Bahnschrift SemiBold", L"Segoe UI Semibold" }) {   // the first one that is really installed
            if (font) { SelectObject(dc, of); DeleteObject(font); }
            font = CreateFontW(-sizes[f], 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face); of = SelectObject(dc, font); wchar_t got[LF_FACESIZE] = L""; GetTextFaceW(dc, LF_FACESIZE, got); if (!_wcsicmp(got, face)) break;
        }
        TEXTMETRICW tm; GetTextMetricsW(dc, &tm); g_font[f].line = (float)tm.tmHeight; int h = tm.tmHeight + 2;
        for (int c = 32; c < 0x500; c++) {
            g_font[f].g[c] = {}; if ((c > 0x7E && c < 0xA0) || (c > 0x17F && c < 0x400)) continue;
            wchar_t ch = (wchar_t)c; SIZE s; GetTextExtentPoint32W(dc, &ch, 1, &s); int w = s.cx + 5;
            if (x + w > A) { x = 0; y += h; } if (y + h > A) break;
            TextOutW(dc, x + 2, y, &ch, 1); g_font[f].g[c] = { (short)x, (short)y, (short)w, (short)h, (float)s.cx }; x += w + 1;
        }
        x = 0; y += h; SelectObject(dc, of); DeleteObject(font);
    }
    GdiFlush(); px.resize(A * A); for (int i = 0; i < A * A; i++) px[i] = ((BYTE*)bits)[i * 4 + 1];
    for (FontData& f : g_font) {   // text is centred by its painted capital letters, not by the uneven line box
        const Glyph& g = f.g[L'Н']; int top = -1, bottom = 0; for (int j = 0; j < g.h; j++) for (int i = 0; i < g.w; i++) if (px[(g.y + j) * A + g.x + i] > 100) { if (top < 0) top = j; bottom = j + 1; break; }
        f.mid = top < 0 ? f.line / 2 : (top + bottom) / 2.f; f.cap = top < 0 ? f.line * 0.6f : float(bottom - top);
    }
    SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    auto shape = [&](const Sprite& s, auto dist) { for (int j = 0; j < (int)s.s; j++) for (int i = 0; i < (int)s.s; i++) px[(int)(s.y + j) * A + (int)(s.x + i)] = (BYTE)(255 * (std::max)(0.f, (std::min)(1.f, 0.5f - dist(i + 0.5f - s.s / 2, j + 0.5f - s.s / 2) / 2))); };
    for (int j = 0; j < 12; j++) for (int i = 0; i < 12; i++) px[j * A + i] = 255;
    shape(sDisc, [](float a, float b) { return sqrtf(a * a + b * b) - 30.5f; });
    shape(sRing, [](float a, float b) { return fabsf(sqrtf(a * a + b * b) - 29.6f) - 1.0f; });
    shape(sArrow, [](float a, float b) { a = fabsf(a); return (std::max)((std::max)((a * 0.87f - (b + 26) * 0.5f), b - 22.f), -(b + 60)); });
}

static struct { ID3D11Device* dev; ID3DDeviceContextState* state; ID3D11VertexShader* vs; ID3D11PixelShader* ps; ID3D11InputLayout* il; ID3D11Buffer* vb; UINT cap;
    ID3D11ShaderResourceView* atlas; ID3D11SamplerState* smp; ID3D11BlendState* blend; ID3D11RasterizerState* rs; ID3D11DepthStencilState* ds; UINT height; bool bad; } D;
static void Reset() { Release(D.state); Release(D.vs); Release(D.ps); Release(D.il); Release(D.vb); Release(D.atlas); Release(D.smp); Release(D.blend); Release(D.rs); Release(D.ds); Release(D.dev); D.cap = D.height = 0; }
static bool Setup(ID3D11Device* dev) {
    ID3D11Device1* d1 = nullptr; if (FAILED(dev->QueryInterface(&d1))) return false;
    D3D_FEATURE_LEVEL fl = dev->GetFeatureLevel(), got;
    HRESULT h = d1->CreateDeviceContextState(dev->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0, &fl, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device1), &got, &D.state);
    d1->Release(); if (FAILED(h)) return false;
    D3D11_INPUT_ELEMENT_DESC e[] = { { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8 }, { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16 } };
    D3D11_SAMPLER_DESC s{ D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_CLAMP }; s.MaxLOD = D3D11_FLOAT32_MAX; s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    D3D11_BLEND_DESC b{}; b.RenderTarget[0] = { TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ZERO, D3D11_BLEND_ONE, D3D11_BLEND_OP_ADD, 7 };
    D3D11_RASTERIZER_DESC r{ D3D11_FILL_SOLID, D3D11_CULL_NONE }; r.DepthClipEnable = TRUE; D3D11_DEPTH_STENCIL_DESC z{};
    z.DepthFunc = D3D11_COMPARISON_ALWAYS; z.StencilReadMask = z.StencilWriteMask = 255; z.FrontFace = z.BackFace = { D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS };
    D.dev = dev; dev->AddRef();
    return SUCCEEDED(dev->CreateVertexShader(g_vs, sizeof g_vs, nullptr, &D.vs)) && SUCCEEDED(dev->CreatePixelShader(g_ps, sizeof g_ps, nullptr, &D.ps)) && SUCCEEDED(dev->CreateInputLayout(e, 3, g_vs, sizeof g_vs, &D.il))
        && SUCCEEDED(dev->CreateSamplerState(&s, &D.smp)) && SUCCEEDED(dev->CreateBlendState(&b, &D.blend)) && SUCCEEDED(dev->CreateRasterizerState(&r, &D.rs)) && SUCCEEDED(dev->CreateDepthStencilState(&z, &D.ds));
}
void OverlayDraw(IDXGISwapChain* sc, const Frame& f) {
    if (D.bad || (f.marks.empty() && f.banner.empty() && f.note.empty() && !f.hud && !f.crosshair)) return;
    ID3D11Device* dev = nullptr; ID3D11Texture2D* bb = nullptr;
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&dev))) return;
    if (dev != D.dev) { Reset(); if (!Setup(dev)) { Log("overlay: cannot use this graphics device"); D.bad = true; dev->Release(); return; } Log("overlay is drawing"); }
    ID3D11DeviceContext* c0 = nullptr; ID3D11DeviceContext1* c = nullptr; ID3D11RenderTargetView* rtv = nullptr;
    dev->GetImmediateContext(&c0); c0->QueryInterface(&c);
    if (c && SUCCEEDED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb))) {
        D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d); g_sw = (float)d.Width; g_sh = (float)d.Height; float u = (std::max)(0.72f, g_sh / 1080.f);
        if (D.height != d.Height) {
            D.height = d.Height; Release(D.atlas); std::vector<BYTE> px; MakeAtlas(px, u);
            D3D11_TEXTURE2D_DESC t{ (UINT)A, (UINT)A, 1, 1, DXGI_FORMAT_R8_UNORM, { 1, 0 }, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE }; D3D11_SUBRESOURCE_DATA sd{ px.data(), (UINT)A }; ID3D11Texture2D* tx = nullptr;
            if (SUCCEEDED(dev->CreateTexture2D(&t, &sd, &tx))) { dev->CreateShaderResourceView(tx, nullptr, &D.atlas); tx->Release(); }
        }
        D3D11_RENDER_TARGET_VIEW_DESC rd{ d.Format, d.SampleDesc.Count > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D };
        if (d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; else if (d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) rd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        if (FAILED(dev->CreateRenderTargetView(bb, &rd, &rtv))) dev->CreateRenderTargetView(bb, nullptr, &rtv);
        { std::lock_guard<std::mutex> l(g_lock); g_look = g_style; } g_phase = (float)fmod(GetTickCount64() / 1000.0, 6000);
        { Rgb a = Mix(Accent(g_look.palette, 0, g_phase, g_look.move), kWhite, 0.15f), m = Accent(g_look.palette, 0.5f); g_acc = Hex(a); g_acc2 = m.r * 0.3f + m.g * 0.59f + m.b * 0.11f < 88 ? 0xFFFFFF : 0x1C1416; }
        g_v.clear(); if (rtv && D.atlas) { Build(f, u); if (!f.note.empty()) BuildNote(f, u); if (!f.banner.empty()) BuildBanner(f, u); }
        UINT n = (UINT)g_v.size();
        if (n > D.cap) { Release(D.vb); D.cap = n * 3 / 2 + 2048; D3D11_BUFFER_DESC v{ D.cap * (UINT)sizeof(Vtx), D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE }; if (FAILED(dev->CreateBuffer(&v, nullptr, &D.vb))) D.cap = 0; }
        D3D11_MAPPED_SUBRESOURCE map;
        if (n && D.vb) {
            ID3DDeviceContextState* theirs = nullptr; c->SwapDeviceContextState(D.state, &theirs);
            if (SUCCEEDED(c->Map(D.vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) {
                memcpy(map.pData, g_v.data(), n * sizeof(Vtx)); c->Unmap(D.vb, 0);
                D3D11_VIEWPORT vp{ 0, 0, g_sw, g_sh, 0, 1 }; UINT st = sizeof(Vtx), of = 0;
                c->OMSetRenderTargets(1, &rtv, nullptr); c->RSSetViewports(1, &vp); c->RSSetState(D.rs); c->OMSetBlendState(D.blend, nullptr, ~0u); c->OMSetDepthStencilState(D.ds, 0);
                c->IASetInputLayout(D.il); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->IASetVertexBuffers(0, 1, &D.vb, &st, &of);
                c->VSSetShader(D.vs, nullptr, 0); c->PSSetShader(D.ps, nullptr, 0); c->PSSetShaderResources(0, 1, &D.atlas); c->PSSetSamplers(0, 1, &D.smp);
                c->Draw(n, 0); ID3D11RenderTargetView* none = nullptr; c->OMSetRenderTargets(1, &none, nullptr);
            }
            c->SwapDeviceContextState(theirs, nullptr); Release(theirs);
        }
    }
    Release(rtv); Release(bb); Release(c); Release(c0); dev->Release();
}

// ---- Hook: the two "show this picture" entries of DXGI's own function table ----
typedef HRESULT (STDMETHODCALLTYPE* PresentFn)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT (STDMETHODCALLTYPE* Present1Fn)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
static PresentFn g_present; static Present1Fn g_present1; static thread_local bool t_inside;
static volatile bool g_draw;
static void BeforePresent(IDXGISwapChain* sc, UINT flags) {
    if (!g_draw || flags & DXGI_PRESENT_TEST) return;
    static LARGE_INTEGER fr, t0; static int n; LARGE_INTEGER t; QueryPerformanceCounter(&t); if (!fr.QuadPart) { QueryPerformanceFrequency(&fr); t0 = t; }
    { static LARGE_INTEGER prev; std::lock_guard<std::mutex> l(s_lock); if (s_on && prev.QuadPart) s_ms.push_back(float((t.QuadPart - prev.QuadPart) * 1000.0 / fr.QuadPart)); prev = t; }
    n++; double s = double(t.QuadPart - t0.QuadPart) / fr.QuadPart; if (s >= 0.5) { g_fps = float(n / s); n = 0; t0 = t; }
    static Frame f; static int repeats;   // an empty queue only means the main thread is a moment late: show the last content again
    { std::lock_guard<std::mutex> l(q_lock); while (q_frames.size() > 2) q_frames.pop_front();
      if (!q_frames.empty()) { f = std::move(q_frames.front()); q_frames.pop_front(); repeats = 0; } else if (++repeats > 2) return; }
    try { OverlayDraw(sc, f); } catch (...) { D.bad = true; Log("overlay stopped after an error"); }
}
static HRESULT STDMETHODCALLTYPE HookPresent(IDXGISwapChain* sc, UINT sync, UINT flags) {
    Inside guard;
    if (t_inside) return g_present(sc, sync, flags);
    t_inside = true; BeforePresent(sc, flags); HRESULT h = g_present(sc, sync, flags); t_inside = false; return h;
}
static HRESULT STDMETHODCALLTYPE HookPresent1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p) {
    Inside guard;
    if (t_inside) return g_present1(sc, sync, flags, p);
    t_inside = true; BeforePresent(sc, flags); HRESULT h = g_present1(sc, sync, flags, p); t_inside = false; return h;
}
static void Swap(void** slot, void* mine, void** orig) {
    DWORD p; if (*slot == mine || !VirtualProtect(slot, 8, PAGE_READWRITE, &p)) return;
    *orig = *slot; InterlockedExchangePointer(slot, mine); VirtualProtect(slot, 8, p, &p);
}
static void **g_slot, **g_slot1; static bool g_stay;
bool OverlayRemove() {
    g_draw = false;
    auto undo = [](void** slot, void* mine, void* orig) {
        if (!slot) return true; if (*slot != mine) return false;
        DWORD p; if (!VirtualProtect(slot, 8, PAGE_READWRITE, &p)) return false;
        InterlockedExchangePointer(slot, orig); VirtualProtect(slot, 8, p, &p); return true;
    };
    bool a = undo(g_slot, (void*)HookPresent, (void*)g_present), b = undo(g_slot1, (void*)HookPresent1, (void*)g_present1);
    if (a) g_slot = nullptr; if (b) g_slot1 = nullptr;
    for (int i = 0; i < 200 && g_inside; i++) Sleep(10);   // the render thread may still be drawing our last frame
    if (!g_inside) Reset();
    { std::lock_guard<std::mutex> l(q_lock); q_frames.clear(); }
    g_stay = !a || !b; return !g_stay;
}
bool OverlayInstall() {   // a throwaway swap chain is only needed to find the table
    if (g_stay) { g_draw = true; return true; }   // still hooked from last time
    HMODULE m = LoadLibraryW(L"d3d11.dll"); auto create = m ? (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(m, "D3D11CreateDeviceAndSwapChain") : nullptr; if (!create) return false;
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    DXGI_SWAP_CHAIN_DESC d{}; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferDesc.Width = d.BufferDesc.Height = 16; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 1; d.OutputWindow = w; d.Windowed = TRUE;
    IDXGISwapChain* sc = nullptr; ID3D11Device* dev = nullptr; HRESULT h = E_FAIL;
    for (auto t : { D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_HARDWARE }) if (FAILED(h)) h = create(nullptr, t, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, nullptr);
    if (SUCCEEDED(h)) {
        void** vt = *(void***)sc; g_slot = vt + 8; Swap(g_slot, (void*)HookPresent, (void**)&g_present);
        IDXGISwapChain1* s1 = nullptr; if (SUCCEEDED(sc->QueryInterface(&s1))) { g_slot1 = *(void***)s1 + 22; Swap(g_slot1, (void*)HookPresent1, (void**)&g_present1); s1->Release(); }
    }
    g_draw = SUCCEEDED(h); Release(sc); Release(dev); DestroyWindow(w); Log("overlay hook: %s", SUCCEEDED(h) ? "ok" : "failed");
    return SUCCEEDED(h);
}
