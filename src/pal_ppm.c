/* DEPREM LAB - ekransiz test arka ucu: ui.c'yi pencere/GPU olmadan calistirir, kareyi PPM olarak yazar.
 * Girdi tools/ui_test.c tarafindan PalInput olarak dogrudan verilir (pal_poll bos). */
#include "pal.h"
#include "soft.h"
#include <stdio.h>
#include <time.h>

static int ok;
int pal_init(void) { ok = soft_init(1280, 720); return ok; }
void pal_shutdown(void) {}
void pal_poll(PalInput *in) { if (in) *in = (PalInput){0}; }
double pal_time(void) { return (double)clock() / CLOCKS_PER_SEC; }
const char *pal_name(void) { return "ppm-test"; }
const char *pal_pad_debug(void) { return "test arka ucu: gercek kumanda yok"; }
void pal_present(void) {}

int pal_ppm_dump(const char *path) {
    uint32_t *px = soft_pixels();
    FILE *f = fopen(path, "wb");
    if (!f || !px) { if (f) fclose(f); return 0; }
    int w = pal_width(), h = pal_height();
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) { unsigned char c[3] = {(unsigned char)(px[i] >> 16), (unsigned char)(px[i] >> 8), (unsigned char)px[i]}; fwrite(c, 1, 3, f); }
    return fclose(f) == 0;
}
