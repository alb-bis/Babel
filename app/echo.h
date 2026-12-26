/* SPDX-License-Identifier: MPL-2.0 */
/* BABEL's echo and room, taken from Sunnn (the echo after Radiance II by Basic Channel, measured, not copied; the room a plate with
 * a send, a tone, a pre-delay and a pan for each voice). Needs s16() (samples a sixteenth), NS and the fm_* maths. */
/* REPEAT: the dub echo of Submerged (after Radiance II by Basic Channel, measured, not copied): about three sixteenths, each repeat
 * darker, in a band with a bump in the middle, the repeats crossing from side to side. Held in 8 bits (mu-law: the noise follows the
 * level), two lines of 0.74 s, with a wobble of the tape. a: 0..1 */
#define BD_N 16384
static int8_t bd_l[BD_N] PLAT_POOL, bd_r[BD_N] PLAT_POOL;
static int bd_w;
static float bd_d, bd_wob, bd_wob2, bd_f[2][5], bd_tab[256];
static uint8_t bd_tab_ok;
static inline int8_t bd_enc(float x)
{
    float a = fm_clampf(fm_fabsf(x), 0.0f, 1.0f);
    int c = (int)(fm_log2f(1.0f + 255.0f * a) * (127.0f / 8.0f) + 0.5f);
    return (int8_t)(x < 0.0f ? -c : c);
}
static inline float bd_dec(int8_t c) { return bd_tab[(uint8_t)(c + 128)]; }
static float repeat_fx(float xl, float xr, float a, float *ol, float *or_)
{
    if (!bd_tab_ok) {
        for (int i = 0; i < 256; i++) { int c = i - 128; float v = (fm_exp2f((float)(c < 0 ? -c : c) * (8.0f / 127.0f)) - 1.0f) * (1.0f / 255.0f); bd_tab[i] = c < 0 ? -v : v; }
        bd_tab_ok = 1;
    }
    float busy = 0.0f; for (int c = 0; c < 2; c++) busy += fm_fabsf(bd_f[c][1]);
    if (a < 0.002f && busy < 1e-6f) { *ol = *or_ = 0.0f; return 0.0f; }
    float want = fm_clampf(3.06f * s16(), 16.0f, (float)(BD_N - 8));
    if (bd_d == 0.0f) bd_d = want;
    bd_d += fm_clampf(want - bd_d, -0.04f, 0.04f);
    bd_wob += 0.17f / SR; if (bd_wob >= 1.0f) bd_wob -= 1.0f;
    bd_wob2 += 0.43f / SR; if (bd_wob2 >= 1.0f) bd_wob2 -= 1.0f;
    float dd = fm_clampf(bd_d + (0.8f + 5.0f * a) * (fm_sin_turns(bd_wob) + 0.4f * fm_sin_turns(bd_wob2)) * 2.0f, 8.0f, (float)(BD_N - 8));
    int k = (int)dd; float fr = dd - (float)k;
    int i0 = bd_w - k, i1 = i0 - 1;
    if (i0 < 0) i0 += BD_N;
    if (i1 < 0) i1 += BD_N;
    float back[2] = {bd_dec(bd_l[i0]) * (1.0f - fr) + bd_dec(bd_l[i1]) * fr, bd_dec(bd_r[i0]) * (1.0f - fr) + bd_dec(bd_r[i1]) * fr};
    float top = 0.34f + 0.1f * a, voice = 0.4f, fb = 0.28f + 0.6f * a, cr = 0.55f, x[2];
    for (int c = 0; c < 2; c++) {
        float *f = bd_f[c], y = back[c];
        f[0] += top * (y - f[0]);
        f[1] += top * (f[0] - f[1]);
        f[2] += 0.04f * (f[1] - f[2]);
        f[3] += 0.23f * (y - f[3]);
        f[4] += 0.47f * (y - f[4]);
        x[c] = fm_flush((f[1] - f[2]) + voice * (f[4] - f[3]));
    }
    float in = (xl + xr) * 0.5f * a * 1.6f, w0 = in * 0.7f + fb * (x[0] * (1.0f - cr) + x[1] * cr), w1 = in * 0.3f + fb * (x[1] * (1.0f - cr) + x[0] * cr);
    bd_l[bd_w] = bd_enc(fm_tanhf(w0 * 0.7f) * (1.0f / 0.7f));
    bd_r[bd_w] = bd_enc(fm_tanhf(w1 * 0.7f) * (1.0f / 0.7f));
    if (++bd_w >= BD_N) bd_w = 0;
    *ol = back[0] * 1.1f; *or_ = back[1] * 1.1f;
    return (back[0] + back[1]) * 0.5f;
}

/* The room is a plate: each side has its own input diffusion, then a loop of a slowly moving all-pass, a delay, a damping low-pass, an all-pass and
 * another delay, and each loop feeds the other, so the tail is long, dense and wide */
#ifndef RVD
#define RVD 2                                         /* 1: the reverb at half the rate; 2: at a quarter, every line half as long */
#endif
#define RVL_IN {52 / RVD, 39 / RVD, 140 / RVD, 102 / RVD}
#define RVL_T 5
static float rvi_b[2][4][145] PLAT_POOL;
static int rvi_i[2][4];
static float rve_b[1024] PLAT_POOL; static int rve_i;     /* the early reflections: taps of a short line, different for each ear */
static float rvt_a[280] PLAT_POOL, rvt_b[1650] PLAT_POOL, rvt_c[667] PLAT_POOL, rvt_d[1378] PLAT_POOL;
static float rvu_a[370] PLAT_POOL, rvu_b[1562] PLAT_POOL, rvu_c[984] PLAT_POOL, rvu_d[1172] PLAT_POOL;
static float rv_lpa, rv_lpb, rv_tka, rv_tkb, rv_lfo;
static int rv_ia[4], rv_ib[4];
/* EDIT: the reverb. rvp[0..6]: what each instrument sends (SEND, TONE, PRE, PAN), rvp[7]: the room itself (SIZE, DAMP, WIDTH, RETURN); 50 is the
 * reverb as it was (the pad sends 50, the rest 0; TONE 100 is open, PRE 0, PAN 50 the middle) */
#define RVP_DEF {{55, 100, 0, 50}, {22, 100, 0, 50}, {0, 100, 0, 50}, {50, 100, 0, 50}, {50, 50, 50, 50}}
static uint8_t rvp[NS + 1][4] = RVP_DEF;
#ifndef RV_GAIN
#define RV_GAIN 7.2f
#define RV_ER 0.9f
#endif
static float rv_fb = 0.65f, rv_dc = 0.35f, rv_wd = 1.0f, rv_ret = 0.7f;
#define RV_PRE 1324
static int16_t rv_buf[NS][RV_PRE] PLAT_POOL;
static float rv_g[NS], rv_ta[NS], rv_lp[NS], rv_gl[NS], rv_gr[NS]; static int rv_n[NS], rv_w[NS];
static void rv_apply(float mood_size)                                    /* the knobs into the reverb, a block at a time */
{
    float s = fm_clampf((float)rvp[NS][0] + mood_size, 0.0f, 100.0f), dm = (float)rvp[NS][1];
    rv_fb = s <= 50.0f ? 0.34f + s * 0.0074f : 0.71f + (s - 50.0f) * 0.0040f;
    rv_dc = fm_minf(0.97f, 0.55f * fm_exp2f((50.0f - dm) * 0.04f)); for (int q = 1; q < 2 * RVD; q *= 2) rv_dc = 1.0f - (1.0f - rv_dc) * (1.0f - rv_dc);   /* the reverb runs at half the rate */
    rv_wd = (float)rvp[NS][2] * 0.02f; rv_ret = 0.7f * (float)rvp[NS][3] * 0.02f;
    for (int i = 0; i < NS; i++) {
        rv_g[i] = fm_clampf((float)rvp[i][0] * 0.01f * (1.0f + 0.8f * qm_) + 0.2f * qm_, 0.0f, 1.5f);
        float tn = (float)rvp[i][1] * 0.01f; rv_ta[i] = 0.04f + 0.96f * tn * tn;
        rv_n[i] = (int)((float)rvp[i][2] * 0.01f * (float)(RV_PRE - 2));
        float pn = (float)rvp[i][3] * 0.01f; rv_gl[i] = fm_minf(1.0f, 2.0f * (1.0f - pn)); rv_gr[i] = fm_minf(1.0f, 2.0f * pn);
    }
}
static void rv_feed(int i, float x, float *l, float *r)         /* an instrument's share into the reverb's two inputs */
{
    if (rv_g[i] < 0.0005f) return;
    if (rv_ta[i] < 0.999f) { rv_lp[i] += rv_ta[i] * (x - rv_lp[i]); x = rv_lp[i]; }
    if (rv_n[i] > 0) {
        rv_buf[i][rv_w[i]] = (int16_t)clamp((int32_t)(x * 20000.0f), -32767, 32767);
        int p = rv_w[i] - rv_n[i]; if (p < 0) p += RV_PRE;
        if (++rv_w[i] >= RV_PRE) rv_w[i] = 0;
        x = (float)rv_buf[i][p] * (1.0f / 20000.0f);
    }
    x *= rv_g[i]; *l += x * rv_gl[i]; *r += x * rv_gr[i];
}
static inline float rv_tap(const float *b, int n, int idx, int off) { int p = idx - off; if (p < 0) p += n; return b[p]; }
#define RV_AP(buf, n, idx, x, g) ({ float _d = buf[idx], _w = (x) - (g) * _d; buf[idx] = _w; if (++(idx) >= (n)) (idx) = 0; _d + (g) * _w; })
static float rv_ap_mod(float *buf, int n, int *idx, float x, float g, float dly)   /* an all-pass whose delay moves (read between two samples) */
{
    float rp = (float)*idx - dly; if (rp < 0.0f) rp += (float)n;
    int i0 = (int)rp, i1 = i0 + 1 >= n ? 0 : i0 + 1; float fr = rp - (float)i0;
    float d = buf[i0] + fr * (buf[i1] - buf[i0]), w = x + g * d;
    buf[*idx] = w; if (++*idx >= n) *idx = 0;
    return d - g * w;
}
static void reverb(float inl, float inr, float *l, float *r)
{
    static const uint16_t IL[4] = RVL_IN;
    static const float IG[4] = {0.75f, 0.75f, 0.625f, 0.625f};
    static const uint16_t ETL[6] = {56 / RVD, 128 / RVD, 288 / RVD, 405 / RVD, 650 / RVD, 791 / RVD}, ETR[6] = {74 / RVD, 155 / RVD, 341 / RVD, 453 / RVD, 713 / RVD, 870 / RVD};
    static const float EG[6] = {0.9f, -0.8f, 0.62f, -0.5f, 0.38f, -0.3f};
    rve_b[rve_i] = 0.5f * (inl + inr);
    float el = 0.0f, er = 0.0f;
    for (int k = 0; k < 4; k++) { el += EG[k] * rve_b[(rve_i + 1024 / RVD - ETL[k]) & (1024 / RVD - 1)]; er += EG[k] * rve_b[(rve_i + 1024 / RVD - ETR[k]) & (1024 / RVD - 1)]; }
    rve_i = (rve_i + 1) & (1024 / RVD - 1);
    float in2[2] = {inl, inr};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) {
        float *b = rvi_b[s][k]; int *ix = &rvi_i[s][k];
        float d = b[*ix], w = in2[s] - IG[k] * d; b[*ix] = w; if (++*ix >= IL[k]) *ix = 0;
        in2[s] = d + IG[k] * w;
    }
    rv_lfo += 0.0000634f * (float)RVD; if (rv_lfo >= 1.0f) rv_lfo -= 1.0f;   /* about 0.7 Hz */
    static float m1 = 5.0f / RVD, m2 = 5.0f / RVD; static uint8_t mc;
    if (!(++mc & 3)) { m1 = (5.0f + 4.5f * fm_sin_turns(rv_lfo)) / (float)RVD; m2 = (5.0f + 4.5f * fm_sin_turns(rv_lfo + 0.33f)) / (float)RVD; }
    /* left loop: its input plus the right loop's tail */
    float xa = in2[0] + rv_tkb;
    xa = rv_ap_mod(rvt_a, 280 / RVD, &rv_ia[0], xa, -0.7f, m1 + 235.0f / (float)RVD);
    float da = rvt_b[rv_ia[1]]; rvt_b[rv_ia[1]] = xa; if (++rv_ia[1] >= 1650 / RVD) rv_ia[1] = 0;
    rv_lpa += rv_dc * (da - rv_lpa);
    float ya = RV_AP(rvt_c, 667 / RVD, rv_ia[2], rv_lpa * rv_fb, -0.5f);
    float ea = rvt_d[rv_ia[3]]; rvt_d[rv_ia[3]] = ya; if (++rv_ia[3] >= 1378 / RVD) rv_ia[3] = 0;
    rv_tka = ea;
    /* right loop */
    float xb = in2[1] + rv_tka;
    xb = rv_ap_mod(rvu_a, 370 / RVD, &rv_ib[0], xb, -0.7f, m2 + 325.0f / (float)RVD);
    float db = rvu_b[rv_ib[1]]; rvu_b[rv_ib[1]] = xb; if (++rv_ib[1] >= 1562 / RVD) rv_ib[1] = 0;
    rv_lpb += rv_dc * (db - rv_lpb);
    float yb = RV_AP(rvu_c, 984 / RVD, rv_ib[2], rv_lpb * rv_fb, -0.5f);
    float eb = rvu_d[rv_ib[3]]; rvu_d[rv_ib[3]] = yb; if (++rv_ib[3] >= 1172 / RVD) rv_ib[3] = 0;
    rv_tkb = eb;
    /* taps out of both loops, each side from different places */
    #define TP(buf, n, idx, off) rv_tap(buf, n, idx, off)
    float a = 0.8f * (TP(rvt_b, 1650 / RVD, rv_ia[1], 150 / RVD) + TP(rvt_b, 1650 / RVD, rv_ia[1], 1100 / RVD) - TP(rvt_c, 667 / RVD, rv_ia[2], 450 / RVD) + TP(rvt_d, 1378 / RVD, rv_ia[3], 800 / RVD)
                      - TP(rvu_b, 1562 / RVD, rv_ib[1], 750 / RVD) - TP(rvu_d, 1172 / RVD, rv_ib[3], 200 / RVD));
    float b = 0.8f * (TP(rvu_b, 1562 / RVD, rv_ib[1], 200 / RVD) + TP(rvu_b, 1562 / RVD, rv_ib[1], 1000 / RVD) - TP(rvu_c, 984 / RVD, rv_ib[2], 600 / RVD) + TP(rvu_d, 1172 / RVD, rv_ib[3], 550 / RVD)
                      - TP(rvt_b, 1650 / RVD, rv_ia[1], 900 / RVD) - TP(rvt_d, 1378 / RVD, rv_ia[3], 150 / RVD));
    #undef TP
    float m = 0.5f * (a + b), sd = 0.5f * (a - b) * rv_wd;
    *l = (m + sd) * RV_GAIN + el * RV_ER; *r = (m - sd) * RV_GAIN + er * RV_ER;
}

static void reverb_hr(float inl, float inr, float *l, float *r)   /* the reverb at a lower rate: it has no highs to lose, and costs a half (RVD 1) or a quarter (RVD 2) */
{
    static float al, ar, yl, yr, nl, nr, pi[2], po[2][2]; static uint8_t ph;
    const int n = 2 * RVD;                                          /* calls per step of the reverb */
#if RVD > 1
    pi[0] += 0.5f * (inl - pi[0]); pi[1] += 0.5f * (inr - pi[1]);    /* what the low rate cannot hold is taken out first, or it folds back as grit */
    inl = pi[0]; inr = pi[1];
#endif
    al += inl; ar += inr;
    float f = (float)(ph + 1) / (float)n;
    float ol = yl + (nl - yl) * f, orr = yr + (nr - yr) * f;         /* a ramp from the last result to the one before it, a block behind */
#if RVD > 1
    po[0][0] += 0.45f * (ol - po[0][0]); po[0][1] += 0.45f * (po[0][0] - po[0][1]);   /* and the images above the new Nyquist */
    po[1][0] += 0.45f * (orr - po[1][0]); po[1][1] += 0.45f * (po[1][0] - po[1][1]);
    ol = po[0][1]; orr = po[1][1];
#endif
    *l = ol; *r = orr;
    if (++ph >= n) { ph = 0; yl = nl; yr = nr; reverb(al * (1.0f / (float)n), ar * (1.0f / (float)n), &nl, &nr); al = ar = 0.0f; }
}

