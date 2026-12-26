/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine alone on the host: renders N seconds of a world to a stereo 16-bit WAV and reports its level.
 *   render OUT.wav SECONDS SEED [holder 0..4] [solve] [coagula] [ascendit] [solo mask] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PLAT_POOL
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
#include "../engine.h"
uint32_t plat_ms(void) { return 0; }
int main(int c, char **v)
{
    const char *out = c > 1 ? v[1] : "/tmp/babel.wav";
    float secs = c > 2 ? (float)atof(v[2]) : 30.0f;
    uint32_t seed = c > 3 ? (uint32_t)strtoul(v[3], 0, 0) : 1u;
    if (c > 4) lang.renovat = (uint8_t)atoi(v[4]);
    if (c > 5) lang.solve = (uint8_t)atoi(v[5]);
    if (c > 6) lang.coagula = (uint8_t)atoi(v[6]);
    if (c > 7) lang.ascendit = (uint8_t)atoi(v[7]);
    int solo = c > 8 ? atoi(v[8]) : 15;
    { const char *fa = getenv("FXA"); int t_, r_, d_, l_; if (fa && sscanf(fa, "%d,%d,%d,%d", &t_, &r_, &d_, &l_) == 4) for (int i = 0; i < NT; i++) { fx_am[i][0] = (uint8_t)t_; fx_am[i][1] = (uint8_t)r_; fx_am[i][2] = (uint8_t)d_; fx_am[i][3] = (uint8_t)l_; } }
    { const char *e = getenv("FXMASK"); if (e) for (int i = 0; i < NT; i++) fx_mask[i] = (uint32_t)strtoul(e, 0, 0);
      e = getenv("FXAM"); if (e) for (int i = 0; i < NT; i++) for (int k = 0; k < NAM; k++) fx_am[i][k] = (uint8_t)atoi(e); }
    { const char *dg = getenv("DBGOFF"); if (dg) dbg_off = (uint8_t)atoi(dg); }
    { const char *sn = getenv("PNSND"); if (sn) lang.ins[S_PIANO][2] = (uint8_t)(atoi(sn) ? 100 : 0); }
    { const char *ev = getenv("ENVV"); if (ev) { int a, b, c2, d; if (sscanf(ev, "%d,%d,%d,%d", &a, &b, &c2, &d) == 4) for (int i = 0; i < NS; i++) { lang.env[i][0] = (uint8_t)a; lang.env[i][1] = (uint8_t)b; lang.env[i][2] = (uint8_t)c2; lang.env[i][3] = (uint8_t)d; } } }
    { const char *am = getenv("ARPM"); if (am) lang.arp[0] = (uint8_t)atoi(am); }
    { const char *tp = getenv("TEMP"); int c, m, h, d; if (tp && sscanf(tp, "%d,%d,%d,%d", &c, &m, &h, &d) == 4) { lang.temp[0] = (uint8_t)c; lang.temp[1] = (uint8_t)m; lang.temp[2] = (uint8_t)h; lang.temp[3] = (uint8_t)d; } }
    { const char *lm = getenv("LFOM"); if (lm) { lang.lfo[0] = (uint8_t)atoi(lm); lang.lfo[1] = 45; lang.lfo[2] = 70; lang.lfo[3] = 60; } }
    { const char *sf = getenv("SFAM"); if (sf) { lang.fam = (uint8_t)atoi(sf); if (lang.fam == 2) lang.ins[S_PIANO][2] = 100; } }
    { const char *tv = getenv("TALKV"); if (tv) lang.ins[S_DRONE][2] = (uint8_t)atoi(tv); }
    { const char *jz = getenv("CXSTART"); if (jz) lang_cx_start = (float)atof(jz); }
    { const char *fv = getenv("FIXV"); if (fv) { engine_reset(seed | 1u); for (int i = 0; i < NS; i++) if (atoi(fv) >> i & 1) lang.sp[i].fixed = 1; } else reset_req = seed | 1u; }
    int n = (int)(secs * SR);
    int16_t *buf = malloc((size_t)n * 4);
    double e = 0, pk = 0;
    if (getenv("PNTEST")) {
        for (int m = 53; m <= 80; m += (m < 70 ? 2 : 5)) {
            for (int i = 0; i < PN_V; i++) pn[i].on = 0;
            piano_hit((float)m, 0.78f, 0); double s = 0, s3 = 0; float pk = 0;
            for (int i = 0; i < (int)SR; i++) { float l, rr; piano_next(&l, &rr); s += l * l; if (i < (int)SR / 4) s3 += l * l; if (fabsf(l) > pk) pk = fabsf(l); }
            printf("midi %d  rms1s %.4f  rms250ms %.4f  peak %.3f\n", m, sqrt(s / SR), sqrt(s3 / (SR / 4)), pk);
        }
        return 0;
    }
    float cxa = -1, cxb = 0, cxs = 1; { const char *cv = getenv("CXRAMP"); if (cv) sscanf(cv, "%f,%f,%f", &cxa, &cxb, &cxs); }
    if (getenv("BLOOMD")) bloom_dr = 1;
    { const char *bl = getenv("BLOOM"); if (bl && bl[0] == 'o') bloom_lock = 1; }
    int mseq = getenv("MODESEQ") ? atoi(getenv("MODESEQ")) : 0;
    for (int i = 0; i < n; i++) {
        if (mseq && i % (mseq * (int)SR) == 0) { int k = i / (mseq * (int)SR); if (k < NMODE) { lang.base_mode = lang.mode = (uint8_t)k; fprintf(stderr, "t=%ds base=%s\n", k * mseq, MNAME[k]); } }
        if (mseq && i % (mseq * (int)SR) == (mseq * (int)SR - 1)) fprintf(stderr, "   end of segment: mode=%s\n", MNAME[lang.mode]);
        if (cxa >= 0 && i % 441 == 0) { float t = (float)i / (float)SR / cxs; lang.cx = cxa + (cxb - cxa) * (t > 1.0f ? 1.0f : t); }
        for (int w = 0; w < NS; w++) lang.sp[w].muted = !((solo >> w) & 1);
        float l, r; engine_frame(&l, &r);
        buf[2 * i] = (int16_t)(fmaxf(-1, fminf(1, l)) * 32000); buf[2 * i + 1] = (int16_t)(fmaxf(-1, fminf(1, r)) * 32000);
        e += (double)l * l; if (fabs(l) > pk) pk = fabs(l);
    }
    FILE *f = fopen(out, "wb");
    unsigned char h[44] = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x22,0x56,0,0,0x88,0x58,1,0,4,0,16,0,'d','a','t','a'};
    int sz = n * 4, rr = 36 + sz; memcpy(h + 4, &rr, 4); memcpy(h + 40, &sz, 4);
    fwrite(h, 44, 1, f); fwrite(buf, 4, (size_t)n, f); fclose(f);
    printf("%s: rms %.1f dBFS, peak %.2f, mode %s, mood %.2f %.2f %.2f %.2f\n", out, 20 * log10(sqrt(e / n) + 1e-9), pk, MNAME[lang.mode], lang.mood[0], lang.mood[1], lang.mood[2], lang.mood[3]);
    return 0;
}
