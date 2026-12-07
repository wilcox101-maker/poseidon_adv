/*
 * render_splash.cpp — host preview of the Poseidon ADV boot splash.
 * Renders src/splash_art.h's frames to PPM with a tiny RGB565 canvas that
 * implements the same GFX primitive subset M5Canvas provides, so what the
 * device draws and what this previews are one code path. Dev tool only.
 *   g++ -std=gnu++17 -I../../src render_splash.cpp -o render_splash && ./render_splash out
 */
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "splash_art.h"

static const int W = 240, H = 135;

struct Canvas {
    uint16_t buf[W * H];
    inline void px(int x, int y, uint16_t c) { if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) buf[y * W + x] = c; }
    void fillScreen(uint16_t c) { for (int i = 0; i < W * H; ++i) buf[i] = c; }
    void drawPixel(int x, int y, uint16_t c) { px(x, y, c); }
    void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) px(x + i, y + j, c); }
    void drawFastHLine(int x, int y, int w, uint16_t c) { for (int i = 0; i < w; ++i) px(x + i, y, c); }
    void drawFastVLine(int x, int y, int h, uint16_t c) { for (int j = 0; j < h; ++j) px(x, y + j, c); }
    void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
        int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
        for (;;) { px(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } }
    }
    void fillCircle(int cx, int cy, int r, uint16_t c) {
        for (int y = -r; y <= r; ++y) { int yy = y * y; for (int x = -r; x <= r; ++x) if (x * x + yy <= r * r) px(cx + x, cy + y, c); }
    }
    void drawCircle(int cx, int cy, int r, uint16_t c) {
        int x = r, y = 0, err = 1 - r;
        while (x >= y) {
            px(cx + x, cy + y, c); px(cx + y, cy + x, c); px(cx - y, cy + x, c); px(cx - x, cy + y, c);
            px(cx - x, cy - y, c); px(cx - y, cy - x, c); px(cx + y, cy - x, c); px(cx + x, cy - y, c);
            ++y; if (err < 0) err += 2 * y + 1; else { --x; err += 2 * (y - x) + 1; }
        }
    }
    void drawRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
        drawFastHLine(x + r, y, w - 2 * r, c); drawFastHLine(x + r, y + h - 1, w - 2 * r, c);
        drawFastVLine(x, y + r, h - 2 * r, c); drawFastVLine(x + w - 1, y + r, h - 2 * r, c);
        int px_ = r, py = 0, err = 1 - r; int ox = x + r, oy = y + r, mx = x + w - 1 - r, my = y + h - 1 - r;
        while (px_ >= py) {
            px(mx + px_, my + py, c); px(mx + py, my + px_, c); px(ox - py, my + px_, c); px(ox - px_, my + py, c);
            px(ox - px_, oy - py, c); px(ox - py, oy - px_, c); px(mx + py, oy - px_, c); px(mx + px_, oy - py, c);
            ++py; if (err < 0) err += 2 * py + 1; else { --px_; err += 2 * (py - px_) + 1; }
        }
    }
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
        if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
        if (y1 > y2) { std::swap(y1, y2); std::swap(x1, x2); }
        if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
        auto edge = [](int ya, int xa, int yb, int xb, int y) -> int {
            if (yb == ya) return xa; return xa + (int)((long)(xb - xa) * (y - ya) / (yb - ya));
        };
        for (int y = y0; y <= y2; ++y) {
            int xa = edge(y0, x0, y2, x2, y);
            int xb = (y < y1) ? edge(y0, x0, y1, x1, y) : edge(y1, x1, y2, x2, y);
            if (xa > xb) std::swap(xa, xb);
            for (int x = xa; x <= xb; ++x) px(x, y, c);
        }
    }
};

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : ".";
    const char *version = argc > 2 ? argv[2] : "0.9.3";
    static Canvas cv;
    for (int i = 0; i < splash_art::FRAMES; ++i) {
        splash_art::splash_draw_frame(cv, i, version);
        char path[512]; snprintf(path, sizeof path, "%s/f%02d.ppm", out, i);
        FILE *f = fopen(path, "wb"); if (!f) { perror(path); return 1; }
        fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int k = 0; k < W * H; ++k) {
            uint16_t p = cv.buf[k];
            unsigned char rgb[3] = {
                (unsigned char)(((p >> 11) & 31) * 255 / 31),
                (unsigned char)(((p >> 5) & 63) * 255 / 63),
                (unsigned char)((p & 31) * 255 / 31) };
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
    }
    printf("rendered %d frames to %s\n", splash_art::FRAMES, out);
    return 0;
}
