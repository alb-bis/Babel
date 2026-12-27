/* SPDX-License-Identifier: GPL-3.0-only */
/* BABEL: four voices that teach each other their words, on the wheel of the four humours. The screen and the panel.
 * Pages: HOME (the wheel), FX (the effects of Sunnn's page, one voice at a time or all), EDIT (the room: what each voice sends). */
#include "engine.h"
#include "jost.h"

#define SAVE_MAGIC 0x42424C44u           /* "BBLD" */
typedef struct {
    uint32_t magic;
    uint8_t speed, pad[3];
    uint8_t fx_am[NT][NAM];
    uint8_t rvp[NS + 1][4];
    lang_t lang;
} save_t;
static save_t save;
static uint32_t boots;

#define NHELP 4u                                                     /* pages of the guide, before the diagnostic */
enum { PG_HOME, PG_FX, PG_EDIT, PG_INS, PG_GLO, PG_ENV, PG_SING, PG_TOWER, PG_LFO };
#define FX_TAP 250u
#define FX_CLEAR NFX
#define FX_ALL NT
static struct {
    char msg[40];
    uint32_t msg_until, keys, btn, frame, fx_lat[NT], fx_held, fx_before, fx_t[NFX];
    uint8_t page, fx_to, ins, env, glo_cur, dirty, help;
} ui;

static void temp_turn(int i, int d);
static uint32_t tw_out, home_in;                         /* the tower fading out after the second SEQ, then the home fading in */
static uint32_t intro_last, intro_acc; static uint8_t intro_on = 1;
#define INTRO_SKIP() do { if (intro_acc > 1500u) intro_on = 0; } while (0)   /* a key held at power-on does not cut it short; knobs do not stop it at all (an unsteady pot at boot did) */   /* the intro plays once, from power-on, until a key is touched */
static uint32_t env_ms; static uint8_t env_k = 0xFF;      /* ENV: the card whose knob was just turned explains itself for a while */
static uint32_t k4_ms, pre_ms;
static uint8_t hum[4] = {25, 25, 25, 25};                 /* the share of each humour (always 100 in all); K1 drone, K2 piano, K3 pad, K4 sub turn theirs up */
static float hdw[4] = {25, 25, 25, 25};                   /* what the shares have slowly become: the language follows this, not the knobs */
static int8_t hdom = -1; static uint32_t hdom_ms;
static const uint8_t HKN[4] = {S_DRONE, S_PIANO, S_PAD, S_SUB};
static const char *const HTEMP[NS] = {"SANGUINE", "CHOLERIC", "MELANCHOLIC", "PHLEGMATIC"};
static void bal_turn(uint8_t *t, int i, int d);
 static uint8_t k4_h = 0xFF, pre_h = 0xFF;      /* the humour that K4 just chose: its tile lights up */

void app_say(const char *a, const char *b)
{
    int i = 0;
    for (int k = 0; k < 2; k++) {
        const char *s = k ? b : a;
        if (k && s && *s && i < 38) ui.msg[i++] = ' ';
        while (s && *s && i < 39) ui.msg[i++] = *s++;
    }
    ui.msg[i] = 0;
    ui.msg_until = plat_ms() + 1500u;
}

/* ------------------------------------------------------------------ audio --- */
static float hold_l, hold_r, prev_l, prev_r;
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float g = (float)master_q12 / 4096.0f * 8300000.0f;
    for (uint32_t i = 0; i < n; i += 2) {
        prev_l = hold_l; prev_r = hold_r;
        engine_frame(&hold_l, &hold_r);
        lr[2 * i] = (int32_t)((prev_l + hold_l) * 0.5f * g);
        lr[2 * i + 1] = (int32_t)((prev_r + hold_r) * 0.5f * g);
        lr[2 * i + 2] = (int32_t)(hold_l * g);
        lr[2 * i + 3] = (int32_t)(hold_r * g);
    }
}

void app_panic(void) { playing = 0; engine_silence(); }

/* ------------------------------------------------------------------ state --- */
static int save_ok(void)
{
    if (save.magic != SAVE_MAGIC || save.speed > 100) return 0;
    const lang_t *g = &save.lang;
    if (g->solve > 100 || g->coagula > 100 || g->ascendit > 100 || g->renovat > 4 || g->fam > 9 || g->key > 11 || g->base_mode >= NMODE || g->mode >= NMODE) return 0;
    for (int i = 0; i < NT; i++) for (int k = 0; k < NAM; k++) if (save.fx_am[i][k] > 100) return 0;
    for (int i = 0; i <= NS; i++) for (int k = 0; k < 4; k++) if (save.rvp[i][k] > 100) return 0;
    for (int i = 0; i < NS; i++) for (int k = 0; k < 4; k++) if (g->ins[i][k] > 100) return 0;
    for (int i = 0; i < NS; i++)
        for (int k = 0; k < NSYL; k++) {
            const syl_t *y = &g->sp[i].s[k];
            int ok = 0;
            for (int j = 0; j < ALLOW_N[i]; j++) ok |= ALLOW[i][j] == y->deg;
            if (y->c >= NCONS || y->v >= NVOW || y->org >= NS || !ok) return 0;
        }
    return 1;
}

/* a seed that differs at every start: the chip's counters and noise, the pot, and a count of starts kept in the store */
static uint32_t make_seed(void)
{
    uint32_t h = 2166136261u, v[6] = {plat_ticks24(), (uint32_t)plat_battery(), plat_master(), plat_ms(), boots, 0};
    const uint8_t *uid = plat_chip_uid();
    if (uid) for (int i = 0; i < 16; i++) v[5] = v[5] * 31u + uid[i];
    for (int i = 0; i < 6; i++) { h ^= v[i]; h *= 16777619u; h ^= h >> 15; }
    return h | 1u;
}

void app_init(void)
{
    if (plat_store_load(OBJ_PANEL, &boots, sizeof boots) != (int)sizeof boots) boots = 0;
    boots++;
    plat_store_save(OBJ_PANEL, &boots, sizeof boots);
    ui.fx_to = FX_ALL;
    if (plat_store_load(OBJ_SETTINGS, &save, sizeof save) == (int)sizeof save && save_ok()) {
        speed = save.speed;
        for (int i = 0; i < NT; i++) for (int k = 0; k < NAM; k++) fx_am[i][k] = save.fx_am[i][k];
        memcpy(rvp, save.rvp, sizeof rvp);
        engine_reset(make_seed());
        lang = save.lang;                                /* a world that was saved comes back as it was */
        mood_apply(); cutm = cutm_t;
    } else
        engine_reset(make_seed());
}

/* ------------------------------------------------------------------ panel --- */
static const uint8_t WHITE[16] = PLAT_WHITE_KEYS;
static const uint8_t BLACK[11] = PLAT_BLACK_KEYS;

static void knob(uint8_t *v, int d) { if (d) *v = (uint8_t)clamp((int32_t)*v + d * 2, 0, 100); }

/* the FX page: a tap latches, a hold is momentary, the last key clears. The targets: the four voices, or ALL */
static void fx_send(void)
{
    for (int i = 0; i < NT; i++) fx_mask[i] = ui.fx_lat[i] | (ui.fx_to == i || ui.fx_to == FX_ALL ? ui.fx_held : 0u);
}
static uint32_t fx_shown(void)
{
    if (ui.fx_to < NT) return ui.fx_lat[ui.fx_to] | ui.fx_held;
    uint32_t all = ~0u;
    for (int i = 0; i < NT; i++) all &= ui.fx_lat[i];
    return all | ui.fx_held;
}
static void fx_keys(uint32_t keys)
{
    uint32_t down = keys & ~ui.keys, up = ui.keys & ~keys;
    for (int k = 0; k < NFX; k++) {
        uint32_t b = 1u << k;
        if (down & b) {
            ui.fx_before = (ui.fx_before & ~b) | (fx_shown() & b);
            ui.fx_t[k] = plat_ms();
            ui.fx_held |= b;
        }
        if (up & ui.fx_held & b) {
            ui.fx_held &= ~b;
            if (plat_ms() - ui.fx_t[k] < FX_TAP)
                for (int i = 0; i < NT; i++)
                    if (ui.fx_to == i || ui.fx_to == FX_ALL) ui.fx_lat[i] = ui.fx_before & b ? ui.fx_lat[i] & ~b : ui.fx_lat[i] | b;
        }
    }
    if (down >> FX_CLEAR & 1u)
        for (int i = 0; i < NT; i++) if (ui.fx_to == i || ui.fx_to == FX_ALL) ui.fx_lat[i] = 0;
    fx_send();
}

static const char *const ELNAME[NS] = {"AIR", "FIRE", "EARTH", "WATER"};
static uint32_t glo_peak, glo_dmax, glo_dsum, glo_dn, glo_davg, glo_t, glo_hn;
static uint8_t glo_hist[80];

static void page(int p)
{
    if (ui.page == PG_FX && p != PG_FX) { ui.fx_held = 0; fx_send(); }
    if (p != PG_TOWER) tw_out = 0;
    ui.page = (uint8_t)p;
}

static void rule_follow(void)                           /* the shares ease slowly; the humour that leads them rules, and only clearly (a hand's breadth ahead) takes over */
{
    static uint32_t last; uint32_t now = plat_ms(), dt = now - last; last = now; if (dt > 200u) dt = 200u;
    float k = (float)dt * (1.0f / 5000.0f), mx = 0, mn = 100; int c = 0;
    for (int i = 0; i < 4; i++) { hdw[i] += ((float)hum[i] - hdw[i]) * k; if (hdw[i] > hdw[c]) c = i; if (hdw[i] > mx) mx = hdw[i]; if (hdw[i] < mn) mn = hdw[i]; }
    if (mx - mn < 6.0f) { if (hdom >= 0) { hdom = -1; hdom_ms = now; } if (lang.renovat) lang.renovat = 0; return; }
    if (hdom < 0 || (c != hdom && hdw[c] > hdw[hdom] + 3.0f)) { hdom = (int8_t)c; hdom_ms = now; }
    if (lang.renovat != (uint8_t)(hdom + 1)) lang.renovat = (uint8_t)(hdom + 1);
}

static void input(void)
{
    rule_follow();
    uint32_t btn = plat_buttons(), keys = plat_keys(), down = btn & ~ui.btn, kdown = keys & ~ui.keys;
    if (down | kdown) INTRO_SKIP();
    if (down >> B_FX & 1u) page(ui.page == PG_FX ? PG_HOME : PG_FX);
    if (down >> B_EDIT & 1u) page(ui.page == PG_EDIT ? PG_HOME : PG_EDIT);
    if (down >> B_HOME & 1u) page(PG_HOME);
    if (down >> B_SEQ & 1u) { if (ui.page != PG_TOWER) page(PG_TOWER); else if (!tw_out) tw_out = plat_ms() | 1u; }   /* SEQ shows the tower and asks; pressed again the tower and its words fade, and the languages are scattered: a new world, with new words, fading in */
    if (down >> B_SEL & 1u) page(ui.page == PG_INS ? PG_HOME : PG_INS);
    if (down >> B_ENV & 1u) page(ui.page == PG_ENV ? PG_HOME : PG_ENV);
    if (down >> B_LFO & 1u) page(ui.page == PG_LFO ? PG_HOME : PG_LFO);
    if (down >> B_ARP & 1u) { if (ui.page != PG_SING) page(PG_SING); }   /* ARP opens SINGING; pressed there it goes round: off, babble, chant */
    if (down >> B_GLO & 1u) {                                          /* GLO: a short guide, page by page; the last page is the diagnostic; then out */
        if (ui.page != PG_GLO) { ui.help = 0; page(PG_GLO); glo_peak = 0; glo_dmax = 0; }
        else if (ui.help < NHELP) ui.help++;
        else page(PG_HOME);
    }
    if (down >> B_OCTUP & 1u || down >> B_OCTDN & 1u) {      /* OCT+ and OCT-: a fifth up and a fifth down, round the circle of fifths */
        static const char *const PCN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        lang.key = (uint8_t)((lang.key + (down >> B_OCTUP & 1u ? 1 : 11)) % 12);
        app_say("KEY", PCN[(ROOT_PC + key_semis(&lang) + 12) % 12]);
    }
    if (down >> B_PLAY & 1u) {
        playing = !playing;
        if (playing) { slot_left = 0.0f; started = 0; dn_rel = 1.0f; } else engine_release();
        app_say(playing ? "PLAY" : "STOP", "");
    }
    if (down >> B_REC & 1u) { frozen = !frozen; app_say(frozen ? "LANGUAGE FROZEN" : "LANGUAGE ALIVE", ""); }
    if (down >> B_SAVE & 1u) {
        save.magic = SAVE_MAGIC; save.speed = speed; save.lang = lang;
        for (int i = 0; i < NT; i++) for (int k = 0; k < NAM; k++) save.fx_am[i][k] = fx_am[i][k];
        memcpy(save.rvp, rvp, sizeof rvp);
        app_say(plat_store_save(OBJ_SETTINGS, &save, sizeof save) ? "SAVE FAILED" : "SAVED", "");
    }
    if (ui.page == PG_FX) fx_keys(keys);
    else                                                              /* everywhere else all the keys play the piano, F3 up to G5, in the key of the piece */
        for (int k = 0; k < NKEYS; k++)
            if (kdown >> k & 1u) piano_hit((float)(53 + k + key_semis(&lang)), 0.78f, k & 1);
    ui.btn = btn; ui.keys = keys;

    int e;
    for (int i = 0; i < 4; i++) {
        if (!(e = plat_enc(EN_K1 + i))) continue;
        if (ui.page == PG_GLO && ui.help == NHELP) { if (i == 0) { dbg_off ^= (uint16_t)(1u << ui.glo_cur); glo_peak = 0; glo_dmax = 0; } }
        else if (ui.page == PG_FX) {
            for (int t = 0; t < NT; t++) if (ui.fx_to == t || ui.fx_to == FX_ALL) fx_am[t][i] = (uint8_t)clamp((int32_t)fx_am[t][i] + 2 * e, 0, 100);
        } else if (ui.page == PG_EDIT) temp_turn(i, 2 * e);
        else if (ui.page == PG_LFO) { if (i < 3) lang.lfo[i + 1] = (uint8_t)clamp((int32_t)lang.lfo[i + 1] + 2 * e, 0, 100); }
        else if (ui.page == PG_SING) { if (i < 3) lang.arp[i + 1] = (uint8_t)clamp((int32_t)lang.arp[i + 1] + 2 * e, 0, 100); }
        else if (ui.page == PG_ENV) { lang.env[ui.env][i] = (uint8_t)clamp((int32_t)lang.env[ui.env][i] + 2 * e, 0, 100); env_k = (uint8_t)i; env_ms = plat_ms(); }
        else if (ui.page == PG_INS) lang.ins[ui.ins][i] = ui.ins == S_PIANO && i == 2 ? (uint8_t)(e > 0 ? 100 : 0) : (uint8_t)clamp((int32_t)lang.ins[ui.ins][i] + 2 * e, 0, 100);   /* the piano's TALK is a switch: grand or Rhodes */
        else { bal_turn(hum, HKN[i], 2 * e); app_say(SNAME[HKN[i]], e > 0 ? "RISES" : "FADES"); }
    }
    if ((e = plat_enc(EN_SELECT))) {
        if (ui.page == PG_FX) { ui.fx_to = (uint8_t)((ui.fx_to + NT + 1 + (e > 0 ? 1 : -1)) % (NT + 1)); fx_send(); }
        else if (ui.page == PG_GLO && ui.help == NHELP) ui.glo_cur = (uint8_t)((ui.glo_cur + 7 + (e > 0 ? 1 : 6)) % 7);
        else if (ui.page == PG_INS) ui.ins = (uint8_t)((ui.ins + NS + (e > 0 ? 1 : -1)) % NS);
        else if (ui.page == PG_ENV) ui.env = (uint8_t)((ui.env + NS + (e > 0 ? 1 : -1)) % NS);
        else if (ui.page == PG_LFO) lang.lfo[0] = (uint8_t)((lang.lfo[0] + 3 + (e > 0 ? 1 : -1)) % 3);
        else if (ui.page == PG_SING) lang.arp[0] = (uint8_t)((lang.arp[0] + 3 + (e > 0 ? 1 : -1)) % 3);
        else if (ui.page == PG_EDIT) { }
        else speed = (uint8_t)clamp((int32_t)speed + e * 2, 0, 100);
    }
    if ((e = plat_enc(EN_ALGO)) && ui.page == PG_HOME) {
        lang.base_mode = (uint8_t)clamp((int32_t)lang.base_mode + (e > 0 ? 1 : -1), 0, NMODE - 1);
        app_say("HOME MODE", MNAME[lang.base_mode]);
    }
    if ((e = plat_enc(EN_PRESET)) && ui.page == PG_HOME) {          /* PRESET: the next or previous sound family for the drone, the pad and the sub, with its own default effects */
        static const char *const FNAME[10] = {"SAW", "ORGAN", "GLASS", "BREATH", "WOOD", "CHOIR", "TIDE", "BRASS", "PULSE", "STRING"};
        static const uint8_t PFX[10][4] = {{100, 100, 100, 100}, {45, 100, 55, 100}, {30, 90, 100, 70}, {70, 100, 45, 100}, {60, 80, 70, 100}, {90, 100, 50, 80}, {100, 100, 90, 60}, {35, 60, 50, 55}, {85, 55, 100, 100}, {70, 100, 60, 65}};   /* tremolo, reverb, delay, low-pass */
        lang.fam = (uint8_t)((lang.fam + 10 + (e > 0 ? 1 : 9)) % 10);
        for (int t = 0; t < NT; t++) for (int k = 0; k < NAM; k++) fx_am[t][k] = PFX[lang.fam][k];
        lang.ins[S_PIANO][2] = lang.fam == 2 ? 100 : 0;                  /* GLASS takes the Rhodes */
        app_say("PRESET", FNAME[lang.fam]);
    }
}

/* ----------------------------------------------------------------- screen --- */
#define GROUND RGB(232, 226, 210)
#define INK    RGB(36, 36, 30)
#define SOFT   RGB(104, 104, 98)
#define DIM    RGB(188, 182, 166)
#define BAR    RGB(206, 200, 182)
#define RUST   RGB(176, 72, 40)
#define REDX   RGB(168, 58, 44)
#define SPALE  RGB(50, 140, 96)
static const uint16_t SCOL[NS] = {RGB(196, 84, 112), RGB(156, 138, 30), RGB(30, 142, 136), RGB(124, 92, 190)};

#define CX 120
#define CY 110
#define R_OUT 77
#define R_IN 72
#define CELL 50                                  /* half a diagonal of one of the four rhombi */

static int band_o;
static int fade_k;                                       /* 0..256: how far everything drawn is dimmed toward the ground (the intro brings the home in under it) */
static uint16_t mixc(uint16_t a, uint16_t b, int k);
static uint16_t fd(uint16_t c) { return fade_k ? mixc(c, GROUND, fade_k) : c; }
static void txt(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y + band_o, f, s, fd(c)); }
static void box(int x, int y, int w, int h, uint16_t c) { cv_rect(x, y + band_o, w, h, fd(c)); }
static int tw(const char *s) { return text_w(&FONT_XS, s); }

static uint16_t mixc(uint16_t a, uint16_t b, int k)      /* k 0..256: a to b */
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((ar + (br - ar) * k / 256) << 11) | ((ag + (bg - ag) * k / 256) << 5) | (ab + (bb - ab) * k / 256));
}

/* a pixel of colour c at coverage a (0..255) over what is there; x, y in screen rows (the band is taken off here) */
static void blend(int x, int y, uint16_t c, int a)
{
    y += band_o;
    if (a <= 0 || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h) return;
    uint16_t *p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    *p = swap16(mixc(swap16(*p), fd(c), a > 255 ? 256 : a));
}

static void num(char *d, uint32_t v)
{
    char t[11]; int n = 0;
    do t[n++] = (char)('0' + v % 10u); while ((v /= 10u) && n < 10);
    while (n) *d++ = t[--n];
    *d = 0;
}
static void cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void syllable(const syl_t *y, char *o) { o[0] = CONS_CH[y->c]; o[1] = VOW_CH[y->v]; o[2] = 0; }

/* letter-spaced text: the pen moves `gap` pixels more after each letter */
static int spaced_w(const char *s, int gap) { int w = 0; for (; *s; s++) { char t[2] = {*s, 0}; w += tw(t) + gap; } return w - gap; }
static void spaced(int x, int y, const char *s, uint16_t c, int gap)
{
    for (; *s; s++) { char t[2] = {*s, 0}; txt(x, y, &FONT_XS, t, c); x += tw(t) + gap; }
}
static void spaced_c(int cx, int y, const char *s, uint16_t c, int gap) { spaced(cx - spaced_w(s, gap) / 2, y, s, c, gap); }

/* a thin anti-aliased circle */
static void ring_arc(int r, uint16_t c, int alpha)
{
    for (int y = CY - r - 1; y <= CY + r + 1; y++) {
        int yy = y + band_o;
        if (yy < 0 || yy >= (int)cv_h) continue;
        for (int x = CX - r - 1; x <= CX + r + 1; x++) {
            float dx = (float)(x - CX), dy = (float)(y - CY), d = fm_sqrtf(dx * dx + dy * dy) - (float)r;
            float a = 1.0f - (d < 0.0f ? -d : d);
            if (a > 0.0f) blend(x, y, c, (int)(a * (float)alpha));
        }
    }
}

/* an anti-aliased line (Wu) */
static void aline(float x0, float y0, float x1, float y1, uint16_t c)
{
    int steep = fm_fabsf(y1 - y0) > fm_fabsf(x1 - x0);
    if (steep) { float t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    float dx = x1 - x0, g = dx < 0.001f ? 1.0f : (y1 - y0) / dx, y = y0;
    for (int x = (int)(x0 + 0.5f); x <= (int)(x1 + 0.5f); x++, y += g) {
        int yi = (int)fm_floorf(y), f = (int)((y - fm_floorf(y)) * 255.0f);
        if (steep) { blend(yi, x, c, 255 - f); blend(yi + 1, x, c, f); }
        else { blend(x, yi, c, 255 - f); blend(x, yi + 1, c, f); }
    }
}

/* a rhombus (|dx| + |dy| <= a), filled, with its outline */
static void rhombus(int cx, int cy, int a, uint16_t fill, uint16_t edge)
{
    for (int dy = -a; dy <= a; dy++) {
        int h = a - (dy < 0 ? -dy : dy);
        box(cx - h, cy + dy, 2 * h + 1, 1, fill);
    }
    float fa = (float)a;
    aline((float)cx - fa, (float)cy, (float)cx, (float)cy - fa, edge); aline((float)cx, (float)cy - fa, (float)cx + fa, (float)cy, edge);
    aline((float)cx + fa, (float)cy, (float)cx, (float)cy + fa, edge); aline((float)cx, (float)cy + fa, (float)cx - fa, (float)cy, edge);
}

/* the holder's part of the band: a sector of the ring, thicker as its humour takes over */
static void sector(int s, float mood, uint16_t c)
{
    float out = (float)R_OUT + 8.0f * mood;
    static const int cxs[NS] = {0, -1, 0, 1}, cys[NS] = {-1, 0, 1, 0};     /* PIANO top, DRONE left, SUB bottom, PAD right */
    for (int y = CY - R_OUT - 9; y <= CY + R_OUT + 9; y++) {
        int yy = y + band_o;
        if (yy < 0 || yy >= (int)cv_h) continue;
        for (int x = CX - R_OUT - 9; x <= CX + R_OUT + 9; x++) {
            float dx = (float)(x - CX), dy = (float)(y - CY), d = fm_sqrtf(dx * dx + dy * dy);
            if (d < (float)R_IN - 0.5f || d > out + 0.5f || d < 1.0f) continue;
            float cosang = (dx * (float)cxs[s] + dy * (float)cys[s]) / d;           /* within about 50 degrees of its side */
            if (cosang < 0.64f) continue;
            float a = fm_minf(1.0f, fm_minf(d - ((float)R_IN - 0.5f), out + 0.5f - d));
            blend(x, y, c, (int)(a * 255.0f));
        }
    }
}

/* a letter turned to lie along the ring: its alpha is drawn once upright in a corner, then read back turned. `cw`: the text runs clockwise, its
 * tops out; otherwise counter-clockwise, its tops in. */
#define SC_X 224
static void glyph_at(char ch, float px, float py, float rx, float ry, float ux, float uy, float sc, uint16_t c)
{
    uint8_t al[16][16];
    uint16_t sv[16][16];
    char t[2] = {ch, 0};
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) sv[y][x] = cv_px[(uint32_t)y * cv_w + (uint32_t)(SC_X + x)];     /* what the corner holds, put back below */
    cv_rect(SC_X, 0, 16, 16, C_BLACK);
    cv_text(SC_X + 3, 0, &FONT_XS, t, C_WHITE);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        al[y][x] = (uint8_t)(((swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)(SC_X + x)]) >> 5) & 63u) * 255u / 63u);
        cv_px[(uint32_t)y * cv_w + (uint32_t)(SC_X + x)] = sv[y][x];
    }
    const float gx = 7.0f, gy = 7.0f, r = 9.0f * sc + 1.0f, is = 1.0f / sc;
    for (int y = (int)(py - r); y <= (int)(py + r); y++)
        for (int x = (int)(px - r); x <= (int)(px + r); x++) {
            float dx = (float)x + 0.5f - px, dy = (float)y + 0.5f - py;
            float u = gx + (dx * rx + dy * ry) * is, v = gy - (dx * ux + dy * uy) * is;
            if (u < 0.0f || v < 0.0f || u >= 15.0f || v >= 15.0f) continue;
            int iu = (int)u, iv = (int)v; float fu = u - (float)iu, fv = v - (float)iv;
            float a = ((float)al[iv][iu] * (1 - fu) + (float)al[iv][iu + 1] * fu) * (1 - fv) + ((float)al[iv + 1][iu] * (1 - fu) + (float)al[iv + 1][iu + 1] * fu) * fv;
            blend(x, y, c, (int)a);
        }
}
/* small straight text, centred on cx */
static void small_c(int cx, int cy, const char *s, uint16_t c, float sc)
{
    float tot = 0.0f, gap = 1.0f;
    for (const char *p = s; *p; p++) { char t[2] = {*p, 0}; tot += (float)tw(t) * sc + gap; }
    float x = (float)cx - (tot - gap) * 0.5f;
    for (; *s; s++) {
        char t[2] = {*s, 0};
        float w = (float)tw(t) * sc;
        glyph_at(*s, x + w * 0.5f, (float)cy, 1.0f, 0.0f, 0.0f, -1.0f, sc, c);
        x += w + gap;
    }
}


static uint32_t chg_t[NS][NSYL];          /* when each syllable last changed (ms), to flash it */
static uint8_t seen[NS][NSYL][2];
static uint32_t glow_at = 0xFFFFFFFFu, glow_ms;
static uint32_t last_draw;
static uint8_t glow_from, glow_to, glow_pos, glow_c, glow_v, glow_kind;
static int swx[NS][NSYL], swy[NS];

static void event_text(char *t)
{
    t[0] = 0;
    char s[3] = {CONS_CH[event.c], VOW_CH[event.v], 0};
    switch (event.kind) {
    case EV_LEARN: cat(t, SNAME[event.to]); cat(t, event.mis ? " mishears " : " learns "); cat(t, s); cat(t, " from "); cat(t, SNAME[event.from]); break;
    case EV_KEEP: cat(t, SNAME[event.to]); cat(t, " keeps its own, not "); cat(t, s); break;
    case EV_SAME: cat(t, SNAME[event.to]); cat(t, " and "); cat(t, SNAME[event.from]); cat(t, " agree on "); cat(t, s); break;
    case EV_COIN: cat(t, SNAME[event.from]); cat(t, " coins "); cat(t, s); break;
    case EV_MODE: cat(t, "the mode turns to "); cat(t, MNAME[event.mode]); break;
    case EV_QUIET: cat(t, "quiet"); break;
    default: cat(t, "four voices, four dialects"); break;
    }
}


static void side_name(int x, int y, const char *s, uint16_t c, int al) { int w = spaced_w(s, 1); spaced(al == 0 ? x - w / 2 : al < 0 ? x : x - w, y, s, c, 1); }
static void small_l(int x, int cy, const char *s, uint16_t c, float sc)
{
    float tot = -1.0f;
    for (const char *p = s; *p; p++) { char t[2] = {*p, 0}; tot += (float)tw(t) * sc + 1.0f; }
    small_c(x + (int)(tot * 0.5f), cy, s, c, sc);
}

static void paint_home(void)
{
    char t[64];
    uint32_t now = plat_ms();
    {                                                      /* a faint glow of the ruling humour's colour spreading from the diamond */
        int dom = 0; for (int q = 1; q < NS; q++) if (lang.mood[q] > lang.mood[dom]) dom = q;
        for (int k = 1; k <= 3; k++) {                        /* three lines, so that they stay inside the screen */
            float a = (float)(2 * CELL + 3 * k), cx = CX, cy = CY;
            uint16_t c = mixc(GROUND, SCOL[dom], (int)(lang.mood[dom] * (256.0f - 60.0f * (float)k)));
            aline(cx - a, cy, cx, cy - a, c); aline(cx, cy - a, cx + a, cy, c); aline(cx + a, cy, cx, cy + a, c); aline(cx, cy + a, cx - a, cy, c);
        }
    }
    spaced(8, 3, "BABEL", INK, 2);
    {   int dom = 0; for (int q = 1; q < NS; q++) if (lang.mood[q] > lang.mood[dom]) dom = q;   /* the mode's name, under the title, in the colour of the humour that leads */
        txt(8, 15, &FONT_XS, MNAME[emode(&lang, lang.mode, 0)], mixc(SOFT, SCOL[dom], (int)(lang.mood[dom] * 230.0f)));
    }
    {   int lv = plat_battery(), usb = lv == 4, n = usb ? 3 : lv < 0 ? 0 : lv > 3 ? 3 : lv;      /* the battery: teal full, ochre two, rose one; ink on USB */
        uint16_t c = usb ? INK : SCOL[n == 3 ? 2 : n == 2 ? 1 : 0];
        box(205, 3, 27, 8, SOFT); box(206, 4, 25, 6, GROUND);
        for (int i = 0; i < n; i++) box(207 + 8 * i, 5, 7, 4, c);
    }
    if (frozen) spaced(160, 3, "FROZEN", RUST, 1);
    static const int CXS[NS] = {0, -CELL, 0, CELL}, CYS[NS] = {-CELL, 0, CELL, 0};
    int share[NS] = {0, 0, 0, 0};
    for (int i = 0; i < NS; i++) for (int k = 0; k < NSYL; k++) share[lang.sp[i].s[k].org]++;
    for (int i = 0; i < NS; i++) {
        const speaker_t *p = &lang.sp[i];
        int x = CX + CXS[i], y = CY + CYS[i];
        uint16_t col = p->muted ? DIM : SCOL[i], edge = mixc(mixc(GROUND, col, 190 + (vu[i] > 0.4f ? 66 : 0)), INK, p->muted ? 0 : 40);   /* a firm outline on the paper */
        int a = 0;
        if (glow_at != 0xFFFFFFFFu) {                                           /* the teacher's border lights, then the listener's */
            uint32_t ag = now - glow_ms;
            if (i == glow_from && ag < 1500u) a = (int)(256u - ag * 256u / 1500u);
            if (glow_kind == EV_SAME) { if (i == glow_to && ag < 1500u) a = (int)(256u - ag * 256u / 1500u); }          /* the two words agree: both borders light together */
            else if (i == glow_to && ag > 350u && ag < 1850u) a = (int)(256u - (ag - 350u) * 256u / 1500u);
        }
        if (i == k4_h && now - k4_ms < 1600u) { int f = (int)(256u - (now - k4_ms) * 256u / 1600u); if (f > a) a = f; }
        if (a) edge = mixc(edge, glow_kind == EV_KEEP && i == glow_to && glow_at != 0xFFFFFFFFu ? RUST : col, a);
        rhombus(x, y, CELL - 1, mixc(GROUND, col, 22 + (int)(lang.mood[i] * 96.0f) + (vu[i] > 0.4f ? 12 : 0)), edge);
        txt(x - tw(SNAME[i]) / 2, y - 17, &FONT_XS, SNAME[i], col);
        txt(x - tw(ELNAME[i]) / 2, y + 8, &FONT_XS, ELNAME[i], mixc(mixc(GROUND, col, 70), col, (int)(lang.mood[i] * 150.0f)));
        int w = 0;
        char sy[NSYL][3];
        for (int k = 0; k < NSYL; k++) { syllable(&p->s[k], sy[k]); w += text_w(&FONT_B, sy[k]) + (k < NSYL - 1 ? 5 : 0); }
        int wx = x - w / 2;
        for (int k = 0; k < NSYL; k++) {
            if (seen[i][k][0] != p->s[k].c || seen[i][k][1] != p->s[k].v) { seen[i][k][0] = p->s[k].c; seen[i][k][1] = p->s[k].v; chg_t[i][k] = now; }
            uint32_t age = now - chg_t[i][k];
            uint16_t c = p->muted ? DIM : age < 2500u ? mixc(RUST, INK, (int)(age * 256u / 2500u)) : INK;
            txt(wx, y - 8, &FONT_B, sy[k], c);
            swx[i][k] = wx; swy[i] = y - 8;
            wx += text_w(&FONT_B, sy[k]);
            if (k < NSYL - 1) { box(wx + 2, y + 3, 1, 1, SOFT); wx += 5; }
        }
    }
    if (glow_at != 0xFFFFFFFFu && glow_kind == EV_SAME && now - glow_ms < 1500u) {        /* the words already agree: that syllable shines in both, and goes nowhere */
        int k = glow_pos % NSYL, al = (int)(256u - (now - glow_ms) * 256u / 1500u);
        char sy2[3] = {CONS_CH[glow_c], VOW_CH[glow_v], 0};
        txt(swx[glow_from][k], swy[glow_from], &FONT_B, sy2, mixc(INK, SCOL[glow_from], 256 - al));
        txt(swx[glow_to][k], swy[glow_to], &FONT_B, sy2, mixc(INK, SCOL[glow_to], 256 - al));
    } else if (glow_at != 0xFFFFFFFFu && glow_kind == EV_KEEP && now - glow_ms < 1500u) {    /* refused: it reaches the listener's syllable, a red cross strikes it out, and it fades */
        float f = (float)(now - glow_ms) / 1500.0f;
        if (f < 0.75f) {
            float g = f < 0.4f ? f / 0.4f : 1.0f, e = g * g * (3.0f - 2.0f * g);
            int k = glow_pos % NSYL;
            char sy2[3] = {CONS_CH[glow_c], VOW_CH[glow_v], 0};
            int x = swx[glow_from][k] + (int)((float)(swx[glow_to][k] - swx[glow_from][k]) * e), y = swy[glow_from] + (int)((float)(swy[glow_to] - swy[glow_from]) * e);
            int fade = f < 0.55f ? 0 : (int)((f - 0.55f) * 1280.0f);                  /* 0..256 */
            uint16_t c1 = mixc(SCOL[glow_from], RUST, f < 0.3f ? (int)(f * 850.0f) : 256);
            c1 = mixc(c1, GROUND, fade);
            txt(x, y, &FONT_B, sy2, c1);
            if (f >= 0.4f) {
                int cx = swx[glow_to][k] + text_w(&FONT_B, sy2) / 2, cy = swy[glow_to] + 10;
                uint16_t cc = mixc(REDX, GROUND, fade);
                for (int d = -4; d <= 4; d++) { box(cx + d, cy + d, 2, 1, cc); box(cx + d, cy - d, 2, 1, cc); }
            }
        }
    } else if (glow_at != 0xFFFFFFFFu && now - glow_ms < 1000u) {          /* the syllable crosses from the teacher's word to the listener's */
        float f = (float)(now - glow_ms) / 1000.0f, e = f * f * (3.0f - 2.0f * f);
        int k = glow_pos % NSYL;
        char sy2[3] = {CONS_CH[glow_c], VOW_CH[glow_v], 0};
        int x = swx[glow_from][k] + (int)((float)(swx[glow_to][k] - swx[glow_from][k]) * e), y = swy[glow_from] + (int)((float)(swy[glow_to] - swy[glow_from]) * e);
        txt(x, y, &FONT_B, sy2, mixc(SCOL[glow_from], INK, (int)(e * 256.0f)));
    }
    if (pre_h < NS && now - pre_ms < 2000u) {                            /* the humour that PRESET just chose, named for a moment */
        uint32_t ag = now - pre_ms;
        int al = ag < 1400u ? 256 : (int)(256u - (ag - 1400u) * 256u / 600u);
        spaced_c(120, 3, ELNAME[pre_h], mixc(GROUND, mixc(INK, SCOL[pre_h], 110), al), 1);
    }

    {   int bw = tw("COMPLEXITY"); float cx = lang_complexity(&lang);       /* bottom left: how complex the language has grown */
        txt(8, 191, &FONT_XS, "LANGUAGE", SOFT); txt(8, 205, &FONT_XS, "COMPLEXITY", SOFT); box(8, 219, bw, 3, BAR); box(8, 219, (int)((float)bw * cx), 3, mixc(SOFT, INK, 120));
    }
    {   const char *nm = hdom < 0 ? "BALANCED" : HTEMP[hdom];                                   /* bottom right: who rules now, a fact, not a control: four columns for the shares as they have slowly become, and the temperament under them */
        uint32_t fa = now - hdom_ms; int al = fa > 2500u ? 255 : (int)(fa * 255u / 2500u);
        float mx = 0, mn = 100; for (int j = 0; j < 4; j++) { if (hdw[j] > mx) mx = hdw[j]; if (hdw[j] < mn) mn = hdw[j]; }
        for (int p = 0; p < NS; p++) {                                   /* the columns stand in the order of the knobs: K1 drone, K2 piano, K3 pad, K4 sub */
            int j = HKN[p], h = (int)(hdw[j] * 0.7f + 0.5f); if (h < 2) h = 2; if (h > 30) h = 30;
            float f = (hdw[j] - mn) / (mx - mn + 1.0f);
            box(180 + p * 14, 207 - h, 10, h, mixc(GROUND, SCOL[j], 50 + (int)(f * 200.0f)));
        }
        box(176, 207, 56, 1, mixc(GROUND, INK, 60));
        spaced(232 - tw(nm), 212, nm, hdom < 0 ? SOFT : mixc(SOFT, SCOL[hdom], 40 + al * 200 / 255), 0);
    }
    if (ui.msg_until > now) { t[0] = 0; cat(t, ui.msg); } else event_text(t);
    spaced_c(120, 229, t, SOFT, 0);
}

static void cpu_text(void)
{
    static uint32_t pct, t0;
    uint32_t now = plat_ms();
    if (now - t0 > 500u) { t0 = now; pct = plat_cpu_pct(); }
    char s[16] = "CPU "; num(s + 4, pct); cat(s, "%");
    spaced(200 - spaced_w(s, 1), 3, s, DIM, 1);
}

static void paint_fx(void)
{
    static const char *const TO[NT + 1] = {"PIANO", "DRONE", "SUB", "PAD", "ALL"};
    static const char *const NAME[NFX] = {"TREMOLO", "REVERB", "DELAY", "LOWPASS"};
    static const char *const CAP[NFX] = {"THE VOICE SHAKES", "THE WORD FILLS THE HALL", "THE WORD COMES BACK", "THE WORD HEARD THROUGH A WALL"};
    static const char *const KN[NFX] = {"K1", "K2", "K3", "K4"};
    uint16_t col = ui.fx_to < NT ? SCOL[ui.fx_to] : INK;
    uint32_t on = fx_shown();
    spaced(8, 3, "FX", INK, 2);
    cpu_text();
    for (int i = 0; i <= NT; i++) {
        int x = 8 + 45 * i;
        uint16_t c = i < NT ? SCOL[i] : INK;
        if (i == ui.fx_to) { box(x, 20, 42, 16, mixc(GROUND, c, 200)); spaced_c(x + 21, 22, TO[i], GROUND, 1); }
        else { box(x, 34, 42, 2, BAR); spaced_c(x + 21, 22, TO[i], SOFT, 1); }
    }
    for (int k = 0; k < NFX; k++) {                                              /* the four gestures: lit while they are on */
        int y = 42 + 45 * k, v = fx_am[ui.fx_to < NT ? ui.fx_to : 0][k], lit = on >> k & 1u;
        char s[12]; num(s, (uint32_t)v);
        box(6, y, 228, 41, lit ? mixc(GROUND, col, 200) : mixc(GROUND, col, 14));
        uint16_t ink = lit ? GROUND : INK, soft = lit ? mixc(GROUND, INK, 40) : SOFT;
        spaced(12, y + 4, NAME[k], ink, 1);
        txt(226 - tw(s), y + 4, &FONT_XS, s, ink);
        box(12, y + 21, 216, 3, lit ? mixc(GROUND, INK, 60) : BAR);
        box(12, y + 21, v * 216 / 100, 3, lit ? GROUND : col);
        txt(12, y + 28, &FONT_XS, CAP[k], soft);
        (void)KN;
    }
}

/* EDIT: the temperament of the whole piece, four qualities that share 100 points: a plant in the wind, its roots reaching toward the quality that weighs most */
static void temp_turn(int i, int d) { bal_turn(lang.temp, i, d); temp_apply(); }
static void bal_turn(uint8_t *tt, int i, int d)
{
    int v = clamp((int32_t)tt[i] + d, 0, 100), rest = 100 - v, sum = 0, o[4], acc = 0, big = -1;
    for (int k = 0; k < 4; k++) if (k != i) sum += tt[k];
    for (int k = 0; k < 4; k++) {
        if (k == i) { o[k] = v; continue; }
        o[k] = sum ? (int)tt[k] * rest / sum : rest / 3; acc += o[k];
        if (big < 0 || tt[k] > tt[big]) big = k;
    }
    o[big] += rest - acc;
    for (int k = 0; k < 4; k++) tt[k] = (uint8_t)o[k];
}
static uint32_t rt_s;
static float rt_r(void) { rt_s = rt_s * 1664525u + 1013904223u; return (float)(rt_s >> 8) * (1.0f / 16777216.0f); }
static void bez3(float *o, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float t)
{
    float u = 1.0f - t, a = u * u * u, b = 3.0f * u * u * t, c = 3.0f * u * t * t, d = t * t * t;
    o[0] = a * x0 + b * x1 + c * x2 + d * x3; o[1] = a * y0 + b * y1 + c * y2 + d * y3;
}
/* a polyline along a cubic, only its first part, k (0..1), drawn */
static void bez_line(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, int n, float k, uint16_t c, int thick)
{
    int m = (int)(k * (float)n + 0.5f); float p[2] = {x0, y0}, q[2];
    for (int s = 1; s <= m; s++) {
        bez3(q, x0, y0, x1, y1, x2, y2, x3, y3, (float)s / (float)n);
        aline(p[0], p[1], q[0], q[1], c);
        if (thick && s * 10 < 6 * n) aline(p[0] + 0.7f, p[1], q[0] + 0.7f, q[1], c);
        p[0] = q[0]; p[1] = q[1];
    }
}
static void leaf(float bx, float by, float ang, float L, float Wd, uint16_t col, uint16_t rib)
{
    float c = fm_sin_turns(ang * 0.15915494f + 0.25f), s = fm_sin_turns(ang * 0.15915494f);
    float ex = bx + c * L, ey = by + s * L, r = L > Wd ? L : Wd;
    for (int y = (int)(by - r); y <= (int)(by + r); y++) {
        int yy = y + band_o; if (yy < -1 || yy > 120) continue;
        for (int x = (int)(bx - r); x <= (int)(bx + r); x++) {
            float dx = (float)x - bx, dy = (float)y - by, u = dx * c + dy * s, v = -dx * s + dy * c;
            if (u < 0.0f || u > L) continue;
            float t = u / L, t75 = fm_sqrtf(t) * fm_sqrtf(fm_sqrtf(t)), w = Wd * fm_sin_turns(0.5f * t75);
            if ((v < 0.0f ? -v : v) <= w) box(x, y, 1, 1, col);
        }
    }
    aline(bx, by, bx + (ex - bx) * 0.9f, by + (ey - by) * 0.9f, rib);
}
static void paint_edit(void)
{
    static const char *const QN[4] = {"COLD", "MOIST", "HOT", "DRY"};
    static const char *const QA[4] = {"SLOW,", "LONG,", "QUICK,", "SHORT,"}, *const QB[4] = {"DISTANT", "SOFT", "BRIGHT", "CLOSE"};
    static const uint16_t QC[4] = {RGB(78, 118, 168), RGB(30, 142, 136), RGB(176, 72, 40), RGB(156, 138, 30)};
    const int GY = 112, TY = 181;
    uint32_t now = plat_ms();
    float w = fm_sin_turns((float)(now % 4200u) * (1.0f / 4200.0f)) + 0.4f * fm_sin_turns((float)(now % 1700u) * (1.0f / 1700.0f)), sway = 5.5f * w;   /* the wind, as at the tower */
    uint16_t rootc = RGB(86, 50, 30), stone = mixc(GROUND, INK, 34);
    rt_s = 77u;
    for (int k = 0; k < 64; k++) {                                              /* the earth: flecks and a few small stones */
        int x = 8 + (int)(rt_r() * 224.0f), y = GY + 6 + (int)(rt_r() * (float)(TY - GY - 4));
        if (k % 9 == 0) box(x, y, 3, 2, stone); else box(x, y, 1, 1, mixc(GROUND, INK, 46));
    }
    for (int q = 0; q < 4; q++) {                                               /* four root systems, each toward its own column; the weight of the quality is how far it has grown */
        float f = fm_minf(1.0f, 0.18f + (float)lang.temp[q] * 0.01f), tx = (float)(8 + 57 * q + 22);
        uint16_t col = mixc(rootc, QC[q], 60);
        rt_s = 1000u + (uint32_t)q * 37u;
        float x1 = 120.0f + (tx - 120.0f) * 0.1f, y1 = (float)GY + 16.0f, x2 = tx - (tx - 120.0f) * 0.12f, y2 = (float)TY - 22.0f;
        bez_line(120.0f, (float)GY + 1.0f, x1, y1, x2, y2, tx, (float)TY, 22, f, col, 1);
        for (int b = 0; b < 4; b++) {                                           /* branches along the main root, and a twig or two on each */
            float u = 0.16f + 0.78f * ((float)b + rt_r() * 0.5f) / 4.0f, side = rt_r() < 0.5f ? -1.0f : 1.0f, ang = side * (0.5f + 0.6f * rt_r()), ln = 16.0f * (0.7f + 0.45f * rt_r());
            float p[2], p2[2]; bez3(p, 120.0f, (float)GY + 1.0f, x1, y1, x2, y2, tx, (float)TY, u); bez3(p2, 120.0f, (float)GY + 1.0f, x1, y1, x2, y2, tx, (float)TY, u + 0.04f);
            float dx = p2[0] - p[0], dy = p2[1] - p[1], L = fm_sqrtf(dx * dx + dy * dy) + 0.001f; dx /= L; dy /= L;
            float ca = fm_sin_turns(ang * 0.15915494f + 0.25f), sa = fm_sin_turns(ang * 0.15915494f), bx = dx * ca - dy * sa, by = dx * sa + dy * ca;
            float ex = p[0] + bx * ln, ey = p[1] + by * ln * 0.9f + ln * 0.25f; if (ey > (float)TY + 1.0f) ey = (float)TY + 1.0f;
            float t0 = u, t1 = u + 0.5f > 1.0f ? 1.0f : u + 0.5f, k = (f - t0) / (t1 - t0);
            k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
            float c1x = p[0] + bx * ln * 0.4f, c1y = p[1] + by * ln * 0.4f + 3.0f, c2x = ex - bx * ln * 0.25f, c2y = ey - by * ln * 0.25f;
            if (k > 0.0f) bez_line(p[0], p[1], c1x, c1y, c2x, c2y, ex, ey, 8, k, col, 0);
            for (int tw2 = 0; tw2 < 2; tw2++) {
                float uu = 0.4f + 0.38f * (float)tw2 + 0.1f * rt_r(), sd = rt_r() < 0.5f ? -1.0f : 1.0f, tl = 8.0f * (0.7f + 0.5f * rt_r());
                float tp[2]; bez3(tp, p[0], p[1], c1x, c1y, c2x, c2y, ex, ey, uu);
                float t0b = t0 + (t1 - t0) * uu, kk = (f - t0b) / ((t1 - t0) * 0.45f);
                kk = kk < 0.0f ? 0.0f : kk > 1.0f ? 1.0f : kk;
                if (kk > 0.0f) bez_line(tp[0], tp[1], tp[0] + sd * tl * 0.5f, tp[1] + 2.0f, tp[0] + sd * tl, tp[1] + tl * 0.4f, tp[0] + sd * tl * 1.1f, tp[1] + tl * 0.9f, 5, kk, mixc(col, GROUND, 70), 0);
            }
        }
        float tip[2]; bez3(tip, 120.0f, (float)GY + 1.0f, x1, y1, x2, y2, tx, (float)TY, f); box((int)tip[0] - 1, (int)tip[1] - 1, 3, 3, QC[q]);
    }
    for (int x = 4; x < 236; x += 4) {                                          /* the ground */
        float a0 = (float)x, a1 = (float)(x + 4);
        aline(a0, (float)GY + 2.0f * fm_sin_turns(a0 * 0.04f * 0.15915494f + 0.0955f) + 1.2f * fm_sin_turns(a0 * 0.11f * 0.15915494f + 0.159f) - 0.9f * (a0 - 120.0f) / 120.0f,
              a1, (float)GY + 2.0f * fm_sin_turns(a1 * 0.04f * 0.15915494f + 0.0955f) + 1.2f * fm_sin_turns(a1 * 0.11f * 0.15915494f + 0.159f) - 0.9f * (a1 - 120.0f) / 120.0f, INK);
    }
    {   float p[2] = {120.0f, (float)GY + 1.0f}, q[2], top[2] = {0, 0}, mid[2] = {0, 0};                  /* the stem, fixed at the foot and swaying at the top */
        for (int s = 1; s <= 20; s++) {
            float t = (float)s / 20.0f;
            bez3(q, 120.0f, (float)GY + 1.0f, 121.0f, (float)GY - 18.0f, 114.0f + sway * 0.3f, (float)GY - 38.0f, 113.0f + sway, (float)GY - 56.0f, t);
            uint16_t c = mixc(RGB(110, 76, 44), RGB(104, 146, 62), t > 0.45f ? 256 : (int)(t * 570.0f));
            aline(p[0], p[1], q[0], q[1], c); aline(p[0] + 0.8f, p[1], q[0] + 0.8f, q[1], c);
            if (s == 13) { mid[0] = q[0]; mid[1] = q[1]; }
            p[0] = q[0]; p[1] = q[1];
        }
        top[0] = p[0]; top[1] = p[1];
        float e[2], k = sway * 0.035f; bez3(e, mid[0], mid[1], mid[0] + 4.0f, mid[1] - 10.0f, mid[0] + 11.0f, mid[1] - 18.0f, mid[0] + 14.0f + sway, mid[1] - 28.0f, 1.0f);
        float pp[2] = {mid[0], mid[1]};
        for (int s = 1; s <= 8; s++) { bez3(q, mid[0], mid[1], mid[0] + 4.0f, mid[1] - 10.0f, mid[0] + 11.0f, mid[1] - 18.0f, mid[0] + 14.0f + sway, mid[1] - 28.0f, (float)s / 8.0f); aline(pp[0], pp[1], q[0], q[1], RGB(104, 146, 62)); pp[0] = q[0]; pp[1] = q[1]; }
        uint16_t L1 = RGB(118, 156, 70), L2 = RGB(132, 170, 84), L3 = RGB(96, 138, 62), R1 = RGB(180, 200, 140);
        leaf(top[0], top[1], -2.0f + k, 14.0f, 5.0f, L1, R1); leaf(top[0], top[1], -1.2f + k, 14.0f, 5.0f, L2, R1); leaf(top[0] + 0.5f, top[1] + 3.0f, -2.75f + k, 13.0f, 4.5f, L3, R1);
        leaf(e[0], e[1], -1.0f + k, 14.0f, 5.0f, L2, R1); leaf(e[0], e[1], -1.9f + k, 13.0f, 4.8f, L1, R1); leaf(e[0], e[1] + 3.0f, -0.25f + k, 12.0f, 4.2f, L3, R1);
    }
    for (int q = 0; q < 4; q++) {                                               /* the four qualities, at the foot of the page */
        int x = 8 + 57 * q, v = lang.temp[q];
        char s[12]; num(s, (uint32_t)v);
        spaced(x, 186, QN[q], SOFT, 1);
        txt(x, 197, &FONT_XS, s, INK);
        box(x, 208, 48, 3, BAR); box(x, 208, v * 48 / 100, 3, QC[q]);
        txt(x, 214, &FONT_XS, QA[q], SOFT); txt(x, 225, &FONT_XS, QB[q], SOFT);
    }
}


static void paint_ins(void)
{
    static const char *const IK[4] = {"LEVEL", "TONE", "TALK", "EAR"};
    static const char *const IC[4] = {"HOW LOUD IT SOUNDS", "HOW BRIGHT IT SOUNDS", "", "HOW READILY IT LEARNS"};
    static const char *const TC[NS] = {"", "ONE VOICE, TWO, THEN THREE", "ROUND TO GRITTY", "SOFT TO GLASSY"};   /* what TALK does to each voice's sound */
    int n = ui.ins;
    uint16_t col = SCOL[n];
    spaced(8, 3, "INSTRUMENTS", INK, 2);
    for (int i = 0; i < NS; i++) {
        int x = 8 + 57 * i;
        if (i == n) { box(x, 20, 54, 16, mixc(GROUND, SCOL[i], 200)); spaced_c(x + 27, 22, SNAME[i], GROUND, 1); }
        else { box(x, 34, 54, 2, BAR); spaced_c(x + 27, 22, SNAME[i], SOFT, 1); }
    }
    for (int i = 0; i < 4; i++) {
        int v = lang.ins[n][i];
        char s[12]; num(s, (uint32_t)v);
        int y = 42 + 45 * i;                               /* a card for each; the caption sits under the bar */
        box(6, y, 228, 41, mixc(GROUND, col, 14));
        spaced(12, y + 4, IK[i], INK, 1); txt(226 - tw(s), y + 4, &FONT_XS, s, INK);
        box(12, y + 21, 216, 3, BAR); box(12, y + 21, v * 216 / 100, 3, col);
        txt(12, y + 28, &FONT_XS, i == 2 ? (n == S_PIANO ? "SPOKEN TO SUNG" : TC[n]) : IC[i], SOFT);
    }
}

/* ENV: how each voice pronounces its syllables. The same four cards as the instruments page, with the names of a speech's parts */
static void paint_env(void)
{
    static const char *const EK[4] = {"ONSET", "CODA", "STRESS", "ECHO"};
    static const char *const EC[4] = {"HOW SLOWLY A SYLLABLE OPENS", "HOW LONG IT TRAILS OFF", "THE FIRST SYLLABLE STANDS OUT", "HOW LONG A WORD KEEPS RESOUNDING"};
    int n = ui.env;
    uint16_t col = SCOL[n];
    spaced(8, 3, "PRONUNCIATION", INK, 2);
    for (int i = 0; i < NS; i++) {
        int x = 8 + 57 * i;
        if (i == n) { box(x, 20, 54, 16, mixc(GROUND, SCOL[i], 200)); spaced_c(x + 27, 22, SNAME[i], GROUND, 1); }
        else { box(x, 34, 54, 2, BAR); spaced_c(x + 27, 22, SNAME[i], SOFT, 1); }
    }
    for (int i = 0; i < 4; i++) {
        int v = lang.env[n][i];
        char s[12]; num(s, (uint32_t)v);
        int y = 42 + 45 * i;
        box(6, y, 228, 41, mixc(GROUND, col, 14));
        spaced(12, y + 4, EK[i], INK, 1); txt(226 - tw(s), y + 4, &FONT_XS, s, INK);
        box(12, y + 21, 216, 3, BAR); box(12, y + 21, v * 216 / 100, 3, col);
        txt(12, y + 28, &FONT_XS, EC[i], SOFT);
    }
}

/* SINGING: the piano sings its word. Rows are the notes of the chord (over one to three octaves), columns are the steps of the slot, scrolling past the step just sung */
static void paint_lfo(void)
{
    static const char *const MN[3] = {"PITCH", "TONE", "PAN"};
    static const char *const SK[3] = {"RATE", "DEPTH", "SPREAD"};
    static const char *const SC[3] = {"HOW SLOWLY SPEECH RISES, FALLS", "HOW STRONGLY THE VOICE LEANS", "HOW OUT OF STEP THE VOICES ARE"};
    static const char *const TC[3] = {"THE TUNE OF A QUESTION", "THE VOICE OPENS AND CLOSES", "THE SPEAKERS WALK THE ROOM"};
    uint16_t col = SCOL[S_PIANO];
    spaced(8, 3, "INTONATION", INK, 2);
    int x = 232;
    for (int m = 2; m >= 0; m--) {                                              /* the three things it can lean, the current one lit */
        int w = tw(MN[m]) + 8; x -= w;
        if (m == lang.lfo[0]) { box(x, 2, w, 14, mixc(GROUND, col, 200)); txt(x + 4, 4, &FONT_XS, MN[m], GROUND); }
        else txt(x + 4, 4, &FONT_XS, MN[m], SOFT);
        x -= 3;
    }
    box(8, 20, 224, 1, BAR);
    float ph = lfo_view, dep = (float)lang.lfo[2] * 0.01f;
    for (int v = 0; v < 4; v++) {                                               /* one trace for every voice, each a little behind the one before */
        int py = 0;
        for (int px = 0; px < 190; px += 2) {
            float u = wrap1(ph - (float)px * 0.004f + (float)v * (float)lang.lfo[3] * 0.0025f);
            int yy = 58 + (v - 2) * 5 + (int)(fm_sin_turns(u) * dep * 14.0f);
            if (px) { int y0 = py < yy ? py : yy, y1 = py < yy ? yy : py; box(34 + px, y0, 2, y1 - y0 + 1, SCOL[v]); } else box(34, yy, 2, 1, SCOL[v]);
            py = yy;
        }
    }
    txt(34, 90, &FONT_XS, TC[lang.lfo[0]], SOFT);
    for (int i = 0; i < 3; i++) {
        int v = lang.lfo[i + 1];
        char s[12]; num(s, (uint32_t)v);
        int y = 106 + 45 * i;
        box(6, y, 228, 41, mixc(GROUND, col, 14));
        spaced(12, y + 4, SK[i], INK, 1); txt(226 - tw(s), y + 4, &FONT_XS, s, INK);
        box(12, y + 21, 216, 3, BAR); box(12, y + 21, v * 216 / 100, 3, col);
        txt(12, y + 28, &FONT_XS, SC[i], SOFT);
    }
}

static void paint_sing(void)
{
    static const char *const MN[3] = {"OFF", "BABBLE", "CHANT"};
    static const char *const SK[3] = {"PACE", "RANGE", "GROWTH"};
    static const char *const SC[3] = {"HOW FAST THE SYLLABLES TUMBLE", "HOW FAR THE VOICE REACHES", "GROWING WORDS QUICKEN THE FLOW"};
    uint16_t col = SCOL[S_PIANO];
    spaced(8, 3, "SINGING", INK, 2);
    int x = 232;
    for (int m = 2; m >= 0; m--) {                                              /* the three states, the current one lit */
        int w = tw(MN[m]) + 8; x -= w;
        if (m == lang.arp[0]) { box(x, 2, w, 14, mixc(GROUND, col, 200)); txt(x + 4, 4, &FONT_XS, MN[m], GROUND); }
        else txt(x + 4, 4, &FONT_XS, MN[m], SOFT);
        x -= 3;
    }
    box(8, 20, 224, 1, BAR);
    int n = sing_n, len = sing_len < 2 ? 2 : sing_len, cur = sing_cur;
    for (int r = 0; r < len; r++) box(30, 94 - r * 62 / (len - 1), 202, 1, mixc(GROUND, col, 30));     /* a hairline for every note of the chord */
    if (n > 0 && lang.arp[0]) {
        int s0 = cur < 0 ? 0 : cur - 9;
        for (int c = 0; c < 16; c++) {
            int k = s0 + c; if (k < 0 || k >= n) continue;
            int px = 34 + c * 13, py = 94 - sing_row[k] * 62 / (len - 1);
            if (k == cur) { box(px - 4, py - 4, 9, 9, col); box(px - 2, py - 2, 5, 5, GROUND); box(px - 1, py - 1, 3, 3, col); }
            else if (k < cur || cur < 0) box(px - 2, py - 2, 5, 5, mixc(GROUND, col, k < cur ? 140 : 90));
            else box(px - 2, py - 2, 5, 5, mixc(GROUND, col, 60));
        }
    } else txt(34, 56, &FONT_XS, lang.arp[0] ? "..." : "THE PIANO SPEAKS ITS WORD", SOFT);
    for (int i = 0; i < 3; i++) {
        int v = lang.arp[i + 1];
        char s[12]; num(s, (uint32_t)v);
        int y = 106 + 45 * i;
        box(6, y, 228, 41, mixc(GROUND, col, 14));
        spaced(12, y + 4, SK[i], INK, 1); txt(226 - tw(s), y + 4, &FONT_XS, s, INK);
        box(12, y + 21, 216, 3, BAR); box(12, y + 21, v * 216 / 100, 3, col);
        txt(12, y + 28, &FONT_XS, SC[i], SOFT);
    }
}

/* TOWER: the tower of Babel, still being built, swaying a little at the top; and the question. SEQ again confounds the languages */
static void paint_tower(void)
{
    static const char *const L[] = {"THERE WAS ONCE A", "TOWER, AND THEN", "THERE WAS NONE.", "", "", "SCATTER ITS", "TONGUES."};
    uint32_t now = plat_ms();
    float w = fm_sin_turns((float)(now % 4200u) * (1.0f / 4200.0f)) + 0.4f * fm_sin_turns((float)(now % 1700u) * (1.0f / 1700.0f));   /* the wind, in gusts */
    const int CXT = 60, BASE = 212, TH = 20, NTR = 7;
    uint16_t ink = mixc(GROUND, INK, 200), soft = mixc(GROUND, INK, 70), tint = mixc(GROUND, INK, 14), shade = mixc(GROUND, INK, 44), sun = mixc(GROUND, RUST, 80);
    spaced(8, 3, "THE TOWER", INK, 2);
    box(8, 20, 224, 1, BAR);
    {   int r = 30, sx = 78, sy = 104;                                            /* a flat sun behind the tower */
        for (int dy = -r; dy <= r; dy++) { int h = (int)fm_sqrtf((float)(r * r - dy * dy)); box(sx - h, sy + dy, 2 * h + 1, 1, sun); }
    }
    for (int b = 0; b < 3; b++) {                                                 /* three birds drifting across */
        float bx = 14.0f + (float)((now / 70u + (uint32_t)b * 31u) % 96u), by = 38.0f + 9.0f * (float)b + 2.0f * fm_sin_turns((float)((now + (uint32_t)b * 700u) % 3000u) * (1.0f / 3000.0f));
        float fl = ((now / 220u + (uint32_t)b) & 1u) ? 2.0f : -1.0f;
        aline(bx - 4.0f, by + fl, bx, by + 1.5f, ink); aline(bx, by + 1.5f, bx + 4.0f, by + fl, ink);
    }
    for (int tr = 0; tr < NTR; tr++) {
        int hw = 44 - 6 * tr, top = tr == NTR - 1 ? 8 : TH;
        int yb = BASE - tr * TH, yt = yb - top;
        float hb = (float)(BASE - yb) / (float)(NTR * TH), ht = (float)(BASE - yt) / (float)(NTR * TH);
        float ob = w * hb * hb * 4.6f, ot = w * ht * ht * 4.6f;
        for (int r = 0; r < top; r++) {                                           /* the wall: a pale tint, its right third in shade, the walls leaning with the wind */
            float f = (float)r / (float)top, o = ob + (ot - ob) * f;
            int x0 = CXT + (int)(o + (o < 0 ? -0.5f : 0.5f)) - hw, y = yb - 1 - r;
            box(x0, y, 2 * hw + 1, 1, tint);
            if (r % 3 == 0) box(x0 + hw + hw / 2, y, hw / 2 + 1, 1, shade);
        }
        float xlb = (float)(CXT - hw) + ob, xrb = (float)(CXT + hw) + ob, xlt = (float)(CXT - hw) + ot, xrt = (float)(CXT + hw) + ot;
        aline(xlb, (float)yb, xlt, (float)yt, ink); aline(xrb, (float)yb, xrt, (float)yt, ink);
        aline(xlt - 2.0f, (float)yt, xrt + 2.0f, (float)yt, ink);
        if (tr < NTR - 1) {
            if (tr & 1) aline(xrb - 2.0f, (float)yb - 1.0f, xlt + 2.0f, (float)yt + 1.0f, soft); else aline(xlb + 2.0f, (float)yb - 1.0f, xrt - 2.0f, (float)yt + 1.0f, soft);   /* the spiral ramp */
            if (hw >= 20) for (int k = -1; k <= 1; k++) {                           /* arches */
                int ax = CXT + (int)(ob + 0.5f) + k * (hw / 2) - 2, ay = yb - 10;
                box(ax, ay + 2, 5, 7, soft); box(ax + 1, ay, 3, 2, soft);
            }
        }
    }
    {   int ty = BASE - (NTR - 1) * TH - 8; float o = w * ((float)(BASE - ty) / (float)(NTR * TH)) * ((float)(BASE - ty) / (float)(NTR * TH)) * 4.6f;
        float px = (float)CXT - 5.0f + o, px2 = (float)CXT + 5.0f + o;           /* scaffolding of poles, and a beam with a rope and a basket of bricks */
        aline(px, (float)ty, px + 1.0f, (float)ty - 18.0f, ink); aline(px2, (float)ty, px2 + 1.0f, (float)ty - 18.0f, ink);
        aline(px, (float)ty - 6.0f, px2, (float)ty - 6.0f, soft); aline(px, (float)ty - 12.0f, px2, (float)ty - 12.0f, soft);
        aline(px + 1.0f, (float)ty - 18.0f, px2 + 20.0f + 0.7f * o, (float)ty - 20.0f, ink);
        float bx = px2 + 20.0f + 0.7f * o + w * 3.0f;
        aline(px2 + 20.0f + 0.7f * o, (float)ty - 20.0f, bx, (float)ty - 6.0f, soft);
        box((int)bx - 3, ty - 6, 7, 5, RUST);
    }
    box(8, BASE, 104, 1, ink);
    for (int d = 0; d < 5; d++) box(14 + d * 22, BASE + 4 + (d & 1) * 3, 10, 1, soft);
    for (int i = 0; i < 7; i++) if (L[i][0] || i == 4) {
        uint16_t c = INK;
        if (i == 4) { txt(116, 78 + 15 * i, &FONT_XS, "PRESS", SOFT); txt(116 + tw("PRESS "), 78 + 15 * i, &FONT_XS, "SEQ", RUST); txt(116 + tw("PRESS SEQ "), 78 + 15 * i, &FONT_XS, "TO", SOFT); continue; }
        if (i >= 4) c = SOFT;
        txt(116, 78 + 15 * i, &FONT_XS, L[i], c);
    }
}

/* GLO: what is worth watching. The load (now, peak, the last 16 seconds), the xruns, how long a screen takes to draw,
 * blocks that can be switched off to see what each costs, and the state of the language */
static void glo_sample(uint32_t now)
{
    if (now - glo_t < 200u) return;
    glo_t = now;
    uint32_t c = plat_cpu_pct();
    if (c > glo_peak) glo_peak = c;
    glo_hist[glo_hn % 80u] = (uint8_t)(c > 100 ? 100 : c); glo_hn++;
}

static int words_apart(void)                              /* 0..100: how different the four words are */
{
    int d = 0;
    for (int q = 0; q < NSYL; q++) for (int a = 0; a < NS; a++) for (int b = a + 1; b < NS; b++)
        d += lang.sp[a].s[q].c != lang.sp[b].s[q].c || lang.sp[a].s[q].v != lang.sp[b].s[q].v;
    return d * 100 / (NSYL * 6);
}

static void paint_help(void)
{
    static const char *const HELP[NHELP][6][2] = {
        {{"HOME", "THE LIVING LANGUAGE"}, {"PLAY", "START, STOP"}, {"REC", "FREEZE THE WORDS"}, {"K1-K4", "HUMOUR SHARES"},
         {"SELECT", "SPEED"}, {"ALGO", "HOME MODE"}},
        {{"KEYS", "PLAY THE PIANO"}, {"PRESET", "SOUND FAMILY"}, {"OCT -+", "A FIFTH DOWN, UP"}, {"SEL", "THE INSTRUMENTS"},
         {"ENV", "PRONUNCIATION"}, {"SAVE", "KEEP IT ALL"}},
        {{"FX", "FOUR GESTURES"}, {"EDIT", "THE TEMPERAMENT"}, {"LFO", "INTONATION"}, {"ARP", "SINGING"},
         {"SEQ", "THE TOWER"}, {"GLO", "THIS GUIDE"}},
        {{"PIANO", "AIR, SANGUINE"}, {"DRONE", "FIRE, CHOLERIC"}, {"SUB", "EARTH, MELANCHOLIC"}, {"PAD", "WATER, PHLEGMATIC"},
         {"COLUMNS", "WHO RULES NOW"}, {"COMPLEXITY", "OPENS THE CHORDS"}},
    };
    static const char *const TITLE[NHELP] = {"BASICS", "SOUND AND KEYS", "THE PAGES", "THE HUMOURS"};
    uint32_t pg = ui.help; char n[4] = {(char)('1' + pg), '/', (char)('1' + NHELP), 0};
    txt(8, 2, &FONT_B, "GLO", INK);
    spaced(60, 6, TITLE[pg], SOFT, 1);
    txt(232 - tw(n), 6, &FONT_XS, n, SOFT);
    box(8, 28, 224, 1, DIM);
    for (int i = 0; i < 6; i++) {
        int y = 40 + 28 * i;
        box(8, y - 3, 86, 19, BAR);
        txt(51 - tw(HELP[pg][i][0]) / 2, y, &FONT_XS, HELP[pg][i][0], INK);
        txt(102, y, &FONT_XS, HELP[pg][i][1], INK);
    }
    box(8, 212, 224, 1, DIM);
    txt(8, 220, &FONT_XS, "HOME: EXIT", SOFT);
    txt(232 - tw("GLO: NEXT"), 220, &FONT_XS, "GLO: NEXT", INK);
}
static void paint_glo(void)
{
    if (ui.help < NHELP) { paint_help(); return; }
    static const char *const BN[7] = {"PIANO", "DRONE", "SUB", "PAD", "FX", "REVERB", "DOUBLER"};
    char t[20]; uint32_t c = plat_cpu_pct();
    txt(8, 2, &FONT_B, "GLO", INK);
    spaced(60, 6, "LOAD", SOFT, 1);
    spaced(60 + spaced_w("LOAD", 1) + 8, 6, "DIAGNOSTIC", SOFT, 1);
    num(t, c); cat(t, "%");
    txt(8, 24, &FONT_B, t, c > 85 ? RUST : c > 60 ? INK : SPALE);
    spaced(8, 46, "CPU", SOFT, 1);
    for (int i = 0; i < 80; i++) {                         /* the strip, oldest on the left */
        if (glo_hn < 80u && (uint32_t)i >= glo_hn) break;
        uint32_t k = glo_hn < 80u ? (uint32_t)i : (glo_hn + (uint32_t)i) % 80u;
        int h = glo_hist[k] * 36 / 100;
        box(76 + i * 2, 62 - h, 2, h + 1, glo_hist[k] > 85 ? RUST : SCOL[S_SUB]);
    }
    box(76, 25, 160, 1, DIM);                               /* 100% */
    for (int i = 0; i < 7; i++) {                           /* the blocks that can be switched off: the voices, the effects, and the drone's doubler */
        int x = 6 + (i / 4) * 116, y = 73 + (i % 4) * 10, off = dbg_off >> i & 1;
        spaced(x + 6, y, BN[i], i == ui.glo_cur ? INK : (i > 5 ? DIM : SOFT), 1);
        spaced(x + 12 + spaced_w(BN[i], 1), y, off ? "OFF" : "ON", off ? RUST : SPALE, 1);
        if (i == ui.glo_cur) box(x, y + 4, 3, 3, INK);
    }
    box(8, 112, 224, 1, BAR);
    spaced(8, 118, "PEAK", SOFT, 1); num(t, glo_peak); cat(t, "%"); txt(8, 128, &FONT_B, t, INK);
    spaced(62, 118, "XRUNS", SOFT, 1); num(t, plat_xruns()); txt(62, 128, &FONT_B, t, plat_xruns() ? RUST : INK);
    spaced(118, 118, "DRAW MS", SOFT, 1); num(t, glo_davg / 10u); cat(t, "."); { char u[4]; num(u, glo_davg % 10u); cat(t, u); } txt(118, 128, &FONT_B, t, INK);
    spaced(198, 118, "MAX", SOFT, 1); num(t, glo_dmax / 10u); txt(198, 128, &FONT_B, t, INK);
    box(8, 152, 224, 1, BAR);
    spaced(8, 158, "STEP", SOFT, 1); num(t, (uint32_t)(slot_len * 10.0f + 0.5f) / 10u); cat(t, "."); { char u[4]; num(u, (uint32_t)(slot_len * 10.0f + 0.5f) % 10u); cat(t, u); } cat(t, " S"); txt(8, 168, &FONT_XS, t, INK);
    spaced(66, 158, "MODE", SOFT, 1); txt(66, 168, &FONT_XS, MNAME[emode(&lang, lang.mode, 0)], INK);
    spaced(130, 158, "WORDS", SOFT, 1); num(t, (uint32_t)words_apart()); cat(t, "%"); txt(130, 168, &FONT_XS, t, INK);
    spaced(190, 158, "LAYERS", SOFT, 1); num(t, (uint32_t)drone_layers()); txt(190, 168, &FONT_XS, t, INK);
    spaced(8, 188, "HUMOURS", SOFT, 1);
    for (int i = 0; i < NS; i++) {
        int x = 8 + i * 57, v = (int)(lang.mood[i] * 100.0f + 0.5f);
        box(x, 202, 50, 3, BAR); box(x, 202, v / 2, 3, SCOL[i]);
        num(t, (uint32_t)v); txt(x, 208, &FONT_XS, t, i == lang.holder ? INK : SOFT);
    }
    spaced_c(120, 226, "SELECT: BLOCK   K1: ON/OFF", DIM, 1);
}

/* ---- the intro: the diamond of the home, its contour lit, BABEL inside; the contour draws in and the home begins. The music is the home's: it never waits. ---- */
#ifndef INTRO_STYLE
#define INTRO_STYLE 2                                    /* 1: the lines of rule draw in through the diamond to its centre; 2: they draw in only as far as its frame */
#endif
#define INTRO_END 8400u

static int ramp(uint32_t t, uint32_t a, uint32_t b) { return t <= a ? 0 : t >= b ? 256 : (int)((t - a) * 256u / (b - a)); }          /* 0..256 between a and b */
static int ease(int k) { return k * k * (768 - 2 * k) >> 16; }                                                                   /* smoothstep of 0..256 */

static int intro_t(void)     /* the intro's own clock: it counts the time of the frames it was drawn in (a stall or a jump of the platform's clock, as in the browser emulator's start, does not eat it) */
{
    if (!intro_on) return -1;
    uint32_t now = plat_ms(), d = intro_last ? now - intro_last : 0u; intro_last = now;
    intro_acc += d > 100u ? 100u : d;
    if (intro_acc >= INTRO_END) { intro_on = 0; first_talk = 1; return -1; }
    return (int)intro_acc;
}

/* the dimming of the home under the intro: all, until the contour starts to draw in */
static int intro_home_fade(int t) { return t < 0 ? 0 : 256 - ease(ramp((uint32_t)t, 5600u, 8000u)); }

static void big_text(int cx, int y, const char *s, uint16_t c, int gap)
{
    int w = -gap; for (const char *p = s; *p; p++) { char t[2] = {*p, 0}; w += text_w(&APP_BIG_FONT, t) + gap; }
    int x = cx - w / 2;
    for (const char *p = s; *p; p++) { char t[2] = {*p, 0}; cv_text(x, y + band_o, &APP_BIG_FONT, t, c); x += text_w(&APP_BIG_FONT, t) + gap; }
}

static void paint_intro(int t)
{
    uint32_t ut = (uint32_t)t;
    int appear = ease(ramp(ut, 0u, 700u));
    static const int CXI[NS] = {0, -CELL, 0, CELL}, CYI[NS] = {-CELL, 0, CELL, 0};
    fade_k = 0;
    if (ut < 8100u) {                                                /* the diamond's own frame, as in the home (its outer edges), which stays where it is */
        static const int E0[NS] = {0, 0, 2, 1}, E1[NS] = {1, 3, 3, 2};     /* the two outer edges of each cell: 0 TL, 1 TR, 2 BR, 3 BL */
        for (int i = 0; i < NS; i++) {
            float cx = (float)(CX + CXI[i]), cy = (float)(CY + CYI[i]), a = (float)(CELL - 1);
            float vx[4][4] = {{cx - a, cy, cx, cy - a}, {cx, cy - a, cx + a, cy}, {cx + a, cy, cx, cy + a}, {cx, cy + a, cx - a, cy}};
            uint16_t col = mixc(GROUND, mixc(GROUND, SCOL[i], 90 + 0), appear);
            const int ed[2] = {E0[i], E1[i]};
            for (int q = 0; q < 2; q++) { float *e = vx[ed[q]]; aline(e[0], e[1], e[2], e[3], col); }
        }
    }
    {   /* the lines of a humour that has ruled for long, round the diamond: lit to the full, and passing from colour to colour; later they draw in */
        float phase = (float)ut / 1500.0f;
        for (int k = 1; k <= 3; k++) {
            float r0 = (float)(2 * CELL + 3 * k), target = INTRO_STYLE == 1 ? 0.0f : (float)(2 * CELL - 1);
            uint32_t s0 = 5600u + (uint32_t)(k - 1) * 250u;
            float p = (float)ease(ramp(ut, s0, s0 + 1700u)) / 256.0f;
            float r = r0 + (target - r0) * p;
            int br = (256 - 60 * k) * appear / 256;
            br = (int)((float)br * (1.0f - p));
            if (br <= 2 || r < 2.0f) continue;
            float f = phase - (float)k * 0.12f; if (f < 0) f += 400.0f;
            int ci = (int)f; float fr = f - (float)ci;
            uint16_t c = mixc(SCOL[ci & 3], SCOL[(ci + 1) & 3], (int)(fr * 256.0f));
            c = mixc(GROUND, c, br);
            aline((float)CX - r, (float)CY, (float)CX, (float)CY - r, c); aline((float)CX, (float)CY - r, (float)CX + r, (float)CY, c);
            aline((float)CX + r, (float)CY, (float)CX, (float)CY + r, c); aline((float)CX, (float)CY + r, (float)CX - r, (float)CY, c);
        }
    }
    int ta = ease(ramp(ut, 400u, 1500u)) * (256 - ease(ramp(ut, 5000u, 5900u))) / 256;     /* the name */
    int tb = ease(ramp(ut, 1500u, 2600u)) * (256 - ease(ramp(ut, 5000u, 5700u))) / 256;    /* what it is */
    int tc = ease(ramp(ut, 2400u, 3500u)) * (256 - ease(ramp(ut, 5000u, 5700u))) / 256;    /* who made it */
    if (ta > 0) big_text(CX, CY - 24, "BABEL", mixc(GROUND, INK, ta), 4);
    if (tc > 0) txt(CX - tw("A GENERATIVE SYNTH BY ALB:BIS") / 2, 222, &FONT_XS, "A GENERATIVE SYNTH BY ALB:BIS", mixc(GROUND, SOFT, tc * 200 / 256));
    if (tb > 0) {
        uint16_t c = mixc(GROUND, SOFT, tb);
        txt(CX - tw("FROM LANGUAGE") / 2, CY + 12, &FONT_XS, "FROM LANGUAGE", c);
        txt(CX - tw("TO MUSIC") / 2, CY + 24, &FONT_XS, "TO MUSIC", c);
    }
}

static void draw(void)
{
    int tk = 0;
    {   uint32_t now = plat_ms();
        if (tw_out) {
            uint32_t t = now - tw_out;
            if (t >= 1400u) { tw_out = 0; reset_req = make_seed(); page(PG_HOME); app_say("A NEW WORLD", ""); home_in = now | 1u; tk = 256; }
            else tk = ease(ramp(t, 0u, 1400u));
        }
        if (!tw_out && home_in) {
            uint32_t t = now - home_in;
            if (t >= 2200u) home_in = 0; else tk = 256 - ease(ramp(t, 0u, 2200u));
        }
    }
    int it = ui.page == PG_HOME ? intro_t() : -1;
    for (int b = 0; b < 2; b++) {
        cv_begin(240, 120, GROUND);
        band_o = -120 * b;
        fade_k = it >= 0 ? intro_home_fade(it) : tk;
        if (ui.page == PG_FX) paint_fx(); else if (ui.page == PG_EDIT) paint_edit(); else if (ui.page == PG_INS) paint_ins(); else if (ui.page == PG_ENV) paint_env(); else if (ui.page == PG_SING) paint_sing(); else if (ui.page == PG_LFO) paint_lfo(); else if (ui.page == PG_TOWER) paint_tower(); else if (ui.page == PG_GLO) paint_glo(); else paint_home();
        fade_k = 0;
        if (it >= 0) paint_intro(it);
        cv_blit(0, 120u * (uint32_t)b);
    }
}

void app_input_only(void) { input(); }

void app_splash(void) { lcd_fill(0, 0, 240, 240, GROUND); }
void app_ui_init(void) { lcd_fill(0, 0, 240, 240, GROUND); }

void app_frame(void)
{
    input();
    if (event.kind >= EV_LEARN && event.kind <= EV_SAME && event.at != glow_at) { glow_at = event.at; glow_ms = plat_ms(); glow_from = event.from; glow_to = event.to; glow_pos = event.pos; glow_c = event.c; glow_v = event.v; glow_kind = event.kind; }
    {   /* the screen is slow ambient: 10 pictures a second, 25 while a syllable is crossing or something was just said */
        uint32_t now = plat_ms(), gap = (glow_at != 0xFFFFFFFFu && now - glow_ms < 1600u) || ui.msg_until > now || now - pre_ms < 2000u || intro_on || ui.page == PG_TOWER || ui.page == PG_EDIT || home_in ? 40u : 100u;
        if (ui.page == PG_GLO) glo_sample(now);
        if (now - last_draw >= gap) {
            last_draw = now;
            uint32_t t0 = plat_ticks24(); draw();
            uint32_t us10 = (plat_ticks24() - t0) / (PLAT_TICKS_PER_US * 100u);       /* in tenths of a millisecond */
            if (us10 > glo_dmax) glo_dmax = us10;
            glo_dsum += us10; if (++glo_dn >= 16u) { glo_davg = glo_dsum / glo_dn; glo_dsum = glo_dn = 0; }
        }
    }
    for (int i = 0; i < NS; i++) vu[i] *= 0.9f;
    uint32_t lit = 0, bl = (frozen ? 1u << B_REC : 0u) | (playing ? 1u << B_PLAY : 0u) | (ui.page == PG_FX ? 1u << B_FX : 0u) | (ui.page == PG_EDIT ? 1u << B_EDIT : 0u) | (ui.page == PG_INS ? 1u << B_SEL : 0u) | (ui.page == PG_ENV ? 1u << B_ENV : 0u) | (ui.page == PG_SING || lang.arp[0] ? 1u << B_ARP : 0u) | (ui.page == PG_TOWER ? 1u << B_SEQ : 0u) | (ui.page == PG_LFO || lang.lfo[2] ? 1u << B_LFO : 0u) | (ui.page == PG_GLO ? 1u << B_GLO : 0u);
    for (int i = 0; i < NT; i++) if (ui.fx_lat[i]) bl |= 1u << B_FX;
    if (ui.page == PG_FX) lit = fx_shown() | (fx_shown() ? 1u << FX_CLEAR : 0u);
    else { uint32_t nw = plat_ms(); for (int k = 0; k < NKEYS; k++) if (nw - pn_key_ms[k] < 400u) lit |= 1u << k; }   /* the keys the piano is playing, whoever plays it */
    plat_glow(1);
    plat_leds(bl, lit);
}
