/* DEPREM LAB - oyun mantigi ve arayuz. Yalnizca pal.h arayuzunu kullanir (platformdan bagimsiz).
 *
 * KUMANDA (DualShock 4)            INSAA                         SIMULASYON
 *   D-pad ........................ imlec (kameraya gore)         buyukluk +-0.1 (yukari/asagi), +-0.5 (sol/sag)
 *   L2 / R2 ...................... kat asagi / yukari
 *   L1 / R1 ...................... arac onceki / sonraki          -
 *   Carpi (X) .................... yerlestir (basili tut: boya)  DEPREMI BASLAT
 *   Kare ......................... sil                            Sismik Ajan (YZ) ac/kapat
 *   Ucgen / Daire ................ malzeme ileri / geri           Ucgen: yavas cekim, Daire: sifirla
 *   Sol cubuk / Sag cubuk ........ kamera kaydir / dondur
 *   L3 / R3 (basili) ............. yakinlas / uzaklas
 *   Touchpad ..................... insaat <-> simulasyon
 *   Options ...................... menu
 *   (Share ve PS tuslari sistem tarafindan ayrilmistir, kullanilmaz.)
 * INSAN araci: Carpi +adim, Kare -adim, Ucgen = bu katin tum bagli odalarina uygula, Daire = adim (1/5/10/25). */
#include "pal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

typedef enum { M_BUILD, M_SIM, M_TEST, M_PADTEST } Mode;
enum { A_MODE = 1, A_TEMPL, A_CITY, A_SITE, A_AI, A_AFTER, A_QUALITY, A_VIS, A_PPL, A_TEST, A_SAVE, A_LOAD, A_PADTEST, A_QUIT, A_BACK, A_CLEAR, A_TPL = 100, A_CITYN = 200 };
typedef struct { char text[112]; int id; } MItem;

static Mode mode = M_BUILD;
static int quit, menuOpen, menuPage, menuSel, nitems;
static MItem items[24];
static float camYaw = 0.8f, camPitch = 0.55f, camDist = 80.0f, tgx = 45, tgy = 5, tgz = 45;
static int cx = 15, cy = 0, cz = 15, tool = 7, curMat = 2, pplStep = 5, visIdx = 1, quality = 0;
static float visScale = 3.0f, quakeM = 6.5f, acc = 0, rt = 1, toastT = 0, rep[PB_COUNT], S = 1.0f;
static int slow, showHelp = 1, needRebuild, csvSaved, seedCtr;
static double lastBuild;
static char toast[112], status[160];
static V3 eyeP;
static uint8_t blob[262144];
static PalInput lastIn;
typedef char blob_size_check[(sizeof(Design) + 64 <= sizeof blob) ? 1 : -1];

#define PR(b) (((in->pressed) >> (b)) & 1u)
#define DN(b) (((in->down) >> (b)) & 1u)
#define SZ(n) ((int)((n) * S + 0.5f))
static const PCol WHITE = {255, 255, 255, 255}, YEL = {255, 230, 90, 255}, GRY = {200, 205, 215, 255}, RED = {255, 90, 80, 255},
                  ORG = {255, 170, 60, 255}, GRN = {110, 230, 120, 255}, CYN = {120, 210, 255, 255};

static uint64_t NewSeed(void) { return sim_mix64((uint64_t)time(NULL) ^ ((uint64_t)(pal_time() * 1e6) << 16) ^ ((uint64_t)(++seedCtr) * 0x9E3779B97F4A7C15ULL)); }
static void Toast(const char *m) { snprintf(toast, sizeof toast, "%s", m); toastT = 3.0f; }
static void T(int x, int y, int size, PCol c, const char *fmt, ...) {
    char b[256]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    pal_text(b, x, y, SZ(size), c);
}
static void Box(int x, int y, int w, int h) { pal_rect(x, y, w, h, RGBA(10, 14, 24, 190)); }
static int RPT(const PalInput *in, int b, float dt) {            /* tus tekrari */
    if (!DN(b)) { rep[b] = 0; return 0; }
    if (PR(b)) { rep[b] = 0.35f; return 1; }
    rep[b] -= dt;
    if (rep[b] <= 0) { rep[b] = 0.07f; return 1; }
    return 0;
}
static void Rebuild(void) { sim_build(NewSeed()); sim_quake_reset(); needRebuild = 0; lastBuild = pal_time(); acc = 0; csvSaved = 0; }
static void GoBuild(void) { mode = M_BUILD; sim_test_cancel(); Rebuild(); }
static void GoSim(void) {
    if (nFrame == 0) { Toast("Önce bir şey inşa et (Menü > Şablonlar / Şehir)"); return; }
    mode = M_SIM; Rebuild();
}

/* ---- kamera: yuklenen yapiya odaklan */
static void FocusCamera(void) {
    if (nUsed <= 0) return;
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f, y1 = 0;
    for (int k = 0; k < nUsed; k++) { Node *n = &N[ulist[k]]; if (n->rest.x < x0) x0 = n->rest.x; if (n->rest.x > x1) x1 = n->rest.x; if (n->rest.z < z0) z0 = n->rest.z; if (n->rest.z > z1) z1 = n->rest.z; if (n->rest.y > y1) y1 = n->rest.y; }
    float ext = fmaxf(fmaxf(x1 - x0, z1 - z0), y1 * 0.9f);
    tgx = (x0 + x1) * 0.5f; tgz = (z0 + z1) * 0.5f; tgy = y1 * 0.35f; camDist = clampf(ext * 1.6f + 22.0f, 35.0f, 240.0f);
}

/* ---- imlec: kamera yonune gore */
static void Snap(float fx, float fz, int *ox, int *oz) {
    if (fabsf(fx) > fabsf(fz)) { *ox = fx > 0 ? 1 : -1; *oz = 0; } else { *ox = 0; *oz = fz > 0 ? 1 : -1; }
}
static void ToolCells(int *cellX, int *cellZ) {
    *cellX = tool == 1 || tool == 3 || tool == 4 || tool >= 6;
    *cellZ = tool == 2 || tool == 3 || tool == 5 || tool >= 6;
}
static void ClampCursor(void) {
    cx = (int)clampf((float)cx, 0, (float)WX); cz = (int)clampf((float)cz, 0, (float)WZ); cy = (int)clampf((float)cy, 0, (float)WY);
}
static void PickCursor(const PalInput *in) {
    V3 org, dir; cam_ray(eyeP, V(tgx, tgy, tgz), 50.0f, pal_width(), pal_height(), in->mx, in->my, &org, &dir);
    if (fabsf(dir.y) < 1e-4f) return;
    float t = ((float)cy * CELL - org.y) / dir.y;
    if (t < 0) return;
    float px = org.x + dir.x * t, pz = org.z + dir.z * t;
    if (!isfinite(px) || !isfinite(pz)) return;
    int cX, cZ; ToolCells(&cX, &cZ);
    cx = (int)clampf(cX ? floorf(px / CELL) : roundf(px / CELL), -2.0f, (float)WX + 2); cz = (int)clampf(cZ ? floorf(pz / CELL) : roundf(pz / CELL), -2.0f, (float)WZ + 2);
    ClampCursor();
}
static int BldAtCursor(void) {                                   /* imlecin yakinindaki bina */
    for (int dy = 0; dy >= -1; dy--) for (int dx = 0; dx >= -1; dx--) for (int dz = 0; dz >= -1; dz--) {
        int x = cx + dx, y = cy + dy, z = cz + dz;
        if (x < 0 || y < 0 || z < 0 || x > WX || y > WY || z > WZ) continue;
        Node *n = &N[NID(x, y, z)];
        if (n->used) return n->bid;
    }
    return -1;
}

/* ---- menu */
static void MenuBuild(void) {
    static const char *QN[4] = {"Otomatik", "Düşük", "Orta", "Yüksek"};
    nitems = 0;
#define ADD(idv, ...) do { if (nitems < 24) { snprintf(items[nitems].text, sizeof items[0].text, __VA_ARGS__); items[nitems].id = (idv); nitems++; } } while (0)
    if (menuPage == 0) {
        ADD(A_MODE, mode == M_BUILD ? "Simülasyona geç" : "İnşaata dön");
        ADD(A_TEMPL, "Hazır bina şablonları  >");
        ADD(A_CITY, "Şehir kur  >");
        ADD(A_SITE, "Zemin: %s", SITE_NAMES[siteClass & 3]);
        ADD(A_AI, "Sismik Ajan (rezonans arayan YZ): %s", aiOn ? "Açık" : "Kapalı");
        ADD(A_AFTER, "Artçı sarsıntılar: %s", aftershocks ? "Açık" : "Kapalı");
        ADD(A_QUALITY, "Fizik kalitesi: %s (alt adım %d)", QN[quality & 3], sim_substeps());
        ADD(A_VIS, "Görsel büyütme: %.0fx", visScale);
        ADD(A_PPL, "Yeni döşeme için varsayılan insan/oda: %d", sim_default_ppl);
        ADD(A_TEST, "Dayanıklılık testi (Mw 4.5 - 8.5)");
        ADD(A_SAVE, "Kaydet");
        ADD(A_LOAD, "Yükle");
        ADD(A_PADTEST, "Kumanda testi");
        ADD(A_QUIT, "Çık");
    } else if (menuPage == 1) {
        for (int t = 1; t <= SIM_TEMPLATES; t++) ADD(A_TPL + t, "%d. %s", t, TEMPLATE_NAMES[t - 1]);
        ADD(A_CLEAR, "Boş arsa (hepsini sil)");
        ADD(A_BACK, "<  Geri");
    } else {
        ADD(A_CITYN + 0, "Küçük şehir (3x3 parsel)");
        ADD(A_CITYN + 1, "Orta şehir (4x4 parsel)");
        ADD(A_CITYN + 2, "Büyük şehir (5x5 parsel)");
        ADD(A_BACK, "<  Geri");
    }
}
static void MenuAct(int id, int dir) {
    if (id >= A_TPL + 1 && id <= A_TPL + SIM_TEMPLATES) { sim_template(id - A_TPL); GoBuild(); FocusCamera(); Toast(TEMPLATE_NAMES[id - A_TPL - 1]); menuOpen = 0; return; }
    if (id >= A_CITYN && id <= A_CITYN + 2) { sim_city(id - A_CITYN, NewSeed()); GoBuild(); FocusCamera(); Toast("Şehir kuruldu. Menü > Zemin ile zemin sınıfını seçebilirsin"); menuOpen = 0; return; }
    switch (id) {
    case A_MODE: if (mode == M_BUILD) GoSim(); else GoBuild(); menuOpen = 0; break;
    case A_TEMPL: menuPage = 1; menuSel = 0; break;
    case A_CITY: menuPage = 2; menuSel = 0; break;
    case A_BACK: menuPage = 0; menuSel = 0; break;
    case A_CLEAR: sim_clear(); GoBuild(); menuOpen = 0; break;
    case A_SITE: siteClass = (siteClass + dir + 4) & 3; break;
    case A_AI: aiOn = !aiOn; break;
    case A_AFTER: aftershocks = !aftershocks; break;
    case A_QUALITY: quality = (quality + dir + 4) & 3; sim_set_quality(quality); break;
    case A_VIS: { static const float V4[4] = {1, 3, 6, 10}; visIdx = (visIdx + dir + 4) & 3; visScale = V4[visIdx]; } break;
    case A_PPL: sim_default_ppl = (int)clampf((float)(sim_default_ppl + dir), 0, 50); break;
    case A_TEST:
        if (nFrame == 0) { Toast("Önce bir bina ya da şehir kur"); break; }
        mode = M_TEST; csvSaved = 0; sim_test_start(NewSeed()); menuOpen = 0; break;
    case A_SAVE: Toast(sim_serialize(blob, sizeof blob) && pal_save_file("deprem-lab.sav", blob, sim_blob_size()) ? "Kaydedildi: deprem-lab.sav" : "Kaydedilemedi (yazma hatası)"); break;
    case A_LOAD: {
        size_t got = 0;
        if (pal_load_file("deprem-lab.sav", blob, sizeof blob, &got) && sim_deserialize(blob, got)) { GoBuild(); FocusCamera(); Toast("Yüklendi"); menuOpen = 0; }
        else Toast("Yüklenemedi (dosya yok ya da bozuk)");
    } break;
    case A_PADTEST: mode = M_PADTEST; menuOpen = 0; break;
    case A_QUIT: quit = 1; break;
    }
}
static void MenuInput(const PalInput *in, float dt) {
    MenuBuild();
    if (RPT(in, PB_UP, dt)) menuSel = (menuSel + nitems - 1) % nitems;
    if (RPT(in, PB_DOWN, dt)) menuSel = (menuSel + 1) % nitems;
    if (menuSel >= nitems) menuSel = 0;
    int id = items[menuSel].id;
    if (PR(PB_CROSS) || PR(PB_RIGHT)) MenuAct(id, 1);
    else if (PR(PB_LEFT)) MenuAct(id, -1);
    if (PR(PB_CIRCLE)) { if (menuPage > 0) { menuPage = 0; menuSel = 0; } else menuOpen = 0; }
    else if (PR(PB_OPTIONS)) menuOpen = 0;
}

/* ---- insa kipi */
static void BuildInput(const PalInput *in, float dt) {
    int dirty = 0;
    float sy = sinf(camYaw), cyw = cosf(camYaw); int fx, fz, rx, rz;
    Snap(-sy, -cyw, &fx, &fz); Snap(cyw, -sy, &rx, &rz);
    if (RPT(in, PB_UP, dt)) { cx += fx; cz += fz; }
    if (RPT(in, PB_DOWN, dt)) { cx -= fx; cz -= fz; }
    if (RPT(in, PB_RIGHT, dt)) { cx += rx; cz += rz; }
    if (RPT(in, PB_LEFT, dt)) { cx -= rx; cz -= rz; }
    if (RPT(in, PB_R2, dt)) cy++;
    if (RPT(in, PB_L2, dt)) cy--;
    if (PR(PB_R1)) tool = (tool + 1) % TOOL_COUNT;
    if (PR(PB_L1)) tool = (tool + TOOL_COUNT - 1) % TOOL_COUNT;
    if (in->has_mouse && (in->mdx != 0 || in->mdy != 0) && !in->rmb) PickCursor(in);
    ClampCursor();
    if (tool != TOOL_PEOPLE) {
        if (DN(PB_CROSS) || in->lmb) dirty |= sim_apply_tool(tool, cx, cy, cz, curMat);
        if (DN(PB_SQUARE)) dirty |= sim_apply_tool(tool, cx, cy, cz, 0);
        if (PR(PB_TRIANGLE)) curMat = curMat % MAT_COUNT + 1;
        if (PR(PB_CIRCLE)) curMat = (curMat + MAT_COUNT - 2) % MAT_COUNT + 1;
    } else {
        int cur = sim_people_get(cx, cy, cz);
        if (RPT(in, PB_CROSS, dt)) dirty |= sim_people_set(cx, cy, cz, cur + pplStep);
        if (RPT(in, PB_SQUARE, dt)) dirty |= sim_people_set(cx, cy, cz, cur - pplStep);
        if (PR(PB_TRIANGLE)) { int n = sim_people_set_floor(cx, cy, cz, cur); dirty |= n > 0; char m[80]; snprintf(m, sizeof m, "Bu kattaki %d odaya %d kişi uygulandı", n, cur); Toast(m); }
        if (PR(PB_CIRCLE)) { static const int st[4] = {1, 5, 10, 25}; int i = 0; while (i < 3 && st[i] != pplStep) i++; pplStep = st[(i + 1) & 3]; }
    }
    if (dirty) needRebuild = 1;
    if (needRebuild && pal_time() - lastBuild > 0.10) Rebuild();      /* boyarken saniyede en fazla ~10 yeniden kurulum */
    if (PR(PB_TOUCHPAD)) GoSim();
}

/* ---- simulasyon kipi */
static void SimInput(const PalInput *in, float dt) {
    if (RPT(in, PB_UP, dt)) quakeM = fminf(9.0f, quakeM + 0.1f);
    if (RPT(in, PB_DOWN, dt)) quakeM = fmaxf(3.5f, quakeM - 0.1f);
    if (RPT(in, PB_RIGHT, dt)) quakeM = fminf(9.0f, quakeM + 0.5f);
    if (RPT(in, PB_LEFT, dt)) quakeM = fmaxf(3.5f, quakeM - 0.5f);
    if (PR(PB_CROSS)) sim_arm_quake(quakeM, simT + 0.1f);
    if (PR(PB_SQUARE)) { aiOn = !aiOn; Toast(aiOn ? "Sismik Ajan AÇIK: rezonans arıyor" : "Sismik Ajan kapalı"); }
    if (PR(PB_TRIANGLE)) slow = !slow;
    if (PR(PB_CIRCLE)) Rebuild();
    if (PR(PB_TOUCHPAD)) GoBuild();
    acc += dt * (slow ? 0.25f : 1.0f);
    if (acc > 0.25f) acc = 0.25f;
    double t0 = pal_time(); int steps = 0;
    while (acc >= STEP && pal_time() - t0 < 0.012 && !sim_asleep()) { sim_step(STEP); acc -= STEP; steps++; }
    if (sim_asleep()) acc = 0;
    if (acc > 0.12f) acc = 0.12f;                                        /* yetismiyorsa zaman yavaslasin, kare atlama olmasin */
    if (dt > 0) rt += ((float)steps * STEP / dt - rt) * 0.05f;
}

/* ---- cizim */
static V3 DP(int i) {
    Node *n = &N[i]; V3 d = vsub(n->p, n->rest);
    float m = vlen(d), s = 1.0f + (visScale - 1.0f) * fmaxf(0.0f, 1.0f - m / 0.8f);          /* kucuk hareketler buyutulur, enkaz buyutulmez */
    return V(n->rest.x + d.x * s + gdx * visScale, n->rest.y + d.y * s, n->rest.z + d.z * s + gdz * visScale);
}
static PCol Lerp3(PCol a, PCol b, float t) { t = clampf(t, 0, 1); return RGB((int)(a.r + (b.r - a.r) * t), (int)(a.g + (b.g - a.g) * t), (int)(a.b + (b.b - a.b) * t)); }
static void DrawStructure(void) {
    int lod = nb > 14000;
    for (int i = 0; i < nb; i++) {
        Beam *b = &B[i];
        if (b->kind > K_BEAM) continue;
        const Mat *M = &MATS[b->mat];
        V3 a = DP(b->a), c = DP(b->b);
        if (b->broken) {
            V3 m1 = vadd(a, vmul(vsub(c, a), 0.22f)), m2 = vadd(c, vmul(vsub(a, c), 0.22f));
            pal_beam3d(a, m1, M->rad * 0.5f, RGB(150, 30, 30)); pal_beam3d(c, m2, M->rad * 0.5f, RGB(150, 30, 30));
            continue;
        }
        float cap = (b->fs >= 0 ? b->capT : b->capC) * b->sv * (1 - b->dmg);
        float s = fmaxf(fabsf(b->fs) / (cap > 1 ? cap : 1), b->dmg);
        PCol base = RGB(M->r, M->g, M->b), col = s < 0.5f ? base : Lerp3(Lerp3(base, RGB(255, 230, 60), (s - 0.5f) * 4), RGB(230, 40, 40), (s - 0.75f) * 4);
        if (s < 0.5f && b->dmg > 0.05f) col = Lerp3(base, RGB(255, 150, 40), b->dmg * 2);
        if (lod) pal_line3d(a, c, col); else pal_beam3d(a, c, M->rad, col);
    }
    for (int i = 0; i < np; i++) {
        Panel *p = &P[i];
        int ok0 = !B[p->d0].broken, ok1 = !B[p->d1].broken;
        if (!ok0 && !ok1) continue;
        const Mat *M = &MATS[p->mat];
        PCol c = p->kind == 0 ? RGBA(M->r, M->g, M->b, 130) : RGBA(M->r, M->g, M->b, 175);
        if (!(ok0 && ok1)) c = RGBA(220, 90, 60, 160);
        V3 v[4]; for (int k = 0; k < 4; k++) v[k] = DP(p->n[k]);
        pal_tri3d(v[0], v[1], v[2], c); pal_tri3d(v[0], v[2], v[3], c);
    }
    if (nUsed < 2500) for (int k = 0; k < nUsed; k++) pal_cube3d(DP(ulist[k]), 0.35f, RGB(60, 60, 66));
}
static void DrawPeople(void) {
    int maxDots = nb > 15000 ? 1 : (nb > 6000 ? 2 : 4);
    for (int i = 0; i < np; i++) {
        Panel *p = &P[i];
        if (p->kind != 0 || !p->ppl) continue;
        int dots = p->ppl < maxDots ? p->ppl : maxDots;
        PCol col = p->state == 0 ? RGB(245, 215, 170) : (p->state == 1 ? RGB(255, 235, 90) : (p->state == 2 ? RGB(255, 150, 50) : RGB(235, 40, 40)));
        V3 a = DP(p->n[0]), b = DP(p->n[1]), d = DP(p->n[3]);
        for (int k = 0; k < dots; k++) {
            uint32_t h = (uint32_t)(i * 2654435761u + (unsigned)k * 40503u); float u = 0.2f + 0.6f * ((h >> 3) & 255) / 255.0f, w = 0.2f + 0.6f * ((h >> 13) & 255) / 255.0f;
            V3 q = vadd(a, vadd(vmul(vsub(b, a), u), vmul(vsub(d, a), w)));
            pal_cube3d(V(q.x, q.y + 0.55f, q.z), 0.45f, col);
        }
    }
}
static void DrawGhost(void) {
    float x = cx * CELL, y = cy * CELL, z = cz * CELL; PCol c = RGB(255, 235, 60);
    V3 p[4]; int n = 0;
    switch (tool) {
    case 0: pal_line3d(V(x, y, z), V(x, y + CELL, z), c); return;
    case 1: pal_line3d(V(x, y, z), V(x + CELL, y, z), c); return;
    case 2: pal_line3d(V(x, y, z), V(x, y, z + CELL), c); return;
    case 3: case TOOL_PEOPLE: p[0] = V(x, y, z); p[1] = V(x + CELL, y, z); p[2] = V(x + CELL, y, z + CELL); p[3] = V(x, y, z + CELL); n = 4; break;
    case 4: p[0] = V(x, y, z); p[1] = V(x + CELL, y, z); p[2] = V(x + CELL, y + CELL, z); p[3] = V(x, y + CELL, z); n = 4; break;
    case 5: p[0] = V(x, y, z); p[1] = V(x, y, z + CELL); p[2] = V(x, y + CELL, z + CELL); p[3] = V(x, y + CELL, z); n = 4; break;
    default: pal_cubewire3d(V(x + CELL * 0.5f, y + CELL * 0.5f, z + CELL * 0.5f), CELL, c); return;
    }
    for (int i = 0; i < n; i++) pal_line3d(p[i], p[(i + 1) % n], c);
    if (tool == TOOL_PEOPLE) { pal_line3d(p[0], p[2], c); pal_line3d(p[1], p[3], c); }
}
static void DrawWorld(void) {
    eyeP = V(tgx + cosf(camPitch) * sinf(camYaw) * camDist, tgy + sinf(camPitch) * camDist, tgz + cosf(camPitch) * cosf(camYaw) * camDist);
    pal_begin3d(eyeP, V(tgx, tgy, tgz), 50.0f);
    float shx = mode == M_BUILD ? 0 : gdx * visScale, shz = mode == M_BUILD ? 0 : gdz * visScale, W = WX * CELL, Dd = WZ * CELL;
    pal_plane3d(V(W * 0.5f + shx, -0.04f, Dd * 0.5f + shz), 170.0f, RGB(92, 118, 84));
    PCol gl = RGB(70, 94, 64);
    for (int i = 0; i <= WX; i += 1) pal_line3d(V(i * CELL + shx, 0, shz), V(i * CELL + shx, 0, Dd + shz), (i % 5 == 0) ? RGB(100, 130, 90) : gl);
    for (int i = 0; i <= WZ; i += 1) pal_line3d(V(shx, 0, i * CELL + shz), V(W + shx, 0, i * CELL + shz), (i % 5 == 0) ? RGB(100, 130, 90) : gl);
    for (int i = 0; i < 4; i++) { float px = (i & 1) ? W + 12 : -12, pz = (i & 2) ? Dd + 12 : -12; pal_beam3d(V(px, 0, pz), V(px, 14, pz), 0.35f, RGB(255, 150, 30)); }   /* sabit referans direkleri */
    if (mode == M_BUILD) {
        PCol g = RGBA(255, 255, 255, 150);
        for (int i = 0; i <= WX; i++) pal_line3d(V(i * CELL, cy * CELL, 0), V(i * CELL, cy * CELL, Dd), g);
        for (int i = 0; i <= WZ; i++) pal_line3d(V(0, cy * CELL, i * CELL), V(W, cy * CELL, i * CELL), g);
    }
    DrawStructure();
    DrawPeople();
    if (mode == M_BUILD && !menuOpen) { DrawGhost(); pal_cubewire3d(V(cx * CELL, cy * CELL, cz * CELL), 0.9f, RGB(255, 235, 60)); }
    pal_end3d();
}

static void DrawBuildHUD(void) {
    int W = pal_width(), H = pal_height(), x0 = SZ(14);
    Box(SZ(8), SZ(8), SZ(780), SZ(156));
    T(x0, SZ(14), 26, WHITE, "İNŞAAT MODU");
    T(x0, SZ(46), 19, YEL, "Araç: %s [L1/R1]   Malzeme: %s [Üçgen/Daire]   Kat: %d [L2/R2]", TOOL_NAMES[tool], MATS[curMat].name, cy);
    T(x0, SZ(72), 17, GRY, "İmleç: (%d, %d, %d)   Eleman: %d / %d%s   Panel: %d   Bina: %d", cx, cy, cz, nb, MAXB, sim_limit_hit ? "  [LİMİT DOLDU]" : "", np, nBld);
    T(x0, SZ(96), 17, GRY, "Tahmini maliyet: %.1f bin birim   İnsan: %d   Zemin: %s", totalCost / 1000.0f, totalPeople, SITE_NAMES[siteClass & 3]);
    T(x0, SZ(122), 17, tool == TOOL_PEOPLE ? CYN : GRY, tool == TOOL_PEOPLE ? "İNSAN: Çarpı +%d  Kare -%d  Üçgen: tüm kata uygula  Daire: adım  (bu oda: %d)"
                                                                            : "Çarpı: koy (basılı tut: boya)  Kare: sil  Touchpad: simülasyon  Options: menü", pplStep, pplStep, sim_people_get(cx, cy, cz));
    int id = BldAtCursor();
    if (id >= 0) {                                       /* kat basina insan paneli */
        Bld *b = &bld[id]; int rows = 14, w = SZ(300), x = W - w - SZ(8), y = SZ(8), h = SZ(60) + rows * SZ(22);
        Box(x, y, w, h);
        T(x + SZ(8), y + SZ(6), 19, WHITE, "Bina #%d: %d kat", id + 1, b->floors);
        T(x + SZ(8), y + SZ(30), 15, GRY, "%s  -  %d kişi, %d oda", MATS[b->mainMat].name, b->people, b->rooms);
        int maxBot = b->floors - rows + 1; if (maxBot < 1) maxBot = 1;
        int bot = (int)clampf((float)(cy - rows / 2), 1.0f, (float)maxBot), top = bot + rows - 1; if (top > b->floors) top = b->floors;
        for (int lv = top, r = 0; lv >= bot && r < rows; lv--, r++) {
            int yy = y + SZ(52) + r * SZ(22);
            if (lv == cy) pal_rect(x + SZ(4), yy - SZ(2), w - SZ(8), SZ(21), RGBA(255, 230, 90, 70));
            T(x + SZ(10), yy, 17, lv == cy ? YEL : WHITE, "Kat %2d", lv);
            T(x + SZ(110), yy, 17, b->floorPeople[lv] ? CYN : GRY, "%4d kişi", b->floorPeople[lv]);
        }
    }
    if (nFrame == 0) {
        Box(W / 2 - SZ(360), H / 2 - SZ(80), SZ(720), SZ(150));
        pal_text("Boş arsa. İmleci D-pad ile gezdir, Çarpı ile 'Oda + duvar' koy,", W / 2 - SZ(340), H / 2 - SZ(66), SZ(21), WHITE);
        pal_text("R2 ile bir kat yukarı çıkıp üstüne oda ekle. Hazır bina / şehir için Options > menü.", W / 2 - SZ(340), H / 2 - SZ(36), SZ(19), WHITE);
        pal_text("Hazır olunca Touchpad ile simülasyona geç, Çarpı ile depremi başlat.", W / 2 - SZ(340), H / 2 - SZ(4), SZ(19), YEL);
        pal_text("Her kata insan sayısı için araç listesinde 'İnsan'ı seç (L1/R1).", W / 2 - SZ(340), H / 2 + SZ(26), SZ(19), CYN);
    }
}
static void DrawSimHUD(void) {
    int W = pal_width(), H = pal_height(), x0 = SZ(14);
    Box(SZ(8), SZ(8), SZ(820), SZ(236));
    T(x0, SZ(12), 24, WHITE, "SİMÜLASYON   t = %.1f sn%s%s", simT, slow ? "   [yavaş çekim]" : "", sim_asleep() ? "   [yerleşti: uyku]" : "");
    T(x0, SZ(44), 18, YEL, "Deprem: Mw %.1f [D-pad]   beklenen PGA ~ %.2f g   yer ivmesi %.2f g", quakeM, sim_pga(quakeM), sqrtf(gaX * gaX + gaZ * gaZ) / 9.81f);
    T(x0, SZ(68), 17, aiOn ? ORG : GRY, "Sismik Ajan [Kare]: %s  f = %.2f Hz     Zemin: %s", aiOn ? "AÇIK" : "kapalı", aiF, SITE_NAMES[siteClass & 3]);
    T(x0, SZ(92), 17, WHITE, "Kırık eleman: %d / %d (%.1f%%)   akan birleşim: %d / %d", nBF, nFrame, nFrame ? 100.0f * nBF / nFrame : 0, nBJ, nJoint);
    T(x0, SZ(116), 17, WHITE, "Kat kayması: %.2f%% (tepe %.2f%%)   düşen kütle: %.0f%%", curDrift * 100, peakDrift * 100, collapsedFrac * 100);
    T(x0, SZ(140), 18, nBldCollapsed ? RED : (nBldDamaged ? ORG : GRN), "Bina: %d   çöken: %d   ağır/orta hasarlı: %d", nBld, nBldCollapsed, nBldDamaged);
    T(x0, SZ(166), 18, casDead > 0.5f ? RED : GRY, "İnsan: %d   tahmini ölü: %.0f   yaralı: %.0f", totalPeople, casDead, casInj);
    T(x0, SZ(194), 15, GRY, "alt adım: %d   gerçek zaman çarpanı: %.2fx   eleman: %d", sim_substeps(), rt, nb);
    T(x0, SZ(214), 15, GRY, "Çarpı: DEPREM   D-pad: büyüklük   Kare: YZ   Üçgen: yavaş   Daire: sıfırla   Touchpad: inşaat");
    if (nLog) { Box(W - SZ(440), SZ(8), SZ(430), SZ(14) + nLog * SZ(24)); for (int i = 0; i < nLog; i++) T(W - SZ(430), SZ(12) + i * SZ(24), 17, RGB(255, 240, 200), "%s", evLog[i]); }
    /* en agir 8 bina */
    int shown[8], ns = 0;
    for (int k = 0; k < 8 && nBld > 0; k++) {
        int best = -1; for (int i = 0; i < nBld; i++) { int used = 0; for (int j = 0; j < ns; j++) if (shown[j] == i) used = 1; if (used) continue; if (best < 0 || bld[i].cls > bld[best].cls || (bld[i].cls == bld[best].cls && bld[i].people > bld[best].people)) best = i; }
        if (best < 0) break;
        shown[ns++] = best;
    }
    if (ns > 1 || nBld > 1) {
        int w = SZ(330), x = W - w - SZ(8), y = nLog ? SZ(40) + nLog * SZ(24) : SZ(8), h = SZ(34) + ns * SZ(22);
        Box(x, y, w, h);
        T(x + SZ(8), y + SZ(6), 16, GRY, "Binalar (en ağır hasarlı önde)");
        for (int j = 0; j < ns; j++) { Bld *b = &bld[shown[j]]; T(x + SZ(8), y + SZ(30) + j * SZ(22), 16, b->cls >= 4 ? RED : (b->cls >= 2 ? ORG : GRN), "#%-3d %2d kat  %-6s %4d kişi", shown[j] + 1, b->floors, CLSTR[b->cls], b->people); }
    }
    if (mainT0 < 0) {
        Box(W / 2 - SZ(330), H - SZ(170), SZ(660), SZ(70));
        pal_text("Çarpı  =  DEPREMİ BAŞLAT", W / 2 - SZ(220), H - SZ(162), SZ(32), YEL);
        char b[64]; snprintf(b, sizeof b, "Mw %.1f  (D-pad ile değiştir)", quakeM); pal_text(b, W / 2 - SZ(150), H - SZ(124), SZ(19), GRY);
    } else if (simT - mainT0 < mainD) { char b[48]; snprintf(b, sizeof b, "DEPREM!  Mw %.1f", mainM); pal_text(b, W / 2 - SZ(170), SZ(100), SZ(44), RED); }
    Box(W - SZ(340), H - SZ(150), SZ(330), SZ(100));
    T(W - SZ(330), H - SZ(146), 14, GRY, "Sismograf (X yönü, g)");
    int mid = H - SZ(92); pal_line2d(W - SZ(336), mid, W - SZ(14), mid, RGB(130, 130, 130));
    for (int i = 1; i < seisN; i++) {
        int a = (int)clampf(seis[i - 1] * 45 * S, -45 * S, 45 * S), b = (int)clampf(seis[i] * 45 * S, -45 * S, 45 * S);
        pal_line2d(W - SZ(336) + (i - 1) * SZ(320) / 480, mid - a, W - SZ(336) + i * SZ(320) / 480, mid - b, RGB(255, 120, 90));
    }
}
static void DrawTestHUD(void) {
    int W = pal_width(), H = pal_height(), x0 = SZ(14);
    Box(SZ(8), SZ(8), SZ(860), SZ(100));
    T(x0, SZ(12), 24, WHITE, tactive ? "DAYANIKLILIK TESTİ ÇALIŞIYOR  (iptal: Daire)" : "TEST BİTTİ   (fragility.csv yazıldı)   [Daire] inşaata dön");
    T(x0, SZ(46), 18, YEL, "Deneme %d/%d   Mw %.1f   t = %.1f sn   kırık %d/%d   bina %d   insan %d", tdone, NMAG * NTRI, MAGS[tmi < NMAG ? tmi : NMAG - 1], simT, nBF, nFrame, nBld, totalPeople);
    T(x0, SZ(72), 16, GRY, "Zemin: %s   Sismik Ajan: %s   (Kare: YZ ac/kapat sonraki denemeler için)", SITE_NAMES[siteClass & 3], aiOn ? "AÇIK" : "kapalı");
    if (!tactive && nSum) {
        int bx = W / 2 - SZ(430), by = H / 2 - SZ(210), bw = SZ(860);
        Box(bx, by, bw, SZ(90) + NMAG * SZ(28) + SZ(60));
        const int xs[7] = {16, 80, 190, 300, 420, 540, 650};
        const char *hd[7] = {"Mw", "Çökme", "Çöken bina", "Ölü (ort.)", "Yaralı (ort.)", "Kırık %", "Kayma %"};
        for (int c = 0; c < 7; c++) T(bx + SZ(xs[c]), by + SZ(10), 17, YEL, "%s", hd[c]);
        for (int m = 0; m < NMAG; m++) {
            float br = 0, dr = 0, bc = 0, de = 0, in2 = 0; int co = 0;
            for (int t = 0; t < NTRI; t++) { Trial *r = &TR[m][t]; br += r->broken; dr += r->drift; bc += r->bColl; de += (float)r->dead; in2 += (float)r->inj; co += r->cls == 4; }
            float cf = (float)co / NTRI; PCol rc = cf >= 0.5f ? RED : (cf > 0 ? ORG : WHITE); int y = by + SZ(42) + m * SZ(28);
            T(bx + SZ(xs[0]), y, 18, rc, "%.1f", MAGS[m]); T(bx + SZ(xs[1]), y, 18, rc, "%.0f%%", 100 * cf); T(bx + SZ(xs[2]), y, 18, rc, "%.0f%%", 100 * bc / NTRI);
            T(bx + SZ(xs[3]), y, 18, rc, "%.0f", de / NTRI); T(bx + SZ(xs[4]), y, 18, rc, "%.0f", in2 / NTRI); T(bx + SZ(xs[5]), y, 18, rc, "%.1f", 100 * br / NTRI); T(bx + SZ(xs[6]), y, 18, rc, "%.2f", 100 * dr / NTRI);
        }
        if (nSum >= 2) { T(bx + SZ(16), by + SZ(52) + NMAG * SZ(28), 18, WHITE, "%s", sumLines[nSum - 2]); T(bx + SZ(16), by + SZ(80) + NMAG * SZ(28), 20, RGB(255, 220, 120), "%s", sumLines[nSum - 1]); }
    }
}
static void DrawPadTest(const PalInput *in) {
    static const char *nm[PB_COUNT] = {"Çarpı", "Daire", "Kare", "Üçgen", "L1", "R1", "L2", "R2", "L3", "R3", "Options", "Touchpad", "Yukarı", "Aşağı", "Sol", "Sağ"};
    int W = pal_width(); Box(SZ(8), SZ(8), W - SZ(16), SZ(420));
    T(SZ(20), SZ(16), 26, WHITE, "KUMANDA TESTİ   [Daire + Options] ile çık");
    T(SZ(20), SZ(52), 18, YEL, "Arka uç: %s   Kumanda: %s", pal_name(), in->has_pad ? "bulundu" : "YOK");
    T(SZ(20), SZ(80), 16, GRY, "%s", pal_pad_debug());
    for (int b = 0; b < PB_COUNT; b++) T(SZ(20) + (b % 4) * SZ(190), SZ(120) + (b / 4) * SZ(30), 19, DN(b) ? GRN : RGB(120, 125, 135), "%s%s", DN(b) ? "> " : "  ", nm[b]);
    T(SZ(20), SZ(260), 18, WHITE, "Sol çubuk: %+.2f %+.2f    Sağ çubuk: %+.2f %+.2f", in->lx, in->ly, in->rx, in->ry);
    T(SZ(20), SZ(288), 18, WHITE, "L2: %.2f   R2: %.2f   Fare: %s", in->l2, in->r2, in->has_mouse ? "var" : "yok");
    T(SZ(20), SZ(330), 16, GRY, "Tuşlar tanınmıyorsa: pal_sdl.c içindeki JOY_* tablosunu bu ekrandaki ham numaralara göre düzelt.");
}
static void DrawMenu(void) {
    MenuBuild();
    int W = pal_width(), H = pal_height(), w = SZ(620), h = SZ(70) + nitems * SZ(30), x = (W - w) / 2, y = (H - h) / 2;
    Box(x, y, w, h);
    T(x + SZ(16), y + SZ(10), 24, WHITE, menuPage == 0 ? "MENÜ" : (menuPage == 1 ? "HAZIR BİNALAR" : "ŞEHİR KUR"));
    for (int i = 0; i < nitems; i++) {
        int yy = y + SZ(48) + i * SZ(30);
        if (i == menuSel) pal_rect(x + SZ(8), yy - SZ(3), w - SZ(16), SZ(28), RGBA(255, 230, 90, 80));
        T(x + SZ(18), yy, 19, i == menuSel ? YEL : WHITE, "%s", items[i].text);
    }
    T(x + SZ(16), y + h - SZ(22), 14, GRY, "D-pad: seç / değiştir   Çarpı: onayla   Daire: geri   Options: kapat");
}

/* ---- ana arayuz */
void game_init(void) {
    S = (float)pal_height() / 800.0f; if (S < 0.6f) S = 0.6f;
    sim_clear(); mode = M_BUILD; Rebuild();
    if (pal_width() < 1100) { camDist = 95; }
}
int game_wants_quit(void) { return quit; }
const char *game_status(void) {
    snprintf(status, sizeof status, "mode=%d menu=%d page=%d tool=%d mat=%d cursor=%d,%d,%d eleman=%d panel=%d bina=%d insan=%d simT=%.1f", (int)mode, menuOpen, menuPage, tool, curMat, cx, cy, cz, nb, np, nBld, totalPeople, simT);
    return status;
}
void game_update(const PalInput *in, float dt) {
    lastIn = *in;
    S = (float)pal_height() / 800.0f; if (S < 0.6f) S = 0.6f;
    if (toastT > 0) toastT -= dt;
    /* kamera (menu acikken de calisir) */
    if (fabsf(in->rx) > 0.05f) camYaw -= in->rx * 2.0f * dt;
    if (fabsf(in->ry) > 0.05f) camPitch = clampf(camPitch - in->ry * 1.3f * dt, 0.05f, 1.5f);
    if (in->rmb && in->has_mouse) { camYaw -= in->mdx * 0.005f; camPitch = clampf(camPitch + in->mdy * 0.005f, 0.05f, 1.5f); }
    float zoom = (DN(PB_L3) ? -1.0f : 0.0f) + (DN(PB_R3) ? 1.0f : 0.0f) + (in->has_mouse ? -in->wheel * 2.5f : 0.0f);
    camDist = clampf(camDist * (1.0f + zoom * 1.2f * (in->has_mouse && in->wheel != 0 ? 0.1f : dt)), 12.0f, 260.0f);
    float spd = camDist * 0.6f * dt, sy = sinf(camYaw), cyw = cosf(camYaw);
    if (fabsf(in->lx) > 0.05f || fabsf(in->ly) > 0.05f) {
        tgx += (cyw * in->lx - sy * in->ly) * spd; tgz += (-sy * in->lx - cyw * in->ly) * spd;
        tgx = clampf(tgx, -30, WX * CELL + 30); tgz = clampf(tgz, -30, WZ * CELL + 30);
    }
    if (menuOpen) { MenuInput(in, dt); return; }
    if (PR(PB_OPTIONS) && mode != M_PADTEST) { menuOpen = 1; menuPage = 0; menuSel = 0; return; }
    switch (mode) {
    case M_BUILD: BuildInput(in, dt); break;
    case M_SIM: SimInput(in, dt); break;
    case M_TEST:
        if (PR(PB_SQUARE)) aiOn = !aiOn;
        sim_test_run(0.010, pal_time);
        if (!tactive && !csvSaved) { static char csv[16384]; size_t n = sim_test_csv(csv, sizeof csv); csvSaved = 1; Toast(pal_save_file("fragility.csv", csv, n) ? "Sonuçlar fragility.csv dosyasına yazıldı" : "fragility.csv yazılamadı"); }
        if (PR(PB_CIRCLE)) GoBuild();
        break;
    case M_PADTEST: if (DN(PB_CIRCLE) && DN(PB_OPTIONS)) GoBuild(); break;
    }
}
void game_render(void) {
    int W = pal_width(), H = pal_height();
    pal_sky(RGB(90, 140, 205), RGB(200, 222, 240));
    DrawWorld();
    switch (mode) {
    case M_BUILD: DrawBuildHUD(); break;
    case M_SIM: DrawSimHUD(); break;
    case M_TEST: DrawTestHUD(); break;
    case M_PADTEST: DrawPadTest(&lastIn); break;
    }
    if (menuOpen) DrawMenu();
    if (toastT > 0) { Box(W / 2 - SZ(380), H - SZ(120), SZ(760), SZ(44)); int tw = pal_text_width(toast, SZ(21)); pal_text(toast, W / 2 - tw / 2, H - SZ(112), SZ(21), RGB(255, 230, 120)); }
    if (showHelp && mode == M_BUILD && !menuOpen) {
        Box(SZ(8), H - SZ(58), W - SZ(16), SZ(50));
        T(SZ(16), H - SZ(54), 15, WHITE, "D-pad: imleç   L2/R2: kat   L1/R1: araç   Çarpı: koy   Kare: sil   Üçgen/Daire: malzeme   Sol/Sağ çubuk: kamera   L3/R3: yakınlık   Options: menü   Touchpad: simülasyon");
        T(SZ(16), H - SZ(30), 15, GRY, "PC: fare = imleç, sol tık = koy, sağ tık sürükle = kamera, tekerlek = yakınlık   (klavye eşlemesi: README)");
    }
}
int game_run(void) {
    if (!pal_init()) return 1;
    game_init();
    double last = pal_time(); PalInput in;
    while (!game_wants_quit()) {
        pal_poll(&in);
        if (in.quit) break;
        double t = pal_time(); float dt = (float)(t - last); last = t;
        if (dt > 0.1f) dt = 0.1f;
        game_update(&in, dt);
        game_render();
        pal_present();
    }
    pal_shutdown();
    return 0;
}
