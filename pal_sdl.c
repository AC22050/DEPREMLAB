/* DEPREM LAB - SDL2 arka ucu (yazilim render). Hedefler:
 *   - OpenOrbis PS4 (-DDL_OPENORBIS): SDL2 portu (SDL-PS4) uzerinden; GPU/GL gerekmez
 *   - masaustu Linux/Windows/macOS: SDL2 ile (kumanda + klavye + fare)
 * Kumanda: once SDL_GameController (DualShock 4 dahil standart eslesme). SDL bu cihazi GameController olarak
 * tanimazsa ham Joystick'e dusulur ve asagidaki JOY_* tablosu kullanilir. Tablo PS4 portunda farkliysa
 * "Kumanda testi" ekrani ham numaralari gosterir; yalnizca bu tabloyu duzelt.
 * NOT: Bu dosya PS4 donaniminda test edilmedi (bkz. README). */
#include "pal.h"
#include "soft.h"
#include <stdio.h>
#include <string.h>
#if defined(__has_include)
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#else
#include <SDL2/SDL.h>
#endif

#ifdef DL_OPENORBIS
#ifndef DL_RW
#define DL_RW 960
#define DL_RH 540
#endif
#define DL_KEYS 0
#else
#ifndef DL_RW
#define DL_RW 1280
#define DL_RH 720
#endif
#define DL_KEYS 1
#endif

/* ham Joystick yedek tablosu (SDL'in HIDAPI PS4 siralamasi; PS4 portunda dogrula) */
#ifndef JOY_CROSS
#define JOY_CROSS 0
#define JOY_CIRCLE 1
#define JOY_SQUARE 2
#define JOY_TRIANGLE 3
#define JOY_OPTIONS 6
#define JOY_L3 7
#define JOY_R3 8
#define JOY_L1 9
#define JOY_R1 10
#define JOY_UP 11
#define JOY_DOWN 12
#define JOY_LEFT 13
#define JOY_RIGHT 14
#define JOY_TOUCHPAD 15
#define JOY_AX_LX 0
#define JOY_AX_LY 1
#define JOY_AX_RX 2
#define JOY_AX_RY 3
#define JOY_AX_L2 4
#define JOY_AX_R2 5
#endif

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static SDL_GameController *gc;
static SDL_Joystick *joy;
static unsigned prevDown;
static int quitFlag;
static float wheelAcc;
static char padDbg[200];

static void ClosePad(void) {
    if (gc) { SDL_GameControllerClose(gc); gc = NULL; }
    if (joy) { SDL_JoystickClose(joy); joy = NULL; }
}
static void OpenPad(void) {
    if (gc || joy) return;
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) if (SDL_IsGameController(i)) { gc = SDL_GameControllerOpen(i); if (gc) return; }
    if (n > 0) joy = SDL_JoystickOpen(0);
}
int pal_init(void) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) return 0;
    Uint32 wf = 0;
#ifndef DL_OPENORBIS
    wf = SDL_WINDOW_RESIZABLE;
#endif
    win = SDL_CreateWindow("DEPREM LAB", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, DL_RW, DL_RH, wf);
    if (!win) return 0;
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) return 0;
    SDL_RenderSetLogicalSize(ren, DL_RW, DL_RH);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, DL_RW, DL_RH);
    if (!tex || !soft_init(DL_RW, DL_RH)) return 0;
    OpenPad();
    return 1;
}
void pal_shutdown(void) {
    ClosePad();
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
}
double pal_time(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }
const char *pal_name(void) {
#ifdef DL_OPENORBIS
    return "SDL2 + yazilim render (OpenOrbis PS4)";
#else
    return "SDL2 + yazilim render";
#endif
}
const char *pal_pad_debug(void) {
    int w = 0;
    if (gc) { w = snprintf(padDbg, sizeof padDbg, "GameController: %s", SDL_GameControllerName(gc) ? SDL_GameControllerName(gc) : "?"); }
    else if (joy) {
        w = snprintf(padDbg, sizeof padDbg, "Joystick '%s' dugme:", SDL_JoystickName(joy) ? SDL_JoystickName(joy) : "?");
        int nb = SDL_JoystickNumButtons(joy), na = SDL_JoystickNumAxes(joy);
        for (int i = 0; i < nb && i < 24 && w < (int)sizeof padDbg - 8; i++) if (SDL_JoystickGetButton(joy, i)) w += snprintf(padDbg + w, sizeof padDbg - (size_t)w, " %d", i);
        if (w < (int)sizeof padDbg - 40) w += snprintf(padDbg + w, sizeof padDbg - (size_t)w, " | eksen:");
        for (int i = 0; i < na && i < 6 && w < (int)sizeof padDbg - 12; i++) w += snprintf(padDbg + w, sizeof padDbg - (size_t)w, " %d", SDL_JoystickGetAxis(joy, i) / 1000);
    } else snprintf(padDbg, sizeof padDbg, "kumanda bulunamadi (SDL_NumJoysticks=%d)", SDL_NumJoysticks());
    return padDbg;
}
static float ax(Sint16 v) { float f = (float)v / 32767.0f; return (f > -0.18f && f < 0.18f) ? 0.0f : f; }
void pal_poll(PalInput *in) {
    memset(in, 0, sizeof *in);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) quitFlag = 1;
        else if (e.type == SDL_MOUSEWHEEL) wheelAcc += (float)e.wheel.y;
        else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_JOYDEVICEADDED) OpenPad();
        else if (e.type == SDL_CONTROLLERDEVICEREMOVED || e.type == SDL_JOYDEVICEREMOVED) { ClosePad(); OpenPad(); }
    }
    unsigned d = 0;
    if (gc) {
        in->has_pad = 1;
        static const struct { int sb, pb; } M[] = {
            {SDL_CONTROLLER_BUTTON_A, PB_CROSS}, {SDL_CONTROLLER_BUTTON_B, PB_CIRCLE}, {SDL_CONTROLLER_BUTTON_X, PB_SQUARE}, {SDL_CONTROLLER_BUTTON_Y, PB_TRIANGLE},
            {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PB_L1}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PB_R1}, {SDL_CONTROLLER_BUTTON_LEFTSTICK, PB_L3},
            {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PB_R3}, {SDL_CONTROLLER_BUTTON_START, PB_OPTIONS}, {SDL_CONTROLLER_BUTTON_DPAD_UP, PB_UP},
            {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PB_DOWN}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PB_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PB_RIGHT},
#if SDL_VERSION_ATLEAST(2, 0, 14)
            {SDL_CONTROLLER_BUTTON_TOUCHPAD, PB_TOUCHPAD},
#endif
        };
        for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) if (SDL_GameControllerGetButton(gc, (SDL_GameControllerButton)M[i].sb)) d |= 1u << M[i].pb;
        in->lx = ax(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX)); in->ly = -ax(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY));
        in->rx = ax(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_RIGHTX)); in->ry = -ax(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_RIGHTY));
        in->l2 = (float)SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) / 32767.0f; in->r2 = (float)SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) / 32767.0f;
    } else if (joy) {
        in->has_pad = 1;
        static const struct { int jb, pb; } M[] = {{JOY_CROSS, PB_CROSS}, {JOY_CIRCLE, PB_CIRCLE}, {JOY_SQUARE, PB_SQUARE}, {JOY_TRIANGLE, PB_TRIANGLE}, {JOY_L1, PB_L1},
            {JOY_R1, PB_R1}, {JOY_L3, PB_L3}, {JOY_R3, PB_R3}, {JOY_OPTIONS, PB_OPTIONS}, {JOY_UP, PB_UP}, {JOY_DOWN, PB_DOWN}, {JOY_LEFT, PB_LEFT}, {JOY_RIGHT, PB_RIGHT}, {JOY_TOUCHPAD, PB_TOUCHPAD}};
        int nb = SDL_JoystickNumButtons(joy), na = SDL_JoystickNumAxes(joy);
        for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) if (M[i].jb < nb && SDL_JoystickGetButton(joy, M[i].jb)) d |= 1u << M[i].pb;
        if (SDL_JoystickNumHats(joy) > 0) { Uint8 h = SDL_JoystickGetHat(joy, 0); if (h & SDL_HAT_UP) d |= 1u << PB_UP; if (h & SDL_HAT_DOWN) d |= 1u << PB_DOWN; if (h & SDL_HAT_LEFT) d |= 1u << PB_LEFT; if (h & SDL_HAT_RIGHT) d |= 1u << PB_RIGHT; }
        if (JOY_AX_LX < na) in->lx = ax(SDL_JoystickGetAxis(joy, JOY_AX_LX));
        if (JOY_AX_LY < na) in->ly = -ax(SDL_JoystickGetAxis(joy, JOY_AX_LY));
        if (JOY_AX_RX < na) in->rx = ax(SDL_JoystickGetAxis(joy, JOY_AX_RX));
        if (JOY_AX_RY < na) in->ry = -ax(SDL_JoystickGetAxis(joy, JOY_AX_RY));
        if (JOY_AX_L2 < na) in->l2 = ((float)SDL_JoystickGetAxis(joy, JOY_AX_L2) + 32768.0f) / 65535.0f;
        if (JOY_AX_R2 < na) in->r2 = ((float)SDL_JoystickGetAxis(joy, JOY_AX_R2) + 32768.0f) / 65535.0f;
    }
    if (in->l2 > 0.5f) d |= 1u << PB_L2;
    if (in->r2 > 0.5f) d |= 1u << PB_R2;
#if DL_KEYS
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    static const struct { int sc, pb; } K[] = {
        {SDL_SCANCODE_UP, PB_UP}, {SDL_SCANCODE_DOWN, PB_DOWN}, {SDL_SCANCODE_LEFT, PB_LEFT}, {SDL_SCANCODE_RIGHT, PB_RIGHT},
        {SDL_SCANCODE_RETURN, PB_CROSS}, {SDL_SCANCODE_SPACE, PB_CROSS}, {SDL_SCANCODE_BACKSPACE, PB_SQUARE}, {SDL_SCANCODE_DELETE, PB_SQUARE},
        {SDL_SCANCODE_TAB, PB_TRIANGLE}, {SDL_SCANCODE_M, PB_TRIANGLE}, {SDL_SCANCODE_B, PB_CIRCLE}, {SDL_SCANCODE_N, PB_CIRCLE},
        {SDL_SCANCODE_Q, PB_L1}, {SDL_SCANCODE_E, PB_R1}, {SDL_SCANCODE_S, PB_L2}, {SDL_SCANCODE_PAGEDOWN, PB_L2}, {SDL_SCANCODE_W, PB_R2}, {SDL_SCANCODE_PAGEUP, PB_R2},
        {SDL_SCANCODE_Z, PB_L3}, {SDL_SCANCODE_X, PB_R3}, {SDL_SCANCODE_ESCAPE, PB_OPTIONS}, {SDL_SCANCODE_F1, PB_OPTIONS}, {SDL_SCANCODE_P, PB_TOUCHPAD}};
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) if (k[K[i].sc]) d |= 1u << K[i].pb;
    if (k[SDL_SCANCODE_D]) in->rx += 1; if (k[SDL_SCANCODE_A]) in->rx -= 1; if (k[SDL_SCANCODE_R]) in->ry += 1; if (k[SDL_SCANCODE_F]) in->ry -= 1;
    if (k[SDL_SCANCODE_I]) in->ly += 1; if (k[SDL_SCANCODE_K]) in->ly -= 1; if (k[SDL_SCANCODE_L]) in->lx += 1; if (k[SDL_SCANCODE_J]) in->lx -= 1;
    int mx = 0, my = 0, dx = 0, dy = 0, ww = DL_RW, wh = DL_RH;
    Uint32 mb = SDL_GetMouseState(&mx, &my); SDL_GetRelativeMouseState(&dx, &dy); SDL_GetWindowSize(win, &ww, &wh);
    if (ww < 1) ww = 1;
    if (wh < 1) wh = 1;
    in->has_mouse = 1; in->mx = (float)mx * DL_RW / (float)ww; in->my = (float)my * DL_RH / (float)wh;
    in->mdx = (float)dx * DL_RW / (float)ww; in->mdy = (float)dy * DL_RH / (float)wh; in->wheel = wheelAcc; wheelAcc = 0;
    in->lmb = (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0; in->rmb = (mb & (SDL_BUTTON(SDL_BUTTON_RIGHT) | SDL_BUTTON(SDL_BUTTON_MIDDLE))) != 0;
#endif
    in->quit = quitFlag;
    in->down = d; in->pressed = d & ~prevDown; prevDown = d;
}
void pal_present(void) {
    SDL_UpdateTexture(tex, NULL, soft_pixels(), DL_RW * 4);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

int main(int argc, char **argv) { (void)argc; (void)argv; return game_run(); }
