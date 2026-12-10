/* DEPREM LAB - yazilim rasterlestirici. GPU/GL gerektirmez (OpenOrbis'te GPU render'i henuz kararli degil).
 * pal.h'deki cizim fonksiyonlarini uygular; arka uclar yalnizca soft_init() + soft_pixels() + sunum yapar. */
#include "pal.h"
#include "soft.h"
#include "font_data.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int W, H;
static uint32_t *fb;
static float *zb;
static V3 ceye, cr, cu, cf;
static float cfpx, ccx, ccy;
#define NEAR 0.3f

int soft_init(int w, int h) {
    free(fb); free(zb);
    fb = (uint32_t *)malloc((size_t)w * (size_t)h * 4); zb = (float *)malloc((size_t)w * (size_t)h * 4);
    if (!fb || !zb) { free(fb); free(zb); fb = NULL; zb = NULL; W = H = 0; return 0; }
    W = w; H = h; memset(fb, 0, (size_t)w * (size_t)h * 4);
    return 1;
}
uint32_t *soft_pixels(void) { return fb; }
int pal_width(void) { return W; }
int pal_height(void) { return H; }

static inline void blend(uint32_t *p, PCol c) {
    if (c.a == 255) { *p = 0xFF000000u | ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b; return; }
    uint32_t d = *p; int a = c.a;
    int dr = (int)((d >> 16) & 255), dg = (int)((d >> 8) & 255), db = (int)(d & 255);
    dr += ((c.r - dr) * a) / 255; dg += ((c.g - dg) * a) / 255; db += ((c.b - db) * a) / 255;
    *p = 0xFF000000u | ((uint32_t)dr << 16) | ((uint32_t)dg << 8) | (uint32_t)db;
}
void pal_sky(PCol top, PCol bot) {
    if (!fb) return;
    for (int y = 0; y < H; y++) {
        float t = H > 1 ? (float)y / (float)(H - 1) : 0;
        uint32_t c = 0xFF000000u | ((uint32_t)(top.r + (bot.r - top.r) * t) << 16) | ((uint32_t)(top.g + (bot.g - top.g) * t) << 8) | (uint32_t)(top.b + (bot.b - top.b) * t);
        uint32_t *row = fb + (size_t)y * (size_t)W;
        for (int x = 0; x < W; x++) row[x] = c;
    }
    for (size_t i = 0, n = (size_t)W * (size_t)H; i < n; i++) zb[i] = 1e30f;
}
void pal_rect(int x, int y, int w, int h, PCol c) {
    if (!fb) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > W ? W : x + w, y1 = y + h > H ? H : y + h;
    for (int j = y0; j < y1; j++) { uint32_t *row = fb + (size_t)j * (size_t)W; for (int i = x0; i < x1; i++) blend(&row[i], c); }
}
void pal_line2d(int x0, int y0, int x1, int y1, PCol c) {
    if (!fb) return;
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int n = 0; n < 8192; n++) {
        if (x0 >= 0 && y0 >= 0 && x0 < W && y0 < H) blend(&fb[(size_t)y0 * (size_t)W + (size_t)x0], c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ---- 3B */
void pal_begin3d(V3 eye, V3 target, float fovy) {
    ceye = eye; cf = vnorm(vsub(target, eye)); cr = vnorm(vcross(cf, V(0, 1, 0))); cu = vcross(cr, cf);
    cfpx = (H * 0.5f) / tanf(fovy * 0.5f * 3.14159265f / 180.0f); ccx = W * 0.5f; ccy = H * 0.5f;
}
void pal_end3d(void) {}
typedef struct { float x, y, z; } CV;
static CV tocam(V3 p) { V3 d = vsub(p, ceye); CV r = {vdot(d, cr), vdot(d, cu), vdot(d, cf)}; return r; }

static void tri2d(float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, PCol col) {
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (fabsf(area) < 1e-6f) return;
    float minx = fminf(x0, fminf(x1, x2)), maxx = fmaxf(x0, fmaxf(x1, x2)), miny = fminf(y0, fminf(y1, y2)), maxy = fmaxf(y0, fmaxf(y1, y2));
    int ix0 = (int)fmaxf(0.0f, floorf(minx)), ix1 = (int)fminf((float)W - 1, ceilf(maxx)), iy0 = (int)fmaxf(0.0f, floorf(miny)), iy1 = (int)fminf((float)H - 1, ceilf(maxy));
    if (ix0 > ix1 || iy0 > iy1) return;
    float inv = 1.0f / area, iz0 = 1.0f / z0, iz1 = 1.0f / z1, iz2 = 1.0f / z2;
    int opaque = col.a == 255;
    for (int y = iy0; y <= iy1; y++) {
        float py = (float)y + 0.5f;
        for (int x = ix0; x <= ix1; x++) {
            float px = (float)x + 0.5f;
            float l0 = ((x1 - px) * (y2 - py) - (y1 - py) * (x2 - px)) * inv, l1 = ((x2 - px) * (y0 - py) - (y2 - py) * (x0 - px)) * inv, l2 = 1.0f - l0 - l1;
            if (l0 < 0 || l1 < 0 || l2 < 0) continue;
            float z = 1.0f / (l0 * iz0 + l1 * iz1 + l2 * iz2);
            size_t idx = (size_t)y * (size_t)W + (size_t)x;
            if (z >= zb[idx]) continue;
            if (opaque) zb[idx] = z;
            blend(&fb[idx], col);
        }
    }
}
static void draw_cam_tri(CV a, CV b, CV c, PCol col) {
    CV in[3] = {a, b, c}, out[4]; int n = 0;
    for (int i = 0; i < 3; i++) {
        CV p = in[i], q = in[(i + 1) % 3]; int pin = p.z >= NEAR, qin = q.z >= NEAR;
        if (pin) out[n++] = p;
        if (pin != qin) { float t = (NEAR - p.z) / (q.z - p.z); CV m = {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, NEAR}; out[n++] = m; }
    }
    if (n < 3) return;
    for (int k = 1; k + 1 < n; k++) {
        CV v0 = out[0], v1 = out[k], v2 = out[k + 1];
        tri2d(ccx + v0.x * cfpx / v0.z, ccy - v0.y * cfpx / v0.z, v0.z, ccx + v1.x * cfpx / v1.z, ccy - v1.y * cfpx / v1.z, v1.z,
              ccx + v2.x * cfpx / v2.z, ccy - v2.y * cfpx / v2.z, v2.z, col);
    }
}
void pal_tri3d(V3 a, V3 b, V3 c, PCol col) { if (!fb) return; draw_cam_tri(tocam(a), tocam(b), tocam(c), col); }
void pal_beam3d(V3 a, V3 b, float r, PCol c) {
    if (!fb) return;
    CV ca = tocam(a), cb = tocam(b);
    if (ca.z < NEAR && cb.z < NEAR) return;
    if (ca.z < NEAR) { float t = (NEAR - ca.z) / (cb.z - ca.z); CV m = {ca.x + (cb.x - ca.x) * t, ca.y + (cb.y - ca.y) * t, NEAR}; ca = m; }
    else if (cb.z < NEAR) { float t = (NEAR - cb.z) / (ca.z - cb.z); CV m = {cb.x + (ca.x - cb.x) * t, cb.y + (ca.y - cb.y) * t, NEAR}; cb = m; }
    float ax = ccx + ca.x * cfpx / ca.z, ay = ccy - ca.y * cfpx / ca.z, bx = ccx + cb.x * cfpx / cb.z, by = ccy - cb.y * cfpx / cb.z;
    float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    float nx = len > 1e-4f ? -dy / len : 0, ny = len > 1e-4f ? dx / len : 1;
    float ha = fmaxf(0.6f, r * cfpx / ca.z), hb = fmaxf(0.6f, r * cfpx / cb.z), za = ca.z * 0.995f, zb2 = cb.z * 0.995f;
    tri2d(ax + nx * ha, ay + ny * ha, za, ax - nx * ha, ay - ny * ha, za, bx + nx * hb, by + ny * hb, zb2, c);
    tri2d(ax - nx * ha, ay - ny * ha, za, bx - nx * hb, by - ny * hb, zb2, bx + nx * hb, by + ny * hb, zb2, c);
}
void pal_line3d(V3 a, V3 b, PCol c) { pal_beam3d(a, b, 0.0f, c); }
static PCol shade(PCol c, float f) { return RGBA((int)(c.r * f), (int)(c.g * f), (int)(c.b * f), c.a); }
void pal_cube3d(V3 c, float s, PCol col) {
    float h = s * 0.5f; V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = V(c.x + ((i & 1) ? h : -h), c.y + ((i & 2) ? h : -h), c.z + ((i & 4) ? h : -h));
    static const int F[6][4] = {{2, 3, 7, 6}, {0, 1, 5, 4}, {0, 1, 3, 2}, {4, 5, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    static const float L[6] = {1.0f, 0.5f, 0.8f, 0.7f, 0.85f, 0.65f};
    for (int f = 0; f < 6; f++) { PCol fc = shade(col, L[f]); pal_tri3d(p[F[f][0]], p[F[f][1]], p[F[f][2]], fc); pal_tri3d(p[F[f][0]], p[F[f][2]], p[F[f][3]], fc); }
}
void pal_cubewire3d(V3 c, float s, PCol col) {
    float h = s * 0.5f; V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = V(c.x + ((i & 1) ? h : -h), c.y + ((i & 2) ? h : -h), c.z + ((i & 4) ? h : -h));
    for (int i = 0; i < 8; i++) for (int b = 1; b <= 4; b <<= 1) if (!(i & b)) pal_line3d(p[i], p[i | b], col);
}
void pal_plane3d(V3 c, float h, PCol col) {
    V3 a = V(c.x - h, c.y, c.z - h), b = V(c.x + h, c.y, c.z - h), d = V(c.x + h, c.y, c.z + h), e = V(c.x - h, c.y, c.z + h);
    pal_tri3d(a, b, d, col); pal_tri3d(a, d, e, col);
}

/* ---- yazi: UTF-8 -> 7x14 bitmap */
static int glyph_index(unsigned cp) {
    int lo = 0, hi = FONT_N - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (FONT_CP[m] == cp) return m; if (FONT_CP[m] < cp) lo = m + 1; else hi = m - 1; }
    return -1;
}
static unsigned next_cp(const char **s) {          /* gecersiz/kesik diziler '?' olur, dize sonunu asmaz */
    const unsigned char *p = (const unsigned char *)*s; unsigned c = p[0];
    if (c < 0x80) { *s += 1; return c; }
    int need = c >= 0xF0 ? 4 : (c >= 0xE0 ? 3 : (c >= 0xC0 ? 2 : 1)), got = 1;
    unsigned cp = need == 4 ? (c & 7) : (need == 3 ? (c & 15) : (need == 2 ? (c & 31) : 0));
    while (got < need && (p[got] & 0xC0) == 0x80) { cp = (cp << 6) | (p[got] & 63); got++; }
    *s += got;
    return (got == need && need > 1) ? cp : '?';
}
static int dwidth(int size) { int w = (int)(size * 0.5f + 0.5f); return w < 4 ? 4 : w; }
int pal_text_width(const char *s, int size) {
    int n = 0; if (!s) return 0;
    while (*s) { next_cp(&s); n++; }
    return n * dwidth(size);
}
void pal_text(const char *s, int x, int y, int size, PCol c) {
    if (!fb || !s || size < 6) return;
    int dw = dwidth(size), dh = size;
    while (*s) {
        unsigned cp = next_cp(&s); int gi = glyph_index(cp); if (gi < 0) gi = glyph_index('?');
        if (gi >= 0 && x + dw > 0 && x < W) {
            const unsigned char *g = FONT_BITS[gi];
            for (int j = 0; j < dh; j++) {
                int yy = y + j; if (yy < 0 || yy >= H) continue;
                int sy0 = j * FONT_H / dh, sy1 = ((j + 1) * FONT_H + dh - 1) / dh; if (sy1 <= sy0) sy1 = sy0 + 1; if (sy1 > FONT_H) sy1 = FONT_H;
                for (int i = 0; i < dw; i++) {
                    int xx = x + i; if (xx < 0 || xx >= W) continue;
                    int sx0 = i * FONT_W / dw, sx1 = ((i + 1) * FONT_W + dw - 1) / dw; if (sx1 <= sx0) sx1 = sx0 + 1; if (sx1 > FONT_W) sx1 = FONT_W;
                    int on = 0;
                    for (int sy = sy0; sy < sy1 && !on; sy++) for (int sx = sx0; sx < sx1; sx++) if (g[sy] & (1 << (FONT_W - 1 - sx))) { on = 1; break; }
                    if (on) blend(&fb[(size_t)yy * (size_t)W + (size_t)xx], c);
                }
            }
        }
        x += dw;
    }
}
