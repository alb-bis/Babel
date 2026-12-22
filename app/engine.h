/* SPDX-License-Identifier: GPL-3.0-only */
/* BABEL's engine, 22050 Hz (the sampled hats at 44100): six voices saying their words.
 * The kick, the bass and the hats are Submerged's; the snare and the pad (its organ, SAILING) are Sunnn's 0.5;
 * the lead is the Odyssey voice of Wirfahrn (Nachtfahrt), reduced. A syllable's vowel sets the colour of a hit and its
 * consonant the attack. */
#include "fastmath.h"
#include "lang.h"
#include "hat_smp.h"
#include "snare_smp.h"

#define SR 22050.0f

static lang_t lang = {.mutate = 40, .contact = 80, .memory = 50, .prestige = 50};
static event_t event;
static volatile uint8_t playing = 1, frozen;
static volatile uint8_t bpm = 100;
static volatile uint32_t now_step;                     /* sixteenths since PLAY */
static volatile int8_t teach_req = -1;                 /* a key: that speaker says its word to someone now */
static volatile uint32_t reset_req;                    /* non-zero: a new world from this seed */
static volatile float vu[NS];

static const float LEVEL[NS] = {0.6f, 1.5f, 1.1f, 0.6f, 0.95f, 0.7f};
static const float SEND[NS] = {0.0f, 0.22f, 0.08f, 0.0f, 0.55f, 0.4f};    /* into the room */

static uint32_t rnd = 22222u;
static float noise(void) { rnd = rnd * 1664525u + 1013904223u; return (float)(int32_t)rnd * (1.0f / 2147483648.0f); }
static float midi_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) / 12.0f); }
static int scale(int deg)                              /* degree of D natural minor -> semitones from D */
{
    static const uint8_t K[7] = {0, 2, 3, 5, 7, 8, 10};
    int o = (deg + 70) / 7 - 10;
    return 12 * o + K[deg - 7 * o];
}

typedef struct { float lp, bp; } svf_t;
static float svf_lp(svf_t *s, float x, float f, float q)
{
    s->lp += f * s->bp;
    float hp = x - s->lp - q * s->bp;
    s->bp += f * hp;
    s->lp = fm_flush(s->lp); s->bp = fm_flush(s->bp);
    return s->lp;
}
static float svf_f(float fc) { fc = fm_minf(fc, SR * 0.2f); return 2.0f * fm_sin_pi(fc * (1.0f / SR)); }

/* attack in samples, length and loudness by consonant: m n l t k s */
static const float C_ATT[NCONS] = {0.018f * SR, 0.009f * SR, 0.006f * SR, 1.0f, 1.0f, 0.012f * SR};
static const float C_LEN[NCONS] = {1.25f, 1.0f, 1.5f, 0.6f, 0.85f, 1.1f};
static const float C_AMP[NCONS] = {0.75f, 0.85f, 0.85f, 0.95f, 1.15f, 0.8f};

/* ---- kick (Submerged): a sine with a fast pitch drop, driven */
static struct { float ph, env, t, lp, f, dec, att, drive, open, click, amp; } vk;
static void kick_hit(const syl_t *y)
{
    vk.ph = 0.0f; vk.env = 1.0f; vk.t = 0.0f; vk.att = C_ATT[y->c]; vk.amp = C_AMP[y->c];
    vk.f = 36.0f + 0.30f * 30.0f + (float)(y->v - V_O) * 5.0f;
    float len = 0.45f * C_LEN[y->c];
    vk.dec = 1.0f - 1.0f / (SR * (0.04f + len * len * 0.7f));
    vk.drive = 1.0f + 0.35f * 5.0f + (y->c == C_K ? 2.0f : 0.0f);
    vk.open = 0.2f + 0.09f * (float)y->v;
    vk.click = y->c == C_S || y->c == C_T ? 0.25f : 0.0f;
}
static float kick_next(void)
{
    if (vk.env <= 0.0005f) return 0.0f;
    float f = vk.f * (1.0f + 3.0f * fm_expf(-vk.t / (0.025f * SR)));
    vk.ph += f / SR; if (vk.ph >= 1.0f) vk.ph -= 1.0f;
    float s = fm_tanhf(fm_sin_turns(vk.ph) * vk.env * vk.drive);
    if (vk.t < 90.0f) s += vk.click * noise() * (1.0f - vk.t / 90.0f);
    vk.lp += vk.open * (s - vk.lp);
    vk.env *= vk.dec; vk.t += 1.0f;
    return vk.lp * vk.amp * fm_minf(1.0f, vk.t / vk.att);
}

/* ---- snare (Sunnn 0.5): a sample at 22050 Hz; the vowel is its pitch, the consonant how long it rings */
static float sn_pos = (float)SN_N, sn_g, sn_step, sn_dec, sn_att;
static void snare_hit(const syl_t *y)
{
    sn_pos = 0.0f; sn_g = C_AMP[y->c] * 0.35f / 127.0f;
    sn_step = fm_exp2f((float)(y->v - V_A) * 0.14f);
    sn_dec = y->c == C_T ? 0.9993f : y->c == C_K ? 0.9998f : 1.0f;
    sn_att = y->c <= C_N ? 220.0f : 0.0f;
}
static float snare_next(void)
{
    if (sn_pos >= (float)(SN_N - 1)) return 0.0f;
    int i = (int)sn_pos; float f = sn_pos - (float)i;
    float att = sn_att > 0.0f ? fm_minf(1.0f, sn_pos / sn_att) : 1.0f;
    float s = ((float)SN_SMP[i] + ((float)SN_SMP[i + 1] - (float)SN_SMP[i]) * f) * sn_g * att;
    sn_pos += sn_step; sn_g *= sn_dec;
    return s;
}

/* ---- hats (Submerged): a sample at the output's rate */
static float hs_pos = (float)HAT_N, hs_env, hs_step, hs_dec, hs_att, hs_amp, hs_out[2];
static void hat_hit(const syl_t *y)
{
    hs_pos = 0.0f; hs_env = 1.0f; hs_amp = C_AMP[y->c];
    hs_step = fm_exp2f((float)(y->v - V_A) * 0.16f);
    hs_dec = y->c == C_T ? 0.9988f : y->c == C_K ? 0.99945f : y->c == C_S ? 1.0f : 0.9996f;
    hs_att = y->c <= C_N ? 500.0f : y->c == C_L ? 1000.0f : 0.0f;
}
static void hat_next(void)                             /* two samples at 44100 */
{
    for (int k = 0; k < 2; k++) {
        hs_out[k] = 0.0f;
        if (hs_pos >= (float)(HAT_N - 1)) continue;
        int at = (int)hs_pos;
        float fr = hs_pos - (float)at, a = (float)HAT_SMP[at], b = (float)HAT_SMP[at + 1];
        float att = hs_att > 0.0f ? fm_clampf(hs_pos / hs_att, 0.0f, 1.0f) : 1.0f;
        hs_out[k] = (a + (b - a) * fr) * (1.0f / 32000.0f) * hs_env * att * hs_amp;
        hs_env *= hs_dec; hs_pos += hs_step;
    }
}

/* ---- bass (Submerged): a sine toward a triangle, a second harmonic, a soft clip and a low pass */
static struct { float ph, inc, env, dec, lp, t, att, cut, harm, amp; } vb;
static void bass_hit(const syl_t *y)
{
    vb.inc = midi_hz((float)(38 + scale(y->deg))) / SR;
    float len = 0.45f * C_LEN[y->c];
    vb.dec = 1.0f - 1.0f / (SR * (0.08f + len * len * 1.6f));
    vb.env = 1.0f; vb.t = 0.0f; vb.amp = C_AMP[y->c];
    vb.att = fm_maxf(0.008f * SR, C_ATT[y->c]);
    vb.cut = 0.11f * fm_exp2f((float)(y->v - V_O) * 0.6f);
    vb.harm = 0.15f + 0.09f * (float)y->v;
}
static float bass_next(void)
{
    if (vb.env <= 0.0005f) return 0.0f;
    vb.ph += vb.inc; if (vb.ph >= 1.0f) vb.ph -= 1.0f;
    float a = fm_sin_turns(vb.ph), h = fm_sin_turns(vb.ph * 2.0f >= 1.0f ? vb.ph * 2.0f - 1.0f : vb.ph * 2.0f) * vb.harm;
    vb.lp += fm_clampf(vb.cut, 0.005f, 0.9f) * (fm_tanhf((a + h) * 1.4f) - vb.lp);
    float s = vb.lp * vb.env * fm_minf(1.0f, vb.t / vb.att) * vb.amp;
    vb.env *= vb.dec; vb.t += 1.0f;
    return s;
}

/* ---- pad (Sunnn, the organ): three voices, a chord on the syllable's degree; drawbars 1 2 3 4 and the octave below */
static struct { float ph[2], f, g; } pv[3];
static float pad_gate_left, pad_att, pad_fc = 0.5f, pad_amp, pad_shiver;
static svf_t pad_f;
static void pad_hit(const syl_t *y, float sixteenth)
{
    for (int v = 0; v < 3; v++) pv[v].f = midi_hz((float)(50 + scale(y->deg + 2 * v))) / SR;
    pad_gate_left = sixteenth * 7.0f * fm_minf(C_LEN[y->c], 1.1f);
    pad_att = y->c <= C_N ? 0.00018f : y->c == C_L ? 0.00030f : 0.0015f;
    pad_fc = svf_f(2546.0f * fm_exp2f((float)(y->v - V_A) * 0.55f));
    pad_amp = C_AMP[y->c];
}
static float pad_next(void)
{
    float tg = pad_gate_left > 0.0f ? 1.0f : 0.0f, tot = 0.0f;
    pad_gate_left -= 1.0f;
    pad_shiver += 5.2f / SR; if (pad_shiver >= 1.0f) pad_shiver -= 1.0f;
    float sh = 1.0f + 0.0016f * fm_sin_turns(pad_shiver);
    for (int v = 0; v < 3; v++) {
        pv[v].g += (tg - pv[v].g) * (tg > pv[v].g ? pad_att : 0.00022f);
        if (pv[v].g < 0.0004f) continue;
        pv[v].ph[0] += pv[v].f; if (pv[v].ph[0] >= 1.0f) pv[v].ph[0] -= 1.0f;
        pv[v].ph[1] += 0.5f * pv[v].f; if (pv[v].ph[1] >= 1.0f) pv[v].ph[1] -= 1.0f;
        float p = pv[v].ph[0] * sh, pl = pv[v].ph[1] * sh; pl -= fm_floorf(pl);
        tot += pv[v].g * (1.5f * fm_sin_turns(pl) + 1.2f * fm_sin_turns(p - fm_floorf(p)) + 0.7f * fm_sin_turns(p * 2.0f - fm_floorf(p * 2.0f))
             + 0.45f * fm_sin_turns(p * 3.0f - fm_floorf(p * 3.0f)) + 0.25f * fm_sin_turns(p * 4.0f - fm_floorf(p * 4.0f)));
    }
    return svf_lp(&pad_f, tot * 0.07f, pad_fc, 0.714f) * pad_amp;
}

/* ---- lead (Wirfahrn, Odyssey): a saw and a pulse through two resonant low passes that close as the note goes on */
static struct { float ph, cur, note, env, fenv, vt, vph, gate, att, tone, f, amp, glide; svf_t a, b; uint32_t n; } ld = {.cur = 62, .note = 62};
static void lead_hit(const syl_t *y, float sixteenth)
{
    ld.note = (float)(62 + scale(y->deg));
    ld.gate = sixteenth * 1.6f * C_LEN[y->c];
    ld.glide = y->c == C_L ? 0.01f : 0.2f;
    ld.att = y->c <= C_N ? 0.004f : 0.02f;
    ld.tone = fm_exp2f((float)(y->v - V_A) * 0.55f);
    ld.fenv = 1.0f; ld.vt = 0.0f; ld.amp = C_AMP[y->c];
}
static float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static float saw(float ph, float dt) { return 2.0f * ph - 1.0f - blep(ph, dt); }
static float lead_next(void)
{
    int on = ld.gate > 0.0f;
    ld.gate -= 1.0f;
    if (!on && ld.env < 1e-4f) { ld.env = 0.0f; return 0.0f; }
    ld.cur += (ld.note - ld.cur) * ld.glide * 0.1f;
    if (!(ld.n++ & 15u)) {
        float vd = 0.18f * fm_clampf((ld.vt - 0.4f) * 2.5f, 0.0f, 1.0f);
        float hz = midi_hz(ld.cur + vd * fm_sin_turns(ld.vph));
        ld.f = svf_f(hz * (3.0f + 6.0f * ld.fenv) * ld.tone);
        ld.vt += 16.0f / SR; ld.vph += 16.0f * 5.5f / SR; if (ld.vph >= 1.0f) ld.vph -= 1.0f;
        ld.fenv *= 0.97f;
    }
    float dt = midi_hz(ld.cur) / SR, ph2 = ld.ph + 0.35f; if (ph2 >= 1.0f) ph2 -= 1.0f;
    float x = 0.6f * saw(ld.ph, dt) + 0.4f * (saw(ld.ph, dt) - saw(ph2, dt));
    ld.ph += dt; if (ld.ph >= 1.0f) ld.ph -= 1.0f;
    x = svf_lp(&ld.a, x, ld.f, 1.1f);
    x = svf_lp(&ld.b, x, ld.f, 1.4f);
    ld.env += ((on ? 1.0f : 0.0f) - ld.env) * (on ? ld.att : 0.0006f);
    return x * ld.env * ld.amp * 0.5f;
}

/* ---- the room: four combs and two all-passes */
static float cmb[4][1800] PLAT_POOL, apb[2][342] PLAT_POOL;
static float cmb_lp[4];
static int ci[6];
static void room(float x, float *l, float *r)
{
    static const uint16_t CL[6] = {1116, 1291, 1493, 1777, 341, 113};
    float c[4];
    for (int k = 0; k < 4; k++) {
        float y = cmb[k][ci[k]];
        cmb_lp[k] = fm_flush(cmb_lp[k] + 0.45f * (y - cmb_lp[k]));
        cmb[k][ci[k]] = x + cmb_lp[k] * 0.82f;
        if (++ci[k] >= CL[k]) ci[k] = 0;
        c[k] = y;
    }
    float o[2] = {c[0] + c[2], c[1] + c[3]};
    for (int k = 0; k < 2; k++) {
        float y = apb[k][ci[4 + k]], w = o[k] + 0.5f * y;
        apb[k][ci[4 + k]] = fm_flush(w);
        if (++ci[4 + k] >= CL[4 + k]) ci[4 + k] = 0;
        o[k] = y - 0.5f * w;
    }
    *l = o[0]; *r = o[1];
}

static void engine_silence(void)
{
    vk.env = 0.0f; vb.env = 0.0f; ld.env = 0.0f; ld.gate = 0.0f; sn_pos = (float)SN_N; hs_pos = (float)HAT_N; pad_gate_left = 0.0f;
    for (int v = 0; v < 3; v++) pv[v].g = 0.0f;
    memset(cmb, 0, sizeof cmb); memset(apb, 0, sizeof apb);
}

/* ---- the clock */
static float step_left;
static uint32_t step_count;
static void on_step(uint32_t s)
{
    int st = (int)(s % 16u);
    float six = SR * 15.0f / (float)bpm;
    now_step = s;
    if (st == 0 && s && !frozen) lang_bar(&lang, &event);
    for (int i = 0; i < NS; i++) {
        speaker_t *p = &lang.sp[i];
        if (p->muted) continue;
        word_t *w = &p->w[p->cur];
        for (int k = 0; k < w->n; k++) {
            if (w->s[k].step != st) continue;
            const syl_t *y = &w->s[k];
            vu[i] = 1.0f;
            if (i == S_KICK) kick_hit(y);
            else if (i == S_SNARE) snare_hit(y);
            else if (i == S_HATS) hat_hit(y);
            else if (i == S_BASS) bass_hit(y);
            else if (i == S_PAD) pad_hit(y, six);
            else lead_hit(y, six);
        }
    }
}

static void engine_reset(uint32_t seed)
{
    lang_reset(&lang, seed);
    memset(&event, 0, sizeof event);
    step_count = 0; step_left = 0.0f; now_step = 0;
}

static void engine_frame(float *outl, float *outr)    /* one sample at 22050; hs_out holds the hats' two at 44100 */
{
    if (reset_req) { engine_reset(reset_req); reset_req = 0; }
    if (teach_req >= 0) {
        int from = teach_req, to = pick_listener(&lang, from);
        teach_req = -1;
        if (to >= 0 && !frozen) teach(&lang, from, to, &event);
    }
    if (playing) {
        if (step_left <= 0.0f) { step_left += SR * 15.0f / (float)bpm; on_step(step_count++); }
        step_left -= 1.0f;
    }
    float x[NS];
    x[S_KICK] = kick_next(); x[S_SNARE] = snare_next(); x[S_BASS] = bass_next(); x[S_PAD] = pad_next() * 1.6f; x[S_LEAD] = lead_next();
    x[S_HATS] = 0.0f;
    hat_next();
    float dry = 0.0f, send = 0.0f;
    for (int i = 0; i < NS; i++) {
        float s = x[i] * LEVEL[i];
        dry += s; send += s * SEND[i];
    }
    hs_out[0] *= LEVEL[S_HATS]; hs_out[1] *= LEVEL[S_HATS];
    send += 0.5f * (hs_out[0] + hs_out[1]) * SEND[S_HATS];
    float l, r;
    room(send * 0.12f, &l, &r);
    *outl = fm_tanhf((dry + l) * 0.8f);
    *outr = fm_tanhf((dry + r) * 0.8f);
}
