/* SPDX-License-Identifier: MPL-2.0 */
/* BABEL's FX page: four gestures, for each voice (or all): TREMOLO, REVERB, DELAY and LOWPASS. They come from Sunnn's FX page (which came from
 * Submerged's and MemCard's); the other sixteen effects and the four dub macros were tried on the device and left out. Each gesture fades in
 * and out, and K1-K4 say how much of it there is. Runs at 22050 Hz. Reverb and delay are sends; with everything off the sound goes through unchanged. */

enum { T_PIANO, T_DRONE, T_SUB, T_PAD, NT };      /* the four voices, in the order of lang.h */
enum { FX_TREMOLO, FX_REVERB, FX_DELAY, FX_LOWPASS, NFX };
enum { AM_TREMOLO, AM_REVERB, AM_DELAY, AM_LOWPASS, NAM };     /* K1-K4: how much of each */

static volatile uint32_t fx_mask[NT];
static volatile uint8_t fx_am[NT][NAM] = {{100, 100, 100, 100}, {100, 100, 100, 100}, {100, 100, 100, 100}, {100, 100, 100, 100}};
static float fxg[NT][NFX];                  /* each gesture fades in and out (no clicks) */
static float fx_rv[NT], fx_dl[NT];

typedef struct { float lp[2], lp2[2], trem; } fxs_t;
static fxs_t fxs[NT];

static float flush(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }

static uint8_t fx_idle[NT], fx_live[NT];     /* fx_live: some gesture on this voice is on or still fading */
static void fx_ramp(void)
{
    static uint32_t n;
    if (n++ & 31u) return;                   /* every 32 samples is enough */
    for (int i = 0; i < NT; i++) {
        uint32_t m = fx_mask[i];
        if (m || fx_live[i]) {                  /* a voice with nothing on it and nothing fading costs nothing here */
            float sum = 0.0f;
            for (int e = 0; e < NFX; e++) { fxg[i][e] = flush(fxg[i][e] + ((float)(m >> e & 1u) - fxg[i][e]) * 0.092f); sum += fxg[i][e]; }
            fx_live[i] = m != 0 || sum > 1e-5f;
            if (!fx_live[i]) for (int e = 0; e < NFX; e++) fxg[i][e] = 0.0f;
        }
        float rv = 3.0f * fxg[i][FX_REVERB] * (float)fx_am[i][AM_REVERB] * 0.01f, dl = 0.7f * fxg[i][FX_DELAY] * (float)fx_am[i][AM_DELAY] * 0.01f;
        fx_rv[i] += (rv - fx_rv[i]) * 0.063f;
        fx_dl[i] = flush(fx_dl[i] + (dl - fx_dl[i]) * 0.092f);
        fx_idle[i] = fxg[i][FX_TREMOLO] + fxg[i][FX_LOWPASS] < 0.001f;
    }
}

/* one stereo sample of voice i: the low-pass, then the tremolo */
static void fx_process(int i, float *l, float *r)
{
    float *g = fxg[i], x[2] = {*l, *r};
    fxs_t *s = &fxs[i];
    float cf = 0.5f - 0.39f * (float)fx_am[i][AM_LOWPASS] * 0.01f;       /* LOWPASS: how closed the door is */
    for (int c = 0; c < 2; c++) {
        s->lp[c] = flush(s->lp[c] + (x[c] - s->lp[c]) * cf);
        s->lp2[c] = flush(s->lp2[c] + (s->lp[c] - s->lp2[c]) * cf);
        x[c] += g[FX_LOWPASS] * (s->lp2[c] - x[c]);
    }
    s->trem += 6.0f / SR; if (s->trem >= 1.0f) s->trem -= 1.0f;           /* TREMOLO: six shakes a second */
    float gate = 1.0f - g[FX_TREMOLO] * (float)fx_am[i][AM_TREMOLO] * 0.01f * (0.45f + 0.45f * fm_sin_turns(s->trem));
    *l = x[0] * gate; *r = x[1] * gate;
}
