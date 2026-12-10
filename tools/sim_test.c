/* Ekransiz cekirdek testi:  ./sim_test frag <sablon 1-8|city0|city1|city2> [yz 0|1] [zemin 0-3]
 *                           ./sim_test perf <sablon|city2>     (adim suresi, alt adim, uyku)
 *                           ./sim_test grav <sablon>           (yercekimi oturmasi) */
#include "../src/sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now(void) { return (double)clock() / CLOCKS_PER_SEC; }
static int load(const char *s) {
    if (!strncmp(s, "city", 4)) { sim_city(s[4] - '0', 4242); return 1; }
    int t = atoi(s); if (t < 1 || t > SIM_TEMPLATES) return 0;
    sim_template(t); return 1;
}
int main(int argc, char **argv) {
    if (argc < 3 || !load(argv[2])) { fprintf(stderr, "kullanim: %s frag|perf|grav <sablon 1-%d|city0..2> [yz] [zemin]\n", argv[0], SIM_TEMPLATES); return 1; }
    if (argc > 3) aiOn = atoi(argv[3]) != 0;
    if (argc > 4) siteClass = atoi(argv[4]) & 3;
    sim_build(getenv("DL_SEED") ? (uint64_t)atoll(getenv("DL_SEED")) : 1); sim_quake_reset();
    printf("eleman %d, panel %d, bina %d, dugum %d, insan %d, alt adim %d%s\n", nb, np, nBld, nUsed, totalPeople, sim_substeps(), sim_limit_hit ? "  [ELEMAN SINIRI DOLDU]" : "");
    if (!strcmp(argv[1], "grav")) {
        double t0 = now();
        for (int i = 0; i < 240; i++) sim_step(STEP);
        float maxSag = 0, top = 0;
        for (int k = 0; k < nUsed; k++) { Node *n = &N[ulist[k]]; if (n->rest.y > top) top = n->rest.y; }
        for (int k = 0; k < nUsed; k++) { Node *n = &N[ulist[k]]; if (n->rest.y > top - 0.1f) { float s = n->rest.y - n->p.y; if (s > maxSag) maxSag = s; } }
        for (int i = 0, shown = 0; i < nb && shown < 8; i++) if (B[i].broken) {
            Beam *b = &B[i]; float cap = (b->fs >= 0 ? b->capT : b->capC) * b->sv;
            printf("  kirik: tur %d malzeme %d kat %d  fs=%.0f N kapasite=%.0f N (sv %.2f)\n", b->kind, b->mat, (int)(N[b->a].rest.y / CELL), b->fs, cap, b->sv); shown++;
        }
        printf("4 sn yercekimi: cati cokmesi %.3f m (yukseklik %.0f m), kirik %d, KE %.5f, sure %.2fs\n", maxSag, top, nBF, respKE, now() - t0);
    } else if (!strcmp(argv[1], "perf")) {
        sim_arm_quake(7.0f, 1.5f);
        double t0 = now(); int steps = 0;
        for (int i = 0; i < 60 * 12; i++) { sim_step(STEP); steps++; }
        double dt = now() - t0;
        printf("12 sn deprem: %.2f sn CPU -> adim basina %.2f ms (60 Hz butcesi 16.7 ms), gercek zaman carpani %.2fx\n", dt, 1000 * dt / steps, 12.0 / dt);
        printf("sonuc: kirik %d/%d, cokan bina %d/%d, hasarli %d, olu~%.0f yarali~%.0f / %d kisi\n", nBF, nFrame, nBldCollapsed, nBld, nBldDamaged, casDead, casInj, totalPeople);
        float slept = -1; for (int i = 0; i < 60 * 120 && slept < 0; i++) { sim_step(STEP); if (sim_asleep()) slept = simT; }
        printf("uykuya gecis: %s%.0f sn\n", slept < 0 ? ">" : "t=", slept < 0 ? simT : slept);
        printf("40 sn sonra uyku: %d (KE %.5f)\n", sim_asleep(), respKE);
    } else {
        double t0 = now();
        sim_test_start(12345);
        while (tactive) sim_test_run(1.0, now);
        for (int i = 0; i < nSum; i++) printf("%s\n", sumLines[i]);
        printf("sure %.1fs\n", now() - t0);
    }
    return 0;
}
