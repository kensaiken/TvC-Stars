// Redraws the signs of the game that are pictures (ARCADE, MAIN MENU, CONTINUE?...) in the language of the F1 menu, with the port's own
// free typeface and the colours of the original sign. See rotulos.h for the table; the disc files are never touched.
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "russo_one.h"
#include "rotulos.h"
using namespace Gdiplus;
extern "C" int rt_lang(void);
static int column() { static const signed char c[] = {1, 1, 0, 2, 3, 4, 0, 5, 6}; const int l = rt_lang(); return l < 0 || l > 8 ? 0 : c[l]; }   // Japanese: signs stay in English
extern "C" int rot_find(unsigned long long h) { if (!column()) return -1; int a = 0, b = int(sizeof ROT / sizeof *ROT) - 1; while (a <= b) { const int m = (a + b) / 2; if (ROT[m].h == h) return m; if (ROT[m].h < h) a = m + 1; else b = m - 1; } return -1; }
extern "C" int rot_size(int w, int h) { if (!column()) return 0; for (const Rot& r : ROT) if (r.W == w && r.H == h) return 1; return 0; }

static FontFamily* family() {
    static FontFamily fam; static int st = 0;
    if (!st) { ULONG_PTR t; GdiplusStartupInput si; GdiplusStartup(&t, &si, nullptr); auto* pc = new PrivateFontCollection; int n = 0; st = pc->AddMemoryFont(russo_one_ttf, sizeof russo_one_ttf) == Ok && pc->GetFamilies(1, &fam, &n) == Ok && n == 1 ? 1 : -1; }
    return st > 0 ? &fam : nullptr;
}
static std::vector<std::wstring> lines(const wchar_t* s) { std::vector<std::wstring> v(1); for (; *s; ++s) if (*s == L'~') v.emplace_back(); else v.back() += *s; return v; }
static void add(GraphicsPath& p, const std::wstring& s, FontFamily* f) { p.AddString(s.c_str(), int(s.size()), f, FontStyleRegular, 100.f, PointF(0, 0), StringFormat::GenericTypographic()); }

/* the sign n at K times its size into o (ARGB, W*K x H*K) */
static int draw_sign(const Rot& r, const wchar_t* text, const wchar_t* orig, int K, const uint32_t* src, uint32_t* o) {
    FontFamily* fam = family(); if (!fam) return 0;
    const int W = r.W, H = r.H; memset(o, 0, size_t(W) * K * H * K * 4);
    float out = 0; for (int i = 0; i < r.nb; i++) out += r.bw[i];
    if (r.fl & 2) out = out / 2;
    const std::vector<std::wstring> L = lines(text), E = lines(orig);
    const float cx = (r.x0 + r.x1) / 2.f, bw = r.x1 - r.x0 - 2 * out, bh = r.y1 - r.y0 - 2 * out;
    // room: signs in the middle may grow to both sides, the others towards the free side
    const float zone = r.fl & 4 ? W / 2.f : float(W), m = 2 + out, left = float(r.x0), right = zone - r.x1; const int side = r.fl & 48 ? -1 : left + right < 8 || abs(left - right) < zone * .12f ? 0 : left < right ? -1 : 1;
    const float room = side == 0 ? 2 * std::min(cx, zone - cx) - 2 * m : r.fl & 32 ? r.x1 - r.x0 - 2 * out : side < 0 ? zone - r.x0 - out - m : r.x1 - out - m;
    // height of the plain capitals (the font's own measure) and natural narrowness of the original letters
    RectF b; float cap; { GraphicsPath p; add(p, L"H", fam); p.GetBounds(&b); cap = b.Height; }
    const float gap = r.fl & 32 ? .45f : .22f, eh = bh / (E.size() + gap * (E.size() - 1)), lh = std::min(bh / (L.size() + gap * (L.size() - 1)), r.fl & 16 ? eh * 1.1f : 1e9f); float ew = 1;
    for (const auto& s : E) { GraphicsPath p; add(p, s, fam); p.GetBounds(&b); ew = std::max(ew, b.Width); }
    const float nat = std::clamp(bw / (ew * eh / cap), .55f, 1.25f);
    // the accents of the capitals need air above; the first line shrinks a little when there is none
    GraphicsPath all; float top = float(r.y0) + out + (r.fl & 16 ? (bh - lh * (L.size() + gap * (L.size() - 1))) / 2 : 0); const float air = std::max(1.f, float(r.y0) - 1);
    float lw = 1; for (const auto& s : L) { GraphicsPath p; add(p, s, fam); p.GetBounds(&b); lw = std::max(lw, b.Width); }
    const float sl = r.fl & 1 ? .2f : 0; const float sx0 = lh / cap, sx = std::min(sx0 * (r.fl & 32 ? .9f : nat), (std::max(room, bw) - sl * lh) / lw);
    float base0; { GraphicsPath p; add(p, L"H", fam); p.GetBounds(&b); base0 = b.Y + b.Height; }
    for (size_t i = 0; i < L.size(); i++) {
        GraphicsPath p; add(p, L[i], fam); p.GetBounds(&b); if (b.Width <= 0) continue;
        float sy = sx0; const float base = top + lh * (i + 1) + gap * lh * i, up = base0 - b.Y; const float free = i ? lh * (1 + gap) : lh + air - out * .5f; if (up * sy > free) sy = free / up;
        const float w = b.Width * sx + sl * lh, x = side == 0 ? cx - w / 2 : side < 0 ? r.x0 + out : r.x1 - out - w;
        Matrix t(sx, 0, -sl * sy, sy, x - b.X * sx + sl * sy * base0, base - base0 * sy); p.Transform(&t); all.AddPath(&p, FALSE);
        if (r.fl & 4) { Matrix q(1, 0, 0, 1, W / 2.f, 0); p.Transform(&q); all.AddPath(&p, FALSE); }
    }
    Matrix k(float(K), 0, 0, float(K), 0, 0); all.Transform(&k); all.SetFillMode(FillModeWinding);
    Bitmap bm(W * K, H * K, W * K * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(o)); Graphics g(&bm); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf);
    if (r.fl & 32 && src) {   // the see-through panel and the icons of the original
        std::vector<uint32_t> ic(size_t(W) * H); for (int i = 0; i < W * H; i++) { const uint32_t c = src[i]; ic[i] = (c & 0xFF00FF00u) | (c >> 16 & 255) | (c & 255) << 16; }
        g.Clear(Color(ic[0])); Bitmap ib(W, H, W * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(ic.data())); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetCompositingMode(CompositingModeSourceCopy);
        g.SetClip(RectF(93.f * K, 0, float((W - 93) * K), float(H * K))); g.DrawImage(&ib, RectF(0, 0, float(W * K), float(H * K)), 0, 0, float(W), float(H), UnitPixel); g.ResetClip(); g.SetCompositingMode(CompositingModeSourceOver);
    }
    if (r.fl & 2) { g.SetSmoothingMode(SmoothingModeNone); g.SetCompositingMode(CompositingModeSourceCopy); }
    float e = r.fl & 2 ? out * 2 : out;
    for (int i = 0; i < r.nb; i++) { Pen p(Color(r.bc[i]), 2 * K * e); p.SetLineJoin(LineJoinRound); g.DrawPath(&p, &all); e -= r.bw[i]; }
    const float a0 = (r.fl & 8 ? r.x0 : r.y0) * float(K), a1 = (r.fl & 8 ? r.x1 : r.y1) * float(K);
    LinearGradientBrush br(PointF(r.fl & 8 ? a0 - 1 : 0, r.fl & 8 ? 0 : a0 - 1), PointF(r.fl & 8 ? a1 + 1 : 0, r.fl & 8 ? 0 : a1 + 1), Color(r.fill[0]), Color(r.fill[4]));
    Color c[7]; REAL q[7] = {0, .1f, .3f, .5f, .7f, .9f, 1}; for (int i = 0; i < 7; i++) c[i] = Color(r.fill[std::clamp(i - 1, 0, 4)]); br.SetInterpolationColors(c, q, 7); br.SetWrapMode(WrapModeTileFlipXY);
    g.FillPath(&br, &all);
    g.Flush(FlushIntentionSync); return 1;
}
extern "C" int rot_draw(int n, int K, const uint32_t* src, uint32_t* o) {   // src: the original picture (RGBA), for the ones that keep their icons
    const int lang = column(); return lang ? draw_sign(ROT[n], ROT_T[ROT[n].t][lang], ROT_T[ROT[n].t][0], K, src, o) : 0;
}
/* the main menu's "ONLINE ROLLBACK" (512x128), in the style of its neighbours */
extern "C" int rot_online(int K, uint32_t* o) {
    static const Rot r = {0, 512, 128, 10, 10, 470, 121, 0, 16, 1, {4}, {0xFF040404}, {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF}};
    return draw_sign(r, L"ONLINE~ROLLBACK", L"ONLINE~ROLLBACK", K, nullptr, o);
}
/* our own first screen, in place of the Wii Remote strap notice: W x H is the size of the picture on screen, which is 16:9 or 4:3 */
extern "C" int rot_boot(int W, int H, uint32_t* o) {
    static const wchar_t* const T[][7] = {
        {L"PLAY WITH A GAMEPAD OR THE KEYBOARD", L"JUEGA CON MANDO O TECLADO", L"JOUEZ À LA MANETTE OU AU CLAVIER", L"GIOCA CON IL PAD O LA TASTIERA", L"SPIELE MIT GAMEPAD ODER TASTATUR", L"JUGA AMB COMANDAMENT O TECLAT", L"XOGA CON MANDO OU TECLADO"},
        {L"OPTIONS", L"OPCIONES", L"OPTIONS", L"OPZIONI", L"OPTIONEN", L"OPCIONS", L"OPCIÓNS"},
        {L"FULLSCREEN", L"PANTALLA COMPLETA", L"PLEIN ÉCRAN", L"SCHERMO INTERO", L"VOLLBILD", L"PANTALLA COMPLETA", L"PANTALLA COMPLETA"},
        {L"Unofficial PC port made by fans", L"Versión para PC no oficial, hecha por fans", L"Portage PC non officiel, réalisé par des fans", L"Conversione per PC non ufficiale, fatta da fan", L"Inoffizielle PC-Version, von Fans gemacht", L"Versió per a PC no oficial, feta per fans", L"Versión para PC non oficial, feita por fans"}};
    FontFamily* fam = family(); if (!fam) return 0; const int l = column();
    Bitmap bm(W, H, W * 4, PixelFormat32bppARGB, reinterpret_cast<BYTE*>(o)); Graphics g(&bm); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf);
    const float u = H / 480.f, w = W / u; g.ScaleTransform(u, u); g.Clear(Color(255, 8, 8, 14));
    // slanted steel and purple bands, like the menus of the game
    auto band = [&](float x, float y, float bw, float bh, Color a, Color b) { const float s = bh * .5f; PointF p[4] = {{x + s, y}, {x + bw + s, y}, {x + bw, y + bh}, {x, y + bh}}; LinearGradientBrush br(PointF(0, y - 1), PointF(0, y + bh + 1), a, b); g.FillPolygon(&br, p, 4); };
    band(-140, 0, 150, 480, Color(255, 58, 44, 128), Color(255, 26, 18, 66)); band(24, 0, 10, 480, Color(255, 150, 152, 170), Color(255, 60, 62, 78));
    band(w - 250, 0, 10, 480, Color(255, 150, 152, 170), Color(255, 60, 62, 78)); band(w - 226, 0, 400, 480, Color(255, 58, 44, 128), Color(255, 26, 18, 66));
    // one line of letters, centred on cx: h = height of the capitals, never wider than mw
    auto text = [&](const wchar_t* s, float cx, float base, float h, float mw, float slant, Color top, Color bot, float edge, Color ec) {
        GraphicsPath hp; add(hp, L"H", fam); RectF b; hp.GetBounds(&b); const float cap = b.Height, by = b.Y + b.Height; GraphicsPath p; add(p, s, fam); p.GetBounds(&b);
        const float k = h / cap, kx = std::min(k, (mw - slant * h) / b.Width), tw = b.Width * kx + slant * h; Matrix m(kx, 0, -slant * k, k, cx - tw / 2 - b.X * kx + slant * k * by, base - by * k); p.Transform(&m); p.SetFillMode(FillModeWinding);
        if (edge > 0) { Pen e(ec, edge * 2); e.SetLineJoin(LineJoinRound); g.DrawPath(&e, &p); }
        LinearGradientBrush br(PointF(0, base - h * 1.35f), PointF(0, base + h * .35f), top, bot); g.FillPath(&br, &p); return tw; };
    const float c = w / 2;
    text(L"TvC STARS", c, 212, 78, w * .66f, .22f, Color(255, 255, 255, 255), Color(255, 150, 158, 190), 7, Color(255, 92, 64, 190));
    band(c - w * .3f, 238, w * .6f, 4, Color(255, 214, 40, 40), Color(255, 214, 40, 40));
    text(T[0][l], c, 288, 17, w * .7f, .15f, Color(255, 255, 255, 255), Color(255, 225, 228, 240), 2.5f, Color(255, 10, 8, 26));
    auto key = [&](const wchar_t* k, const wchar_t* s, float cx, float mw) {
        GraphicsPath hp; add(hp, L"H", fam); RectF b; hp.GetBounds(&b); const float cap = b.Height; GraphicsPath p; add(p, s, fam); p.GetBounds(&b); const float kw = 42, tw = std::min(mw - kw - 10, b.Width * 13 / cap), x = cx - (kw + 10 + tw) / 2;
        GraphicsPath q; const float R = 7, y = 326, kh = 28; q.AddArc(x, y, R * 2, R * 2, 180, 90); q.AddArc(x + kw - R * 2, y, R * 2, R * 2, 270, 90); q.AddArc(x + kw - R * 2, y + kh - R * 2, R * 2, R * 2, 0, 90); q.AddArc(x, y + kh - R * 2, R * 2, R * 2, 90, 90); q.CloseFigure();
        LinearGradientBrush br(PointF(0, y - 1), PointF(0, y + kh + 1), Color(255, 240, 241, 246), Color(255, 160, 164, 182)); g.FillPath(&br, &q);
        text(k, x + kw / 2, y + 20, 12, kw - 8, 0, Color(255, 20, 16, 44), Color(255, 20, 16, 44), 0, Color()); text(s, x + kw + 10 + tw / 2, y + 20.5f, 13, tw + 1, 0, Color(255, 255, 255, 255), Color(255, 225, 228, 240), 2, Color(255, 10, 8, 26)); };
    key(L"F1", T[1][l], c - w * .2f, w * .3f); key(L"F11", T[2][l], c + w * .11f, w * .34f);
    text(T[3][l], c, 392, 11, w * .7f, 0, Color(255, 176, 180, 200), Color(255, 176, 180, 200), 2, Color(255, 10, 8, 26));
    g.Flush(FlushIntentionSync); return 1;
}
#ifdef ROT_TEST   // contact sheet of a language, to look at the result without the game
static int tl; extern "C" int rt_lang(void) { return tl; }
int wmain(int c, wchar_t** v) { tl = _wtoi(v[1]); family(); const int C = 6, cw = 250, ch = 90, N = int(sizeof ROT / sizeof *ROT); { Bitmap s(C * cw, (N + C - 1) / C * ch, PixelFormat32bppARGB); Graphics g(&s); g.Clear(Color(255, 60, 60, 90)); g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    std::vector<int> ix; for (int i = 0; i < N; i++) ix.push_back(i); std::stable_sort(ix.begin(), ix.end(), [](int a, int b) { return ROT[a].t < ROT[b].t; });
    for (int j = 0; j < N; j++) { const Rot& r = ROT[ix[j]]; std::vector<uint32_t> o(size_t(r.W) * r.H * 4); rot_draw(ix[j], 2, nullptr, o.data()); Bitmap b(r.W * 2, r.H * 2, r.W * 8, PixelFormat32bppARGB, (BYTE*)o.data()); const float z = std::min((cw - 6.f) / r.W, (ch - 6.f) / r.H); g.DrawImage(&b, RectF(float(j % C * cw), float(j / C * ch), r.W * z, r.H * z)); }
    CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0, 0, 0xF8, 0x1E, 0xF3, 0x2E}}; s.Save(v[2], &png, nullptr); } return 0; }
#endif
