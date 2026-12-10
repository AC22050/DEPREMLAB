/* DEPREM LAB - simulasyon cekirdegi (saf C99, platformdan bagimsiz: raylib/SDL/dosya yok)
 * Fizik: XPBD kafes. Rastgele dayanim, olasiliksal kirilma, karisik cozum sirasi (yaris durumu),
 * Sismik Ajan (YZ), artci depremler, zemin sinifi, insanlar/can kaybi tahmini, sehir. */
#ifndef SIM_H
#define SIM_H
#include <stdint.h>
#include <stddef.h>
#include <math.h>

typedef struct { float x, y, z; } V3;
static inline V3 V(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 vadd(V3 a, V3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float s) { return V(a.x * s, a.y * s, a.z * s); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

/* ---- dunya: sehir olcegi. Eski 8 kat siniri kalkti: WY kat. Hucre 3 m. */
#define WX 30
#define WY 30
#define WZ 30
#define CELL 3.0f
#define NID(x, y, z) (((y) * (WZ + 1) + (z)) * (WX + 1) + (x))
#define MAXN ((WX + 1) * (WY + 1) * (WZ + 1))
#define MAXB 100000
#define MAXP 24000
#define MAXBLD 256
#define STEP (1.0f / 60.0f)

/* ---- malzemeler */
#define MAT_COUNT 10
typedef struct {
    const char *name;
    float rho, E, A, ft, fc, wallA, slabA, wallMass, slabMass, jointK, jointCap;
    unsigned char r, g, b;
    float rad;
} Mat;
extern const Mat MATS[MAT_COUNT + 1];

/* ---- insa araclari */
#define TOOL_COUNT 9
#define TOOL_PEOPLE 8
extern const char *TOOL_NAMES[TOOL_COUNT];

/* ---- tasarim (kullanicinin insa ettigi sey). Her hucre 0 (bos) ya da malzeme indeksi 1..MAT_COUNT */
typedef struct {
    uint8_t col[WX + 1][WY][WZ + 1];   /* (x,y,z)->(x,y+1,z) */
    uint8_t bx[WX][WY + 1][WZ + 1];    /* (x,y,z)->(x+1,y,z) */
    uint8_t bz[WX + 1][WY + 1][WZ];    /* (x,y,z)->(x,y,z+1) */
    uint8_t slab[WX][WY + 1][WZ];      /* y. kat doseme       */
    uint8_t wx[WX][WY][WZ + 1];        /* z=sabit duzlemde duvar */
    uint8_t wz[WX + 1][WY][WZ];        /* x=sabit duzlemde duvar */
    uint8_t ppl[WX][WY + 1][WZ];       /* doseme hucresindeki insan sayisi (0..255) */
} Design;
extern Design D;
extern int sim_default_ppl;            /* yeni doseme icin varsayilan insan sayisi */

void sim_clear(void);
#define SIM_TEMPLATES 8
void sim_template(int t);              /* 1..SIM_TEMPLATES */
extern const char *TEMPLATE_NAMES[SIM_TEMPLATES];
void sim_city(int size, uint64_t seed);/* size 0..2 */
uint8_t *sim_elem_ptr(int tool, int x, int y, int z);
int  sim_apply_tool(int tool, int x, int y, int z, int v);   /* v=0 sil; degisti ise 1 */
void sim_copy_story(int k);
int  sim_people_get(int x, int y, int z);
int  sim_people_set(int x, int y, int z, int n);              /* tek oda */
int  sim_people_set_floor(int x, int y, int z, int n);        /* ayni kattaki bagli odalar (flood fill); uygulanan oda sayisini dondurur */

/* ---- kayit (bellek blogu; dosya islemi platform katmaninda) */
size_t sim_blob_size(void);
int  sim_serialize(uint8_t *buf, size_t cap);                 /* 1 = basarili */
int  sim_deserialize(const uint8_t *buf, size_t n);          /* dogrulayarak yukler; 1 = basarili */

/* ---- simulasyon verisi */
typedef struct { V3 p, prev, v, rest; float w, m; uint8_t used, fixed; int16_t bid; } Node;
enum { K_COL, K_BEAM, K_WALL, K_SLAB, K_JOINT };
typedef struct {
    int a, b; float L0, alpha, capT, capC, fs, dmg, sv;
    uint8_t kind, mat, broken; int16_t bid;
} Beam;
typedef struct { int n[4], d0, d1; uint8_t kind, mat, ppl, state; int8_t lvl; int16_t bid; } Panel;   /* state: 0 saglam .. 3 coktu */

typedef struct {
    int nodes, beams, floors, people, rooms, mainMat;
    int cx, cz;                         /* merkez hucre (etiket icin) */
    float broken, drop, drift, peakDrift;
    int cls;                            /* 0..4 */
    int floorPeople[WY + 1];
} Bld;
extern Node N[MAXN];
extern Beam B[MAXB];
extern Panel P[MAXP];
extern Bld bld[MAXBLD];
extern int nb, np, nBld, nUsed, ulist[MAXN];
extern int sim_limit_hit;               /* eleman siniri doldu mu */
extern float simT;
extern int nFrame, nBF, nJoint, nBJ;
extern float peakDrift, curDrift, collapsedFrac, avgDmg, respKE;
extern int nBldCollapsed, nBldDamaged, totalPeople;
extern float casDead, casInj;           /* beklenen can kaybi / yarali (gercek zamanli) */
extern float totalCost;                 /* tahmini goreli maliyet (birim) */
extern const char *CLS[5];              /* ASCII  */
extern const char *CLSTR[5];            /* Turkce */

void sim_build(uint64_t seed);
void sim_step(float dt);
int  sim_asleep(void);
void sim_set_budget(int solvesPerStep); /* adaptif alt adim butcesi (konsol icin dusur) */
void sim_set_quality(int q);            /* 0 otomatik, 1 dusuk, 2 orta, 3 yuksek */
int  sim_substeps(void);
int  Classify(float bf, float jf, float dr, float col);

/* ---- deprem */
extern int aiOn, aftershocks, siteClass;
extern const char *SITE_NAMES[4];
extern float aiF, mainT0, mainD, mainM, gdx, gdy, gdz, gaX, gaY, gaZ;
extern float seis[480]; extern int seisN;
extern char evLog[4][64]; extern int nLog;
void  sim_quake_reset(void);
void  sim_arm_quake(float M, float atTime);
int   sim_quake_active(void);
float sim_pga(float M);                 /* g, zemin sinifi dahil */

/* ---- dayaniklilik testi */
#define NMAG 9
#define NTRI 6
extern const float MAGS[NMAG];
typedef struct { float broken, joint, drift, collapsed, bColl; int cls, dead, inj; } Trial;
extern Trial TR[NMAG][NTRI];
extern int tactive, tmi, tti, tdone; extern uint64_t tseed;
extern char sumLines[NMAG + 6][100]; extern int nSum;
void sim_test_start(uint64_t seed);
void sim_test_run(double budgetSec, double (*now)(void));
void sim_test_cancel(void);
size_t sim_test_csv(char *buf, size_t cap);

/* ---- yardimci */
uint32_t sim_rnd32(void);
float sim_frand(void);
uint64_t sim_mix64(uint64_t z);
#endif
