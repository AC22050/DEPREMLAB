/* DEPREM LAB - platform soyutlama katmani (PAL)
 * ui.c yalnizca bu arayuzu kullanir. Arka uclar:
 *   pal_raylib.c : masaustu raylib  VE  raylib4PlayStation (orbisdev, PS4)
 *   pal_sdl.c    : SDL2 + yazilim render  (masaustu Linux ve OpenOrbis PS4 .pkg)
 *   pal_ppm.c    : ekransiz test (goruntu dosyasi uretir)                               */
#ifndef PAL_H
#define PAL_H
#include "sim.h"
#include <stddef.h>

typedef struct { unsigned char r, g, b, a; } PCol;
static inline PCol RGBA(int r, int g, int b, int a) { PCol c = {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; return c; }
#define RGB(r, g, b) RGBA(r, g, b, 255)

/* DualShock 4 duzeni. Klavye/fare arka uclarca bunlara eslenir. */
enum { PB_CROSS, PB_CIRCLE, PB_SQUARE, PB_TRIANGLE, PB_L1, PB_R1, PB_L2, PB_R2, PB_L3, PB_R3,
       PB_OPTIONS, PB_TOUCHPAD, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_COUNT };

typedef struct {
    unsigned down, pressed;             /* bit maskeleri: 1u << PB_x  (basili / bu karede yeni basildi) */
    float lx, ly, rx, ry;               /* -1..1, olu bolge uygulanmis; ly/ry: yukari = +1 */
    float l2, r2;                       /* 0..1 */
    int has_pad;
    int has_mouse; float mx, my, mdx, mdy, wheel; int lmb, rmb;
    int quit;
} PalInput;

/* ---- arka uc yasam dongusu */
int  pal_init(void);
void pal_shutdown(void);
void pal_poll(PalInput *in);
double pal_time(void);                  /* saniye (monoton) */
const char *pal_name(void);
const char *pal_pad_debug(void);        /* ham dugme/eksen bilgisi (kumanda testi ekrani) */
int  pal_save_file(const char *name, const void *data, size_t n);
int  pal_load_file(const char *name, void *buf, size_t cap, size_t *got);

/* ---- cizim */
int  pal_width(void);
int  pal_height(void);
void pal_sky(PCol top, PCol bottom);    /* kareyi baslatir: temizle + derinlik sifirla */
void pal_present(void);
void pal_begin3d(V3 eye, V3 target, float fovy_deg);
void pal_end3d(void);
void pal_line3d(V3 a, V3 b, PCol c);
void pal_beam3d(V3 a, V3 b, float radius, PCol c);
void pal_tri3d(V3 a, V3 b, V3 c, PCol col);          /* cift tarafli, alfa destekli */
void pal_cube3d(V3 center, float size, PCol c);
void pal_cubewire3d(V3 center, float size, PCol c);
void pal_plane3d(V3 center, float half, PCol c);     /* yatay kare zemin */
void pal_rect(int x, int y, int w, int h, PCol c);   /* alfa destekli */
void pal_line2d(int x0, int y0, int x1, int y1, PCol c);
void pal_text(const char *utf8, int x, int y, int size, PCol c);
int  pal_text_width(const char *utf8, int size);

/* ---- ortak kamera matematigi (tum arka uclar ayni isin sonucunu verir) */
static inline V3 vcross(V3 a, V3 b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 vnorm(V3 a) { float l = vlen(a); return l > 1e-8f ? vmul(a, 1.0f / l) : V(0, 0, 1); }
static inline void cam_ray(V3 eye, V3 target, float fovy_deg, int w, int h, float mx, float my, V3 *org, V3 *dir) {
    V3 f = vnorm(vsub(target, eye)), r = vnorm(vcross(f, V(0, 1, 0))), u = vcross(r, f);
    float th = tanf(fovy_deg * 0.5f * 3.14159265f / 180.0f), asp = h > 0 ? (float)w / (float)h : 1.0f;
    float nx = (2.0f * mx / (float)(w > 0 ? w : 1) - 1.0f) * th * asp, ny = (1.0f - 2.0f * my / (float)(h > 0 ? h : 1)) * th;
    *org = eye; *dir = vnorm(vadd(f, vadd(vmul(r, nx), vmul(u, ny))));
}

/* ---- oyun (ui.c) */
void game_init(void);
void game_update(const PalInput *in, float dt);
void game_render(void);
int  game_wants_quit(void);
int  game_run(void);                    /* standart dongu: arka uclarin main()'i bunu cagirir */
const char *game_status(void);          /* test icin kisa durum metni */
#endif
