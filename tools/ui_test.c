/* Arayuz testi: ui.c'yi PAL test arka ucuyla, sentetik kumanda girdisiyle surer ve ekran goruntusu (PPM) alir.
 *   ./ui_test <cikti_dizini>                                                                              */
#include "../src/pal.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int pal_ppm_dump(const char *path);

static PalInput pad;
static void frame(unsigned press, unsigned hold, int n) {              /* n kare: ilk karede 'pressed' */
    for (int i = 0; i < n; i++) {
        PalInput in = {0}; in.has_pad = 1; in.down = hold | (i == 0 ? press : 0); in.pressed = i == 0 ? press : 0;
        in.lx = pad.lx; in.ly = pad.ly; in.rx = pad.rx; in.ry = pad.ry;
        game_update(&in, 1.0f / 60.0f); game_render();
    }
}
#define B(x) (1u << (x))
static void tap(unsigned b) { frame(b, b, 1); frame(0, 0, 2); }          /* tek basis */
static char outdir[200];
static void shot(const char *name) { char p[300]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); game_render(); if (!pal_ppm_dump(p)) fprintf(stderr, "yazilamadi: %s\n", p); printf("  [%s] %s\n", name, game_status()); }

int main(int argc, char **argv) {
    snprintf(outdir, sizeof outdir, "%s", argc > 1 ? argv[1] : ".");
    if (!pal_init()) return 1;
    game_init();
    shot("01_bos_arsa");
    /* --- elle insa: araç 'Oda + duvar' (varsayilan), 2x2 oda, 2 kat; sonra insan araci */
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 2; i++) { for (int j = 0; j < 2; j++) { tap(B(PB_CROSS)); tap(B(PB_RIGHT)); } tap(B(PB_DOWN)); for (int j = 0; j < 2; j++) tap(B(PB_LEFT)); }
        tap(B(PB_UP)); tap(B(PB_UP)); tap(B(PB_R2));
        tap(B(PB_CROSS));   /* ayni hucreye ust kat */
        tap(B(PB_RIGHT)); tap(B(PB_CROSS)); tap(B(PB_DOWN)); tap(B(PB_CROSS)); tap(B(PB_LEFT)); tap(B(PB_CROSS));
        tap(B(PB_UP)); tap(B(PB_L2));
        break;
    }
    shot("02_elle_insa");
    tap(B(PB_R1));                                    /* arac: INSAN */
    tap(B(PB_R2));                                    /* kat 1 */
    for (int i = 0; i < 3; i++) tap(B(PB_CROSS));      /* bu oda 4+15=19 kisi */
    tap(B(PB_TRIANGLE));                               /* tum kata uygula */
    for (int i = 0; i < 8; i++) frame(0, 0, 10);       /* yeniden kurulum gecikmesi */
    shot("03_insan_araci");
    /* --- menu: sablon 7 (20 kat gokdelen) */
    tap(B(PB_OPTIONS)); shot("04_menu");
    tap(B(PB_DOWN)); tap(B(PB_CROSS)); shot("05_menu_sablonlar");
    for (int i = 0; i < 6; i++) tap(B(PB_DOWN));
    tap(B(PB_CROSS)); shot("06_gokdelen");
    /* --- sehir */
    tap(B(PB_OPTIONS)); tap(B(PB_DOWN)); tap(B(PB_DOWN)); tap(B(PB_CROSS)); tap(B(PB_DOWN)); tap(B(PB_DOWN)); tap(B(PB_CROSS));
    pad.rx = 0.6f; frame(0, 0, 20); pad.rx = 0; pad.ry = 0.5f; frame(0, 0, 10); pad.ry = 0;
    shot("07_sehir_insa");
    /* --- simulasyon */
    tap(B(PB_TOUCHPAD));
    for (int i = 0; i < 4; i++) tap(B(PB_UP));         /* Mw ~6.9 */
    shot("08_sim_hazir");
    tap(B(PB_CROSS));
    frame(0, 0, 60 * 10); shot("09_sim_deprem_10s");
    frame(0, 0, 60 * 14); shot("10_sim_deprem_24s");
    frame(0, 0, 60 * 25); shot("11_sim_sonrasi");
    /* --- kumanda testi + dayaniklilik testi */
    tap(B(PB_OPTIONS)); for (int i = 0; i < 12; i++) tap(B(PB_DOWN)); tap(B(PB_CROSS)); frame(B(PB_CROSS), B(PB_CROSS) | B(PB_L1), 1); shot("12_kumanda_testi");
    frame(B(PB_CIRCLE), B(PB_CIRCLE) | B(PB_OPTIONS), 2);
    printf("bitti\n");
    return 0;
}
