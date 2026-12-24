/* SPDX-License-Identifier: GPL-3.0-only */
/* BABEL's engine, 22050 Hz: four voices saying their words, one syllable a slot.
 *   SUB    (earth)  a sine with a little growl, one note, gliding;
 *   PAD    (water)  detuned saws in a triad (and its seventh, if nobody objects) through a low-pass;
 *   PIANO  (air)    the C6 of a grand piano, struck in a short figure;
 *   DRONE  (fire)   after frasil's drone (Styves Goupil, MPL-2.0; this is a new, smaller one, written here, not copied): three saws with a
 *                   swaying pulse width, eight partials whose levels drift, and a breath of noise through three resonances.
 * A syllable's consonant sets how a note is struck (soft: it swells, hard: it speaks again), its vowel the colour (the filters),
 * its degree the pitch, in the mode of the moment. SOLVE lengthens the glides, ASCENDIT opens or closes every filter, and the
 * humour that holds the prestige slowly bends the whole sound (mood). */
#include "fastmath.h"
#include "lang.h"
#include "pn_smp.h"
#include "pn_rhodes.h"

#define SR 22050.0f

static lang_t lang = {.solve = 40, .coagula = 80, .ascendit = 70, .renovat = 0, .base_mode = M_DORIAN, .arp = {0, 60, 50, 50}, .lfo = {0, 35, 0, 50},
    .ins = {{50, 100, 0, 50}, {50, 100, 50, 50}, {50, 100, 0, 50}, {50, 100, 50, 50}},
    .env = {{50, 50, 0, 0}, {50, 50, 0, 0}, {50, 50, 0, 0}, {50, 50, 0, 0}}};   /* ENV: ONSET, CODA, STRESS, CADENCE. TALK: the grand, saws and sines in balance, round, a moderate shimmer */
static event_t event;
static volatile uint8_t playing = 1, frozen;
static volatile uint8_t speed = 50;                    /* SELECT: the length of a slot, 8 s (0) .. 4 s (50) .. 2 s (100) */
static volatile uint8_t first_talk;                      /* the intro is over: a syllable moves at once (a learned one, so that it shows) */
static volatile int8_t talk_req = -1;                  /* a key: that voice says a syllable to someone now */
static volatile uint32_t reset_req;                    /* non-zero: a new world from this seed */
static volatile float vu[NS];
static volatile uint32_t slot_no;                      /* slots since PLAY, for the screen */

static const float LEVEL[NS] = {0.58f, 0.16f, 0.20f, 0.63f};   /* PIANO, DRONE, SUB, PAD: set by measure (tests/render.c) */

static uint32_t rnd = 22222u;
static float noise(void) { rnd = rnd * 1664525u + 1013904223u; return (float)(int32_t)rnd * (1.0f / 2147483648.0f); }
static float midi_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) / 12.0f); }
static float wrap1(float p) { return p - fm_floorf(p); }

typedef struct { float lp, bp; } svf_t;
static float svf_lp(svf_t *s, float x, float f, float q)
{
    s->lp += f * s->bp;
    float hp = x - s->lp - q * s->bp;
    s->bp += f * hp;
    s->lp = fm_flush(s->lp); s->bp = fm_flush(s->bp);
    return s->lp;
}
static float svf_bp(svf_t *s, float x, float f, float q) { svf_lp(s, x, f, q); return s->bp; }
static float svf_f(float fc) { fc = fm_clampf(fc, 20.0f, SR * 0.2f); return 2.0f * fm_sin_pi(fc * (1.0f / SR)); }

static float blep(float ph, float dt)
{
    if (ph < dt) { float t = ph / dt; return t + t - t * t - 1.0f; }
    if (ph > 1.0f - dt) { float t = (ph - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static float saw(float ph, float dt) { return 2.0f * ph - 1.0f - blep(ph, dt); }

/* how a consonant strikes a note: the level it starts from in the slot (a hard one speaks again), and how long the swell takes */
static const float C_FLOOR[NCONS] = {0.60f, 0.50f, 0.40f, 0.35f, 0.40f, 0.38f, 0.35f, 0.35f, 0.20f, 0.15f, 0.12f, 0.10f, 0.10f, 0.05f};   /* m n l r v z f s b d g p t k */
static const float C_ATT[NCONS] = {0.45f, 0.25f, 0.12f, 0.10f, 0.20f, 0.18f, 0.22f, 0.30f, 0.04f, 0.025f, 0.018f, 0.014f, 0.012f, 0.006f};      /* seconds */
typedef struct { float e, k; } senv_t;
static void senv_hit(senv_t *s, int c, float len) { s->e = C_FLOOR[c]; s->k = 1.0f / (C_ATT[c] * len * SR + 1.0f); }
static float senv_next(senv_t *s) { s->e += (1.0f - s->e) * s->k; return s->e; }

/* ENV: each voice's pronunciation (ONSET, CODA, STRESS, CADENCE: lang.env), turned into factors once per slot */
static float onset_s[NS] = {1, 1, 1, 1}, rel_s[NS] = {1, 1, 1, 1}, dn_up = 1.0f, dn_down = 1.0f, dn_str = 1.0f;
static int32_t vwait[NS];
#define PDL_N 10400                                         /* the piano's echo (ECHO): two taps, 0.31 s and 0.46 s, feeding each other */
static int16_t pdl_b[2][PDL_N]; static int pdl_w; static float pdl_lp[2];
static float env_f(int who, int i, float per) { return fm_exp2f(((float)lang.env[who][i] - 50.0f) * per); }
static float stress_g(int who, int pos) { float st = (float)lang.env[who][2] * 0.01f; return pos == 0 ? 1.0f + 0.45f * st : 1.0f - 0.2f * st; }   /* the first syllable of the word stands out */

/* what the sound as a whole is doing: the glide, the filters' opening, the room, how gritty */
static float glide_k = 0.0005f, cutm = 1.0f, cutm_t = 1.0f, revm = 1.0f, gritv, lvl_sub = 1.0f, lvl_pad = 1.0f;
static float slot_len = 4.0f, pn_gap = 1.25f, pn_vel = 1.0f, pn_soft = 0.0f;
static int pn_count = 3, pn_shift = 0, pn_pat = 0, pn_var = 0, pn_prev = -1, pn_last[NS] = {-1, -1, -1, -1};

static void mood_apply(void)
{
    const float *m = lang.mood;
    float A = lang.ascendit * 0.01f, S = lang.solve * 0.01f;
    cutm_t = fm_clampf((0.3f + 1.4f * A) * (1.0f + 0.5f * m[S_DRONE] + 0.25f * m[S_PIANO] - 0.45f * m[S_SUB] - 0.15f * m[S_PAD]), 0.12f, 2.4f);
    revm = fm_clampf(1.0f + 0.5f * m[S_PAD] + 0.4f * m[S_SUB] - 0.5f * m[S_DRONE], 0.4f, 1.8f);
    gritv = m[S_DRONE];
    lvl_sub = 1.0f + 0.4f * m[S_SUB]; lvl_pad = 1.0f + 0.4f * m[S_PAD];
    glide_k = 1.0f / ((0.04f + 1.8f * S) * SR);
    float base = 16.0f * fm_exp2f(-2.0f * (float)speed * 0.01f);
    slot_len = base * (1.0f - 0.15f * m[S_PIANO] + 0.25f * m[S_PAD]);
    {   /* the piano's figure takes the character of the ruling humour: sanguine bright and quick, choleric dark and driven, melancholic low and slow, phlegmatic a soft arpeggio */
        static const float CNT[NS] = {4.0f, 4.0f, 1.3f, 4.0f}, GAP[NS] = {0.14f, 0.085f, 0.42f, 0.15f}, VL[NS] = {1.15f, 1.2f, 0.75f, 0.6f}, SOFT[NS] = {0.0f, 0.2f, 0.5f, 1.0f}, LOW[NS] = {0.0f, 1.0f, 1.0f, 0.0f};
        float sw = 0.0f, c = 0.0f, g = 0.0f, v = 0.0f, so = 0.0f, lo = 0.0f;
        for (int i = 0; i < NS; i++) { float w = m[i] + 0.1f; sw += w; c += w * CNT[i]; g += w * GAP[i]; v += w * VL[i]; so += w * SOFT[i]; lo += w * LOW[i]; }
        pn_count = fm_clampf(c / sw + 0.5f, 1.0f, 4.0f) >= 4.0f ? 4 : (int)(c / sw + 0.5f); if (pn_count < 1) pn_count = 1;
        pn_pat = 0; for (int i = 1; i < NS; i++) if (m[i] > m[pn_pat]) pn_pat = i;
        if (pn_pat != pn_prev) {                           /* a new humour rules: it plays one of its five figures, never the one it used last time */
            pn_var = pn_last[pn_pat] < 0 ? 0 : (pn_last[pn_pat] + 1 + lr_n(&lang, 4)) % 5;
            pn_last[pn_pat] = pn_var; pn_prev = pn_pat;
        }
        pn_gap = slot_len * g / sw; pn_vel = v / sw; pn_soft = so / sw; pn_shift = pn_level < 2 && lo / sw > 0.5f ? -12 : 0;
    }
}

/* ---- INTONATION: one slow wave, a little out of step for every voice, leaning the pitch, the tone or the pan of each */
static float lfo_ph, lfo_vm[4] = {1.0f, 1.0f, 1.0f, 1.0f}, lfo_tm[4] = {1.0f, 1.0f, 1.0f, 1.0f}, lfo_gl[4] = {1.0f, 1.0f, 1.0f, 1.0f}, lfo_gr[4] = {1.0f, 1.0f, 1.0f, 1.0f};
static volatile float lfo_view;                          /* the wave's phase, for the page to draw */
static uint32_t lfo_n;
static void lfo_run(void)                                /* every 16 samples */
{
    float dep = (float)lang.lfo[2] * 0.01f;
    lfo_ph = wrap1(lfo_ph + 0.1f * fm_exp2f((float)lang.lfo[1] * 0.06f) * (16.0f / SR)); lfo_view = lfo_ph;
    for (int i = 0; i < 4; i++) {
        float l = dep > 0.0f ? fm_sin_turns(wrap1(lfo_ph + (float)i * (float)lang.lfo[3] * 0.0025f)) * dep : 0.0f;
        lfo_vm[i] = lang.lfo[0] == 0 ? 1.0f + 0.0202f * l : 1.0f;                           /* pitch: up to 35 cents either way */
        lfo_tm[i] = lang.lfo[0] == 1 ? fm_exp2f(-3.5f * (0.5f + 0.5f * l)) : 1.0f;          /* tone: from open to muffled */
        float p = lang.lfo[0] == 2 ? l : 0.0f, ap = p < 0.0f ? -p : p;                      /* pan: the voice walks across the room */
        lfo_gl[i] = (1.0f - fm_maxf(p, 0.0f)) * (1.0f + 0.4f * ap); lfo_gr[i] = (1.0f + fm_minf(p, 0.0f)) * (1.0f + 0.4f * ap);
    }
}

/* ---- SUB */
static struct { float ph, f, ft, g, gt, bright; senv_t e; } sb;
static uint16_t dbg_off;                                  /* diagnostic: blocks switched off from the GLO page (bit set = off: 1 piano, 2 drone, 4 sub, 8 pad, 16 fx, 32 reverb, 64 the drone's side saws, 128 its sines, 256 its breath) */

static float sub_next(void)
{
    sb.f += (sb.ft - sb.f) * glide_k;
    sb.ph = wrap1(sb.ph + sb.f * lfo_vm[S_SUB] * (1.0f / SR));
    sb.g += (sb.gt - sb.g) * (sb.gt < sb.g ? 0.0004f * rel_s[S_SUB] : 0.0004f);
    float gr = (float)lang.ins[S_SUB][2] * 0.01f;                                      /* TALK: from a round sine to a little grit */
    float h = fm_clampf(0.04f + 0.30f * sb.bright * cutm + 0.3f * gr, 0.0f, 0.8f);
    float x = fm_sin_turns(sb.ph) + h * fm_sin_turns(wrap1(sb.ph * 2.0f)) + h * 0.5f * fm_sin_turns(wrap1(sb.ph * 3.0f)) + gr * 0.18f * fm_sin_turns(wrap1(sb.ph * 4.0f));
    return fm_tanhf(x * (1.3f + 1.0f * gr)) * senv_next(&sb.e) * sb.g * 0.7f;
}

/* ---- PAD */
static struct { float f[4], ft[4], p[4][2], g[4], gt[4]; svf_t lp; float cut, bright, ff; uint8_t n; senv_t e; } pd;
static float pad_next(void)
{
    float tot = 0.0f, px = ((float)lang.ins[S_PAD][2] - 50.0f) * 0.02f, pw_ = 1.0f + 0.8f * px;   /* TALK: from soft (narrow, dark) to glassy (wide, bright) */
    for (int k = 0; k < 4; k++) {
        pd.f[k] += (pd.ft[k] - pd.f[k]) * glide_k;
        pd.g[k] += (pd.gt[k] - pd.g[k]) * (pd.gt[k] < pd.g[k] ? 0.0004f * rel_s[S_PAD] : 0.0004f);
        if (pd.g[k] < 1e-5f && pd.gt[k] == 0.0f) continue;
        float dt = pd.f[k] * lfo_vm[S_PAD] * (1.0f / SR);
        float d0 = dt * (1.0f - 0.004f * pw_), d1 = dt * (1.0f + 0.0043f * pw_);
        pd.p[k][0] += d0; if (pd.p[k][0] >= 1.0f) pd.p[k][0] -= 1.0f;
        pd.p[k][1] += d1; if (pd.p[k][1] >= 1.0f) pd.p[k][1] -= 1.0f;
        tot += (saw(pd.p[k][0], d0) + saw(pd.p[k][1], d1)) * pd.g[k];
    }
    pd.cut += (pd.bright - pd.cut) * 0.0002f;
    pd.ff = svf_f((350.0f + 1500.0f * pd.cut) * cutm * (1.0f + 0.9f * px));
    float x = svf_lp(&pd.lp, tot, pd.ff, 0.8f);
    return x * senv_next(&pd.e) * 0.06f;
}

/* ---- PIANO: a few notes at a time, each its own place in the stereo field */
#define PN_V 6
static struct { float pos, step, vel, pl, pr; uint32_t age; float att; uint8_t on, snd; } pn[PN_V];   /* snd: 0 the grand, 1 the Rhodes */
#define PQN 40                                            /* the most syllables the piano can sing in one slot */
static struct { int32_t wait; float note, vel; uint8_t pend, row; } pq[PQN];
static volatile int8_t sing_cur = -1;                      /* SINGING page: the step just sung, the steps of the slot, how many rows the chord has, each step's row */
static volatile uint8_t sing_n, sing_len, sing_row[PQN];
static svf_t pn_lpl, pn_lpr;
static float pn_ck = 1.0f;                                  /* CODA: how long the piano's notes trail off */
static void piano_hit(float midi, float vel, int side)
{
    int k = 0;
    for (int i = 0; i < PN_V; i++) { if (!pn[i].on) { k = i; break; } if (pn[i].age > pn[k].age) k = i; }
    float p = 0.5f + (side ? 0.22f : -0.22f);
    pn[k].snd = lang.ins[S_PIANO][2] >= 50; pn[k].att = lang.env[S_PIANO][0] > 50 ? (float)(lang.env[S_PIANO][0] - 50) * 0.04f : 0.0f; pn[k].pos = 0.0f; pn[k].step = fm_exp2f((midi - (lang.ins[S_PIANO][2] >= 50 ? 60.0f : 84.0f)) * (1.0f / 12.0f)); pn[k].vel = vel; pn[k].age = 0; pn[k].on = 1;
    pn[k].pl = fm_sqrtf(1.0f - p); pn[k].pr = fm_sqrtf(p);
}
static void piano_next(float *l, float *r)
{
    float a = 0.0f, b = 0.0f;
    for (int q = 0; q < PQN; q++)
        if (pq[q].pend && --pq[q].wait <= 0) { pq[q].pend = 0; if (sing_n) sing_cur = (int8_t)q; piano_hit(pq[q].note, pq[q].vel, q & 1); }
    for (int i = 0; i < PN_V; i++) {
        if (!pn[i].on) continue;
        int p = (int)pn[i].pos;
        int rh = pn[i].snd;
        if (p >= (rh ? PN2_N : PN_N) - 2) { pn[i].on = 0; continue; }
        float fr = pn[i].pos - (float)p, z = rh ? ((float)PN2_SMP[p] + ((float)PN2_SMP[p + 1] - (float)PN2_SMP[p]) * fr) * (PN2_GAIN / 32768.0f)
                                               : ((float)PN_SMP[p] + ((float)PN_SMP[p + 1] - (float)PN_SMP[p]) * fr) * (1.0f / 32768.0f);
        float t = (float)pn[i].age * (1.0f / SR);
        float g = fm_expf(-t / ((rh ? 2.2f : 1.0f) * pn_ck)) * (t > 0.6f ? fm_maxf(0.0f, 1.0f - (t - 0.6f) / ((rh ? 3.0f : 1.6f) * pn_ck)) : 1.0f);   /* the tail is the room's */
        if (t < pn[i].att) z *= t / pn[i].att;                                       /* ONSET: a slower opening */
        z *= g * pn[i].vel;
        a += z * pn[i].pl; b += z * pn[i].pr;
        pn[i].pos += pn[i].step * lfo_vm[S_PIANO]; pn[i].age++;
        if (g < 1e-4f && t > 0.6f) pn[i].on = 0;
    }
    float f = svf_f(4500.0f * fm_minf(cutm, 1.6f));
    *l = svf_lp(&pn_lpl, a, f, 0.8f) * 0.9f; *r = svf_lp(&pn_lpr, b, f, 0.8f) * 0.9f;
}

/* ---- DRONE: two voices (a note and, if the harmony allows, its fifth), each of three layers */
#define DN_P 8
#define DN_X 6.0f                                       /* seconds a note takes to melt into the next */
typedef struct {
    float f, ft, g, gt, cph[3], pw[3], pwv[3], pph[DN_P], pa[DN_P], pd[DN_P], pc[DN_P], drift[3], det, dxs, pp, pn, bp, bn;
    svf_t lp[2], rb[3]; float ff, bf[3], gm, ga;
    uint32_t n;
} dron_t;
static dron_t dn[4];                                  /* two notes, each in two layers: a new note starts in the idle layer while the old one fades out */
static float dn_rel = 1.0f;                              /* how much faster than usual the notes fade: 4 after STOP */
static uint8_t dn_L[2];
static float dn_ft[2];
static void dn_apply(int v, float f)                   /* the old layer fades out, the idle one fades in with the new note */
{
    dn[v * 2 + dn_L[v]].gt = 0.0f;
    dn_L[v] ^= 1u;
    dron_t *d = &dn[v * 2 + dn_L[v]];
    dn_ft[v] = f;
    if (f > 0.0f) { d->ft = d->f = f; d->g = 0.0f; d->gt = (v ? 0.7f : 1.0f) * dn_str; } else d->gt = 0.0f;
}
static senv_t dn_e;
static float dn_bright, dn_cut;
static float dron_next(int v, float *out_l, float *out_r)
{
    dron_t *d = &dn[v];
    d->f = d->ft;                                                                     /* no glide: sliding through other pitches would meet the other voices in dissonance */
    if (d->gt > 0.0f) { d->gm = d->gt; d->g += dn_up / (DN_X * SR); if (d->g > 1.0f) d->g = 1.0f; }   /* the layer's own ramp, 0..1, the same length both ways: */
    else { d->g -= dn_rel * dn_down / (DN_X * SR); if (d->g < 0.0f) d->g = 0.0f; }
    if (d->gt == 0.0f && d->g <= 0.0f) return 0.0f;
    if (!(d->n & 15u)) d->ga = d->gm * fm_sin_turns(d->g * 0.25f);                      /* a quarter sine in, a quarter cosine out: two notes cross at constant power */
    float dt = d->f * lfo_vm[S_DRONE] * (1.0f / SR);
    if (!(d->n & 15u)) d->det = (0.0032f + 0.0035f * gritv) * (1.0f + 0.4f * d->drift[0]);   /* the side saws' detune, a fraction of the pitch: slow, so updated every 16 samples */
    float det = d->det;
    float ch = 0.0f;
    static const float SW[3] = {0.21f, 0.29f, 0.37f}, SIDE[3] = {0.0f, -1.0f, 1.0f};
    int fade = d->gt == 0.0f;                                                           /* a layer on its way out is drawn cheaply: the centre saw and the sines, no breath */
    if (!(d->n & 15u)) for (int j = 0; j < 3; j++) { d->pw[j] = wrap1(d->pw[j] + SW[j] * (16.0f / SR)); d->pwv[j] = 0.5f + 0.18f * fm_sin_turns(d->pw[j]); }   /* the pulse width sways slowly: updated every 16 samples */
    for (int j = 0; j < (fade || (dbg_off & 64u) ? 1 : 3); j++) {
        float dj = dt * (1.0f + SIDE[j] * det);
        d->cph[j] += dj; if (d->cph[j] >= 1.0f) d->cph[j] -= 1.0f;
        float p2 = d->cph[j] + d->pwv[j]; if (p2 >= 1.0f) p2 -= 1.0f;
        ch += 2.0f * (d->cph[j] - p2) - blep(d->cph[j], dj) + blep(p2, dj);      /* two saws a pulse width apart: the straight parts cancel to a constant */
    }
    if (fade) ch *= 2.2f;                                                               /* a layer on its way out keeps one saw, made louder to stand for the three */
    if (dbg_off & 64u) ch *= 1.0f;
    if (!(d->n++ & 15u)) {
        float ce = fm_clampf(dn_cut * cutm, 0.0f, 1.0f), hc = 1.0f + 39.0f * ce * ce;
        d->dxs = (50.0f - (float)lang.ins[S_DRONE][2]) * 0.02f;
        d->ff = svf_f(fm_clampf(d->f * hc, 60.0f, 9000.0f)); d->bf[0] = svf_f(d->f * 4.0f); d->bf[1] = svf_f(d->f * 6.02f); d->bf[2] = svf_f(d->f * 9.96f); }   /* the breath's resonances at half the rate: twice the step */
    float dx = d->dxs;                           /* TALK: from rough saws (-1 at the right) to pure sines (+1 at the left) */
    ch = svf_lp(&d->lp[0], ch, d->ff, 1.2f) * 0.20f * (1.0f - 0.8f * dx);
    if (!(d->n & 4095u)) {
        for (int k = 0; k < DN_P; k++) {
            d->pd[k] += (-d->pd[k] * 0.2f + 0.45f * noise()); d->pd[k] = fm_clampf(d->pd[k], -1.0f, 1.0f);
            d->pa[k] = fm_exp2f(-(0.6f + 1.6f * (1.0f - fm_clampf(dn_cut * cutm * 0.7f, 0.0f, 1.0f))) * fm_log2f((float)(k + 1))) * (k & 1 ? 0.7f : 1.0f) * 0.17f;
        }
        for (int k = 0; k < DN_P; k++) d->pc[k] = d->pa[k] * (1.0f + 0.6f * d->pd[k]);       /* each partial's level, the product kept for the 4096 samples it holds */
        d->drift[0] = fm_clampf(d->drift[0] * 0.8f + 0.5f * noise(), -1.0f, 1.0f);
    }
    float pa, br = 0.0f;
    if (d->n & 1u) {                                                                    /* the partials and the breath are dark and slow: they run at half the rate, and the odd samples are the mean of two */
        pa = d->pn; br = d->bn;
    } else {
        d->pp = d->pn; d->bp = d->bn;
        float pq = 0.0f;                                                                /* partials: the harmonics of one phase (one sine, one cosine and a recurrence), each level drifting by itself */
        d->pph[0] = wrap1(d->pph[0] + d->f * lfo_vm[S_DRONE] * (2.0f / SR));
        {   float s0 = 0.0f, s1 = fm_sin_turns(d->pph[0]), c2 = 2.0f * fm_sin_turns(d->pph[0] + 0.25f);
            int kmax = (int)(5000.0f / d->f); if (kmax > DN_P) kmax = DN_P;
            if (dbg_off & 128u) kmax = 0;
            for (int k = 0; k < kmax; k++) {
                pq += s1 * d->pc[k];
                float s2 = c2 * s1 - s0; s0 = s1; s1 = s2;
            }
        }
        d->pn = pq;
        float bq = 0.0f;
        if (!fade && !(dbg_off & 256u)) {                                               /* breath: noise through three resonances */
            float nz = noise() * 0.3f;
            bq = svf_bp(&d->rb[0], nz, d->bf[0], 0.05f) + 0.8f * svf_bp(&d->rb[1], nz, d->bf[1], 0.05f)
                     + 0.5f * svf_bp(&d->rb[2], nz, d->bf[2], 0.05f);
            bq *= (0.55f + 0.7f * gritv) * 0.22f;
        }
        d->bn = bq;
        pa = 0.5f * (d->pp + d->pn); br = 0.5f * (d->bp + d->bn);
    }
    float x = (ch + pa * (1.0f + 0.8f * dx) + br) * d->ga;
    static const float PL[2] = {0.84852814f, 0.52915026f}, PR[2] = {0.52915026f, 0.84852814f};   /* sqrt(1-pan), sqrt(pan) for pan 0.28 and 0.72 */
    *out_l += x * PL[v >> 1]; *out_r += x * PR[v >> 1];
    return x;
}

/* ---- the effects and the room (fx.h, echo.h, from Sunnn). A sixteenth is an eighth of a slot; a bar is two slots. */
static float s16(void) { return slot_len * SR * 0.125f; }
#include "fx.h"
#include "echo.h"
static int drone_layers(void) { int n = 0; for (int v = 0; v < 4; v++) n += dn[v].g > 0.0f || dn[v].gt > 0.0f; return n; }
static void fx_clear(void)
{
    memset(ch_a, 0, sizeof ch_a); memset(ch_b, 0, sizeof ch_b); memset(fl_a, 0, sizeof fl_a); memset(fl_b, 0, sizeof fl_b);
    memset(rb_a, 0, sizeof rb_a); memset(rb_b, 0, sizeof rb_b);
    memset(fxs, 0, sizeof fxs); memset(fxg, 0, sizeof fxg); memset(fx_rv, 0, sizeof fx_rv); memset(fx_dl, 0, sizeof fx_dl); memset(fx_dr, 0, sizeof fx_dr);
    memset(fx_live, 0, sizeof fx_live);
    dub_clear(); for (int q = 0; q < PDL_N; q++) pdl_b[0][q] = pdl_b[1][q] = 0; pdl_lp[0] = pdl_lp[1] = 0.0f;
    memset(bd_l, 0, sizeof bd_l); memset(bd_r, 0, sizeof bd_r); bd_d = 0.0f; memset(bd_f, 0, sizeof bd_f);
    memset(rvi_b, 0, sizeof rvi_b); memset(rve_b, 0, sizeof rve_b);
    memset(rvt_a, 0, sizeof rvt_a); memset(rvt_b, 0, sizeof rvt_b); memset(rvt_c, 0, sizeof rvt_c); memset(rvt_d, 0, sizeof rvt_d);
    memset(rvu_a, 0, sizeof rvu_a); memset(rvu_b, 0, sizeof rvu_b); memset(rvu_c, 0, sizeof rvu_c); memset(rvu_d, 0, sizeof rvu_d);
    memset(rv_buf, 0, sizeof rv_buf); memset(rv_lp, 0, sizeof rv_lp);
    rv_lpa = rv_lpb = rv_tka = rv_tkb = 0.0f;
}

/* STOP: every voice is let go (the piano's notes die by themselves, the drone melts away in a second or two); the room's tails ring out */
static void engine_release(void)
{
    sb.gt = 0.0f; for (int i = 0; i < NS; i++) vwait[i] = 0;
    for (int k = 0; k < 4; k++) pd.gt[k] = 0.0f;
    for (int v = 0; v < 4; v++) dn[v].gt = 0.0f;
    dn_ft[0] = dn_ft[1] = 0.0f;
    for (int q = 0; q < PQN; q++) pq[q].pend = 0;
    dn_rel = 4.0f;
}

static void engine_silence(void)
{
    dn_rel = 1.0f; for (int i = 0; i < NS; i++) vwait[i] = 0;
    sb.gt = 0.0f; sb.g = 0.0f; pd.n = 0;
    for (int k = 0; k < 4; k++) { pd.gt[k] = 0.0f; pd.g[k] = 0.0f; }
    for (int v = 0; v < 4; v++) { dn[v].gt = 0.0f; dn[v].g = 0.0f; } dn_ft[0] = dn_ft[1] = 0.0f;
    for (int i = 0; i < PN_V; i++) pn[i].on = 0;
    for (int q = 0; q < PQN; q++) pq[q].pend = 0;
    fx_clear();
}

/* ---- the clock: a slot is one syllable */
static float slot_left, fx_phase;
static uint32_t rv_blk;
static int started;
static void snd_sub(void)
{
    int pos = (int)(lang.slot % NSYL), n, notes[8];
    const speaker_t *sp = lang.sp;
    if (!sp[S_SUB].muted && (n = lang_notes(&lang, S_SUB, pos, notes)) > 0) {
        const syl_t *y = &sp[S_SUB].s[pos];
        sb.ft = midi_hz((float)notes[0]); if (sb.f < 1.0f) sb.f = sb.ft;
        sb.gt = 1.0f * lvl_sub * stress_g(S_SUB, pos); sb.bright = (float)y->v * 0.25f; senv_hit(&sb.e, y->c, 1.4f * onset_s[S_SUB]); vu[S_SUB] = 1.0f;
    } else sb.gt = 0.0f;
}
static void snd_pad(void)
{
    int pos = (int)(lang.slot % NSYL), n, notes[8];
    const speaker_t *sp = lang.sp;
    if (!sp[S_PAD].muted && (n = lang_notes(&lang, S_PAD, pos, notes)) > 0) {
        const syl_t *y = &sp[S_PAD].s[pos];
        for (int k = 0; k < 4; k++) {
            if (k < n) { pd.ft[k] = midi_hz((float)notes[k]); if (pd.f[k] < 1.0f) pd.f[k] = pd.ft[k]; pd.gt[k] = (k == 3 ? 0.55f : 1.0f) * lvl_pad * stress_g(S_PAD, pos); }
            else pd.gt[k] = 0.0f;
        }
        pd.bright = (float)y->v * 0.25f; senv_hit(&pd.e, y->c, 2.0f * onset_s[S_PAD]); vu[S_PAD] = 1.0f;
    } else for (int k = 0; k < 4; k++) pd.gt[k] = 0.0f;
}
static void snd_drone(void)
{
    int pos = (int)(lang.slot % NSYL), n, notes[8];
    const speaker_t *sp = lang.sp;
    /* DRONE: it changes every other slot and holds its note through the next; a new note comes in beside the old, which fades out (no glide) */
    if (lang.slot % DH == 0) {
        if (!sp[S_DRONE].muted && (n = lang_notes(&lang, S_DRONE, pos, notes)) > 0) {
            const syl_t *y = &sp[S_DRONE].s[(lang.slot / DH) % NSYL];
            dn_str = stress_g(S_DRONE, (int)((lang.slot / DH) % NSYL));
            for (int v = 0; v < 2; v++) {
                float f = v < n ? midi_hz((float)notes[v]) : 0.0f;
                if (f == dn_ft[v] && (f > 0.0f) == (dn[v * 2 + dn_L[v]].gt > 0.0f)) continue;
                dn_apply(v, f);
            }
            dn_bright = (float)y->v * 0.25f;
            vu[S_DRONE] = 1.0f;
        } else { for (int v = 0; v < 4; v++) dn[v].gt = 0.0f; dn_ft[0] = dn_ft[1] = 0.0f; }
    }
}
static void snd_piano(void)
{
    int pos = (int)(lang.slot % NSYL), n, notes[8];
    const speaker_t *sp = lang.sp;
    /* PIANO: a figure of up to four notes, the gap between them from the mood */
    if (!sp[S_PIANO].muted && (n = lang_notes(&lang, S_PIANO, pos, notes)) > 0) {
        /* five related figures per humour: same character, different shape (sanguine bounces, choleric hammers its root, melancholic and phlegmatic climb or fall) */
        static const float VEL[NS][5][4] = {
            {{1.0f, 0.5f, 0.8f, 0.45f}, {1.0f, 0.7f, 0.5f, 0.8f}, {0.8f, 1.0f, 0.5f, 0.7f}, {1.0f, 0.45f, 0.9f, 0.6f}, {0.9f, 0.6f, 0.45f, 1.0f}},
            {{1.0f, 0.6f, 0.95f, 0.55f}, {1.0f, 0.7f, 0.6f, 0.95f}, {1.0f, 0.9f, 0.6f, 0.5f}, {1.0f, 0.6f, 0.9f, 0.8f}, {0.9f, 1.0f, 0.6f, 0.55f}},
            {{0.9f, 0.6f, 0.45f, 0.5f}, {0.9f, 0.5f, 0.7f, 0.4f}, {0.8f, 0.9f, 0.5f, 0.45f}, {0.9f, 0.45f, 0.6f, 0.5f}, {0.9f, 0.7f, 0.5f, 0.4f}},
            {{0.9f, 0.6f, 0.45f, 0.5f}, {0.8f, 0.6f, 0.55f, 0.5f}, {0.9f, 0.55f, 0.5f, 0.45f}, {0.8f, 0.7f, 0.5f, 0.6f}, {0.85f, 0.6f, 0.5f, 0.55f}}};
        static const uint8_t IDX[NS][5][4] = {
            {{0, 1, 2, 1}, {0, 2, 1, 2}, {1, 0, 2, 1}, {0, 1, 0, 2}, {2, 1, 0, 1}},
            {{0, 0, 1, 0}, {0, 0, 0, 1}, {0, 1, 0, 0}, {0, 0, 1, 1}, {1, 0, 0, 0}},
            {{0, 1, 2, 3}, {0, 0, 1, 2}, {1, 0, 2, 1}, {0, 2, 1, 3}, {0, 1, 1, 2}},
            {{0, 1, 2, 3}, {0, 2, 1, 3}, {3, 2, 1, 0}, {0, 1, 2, 1}, {1, 2, 3, 2}}};
        static const float SWG[5] = {0.3f, 0.2f, 0.35f, 0.0f, 0.3f};
        if (lang.arp[0]) {                                    /* SINGING: the word is not played as a figure or a chord but sung, syllable after syllable, over the whole slot */
            for (int q = 0; q < PQN; q++) pq[q].pend = 0;
            int octs = lang.arp[2] < 34 ? 1 : lang.arp[2] < 67 ? 2 : 3, len = n * octs;
            float steps = 10.0f * fm_exp2f((float)lang.arp[1] * 0.02f) * (1.0f + (float)lang.arp[3] * 0.01f * lang.cx);     /* PACE, quickened as the language grows */
            int S = (int)fm_clampf(steps, 4.0f, (float)PQN);
            float gap = slot_len / (float)S;
            int prev = -1;
            sing_n = (uint8_t)S; sing_len = (uint8_t)len; sing_cur = -1;
            for (int k = 0; k < S; k++) {
                int ix;
                if (lang.arp[0] == 1) { ix = lr_n(&lang, len); if (ix == prev) ix = (ix + 1) % len; }     /* BABBLE: out of order */
                else ix = k % len;                                                                         /* CHANT: in order */
                prev = ix;
                float nt = (float)notes[ix % n] + 12.0f * (float)(ix / n); if (nt > 96.0f) nt -= 12.0f;
                pq[k].note = nt; pq[k].row = (uint8_t)ix; sing_row[k] = (uint8_t)ix;
                pq[k].vel = fm_clampf((k % 4 == 0 ? 0.62f : 0.42f) * (0.75f + 0.25f * pn_vel) * stress_g(S_PIANO, pos), 0.1f, 1.0f);
                pq[k].wait = (int32_t)(1 + (float)k * gap * SR); pq[k].pend = 1;
            }
            vu[S_PIANO] = 1.0f; return;
        }
        sing_n = 0;
        if (pn_level >= 2) {                                 /* a rolled chord: the notes together, a hair apart, the low ones a little louder; the more complex the language, the closer together */
            float roll_s = 0.06f * fm_clampf(1.0f - lang.cx / 0.95f, 0.0f, 1.0f);
            for (int q = 0; q < 4; q++) {
                pq[q].pend = 0;
                if (q >= n) continue;
                pq[q].note = (float)notes[q]; if (pq[q].note > 96.0f) pq[q].note -= 12.0f;
                pq[q].vel = fm_clampf((0.62f - 0.07f * (float)q) * (0.75f + 0.25f * pn_vel) * stress_g(S_PIANO, pos), 0.15f, 1.0f);
                pq[q].wait = (int32_t)(1 + (float)q * roll_s * SR); pq[q].pend = 1;
            }
            vu[S_PIANO] = 1.0f;
        } else
        for (int q = 0; q < 4; q++) {
            pq[q].pend = 0;
            if (q >= pn_count) continue;
            int ix = IDX[pn_pat][pn_var][q];
            pq[q].note = (float)notes[ix % n]; if (ix >= n) pq[q].note += 12.0f * (float)(ix / n);
            if (pq[q].note > 96.0f) pq[q].note -= 12.0f;
            if (pn_shift && pq[q].note - 12.0f >= 36.0f) pq[q].note += (float)pn_shift;
            pq[q].vel = fm_clampf((VEL[pn_pat][pn_var][q] * (1.0f - pn_soft) + 0.5f * pn_soft) * pn_vel * stress_g(S_PIANO, pos), 0.1f, 1.0f);
            pq[q].wait = (int32_t)(1 + ((float)q + (pn_pat == S_PIANO && (q & 1) ? SWG[pn_var] : 0.0f)) * pn_gap * SR); pq[q].pend = 1;
        }
        vu[S_PIANO] = 1.0f;
    }
}

static void (*const SND[NS])(void) = {snd_piano, snd_drone, snd_sub, snd_pad};
static void sound_slot(void)
{
    for (int i = 0; i < NS; i++) {
        onset_s[i] = env_f(i, 0, 0.07f); rel_s[i] = 1.0f / env_f(i, 1, 0.07f);
    }
    pn_ck = env_f(S_PIANO, 1, 0.05f);
    dn_up = 1.0f / env_f(S_DRONE, 0, 0.04f); dn_down = 1.0f / env_f(S_DRONE, 1, 0.04f);
    for (int i = 0; i < NS; i++) {
        SND[i]();
    }
    slot_no = lang.slot;
}

static void engine_reset(uint32_t seed)
{
    lang_reset(&lang, seed);
    memset(&event, 0, sizeof event);
    engine_silence();
    memset(&sb, 0, sizeof sb); memset(&pd, 0, sizeof pd); memset(dn, 0, sizeof dn); memset(pn, 0, sizeof pn);
    for (int v = 0; v < 4; v++) { dn[v].pa[0] = 0.17f; for (int k = 0; k < DN_P; k++) dn[v].pc[k] = dn[v].pa[k] = 0.17f / (float)(k + 1); }
    dn_L[0] = dn_L[1] = 0; dn_e.e = 1.0f; dn_e.k = 0.0f;
    mood_apply(); cutm = cutm_t;
    slot_left = 0.0f; started = 0; slot_no = 0;
}

static void engine_frame(float *outl, float *outr)
{
    if (reset_req) { engine_reset(reset_req); reset_req = 0; }
    if (first_talk) { first_talk = 0; if (!frozen) for (int tries = 0; tries < 16; tries++) { lang_talk(&lang, lang.holder, &event); if (event.kind == EV_LEARN) break; } event.at = lang.slot + 100000u; }
    if (talk_req >= 0) { int t = talk_req; talk_req = -1; if (!frozen) lang_talk(&lang, t, &event); }
    if (playing) {
        if (slot_left <= 0.0f) {
            if (started && !frozen) lang_slot(&lang, slot_len, &event);
            else if (started) lang.slot++;
            started = 1;
            mood_apply();
            sound_slot();
            slot_left += slot_len * SR;
        }
        slot_left -= 1.0f;
    }
    for (int i = 0; i < NS; i++) if (vwait[i] > 0 && --vwait[i] == 0) SND[i]();
    cutm += (cutm_t - cutm) * 0.0003f;
    dn_cut += ((0.35f + 0.45f * dn_bright) - dn_cut) * 0.0002f;
    float x[NS], pl, pr, dl = 0.0f, dr = 0.0f;
    x[S_DRONE] = 0.0f;
    if (dbg_off & 1u) pl = pr = 0.0f; else piano_next(&pl, &pr);
    x[S_SUB] = dbg_off & 4u ? 0.0f : sub_next();
    x[S_PAD] = dbg_off & 8u ? 0.0f : pad_next();
    float de = senv_next(&dn_e);
    if (!(dbg_off & 2u)) for (int v = 0; v < 4; v++) dron_next(v, &dl, &dr);
    dl *= de; dr *= de;
    x[S_PIANO] = 0.5f * (pl + pr);
    /* the four voices, each through its own inserts, then the sends: echo, room, and the dub effects */
    float t[NT][2], snd_run = 0.0f, snd_orb = 0.0f, snd_sw = 0.0f, send_d = 0.0f, send_r = 0.0f, dry[NT];
    t[T_PIANO][0] = pl * LEVEL[S_PIANO]; t[T_PIANO][1] = pr * LEVEL[S_PIANO];
    t[T_DRONE][0] = dl * LEVEL[S_DRONE]; t[T_DRONE][1] = dr * LEVEL[S_DRONE];
    t[T_SUB][0] = t[T_SUB][1] = x[S_SUB] * LEVEL[S_SUB];
    t[T_PAD][0] = t[T_PAD][1] = x[S_PAD] * LEVEL[S_PAD];
    if (!(lfo_n++ & 15u)) lfo_run();
    {   static float lp[NT][2];                           /* per voice: LEVEL, and TONE as a one-pole low-pass */
        for (int i = 0; i < NT; i++) {
            float gl = (float)lang.ins[i][0] * 0.02f, a = 1.0f;
            if (lang.ins[i][1] < 99) a = fm_clampf(0.0285f * fm_exp2f((float)lang.ins[i][1] * 0.0663f), 0.002f, 1.0f);   /* ~200 Hz .. open */
            a = fm_clampf(a * lfo_tm[i], 0.002f, 1.0f);
            for (int c = 0; c < 2; c++) {
                t[i][c] *= gl * (c ? lfo_gr[i] : lfo_gl[i]);
                if (a < 1.0f) { lp[i][c] += (t[i][c] - lp[i][c]) * a; t[i][c] = lp[i][c]; } else lp[i][c] = t[i][c];
            }
        }
    }
    for (int i = 0; i < NT; i++) dry[i] = 0.5f * (t[i][0] + t[i][1]);
    {
        float sp = s16();
        fx_phase += 1.0f / (32.0f * sp); if (fx_phase >= 1.0f) fx_phase -= 1.0f;
        float pos = fx_phase, t16 = FRAC(pos * 2.0f) * 16.0f;
        fx_ramp();
        fx_pos2 = pos;
        for (int i = 0; i < NT; i++) {
            float *a = &t[i][0], *b = &t[i][1];
            if ((fx_idle[i] && nf.rise_g[i] == 0.0f) || (dbg_off & 16u)) {
                fx_idle_rec(i, *a, *b);
                float m0 = 0.5f * (*a + *b); send_d += m0 * fx_dl[i]; send_r += m0 * fx_rv[i];
                continue;
            }
            fx_process(i, a, b, t16, sp); rise_process(i, a, b, pos);
            float m = 0.5f * (*a + *b);
            snd_run += m * (float)fx_am[i][AM_RUNAWAY] * 0.018f;
            snd_orb += m * (float)fx_am[i][AM_ORBIT] * 0.03f;
            snd_sw += m * (float)fx_am[i][AM_SWELL] * 0.036f;
            send_d += m * fx_dl[i];
            send_r += m * fx_rv[i];
        }
        float dubl, dubr;
        dub_process(snd_run, snd_orb, snd_sw, sp, pos, (int)(pos * 4.0f), &dubl, &dubr);
        t[T_PAD][0] += dubl * 0.35f; t[T_PAD][1] += dubr * 0.35f;
    }
    if (!(rv_blk++ & 255u)) rv_apply(25.0f * (revm - 1.0f));
    float fl = 0.0f, fr = 0.0f;
    for (int i = 0; i < NS; i++) if (rv_g[i] >= 0.0005f) rv_feed(i, dry[i], &fl, &fr);
    float el = 0.0f, er = 0.0f, ea = 0.0f;
    { float dlm = 0.0f; for (int i = 0; i < NT; i++) dlm = fm_maxf(dlm, fx_dl[i]); if (dlm > 0.002f) ea = 0.55f; }
    repeat_fx(send_d, send_d, ea, &el, &er);
    float rvl, rvr, rb = send_r * 0.05f;
    if (dbg_off & 32u) rvl = rvr = 0.0f; else reverb_hr(rb + fl * 0.17f, rb + fr * 0.17f, &rvl, &rvr);
    {   float cd = (float)lang.env[S_PIANO][3] * 0.01f, fb = 0.25f + 0.4f * cd, x = 0.5f * (t[T_PIANO][0] + t[T_PIANO][1]);
        float yl = (float)pdl_b[0][(pdl_w + PDL_N - 6800) % PDL_N] * (1.0f / 20000.0f), yr = (float)pdl_b[1][(pdl_w + PDL_N - 10200) % PDL_N] * (1.0f / 20000.0f);
        pdl_lp[0] += (yl - pdl_lp[0]) * 0.35f; pdl_lp[1] += (yr - pdl_lp[1]) * 0.35f;
        float wl = fm_clampf(x * 0.7f + fb * pdl_lp[1], -1.5f, 1.5f), wr = fm_clampf(fb * pdl_lp[0], -1.5f, 1.5f);
        pdl_b[0][pdl_w] = (int16_t)(wl * 20000.0f); pdl_b[1][pdl_w] = (int16_t)(wr * 20000.0f);
        if (++pdl_w >= PDL_N) pdl_w = 0;
        t[T_PIANO][0] += cd * 1.1f * yl; t[T_PIANO][1] += cd * 1.1f * yr;
    }
    float l = t[T_PIANO][0] + t[T_DRONE][0] + t[T_SUB][0] + t[T_PAD][0] + rvl * rv_ret + el * 0.9f;
    float r = t[T_PIANO][1] + t[T_DRONE][1] + t[T_SUB][1] + t[T_PAD][1] + rvr * rv_ret + er * 0.9f;
    *outl = fm_tanhf(l * 0.8f);
    *outr = fm_tanhf(r * 0.8f);
}
