/*
 * splash_art.h — Poseidon ADV boot splash "Sonar sweep" (style 5B, the owner's pick
 * 2026-12-04). Art and motion spec by BRAND (Brand-Studio
 * assets/poseidon/splash/, splash.py + the banner cell font); ported to the
 * device by PUIE.
 *
 * Hardware-agnostic: splash_draw_frame() is templated on a tiny GFX surface
 * (the subset of LovyanGFX primitives M5Canvas provides), so the firmware draws
 * into an M5Canvas and tools/render_splash renders the same frames on the host
 * for a preview against BRAND's reference art. One source of truth.
 *
 * 240x135 native, 48 frames @ 50 ms = two 1.2 s sweep turns. BRAND's own 5x7
 * cell font (no third-party fonts). The four contacts are at FIXED decorative
 * positions on device (BRAND's art derives them from bench data; the splash
 * must not imply live readings), and carry no node/pod names.
 */
#ifndef POSEIDON_SPLASH_ART_H
#define POSEIDON_SPLASH_ART_H

#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

namespace splash_art {

/* ---- geometry / timing (splash.py constants) ---------------------------- */
static const int W = 240, H = 135;
static const int CX = 60, CY = 61, R = 51;
static const int FRAMES = 48, TURN = 24;

/* ---- palette (RGB565, from palette.txt) --------------------------------- */
static const uint16_t PANEL = 0x0882, GRID = 0x10C4, LINE = 0x1946;
static const uint16_t SCOPE_IN = 0x0189, SCOPE_OUT = 0x00C5;
static const uint16_t RING = 0x1B71, RIM = 0x1AEF, SWEEP = 0x379A;
static const uint16_t TRIDENT = 0x7F3F, TRIDENT_SH = 0x09EB;
static const uint16_t WORD_TOP = 0xB79F, WORD_BOT = 0x1533;
static const uint16_t ADVC = 0x3E9F, AMBER = 0xFD84, DIM = 0x8CB4, STRAP = 0xD6DC;
static const uint16_t GREENC = 0x3EE9, ORANGEC = 0xFCC3, BLUEC = 0x3C7F, MAGENTAC = 0xD27E;
/* literals used by splash.py but not in the named palette */
static const uint16_t TRIDENT_MIX = 0x1B73; /* #1b6f9a */
static const uint16_t EXTRUDE     = 0x3209; /* #36424e */

/* blend a->b, t in 0..256 */
static inline uint16_t mix(uint16_t a, uint16_t b, int t)
{
    int r = (((a >> 11) & 31) * (256 - t) + ((b >> 11) & 31) * t) / 256;
    int g = (((a >> 5) & 63) * (256 - t) + ((b >> 5) & 63) * t) / 256;
    int bl = ((a & 31) * (256 - t) + (b & 31) * t) / 256;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

/* ---- BRAND's 5x7 cell font (banner.py F), 6 columns/char ---------------- */
struct Glyph { char c; const char *g; };
static const Glyph FONT[] = {
 {'A',".###.|#...#|#...#|#####|#...#|#...#|#...#"},{'B',"####.|#...#|#...#|####.|#...#|#...#|####."},
 {'C',".###.|#...#|#....|#....|#....|#...#|.###."},{'D',"####.|#...#|#...#|#...#|#...#|#...#|####."},
 {'E',"#####|#....|#....|####.|#....|#....|#####"},{'F',"#####|#....|#....|####.|#....|#....|#...."},
 {'G',".###.|#...#|#....|#.###|#...#|#...#|.####"},{'H',"#...#|#...#|#...#|#####|#...#|#...#|#...#"},
 {'I',".###.|..#..|..#..|..#..|..#..|..#..|.###."},{'J',"..###|...#.|...#.|...#.|...#.|#..#.|.##.."},
 {'K',"#...#|#..#.|#.#..|##...|#.#..|#..#.|#...#"},{'L',"#....|#....|#....|#....|#....|#....|#####"},
 {'M',"#...#|##.##|#.#.#|#.#.#|#...#|#...#|#...#"},{'N',"#...#|#...#|##..#|#.#.#|#..##|#...#|#...#"},
 {'O',".###.|#...#|#...#|#...#|#...#|#...#|.###."},{'P',"####.|#...#|#...#|####.|#....|#....|#...."},
 {'Q',".###.|#...#|#...#|#...#|#.#.#|#..#.|.##.#"},{'R',"####.|#...#|#...#|####.|#.#..|#..#.|#...#"},
 {'S',".####|#....|#....|.###.|....#|....#|####."},{'T',"#####|..#..|..#..|..#..|..#..|..#..|..#.."},
 {'U',"#...#|#...#|#...#|#...#|#...#|#...#|.###."},{'V',"#...#|#...#|#...#|#...#|#...#|.#.#.|..#.."},
 {'W',"#...#|#...#|#...#|#.#.#|#.#.#|#.#.#|.#.#."},{'X',"#...#|#...#|.#.#.|..#..|.#.#.|#...#|#...#"},
 {'Y',"#...#|#...#|.#.#.|..#..|..#..|..#..|..#.."},{'Z',"#####|....#|...#.|..#..|.#...|#....|#####"},
 {'0',".###.|#...#|#..##|#.#.#|##..#|#...#|.###."},{'1',"..#..|.##..|..#..|..#..|..#..|..#..|.###."},
 {'2',".###.|#...#|....#|...#.|..#..|.#...|#####"},{'3',"#####|...#.|..#..|...#.|....#|#...#|.###."},
 {'4',"...#.|..##.|.#.#.|#..#.|#####|...#.|...#."},{'5',"#####|#....|####.|....#|....#|#...#|.###."},
 {'6',"..##.|.#...|#....|####.|#...#|#...#|.###."},{'7',"#####|....#|...#.|..#..|.#...|.#...|.#..."},
 {'8',".###.|#...#|#...#|.###.|#...#|#...#|.###."},{'9',".###.|#...#|#...#|.####|....#|...#.|.##.."},
 {' ',".....|.....|.....|.....|.....|.....|....."},{'-',".....|.....|.....|.###.|.....|.....|....."},
 {'.',".....|.....|.....|.....|.....|.....|..#.."},{'/',"....#|....#|...#.|..#..|.#...|#....|#...."},
 {'!',"..#..|..#..|..#..|..#..|..#..|.....|..#.."},{':',".....|..#..|..#..|.....|..#..|..#..|....."},
 {'?',".###.|#...#|....#|...#.|..#..|.....|..#.."},
};
static const char *glyph_of(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (unsigned i = 0; i < sizeof(FONT) / sizeof(FONT[0]); ++i)
        if (FONT[i].c == c) return FONT[i].g;
    return "?###?|?...?|????#|???#?|??#??|?????|??#??"; /* never: shows as blocks */
}
static inline int tw(const char *s, int p) { return (int)strlen(s) * 6 * p - p; }

/* draw string s at cell size p, single colour */
template <class G>
static void text(G &g, const char *s, int x, int y, uint16_t col, int p = 1)
{
    for (int i = 0; s[i]; ++i) {
        const char *gl = glyph_of(s[i]);
        int c = 0, r = 0;
        for (const char *q = gl; *q; ++q) {
            if (*q == '|') { ++r; c = 0; continue; }
            if (*q == '#') g.fillRect(x + i * 6 * p + c * p, y + r * p, p, p, col);
            ++c;
        }
    }
}

/* ---- BRAND's trident (banner.py TRIDENT_LEFT, mirrored) ------------------ */
static const char *const TRIDENT_LEFT[] = {
    "..#......#", ".###....##", "#####..###",
    ".###....##", ".###....##", ".###....##", ".###....##",
    "..###...##", "...###..##", "....######", ".....#####",
    "........##","........##","........##","........##","........##","........##",
    "........##","........##","........##","........##","........##","........##",
    "........##","........##","........##","........##","........##","........##",
    "........##","........##","........##","........##",
    ".......###", "......####", ".......###", "........##",
};
static const int TRIDENT_ROWS = (int)(sizeof(TRIDENT_LEFT) / sizeof(TRIDENT_LEFT[0]));

/* mirror a left-half row and apply f(col,row) at each lit cell */
template <class F>
static void trident_cells(F f)
{
    for (int r = 0; r < TRIDENT_ROWS; ++r) {
        const char *row = TRIDENT_LEFT[r];
        int n = (int)strlen(row);
        for (int c = 0; c < n; ++c) if (row[c] == '#') f(c, r);
        /* full = row + reverse(row[:-1]) */
        for (int c = n - 2; c >= 0; --c) if (row[c] == '#') f((n - 1) + (n - 2 - c), r);
    }
}

/* ---- fixed decorative contacts (NOT bench-derived) ---------------------- */
struct Contact { int angle; float frac; uint16_t col; };
static const Contact CONTACTS[4] = {
    {-135, 0.58f, GREENC}, {-45, 0.80f, ORANGEC}, {45, 0.64f, BLUEC}, {135, 0.74f, MAGENTAC},
};

/* ---- one full frame ----------------------------------------------------- */
template <class G>
void splash_draw_frame(G &g, int i, const char *version)
{
    /* panel + 8px grid + rounded border */
    g.fillScreen(PANEL);
    for (int x = 0; x < W; x += 8) g.drawFastVLine(x, 0, H, GRID);
    for (int y = 0; y < H; y += 8) g.drawFastHLine(0, y, W, GRID);
    g.drawRoundRect(1, 1, W - 2, H - 2, 6, LINE);

    /* scope: radial fill */
    for (int r = R; r > 0; --r) {
        int t = (int)(powf((float)r / R, 1.5f) * 256.0f);
        g.fillCircle(CX, CY, r, mix(SCOPE_IN, SCOPE_OUT, t));
    }
    /* dashed range rings */
    for (int k = 1; k <= 2; ++k) {
        float rr = (float)R * k / 3.0f;
        for (int a = 0; a < 360; a += 6)
            g.drawPixel((int)lroundf(CX + rr * cosf(a * (float)M_PI / 180.0f)),
                        (int)lroundf(CY + rr * sinf(a * (float)M_PI / 180.0f)), RING);
    }
    /* crosshair */
    uint16_t cross = mix(RING, SCOPE_OUT, 115);
    g.drawLine(CX - R, CY, CX + R, CY, cross);
    g.drawLine(CX, CY - R, CX, CY + R, cross);

    /* sweep: leading edge at `ang`, 60-degree fading wake (clockwise). The wake
     * is drawn as 2-degree filled wedges with our own trig, so the device and
     * the host render identically regardless of the library's arc convention. */
    float ang = (i % TURN) * 360.0f / TURN - 90.0f;
    for (int k = 60; k > 0; k -= 2) {
        float t = 1.0f - k / 60.0f;
        uint16_t col = mix(SCOPE_IN, SWEEP, (int)(0.55f * t * t * 256.0f));
        float a0 = (ang - k) * (float)M_PI / 180.0f, a1 = (ang - k + 2) * (float)M_PI / 180.0f;
        g.fillTriangle(CX, CY,
                       (int)lroundf(CX + R * cosf(a0)), (int)lroundf(CY + R * sinf(a0)),
                       (int)lroundf(CX + R * cosf(a1)), (int)lroundf(CY + R * sinf(a1)), col);
    }
    float ar = ang * (float)M_PI / 180.0f;
    g.drawLine(CX, CY, (int)lroundf(CX + R * cosf(ar)), (int)lroundf(CY + R * sinf(ar)), SWEEP);
    g.drawCircle(CX, CY, R + 2, RIM);
    g.drawCircle(CX, CY, R + 1, RIM);

    /* trident at the heart: drop shadow, then the head (row gradient) */
    const int tx = CX - 9, ty = CY - 19;
    trident_cells([&](int c, int r) { g.drawPixel(tx + c + 1, ty + r + 1, TRIDENT_SH); });
    trident_cells([&](int c, int r) {
        g.drawPixel(tx + c, ty + r, mix(TRIDENT, TRIDENT_MIX, (int)(r / 38.0f * 256.0f)));
    });

    /* contacts: brighten as the sweep passes, decay to 25%; fixed positions */
    for (int k = 0; k < 4; ++k) {
        const Contact &ct = CONTACTS[k];
        float car = ct.angle * (float)M_PI / 180.0f;
        float dist = R * ct.frac;
        int bx = (int)lroundf(CX + dist * cosf(car)), by = (int)lroundf(CY + dist * sinf(car));
        float since = fmodf(ang - ct.angle, 360.0f); if (since < 0) since += 360.0f;
        float glow = 1.0f - since / 300.0f; if (glow < 0.25f) glow = 0.25f;
        g.fillRect(bx - 2, by - 2, 4, 4, mix(SCOPE_OUT, ct.col, (int)(glow * 256.0f)));
        if (since < 40.0f) {
            int rr = (int)(3 + since / 8.0f);
            g.drawCircle(bx, by, rr, mix(SCOPE_OUT, ct.col, (int)((1.0f - since / 40.0f) * 256.0f)));
        }
    }

    /* wordmark POSEIDON paints in column by column during the first turn */
    const char *word = "POSEIDON";
    const int wx = 130, wy = 30, p = 2;
    float reveal = (i >= TURN) ? 1.0f : (float)(i + 1) / TURN;
    float maxc = tw(word, 1);
    for (int ci = 0; word[ci]; ++ci) {
        const char *gl = glyph_of(word[ci]);
        int c = 0, r = 0;
        for (const char *q = gl; *q; ++q) {
            if (*q == '|') { ++r; c = 0; continue; }
            if (*q == '#') {
                int col_cell = ci * 6 + c;
                if (col_cell <= maxc * reveal) {
                    uint16_t col = mix(WORD_TOP, WORD_BOT, (int)(r / 6.0f * 256.0f));
                    g.fillRect(wx + col_cell * p + 1, wy + r * p + 1, p, p, mix(PANEL, EXTRUDE, 205));
                    g.fillRect(wx + col_cell * p, wy + r * p, p, p, col);
                }
            }
            ++c;
        }
    }
    if (reveal >= 1.0f) {
        text(g, "ADV", wx, wy + 20, ADVC, 2);
        text(g, "RF TEST LAB", wx, wy + 42, STRAP, 1);
    }

    /* boot strip: cosmetic time fill (see README — boot finishes before the splash) */
    const int segs = 16;
    int lit = (int)lroundf(segs * (float)(i + 1) / FRAMES); if (lit > segs) lit = segs;
    for (int s = 0; s < segs; ++s) {
        int x = 130 + s * 6;
        uint16_t c = mix(GREENC, AMBER, (int)(s / (float)(segs - 1) * 256.0f));
        g.fillRect(x, 98, 4, 6, s < lit ? c : mix(PANEL, c, (int)(0.14f * 256.0f)));
    }

    /* version + authorized-use line */
    char ver[32]; snprintf(ver, sizeof ver, "V%s", version ? version : "");
    text(g, ver, 130, 112, DIM, 1);
    text(g, "AUTHORIZED USE ONLY", 6, 124, mix(AMBER, PANEL, (int)(0.2f * 256.0f)), 1);
}

} /* namespace splash_art */

#endif /* POSEIDON_SPLASH_ART_H */
