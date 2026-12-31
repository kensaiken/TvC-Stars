// The game's own typeface for the F1 menu and the online screen. The letters are read from the player's disc files at run time
// (nothing of them ships with the port): 24x24 cells, enlarged with a contrast curve so that the edges stay sharp at any size.
// The game has no accented letters, so accents are drawn over the plain ones. What the font lacks (Japanese, arrows) uses GDI+'s font.
#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "russo_one.h"
extern "C" const char* rt_files_dir(void);
namespace gf {
inline std::vector<uint8_t> sheet_, plt_; inline int state_ = 0;   // 0 not tried, 1 ready, -1 unavailable
struct Glyph { Gdiplus::Bitmap* bm = nullptr; float x0 = 0, x1 = 0, top = 0, bot = 0; bool ok = false; std::vector<uint32_t> sat; };   // in cell units (0..24)
inline Glyph cache_[2][0x700];
inline uint32_t be(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

inline bool unpack(const uint8_t* c, size_t n, std::vector<uint8_t>& o, size_t want) {
    size_t i = 0; int f = 0, k = 0; bool bad = false; o.clear(); o.reserve(want);
    auto byte = [&]() -> int { if (i >= n) { bad = true; return 0; } return c[i++]; };
    auto bit = [&]() { if (!k) { f = byte(); k = 8; } return (f >> --k) & 1; };
    while (!bad && o.size() < want) {
        if (bit()) { o.push_back(uint8_t(byte())); continue; }
        int L, off;
        if (!bit()) { L = bit() << 1; L = (L | bit()) + 2; off = byte() - 256; }
        else { int w = byte() << 8; w |= byte(); off = (w >> 3) - 0x2000; L = w & 7; if (!L) { L = byte() + 1; if (L == 1) break; } else L += 2; }
        while (L-- && o.size() < want) { const long long q = (long long)o.size() + off; o.push_back(q >= 0 ? o[size_t(q)] : 0); }
    }
    return !bad && o.size() == want;
}
inline bool load() {
    if (state_) return state_ > 0;
    state_ = -1;
    char p[1200]; snprintf(p, sizeof p, "%s/fpack/menu/014/0000.fpk", rt_files_dir());
    FILE* f = fopen(p, "rb"); if (!f) return false;
    std::vector<uint8_t> d; fseek(f, 0, SEEK_END); const long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz > 16 && sz < (64 << 20)) { d.resize(sz); if (fread(d.data(), 1, sz, f) != size_t(sz)) d.clear(); }
    fclose(f); if (d.empty()) return false;
    const uint32_t cnt = be(&d[4]);
    for (uint32_t i = 0; i < cnt && 0x10 + (i + 1) * 0x30 <= d.size(); ++i) {
        const uint8_t* e = &d[0x10 + i * 0x30]; const uint32_t o = be(e + 0x24), k = be(e + 0x28), u = be(e + 0x2c);
        const bool t = !strncmp((const char*)e, "font/0002.brtex", 32), q = !strncmp((const char*)e, "font/0002.brplt", 32);
        if (!(t || q) || o > d.size() || k > d.size() - o || u > (8u << 20)) continue;
        std::vector<uint8_t>& v = t ? sheet_ : plt_;
        if (k == u) v.assign(&d[o], &d[o] + u); else if (!unpack(&d[o], k, v, u)) v.clear();
    }
    if (sheet_.size() != 762752 || plt_.size() < 1024) return false;
    state_ = 1; return true;
}
inline int code_of(wchar_t c) {
    if (c >= L'0' && c <= L'9') return 0x56 + c - L'0';
    if (c >= L'A' && c <= L'Z') return 0x60 + c - L'A';
    if (c >= L'a' && c <= L'z') { static const uint16_t t[26] = {0x7a, 0x7b, 0x7c, 0x7d, 0x4f4, 0x4f6, 0x606, 0x601, 0x4f3, 0x605, 0x600, 0x4ef, 0x603, 0x604, 0x4ed, 0x609, 0x6e4, 0x4f0, 0x4ce, 0x4ee, 0x4f7, 0x4f1, 0x4f5, 0x61d, 0x4f2, 0x607}; return t[c - L'a']; }
    switch (c) { case L'?': return 0x39; case L'!': return 0x3a; case L',': return 0x35; case L'.': return 0x36; case L':': return 0x38; case L'…': return 0x40;
        case L'(': return 0x42; case L')': return 0x43; case L'+': return 0x4c; case L'-': return 0x4d; case L'<': case L'‹': return 0x4e; case L'>': case L'›': return 0x4f;
        case L'%': return 0x50; case L'&': return 0x51; case L'\'': case L'’': return 0x6e5; case L';': return 0x6e6; case L'#': return 0x6e7; case L'/': return 30; case L'_': return 27;
        case L'=': return 0x5c2; case L'"': return 0x2d; case L'·': return 0x37; }
    return -1;
}
// accented letter -> plain letter + mark (1 acute, 2 grave, 3 circumflex, 4 diaeresis, 5 tilde, 6 cedilla, 7 turned upside down)
inline wchar_t split(wchar_t c, int& mark) {
    static const wchar_t* k[] = {L"áéíóúÁÉÍÓÚ", L"aeiouAEIOU", L"àèìòùÀÈÌÒÙ", L"aeiouAEIOU", L"âêîôûÂÊÎÔÛ", L"aeiouAEIOU", L"äëïöüÄËÏÖÜ", L"aeiouAEIOU", L"ñãõÑÃÕ", L"naoNAO", L"çÇ", L"cC", L"¿¡", L"?!"};
    for (int i = 0; i < 7; ++i) if (const wchar_t* p = wcschr(k[2 * i], c)) { mark = i + 1; return k[2 * i + 1][p - k[2 * i]]; }
    mark = 0; return c;
}
inline Glyph& glyph(int code, bool nodot) {
    Glyph& G = cache_[nodot][code]; if (G.ok) return G; G.ok = true;
    const int pg = code / 441, cx = code % 441 % 21 * 24, cy = code % 441 / 21 * 24;
    static const uint32_t off[5] = {256, 127328, 254400, 381472, 635552};
    float a[24][24]; const uint8_t* s = &sheet_[off[pg]]; int np = 0; const uint8_t* pal = nullptr;
    if (pg == 3) for (size_t i = 0; i + 0x120 <= plt_.size(); i += 4) if (!memcmp(&plt_[i], "PLT0", 4) && np++ == 3) pal = &plt_[i + 0x40];
    for (int y = 0; y < 24; ++y) for (int x = 0; x < 24; ++x) { const int X = cx + x, Y = cy + y;
        if (pg != 3) { const int q = (Y % 8) * 8 + X % 8, b = s[(Y / 8) * 63 * 32 + (X / 8) * 32 + q / 2], v = q & 1 ? b & 15 : b >> 4; a[y][x] = v >= 8 ? 1.f : v / 8.f; }
        else { const int v = s[(Y / 4) * 63 * 32 + (X / 8) * 32 + (Y % 4) * 8 + X % 8]; const int w = pal && v < 0x70 ? pal[2 * v] << 8 | pal[2 * v + 1] : 0; a[y][x] = w & 0x8000 ? 1.f : (w >> 12) / 8.f; } }
    auto row = [&](int y) { for (int x = 0; x < 24; ++x) if (a[y][x] > .3f) return true; return false; };
    if (nodot) { int y = 0; while (y < 24 && !row(y)) ++y; int e = y; while (e < 24 && row(e)) ++e; if (e < 20) for (; y < e; ++y) for (int x = 0; x < 24; ++x) a[y][x] = 0; }
    G.x0 = 24; G.x1 = 0; G.top = 24; G.bot = 0;
    const int N = 144; G.bm = new Gdiplus::Bitmap(N, N, PixelFormat32bppARGB); Gdiplus::BitmapData bd; Gdiplus::Rect rc(0, 0, N, N);
    if (G.bm->LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) { G.x0 = 0; G.x1 = 7; return G; }
    auto w = [](float t) { t = std::fabs(t); return t < 1 ? 1 - 2.2f * t * t + 1.2f * t * t * t : t < 2 ? .8f * (-.5f * t * t * t + 2.5f * t * t - 4 * t + 2) : 0.f; };
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) {
        const float fx = (x + .5f) / 6 - .5f, fy = (y + .5f) / 6 - .5f; const int ix = int(std::floor(fx)), iy = int(std::floor(fy)); float v = 0, sw = 0;
        for (int j = -1; j < 3; ++j) for (int i = -1; i < 3; ++i) { const float k = w(fx - ix - i) * w(fy - iy - j); sw += k; if (ix + i >= 0 && ix + i < 24 && iy + j >= 0 && iy + j < 24) v += k * a[iy + j][ix + i]; }
        v = std::clamp((v / sw - .5f) * 3.f + .5f, 0.f, 1.f); reinterpret_cast<uint32_t*>((BYTE*)bd.Scan0 + y * bd.Stride)[x] = uint32_t(v * 255 + .5f) << 24 | 0xffffff;
        if (v > .5f) { G.x0 = std::min(G.x0, x / 6.f); G.x1 = std::max(G.x1, (x + 1) / 6.f); G.top = std::min(G.top, y / 6.f); G.bot = std::max(G.bot, (y + 1) / 6.f); } }   // ink limits to 1/6 of a cell pixel
    if (G.x1 <= G.x0) { G.x0 = 0; G.x1 = 7; }
    G.sat.assign(145 * 145, 0);   // summed coverage: the average of any rectangle in four reads
    for (int y = 0; y < N; ++y) { uint32_t run = 0; for (int x = 0; x < N; ++x) { run += reinterpret_cast<uint32_t*>((BYTE*)bd.Scan0 + y * bd.Stride)[x] >> 24; G.sat[(y + 1) * 145 + x + 1] = G.sat[y * 145 + x + 1] + run; } }
    G.bm->UnlockBits(&bd); return G;
}
inline float sat_at(const Glyph& G, float x, float y) {
    x = std::clamp(x, 0.f, 144.f); y = std::clamp(y, 0.f, 144.f); const int i = std::min(int(x), 143), j = std::min(int(y), 143); const float a = x - i, b = y - j; const uint32_t* p = &G.sat[j * 145 + i];
    return (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[145] * (1 - a) + p[146] * a) * b;
}
// coverage of a glyph in the box x,y,w,h, blended into premultiplied pixels
inline void stamp(uint32_t* px, int W, int H, const Glyph& G, float x, float y, float w, float h, Gdiplus::Color c, bool flip) {
    if (G.sat.empty()) return;
    const float sx = 144 / w, sy = 144 / h; const int x0 = std::max(0, int(std::floor(x))), x1 = std::min(W, int(std::ceil(x + w))), y0 = std::max(0, int(std::floor(y))), y1 = std::min(H, int(std::ceil(y + h)));
    for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) {
        float a = (i - x) * sx, b = (j - y) * sy, a2 = a + sx, b2 = b + sy; if (flip) { const float t = 144 - a2, v = 144 - b2; a2 = 144 - a; b2 = 144 - b; a = t; b = v; }
        const double sum = (double)sat_at(G, a2, b2) - sat_at(G, a, b2) - sat_at(G, a2, b) + sat_at(G, a, b); const float v = float(sum / (sx * sy * 255)) * c.GetA() / 255.f; if (v <= .003f) continue;
        const float q = std::min(v, 1.f); uint32_t& d = px[j * W + i]; auto ch = [&](int sh, float k) { return uint32_t(std::min(255.f, ((d >> sh) & 255) * (1 - q) + k * q + .5f)) << sh; };
        d = ch(24, 255) | ch(16, c.GetR()) | ch(8, c.GetG()) | ch(0, c.GetB()); }
}
constexpr float kCell = 1.22f, kGap = 2.1f, kSpace = 6.5f, kNarrow = .93f;   // cell size per font size; gaps in cell units
inline bool usable(const wchar_t* s) { if (!load()) return false; for (; *s; ++s) if (*s >= 0x2e80) return false; return true; }
inline float sys_w(Gdiplus::Graphics& g, wchar_t c, const Gdiplus::Font& f) { Gdiplus::RectF r; g.MeasureString(&c, 1, &f, Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic(), &r); return r.Width; }
inline float width(Gdiplus::Graphics& g, const wchar_t* s, int n, const Gdiplus::Font& f) {
    const float u = f.GetSize() * kCell / 24; float x = 0; int m;
    for (int i = 0; i < n; ++i) { if (s[i] == L' ') { x += kSpace * u * kNarrow; continue; } const int c = code_of(split(s[i], m));
        if (c < 0) x += sys_w(g, s[i], f) + kGap * u; else { const Glyph& G = glyph(c, false); x += (G.x1 - G.x0 + kGap) * u * kNarrow; } }
    return x;
}
inline void draw_raw(Gdiplus::Graphics& g, const wchar_t* s, int n, const Gdiplus::Font& f, Gdiplus::Color col, float x, float cy, uint32_t* px = nullptr, int pw = 0, int ph = 0) {
    const float u = f.GetSize() * kCell / 24, un = u * kNarrow, y0 = cy - 12.2f * u; int m;
    Gdiplus::ColorMatrix M = {{{col.GetR() / 255.f, 0, 0, 0, 0}, {0, col.GetG() / 255.f, 0, 0, 0}, {0, 0, col.GetB() / 255.f, 0, 0}, {0, 0, 0, col.GetA() / 255.f, 0}, {0, 0, 0, 0, 1}}};
    Gdiplus::ImageAttributes at; at.SetColorMatrix(&M); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); Gdiplus::SolidBrush br(col);
    for (int i = 0; i < n; ++i) {
        if (s[i] == L' ') { x += kSpace * un; continue; }
        const wchar_t b = split(s[i], m); const int c = code_of(b);
        if (c < 0) { g.DrawString(&s[i], 1, &f, Gdiplus::PointF(x, cy - f.GetHeight(&g) / 2), Gdiplus::StringFormat::GenericTypographic(), &br); x += sys_w(g, s[i], f) + kGap * u; continue; }
        const Glyph& G = glyph(c, b == L'i' && m >= 1 && m <= 5); const Glyph& B = glyph(c, false); const float gx = x - B.x0 * un;
        if (px) { if (m == 7) stamp(px, pw, ph, G, gx + (B.x0 + B.x1 - 24) * un, y0 + (B.top + B.bot - 24) * u, 24 * un, 24 * u, col, true); else stamp(px, pw, ph, G, gx, y0, 24 * un, 24 * u, col, false); }
        else if (m == 7) { const Gdiplus::PointF d[3] = {{gx + (B.x0 + B.x1) * un, y0 + (B.top + B.bot) * u}, {gx + (B.x0 + B.x1 - 24) * un, y0 + (B.top + B.bot) * u}, {gx + (B.x0 + B.x1) * un, y0 + (B.top + B.bot - 24) * u}};
            g.DrawImage(G.bm, d, 3, 0, 0, 144, 144, Gdiplus::UnitPixel, &at); }
        else g.DrawImage(G.bm, Gdiplus::RectF(gx, y0, 24 * un, 24 * u), 0, 0, 144, 144, Gdiplus::UnitPixel, &at);
        if (m && m < 7) {
            const float mx = gx + (G.x0 + G.x1) / 2 * un, t = y0 + (m == 6 ? G.bot : G.top) * u; Gdiplus::Pen p(col, 1.9f * u); p.SetLineJoin(Gdiplus::LineJoinRound);
            if (m == 1) g.DrawLine(&p, mx - 1.2f * u, t - 1.3f * u, mx + 1.6f * u, t - 4.4f * u);
            if (m == 2) g.DrawLine(&p, mx + 1.2f * u, t - 1.3f * u, mx - 1.6f * u, t - 4.4f * u);
            if (m == 3) { const Gdiplus::PointF q[3] = {{mx - 2.9f * u, t - 1.3f * u}, {mx, t - 4.f * u}, {mx + 2.9f * u, t - 1.3f * u}}; g.DrawLines(&p, q, 3); }
            if (m == 4) for (int k = -1; k < 2; k += 2) g.FillRectangle(&br, mx + (k * 2.4f - 1.1f) * u, t - 4.f * u, 2.2f * u, 2.3f * u);
            if (m == 5) { const Gdiplus::PointF q[4] = {{mx - 3.6f * u, t - 1.7f * u}, {mx - 1.4f * u, t - 5.2f * u}, {mx + 1.4f * u, t - .4f * u}, {mx + 3.6f * u, t - 3.8f * u}}; g.DrawBeziers(&p, q, 4); }
            if (m == 6) { const Gdiplus::PointF q[4] = {{mx, t - .3f * u}, {mx + 3.2f * u, t + 1.f * u}, {mx + 1.8f * u, t + 3.8f * u}, {mx - 1.8f * u, t + 2.9f * u}}; Gdiplus::Pen p2(col, 1.5f * u); g.DrawBeziers(&p2, q, 4); }
        }
        x += (B.x1 - B.x0 + kGap) * un;
    }
}
// GDI+ snaps small pictures to whole pixels, which spoils the spacing, and is slow at it: the letters of a line are sampled here
inline void draw(Gdiplus::Graphics& g, const wchar_t* s, int n, const Gdiplus::Font& f, Gdiplus::Color col, float x, float cy) {
    const float z = f.GetSize(); const int pad = int(z * .5f) + 2, W = int(width(g, s, n, f)) + 2 * pad + 1, H = int(z * 1.7f) + 4;
    std::vector<uint32_t> px(size_t(W) * H); const float ix = std::floor(x), iy = std::floor(cy - H / 2.f);
    Gdiplus::Bitmap b(W, H, W * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(px.data()));
    { Gdiplus::Graphics q(&b); q.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); q.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); q.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
      draw_raw(q, s, n, f, col, pad + x - ix, cy - iy, px.data(), W, H); q.Flush(Gdiplus::FlushIntentionSync); }
    const auto po = g.GetPixelOffsetMode(); const auto im = g.GetInterpolationMode(); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
    g.DrawImage(&b, Gdiplus::RectF(ix - pad, iy, float(W), float(H)), 0, 0, float(W), float(H), Gdiplus::UnitPixel); g.SetPixelOffsetMode(po); g.SetInterpolationMode(im);
}
// ---- lettering for titles, options and buttons: heavy and slanted like the signs of the game's menus (GALLERY, SHOP...).
// It is used for every font created with the italic style; texts it cannot write (Japanese, symbols) keep the other fonts.
struct Sign { Gdiplus::PrivateFontCollection pc; Gdiplus::FontFamily fam[1]; bool ok = false; float mid = 0; };
constexpr float kSlant = .2f, kSign = .93f;
inline Sign& sign_font() {
    static Sign* s; if (s) return *s; s = new Sign; int n = 0;
    if (s->pc.AddMemoryFont(russo_one_ttf, sizeof russo_one_ttf) == Gdiplus::Ok && s->pc.GetFamilies(1, s->fam, &n) == Gdiplus::Ok && n == 1) {
        Gdiplus::GraphicsPath p; p.AddString(L"H", 1, &s->fam[0], Gdiplus::FontStyleRegular, 100, Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic());
        Gdiplus::RectF r; if (p.GetBounds(&r) == Gdiplus::Ok && r.Height > 20) { s->mid = (r.Y + r.Height / 2) / 100; s->ok = true; } }
    return *s;
}
inline bool is_sign(const wchar_t* s, const Gdiplus::Font& f) {
    if (!(f.GetStyle() & Gdiplus::FontStyleItalic)) return false;
    for (; *s; ++s) if (*s >= 0x180 && !wcschr(L"–—‘’“”…‹›", *s)) return false;
    return sign_font().ok;
}
inline float sign_w(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f) {
    Gdiplus::Font q(&sign_font().fam[0], f.GetSize() * kSign, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel); Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic()); sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::RectF r; g.MeasureString(s, -1, &q, Gdiplus::PointF(0, 0), &sf, &r); return r.Width + f.GetSize() * .06f;
}
inline void sign(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f, Gdiplus::Color c, float x, float cy, bool chrome = false) {
    using namespace Gdiplus; const float z = f.GetSize() * kSign; Sign& S = sign_font(); GraphicsPath p;
    p.AddString(s, -1, &S.fam[0], FontStyleRegular, z, PointF(x, cy - S.mid * z), StringFormat::GenericTypographic());
    Matrix m(1, 0, -kSlant, 1, kSlant * cy, 0); p.Transform(&m); const SmoothingMode sm = g.GetSmoothingMode(); g.SetSmoothingMode(SmoothingModeAntiAlias);
    const bool dark = c.GetR() * 3 + c.GetG() * 6 + c.GetB() < 1100;   // dark letters go on light plates: no outline
    if (!dark || chrome) { Pen o(Color(BYTE(c.GetA() * (chrome ? 1.f : .62f)), 0, 0, 0), z * (chrome ? .2f : .13f)); o.SetLineJoin(LineJoinRound); Matrix d(1, 0, 0, 1, z * .03f, z * .05f); GraphicsPath* q = p.Clone(); q->Transform(&d); g.DrawPath(&o, q); delete q; }
    if (!chrome) { SolidBrush b(c); g.FillPath(&b, &p); }
    else { const float a = cy - z * .42f, h = z * .84f; LinearGradientBrush b(PointF(0, a), PointF(0, a + h), c, c);
        const Color k[6] = {Color(255, 255, 255, 255), Color(255, 226, 232, 240), Color(255, 118, 130, 148), Color(255, 250, 252, 255), Color(255, 206, 214, 226), Color(255, 150, 160, 176)}; const REAL t[6] = {0, .42f, .5f, .54f, .78f, 1}; b.SetInterpolationColors(k, t, 6); b.SetWrapMode(WrapModeTileFlipXY); g.FillPath(&b, &p);
        Pen e(Color(200, 255, 255, 255), std::max(1.f, z * .018f)); g.DrawPath(&e, &p); }
    g.SetSmoothingMode(sm);
}
inline float text_width(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f) {
    if (is_sign(s, f)) return sign_w(g, s, f);
    if (usable(s)) return width(g, s, int(wcslen(s)), f);
    Gdiplus::RectF r; g.MeasureString(s, -1, &f, Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic(), &r); return r.Width;
}
// one line, vertically centred on cy; align 0 left of x, 1 centred on x, 2 right of x
inline void line(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f, Gdiplus::Color c, float x, float cy, int align = 0, bool slanted = false) {
    const float tw = align ? text_width(g, s, f) : 0, tx = align == 0 ? x : align == 1 ? x - tw / 2 : x - tw;
    if (!slanted && is_sign(s, f)) { sign(g, s, f, c, tx, cy); return; }
    if (usable(s)) { if (slanted) draw_raw(g, s, int(wcslen(s)), f, c, tx, cy); else draw(g, s, int(wcslen(s)), f, c, tx, cy); return; }
    Gdiplus::SolidBrush b(c); g.DrawString(s, -1, &f, Gdiplus::PointF(tx, cy - f.GetHeight(&g) / 2), Gdiplus::StringFormat::GenericTypographic(), &b);
}
// several lines inside a box, broken at spaces; shrinks the text a little when it does not fit
inline void box(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f, Gdiplus::Color c, Gdiplus::RectF r, bool middle) {
    if (!usable(s)) { Gdiplus::StringFormat sf; if (middle) sf.SetLineAlignment(Gdiplus::StringAlignmentCenter); sf.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
        Gdiplus::SolidBrush b(c); g.DrawString(s, -1, &f, r, &sf, &b); return; }
    Gdiplus::FontFamily ff; f.GetFamily(&ff);
    for (float z = f.GetSize();; z *= .94f) {
        Gdiplus::Font q(&ff, z, f.GetStyle(), Gdiplus::UnitPixel); std::vector<std::pair<int, int>> L; const int n = int(wcslen(s)); int a = 0;
        while (a < n) { int e = a, k = a; while (k < n) { int w = k; while (w < n && s[w] != L' ') ++w; if (e > a && width(g, s + a, w - a, q) > r.Width) break; e = w; k = w; while (k < n && s[k] == L' ') ++k; }
            L.push_back({a, e - a}); a = e; while (a < n && s[a] == L' ') ++a; }
        const float lh = z * 1.34f; if (lh * L.size() > r.Height && z > f.GetSize() * .72f) continue;
        float y = r.Y + lh / 2 + (middle ? std::max(0.f, (r.Height - lh * L.size()) / 2) : 0);
        for (auto& l : L) { draw(g, s + l.first, l.second, q, c, r.X, y); y += lh; } return;
    }
}
// slanted chrome title, like the headings of the game's own menus
inline float title(Gdiplus::Graphics& g, const wchar_t* s, const Gdiplus::Font& f, float x, float cy) {
    if (is_sign(s, f)) { sign(g, s, f, Gdiplus::Color(255, 255, 255, 255), x, cy, true); return sign_w(g, s, f); }
    const float z = f.GetSize(), w = text_width(g, s, f); const Gdiplus::GraphicsState st = g.Save();
    Gdiplus::Matrix sh(1, 0, -.22f, 1, .22f * cy, 0); g.MultiplyTransform(&sh);
    line(g, s, f, Gdiplus::Color(200, 0, 0, 0), x + z * .05f, cy + z * .06f, 0, true);
    line(g, s, f, Gdiplus::Color(255, 178, 186, 194), x, cy, 0, true);
    g.SetClip(Gdiplus::RectF(x - z, cy - z, w + 2 * z, z * 1.04f)); line(g, s, f, Gdiplus::Color(255, 255, 255, 255), x, cy, 0, true);
    g.Restore(st); return w;
}
// the frame of the gallery and shop screens: dark blue background, silver bars and a black heading with a slanted end
inline void panel(Gdiplus::Graphics& g, float x, float y, float w, float h, float head, float foot, float headw) {
    using namespace Gdiplus; const float t = h * .008f, cut = head * .55f;
    { LinearGradientBrush b(PointF(0, y), PointF(0, y + h), Color(248, 6, 22, 44), Color(250, 2, 8, 18)); g.FillRectangle(&b, x, y, w, h); }
    { const GraphicsState st = g.Save(); g.SetClip(RectF(x, y, w, h)); GraphicsPath e; e.AddEllipse(x + w * .28f, y + h * .02f, w * 1.05f, h * 1.05f); PathGradientBrush b(&e); b.SetCenterColor(Color(120, 0, 118, 132)); Color c(0, 0, 90, 110); int k = 1; b.SetSurroundColors(&c, &k); g.FillPath(&b, &e);
      Pen r(Color(20, 120, 220, 235), t * .6f); for (int i = 1; i < 5; ++i) g.DrawEllipse(&r, x + w * (.80f - i * .13f), y + h * (.55f - i * .16f), w * i * .26f, h * i * .32f); g.Restore(st); }
    auto silver = [&](float yy, float hh) { LinearGradientBrush b(PointF(0, yy - 1), PointF(0, yy + hh + 1), Color(255, 0, 0, 0), Color(255, 0, 0, 0)); const Color c[4] = {Color(255, 250, 250, 252), Color(255, 176, 180, 186), Color(255, 222, 225, 229), Color(255, 120, 125, 132)}; const REAL p[4] = {0, .45f, .6f, 1}; b.SetInterpolationColors(c, p, 4); g.FillRectangle(&b, x, yy, w, hh); };
    silver(y, head * .2f); { SolidBrush k(Color(255, 4, 5, 8)); const PointF q[4] = {{x, y + head * .2f}, {x + headw + cut, y + head * .2f}, {x + headw, y + head}, {x, y + head}}; g.FillPolygon(&k, q, 4); }
    { Pen p(Color(255, 214, 218, 224), t); const PointF q[4] = {{x, y + head}, {x + headw, y + head}, {x + headw + cut * 1.0f, y + head * .2f}, {x + w, y + head * .2f}}; g.DrawLines(&p, q, 4); Pen gr(Color(255, 132, 232, 40), t * .7f); g.DrawLine(&gr, x + headw + cut * .75f, y + head, x + headw + cut * 1.62f, y + head * .3f); g.DrawLine(&gr, x + headw + cut * 1.15f, y + head, x + headw + cut * 2.02f, y + head * .3f); }
    { SolidBrush k(Color(235, 3, 4, 7)); g.FillRectangle(&k, x, y + h - foot, w, foot); Pen p(Color(255, 190, 195, 202), t * .7f); g.DrawLine(&p, x, y + h - foot, x + w, y + h - foot); silver(y + h - foot * .16f, foot * .16f); }
    Pen b(Color(255, 150, 155, 163), t); g.DrawRectangle(&b, x + t / 2, y + t / 2, w - t, h - t);
}
// highlighted line of a list
inline void select(Gdiplus::Graphics& g, float x, float y, float w, float h) {
    using namespace Gdiplus; LinearGradientBrush b(PointF(x - 1, 0), PointF(x + w + 1, 0), Color(240, 214, 66, 8), Color(215, 150, 36, 4)); g.FillRectangle(&b, x, y, w, h);
    SolidBrush l(Color(255, 255, 170, 60)); g.FillRectangle(&l, x, y, w, std::max(1.f, h * .035f)); g.FillRectangle(&l, x, y + h - std::max(1.f, h * .035f), w, std::max(1.f, h * .035f));
    SolidBrush r(Color(255, 232, 20, 20)); const PointF q[3] = {{x - h * .02f, y + h * .12f}, {x + h * .36f, y + h * .5f}, {x - h * .02f, y + h * .88f}}; g.FillPolygon(&r, q, 3);
}
} // namespace gf
