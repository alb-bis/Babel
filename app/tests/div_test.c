/* SPDX-License-Identifier: GPL-3.0-only */
/* How different the four words stay over hours: they must not melt into one word. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../lang.h"

static float diversity(const lang_t *g)
{
    int d = 0;
    for (int q = 0; q < NSYL; q++) for (int a = 0; a < NS; a++) for (int b = a + 1; b < NS; b++)
        d += g->sp[a].s[q].c != g->sp[b].s[q].c || g->sp[a].s[q].v != g->sp[b].s[q].v;
    return d / (float)(NSYL * 6);
}

int main(void)
{
    static const uint8_t SV[] = {20, 50, 80}, CV[] = {20, 40, 80};
    float worst = 1.0f;
    for (int ri = 0; ri < 5; ri++) for (int si = 0; si < 3; si++) for (int ci = 1; ci < 3; ci++) for (uint32_t seed = 1; seed <= 3; seed++) {
        lang_t g; memset(&g, 0, sizeof g);
        for (int i = 0; i < NS; i++) { g.ins[i][0] = 50; g.ins[i][1] = 100; g.ins[i][2] = 50; g.ins[i][3] = 50; }
        g.solve = SV[si]; g.coagula = CV[ci]; g.ascendit = 70; g.renovat = (uint8_t)ri;
        lang_reset(&g, seed * 2654435761u);
        double sum = 0; int n = 0; float lo = 1; long ch = 0; lang_t pv = g;
        for (long s = 0; s < 3600 / 8 * 4; s++) {          /* four hours at 8 s */
            lang_slot(&g, 8.0f, NULL);
            if (s > 450) for (int v = 0; v < NS; v++) for (int q = 0; q < NSYL; q++) ch += g.sp[v].s[q].c != pv.sp[v].s[q].c || g.sp[v].s[q].v != pv.sp[v].s[q].v;
            pv = g;
            if (s > 450) { float d = diversity(&g); sum += d; n++; if (d < lo) lo = d; }
        }
        if (sum / n < worst) worst = (float)(sum / n);
        printf("holder %d solve %3d coagula %3d seed %u: diversity %.2f, changes per minute %.2f\n", ri, SV[si], CV[ci], seed, sum / n, ch * 7.5 / (n * 1.0) );
    }
    printf("worst mean %.2f\n", worst);
    return 0;
}
