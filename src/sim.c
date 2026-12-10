/* DEPREM LAB - simulasyon cekirdegi uygulamasi. Bkz. sim.h */
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* ================================================================ rastgele sayi */
static uint64_t rng_s = 88172645463325252ULL;
uint64_t sim_mix64(uint64_t z) {      /* splitmix64: isaretsiz sarma C'de tanimli (mod 2^64), bilincli */
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
uint32_t sim_rnd32(void) {
    if (rng_s == 0) rng_s = 0x9E3779B97F4A7C15ULL;               /* xorshift sifirda kilitlenir */
    rng_s ^= rng_s << 13; rng_s ^= rng_s >> 7; rng_s ^= rng_s << 17;
    return (uint32_t)(rng_s >> 32);
}
float sim_frand(void) { return (sim_rnd32() >> 8) * (1.0f / 16777216.0f); }
#define rnd32 sim_rnd32
#define frand sim_frand
static float frange(float a, float b) { return a + (b - a) * frand(); }
static float fgauss(void) { float u = frand() + 1e-7f, v = frand(); return sqrtf(-2.0f * logf(u)) * cosf(6.2831853f * v); }
static int irange(int a, int b) { return a + (int)(rnd32() % (uint32_t)(b - a + 1)); }   /* [a,b] */

/* ================================================================ malzemeler */
const Mat MATS[MAT_COUNT + 1] = {
    {"-", 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0},
    {"Ahşap",                      600, 11e9f, 0.03f, 18e6f, 22e6f, 0.008f, 0.012f, 40, 180, 5e5f, 9e3f, 196, 150, 90, 0.14f},
    {"Betonarme C25",             2400, 30e9f, 0.16f, 8e6f, 25e6f, 0.10f, 0.08f, 480, 550, 3.5e6f, 4.6e4f, 170, 170, 175, 0.22f},
    {"Çelik S275",                7850, 200e9f, 0.008f, 275e6f, 275e6f, 0.004f, 0.004f, 60, 300, 2.5e6f, 6.0e4f, 70, 110, 200, 0.09f},
    {"Tuğla (donatısız)",         1800, 5e9f, 0.09f, 0.3e6f, 5e6f, 0.06f, 0.04f, 360, 300, 2e6f, 7e3f, 190, 90, 70, 0.20f},
    {"Çapraz lamine ahşap (CLT)",  480, 11.5e9f, 0.05f, 20e6f, 24e6f, 0.012f, 0.02f, 50, 200, 1.2e6f, 2.2e4f, 222, 184, 125, 0.16f},
    {"Yüksek dayanımlı beton C50", 2450, 37e9f, 0.14f, 11e6f, 45e6f, 0.09f, 0.07f, 490, 560, 5e6f, 7.5e4f, 120, 125, 135, 0.21f},
    {"Çelik S355",                7850, 200e9f, 0.009f, 355e6f, 355e6f, 0.005f, 0.005f, 60, 300, 3e6f, 8.5e4f, 60, 90, 170, 0.10f},
    {"Taş (kâgir)",              2500, 9e9f, 0.12f, 0.8e6f, 10e6f, 0.08f, 0.06f, 600, 280, 2e6f, 8e3f, 160, 150, 135, 0.22f},   /* tonoz/ahşap döşeme yükü */
    {"Bambu",                      700, 15e9f, 0.012f, 40e6f, 30e6f, 0.008f, 0.008f, 25, 90, 4e5f, 6e3f, 150, 170, 80, 0.10f},
    {"Hafif çelik (LSF)",         7850, 200e9f, 0.0012f, 300e6f, 300e6f, 0.0015f, 0.002f, 45, 200, 7e5f, 1.5e4f, 170, 185, 200, 0.07f},
};
static const float PRICE[MAT_COUNT + 1] = {0, 0.8f, 0.12f, 1.3f, 0.10f, 1.4f, 0.16f, 1.5f, 0.12f, 0.35f, 1.6f};   /* goreli birim/kg */
const char *TOOL_NAMES[TOOL_COUNT] = {"Kolon", "Kiriş X", "Kiriş Z", "Döşeme", "Duvar X", "Duvar Z", "Oda (iskelet)", "Oda + duvar", "İnsan"};
const char *TEMPLATE_NAMES[SIM_TEMPLATES] = {"Beton çerçeve, 4 kat", "Beton + perde duvar, 4 kat", "Yumuşak kat (açık zemin kat), 4 kat",
    "Ahşap ev, 2 kat", "Çelik çaprazlı, 4 kat", "CLT ahşap, 8 kat", "Gökdelen: S355 + C50 çekirdek, 20 kat", "Taş/kâgir bina, 2 kat"};
const char *CLS[5] = {"Yok", "Hafif", "Orta", "Agir", "COKTU"};
const char *CLSTR[5] = {"Yok", "Hafif", "Orta", "Ağır", "ÇÖKTÜ"};
const char *SITE_NAMES[4] = {"Kaya (ZA)", "Sıkı zemin (ZB)", "Orta zemin (ZC)", "Yumuşak zemin (ZD)"};
static const float SITE_AMP[4] = {0.8f, 1.0f, 1.3f, 1.7f}, SITE_FLO[4] = {3.0f, 1.2f, 0.9f, 0.6f}, SITE_FHI[4] = {6.0f, 4.0f, 2.2f, 1.4f};

/* ================================================================ tasarim */
Design D;
int sim_default_ppl = 4;
void sim_clear(void) { memset(&D, 0, sizeof D); }

static void MakeStory(int k, int x0, int z0, int nx, int nz, int m, int wallMode, int wm, int ppl) {
    if (nx < 1 || nz < 1 || x0 < 0 || z0 < 0 || x0 + nx > WX || z0 + nz > WZ || k < 0 || k + 1 > WY || m < 1 || m > MAT_COUNT || wm < 0 || wm > MAT_COUNT) return;
    for (int x = x0; x <= x0 + nx; x++) for (int z = z0; z <= z0 + nz; z++) D.col[x][k][z] = (uint8_t)m;
    for (int x = x0; x < x0 + nx; x++) for (int z = z0; z <= z0 + nz; z++) D.bx[x][k + 1][z] = (uint8_t)m;
    for (int x = x0; x <= x0 + nx; x++) for (int z = z0; z < z0 + nz; z++) D.bz[x][k + 1][z] = (uint8_t)m;
    for (int x = x0; x < x0 + nx; x++) for (int z = z0; z < z0 + nz; z++) { D.slab[x][k + 1][z] = (uint8_t)m; D.ppl[x][k + 1][z] = (uint8_t)ppl; }
    if (wm < 1) return;
    if (wallMode == 1) {               /* kose perde duvarlar */
        for (int s = 0; s < 2; s++) {
            int zz = s ? z0 + nz : z0, xx = s ? x0 + nx : x0;
            D.wx[x0][k][zz] = (uint8_t)wm; D.wx[x0 + nx - 1][k][zz] = (uint8_t)wm;
            D.wz[xx][k][z0] = (uint8_t)wm; D.wz[xx][k][z0 + nz - 1] = (uint8_t)wm;
        }
    } else if (wallMode == 3) {        /* butun cevre */
        for (int x = x0; x < x0 + nx; x++) { D.wx[x][k][z0] = (uint8_t)wm; D.wx[x][k][z0 + nz] = (uint8_t)wm; }
        for (int z = z0; z < z0 + nz; z++) { D.wz[x0][k][z] = (uint8_t)wm; D.wz[x0 + nx][k][z] = (uint8_t)wm; }
    }
}
void sim_template(int t) {
    sim_clear();
    switch (t) {
    case 1: for (int k = 0; k < 4; k++) MakeStory(k, 13, 13, 3, 3, 2, 0, 0, 4); break;
    case 2: for (int k = 0; k < 4; k++) MakeStory(k, 13, 13, 3, 3, 2, 1, 2, 4); break;
    case 3: for (int k = 0; k < 4; k++) MakeStory(k, 13, 13, 3, 3, 2, k == 0 ? 0 : 1, 2, 4); break;
    case 4: for (int k = 0; k < 2; k++) MakeStory(k, 14, 14, 2, 2, 1, 3, 1, 2); break;
    case 5: for (int k = 0; k < 4; k++) MakeStory(k, 13, 13, 3, 3, 3, 1, 3, 5); break;
    case 6: for (int k = 0; k < 8; k++) MakeStory(k, 13, 13, 3, 3, 5, 1, 5, 4); break;
    case 7: for (int k = 0; k < 20; k++) MakeStory(k, 12, 12, 4, 4, 7, 1, 6, 6); break;
    case 8: for (int k = 0; k < 2; k++) MakeStory(k, 13, 13, 3, 3, 8, 3, 8, 3); break;
    }
}
uint8_t *sim_elem_ptr(int tool, int x, int y, int z) {
    if (x < 0 || y < 0 || z < 0) return NULL;
    switch (tool) {
    case 0: if (x <= WX && y < WY && z <= WZ) return &D.col[x][y][z]; break;
    case 1: if (x < WX && y <= WY && z <= WZ) return &D.bx[x][y][z]; break;
    case 2: if (x <= WX && y <= WY && z < WZ) return &D.bz[x][y][z]; break;
    case 3: if (x < WX && y >= 1 && y <= WY && z < WZ) return &D.slab[x][y][z]; break;
    case 4: if (x < WX && y < WY && z <= WZ) return &D.wx[x][y][z]; break;
    case 5: if (x <= WX && y < WY && z < WZ) return &D.wz[x][y][z]; break;
    }
    return NULL;
}
static int SetCell(uint8_t *e, int v) { if (!e || *e == v) return 0; *e = (uint8_t)v; return 1; }
static int SetSlab(int x, int y, int z, int v) {
    uint8_t *e = sim_elem_ptr(3, x, y, z);
    if (!e || *e == v) return 0;
    if (v && !*e && !D.ppl[x][y][z]) D.ppl[x][y][z] = (uint8_t)clampf((float)sim_default_ppl, 0, 255);
    if (!v) D.ppl[x][y][z] = 0;
    *e = (uint8_t)v; return 1;
}
int sim_apply_tool(int tool, int x, int y, int z, int v) {
    if (v < 0 || v > MAT_COUNT) return 0;
    if (tool == 3) return SetSlab(x, y, z, v);
    if (tool >= 0 && tool < 6) return SetCell(sim_elem_ptr(tool, x, y, z), v);
    if (tool != 6 && tool != 7) return 0;
    if (x < 0 || x >= WX || z < 0 || z >= WZ || y < 0 || y >= WY) return 0;
    int ch = 0;
    if (v) {
        for (int dx = 0; dx < 2; dx++) for (int dz = 0; dz < 2; dz++) ch |= SetCell(sim_elem_ptr(0, x + dx, y, z + dz), v);
        ch |= SetCell(sim_elem_ptr(1, x, y + 1, z), v); ch |= SetCell(sim_elem_ptr(1, x, y + 1, z + 1), v);
        ch |= SetCell(sim_elem_ptr(2, x, y + 1, z), v); ch |= SetCell(sim_elem_ptr(2, x + 1, y + 1, z), v);
        ch |= SetSlab(x, y + 1, z, v);
    } else ch |= SetSlab(x, y + 1, z, 0);
    if (tool == 7 || !v) {
        ch |= SetCell(sim_elem_ptr(4, x, y, z), v); ch |= SetCell(sim_elem_ptr(4, x, y, z + 1), v);
        ch |= SetCell(sim_elem_ptr(5, x, y, z), v); ch |= SetCell(sim_elem_ptr(5, x + 1, y, z), v);
    }
    return ch;
}
void sim_copy_story(int k) {
    if (k < 0 || k + 1 >= WY) return;
    for (int x = 0; x <= WX; x++) for (int z = 0; z <= WZ; z++) {
        D.col[x][k + 1][z] = D.col[x][k][z];
        if (x < WX) D.wx[x][k + 1][z] = D.wx[x][k][z];
        if (z < WZ) D.wz[x][k + 1][z] = D.wz[x][k][z];
        if (x < WX) D.bx[x][k + 2][z] = D.bx[x][k + 1][z];
        if (z < WZ) D.bz[x][k + 2][z] = D.bz[x][k + 1][z];
        if (x < WX && z < WZ) { D.slab[x][k + 2][z] = D.slab[x][k + 1][z]; D.ppl[x][k + 2][z] = D.ppl[x][k + 1][z]; }
    }
}
int sim_people_get(int x, int y, int z) { return (x < 0 || y < 1 || z < 0 || x >= WX || y > WY || z >= WZ) ? 0 : D.ppl[x][y][z]; }
int sim_people_set(int x, int y, int z, int n) {
    if (x < 0 || y < 1 || z < 0 || x >= WX || y > WY || z >= WZ || !D.slab[x][y][z]) return 0;
    n = (int)clampf((float)n, 0, 255);
    if (D.ppl[x][y][z] == n) return 0;
    D.ppl[x][y][z] = (uint8_t)n; return 1;
}
int sim_people_set_floor(int x, int y, int z, int n) {
    if (x < 0 || y < 1 || z < 0 || x >= WX || y > WY || z >= WZ || !D.slab[x][y][z]) return 0;
    static uint8_t seen[WX][WZ]; static int stk[WX * WZ];
    memset(seen, 0, sizeof seen);
    int sp = 0, visited = 0; stk[sp++] = x * WZ + z; seen[x][z] = 1;
    while (sp > 0) {
        int c = stk[--sp], cx = c / WZ, cz = c % WZ;
        sim_people_set(cx, y, cz, n); visited++;
        static const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
        for (int i = 0; i < 4; i++) {
            int nx = cx + dx[i], nz = cz + dz[i];
            if (nx < 0 || nz < 0 || nx >= WX || nz >= WZ || seen[nx][nz] || !D.slab[nx][y][nz]) continue;
            seen[nx][nz] = 1; stk[sp++] = nx * WZ + nz;
        }
    }
    return visited;
}

/* ---- sehir uretici: sokaklarla ayrilmis parseller, rastgele bina tipi/yukseklik/malzeme/insan */
void sim_city(int size, uint64_t seed) {
    sim_clear();
    rng_s = sim_mix64(seed) | 1;
    int lots = size <= 0 ? 3 : (size == 1 ? 4 : 5), pitch = 6;
    int span = lots * pitch - 1, off = (WX - span) / 2;
    for (int lz = 0; lz < lots; lz++) for (int lx = 0; lx < lots; lx++) {
        if (frand() < 0.12f) continue;                                   /* park / bos arsa */
        int nx = irange(2, 4), nz = irange(2, 4);
        int ox = off + lx * pitch + irange(0, 5 - nx), oz = off + lz * pitch + irange(0, 5 - nz);
        float dxn = (lx - (lots - 1) * 0.5f) / (lots * 0.5f), dzn = (lz - (lots - 1) * 0.5f) / (lots * 0.5f);
        float center = 1.0f - fminf(1.0f, sqrtf(dxn * dxn + dzn * dzn));
        int floors = frand() < 0.30f * center ? irange(8, 20) : irange(2, 7);
        float tr = frand();                                        /* karma eski sehir: tip agirliklari */
        int type = tr < 0.15f ? 0 : tr < 0.45f ? 1 : tr < 0.60f ? 2 : tr < 0.75f ? 3 : tr < 0.85f ? 4 : 5;
        int m = 2, wm = 2, wmode = 0, ppl = irange(2, 7);
        if (type == 1) wmode = 1;
        else if (type == 2) { m = frand() < 0.5f ? 3 : 7; wm = m; wmode = 1; }
        else if (type == 3) { m = frand() < 0.5f ? 1 : 5; wm = m; wmode = 3; if (floors > (m == 5 ? 8 : 4)) floors = m == 5 ? 8 : 4; }
        else if (type == 4) { m = frand() < 0.5f ? 4 : 8; wm = m; wmode = 3; if (floors > 3) floors = 3; }
        else if (type == 5) wmode = 1;
        if (floors > 8 && (m == 1 || m == 4 || m == 8 || m == 9)) { m = 2; wm = 2; }   /* yuksek bina ahsap/tugla olamaz */
        if (floors > 8 && (type == 0 || type == 5)) wmode = 1;                          /* yuksekte cekirdek sart */
        for (int k = 0; k < floors; k++) MakeStory(k, ox, oz, nx, nz, m, (type == 5 && k == 0) ? 0 : wmode, wm, ppl);
    }
}

/* ---- kayit */
typedef struct { char magic[4]; uint32_t ver; uint16_t wx, wy, wz, pad; } Hdr;
size_t sim_blob_size(void) { return sizeof(Hdr) + sizeof(Design); }
static int ValidateDesign(const Design *d) {      /* eleman hucreleri 0..MAT_COUNT olmali (ppl serbest) */
    const uint8_t *arrs[6] = {&d->col[0][0][0], &d->bx[0][0][0], &d->bz[0][0][0], &d->slab[0][0][0], &d->wx[0][0][0], &d->wz[0][0][0]};
    const size_t lens[6] = {sizeof d->col, sizeof d->bx, sizeof d->bz, sizeof d->slab, sizeof d->wx, sizeof d->wz};
    for (int a = 0; a < 6; a++) for (size_t i = 0; i < lens[a]; i++) if (arrs[a][i] > MAT_COUNT) return 0;
    return 1;
}
int sim_serialize(uint8_t *buf, size_t cap) {
    if (!buf || cap < sim_blob_size()) return 0;
    Hdr h; memset(&h, 0, sizeof h);
    memcpy(h.magic, "DLB3", 4); h.ver = 3; h.wx = WX; h.wy = WY; h.wz = WZ;
    memcpy(buf, &h, sizeof h); memcpy(buf + sizeof h, &D, sizeof D);
    return 1;
}
int sim_deserialize(const uint8_t *buf, size_t n) {
    static Design tmp; Hdr h;
    if (!buf || n != sim_blob_size()) return 0;
    memcpy(&h, buf, sizeof h);
    if (memcmp(h.magic, "DLB3", 4) || h.ver != 3 || h.wx != WX || h.wy != WY || h.wz != WZ) return 0;
    memcpy(&tmp, buf + sizeof h, sizeof tmp);
    if (!ValidateDesign(&tmp)) return 0;
    D = tmp; return 1;
}

/* ================================================================ simulasyon durumu */
Node N[MAXN];
Beam B[MAXB];
Panel P[MAXP];
Bld bld[MAXBLD];
int nb, np, nBld, nUsed, ulist[MAXN];
int sim_limit_hit;
float simT;
int nFrame, nBF, nJoint, nBJ;
float peakDrift, curDrift, collapsedFrac, avgDmg, respKE, casDead, casInj, totalCost;
int nBldCollapsed, nBldDamaged, totalPeople;
static int order[MAXB], inc[MAXN][6], ninc[MAXN];
static char bldDamaged[MAXBLD];
static int asleep, nsub = 16, quality, solveBudget = 400000, statTick, roomTick;
static float calmT, settleT;

enum { K_COL_ = K_COL };
static int AddBeam(int a, int b, int mat, int kind) {
    if (nb >= MAXB || mat < 1 || mat > MAT_COUNT) { sim_limit_hit = nb >= MAXB ? 1 : sim_limit_hit; return -1; }
    const Mat *M = &MATS[mat];
    Beam *q = &B[nb];
    memset(q, 0, sizeof *q);
    q->a = a; q->b = b; q->kind = (uint8_t)kind; q->mat = (uint8_t)mat;
    float L = vlen(vsub(N[b].rest, N[a].rest));
    q->L0 = L;
    float A = kind <= K_BEAM ? M->A : (kind == K_WALL ? M->wallA : M->slabA);
    q->alpha = L / (M->E * A);
    q->capT = M->ft * A;
    float Keff = kind <= K_BEAM ? 0.8f : 1.0f;                       /* cerceve elemanlarinin uclari surekli: efektif burkulma boyu < L */
    float eul = 9.8696f * M->E * A * A / 12.0f / (Keff * Keff * L * L), crush = M->fc * A;
    q->capC = eul < crush ? eul : crush;
    float s = 1.0f + 0.18f * fgauss();
    if (frand() < (kind <= K_COL ? 0.004f : 0.012f)) s *= 0.55f;    /* gizli imalat kusuru (kolonlar daha sik denetlenir) */
    q->sv = clampf(s, 0.3f, 1.5f);
    if (kind <= K_BEAM) {
        float mass = M->rho * A * L;
        N[a].m += mass * 0.5f; N[b].m += mass * 0.5f; totalCost += mass * PRICE[mat];
        if (ninc[a] < 6) inc[a][ninc[a]++] = nb;
        if (ninc[b] < 6) inc[b][ninc[b]++] = nb;
    }
    N[a].used = N[b].used = 1;
    return nb++;
}
static void AddPanel(int kind, int mat, int n0, int n1, int n2, int n3, int ppl, int lvl) {
    if (np >= MAXP || nb + 2 > MAXB || mat < 1 || mat > MAT_COUNT) { sim_limit_hit = 1; return; }
    const Mat *M = &MATS[mat];
    Panel *p = &P[np++];
    memset(p, 0, sizeof *p);
    p->kind = (uint8_t)kind; p->mat = (uint8_t)mat; p->ppl = (uint8_t)ppl; p->lvl = (int8_t)lvl;
    p->n[0] = n0; p->n[1] = n1; p->n[2] = n2; p->n[3] = n3;
    int bk = kind == 0 ? K_SLAB : K_WALL;
    p->d0 = AddBeam(n0, n2, mat, bk);
    p->d1 = AddBeam(n1, n3, mat, bk);
    float base = (kind == 0 ? M->slabMass : M->wallMass) * CELL * CELL, ms = (base + 75.0f * (float)ppl) * 0.25f;   /* +75 kg/insan */
    for (int i = 0; i < 4; i++) { N[p->n[i]].m += ms; N[p->n[i]].used = 1; }
    totalCost += base * 0.7f * PRICE[mat];
}

static int SettlePhase(void);   /* sim_quake_active/aftershocks asagida tanimli */
static int ufind(int *uf, int x) { while (uf[x] != x) { uf[x] = uf[uf[x]]; x = uf[x]; } return x; }
static void UpdateStats(void);
static void UpdateRooms(void);
static void ComputeNsub(void) {
    static const int fixedN[4] = {0, 6, 10, 16};
    if (quality > 0) { nsub = fixedN[quality & 3]; return; }
    int s = nb > 0 ? solveBudget / nb : 16;
    nsub = (int)clampf((float)s, 6.0f, 16.0f);
}
void sim_set_budget(int b) { solveBudget = b < 10000 ? 10000 : b; ComputeNsub(); }
void sim_set_quality(int q) { quality = q < 0 ? 0 : (q > 3 ? 3 : q); ComputeNsub(); }
int sim_substeps(void) { return nsub; }

void sim_build(uint64_t seed) {
    rng_s = sim_mix64(seed) | 1; for (int i = 0; i < 8; i++) rnd32();
    memset(N, 0, sizeof N); memset(ninc, 0, sizeof ninc); memset(bldDamaged, 0, sizeof bldDamaged);
    nb = np = 0; simT = 0; peakDrift = curDrift = collapsedFrac = avgDmg = respKE = 0; totalCost = 0; sim_limit_hit = 0;
    asleep = 0; calmT = 0; settleT = 0; statTick = roomTick = 0;
    for (int y = 0; y <= WY; y++) for (int z = 0; z <= WZ; z++) for (int x = 0; x <= WX; x++) {
        Node *n = &N[NID(x, y, z)];
        n->rest = V(x * CELL, y * CELL, z * CELL); n->p = n->prev = n->rest; n->fixed = (y == 0);
    }
    for (int x = 0; x <= WX; x++) for (int y = 0; y < WY; y++) for (int z = 0; z <= WZ; z++)
        if (D.col[x][y][z]) AddBeam(NID(x, y, z), NID(x, y + 1, z), D.col[x][y][z], K_COL);
    for (int x = 0; x < WX; x++) for (int y = 0; y <= WY; y++) for (int z = 0; z <= WZ; z++)
        if (D.bx[x][y][z]) AddBeam(NID(x, y, z), NID(x + 1, y, z), D.bx[x][y][z], K_BEAM);
    for (int x = 0; x <= WX; x++) for (int y = 0; y <= WY; y++) for (int z = 0; z < WZ; z++)
        if (D.bz[x][y][z]) AddBeam(NID(x, y, z), NID(x, y, z + 1), D.bz[x][y][z], K_BEAM);
    for (int x = 0; x < WX; x++) for (int y = 1; y <= WY; y++) for (int z = 0; z < WZ; z++)
        if (D.slab[x][y][z]) AddPanel(0, D.slab[x][y][z], NID(x, y, z), NID(x + 1, y, z), NID(x + 1, y, z + 1), NID(x, y, z + 1), D.ppl[x][y][z], y);
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) for (int z = 0; z <= WZ; z++)
        if (D.wx[x][y][z]) AddPanel(1, D.wx[x][y][z], NID(x, y, z), NID(x + 1, y, z), NID(x + 1, y + 1, z), NID(x, y + 1, z), 0, y);
    for (int x = 0; x <= WX; x++) for (int y = 0; y < WY; y++) for (int z = 0; z < WZ; z++)
        if (D.wz[x][y][z]) AddPanel(1, D.wz[x][y][z], NID(x, y, z), NID(x, y, z + 1), NID(x, y + 1, z + 1), NID(x, y + 1, z), 0, y);
    nUsed = 0;
    for (int i = 0; i < MAXN; i++) if (N[i].used) ulist[nUsed++] = i;
    /* birlesimler: bir dugume giren her eleman cifti arasinda "diz" kisiti (egilme rijitligi) */
    for (int k = 0; k < nUsed; k++) {
        int n = ulist[k];
        for (int i = 0; i < ninc[n]; i++) for (int j = i + 1; j < ninc[n]; j++) {
            if (nb >= MAXB) { sim_limit_hit = 1; break; }
            Beam *ba = &B[inc[n][i]], *bb = &B[inc[n][j]];
            int oa = ba->a == n ? ba->b : ba->a, ob = bb->a == n ? bb->b : bb->a;
            const Mat *ma = &MATS[ba->mat], *mb = &MATS[bb->mat];
            const Mat *M = ma->jointK < mb->jointK ? ma : mb;
            Beam *q = &B[nb]; memset(q, 0, sizeof *q);
            q->a = oa; q->b = ob; q->kind = K_JOINT; q->mat = (uint8_t)(M - MATS);
            q->L0 = vlen(vsub(N[oa].rest, N[ob].rest));
            q->alpha = 1.0f / M->jointK; q->capT = q->capC = M->jointCap;
            q->sv = clampf(1.0f + 0.22f * fgauss(), 0.35f, 1.8f);
            nb++;
        }
    }
    for (int k = 0; k < nUsed; k++) {
        Node *n = &N[ulist[k]];
        if (n->m < 20) n->m = 20;
        n->w = n->fixed ? 0.0f : 1.0f / n->m;
    }
    for (int i = 0; i < nb; i++) order[i] = i;
    /* binalar = yapisal olarak bagli bilesenler */
    static int uf[MAXN], rootId[MAXN]; static int mh[MAXBLD][MAT_COUNT + 1]; static float sx[MAXBLD], sz[MAXBLD];
    for (int k = 0; k < nUsed; k++) { uf[ulist[k]] = ulist[k]; rootId[ulist[k]] = -1; }
    for (int i = 0; i < nb; i++) if (B[i].kind != K_JOINT) { int ra = ufind(uf, B[i].a), rb = ufind(uf, B[i].b); if (ra != rb) uf[ra] = rb; }
    memset(bld, 0, sizeof bld); memset(mh, 0, sizeof mh); memset(sx, 0, sizeof sx); memset(sz, 0, sizeof sz);
    nBld = 0;
    for (int k = 0; k < nUsed; k++) {
        int i = ulist[k], r = ufind(uf, i);
        if (rootId[r] < 0) rootId[r] = nBld < MAXBLD ? nBld++ : MAXBLD - 1;
        int id = rootId[r]; N[i].bid = (int16_t)id;
        bld[id].nodes++; sx[id] += N[i].rest.x; sz[id] += N[i].rest.z;
        int lv = (int)(N[i].rest.y / CELL + 0.5f); if (lv > bld[id].floors) bld[id].floors = lv;
    }
    for (int i = 0; i < nb; i++) { B[i].bid = N[B[i].a].bid; bld[B[i].bid].beams++; if (B[i].kind <= K_BEAM) mh[B[i].bid][B[i].mat]++; }
    for (int i = 0; i < np; i++) {
        Panel *p = &P[i]; p->bid = N[p->n[0]].bid;
        if (p->kind == 0) { Bld *b = &bld[p->bid]; b->rooms++; b->people += p->ppl; if (p->lvl >= 0 && p->lvl <= WY) b->floorPeople[p->lvl] += p->ppl; }
    }
    for (int i = 0; i < nBld; i++) {
        int best = 1; for (int m = 1; m <= MAT_COUNT; m++) if (mh[i][m] > mh[i][best]) best = m;
        bld[i].mainMat = best;
        if (bld[i].nodes) { bld[i].cx = (int)(sx[i] / bld[i].nodes / CELL + 0.5f); bld[i].cz = (int)(sz[i] / bld[i].nodes / CELL + 0.5f); }
    }
    ComputeNsub();
    UpdateStats(); UpdateRooms();
}

/* ================================================================ deprem (Sismik Ajan) */
#define NF 14
typedef struct { int on; float t0, D, pga, M; float f[NF], ax[NF], az[NF], px[NF], pz[NF]; } Event;
static Event EV[8];
static float armT = -1, armM = 6.5f, mainPGA;
int aiOn = 0, aftershocks = 1, siteClass = 1;
float aiF = 2, mainT0 = -1, mainD, mainM, gdx, gdy, gdz, gaX, gaY, gaZ;
static float aiAng = 0, aiDir = 1, aiLast = 0, aiAcc = 0, aiPh = 0, aiTimer = 0, gvx, gvy, gvz; static int aiCnt;
float seis[480]; int seisN;
char evLog[4][64]; int nLog;

static void LogEv(const char *s) {
    if (nLog < 4) snprintf(evLog[nLog++], 64, "%s", s);
    else { for (int i = 0; i < 3; i++) memcpy(evLog[i], evLog[i + 1], 64); snprintf(evLog[3], 64, "%s", s); }
}
void sim_quake_reset(void) {
    memset(EV, 0, sizeof EV); armT = mainT0 = -1; aiPh = aiTimer = aiAcc = aiLast = 0; aiCnt = 0; aiDir = 1;
    aiF = frange(1.0f, 4.0f); aiAng = frange(0, 6.28f);
    gdx = gdy = gdz = gvx = gvy = gvz = gaX = gaY = gaZ = 0; seisN = 0; nLog = 0;
}
static float PGAfromM(float M) {
    static const float Ms[7] = {3, 4, 5, 6, 7, 8, 9}, Pg[7] = {0.005f, 0.03f, 0.09f, 0.22f, 0.45f, 0.75f, 1.0f};
    if (M <= Ms[0]) return Pg[0];
    for (int i = 0; i < 6; i++) if (M <= Ms[i + 1]) return Pg[i] + (Pg[i + 1] - Pg[i]) * (M - Ms[i]) / (Ms[i + 1] - Ms[i]);
    return Pg[6];
}
float sim_pga(float M) { return PGAfromM(M) * SITE_AMP[siteClass & 3]; }
static float Env(float tau, float Dd) {
    float t1 = 0.15f * Dd, t2 = 0.5f * Dd;
    if (tau < 0) return 0;
    if (tau < t1) { float u = tau / t1; return u * u; }
    if (tau < t2) return 1;
    return expf(-3.0f * (tau - t2) / (Dd - t2));
}
static Event *StartEvent(float M, float t0) {
    Event *e = NULL;
    for (int i = 0; i < 8; i++) if (!EV[i].on) { e = &EV[i]; break; }
    if (!e) e = &EV[0];
    memset(e, 0, sizeof *e);
    e->on = 1; e->t0 = t0; e->M = M;
    e->D = fmaxf(3.0f, 4.0f + 4.0f * (M - 4.0f)) * frange(0.85f, 1.2f);
    e->pga = sim_pga(M) * expf(0.50f * fgauss());                    /* zemin hareketi belirsizligi */
    int sc = siteClass & 3;
    float fg = frange(SITE_FLO[sc], SITE_FHI[sc]), z = 0.55f, vx = 0, vz = 0;
    for (int i = 0; i < NF; i++) {
        float f = expf(frange(logf(0.4f), logf(10.0f))), r = f / fg;
        float S = (1 + 4 * z * z * r * r) / ((1 - r * r) * (1 - r * r) + 4 * z * z * r * r);   /* Kanai-Tajimi */
        float a = sqrtf(S) * (f / (f + 0.6f)) * frange(0.4f, 1.0f);
        e->f[i] = f; e->ax[i] = a; e->az[i] = a * frange(0.5f, 1.0f);
        e->px[i] = frange(0, 6.2832f); e->pz[i] = frange(0, 6.2832f);
        vx += 0.5f * e->ax[i] * e->ax[i]; vz += 0.5f * e->az[i] * e->az[i];
    }
    float sx = (e->pga * 9.81f / 2.3f) / sqrtf(vx), sz = 0.8f * (e->pga * 9.81f / 2.3f) / sqrtf(vz);
    for (int i = 0; i < NF; i++) { e->ax[i] *= sx; e->az[i] *= sz; }
    return e;
}
static void GroundAccel(float t, float *ox, float *oy, float *oz) {
    float x = 0, y = 0, z = 0;
    for (int k = 0; k < 8; k++) {
        Event *e = &EV[k];
        if (!e->on) continue;
        float tau = t - e->t0;
        if (tau < 0) continue;
        if (tau > 2.2f * e->D) { e->on = 0; continue; }
        float env = Env(tau, e->D), sx = 0, sy = 0, sz = 0;
        for (int i = 0; i < NF; i++) {
            float w = 6.2831853f * e->f[i] * tau;
            sx += e->ax[i] * sinf(w + e->px[i]); sz += e->az[i] * sinf(w + e->pz[i]);
            sy += 0.5f * e->ax[i] * sinf(w + e->px[i] + 1.3f);
        }
        x += sx * env; y += sy * env; z += sz * env;
    }
    if (aiOn && mainT0 >= 0) {          /* ajanin ayarladigi dar bantli bilesen */
        float amp = 0.45f * mainPGA * 9.81f * Env(t - mainT0, mainD), s = sinf(aiPh);
        x += amp * cosf(aiAng) * s; z += amp * sinf(aiAng) * s;
    }
    *ox = x; *oy = y; *oz = z;
}
int sim_quake_active(void) { if (armT >= 0) return 1; for (int i = 0; i < 8; i++) if (EV[i].on) return 1; return 0; }
void sim_arm_quake(float M, float atTime) { armM = clampf(M, 3.0f, 9.5f); armT = atTime; asleep = 0; calmT = 0; }
static void QuakeUpdate(float dt) {
    if (armT >= 0 && simT >= armT) {
        Event *e = StartEvent(armM, simT);
        mainT0 = simT; mainD = e->D; mainPGA = e->pga; mainM = armM; armT = -1;
        char s[64]; snprintf(s, 64, "t=%.0fs ANA SOK Mw %.1f (PGA %.2fg)", simT, armM, e->pga); LogEv(s);
    }
    if (aftershocks && mainT0 >= 0 && simT < mainT0 + mainD + 12.0f) {      /* Omori: oran ~ 1/(t+c) */
        float rate = 0.9f / (simT - mainT0 + 6.0f);
        if (frand() < rate * dt) {
            float Ma = mainM - 1.1f - 0.5f * (-logf(frand() + 1e-6f));
            if (Ma >= 3.6f) {
                Event *e = StartEvent(Ma, simT + 0.05f);
                char s[64]; snprintf(s, 64, "t=%.0fs artci Mw %.1f (PGA %.2fg)", simT, Ma, e->pga); LogEv(s);
            }
        }
    }
    if (aiOn && mainT0 >= 0 && simT < mainT0 + 1.6f * mainD) {             /* (1+1) tirmanma: rezonansi ara */
        aiAcc += respKE; aiCnt++; aiTimer += dt;
        if (aiTimer >= 1.5f) {
            float score = aiAcc / (float)aiCnt; aiAcc = 0; aiCnt = 0; aiTimer = 0;
            if (score < aiLast * 0.97f) aiDir = -aiDir;
            aiF += aiDir * 0.25f * frange(0.4f, 1.2f);
            if (frand() < 0.12f) aiF = frange(0.8f, 6.0f);
            aiF = clampf(aiF, 0.5f, 8.0f); aiAng += 0.35f * fgauss(); aiLast = score;
        }
    }
}

/* ================================================================ fizik */
static void Substep(float h, float agx, float agy, float agz, float gs) {
    float ax = -agx, ay = -9.81f * gs - agy, az = -agz;
    for (int k = 0; k < nUsed; k++) {
        Node *n = &N[ulist[k]];
        if (!isfinite(n->p.x + n->p.y + n->p.z + n->v.x + n->v.y + n->v.z)) { n->p = n->rest; n->v = V(0, 0, 0); }   /* bozuk durumdan kurtar */
        n->prev = n->p;
        if (n->fixed) continue;
        n->v.x += ax * h; n->v.y += ay * h; n->v.z += az * h;
        n->p.x += n->v.x * h; n->p.y += n->v.y * h; n->p.z += n->v.z * h;
    }
    int allow = simT > 1.2f;
    for (int k = 0; k < nb; k++) {
        Beam *b = &B[order[k]];
        if (b->broken) continue;
        Node *A = &N[b->a], *C = &N[b->b];
        float dx = C->p.x - A->p.x, dy = C->p.y - A->p.y, dz = C->p.z - A->p.z;
        float len = sqrtf(dx * dx + dy * dy + dz * dz);
        if (len < 1e-5f) continue;
        float ws = A->w + C->w;
        if (ws <= 0) continue;
        float dl = -(len - b->L0) / (ws + b->alpha / (h * h));
        float inv = 1.0f / len, nx = dx * inv, ny = dy * inv, nz = dz * inv;
        A->p.x -= A->w * dl * nx; A->p.y -= A->w * dl * ny; A->p.z -= A->w * dl * nz;
        C->p.x += C->w * dl * nx; C->p.y += C->w * dl * ny; C->p.z += C->w * dl * nz;
        b->fs += 0.04f * (-dl / (h * h) - b->fs);                 /* + = cekme */
        if (allow) {
            float cap = (b->fs >= 0 ? b->capT : b->capC) * b->sv * (1.0f - b->dmg);
            float r = fabsf(b->fs) / (cap > 1.0f ? cap : 1.0f);
            if (r > 0.55f) { float x = (r - 0.55f) / 0.45f; b->dmg += h * 0.10f * x * x; if (b->dmg > 0.8f) b->dmg = 0.8f; }
            if (r > 1.0f && frand() < 1.0f - expf(-h * 30.0f * r)) {   /* rastgele, anlik kirilma (yaris durumu: siraya bagli) */
                if (b->kind == K_JOINT && b->dmg < 0.7f) { b->dmg += 0.3f; b->alpha *= 2.5f; b->fs = 0; }   /* plastik mafsal */
                else { b->broken = 1; if (b->kind != K_JOINT) bldDamaged[b->bid] = 1; }
            }
        }
    }
    float ih = 1.0f / h;
    for (int k = 0; k < nUsed; k++) {
        Node *n = &N[ulist[k]];
        if (n->fixed) continue;
        if (n->p.y < 0) { n->p.y = 0; n->p.x = n->prev.x + (n->p.x - n->prev.x) * 0.6f; n->p.z = n->prev.z + (n->p.z - n->prev.z) * 0.6f; }
        n->v = V((n->p.x - n->prev.x) * ih, (n->p.y - n->prev.y) * ih, (n->p.z - n->prev.z) * ih);
        float sp = vlen(n->v);
        if (!isfinite(sp) || !isfinite(n->p.x + n->p.y + n->p.z)) { n->p = n->prev; n->v = V(0, 0, 0); }
        else if (sp > 35.0f) { n->v = vmul(n->v, 35.0f / sp); n->p = vadd(n->prev, vmul(n->v, h)); }   /* patlama emniyeti */
    }
}

/* dugum<->eleman (kapsul) carpismasi: yalnizca hasar goren binalarda (sehir olceginde maliyet bunlarla orantili) */
#define CS 4.0f
#define GOX (-16.0f)
#define GOY (-4.0f)
#define GOZ (-16.0f)
#define GDX ((WX * 3 + 32) / 4 + 1)              /* tamsayi sabit ifadesi (CELL=3 m, CS=4 m) */
#define GDY ((WY * 3 + 8) / 4 + 1)
#define GDZ ((WZ * 3 + 32) / 4 + 1)
static int cnt_[GDX * GDY * GDZ + 1], fillp_[GDX * GDY * GDZ], cellOf_[MAXB], cellItem_[MAXB];
static uint8_t inContact[MAXN];                 /* bu adimda baska elemanla temas eden dugum */
static inline int CIdx(float v, float o, int n) {
    float f = (v - o) / CS;
    if (!(f > 0.0f)) return 0;                  /* NaN de buraya duser */
    if (f >= (float)(n - 1)) return n - 1;
    return (int)f;
}
static void Collide(void) {
    const float MIND = 0.45f;
    int nc = GDX * GDY * GDZ;
    memset(inContact, 0, sizeof inContact);
    memset(cnt_, 0, sizeof(int) * (size_t)(nc + 1));
    for (int i = 0; i < nb; i++) {
        Beam *b = &B[i]; cellOf_[i] = -1;
        if (b->kind > K_SLAB || b->broken || !bldDamaged[b->bid]) continue;
        V3 m = vmul(vadd(N[b->a].p, N[b->b].p), 0.5f);
        int c = (CIdx(m.z, GOZ, GDZ) * GDY + CIdx(m.y, GOY, GDY)) * GDX + CIdx(m.x, GOX, GDX);
        cellOf_[i] = c; cnt_[c + 1]++;
    }
    for (int c = 0; c < nc; c++) cnt_[c + 1] += cnt_[c];
    memcpy(fillp_, cnt_, sizeof(int) * (size_t)nc);
    for (int i = 0; i < nb; i++) if (cellOf_[i] >= 0) cellItem_[fillp_[cellOf_[i]]++] = i;
    for (int u = 0; u < nUsed; u++) {
        int n = ulist[u]; Node *nd = &N[n];
        if (nd->fixed || !bldDamaged[nd->bid]) continue;
        int cx = CIdx(nd->p.x, GOX, GDX), cy = CIdx(nd->p.y, GOY, GDY), cz = CIdx(nd->p.z, GOZ, GDZ);
        for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int x = cx + dx, y = cy + dy, z = cz + dz;
            if (x < 0 || y < 0 || z < 0 || x >= GDX || y >= GDY || z >= GDZ) continue;
            int c = (z * GDY + y) * GDX + x;
            for (int k = cnt_[c]; k < cnt_[c + 1]; k++) {
                Beam *b = &B[cellItem_[k]];
                if (b->a == n || b->b == n || b->broken || b->bid != nd->bid) continue;
                Node *A = &N[b->a], *C = &N[b->b];
                V3 ab = vsub(C->p, A->p), ap = vsub(nd->p, A->p);
                float l2 = vdot(ab, ab), t = l2 > 1e-6f ? clampf(vdot(ap, ab) / l2, 0, 1) : 0;
                V3 d = vsub(nd->p, vadd(A->p, vmul(ab, t)));
                float d2 = vdot(d, d);
                if (d2 >= MIND * MIND) continue;
                float dist = sqrtf(d2);
                V3 nr = dist < 1e-4f ? V(0, 1, 0) : vmul(d, 1.0f / dist);
                float wa = A->w * (1 - t), wc = C->w * t, ws = nd->w + wa * (1 - t) + wc * t;
                if (ws <= 0) continue;
                float corr = fminf((MIND - dist) * 0.25f, 0.03f) / ws;     /* kademeli itme: sert kisitlar yapay hiz uretmesin */
                inContact[n] = 1; inContact[b->a] = 1; inContact[b->b] = 1;
                nd->p = vadd(nd->p, vmul(nr, nd->w * corr));
                A->p = vsub(A->p, vmul(nr, wa * corr)); C->p = vsub(C->p, vmul(nr, wc * corr));
                float vn = vdot(vsub(nd->v, vadd(vmul(A->v, 1 - t), vmul(C->v, t))), nr);
                if (vn < 0) {
                    float j = -vn / ws;
                    nd->v = vadd(nd->v, vmul(nr, nd->w * j));
                    A->v = vsub(A->v, vmul(nr, wa * j)); C->v = vsub(C->v, vmul(nr, wc * j));
                }
            }
        }
    }
}
#define KD 5.0f
static void Damp(float dt) {
    float k = fminf(0.5f, KD * dt);
    for (int i = 0; i < nb; i++) {
        Beam *b = &B[i];
        if (b->broken) continue;
        Node *A = &N[b->a], *C = &N[b->b];
        float ws = A->w + C->w;
        if (ws <= 0) continue;
        V3 d = vsub(C->p, A->p); float len = vlen(d);
        if (len < 1e-5f) continue;
        V3 n = vmul(d, 1.0f / len);
        float dv = vdot(vsub(C->v, A->v), n) * k / ws;
        A->v = vadd(A->v, vmul(n, dv * A->w)); C->v = vsub(C->v, vmul(n, dv * C->w));
    }
    /* deprem + artci penceresi bittikten sonra ek sonum: yapi dinlenir (gercekte de sonumlu salinim birkac dakikada biter) */
    float g = 1.0f - (SettlePhase() ? 0.8f : 0.02f) * dt;
    for (int u = 0; u < nUsed; u++) {
        Node *n = &N[ulist[u]];
        if (n->fixed) continue;
        n->v = vmul(n->v, g);
        if (inContact[ulist[u]]) {                               /* enkaz yigini: temas titresimini sonumle */
            n->v = vmul(n->v, 0.85f);
            if (vlen(n->v) < 0.15f) n->v = V(0, 0, 0);
        }
        if (n->p.y < 0.06f) {                                  /* zeminde: surtunme sonumu + uyku */
            n->v.x *= 0.93f; n->v.z *= 0.93f;
            if (vlen(n->v) < 0.12f) n->v = V(0, fminf(n->v.y, 0), 0);
        }
    }
}

/* ================================================================ istatistik, binalar, insanlar */
int Classify(float bf, float jf, float dr, float col) {
    if (col > 0.30f) return 4;
    if (bf > 0.15f || dr > 0.05f) return 3;
    if (bf > 0.05f || dr > 0.025f) return 2;
    if (bf > 0.004f || jf > 0.04f || dr > 0.008f) return 1;
    return 0;
}
static void UpdateStats(void) {
    static float bMass[MAXBLD], bDrop[MAXBLD], bDrift[MAXBLD]; static int bCnt[MAXBLD], bBrk[MAXBLD];
    int nbl = nBld > 0 ? nBld : 1;
    memset(bMass, 0, sizeof(float) * (size_t)nbl); memset(bDrop, 0, sizeof(float) * (size_t)nbl); memset(bDrift, 0, sizeof(float) * (size_t)nbl);
    memset(bCnt, 0, sizeof(int) * (size_t)nbl); memset(bBrk, 0, sizeof(int) * (size_t)nbl);
    nFrame = nBF = nJoint = nBJ = 0; curDrift = 0; avgDmg = 0;
    for (int i = 0; i < nb; i++) {
        Beam *b = &B[i];
        if (b->kind == K_JOINT) { nJoint++; nBJ += (b->broken || b->dmg >= 0.25f); continue; }
        nFrame++; nBF += b->broken; avgDmg += b->broken ? 1.0f : b->dmg;
        bCnt[b->bid]++; bBrk[b->bid] += b->broken;
        if (b->kind == K_COL && !b->broken) {
            Node *A = &N[b->a], *C = &N[b->b];
            float dx = (C->p.x - C->rest.x) - (A->p.x - A->rest.x), dz = (C->p.z - C->rest.z) - (A->p.z - A->rest.z);
            float dr = sqrtf(dx * dx + dz * dz) / CELL;
            if (dr > bDrift[b->bid]) bDrift[b->bid] = dr;
            if (dr > curDrift) curDrift = dr;
        }
    }
    if (nFrame) avgDmg /= (float)nFrame;
    if (curDrift > peakDrift) peakDrift = curDrift;
    float tm = 0, drop = 0, ke = 0;
    for (int u = 0; u < nUsed; u++) {
        Node *n = &N[ulist[u]];
        if (n->fixed) continue;
        tm += n->m; bMass[n->bid] += n->m;
        if (n->p.y < n->rest.y - 1.0f) { drop += n->m; bDrop[n->bid] += n->m; }
        ke += n->m * (n->v.x * n->v.x + n->v.z * n->v.z);
    }
    collapsedFrac = tm > 0 ? drop / tm : 0; respKE = tm > 0 ? ke / tm : 0;
    nBldCollapsed = nBldDamaged = 0;
    for (int i = 0; i < nBld; i++) {
        Bld *b = &bld[i];
        b->broken = bCnt[i] ? (float)bBrk[i] / (float)bCnt[i] : 0;
        b->drop = bMass[i] > 0 ? bDrop[i] / bMass[i] : 0;
        b->drift = bDrift[i]; if (b->drift > b->peakDrift) b->peakDrift = b->drift;
        b->cls = Classify(b->broken, 0, b->peakDrift, b->drop);
        nBldCollapsed += b->cls == 4; nBldDamaged += b->cls >= 2;
    }
}
static const float CAS[4][2] = {{0.0f, 0.0f}, {0.001f, 0.03f}, {0.03f, 0.18f}, {0.30f, 0.35f}};   /* oda durumuna gore olum/yarali orani (yaklasik varsayim) */
static void UpdateRooms(void) {
    static float ds[MAXN]; static int dc[MAXN];
    for (int u = 0; u < nUsed; u++) { ds[ulist[u]] = 0; dc[ulist[u]] = 0; }
    for (int i = 0; i < nb; i++) {
        Beam *b = &B[i];
        if (b->kind > K_BEAM) continue;
        float d = b->broken ? 1.0f : b->dmg;
        ds[b->a] += d; dc[b->a]++; ds[b->b] += d; dc[b->b]++;
    }
    float de = 0, di = 0; int tp = 0;
    for (int i = 0; i < np; i++) {
        Panel *p = &P[i];
        if (p->kind != 0) continue;
        float avg = 0, drop = 0;
        for (int k = 0; k < 4; k++) { int n = p->n[k]; avg += dc[n] ? ds[n] / (float)dc[n] : 0; drop += N[n].rest.y - N[n].p.y; }
        avg *= 0.25f; drop *= 0.25f;
        int s = (drop > 0.8f || avg > 0.7f) ? 3 : ((avg > 0.4f || drop > 0.25f) ? 2 : (avg > 0.15f ? 1 : 0));
        if (s > p->state) p->state = (uint8_t)s;
        tp += p->ppl; de += (float)p->ppl * CAS[p->state][0]; di += (float)p->ppl * CAS[p->state][1];
    }
    casDead = de; casInj = di; totalPeople = tp;
}
static void SampleCasualties(int *dead, int *inj) {            /* kisi bazinda rastgele ornekleme */
    int d = 0, j = 0;
    for (int i = 0; i < np; i++) {
        Panel *p = &P[i];
        if (p->kind != 0 || !p->ppl) continue;
        for (int k = 0; k < p->ppl; k++) { float r = frand(); if (r < CAS[p->state][0]) d++; else if (r < CAS[p->state][0] + CAS[p->state][1]) j++; }
    }
    *dead = d; *inj = j;
}

static int SettlePhase(void) { return !sim_quake_active() && simT > 3.0f && (!aftershocks || mainT0 < 0 || simT > mainT0 + mainD + 12.0f); }
int sim_asleep(void) { return asleep; }
void sim_step(float dt) {
    if (asleep && armT < 0) return;
    simT += dt;
    QuakeUpdate(dt);
    for (int i = nb - 1; i > 0; i--) { int j = (int)(rnd32() % (uint32_t)(i + 1)), t = order[i]; order[i] = order[j]; order[j] = t; }   /* karisik cozum sirasi */
    float h = dt / (float)nsub, gs = simT < 1.0f ? 0.5f - 0.5f * cosf(3.14159f * simT) : 1.0f;
    float ax = 0, ay = 0, az = 0;
    for (int s = 0; s < nsub; s++) {
        aiPh += 6.2831853f * aiF * h; if (aiPh > 6.2831853f) aiPh -= 6.2831853f;
        GroundAccel(simT - dt + (float)(s + 1) * h, &ax, &ay, &az);
        Substep(h, ax, ay, az, gs);
    }
    gaX = ax; gaY = ay; gaZ = az;
    const float wc = 6.2831853f * 0.3f;                          /* gorsel zemin yer degistirmesi (yuksek geciren) */
    gvx += (ax - 1.4f * wc * gvx - wc * wc * gdx) * dt; gdx += gvx * dt;
    gvy += (ay - 1.4f * wc * gvy - wc * wc * gdy) * dt; gdy += gvy * dt;
    gvz += (az - 1.4f * wc * gvz - wc * wc * gdz) * dt; gdz += gvz * dt;
    if (++statTick >= 3) { statTick = 0; UpdateStats(); }
    if (++roomTick >= 30) { roomTick = 0; UpdateRooms(); }
    int anyDamaged = 0; for (int i = 0; i < nBld; i++) if (bldDamaged[i]) { anyDamaged = 1; break; }
    if (anyDamaged) Collide();
    Damp(dt);
    if (seisN < 480) seis[seisN++] = ax / 9.81f; else { memmove(seis, seis + 1, 479 * sizeof(float)); seis[479] = ax / 9.81f; }
    /* yerlesme 10 sn surduyse (ve test degilse) kesin uyku: enkaz yigini temas cozucusunde enerji kazanip titresebiliyor */
    if (SettlePhase() && !tactive) { settleT += dt; if (settleT > 10.0f) { asleep = 1; UpdateStats(); UpdateRooms(); } } else settleT = 0;
    /* uyku: deprem yok ve son 1 sn'de hicbir dugum 5 cm'den fazla yer degistirmediyse (2 ardisik pencere) */
    static V3 snap[MAXN]; static float snapT;
    snapT += dt;
    if (snapT >= 1.0f) {
        float mx = 0;
        for (int u = 0; u < nUsed; u++) { int i = ulist[u]; if (N[i].fixed) continue; float d = vlen(vsub(N[i].p, snap[i])); if (d > mx) mx = d; snap[i] = N[i].p; }
        snapT = 0;
        if (!tactive && !sim_quake_active() && simT > 3.0f && mx < 0.05f) calmT += 1.0f; else calmT = 0;
        if (calmT >= 2.0f) { asleep = 1; UpdateStats(); UpdateRooms(); }    /* sakinlesti: CPU'yu birak */
    }
}

/* ================================================================ dayaniklilik testi */
const float MAGS[NMAG] = {4.5f, 5.0f, 5.5f, 6.0f, 6.5f, 7.0f, 7.5f, 8.0f, 8.5f};
Trial TR[NMAG][NTRI];
int tactive, tmi, tti, tdone; uint64_t tseed;
char sumLines[NMAG + 6][100]; int nSum;
static float trialEnd;
static void SumLine(const char *fmt, ...) {
    if (nSum < 0 || nSum >= NMAG + 6) return;
    va_list ap; va_start(ap, fmt); vsnprintf(sumLines[nSum++], 100, fmt, ap); va_end(ap);
}
static void Cat(char *buf, size_t cap, size_t *off, const char *fmt, ...) {
    if (*off >= cap) return;
    va_list ap; va_start(ap, fmt);
    int w = vsnprintf(buf + *off, cap - *off, fmt, ap);
    va_end(ap);
    if (w > 0) *off = ((size_t)w >= cap - *off) ? cap : *off + (size_t)w;
}
static void TrialStart(void) {
    sim_build(tseed * 7919ULL + (uint64_t)tmi * 131ULL + (uint64_t)tti * 17ULL + 1ULL);
    sim_quake_reset(); sim_arm_quake(MAGS[tmi], 1.5f);
    trialEnd = 1.5f + fmaxf(3.0f, 4.0f + 4.0f * (MAGS[tmi] - 4.0f)) * 1.2f + 25.0f;
}
static void Summarize(void) {
    nSum = 0;
    SumLine("Mw    cokme  bina%%  olu    yarali  kirik%%  kayma%%");
    float cf[NMAG], mf[NMAG];
    for (int m = 0; m < NMAG; m++) {
        int h[5] = {0}; float br = 0, dr = 0, bc = 0, de = 0, in = 0; int co = 0, mo = 0;
        for (int t = 0; t < NTRI; t++) { Trial *r = &TR[m][t]; h[r->cls]++; br += r->broken; dr += r->drift; bc += r->bColl; de += (float)r->dead; in += (float)r->inj; co += r->cls == 4; mo += r->cls >= 2; }
        cf[m] = (float)co / NTRI; mf[m] = (float)mo / NTRI;
        SumLine("%.1f   %3.0f%%   %4.0f   %6.0f %6.0f  %5.1f   %5.2f", MAGS[m], 100 * cf[m], 100 * bc / NTRI, de / NTRI, in / NTRI, 100 * br / NTRI, 100 * dr / NTRI);
    }
    float res2[2] = {-1, -1};
    for (int pass = 0; pass < 2; pass++) {
        float *f = pass ? mf : cf;
        for (int m = 0; m < NMAG; m++) if (f[m] >= 0.5f) {
            res2[pass] = m == 0 ? MAGS[0] : MAGS[m - 1] + (0.5f - f[m - 1]) / (f[m] - f[m - 1]) * (MAGS[m] - MAGS[m - 1]);
            break;
        }
    }
    if (res2[1] > 0) SumLine("Orta+ hasar (%%50 olasilik): Mw ~ %.1f", res2[1]); else SumLine("Orta+ hasar: Mw 8.5'e kadar %%50'ye ulasmadi");
    if (res2[0] > 0) SumLine("Cokme (%%50 olasilik): Mw ~ %.1f", res2[0]); else SumLine("Cokme: Mw 8.5'e kadar %%50'ye ulasmadi (>8.5)");
}
void sim_test_start(uint64_t seed) { tactive = 1; tmi = tti = 0; tdone = 0; nSum = 0; tseed = seed; TrialStart(); }
void sim_test_cancel(void) { tactive = 0; }
void sim_test_run(double budget, double (*now)(void)) {
    double t0 = now ? now() : 0;
    while (tactive && (!now || now() - t0 < budget)) {
        sim_step(STEP);
        if (simT >= trialEnd) {
            if (tmi < 0 || tmi >= NMAG || tti < 0 || tti >= NTRI) { tactive = 0; break; }
            UpdateStats(); UpdateRooms();
            Trial *r = &TR[tmi][tti];
            r->broken = nFrame ? (float)nBF / (float)nFrame : 0; r->joint = nJoint ? (float)nBJ / (float)nJoint : 0;
            r->drift = peakDrift; r->collapsed = collapsedFrac; r->bColl = nBld ? (float)nBldCollapsed / (float)nBld : 0;
            r->cls = Classify(r->broken, r->joint, r->drift, r->collapsed);
            SampleCasualties(&r->dead, &r->inj);
            tdone++;
            if (++tti >= NTRI) { tti = 0; tmi++; }
            if (tmi >= NMAG) { tactive = 0; Summarize(); break; }
            TrialStart();
        }
    }
}
size_t sim_test_csv(char *buf, size_t cap) {
    size_t off = 0;
    if (!buf || cap < 2) return 0;
    Cat(buf, cap, &off, "Mw,deneme,kirik_oran,birlesim_oran,tepe_kayma,dusen_kutle,cokan_bina_orani,olu,yarali,sinif,zemin\n");
    for (int m = 0; m < NMAG; m++) for (int t = 0; t < NTRI; t++) {
        Trial *r = &TR[m][t];
        Cat(buf, cap, &off, "%.1f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%s,%d\n", MAGS[m], t, r->broken, r->joint, r->drift, r->collapsed, r->bColl, r->dead, r->inj, CLS[r->cls], siteClass);
    }
    return off < cap ? off : cap - 1;
}
