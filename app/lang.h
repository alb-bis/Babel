/* SPDX-License-Identifier: GPL-3.0-only */
/* The language: six speakers (instruments) with their words, and how words pass between them and change on the way.
 * A word is one bar: syllables on sixteenth steps, each a consonant (the attack), a vowel (the colour) and a degree.
 * After the agent-based "Language Evolution Simulation" of fatiherikli, as forked by benjl; rewritten, not copied. */
#pragma once
#include <stdint.h>
#if __has_include(<string.h>)
#include <string.h>              /* on the device the platform's libc.c, included before the app, stands in */
#endif

enum { S_KICK, S_SNARE, S_HATS, S_BASS, S_PAD, S_LEAD, NS };
enum { C_M, C_N, C_L, C_T, C_K, C_S, NCONS };          /* from the softest attack to the noisiest */
enum { V_U, V_O, V_A, V_E, V_I, NVOW };                /* from dark to bright: a shift moves one place */
#define MAXSYL 6
#define MAXW 8

typedef struct { uint8_t step, c, v; int8_t deg; } syl_t;
typedef struct { uint8_t n; syl_t s[MAXSYL]; } word_t;
typedef struct { word_t w[MAXW]; uint8_t age[MAXW]; uint8_t n, cur, muted, alone; } speaker_t;
typedef struct {
    speaker_t sp[NS];
    uint8_t mutate, contact, memory, prestige;          /* 0..100 */
    uint32_t gen, bars, rnd;
} lang_t;

/* what happened last, for the screen */
enum { EV_NONE, EV_LEARN, EV_SHIFT };
typedef struct { uint8_t kind, from, to, a, b; word_t word; uint32_t at; } event_t;

static const char CONS_CH[NCONS] = {'m', 'n', 'l', 't', 'k', 's'};
static const char VOW_CH[NVOW] = {'u', 'o', 'a', 'e', 'i'};
static const char *const SNAME[NS] = {"KICK", "SNARE", "HATS", "BASS", "PAD", "LEAD"};

/* each speaker's accent: the sounds it drifts back to, and the shape its role allows */
static const uint8_t HOME_C[NS] = {C_T, C_K, C_S, C_M, C_M, C_N};
static const uint8_t HOME_V[NS] = {V_O, V_A, V_I, V_U, V_O, V_E};
static const uint8_t ROLE_MAX[NS] = {6, 4, 6, 5, 2, 6};
static const uint8_t ROLE_MIN[NS] = {2, 1, 2, 2, 1, 2};
static const uint8_t ROLE_GRID[NS] = {2, 1, 1, 1, 4, 1};   /* the steps it may speak on */

static uint32_t lr_next(lang_t *g) { g->rnd = g->rnd * 1664525u + 1013904223u; return g->rnd >> 8; }
static int lr_n(lang_t *g, int n) { return (int)(lr_next(g) % (uint32_t)n); }
static int lr_pc(lang_t *g, int percent) { return lr_n(g, 100) < percent; }

static void word_set(word_t *w, int n, const uint8_t *step, int c, int v, const int8_t *deg)
{
    memset(w, 0, sizeof *w);
    w->n = (uint8_t)n;
    for (int i = 0; i < n; i++) { w->s[i].step = step[i]; w->s[i].c = (uint8_t)c; w->s[i].v = (uint8_t)v; w->s[i].deg = deg ? deg[i] : 0; }
}

static void lang_reset(lang_t *g, uint32_t seed)
{
    static const uint8_t ST[NS][6] = {{0, 4, 8, 12}, {4, 12}, {2, 6, 10, 14}, {0, 3, 10}, {0}, {2, 5, 8, 11}};
    static const uint8_t N[NS] = {4, 2, 4, 3, 1, 4};
    static const int8_t DG[NS][6] = {{0}, {0}, {0}, {0, 0, -2}, {0}, {4, 2, 3, 0}};
    uint8_t keep[4] = {g->mutate, g->contact, g->memory, g->prestige};
    memset(g, 0, sizeof *g);
    g->mutate = keep[0]; g->contact = keep[1]; g->memory = keep[2]; g->prestige = keep[3];
    g->rnd = seed;
    for (int i = 0; i < NS; i++) { g->sp[i].n = 1; word_set(&g->sp[i].w[0], N[i], ST[i], HOME_C[i], HOME_V[i], DG[i]); }
}

/* puts a word in the shape its new speaker can say: on its grid, in order, one syllable a step, within its length */
static void adapt(int who, word_t *w)
{
    word_t o;
    memset(&o, 0, sizeof o);
    for (int st = 0; st < 16 && o.n < ROLE_MAX[who]; st += ROLE_GRID[who])
        for (int i = 0; i < w->n; i++) {
            int at = w->s[i].step - w->s[i].step % ROLE_GRID[who];
            if (who == S_SNARE && at == 0) at = 4;            /* the snare answers: never on the one */
            if (at == st) { o.s[o.n] = w->s[i]; o.s[o.n].step = (uint8_t)st; o.n++; break; }
        }
    while (o.n < ROLE_MIN[who]) {                            /* too short to be heard: say it again, half a bar on */
        int st = ((o.n ? o.s[o.n - 1].step : 0) + 8) % 16, at = 0;
        while (at < o.n && o.s[at].step < st) at++;
        if (at < o.n && o.s[at].step == st) break;
        syl_t y = o.n ? o.s[0] : (syl_t){0, HOME_C[who], HOME_V[who], 0};
        for (int i = o.n; i > at; i--) o.s[i] = o.s[i - 1];
        y.step = (uint8_t)st; o.s[at] = y; o.n++;
    }
    if (who == S_KICK && o.n && o.s[0].step != 0) o.s[0].step = 0;   /* the kick keeps the downbeat */
    *w = o;
}

/* one mishearing: a sound slides to its neighbour, a syllable moves, drops out or changes pitch */
static void mishear(lang_t *g, word_t *w)
{
    if (!w->n) return;
    syl_t *y = &w->s[lr_n(g, w->n)];
    int up = lr_pc(g, 50) ? 1 : -1;
    switch (lr_n(g, 6)) {
    case 0: y->v = (uint8_t)(y->v + up < 0 ? 1 : y->v + up >= NVOW ? NVOW - 2 : y->v + up); break;
    case 1: y->c = (uint8_t)(y->c + up < 0 ? 1 : y->c + up >= NCONS ? NCONS - 2 : y->c + up); break;
    case 2: y->step = (uint8_t)((y->step + 16 + up) % 16); break;
    case 3: y->deg = (int8_t)(y->deg + up * (1 + lr_n(g, 2))); if (y->deg > 7) y->deg = 4; if (y->deg < -3) y->deg = 0; break;
    case 4: if (w->n > 1) { int i = w->n - 1; w->n = (uint8_t)i; } break;              /* truncation */
    default: if (w->n < MAXSYL) { syl_t e = w->s[w->n - 1]; e.step = (uint8_t)((e.step + 2 + lr_n(g, 3)) % 16); w->s[w->n++] = e; } break;
    }
}

/* compounding: the first half of the bar as the listener says it, the second half as it has just heard it */
static void compound(word_t *w, const word_t *mine)
{
    word_t o;
    memset(&o, 0, sizeof o);
    for (int i = 0; i < mine->n && o.n < MAXSYL; i++) if (mine->s[i].step < 8) o.s[o.n++] = mine->s[i];
    for (int i = 0; i < w->n && o.n < MAXSYL; i++) if (w->s[i].step >= 8) o.s[o.n++] = w->s[i];
    if (o.n) *w = o;
}

static int similarity(const word_t *a, const word_t *b)      /* 0..100: same steps with the same vowels */
{
    int same = 0, n = a->n > b->n ? a->n : b->n;
    for (int i = 0; i < a->n; i++)
        for (int j = 0; j < b->n; j++)
            if (a->s[i].step == b->s[j].step) same += a->s[i].v == b->s[j].v ? 2 : 1;
    return n ? same * 50 / n : 0;
}

static int capacity(const lang_t *g) { return 2 + g->memory * (MAXW - 2) / 100; }

static int word_same(const word_t *a, const word_t *b)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    for (uint32_t i = 0; i < sizeof *a; i++) if (x[i] != y[i]) return 0;
    return 1;
}

static int find_word(const speaker_t *p, const word_t *w)
{
    for (int i = 0; i < p->n; i++) if (word_same(&p->w[i], w)) return i;
    return -1;
}

static int remember(lang_t *g, int who, const word_t *w)     /* the slot it is kept in; the oldest one is forgotten */
{
    speaker_t *p = &g->sp[who];
    int at = find_word(p, w), cap = capacity(g);
    if (at < 0) {
        while (p->n > cap) {                                 /* MEMORY was turned down */
            int drop = p->cur == p->n - 1 ? 0 : p->n - 1;
            p->w[drop] = p->w[p->n - 1]; p->age[drop] = p->age[p->n - 1];
            if (p->cur == p->n - 1) p->cur = (uint8_t)drop;
            p->n--;
        }
        if (p->n < cap) at = p->n++;
        else {
            at = p->cur ? 0 : 1;
            for (int i = 0; i < p->n; i++) if (i != p->cur && p->age[i] > p->age[at]) at = i;
        }
        p->w[at] = *w;
    }
    p->age[at] = 0;
    return at;
}

/* one conversation: from says its word, to catches it, maybe wrongly */
static void teach(lang_t *g, int from, int to, event_t *ev)
{
    speaker_t *a = &g->sp[from], *b = &g->sp[to];
    word_t w = a->w[a->cur];
    if (lr_pc(g, g->mutate)) mishear(g, &w);
    if (lr_pc(g, g->mutate / 2)) mishear(g, &w);
    if (lr_pc(g, g->mutate / 4)) compound(&w, &b->w[b->cur]);
    for (int i = 0; i < w.n; i++) {                          /* the listener's accent */
        if (lr_pc(g, 30)) w.s[i].c = HOME_C[to];
        if (lr_pc(g, 15)) w.s[i].v = HOME_V[to];
    }
    if (similarity(&w, &a->w[a->cur]) > 80) {                /* too alike: the listener sets itself apart */
        mishear(g, &w);
        if (w.n) w.s[lr_n(g, w.n)].v = HOME_V[to];
    }
    adapt(to, &w);
    int at = remember(g, to, &w);
    if (lr_pc(g, 25 + g->prestige * 3 / 4)) b->cur = (uint8_t)at;    /* PRESTIGE: how readily the new word is used */
    g->gen++;
    if (ev) { ev->kind = EV_LEARN; ev->from = (uint8_t)from; ev->to = (uint8_t)to; ev->word = w; ev->at = g->bars; }
}

static int pick_listener(lang_t *g, int from)
{
    int list[NS], n = 0, reach = g->contact < 34 ? 1 : g->contact < 67 ? 2 : NS;
    for (int i = 0; i < NS; i++) {
        int d = i > from ? i - from : from - i;
        if (NS - d < d) d = NS - d;
        if (i != from && d <= reach && !g->sp[i].alone && !g->sp[i].muted) list[n++] = i;
    }
    return n ? list[lr_n(g, n)] : -1;
}

static int pick_speaker(lang_t *g)
{
    int list[NS], n = 0;
    for (int i = 0; i < NS; i++) if (!g->sp[i].alone && !g->sp[i].muted) list[n++] = i;
    return n ? list[lr_n(g, n)] : -1;
}

/* at every bar line: who talks, what is forgotten, which sounds shift */
static void lang_bar(lang_t *g, event_t *ev)
{
    g->bars++;
    if (g->bars <= 4) return;                                /* four bars as they were born, to hear them apart */
    for (int i = 0; i < NS; i++) {
        speaker_t *p = &g->sp[i];
        for (int k = 0; k < p->n; k++) if (p->age[k] < 255) p->age[k]++;
        if (p->n > 1 && lr_pc(g, g->memory / 12)) p->cur = (uint8_t)lr_n(g, p->n);   /* an old word comes back */
    }
    if (!(g->bars & 1u) && lr_pc(g, g->contact)) {
        int from = pick_speaker(g);
        int to = from >= 0 ? pick_listener(g, from) : -1;
        if (to >= 0) teach(g, from, to, ev);
    }
    if (!(g->bars % 16u) && lr_pc(g, g->mutate)) {           /* a sound law: one vowel changes everywhere in a dialect */
        int who = lr_n(g, NS);
        speaker_t *p = &g->sp[who];
        int a = p->w[p->cur].n ? p->w[p->cur].s[0].v : V_A, b = a == NVOW - 1 ? a - 1 : a == 0 ? 1 : a + (lr_pc(g, 50) ? 1 : -1);
        for (int k = 0; k < p->n; k++)
            for (int i = 0; i < p->w[k].n; i++) if (p->w[k].s[i].v == a) p->w[k].s[i].v = (uint8_t)b;
        g->gen++;
        if (ev) { ev->kind = EV_SHIFT; ev->from = ev->to = (uint8_t)who; ev->a = (uint8_t)a; ev->b = (uint8_t)b; ev->at = g->bars; }
    }
}
