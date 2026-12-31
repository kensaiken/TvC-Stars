// In-game options menu (F1 / pad Back). Drawing adapted from the GTI Club port's options panel (GDI+).
#include <windows.h>
#include <algorithm>
#include <initializer_list>
#include <utility>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cwchar>
#include <gdiplus.h>
#include "credits.h"
#include "i18n.h"
#include "gamefont.h"
extern "C" int cfg_ui_lang;
static int UL() { return ui_lang_resolve(cfg_ui_lang); }
extern "C" int rt_lang(void) { return UL(); }  /* runtime/trad.c */
static const wchar_t* T(const wchar_t* s) { return i18n_tr(s, UL()); }
struct MenuRow {
    enum Kind { Choice, Toggle, Action } kind = Choice;
    const wchar_t* label = L""; const wchar_t* value = L""; const wchar_t* note = L"";
    bool on = false, restart = false, pending = false;
};
struct MenuPage {
    const wchar_t* tabs[8] = {}; int nTabs = 0, tab = 0;
    const MenuRow* rows = nullptr; int nRows = 0, sel = 0;
    const wchar_t* help = L""; const wchar_t* status = L"";
    bool pending = false, pad = false;
};
namespace {
void gdip_start() {
    static ULONG_PTR token = 0;
    if (!token) { Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&token, &in, nullptr); }
}
using Gdiplus::Color; using Gdiplus::RectF; using Gdiplus::PointF;
void round_rect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
    r = std::min(r, std::min(w, h) / 2);
    if (r <= 0.5f) { p.AddRectangle(RectF(x, y, w, h)); return; }
    const float d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}
void fill_round(Gdiplus::Graphics& g, const Gdiplus::Brush& b, float x, float y, float w, float h, float r) {
    Gdiplus::GraphicsPath p; round_rect(p, x, y, w, h, r); g.FillPath(&b, &p);
}
void stroke_round(Gdiplus::Graphics& g, Color c, float width, float x, float y, float w, float h, float r) {
    Gdiplus::GraphicsPath p; round_rect(p, x, y, w, h, r); Gdiplus::Pen pen(c, width); g.DrawPath(&pen, &p);
}
float text_w(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f) {
    return gf::text_width(g, s, f);
}
// one line of text, vertically centred on cy; align 0 left of x, 1 centred on x, 2 right of x
void text(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f, Color c, float x, float cy, int align = 0) {
    gf::line(g, s, f, c, x, cy, align);
}
const Color kAccent(255, 236, 92, 16), kAmber(255, 255, 184, 64);
const Color kText(255, 244, 246, 250), kDim(255, 150, 160, 180), kFaint(255, 98, 108, 128);
// a key cap: a word ("Intro"), or a drawn controller symbol (1 cross, 2 circle, 3 d-pad)
float keycap(Gdiplus::Graphics& g, const wchar_t* s, int symbol, const Gdiplus::Font& f, float x, float cy, float hgt) {
    const float pad = hgt * 0.32f;
    const float w = symbol ? hgt : std::max(hgt, text_w(g, s, f) + 2 * pad);
    Gdiplus::SolidBrush bg(Color(40, 255, 255, 255));
    fill_round(g, bg, x, cy - hgt / 2, w, hgt, hgt * 0.22f);
    stroke_round(g, Color(70, 255, 255, 255), 1.f, x, cy - hgt / 2, w, hgt, hgt * 0.22f);
    const float cx = x + w / 2, r = hgt * 0.26f;
    Gdiplus::Pen pen(kText, std::max(1.5f, hgt * 0.09f));
    pen.SetStartCap(Gdiplus::LineCapRound); pen.SetEndCap(Gdiplus::LineCapRound);
    if (symbol == 1) { g.DrawLine(&pen, cx - r, cy - r, cx + r, cy + r); g.DrawLine(&pen, cx - r, cy + r, cx + r, cy - r); }
    else if (symbol == 2) g.DrawEllipse(&pen, cx - r, cy - r, 2 * r, 2 * r);
    else if (symbol == 3) {
        Gdiplus::SolidBrush b(kText);
        const float a = r * 0.42f, l = r * 1.15f;
        g.FillRectangle(&b, cx - a, cy - l, 2 * a, 2 * l); g.FillRectangle(&b, cx - l, cy - a, 2 * l, 2 * a);
    } else text(g, s, f, kText, cx, cy, 1);
    return w;
}
bool host_menu_bitmap(const MenuPage& pg, int w, int h, uint32_t* out) {
    if (w < 64 || h < 64) return false;
    gdip_start();
    static std::vector<uint32_t> back; static int bw_, bh_, bl_;   // shadow and frame, the slow part at 4K: kept between key presses
    const bool kept = bw_ == w && bh_ == h && bl_ == UL() && !back.empty();
    if (kept) std::memcpy(out, back.data(), size_t(w) * h * 4); else std::memset(out, 0, size_t(w) * h * 4);
    Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(out));
    Gdiplus::Graphics g(&bmp);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const float u = float(h) / 100.f;                // layout unit: 1 % of the panel height
    const float m = 1.6f * u;                         // margin for the shadow
    const float X = m, Y = m, W = float(w) - 2 * m, H = float(h) - 2 * m, R = 2.2f * u;
    const float px = X + 4.2f * u, pr = X + W - 4.2f * u;   // content left and right
    Gdiplus::FontFamily fam(ui_font(L"Segoe UI", UL()));
    Gdiplus::Font fBrand(&fam, 6.2f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel);
    Gdiplus::Font fSub(&fam, 2.1f * u, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font fTab(&fam, 3.1f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel);
    Gdiplus::Font fRow(&fam, 3.4f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel);
    Gdiplus::Font fVal(&fam, 3.2f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel);
    Gdiplus::Font fSmall(&fam, 2.2f * u, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font fBadge(&fam, 1.6f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel);
    Gdiplus::Font fKey(&fam, 1.9f * u, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    // shadow, panel, border
    if (!kept) for (int k = 6; k >= 1; --k) {
        Gdiplus::SolidBrush s(Color(BYTE(14), 0, 0, 0));
        const float e = k * m / 6;
        fill_round(g, s, X - e, Y - e + m * 0.3f, W + 2 * e, H + 2 * e, R + e);
    }
    // heading and frame of the game's gallery and shop
    const float hy = Y + 7.6f * u, tw0 = text_w(g, T(L"OPCIONES"), fBrand);
    if (!kept) {
        gf::panel(g, X, Y, W, H, 12.6f * u, 9.4f * u, px - X + tw0 + 3.f * u);
        g.Flush(Gdiplus::FlushIntentionSync); back.assign(out, out + size_t(w) * h); bw_ = w; bh_ = h; bl_ = UL();
    }
    {
        gf::title(g, T(L"OPCIONES"), fBrand, px, hy);
        text(g, T(TVC_CREDIT), fSmall, kText, pr, hy - 1.5f * u, 2);
        text(g, pg.status, fSmall, kDim, pr, hy + 1.7f * u, 2);
    }
    // tabs
    const float ty = Y + 19.2f * u;
    {
        const float capH = 3.4f * u;
        float x = px;
        if (pg.nTabs > 1) x += (pg.pad ? keycap(g, L"L1", 0, fKey, x, ty, capH) : keycap(g, L"Q", 0, fKey, x, ty, capH)) + 4.0f * u;
        for (int t = 0; t < pg.nTabs; ++t) {
            const float tw = text_w(g, pg.tabs[t], fTab);
            if (t == pg.tab) {
                const PointF q[4] = {{x - 0.8f * u, ty - 2.7f * u}, {x + tw + 2.6f * u, ty - 2.7f * u}, {x + tw + 0.8f * u, ty + 2.7f * u}, {x - 2.6f * u, ty + 2.7f * u}};   // green slanted plate
                for (int k = 3; k; --k) { Gdiplus::Pen gl(Color(BYTE(34), 150, 255, 60), k * 0.8f * u); gl.SetLineJoin(Gdiplus::LineJoinRound); g.DrawPolygon(&gl, q, 4); }
                Gdiplus::LinearGradientBrush on(PointF(0, ty - 2.8f * u), PointF(0, ty + 2.8f * u), Color(255, 44, 96, 18), Color(255, 10, 34, 8)); g.FillPolygon(&on, q, 4);
                Gdiplus::Pen ed(Color(255, 178, 255, 96), 0.35f * u); g.DrawPolygon(&ed, q, 4);
            }
            text(g, pg.tabs[t], fTab, t == pg.tab ? kText : kDim, x, ty);
            x += tw + 5.0f * u;
        }
        if (pg.nTabs > 1) { x += -1.4f * u; pg.pad ? keycap(g, L"R1", 0, fKey, x, ty, capH) : keycap(g, L"E", 0, fKey, x, ty, capH); }
    }
    // rows
    const float r0 = Y + 26.0f * u, rowH = std::min(7.4f * u, 44.2f * u / std::max(1, pg.nRows));   // rows fit above the help box (Y + 70.8)
    for (int i = 0; i < pg.nRows; ++i) {
        const MenuRow& r = pg.rows[i];
        const float top = r0 + i * rowH, cy = top + rowH / 2;
        const bool sel = i == pg.sel;
        if (sel) {
            gf::select(g, X + 1.4f * u, top + 0.5f * u, W - 2.8f * u, rowH - 1.0f * u);
        } else if (i > 0) {
            Gdiplus::SolidBrush sep(Color(16, 255, 255, 255));
            g.FillRectangle(&sep, px, top, pr - px, std::max(1.f, 0.12f * u));
        }
        // label + "reinicio" badge (amber dot when it is waiting for the restart)
        text(g, r.label, fRow, sel ? Color(255, 255, 255, 255) : kText, px, cy);
        if (r.restart) {
            const float bx = px + text_w(g, r.label, fRow) + 1.6f * u, bw = text_w(g, T(L"REINICIO"), fBadge) + 1.8f * u, bh = 2.4f * u;
            const Color bc = sel ? Color(220, 255, 255, 255) : (r.pending ? kAmber : Color(255, 120, 130, 150));
            stroke_round(g, bc, std::max(1.f, 0.14f * u), bx, cy - bh / 2, bw, bh, bh / 2);
            if (r.pending) { Gdiplus::SolidBrush d(bc); fill_round(g, d, bx, cy - bh / 2, bw, bh, bh / 2); }
            text(g, T(L"REINICIO"), fBadge, r.pending ? Color(255, 24, 18, 10) : bc, bx + bw / 2, cy, 1);
        }
        // value
        if (r.kind == MenuRow::Toggle) {
            const float sw = 6.6f * u, sh = 3.4f * u, sx = pr - sw;
            Gdiplus::SolidBrush track(r.on ? (sel ? Color(255, 255, 255, 255) : kAccent) : Color(70, 255, 255, 255));
            fill_round(g, track, sx, cy - sh / 2, sw, sh, sh / 2);
            const float kr = sh / 2 - 0.45f * u, kx = r.on ? sx + sw - sh / 2 : sx + sh / 2;
            Gdiplus::SolidBrush knob(r.on && sel ? kAccent : Color(255, 250, 250, 252));
            g.FillEllipse(&knob, kx - kr, cy - kr, 2 * kr, 2 * kr);
            text(g, r.on ? T(L"Sí") : T(L"No"), fVal, sel ? kText : (r.on ? kText : kDim), sx - 1.6f * u, cy, 2);
        } else if (r.kind == MenuRow::Action) {
            const float bw = text_w(g, r.value, fVal) + 4.4f * u, bh = 5.0f * u, bx = pr - bw;
            if (sel) { Gdiplus::SolidBrush b(Color(255, 255, 255, 255)); fill_round(g, b, bx, cy - bh / 2, bw, bh, 1.0f * u); }
            else stroke_round(g, Color(120, 255, 255, 255), std::max(1.f, 0.15f * u), bx, cy - bh / 2, bw, bh, 1.0f * u);
            text(g, r.value, fVal, sel ? Color(255, 176, 48, 0) : kText, bx + bw / 2, cy, 1);
        } else {
            const float vw = text_w(g, r.value, fVal), aw = 2.4f * u;
            const float vr = pr - aw, vx = vr - vw;
            const Color ac = sel ? Color(255, 255, 255, 255) : Color(120, 255, 255, 255);
            text(g, L"›", fVal, ac, pr, cy - 0.25f * u, 2);
            text(g, r.value, fVal, sel ? kText : kAmber, vr - 0.8f * u, cy, 2);
            text(g, L"‹", fVal, ac, vx - 1.6f * u, cy - 0.25f * u, 2);
            if (r.note && *r.note) text(g, r.note, fSmall, sel ? Color(220, 255, 255, 255) : kAmber, vx - 4.2f * u, cy, 2);
        }
    }
    // description of the highlighted option
    const float dy = Y + 70.8f * u;
    {
        Gdiplus::SolidBrush box(Color(20, 255, 255, 255));
        fill_round(g, box, px - 1.0f * u, dy, pr - px + 2.0f * u, 9.6f * u, 1.2f * u);
        const float ic = 1.5f * u, icx = px + 1.6f * u, icy = dy + 4.8f * u;
        Gdiplus::SolidBrush ib(Color(255, 120, 170, 255));
        g.FillEllipse(&ib, icx - ic, icy - ic, 2 * ic, 2 * ic);
        text(g, L"i", fKey, Color(255, 14, 18, 30), icx, icy, 1);
        gf::box(g, pg.help, fSmall, Color(255, 224, 230, 240), RectF(icx + ic + 1.6f * u, dy + 0.4f * u, pr - (icx + ic + 1.6f * u), 8.8f * u), true);
    }
    // banner: something waits for the restart
    const float by = Y + 82.6f * u;
    if (pg.pending) {
        Gdiplus::SolidBrush b(Color(40, 255, 184, 64));
        fill_round(g, b, px - 1.0f * u, by, pr - px + 2.0f * u, 4.6f * u, 1.0f * u);
        Gdiplus::SolidBrush d(kAmber);
        g.FillEllipse(&d, px + 0.6f * u, by + 1.6f * u, 1.4f * u, 1.4f * u);
        text(g, T(L"Hay cambios que se aplican al reiniciar:  Sistema  ›  Aplicar cambios"), fSmall, kAmber, px + 3.0f * u, by + 2.3f * u);
    }
    // controls
    {
        const float fy = Y + H - 5.0f * u, capH = 3.4f * u, gap = 0.6f * u, after = 3.0f * u;
        float x = px;
        auto hint = [&](std::initializer_list<std::pair<const wchar_t*, int>> caps, const wchar_t* what) {
            for (const auto& c : caps) x += keycap(g, c.first, c.second, fKey, x, fy, capH) + gap;
            x += 0.6f * u;
            text(g, what, fSmall, kDim, x, fy);
            x += text_w(g, what, fSmall) + after;
        };
        if (pg.pad) {
            hint({{L"", 3}}, T(L"Elegir y cambiar"));
            hint({{L"L1", 0}, {L"R1", 0}}, T(L"Pestaña"));
            hint({{L"", 1}}, T(L"Aceptar"));
            hint({{L"", 2}}, T(L"Cerrar"));
        } else {
            hint({{L"↑", 0}, {L"↓", 0}}, T(L"Elegir"));
            hint({{L"←", 0}, {L"→", 0}}, T(L"Cambiar"));
            hint({{L"Q", 0}, {L"E", 0}}, T(L"Pestaña"));
            hint({{T(L"Intro"), 0}}, T(L"Aceptar"));
            hint({{L"F1", 0}, {L"Esc", 0}}, T(L"Cerrar"));
        }
    }
    g.Flush(Gdiplus::FlushIntentionSync);
    return true;
}

} // namespace
// ------------------------------------------------------------------ logic
extern "C" {
extern "C" int cfg_unlock_all, g_net; extern "C" void rt_unlock_all(int);
extern int cfg_renderer, cfg_scale, cfg_fullscreen, cfg_widescreen, cfg_lang, cfg_vsync, cfg_aniso, cfg_msaa, cfg_outline, cfg_p2, cfg_filter, cfg_sharp, cfg_hires, cfg_padicons, cfg_bso, cfg_texup, cfg_softsh;
void cfg_set(const char* k, int v);
int si_cfg(const char*, const char*);
void r_set_fullscreen(int on);
void r_set_vsync(int on);
int r_scale_auto(void);
int r_is_fullscreen(void);
int si_map_step(void); int si_mapped(int); void si_map_cmd(int); void si_map_start(int); void si_map_name(int, char*); unsigned si_menu_bits(int, int*);
}
enum { oScale, oFull, oAspect, oVsync, oMsaa, oAniso, oFilter, oSharp, oOutline, oHires, oLang, oP2, oJoy1, oJoy2, oIcons, oApply, oQuit, oRenderer, oBso, oUiLang, oUnlock, oTexUp, oShadows, oCount };
static const int kOrder[] = {oScale, oFull, oAspect, oVsync, oRenderer, oMsaa, oAniso, oFilter, oSharp, oOutline, oHires, oTexUp, oShadows, oBso, oP2, oJoy1, oJoy2, oIcons, oUnlock, oUiLang, oApply, oQuit};
static const int kTabStart[] = {0, 4, 13, 19};   // oLang is not listed: the PAL disc only has English text
static const wchar_t* const kTabs[] = {L"Pantalla", L"Gráficos", L"Juego", L"Sistema"};
static bool is_action(int id) { return id == oApply || id == oQuit || id == oJoy1 || id == oJoy2; }   // buttons; every other row is a setting
static const int kTabs_n = 4, kCount = int(sizeof kOrder / sizeof kOrder[0]);
static volatile int mOpen;
static volatile LONG mDirty = 1;
static int mSel;
extern "C" void menu_dirty(void) { InterlockedExchange(&mDirty, 1); }
static int start[oCount];   // values at start, for the "restart" badges
static bool started;
static wchar_t gpu[128] = L"";
static int tab_of(int i) { int t = 0; while (t + 1 < kTabs_n && i >= kTabStart[t + 1]) ++t; return t; }
static int* var(int id) {
    switch (id) {
    case oScale: return &cfg_scale; case oAspect: return &cfg_widescreen; case oVsync: return &cfg_vsync; case oMsaa: return &cfg_msaa; case oRenderer: return &cfg_renderer;
    case oAniso: return &cfg_aniso; case oFilter: return &cfg_filter; case oSharp: return &cfg_sharp; case oOutline: return &cfg_outline;
    case oHires: return &cfg_hires; case oTexUp: return &cfg_texup; case oShadows: return &cfg_softsh; case oLang: return &cfg_lang; case oP2: return &cfg_p2; case oIcons: return &cfg_padicons; case oBso: return &cfg_bso; case oUiLang: return &cfg_ui_lang; case oUnlock: return &cfg_unlock_all;
    }
    return nullptr;
}
static bool needs_restart(int id) { return id == oRenderer || id == oScale || id == oAspect || id == oMsaa || id == oHires || id == oLang || id == oIcons || id == oBso; }
static void snap() { if (started) return; started = true; for (int i = 0; i < oCount; ++i) if (int* v = var(i)) start[i] = *v; }
static bool pending_any() { for (int i = 0; i < oCount; ++i) if (needs_restart(i) && *var(i) != start[i]) return true; return false; }
static int step(const int* list, int n, int cur, int d) { int i = 0; while (i < n && list[i] != cur) ++i; if (i == n) i = 0; else i = (i + d + n) % n; return list[i]; }
static void restart_now() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi;
    wchar_t* cl = _wcsdup(GetCommandLineW()); wchar_t dir[MAX_PATH]; GetCurrentDirectoryW(MAX_PATH, dir);
    if (CreateProcessW(exe, cl, nullptr, nullptr, FALSE, 0, nullptr, dir, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); ExitProcess(0); }
}
static void change(int id, int d) {
    static const int scales[] = {0, 1, 2, 3, 4, 5, 6}, msaa[] = {1, 2, 4, 8}, aniso[] = {1, 2, 4, 8, 16}, filt[] = {0, 1, 2}, langs[] = {1, 5, 4, 3, 6};
    static const int sharp[] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100}, outl[] = {0, 25, 50, 75, 100, 125, 150, 175, 200};
    switch (id) {
    case oScale: cfg_scale = step(scales, 7, cfg_scale, d); cfg_set("scale", cfg_scale); break;
    case oFull: cfg_fullscreen = !r_is_fullscreen(); r_set_fullscreen(cfg_fullscreen);   /* the switch itself is posted to the window: do not read it back here */ cfg_set("fullscreen", cfg_fullscreen); break;
    case oAspect: cfg_widescreen = !cfg_widescreen; cfg_set("widescreen", cfg_widescreen); break;
    case oVsync: cfg_vsync = !cfg_vsync; r_set_vsync(cfg_vsync); cfg_set("vsync", cfg_vsync); break;
    case oMsaa: cfg_msaa = step(msaa, 4, cfg_msaa, d); cfg_set("msaa", cfg_msaa); break;
    case oRenderer: { static const int rr[] = {1, 2, 0}; cfg_renderer = step(rr, 3, cfg_renderer, d); cfg_set("renderer", cfg_renderer); break; }
    case oAniso: cfg_aniso = step(aniso, 5, cfg_aniso, d); cfg_set("aniso", cfg_aniso); break;
    case oFilter: cfg_filter = step(filt, 3, cfg_filter, d); cfg_set("filter", cfg_filter); break;
    case oSharp: cfg_sharp = step(sharp, 11, cfg_sharp, d); cfg_set("sharpness", cfg_sharp); break;
    case oOutline: cfg_outline = step(outl, 9, cfg_outline, d); cfg_set("outline", cfg_outline); break;
    case oHires: cfg_hires = !cfg_hires; cfg_set("hires", cfg_hires); break;
    case oTexUp: cfg_texup = !cfg_texup; cfg_set("texup", cfg_texup); break;
    case oShadows: cfg_softsh = !cfg_softsh; cfg_set("shadows", cfg_softsh); break;
    case oLang: cfg_lang = step(langs, 5, cfg_lang, d); cfg_set("language", cfg_lang); break;
    case oP2: cfg_p2 = !cfg_p2; cfg_set("p2", cfg_p2); break;
    case oUnlock: if (g_net) break; cfg_unlock_all = !cfg_unlock_all; cfg_set("unlock_all", cfg_unlock_all); rt_unlock_all(cfg_unlock_all); break;
    case oBso: cfg_bso = !cfg_bso; cfg_set("bso", cfg_bso); break;
    case oUiLang: { static const int ul[] = {-1, UL_ES, UL_ES419, UL_EN, UL_FR, UL_IT, UL_DE, UL_JA, UL_CA, UL_GL}; cfg_ui_lang = step(ul, 10, cfg_ui_lang, d); cfg_set("ui_lang", cfg_ui_lang); InterlockedExchange(&mDirty, 1); break; }
    case oJoy1: case oJoy2: if (d == 0) si_map_start(id == oJoy2); break;
    case oIcons: { static const int ic[] = {-1, 1, 0, 2}; int i = 0; while (i < 4 && ic[i] != cfg_padicons) ++i; i = (i + (d < 0 ? 3 : 1)) % 4; cfg_padicons = ic[i]; cfg_set("pads", cfg_padicons); break; }
    case oApply: if (d == 0) restart_now(); break;
    case oQuit: if (d == 0) ExitProcess(0); break;
    }
}
static bool bso_installed() { static int k = -1; if (k < 0) { char p[MAX_PATH]; GetModuleFileNameA(0, p, MAX_PATH); if (char* s = strrchr(p, '\\')) strcpy(s + 1, "bso_jp/bgm.srt"); k = GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; } return k == 1; }
static wchar_t vbuf[oCount][48];
static const wchar_t* value_of(int id) {
    wchar_t* b = vbuf[id];
    switch (id) {
    case oScale: if (cfg_scale <= 0) { swprintf(b, 48, L"%ls · %dx", T(L"Automático"), r_scale_auto()); return b; } else { static const wchar_t* n[] = {L"", L"480p", L"960p", L"1440p", L"1920p (4K)", L"2400p", L"2880p (5K)"}; swprintf(b, 48, L"%dx · %ls", cfg_scale, n[std::clamp(cfg_scale, 1, 6)]); return b; }
    case oAspect: return cfg_widescreen ? L"16:9" : L"4:3";
    case oRenderer: return cfg_renderer == 1 ? L"Vulkan" : cfg_renderer == 2 ? L"DirectX 11" : L"OpenGL";
    case oMsaa: if (cfg_msaa <= 1) return T(L"Desactivado"); swprintf(b, 48, L"%dx MSAA", cfg_msaa); return b;
    case oAniso: if (cfg_aniso <= 1) return T(L"Desactivado"); swprintf(b, 48, L"%dx", cfg_aniso); return b;
    case oFilter: return cfg_filter == 1 ? T(L"Nitidez") : cfg_filter == 2 ? L"CRT" : T(L"Ninguno");
    case oSharp: swprintf(b, 48, L"%d %%", cfg_sharp); return b;
    case oOutline: if (!cfg_outline) return T(L"Original"); swprintf(b, 48, L"%d %%", cfg_outline); return b;
    case oLang: return cfg_lang == 5 ? L"Español" : cfg_lang == 4 ? L"Français" : cfg_lang == 3 ? L"Deutsch" : cfg_lang == 6 ? L"Italiano" : L"English";
    case oJoy1: case oJoy2: return si_mapped(id == oJoy2) ? T(L"Configurado") : T(L"Configurar");
    case oIcons: return cfg_padicons == 1 ? L"PlayStation" : cfg_padicons == 0 ? L"Xbox" : cfg_padicons == 2 ? L"Switch" : T(L"Automático");
    case oBso: return cfg_bso ? (bso_installed() ? T(L"Japonesa") : T(L"Japonesa (no instalada)")) : T(L"Europea");
    case oApply: return T(L"Reiniciar");
    case oQuit: return T(L"Salir");
    case oUiLang: return cfg_ui_lang < 0 || cfg_ui_lang >= UL_N ? T(L"Automático") : kUiLangName[cfg_ui_lang];
    }
    return L"";
}
static const wchar_t* label_of(int id) {
    static const wchar_t* L_[] = {L"Resolución interna", L"Pantalla completa (sin bordes)", L"Formato de imagen", L"Sincronización vertical", L"Antialiasing", L"Filtrado anisotrópico",
        L"Filtro de pantalla", L"Intensidad de nitidez", L"Grosor del contorno", L"Texturas HD", L"Idioma", L"Jugador 2", L"Configurar mando J1", L"Configurar mando J2",
        L"Iconos de botones", L"Aplicar cambios", L"Salir del juego", L"Motor gráfico", L"Banda sonora", L"Idioma del menú", L"Desbloquear todo", L"Suavizar texturas", L"Sombras suaves"};
    return T(L_[id]);
}
static const wchar_t* help_of(int id) {
    static const wchar_t* H[] = {
        L"Resolución a la que se dibuja el juego (la Wii usa 1x). Más alta = más nítido, pero exige más a la tarjeta gráfica. Automático elige según tu pantalla.",
        L"Alterna entre ventana y pantalla completa. También con F11 o Alt+Intro.",
        L"16:9 panorámico o 4:3 como en una tele antigua. El juego adapta menús y cámara.",
        L"Sincroniza con el refresco del monitor para evitar cortes en la imagen. El juego siempre va a 60 fps.",
        L"Suaviza los bordes dentados de personajes y escenarios. 4x es un buen equilibrio.",
        L"Mantiene nítidas las texturas vistas en ángulo, como el suelo de los escenarios.",
        L"Nitidez: realza detalles sin halos. CRT: líneas de escaneo como una tele de tubo. Ninguno: imagen original.",
        L"Cuánto realza los detalles el filtro de nitidez.",
        L"Grosor de las líneas de los personajes (estilo cel-shading). 100 % imita el aspecto de la Wii en una tele.",
        L"Carga packs de texturas en alta resolución de Dolphin desde la carpeta textures, junto al ejecutable.",
        L"Idioma de textos y menús del juego.",
        L"Activa el segundo jugador: segundo mando Xbox o teclado numérico.",
        L"Para mandos, sticks arcade y adaptadores que el juego no reconoce solo: elige qué hace cada botón. Los de Xbox, PlayStation y Switch no lo necesitan.",
        L"Para mandos, sticks arcade y adaptadores que el juego no reconoce solo: elige qué hace cada botón. Los de Xbox, PlayStation y Switch no lo necesitan.",
        L"Iconos de botones que muestra el juego. Automático los elige según el mando; con adaptadores (8BitDo) elige tu mando a mano. Requiere reiniciar.",
        L"Guarda la configuración y reinicia el juego para aplicar las opciones marcadas con REINICIO.",
        L"Cierra el juego. La configuración ya está guardada.",
        L"Vulkan: más rápido y gasta menos GPU (recomendado). DirectX 11 y OpenGL: alternativas si Vulkan da problemas. Requiere reiniciar.",
        L"Música de los escenarios: la europea o la original japonesa (Cross Generation of Heroes). La japonesa se instala opcionalmente con el disco japonés. Requiere reiniciar.",
        L"Idioma de este menú, del lobby online y del launcher. Automático usa el de Windows.",
        L"Personajes extra (Tekkaman Blade, Joe the Condor, Yatterman-2, Zero y Frank West), galería y demás extras disponibles desde el principio. No cambia tu partida guardada: al desactivarlo todo vuelve a como estaba.",
        L"Amplía las texturas originales de la Wii para que retratos, efectos y escenarios se vean menos pixelados. Usa más memoria de la gráfica.",
        L"Las sombras de los personajes se funden poco a poco en vez de cortarse de golpe, sobre todo en la cara y los brazos. Desactivado: como en la Wii."};
    return T(H[id]);
}
extern "C" int lobby_is_open(void); extern "C" void lobby_open(void); extern "C" int g_net; extern "C" void lobby_nav(int vk); extern "C" const uint32_t* lobby_frame(int, int, int*, int*, int*, int*);
extern "C" int menu_open(void) { return mOpen || lobby_is_open(); }
extern "C" void menu_set_gpu(const char* s) { MultiByteToWideChar(CP_UTF8, 0, s, -1, gpu, 128); wchar_t* p = wcschr(gpu, L'/'); if (p) *p = 0; }
static void toggle() { if (si_map_step() >= 0) si_map_cmd(1); snap(); mOpen = !mOpen; InterlockedExchange(&mDirty, 1); }
static void nav(int vk) {
    if (lobby_is_open() && !mOpen) { lobby_nav(vk); return; }
    if (si_map_step() >= 0) { if (vk == VK_ESCAPE) si_map_cmd(1); else if (vk == VK_SPACE) si_map_cmd(2); else if (vk == VK_DELETE && !si_map_step()) si_map_cmd(3); return; }
    const int id = kOrder[mSel];
    switch (vk) {
    case VK_UP: mSel = (mSel - 1 + kCount) % kCount; break;
    case VK_DOWN: mSel = (mSel + 1) % kCount; break;
    case 'Q': mSel = kTabStart[(tab_of(mSel) + kTabs_n - 1) % kTabs_n]; break;
    case 'E': mSel = kTabStart[(tab_of(mSel) + 1) % kTabs_n]; break;
    case VK_LEFT: if (!is_action(id)) change(id, -1); break;
    case VK_RIGHT: if (!is_action(id)) change(id, 1); break;
    case VK_RETURN: case VK_SPACE: change(id, is_action(id) ? 0 : 1); break;
    case VK_ESCAPE: case VK_BACK: mOpen = 0; break;
    default: return;
    }
    InterlockedExchange(&mDirty, 1);
}
// keyboard (window thread). Returns 1 if the key was used by the menu.
extern "C" int menu_key(int vk) {
    if (vk == VK_F1) { toggle(); return 1; }
    if (vk == VK_F2 && !mOpen) { if (!g_net) lobby_open(); return 1; }
    if (!mOpen && !lobby_is_open()) return 0;
    nav(vk); return 1;
}
// controller: Back/View toggles; while open the d-pad / stick, A, B, LB/RB drive the menu
typedef DWORD(WINAPI* XGS)(DWORD, void*);
static XGS xgs; static bool padSeen;
static void poll_pad() {
    static bool init; if (!init) { init = true; HMODULE m = LoadLibraryA("xinput1_4.dll"); if (!m) m = LoadLibraryA("xinput9_1_0.dll"); if (m) xgs = (XGS)GetProcAddress(m, "XInputGetState"); }
    struct { DWORD pk; WORD b; BYTE lt, rt; SHORT lx, ly, rx, ry; } s;
    static WORD prev; static DWORD held; static int rep;
    WORD b = 0; bool any = false;
    static int miss[4];  // a missing pad costs ~0.2 ms per query: retry once a second
    if (xgs) for (DWORD i = 0; i < 4; ++i) if (miss[i] > 0) --miss[i]; else if (xgs(i, &s) != 0) miss[i] = 60; else { any = true; b |= s.b; if (s.ly > 20000) b |= 1; if (s.ly < -20000) b |= 2; if (s.lx < -20000) b |= 4; if (s.lx > 20000) b |= 8; }
    { int seen = 0; b |= (WORD)si_menu_bits(any, &seen); any |= seen != 0; }
    if (any != padSeen) { padSeen = any; InterlockedExchange(&mDirty, 1); }
    const WORD dn = b & ~prev; prev = b; if (si_map_step() >= 0) return;   // the assistant is reading the pad
    if (dn & 0x20) { toggle(); return; }
    if (!mOpen && !lobby_is_open()) return;
    if (b & 0xF) { if (dn & 0xF) { held = GetTickCount(); rep = 0; } else if (GetTickCount() - held > 400 + 90u * rep) { ++rep; const WORD r = b & 0xF; if (r & 1) nav(VK_UP); else if (r & 2) nav(VK_DOWN); else if (r & 4) nav(VK_LEFT); else nav(VK_RIGHT); } }
    if (dn & 1) nav(VK_UP); if (dn & 2) nav(VK_DOWN); if (dn & 4) nav(VK_LEFT); if (dn & 8) nav(VK_RIGHT);
    if (lobby_is_open() && !mOpen) {   // online lobby: same buttons as the game's menus (right face = OK, bottom face = back), Start = OK
        if (dn & 0x2000) nav(VK_RETURN); if (dn & 0x1000) nav(VK_ESCAPE); if (dn & 0x10) nav(VK_RETURN);
    } else { if (dn & 0x1000) nav(VK_RETURN); if (dn & 0x2000) nav(VK_ESCAPE); } if (dn & 0x100) nav('Q'); if (dn & 0x200) nav('E');
}
// called once per presented frame (render thread). Returns the panel bitmap (premultiplied BGRA, top-down) when it changed, else null.
// authorship notice over the first seconds of the game (logos), bottom right, fades out; the game keeps running
static DWORD g_credit_t0;
static float credit_alpha() {
    if (getenv("TVC_NOCREDIT")) return 0.f;
    if (!g_credit_t0) g_credit_t0 = GetTickCount();
    const float t = (GetTickCount() - g_credit_t0) / 1000.f;
    return t < 0.6f ? t / 0.6f : t < 9.f ? 1.f : t < 10.f ? 10.f - t : 0.f;
}
extern "C" int credit_on(void) { return !mOpen && !lobby_is_open() && credit_alpha() > 0.f; }
static const uint32_t* credit_frame(int winw, int winh, int* pw, int* ph, int* px, int* py) {
    const float a = credit_alpha(); if (a <= 0.f) return nullptr;
    const int h = std::max(48, winh / 9), w = h * 6;
    *pw = w; *ph = h; *px = winw - w - winh / 40; *py = winh - h - winh / 40;
    static int lw, lh, la = -1; static uint32_t* buf;
    const int ai = int(a * 255.f);
    if (w == lw && h == lh && ai == la) return nullptr;
    if (w != lw || h != lh) { free(buf); buf = (uint32_t*)malloc(size_t(w) * h * 4); lw = w; lh = h; }
    la = ai; gdip_start(); std::memset(buf, 0, size_t(w) * h * 4);
    Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(buf));
    Gdiplus::Graphics g(&bmp); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    const float u = h / 10.f;
    Gdiplus::SolidBrush bg(Color(BYTE(225 * a), 9, 11, 18)); fill_round(g, bg, 0, 0, float(w), float(h), 1.6f * u);
    Gdiplus::SolidBrush st(Color(BYTE(255 * a), kAccent.GetR(), kAccent.GetG(), kAccent.GetB())); g.FillRectangle(&st, 1.2f * u, 2.2f * u, 0.45f * u, 5.6f * u);
    Gdiplus::FontFamily fam(ui_font(L"Segoe UI", UL()));
    Gdiplus::Font f1(&fam, 3.0f * u, Gdiplus::FontStyleBoldItalic, Gdiplus::UnitPixel), f2(&fam, 2.1f * u, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    text(g, T(TVC_CREDIT), f1, Color(BYTE(255 * a), 244, 246, 250), 2.6f * u, 3.6f * u);
    text(g, T(TVC_OFFICIAL), f2, Color(BYTE(255 * a), 150, 160, 180), 2.6f * u, 7.0f * u);
    g.Flush(Gdiplus::FlushIntentionSync);
    return buf;
}
extern "C" const uint32_t* menu_frame(int winw, int winh, int* pw, int* ph, int* px, int* py) {
    { static bool t0; if (!t0) { t0 = true; if (const char* e = getenv("TVC_MENU")) { mSel = std::clamp(atoi(e) - 1, 0, kCount - 1); toggle(); } } }
    { static DWORD t1 = GetTickCount(); const char* e = getenv("TVC_MENUCLOSE"); if (e && mOpen && GetTickCount() - t1 > (DWORD)atoi(e)) { mOpen = 0; } }
    poll_pad();
    if (!mOpen) { const uint32_t* lb = lobby_frame(winw, winh, pw, ph, px, py); if (lobby_is_open()) return lb; return credit_frame(winw, winh, pw, ph, px, py); }
    int h = std::min(int(winh * 0.86f), int(winw * 0.92f / 1.5f)), w = int(h * 1.5f);
    *pw = w; *ph = h; *px = (winw - w) / 2; *py = (winh - h) / 2;
    static int lw, lh; static uint32_t* buf;
    if (!InterlockedExchange(&mDirty, 0) && w == lw && h == lh) return nullptr;
    if (w != lw || h != lh) { free(buf); buf = (uint32_t*)malloc(size_t(w) * h * 4); lw = w; lh = h; }
    snap();
    const int t = tab_of(mSel);
    static MenuRow rows[kCount];
    int n = 0;
    for (int i = kTabStart[t]; i < (t + 1 < kTabs_n ? kTabStart[t + 1] : kCount); ++i) {
        const int id = kOrder[i]; MenuRow& r = rows[n++]; r = MenuRow();
        r.label = label_of(id);
        if (id == oFull || id == oAspect || id == oVsync || id == oHires || id == oTexUp || id == oShadows || id == oP2 || id == oUnlock) {
            r.kind = MenuRow::Toggle;
            r.on = id == oFull ? r_is_fullscreen() != 0 : *var(id) != 0;
            if (id == oAspect) { r.kind = MenuRow::Choice; r.value = value_of(id); }
        } else if (is_action(id)) { r.kind = MenuRow::Action; r.value = value_of(id); }
        else r.value = value_of(id);
        r.restart = needs_restart(id); r.pending = r.restart && *var(id) != start[id];
        if (id == oSharp && cfg_filter != 1) r.note = T(L"solo con Nitidez");
    }
    const wchar_t* help = help_of(kOrder[mSel]); int selr = mSel - kTabStart[t];
    if (const int ms = si_map_step(); ms >= 0) {   // controller assistant: its list takes the place of the options
        static const wchar_t* kB[] = {L"Arriba", L"Abajo", L"Izquierda", L"Derecha", L"Botón izquierdo (débil)", L"Botón superior (medio)", L"Botón derecho (fuerte)", L"Botón inferior (compañero)", L"L", L"R", L"Z", L"Start"};
        static wchar_t hb[256], vb[6][16];
        const int cur = std::max(0, ms - 1), first = std::clamp(cur - 2, 0, 6); n = 0;
        for (int i = first; i < first + 6; ++i) {
            MenuRow& r = rows[n]; r = MenuRow(); r.label = i < 8 ? T(kB[i]) : kB[i]; r.kind = MenuRow::Action;
            char nm[16]; si_map_name(i, nm); swprintf(vb[n], 16, L"%hs", nm[0] ? !strcmp(nm, "NONE") ? "-" : nm : i == ms - 1 ? "?" : " "); r.value = vb[n]; ++n;
        }
        selr = ms ? cur - first : -1;
        if (ms) swprintf(hb, 256, T(L"Pulsa en el mando: %ls.   Espacio: saltar este botón.   Esc: cancelar."), rows[selr].label);
        help = ms ? hb : T(L"Pulsa cualquier botón del mando que quieras usar.   Supr: volver al modo automático.   Esc: cancelar.");
    }
    MenuPage pg;
    for (int i = 0; i < kTabs_n; ++i) pg.tabs[i] = T(kTabs[i]);
    pg.nTabs = kTabs_n; pg.tab = t; pg.rows = rows; pg.nRows = n; pg.sel = selr;
    pg.help = help; pg.status = gpu; pg.pending = pending_any(); pg.pad = padSeen;
    host_menu_bitmap(pg, w, h, buf);
    return buf;
}
