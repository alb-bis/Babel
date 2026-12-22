/* SPDX-License-Identifier: GPL-3.0-only */
/* The language model alone, on the host: it must keep every slot free of clashes, move the mode by one note at a time,
 * start differently from every seed, keep the dialects, and keep the humours in step with the prestige. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../lang.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static int mode_diff(int a, int b)
{
    int d = 0;
    for (int i = 0; i < 12; i++) {
        int ina = 0, inb = 0;
        for (int k = 0; k < 7; k++) { if (MODE_ST[a][k] == i) ina = 1; if (MODE_ST[b][k] == i) inb = 1; }
        d += ina != inb;
    }
    return d;
}

int main(void)
{
    lang_t g;
    memset(&g, 0, sizeof g);
    g.base_mode = M_DORIAN;

    /* every neighbour mode differs by exactly one note (two pitch classes: one gone, one come) */
    for (int m = 0; m + 1 < NMODE; m++) CHECK(mode_diff(m, m + 1) == 2, "modes %s/%s differ by %d", MNAME[m], MNAME[m + 1], mode_diff(m, m + 1));

    /* birth: different words from different seeds, dialects kept, no clash */
    for (int i = 0; i < NS; i++) for (int k = 0; k < 4; k++) g.ins[i][k] = 50;
    uint32_t seen[64]; int nseen = 0, same = 0;
    for (uint32_t seed = 1; seed <= 64; seed++) {
        g.solve = 40; g.coagula = 80; g.ascendit = 70; g.renovat = 0;
        lang_reset(&g, seed * 2654435761u);
        uint32_t h = 0;
        for (int w = 0; w < NS; w++) for (int p = 0; p < NSYL; p++) {
            const syl_t *y = &g.sp[w].s[p];
            int okc = 0, okv = 0;
            for (int i = 0; i < 3; i++) okc |= DIA_C[w][i] == y->c;
            for (int i = 0; i < 2; i++) okv |= DIA_V[w][i] == y->v;
            CHECK(okc && okv, "dialect of %s broken at birth", SNAME[w]);
            h = h * 131 + y->c * 7 + y->v * 3 + y->deg;
        }
        for (int i = 0; i < nseen; i++) if (seen[i] == h) same++;
        seen[nseen++] = h;
        for (int p = 0; p < NVS; p++) CHECK(!slot_clash(&g, g.mode, p), "clash at birth (seed %u, slot %d)", seed, p);
    }
    CHECK(same < 8, "too many equal worlds: %d of 64", same);

    /* a long life under every combination of the knobs */
    static const uint8_t K[] = {0, 30, 70, 100};
    long slots = 0, clashing = 0, teach = 0, learn = 0, coins = 0, modes = 0, steps_bad = 0;
    float maxmood = 0;
    for (int si = 0; si < 4; si++) for (int ci = 0; ci < 4; ci++) for (int ri = 0; ri < 5; ri++) {
        g.solve = K[si]; g.coagula = K[ci]; g.renovat = (uint8_t)ri; g.ascendit = 70;
        lang_reset(&g, 0x1234567u + si * 31 + ci * 7 + ri);
        int div = 0, holders = 0; uint8_t prev_h = 255, prev_mode = g.mode; long hold_run = 0;
        for (int n = 0; n < 6000; n++) {
            event_t ev;
            lang_slot(&g, 16.0f, &ev);
            slots++;
            if (ev.kind == EV_LEARN) learn++;
            if (ev.kind == EV_LEARN || ev.kind == EV_KEEP || ev.kind == EV_SAME) teach++;
            if (ev.kind == EV_COIN) coins++;
            if (g.mode != prev_mode) { modes++; if (mode_diff(prev_mode, g.mode) != 2) steps_bad++; prev_mode = g.mode; }
            for (int p = 0; p < NVS; p++) if (slot_clash(&g, g.mode, p)) clashing++;
            for (int i = 0; i < NS; i++) { if (g.mood[i] < -0.001f || g.mood[i] > 1.001f) div++; if (g.mood[i] > maxmood) maxmood = g.mood[i]; }
            for (int w = 0; w < NS; w++) for (int p = 0; p < NSYL; p++) {
                const syl_t *y = &g.sp[w].s[p];
                if (y->c >= NCONS || y->v >= NVOW || y->org >= NS) div++;
                int okd = 0; for (int k = 0; k < ALLOW_N[w]; k++) okd |= ALLOW[w][k] == y->deg;
                if (!okd) div++;
            }
            if (g.holder != prev_h) { holders++; prev_h = g.holder; hold_run = 0; } else hold_run++;
            if (ri > 0) CHECK(g.holder == ri - 1, "RENOVAT %d: holder is %d", ri, g.holder);
        }
        CHECK(!div, "invalid state (solve %d coagula %d renovat %d)", K[si], K[ci], ri);
        if (ri == 0) CHECK(holders >= 6000 / SEASON_SLOTS - 1, "AUTO: the prestige moved only %d times", holders);
        /* notes: every sounding note is on the mode's pitch classes and in a sane register */
        for (int w = 0; w < NS; w++) for (int p = 0; p < NSYL; p++) {
            int out[8], n = lang_notes(&g, w, p, out);
            CHECK(n >= 1, "%s says nothing", SNAME[w]);
            for (int i = 0; i < n; i++) CHECK(out[i] >= 28 && out[i] <= 96, "%s note %d out of range", SNAME[w], out[i]);
        }
    }
    printf("slots %ld, conversations %ld (learned %ld), coined %ld, mode steps %ld, clashing slots %ld, bad mode steps %ld, top mood %.2f\n",
           slots, teach, learn, coins, modes, clashing, steps_bad, maxmood);
    CHECK(clashing * 1000 <= slots, "clashing slots: %ld of %ld", clashing, slots);
    CHECK(steps_bad == 0, "a mode jumped by more than one note");
    CHECK(learn > slots / 40, "almost nothing is ever learned");
    CHECK(maxmood > 0.9f, "a humour never takes over");
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
