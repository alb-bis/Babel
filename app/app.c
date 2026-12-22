/* SPDX-License-Identifier: GPL-3.0-only */
/* BABEL: six instruments that teach each other their words. The screen (CHOIR: a row a speaker) and the panel. */
#include "engine.h"
#include "jost.h"

#define SAVE_MAGIC 0x42424C31u           /* "BBL1" */
typedef struct { uint32_t magic; uint8_t bpm; lang_t lang; } save_t;
static save_t save;

static struct {
    char msg[40];
    uint32_t msg_until, keys, btn, frame;
} ui;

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
    if (ann_on()) ann_say(ui.msg, 0, ANN_NOW);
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
        for (int k = 0; k < 4; k++)                  /* the sampled hats, at the full rate */
            lr[2 * i + k] += (int32_t)(hs_out[k / 2] * 0.7f * g);
    }
}

void app_panic(void) { playing = 0; engine_silence(); }

/* ------------------------------------------------------------------ state --- */
static int save_ok(void)
{
    if (save.magic != SAVE_MAGIC || save.bpm < 70 || save.bpm > 140) return 0;
    const lang_t *g = &save.lang;
    if (g->mutate > 100 || g->contact > 100 || g->memory > 100 || g->prestige > 100) return 0;
    for (int i = 0; i < NS; i++) {
        const speaker_t *p = &g->sp[i];
        if (p->n < 1 || p->n > MAXW || p->cur >= p->n) return 0;
        for (int k = 0; k < p->n; k++) {
            if (p->w[k].n > MAXSYL) return 0;
            for (int j = 0; j < p->w[k].n; j++)
                if (p->w[k].s[j].c >= NCONS || p->w[k].s[j].v >= NVOW || p->w[k].s[j].step >= 16) return 0;
        }
    }
    return 1;
}

void app_init(void)
{
    if (plat_store_load(OBJ_SETTINGS, &save, sizeof save) == (int)sizeof save && save_ok()) {
        lang = save.lang;
        bpm = save.bpm;
    } else
        engine_reset(0xBABE1u);
}

/* ------------------------------------------------------------------ panel --- */
static const uint8_t WHITE[16] = PLAT_WHITE_KEYS;

static void knob(uint8_t *v, int d)
{
    if (d) *v = (uint8_t)clamp((int32_t)*v + d * 2, 0, 100);
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), down = btn & ~ui.btn, kdown = keys & ~ui.keys;
    ui.btn = btn; ui.keys = keys;
    if (down >> B_PLAY & 1u) {
        playing = !playing;
        if (playing) { step_count = 0; step_left = 0.0f; }
        app_say(playing ? "PLAY" : "STOP", "");
    }
    if (down >> B_REC & 1u) { frozen = !frozen; app_say(frozen ? "LANGUAGE FROZEN" : "LANGUAGE ALIVE", ""); }
    if (down >> B_ARP & 1u) { reset_req = plat_ms() | 1u; app_say("A NEW WORLD", ""); }
    if (down >> B_SAVE & 1u) {
        save.magic = SAVE_MAGIC; save.bpm = bpm; save.lang = lang;
        app_say(plat_store_save(OBJ_SETTINGS, &save, sizeof save) ? "SAVE FAILED" : "SAVED", "");
    }
    for (int k = 0; k < NS; k++) {
        if (kdown >> WHITE[k] & 1u) { teach_req = (int8_t)k; app_say(SNAME[k], "SPEAKS"); }
        if (kdown >> WHITE[8 + k] & 1u) { lang.sp[k].alone ^= 1; app_say(SNAME[k], lang.sp[k].alone ? "IS AN ISLAND" : "REJOINS"); }
    }
    static const uint8_t BLACK[11] = PLAT_BLACK_KEYS;
    for (int k = 0; k < NS; k++)
        if (kdown >> BLACK[k] & 1u) { lang.sp[k].muted ^= 1; app_say(SNAME[k], lang.sp[k].muted ? "MUTED" : "ON"); }
    knob(&lang.mutate, plat_enc(EN_K1));
    knob(&lang.contact, plat_enc(EN_K2));
    knob(&lang.memory, plat_enc(EN_K3));
    knob(&lang.prestige, plat_enc(EN_K4));
    int d = plat_enc(EN_SELECT);
    if (d) bpm = (uint8_t)clamp(bpm + d, 70, 140);
    plat_enc(EN_ALGO); plat_enc(EN_PRESET);
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------------- screen --- */
#define GROUND RGB(10, 15, 12)
#define INK    RGB(220, 220, 198)
#define SOFT   RGB(141, 149, 155)
#define DIM    RGB(60, 70, 66)
#define BAR    RGB(31, 42, 38)
#define RUST   RGB(200, 96, 60)
static const uint16_t SCOL[NS] = {RGB(224, 122, 82), RGB(143, 184, 232), RGB(214, 210, 154), RGB(108, 192, 184), RGB(201, 184, 232), RGB(229, 154, 171)};

static int band_o;
static void txt(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y + band_o, f, s, c); }
static void box(int x, int y, int w, int h, uint16_t c) { cv_rect(x, y + band_o, w, h, c); }
static void line(int x, int y, int x2, int y2, uint16_t c) { cv_line(x, y + band_o, x2, y2 + band_o, c); }

static void num(char *d, uint32_t v)
{
    char t[11]; int n = 0;
    do t[n++] = (char)('0' + v % 10u); while ((v /= 10u) && n < 10);
    while (n) *d++ = t[--n];
    *d = 0;
}
static void cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }

static void syllable(const syl_t *y, char *o) { o[0] = CONS_CH[y->c]; o[1] = VOW_CH[y->v]; o[2] = 0; }

/* a word, its syllables joined by a dot; at most four fit, the rest is a mark */
static void word(int x, int y, const word_t *w, uint16_t c)
{
    for (int k = 0; k < w->n && k < 4; k++) {
        char s[3];
        syllable(&w->s[k], s);
        txt(x, y, &FONT_XS, s, c);
        x += text_w(&FONT_XS, s) + 1;
        if (k < w->n - 1) { box(x + 1, y + 7, 2, 2, c); x += 5; }
    }
    if (w->n > 4) txt(x, y, &FONT_XS, "+", c);
}

/* the sound's shape on the bar: each speaker draws a syllable its own way */
static void wave(int who, const word_t *w, int y, uint16_t c)
{
    int x0 = 120, px = x0;
    for (int k = 0; k < w->n; k++) {
        const syl_t *s = &w->s[k];
        int x = x0 + s->step * 7, h = 4 + s->v;
        if (x < px) x = px;
        line(px, y, x, y, c);
        switch (who) {
        case S_KICK: line(x, y, x + 3, y + h, c); line(x + 3, y + h, x + 5, y + h, c); line(x + 5, y + h, x + 7, y, c); break;
        case S_SNARE: line(x, y, x + 1, y - h, c); line(x + 1, y - h, x + 3, y + h, c); line(x + 3, y + h, x + 5, y - h / 2, c); line(x + 5, y - h / 2, x + 7, y, c); break;
        case S_HATS: line(x, y, x + 1, y - h, c); line(x + 1, y - h, x + 2, y + h / 2, c); line(x + 2, y + h / 2, x + 7, y, c); break;
        case S_BASS: line(x, y, x + 2, y - h, c); line(x + 2, y - h, x + 5, y - h, c); line(x + 5, y - h, x + 7, y, c); break;
        case S_PAD:  line(x, y, x + 7, y - h, c); line(x + 7, y - h, x + 21, y - h, c); line(x + 21, y - h, x + 28, y, c); x += 21; break;
        default:     line(x, y, x + 2, y - h - s->deg / 2, c); line(x + 2, y - h - s->deg / 2, x + 3, y + 3, c); line(x + 3, y + 3, x + 7, y, c); break;
        }
        px = x + 7;
    }
    if (px < x0 + 112) line(px, y, x0 + 112, y, c);
}

static void event_text(char *t)
{
    t[0] = 0;
    if (event.kind == EV_LEARN) {
        cat(t, SNAME[event.to]); cat(t, " learns ");
        for (int k = 0; k < event.word.n && k < 3; k++) { char s[3]; syllable(&event.word.s[k], s); if (k) cat(t, "-"); cat(t, s); }
        cat(t, " from "); cat(t, SNAME[event.from]);
    } else if (event.kind == EV_SHIFT) {
        char a[2] = {VOW_CH[event.a], 0}, b[2] = {VOW_CH[event.b], 0};
        cat(t, "SOUND SHIFT  "); cat(t, SNAME[event.to]); cat(t, ": "); cat(t, a); cat(t, " > "); cat(t, b);
    } else
        cat(t, "Six voices, six dialects");
}

static void paint(void)
{
    static const char *const KN[4] = {"MUTATE", "CONTACT", "MEMORY", "PRESTIGE"};
    const uint8_t kv[4] = {lang.mutate, lang.contact, lang.memory, lang.prestige};
    char t[64], g[16];
    txt(8, 3, &FONT_B, "BABEL", INK);
    num(g, lang.gen);
    txt(232 - text_w(&FONT_XS, g), 7, &FONT_XS, g, INK);
    txt(232 - text_w(&FONT_XS, g) - text_w(&FONT_XS, "GEN "), 7, &FONT_XS, "GEN ", SOFT);
    if (frozen) txt(96, 7, &FONT_XS, "FROZEN", RUST);
    int st = (int)(now_step % 16u);
    if (playing) box(120 + st * 7, 25, 6, 2, SOFT);
    for (int i = 0; i < NS; i++) {
        const speaker_t *p = &lang.sp[i];
        int y = 29 + 23 * i;
        uint16_t c = p->muted ? DIM : SCOL[i];
        if (vu[i] > 0.4f && !p->muted) box(2, y + 3, 2, 10, c);
        txt(7, y + 1, &FONT_XS, SNAME[i], p->muted ? DIM : SOFT);
        word(49, y + 1, &p->w[p->cur], c);
        wave(i, &p->w[p->cur], y + 9, c);
        if (p->alone) box(44, y + 7, 3, 3, RUST);
    }
    if (event.kind == EV_LEARN && lang.bars - event.at < 2u) {       /* who is teaching whom */
        int a = 38 + 23 * event.from, b = 38 + 23 * event.to;
        line(238, a, 238, b, INK); line(234, a, 238, a, INK); line(234, b, 238, b, INK);
        line(234, b, 236, b - 2, INK); line(234, b, 236, b + 2, INK);
    }
    box(6, 169, 228, 19, BAR);
    if (ui.msg_until > plat_ms()) { t[0] = 0; cat(t, ui.msg); } else event_text(t);
    txt(120 - text_w(&FONT_XS, t) / 2, 172, &FONT_XS, t, INK);
    for (int k = 0; k < 4; k++) {
        static const uint8_t KX[4] = {5, 61, 123, 182};
        int x = KX[k];
        txt(x, 196, &FONT_XS, KN[k], INK);
        num(g, kv[k]);
        txt(x, 212, &FONT_XS, g, SOFT);
        box(x, 229, 50, 5, BAR);
        box(x, 229, kv[k] / 2, 5, RUST);
    }
}

static void draw(void)
{
    for (int band = 0; band < 2; band++) {
        cv_begin(240, 120, GROUND);
        band_o = -120 * band;
        paint();
        cv_blit(0, 120u * (uint32_t)band);
    }
}

void app_splash(void) { lcd_fill(0, 0, 240, 240, GROUND); }
void app_ui_init(void) { lcd_fill(0, 0, 240, 240, GROUND); }

void app_frame(void)
{
    input();
    if (!(ui.frame++ & 1u)) draw();
    for (int i = 0; i < NS; i++) vu[i] *= 0.85f;
    uint32_t lit = 0;
    for (int k = 0; k < NS; k++) {
        if (vu[k] > 0.4f) lit |= 1u << WHITE[k];
        if (!lang.sp[k].alone) lit |= 1u << WHITE[8 + k];
    }
    plat_glow(1);
    plat_leds((frozen ? 1u << B_REC : 0u) | (playing ? 1u << B_PLAY : 0u), lit);
}
