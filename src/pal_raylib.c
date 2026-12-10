/* DEPREM LAB - raylib arka ucu.
 *   Masaustu          : raylib >= 5.0 (klavye + fare + gamepad)
 *   raylib4PlayStation: -DDL_ORBISDEV ile derle (PS4, orbisdev). Fare/klavye yoktur; yalnizca gamepad(0) okunur.
 *                       Gamepad'in raylib'in standart gamepad API'siyle sunuldugu varsayilir (raylib4PlayStation
 *                       yamasi dugme esleme tablosunu gizli tutuyorsa, kumanda testi ekraninda dogrula).
 * NOT: Bu dosya PS4 donaniminda test edilmedi (bkz. README). */
#include "raylib.h"
#include "pal.h"
#include <stdio.h>
#include <string.h>

#ifdef DL_ORBISDEV
#define DL_HAS_KEYS 0
#else
#define DL_HAS_KEYS 1
#endif

static Font gFont;
static int fontOK, camSet;
static Camera3D cam;
static unsigned prevDown;
static char padDbg[160];

/* ---- font: sistem TTF'i varsa Turkce karakterli; yoksa varsayilan font + ASCII'ye cevirme */
static void LoadUIFont(void) {
    const char *paths[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
        "C:/Windows/Fonts/segoeui.ttf", "/System/Library/Fonts/Supplemental/Arial.ttf", NULL};
    int cp[160], n = 0;
    for (int c = 32; c < 127; c++) cp[n++] = c;
    const int ex[] = {0xE7, 0xC7, 0x11F, 0x11E, 0x131, 0x130, 0xF6, 0xD6, 0x15F, 0x15E, 0xFC, 0xDC, 0xB0, 0x2192, 0x2191, 0x2193, 0x2019, 0xB7, 0x2013};
    for (int i = 0; i < (int)(sizeof ex / sizeof ex[0]); i++) cp[n++] = ex[i];
    for (int i = 0; paths[i]; i++) if (FileExists(paths[i])) {
        gFont = LoadFontEx(paths[i], 40, cp, n);
        if (gFont.texture.id > 0) { SetTextureFilter(gFont.texture, TEXTURE_FILTER_BILINEAR); fontOK = 1; return; }
    }
    gFont = GetFontDefault();
}
static void Conv(const char *s, char *o, int max) {        /* UTF-8 -> ASCII (varsayilan font Turkce harf icermez); dize sonunu asmaz */
    if (!o || max <= 0) return;
    o[0] = 0;
    if (!s) return;
    int j = 0;
    for (int i = 0; s[i] && j < max - 3;) {
        unsigned char c = (unsigned char)s[i];
        if (fontOK || c < 0x80) { o[j++] = s[i++]; continue; }
        int need = c >= 0xE0 ? 3 : 2, avail = 1;
        if (s[i + 1]) { avail = 2; if (s[i + 2]) avail = 3; }
        if (avail < need || c < 0xC0) { o[j++] = '?'; i += (c < 0xC0 ? 1 : avail); continue; }
        unsigned char d = (unsigned char)s[i + 1], e = need == 3 ? (unsigned char)s[i + 2] : 0; char r = '?';
        if (c == 0xC3) r = d == 0xA7 ? 'c' : d == 0x87 ? 'C' : d == 0xB6 ? 'o' : d == 0x96 ? 'O' : d == 0xBC ? 'u' : d == 0x9C ? 'U' : '?';
        else if (c == 0xC4) r = d == 0x9F ? 'g' : d == 0x9E ? 'G' : d == 0xB1 ? 'i' : d == 0xB0 ? 'I' : '?';
        else if (c == 0xC5) r = d == 0x9F ? 's' : d == 0x9E ? 'S' : '?';
        else if (c == 0xC2) r = d == 0xB7 ? '-' : d == 0xB0 ? 'o' : '?';
        else if (c == 0xE2) { r = '>'; if (e == 0x91) r = '^'; if (e == 0x93) r = 'v'; }
        o[j++] = r; i += need;
    }
    o[j] = 0;
}

/* ---- yasam dongusu */
int pal_init(void) {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "DEPREM LAB");
#if DL_HAS_KEYS
    SetExitKey(KEY_NULL);                                  /* Esc pencereyi kapatmasin: menu tusu */
#endif
    SetTargetFPS(60);
    LoadUIFont();
    return IsWindowReady();
}
void pal_shutdown(void) { if (fontOK) UnloadFont(gFont); CloseWindow(); }
double pal_time(void) { return GetTime(); }
const char *pal_name(void) {
#ifdef DL_ORBISDEV
    return "raylib4PlayStation (orbisdev)";
#else
    return "raylib (masaustu)";
#endif
}
const char *pal_pad_debug(void) {
    if (!IsGamepadAvailable(0)) { snprintf(padDbg, sizeof padDbg, "gamepad(0) bulunamadi"); return padDbg; }
    snprintf(padDbg, sizeof padDbg, "%s | eksen sayisi %d", GetGamepadName(0), GetGamepadAxisCount(0));
    return padDbg;
}
static float dz(float v) { return (v > -0.18f && v < 0.18f) ? 0.0f : v; }
void pal_poll(PalInput *in) {
    memset(in, 0, sizeof *in);
    unsigned d = 0;
    if (IsGamepadAvailable(0)) {
        in->has_pad = 1;
        static const struct { int gb, pb; } M[] = {
            {GAMEPAD_BUTTON_RIGHT_FACE_DOWN, PB_CROSS}, {GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, PB_CIRCLE}, {GAMEPAD_BUTTON_RIGHT_FACE_LEFT, PB_SQUARE},
            {GAMEPAD_BUTTON_RIGHT_FACE_UP, PB_TRIANGLE}, {GAMEPAD_BUTTON_LEFT_TRIGGER_1, PB_L1}, {GAMEPAD_BUTTON_RIGHT_TRIGGER_1, PB_R1},
            {GAMEPAD_BUTTON_LEFT_TRIGGER_2, PB_L2}, {GAMEPAD_BUTTON_RIGHT_TRIGGER_2, PB_R2}, {GAMEPAD_BUTTON_LEFT_THUMB, PB_L3},
            {GAMEPAD_BUTTON_RIGHT_THUMB, PB_R3}, {GAMEPAD_BUTTON_MIDDLE_RIGHT, PB_OPTIONS}, {GAMEPAD_BUTTON_MIDDLE_LEFT, PB_TOUCHPAD},
            {GAMEPAD_BUTTON_LEFT_FACE_UP, PB_UP}, {GAMEPAD_BUTTON_LEFT_FACE_DOWN, PB_DOWN}, {GAMEPAD_BUTTON_LEFT_FACE_LEFT, PB_LEFT}, {GAMEPAD_BUTTON_LEFT_FACE_RIGHT, PB_RIGHT}};
        for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) if (IsGamepadButtonDown(0, M[i].gb)) d |= 1u << M[i].pb;
        in->lx = dz(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X)); in->ly = -dz(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y));
        in->rx = dz(GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X)); in->ry = -dz(GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y));
        in->l2 = (d >> PB_L2) & 1u; in->r2 = (d >> PB_R2) & 1u;
    }
#if DL_HAS_KEYS
    static const struct { int k, pb; } K[] = {
        {KEY_UP, PB_UP}, {KEY_DOWN, PB_DOWN}, {KEY_LEFT, PB_LEFT}, {KEY_RIGHT, PB_RIGHT}, {KEY_ENTER, PB_CROSS}, {KEY_SPACE, PB_CROSS},
        {KEY_BACKSPACE, PB_SQUARE}, {KEY_DELETE, PB_SQUARE}, {KEY_TAB, PB_TRIANGLE}, {KEY_M, PB_TRIANGLE}, {KEY_B, PB_CIRCLE}, {KEY_N, PB_CIRCLE},
        {KEY_Q, PB_L1}, {KEY_E, PB_R1}, {KEY_S, PB_L2}, {KEY_PAGE_DOWN, PB_L2}, {KEY_W, PB_R2}, {KEY_PAGE_UP, PB_R2},
        {KEY_Z, PB_L3}, {KEY_X, PB_R3}, {KEY_ESCAPE, PB_OPTIONS}, {KEY_F1, PB_OPTIONS}, {KEY_P, PB_TOUCHPAD}};
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) if (IsKeyDown(K[i].k)) d |= 1u << K[i].pb;
    if (IsKeyDown(KEY_D)) in->rx += 1; if (IsKeyDown(KEY_A)) in->rx -= 1; if (IsKeyDown(KEY_R)) in->ry += 1; if (IsKeyDown(KEY_F)) in->ry -= 1;
    if (IsKeyDown(KEY_I)) in->ly += 1; if (IsKeyDown(KEY_K)) in->ly -= 1; if (IsKeyDown(KEY_L)) in->lx += 1; if (IsKeyDown(KEY_J)) in->lx -= 1;
    in->has_mouse = 1; Vector2 m = GetMousePosition(), md = GetMouseDelta();
    in->mx = m.x; in->my = m.y; in->mdx = md.x; in->mdy = md.y; in->wheel = GetMouseWheelMove();
    in->lmb = IsMouseButtonDown(MOUSE_BUTTON_LEFT); in->rmb = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    if (WindowShouldClose()) in->quit = 1;
#endif
    in->down = d; in->pressed = d & ~prevDown; prevDown = d;
}

/* ---- cizim */
static Color C(PCol c) { Color r = {c.r, c.g, c.b, c.a}; return r; }
static Vector3 VV(V3 v) { Vector3 r = {v.x, v.y, v.z}; return r; }
int pal_width(void) { return GetScreenWidth(); }
int pal_height(void) { return GetScreenHeight(); }
void pal_sky(PCol top, PCol bot) {
    BeginDrawing(); ClearBackground(C(bot));
    DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(), C(top), C(bot));
    camSet = 0;
}
void pal_present(void) { EndDrawing(); }
void pal_begin3d(V3 eye, V3 target, float fovy) {
    cam.position = VV(eye); cam.target = VV(target); cam.up = (Vector3){0, 1, 0}; cam.fovy = fovy; cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(cam); camSet = 1;
}
void pal_end3d(void) { if (camSet) EndMode3D(); camSet = 0; }
void pal_line3d(V3 a, V3 b, PCol c) { DrawLine3D(VV(a), VV(b), C(c)); }
void pal_beam3d(V3 a, V3 b, float r, PCol c) { DrawCylinderEx(VV(a), VV(b), r, r, 5, C(c)); }
void pal_tri3d(V3 a, V3 b, V3 c, PCol col) { DrawTriangle3D(VV(a), VV(b), VV(c), C(col)); DrawTriangle3D(VV(a), VV(c), VV(b), C(col)); }
void pal_cube3d(V3 c, float s, PCol col) { DrawCube(VV(c), s, s, s, C(col)); }
void pal_cubewire3d(V3 c, float s, PCol col) { DrawCubeWires(VV(c), s, s, s, C(col)); }
void pal_plane3d(V3 c, float h, PCol col) { DrawPlane(VV(c), (Vector2){h * 2, h * 2}, C(col)); }
void pal_rect(int x, int y, int w, int h, PCol c) { DrawRectangle(x, y, w, h, C(c)); }
void pal_line2d(int x0, int y0, int x1, int y1, PCol c) { DrawLine(x0, y0, x1, y1, C(c)); }
void pal_text(const char *s, int x, int y, int size, PCol c) {
    char b[512]; Conv(s, b, sizeof b);
    DrawTextEx(gFont, b, (Vector2){(float)x, (float)y}, (float)size, fontOK ? 0.4f : 1.0f, C(c));
}
int pal_text_width(const char *s, int size) {
    char b[512]; Conv(s, b, sizeof b);
    return (int)MeasureTextEx(gFont, b, (float)size, fontOK ? 0.4f : 1.0f).x;
}

#ifndef DL_NO_MAIN
int main(void) { return game_run(); }
#endif
