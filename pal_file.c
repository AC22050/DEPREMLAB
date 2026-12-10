/* DEPREM LAB - ortak dosya islemleri (pal_raylib / pal_sdl / pal_ppm kullanir)
 * - Dosya adlarinda yol ayiraci ve ".." reddedilir (yalnizca duz ad).
 * - Yazma: gecici dosyaya yaz + rename (sembolik baglanti saldirisina ve yarim dosyaya karsi).
 * - PS4'te (DL_OPENORBIS / DL_ORBISDEV): /data/deprem-lab/ dizini kullanilir. */
#include "pal.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#if defined(DL_OPENORBIS) || defined(DL_ORBISDEV)
#include <sys/stat.h>
#include <sys/types.h>
#define DL_DATA_DIR "/data/deprem-lab/"
#else
#define DL_DATA_DIR ""
#endif

static int make_path(char *out, size_t cap, const char *name, int tmp) {
    if (!name || !*name || strchr(name, '/') || strchr(name, '\\') || strstr(name, "..")) return 0;
    int w = snprintf(out, cap, "%s%s%s", DL_DATA_DIR, name, tmp ? ".tmp" : "");
    return w > 0 && (size_t)w < cap;
}
int pal_save_file(const char *name, const void *data, size_t n) {
    char path[256], tmp[256];
    if (!make_path(path, sizeof path, name, 0) || !make_path(tmp, sizeof tmp, name, 1) || (!data && n)) return 0;
#if defined(DL_OPENORBIS) || defined(DL_ORBISDEV)
    mkdir("/data/deprem-lab", 0777);
#endif
    remove(tmp);                                           /* eski gecici dosya / sembolik baglanti */
#ifdef _WIN32
    FILE *f = fopen(tmp, "wb");
#else
    FILE *f = fopen(tmp, "wbx");                           /* x: varsa acma (sembolik baglanti dahil) */
#endif
    if (!f) return 0;
    int ok = (n == 0 || fwrite(data, 1, n, f) == n);
    if (fclose(f) != 0) ok = 0;
#ifdef _WIN32
    if (ok) remove(path);
#endif
    if (ok && rename(tmp, path) != 0) ok = 0;
    if (!ok) remove(tmp);
    return ok;
}
int pal_load_file(const char *name, void *buf, size_t cap, size_t *got) {
    char path[256];
    if (got) *got = 0;
    if (!buf || !make_path(path, sizeof path, name, 0)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(buf, 1, cap, f);
    int more = fgetc(f), err = ferror(f);
    fclose(f);
    if (err || more != EOF) return 0;                      /* okuma hatasi ya da tampondan buyuk dosya */
    if (got) *got = n;
    return 1;
}
