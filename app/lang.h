/* SPDX-License-Identifier: GPL-3.0-only */
/* The language: four voices, each with a word of three syllables, and how the words pass between them and change on the way.
 * A syllable is a consonant (the attack), a vowel (the colour) and a degree of the mode (the pitch). The voices are the four
 * humours: PIANO (air, sanguine), DRONE (fire, choleric), SUB (earth, melancholic), PAD (water, phlegmatic). The one holding the
 * prestige (RENOVAT) teaches more, and the longer it holds it the more its humour takes over the sound (mood).
 * Whatever is said stays harmonious: a degree that would clash with the others in its slot is moved at once, as a language
 * bends a borrowed word to its own sounds, and the mode changes only by one note at a time.
 * After the agent-based "Language Evolution Simulation" of fatiherikli, as forked by benjl; rewritten, not copied. */
#pragma once
#include <stdint.h>
#if __has_include(<string.h>)
#include <string.h>              /* on the device the platform's libc.c, included before the app, stands in */
#endif

enum { S_PIANO, S_DRONE, S_SUB, S_PAD, NS };            /* the order of the seasons: sanguine, choleric, melancholic, phlegmatic */
enum { C_M, C_N, C_L, C_R, C_V, C_Z, C_F, C_S, C_B, C_D, C_G, C_P, C_T, C_K, NCONS };   /* nasals and liquids, then fricatives, then voiced and voiceless stops: from the softest attack to the hardest */
enum { V_U, V_O, V_A, V_E, V_I, NVOW };                 /* from dark to bright: a shift moves one place */
enum { M_LYDIAN, M_IONIAN, M_MIXOLYDIAN, M_DORIAN, M_AEOLIAN, M_PHRYGIAN, NMODE };   /* bright to dark: each differs by one note from the next */
#define NSYL 3

typedef struct { uint8_t c, v, deg, org, bor; } syl_t;  /* org: the voice that coined it; bor: its chord borrowed from the parallel mode a step darker (1) or brighter (2): modal interchange, the mark of a coinage */
typedef struct { syl_t s[NSYL]; uint8_t muted, fixed; } speaker_t;   /* fixed: its word is written down and no longer changes */
typedef struct {
    speaker_t sp[NS];
    uint8_t solve, coagula, ascendit, renovat;          /* 0..100; RENOVAT 0 = auto, 1..4 = PIANO, DRONE, SUB, PAD */
    uint8_t base_mode, mode, holder;
    float mood[NS];                                      /* 0..1 each: how far each humour has taken over */
    uint8_t ins[NS][4];                                  /* per voice: LEVEL, TONE, TALK, EAR (0..100) */
    uint8_t arp[4];                                      /* SINGING: how the piano sings its word: 0 off, 1 babble, 2 chant; then PACE, RANGE, GROWTH (0..100) */
    uint8_t key;                                         /* the circle of fifths: 0..11 steps from the home key (OCT-/OCT+), kept across a new world */
    uint8_t fam;                                         /* the sound family (PRESET): 0..9, kept across a new world */
    uint8_t temp[4];                                     /* the temperament of the whole piece: COLD, MOIST, HOT, DRY, always 100 points in all (0..100 each) */
    uint8_t lfo[4];                                      /* INTONATION: what the speech's melody sways (0 pitch, 1 tone, 2 pan), then RATE, DEPTH, SPREAD (0..100) */
    uint8_t env[NS][4];                                  /* per voice: ONSET, CODA, STRESS, CADENCE (0..100) */
    uint32_t slot, rnd, held;
    uint8_t hoff;                                        /* AUTO's wheel starts at a humour of the world's own, not always the piano */
    uint8_t hroot;                                       /* the harmony's own root, a scale degree 0..6 that all four voices move by: the chords go somewhere even when the words stand still */
    float visit;                                         /* seconds left of a visit to the neighbouring mode (a coinage starts one); vdir 1: darker, 2: brighter */
    uint8_t vdir;
    float cx;                                            /* how complex the language has grown, 0..1: a coinage adds, a learned syllable levels it, and it erodes by itself */
} lang_t;

enum { EV_NONE, EV_LEARN, EV_KEEP, EV_SAME, EV_COIN, EV_MODE, EV_QUIET };
typedef struct { uint8_t kind, from, to, pos, c, v, mis, mode; uint32_t at; } event_t;

static const char CONS_CH[NCONS] = {'m', 'n', 'l', 'r', 'v', 'z', 'f', 's', 'b', 'd', 'g', 'p', 't', 'k'};
static const char VOW_CH[NVOW] = {'u', 'o', 'a', 'e', 'i'};
static const char *const SNAME[NS] = {"PIANO", "DRONE", "SUB", "PAD"};
static const char *const ENAME[NS] = {"AIR", "FIRE", "EARTH", "WATER"};
static const char *const HNAME[NS] = {"SANGUINE", "CHOLERIC", "MELANCHOLIC", "PHLEGMATIC"};
static const char *const MNAME[NMODE] = {"LYDIAN", "IONIAN", "MIXOLYDIAN", "DORIAN", "AEOLIAN", "PHRYGIAN"};
static const uint8_t HOT[NS] = {1, 1, 0, 0}, WET[NS] = {1, 0, 0, 1};

/* each voice's dialect: the sounds it is born with */
static const uint8_t DIA_C[NS][6] = {{C_L, C_M, C_R, C_D, C_V, C_L}, {C_K, C_S, C_T, C_P, C_F, C_Z}, {C_M, C_N, C_L, C_B, C_G, C_M}, {C_M, C_N, C_V, C_Z, C_R, C_M}};   /* each humour's consonants: the piano's liquids and soft taps, the drone's hard and hissing ones, the sub's nasals and round stops, the pad's flowing ones */
static const uint8_t DIA_V[NS][3] = {{V_A, V_I, V_E}, {V_E, V_I, V_A}, {V_U, V_O, V_A}, {V_A, V_O, V_U}};

static const uint8_t MODE_ST[NMODE][7] = {{0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10},
                                          {0, 2, 3, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10}, {0, 1, 3, 5, 7, 8, 10}};
static const uint8_t BASE_MIDI[NS] = {74, 50, 38, 50};   /* the root, D, in each voice's register: PIANO D5, DRONE D3 (its degree 4 is A3), SUB D2, PAD D3 */
static const uint8_t ROOT_PC = 2;

static int semis(int mode, int deg) { return 12 * (deg / 7) + MODE_ST[mode][deg % 7]; }
static int midi_of(int who, int mode, int deg) { return BASE_MIDI[who] + semis(mode, deg); }
static int pc_of(int who, int mode, int deg) { return midi_of(who, mode, deg) % 12; }

static uint32_t lr_next(lang_t *g) { g->rnd ^= g->rnd << 13; g->rnd ^= g->rnd >> 17; g->rnd ^= g->rnd << 5; return g->rnd; }
static int lr_n(lang_t *g, int n) { return (int)((lr_next(g) >> 4) % (uint32_t)n); }
static float lr_f(lang_t *g) { return (float)(lr_next(g) >> 8) * (1.0f / 16777216.0f); }

/* degrees a voice may use, and the notes it sounds on a degree */
static const int8_t ALLOW_N[NS] = {7, 7, 2, 6};
static const int8_t ALLOW[NS][7] = {{0, 1, 2, 3, 4, 5, 6}, {0, 1, 2, 3, 4, 5, 6}, {0, 4}, {0, 2, 3, 4, 5, 6}};

/* the pitch classes a voice sounds on a syllable: the first ones are its own, the rest (n_own..) it may do without */
/* the piano's chords grow with the language: plain (root, fifth, octave), open with a ninth, rootless chords of three (3rd 5th 7th), and of four (with the 9th) */
static const int8_t PN_LV[4][4] = {{0, 4, 7, 0}, {0, 4, 8, 7}, {2, 4, 6, 0}, {2, 4, 6, 8}};
static const uint8_t PN_N[4] = {3, 4, 3, 4};
static int pn_level;                                     /* 0..3, from the language's complexity */
static float lang_cx_start = 0.0f;                      /* tests only: the complexity a new language starts with */
static float lang_complexity(const lang_t *g) { return g->cx; }
static int bmode(int mode, int bor) { return bor == 1 ? (mode + 1 < NMODE ? mode + 1 : mode - 1) : bor == 2 ? (mode > 0 ? mode - 1 : mode + 1) : mode; }   /* at the end of the row it goes to the other side */
static int hroot_g;                                      /* g->hroot, read by every function below (the engine and the model share one language) */
static int voice_pcs(int who, int mode, int deg, uint8_t *pc, int *n_own, int vs, int bor)
{
    int n = 0;
    deg += hroot_g;
    if (who == S_PAD) { for (int k = 0; k < 4; k++) pc[n++] = (uint8_t)pc_of(who, mode, deg + 2 * k); *n_own = 3; }   /* the triad is its own, the seventh it may do without */
    else if (who == S_SUB) { pc[n++] = (uint8_t)pc_of(who, mode, deg); *n_own = 1; }
    else if (who == S_DRONE) { pc[n++] = (uint8_t)pc_of(who, mode, deg); pc[n++] = (uint8_t)pc_of(who, mode, deg + 4); *n_own = 1; }
    else { (void)vs; for (int k = 0; k < PN_N[pn_level]; k++) pc[n++] = (uint8_t)pc_of(who, bmode(mode, bor), deg + PN_LV[pn_level][k]); *n_own = 1; }
    return n;
}
static int clash_pc(int a, int b) { int d = (a - b + 12) % 12; if (d > 6) d = 12 - d; return d == 1 || d == 6; }   /* a minor second or a tritone */

/* The DRONE changes slowly: it holds the syllable it took on an even slot through the next one. So a "slot" for harmony is one of six
 * (the three syllables times the two beats of a hold), and the drone's syllable in it is the one of the slot its hold began on. */
#define DH 3                                            /* the drone holds a syllable for this many slots */
#define NVS 9                                           /* lcm(DH, NSYL) */
static syl_t *syl_at(lang_t *g, int who, int vs) { return &g->sp[who].s[who == S_DRONE ? ((vs / DH) % NSYL) : (vs % NSYL)]; }
static const syl_t *csyl_at(const lang_t *g, int who, int vs) { return &g->sp[who].s[who == S_DRONE ? ((vs / DH) % NSYL) : (vs % NSYL)]; }

#ifndef VISIT_P
#define VISIT_P 0.4f                                       /* the share of coinages that send the ensemble visiting */
#endif
#ifndef VISIT_SECS
#define VISIT_SECS 45.0f                                 /* a coinage sends the whole ensemble to the neighbouring mode for this long */
#endif
/* the mode all four voices sound in: while a visit lasts, the neighbouring one */
static int emode(const lang_t *g, int mode, int pos) { (void)pos; return g->visit > 0.0f ? bmode(mode, g->vdir) : mode; }

/* does the syllable of `who` clash with any other voice's own notes in this slot? (the PAD's chord is not tested against itself) */
static int clashes(const lang_t *g, int mode, int who, int deg, int pos)
{
    uint8_t a[8], b[8]; int oa, ob;
    mode = emode(g, mode, pos);
    voice_pcs(who, mode, deg, a, &oa, pos, 0);
    for (int o = 0; o < NS; o++) {
        if (o == who || g->sp[o].muted) continue;
        voice_pcs(o, mode, csyl_at(g, o, pos)->deg, b, &ob, pos, 0);
        for (int i = 0; i < oa; i++) for (int j = 0; j < ob; j++) if (clash_pc(a[i], b[j])) return 1;
    }
    return 0;
}

static int sylidx(int who, int vs) { return who == S_DRONE ? ((vs / DH) % NSYL) : (vs % NSYL); }
/* would degree `deg` for `who`, in the syllable that serves slot `vs`, clash in any of the slots that syllable serves? */
static int clashes_all(const lang_t *g, int mode, int who, int deg, int vs)
{
    int idx = sylidx(who, vs);
    for (int q = 0; q < NVS; q++) if (sylidx(who, q) == idx && clashes(g, mode, who, deg, q)) return 1;
    return 0;
}

static int slot_clash(const lang_t *g, int mode, int pos)
{
    for (int w = 0; w < NS; w++) if (clashes(g, mode, w, csyl_at(g, w, pos)->deg, pos)) return 1;
    return 0;
}

/* the bending: the lowest-ranked voice of a clash moves to the nearest degree it may use that clashes with nobody (the holder of
 * the prestige is moved last, then the order is SUB, PAD, DRONE, PIANO: the ground first) */
static int repair_slot(lang_t *g, int mode, int pos)
{
    static const uint8_t RANK[NS] = {0, 1, 3, 2};        /* by voice: higher keeps its degree longer */
    int moved = 0;
    for (int guard = 0; guard < 8 && slot_clash(g, mode, pos); guard++) {
        int order[NS], n = 0;                            /* the clashing voices, the lowest-ranked first (the holder of the prestige last) */
        for (int w = 0; w < NS; w++) if (!g->sp[w].muted && clashes(g, mode, w, csyl_at(g, w, pos)->deg, pos)) order[n++] = w;
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++) {
                int ra = RANK[order[a]] + (order[a] == g->holder ? 8 : 0), rb = RANK[order[b]] + (order[b] == g->holder ? 8 : 0);
                if (rb < ra) { int t = order[a]; order[a] = order[b]; order[b] = t; }
            }
        int done = 0;
        for (int a = 0; a < n && !done; a++) {
            int who = order[a];
            syl_t *y = syl_at(g, who, pos);
            int bd = -1, bdist = 99;
            for (int k = 0; k < ALLOW_N[who]; k++) {
                int d = ALLOW[who][k], dist = d > y->deg ? d - y->deg : y->deg - d;
                if (d != y->deg && dist < bdist && !clashes_all(g, mode, who, d, pos)) { bdist = dist; bd = d; }
            }
            if (bd >= 0) { y->deg = (uint8_t)bd; moved++; done = 1; }
        }
        if (!done) {                                     /* nothing clean on its own: the slot goes back to the tonic triad */
            static const uint8_t SAFE[NS] = {2, 4, 0, 0};
            for (int w = 0; w < NS; w++) syl_at(g, w, pos)->deg = SAFE[w];
            moved++;
            break;
        }
    }
    return moved;
}

static void repair_all0(lang_t *g, int mode)
{   /* a syllable of the drone serves two slots, so mending one can open another: go round until the whole cycle is clean */
    for (int pass = 0; pass < 6; pass++) {
        int moved = 0;
        for (int p = 0; p < NVS; p++) moved += repair_slot(g, mode, p);
        if (!moved) break;
    }
}
static void repair_all(lang_t *g, int mode)
{   /* if the bending cannot make the cycle clean over the harmony's current root, the harmony goes home to its tonic */
    repair_all0(g, mode);
    int bad = 0;
    for (int p = 0; p < NVS && !bad; p++) bad = slot_clash(g, mode, p);
    if (bad && g->hroot) { g->hroot = 0; hroot_g = 0; repair_all0(g, mode); }
}

static int near_allowed(int who, int deg)
{
    int bd = ALLOW[who][0], bdist = 99;
    for (int k = 0; k < ALLOW_N[who]; k++) { int d = ALLOW[who][k], dist = d > deg ? d - deg : deg - d; if (dist < bdist) { bdist = dist; bd = d; } }
    return bd;
}

static void lang_reset(lang_t *g, uint32_t seed)
{
    uint8_t keep[7] = {g->solve, g->coagula, g->ascendit, g->renovat, g->base_mode, g->fam, g->key};
    uint8_t kins[NS][4], kenv[NS][4], karp[4], klfo[4], ktemp[4]; memcpy(klfo, g->lfo, sizeof klfo); memcpy(ktemp, g->temp, sizeof ktemp); memcpy(kins, g->ins, sizeof kins); memcpy(kenv, g->env, sizeof kenv); memcpy(karp, g->arp, sizeof karp);
    memset(g, 0, sizeof *g);
    memcpy(g->ins, kins, sizeof kins); memcpy(g->env, kenv, sizeof kenv); memcpy(g->arp, karp, sizeof karp); memcpy(g->lfo, klfo, sizeof klfo); memcpy(g->temp, ktemp, sizeof ktemp);
    g->solve = keep[0]; g->coagula = keep[1]; g->ascendit = keep[2]; g->renovat = keep[3]; g->base_mode = keep[4]; g->fam = keep[5]; g->key = keep[6];
    g->rnd = seed ? seed : 0x9E3779B9u;
    for (int i = 0; i < 8; i++) lr_next(g);
    g->hoff = (uint8_t)lr_n(g, NS); g->hroot = 0; hroot_g = 0; g->visit = 0.0f; g->vdir = 0; g->mode = g->base_mode; g->cx = lang_cx_start; pn_level = g->cx < 0.2f ? 0 : g->cx < 0.4f ? 1 : g->cx < 0.7f ? 2 : 3;
    for (int w = 0; w < NS; w++)
        for (int p = 0; p < NSYL; p++) {
            syl_t *y = &g->sp[w].s[p];
            y->c = DIA_C[w][lr_n(g, 6)]; y->v = DIA_V[w][lr_n(g, 3)]; y->org = (uint8_t)w;
            y->deg = (uint8_t)ALLOW[w][lr_n(g, ALLOW_N[w])];
        }
    repair_all(g, g->mode);
}

static int pickw(lang_t *g, const float *w)
{
    float s = 0; for (int i = 0; i < NS; i++) s += w[i];
    if (s <= 0) return -1;
    float r = lr_f(g) * s;
    for (int i = 0; i < NS; i++) { r -= w[i]; if (r <= 0) return i; }
    return NS - 1;
}

static void mutate_syl(lang_t *g, syl_t *y, int who)         /* one mishearing: a sound slides to its neighbour, or a degree to the next allowed */
{
    int up = lr_n(g, 2) ? 1 : -1;
    switch (lr_n(g, 3)) {
    case 0: { int c = y->c + up; if (c < 0) c = 1; if (c >= NCONS) c = NCONS - 2; y->c = (uint8_t)c; } break;
    case 1: { int v = y->v + up; if (v < 0) v = 1; if (v >= NVOW) v = NVOW - 2; y->v = (uint8_t)v; } break;
    default: y->deg = (uint8_t)near_allowed(who, y->deg + up * (1 + lr_n(g, 2))); break;
    }
    y->org = (uint8_t)who;
}

/* one conversation: `t` says a syllable of its word to someone (t < 0: whoever talks now); the listener may keep its own, or hear it wrongly */
static const uint8_t OPP[NS] = {S_SUB, S_PAD, S_PIANO, S_DRONE};   /* the opposite humour on the wheel: it resists (indexed by voice) */

static void lang_talk(lang_t *g, int t, event_t *ev)
{
    float S = g->solve * 0.01f, G = g->coagula * 0.01f, tw[NS], lw[NS];
    if (t < 0) {
        for (int i = 0; i < NS; i++) tw[i] = g->sp[i].muted ? 0.0f : (0.15f + (WET[i] ? 0.15f : 0.45f) + (i == g->holder ? 0.9f : 0.0f));
        t = pickw(g, tw);
    }
    if (t < 0 || g->sp[t].muted) return;
    for (int i = 0; i < NS; i++) lw[i] = (i == t || g->sp[i].muted || g->sp[i].fixed) ? 0.0f : (0.15f + G * (WET[i] ? 1.0f : 0.3f)) * (float)g->ins[i][3] * 0.02f;
    lw[OPP[t]] = 0.0f;                                      /* the humour across the wheel is not even addressed: it resists, so nothing passes (and nothing is shown) */
    int l = pickw(g, lw);
    if (l < 0) return;
    int dp[NSYL], nd = 0;
    for (int q = 0; q < NSYL; q++) if (g->sp[t].s[q].c != g->sp[l].s[q].c || g->sp[t].s[q].v != g->sp[l].s[q].v) dp[nd++] = q;
    int q = nd ? dp[lr_n(g, nd)] : lr_n(g, NSYL);
    syl_t src = g->sp[t].s[q], *dst = &g->sp[l].s[q];
    if (ev) { ev->from = (uint8_t)t; ev->to = (uint8_t)l; ev->pos = (uint8_t)q; ev->at = g->slot; ev->c = src.c; ev->v = src.v; }
    if (!nd) { if (ev) ev->kind = EV_SAME; return; }
    float keep = (1.0f - S) * (HOT[l] ? 0.3f : 1.0f) * 0.5f;
    if (lr_f(g) < keep) { if (ev) ev->kind = EV_KEEP; return; }
    syl_t n = src;
    n.deg = (uint8_t)near_allowed(l, src.deg);
    if (lr_f(g) < S * (HOT[l] ? 1.0f : 0.3f) * 0.6f) { mutate_syl(g, &n, l); if (ev) ev->mis = 1; }
    *dst = n;
    if (ev) { ev->kind = EV_LEARN; ev->c = n.c; ev->v = n.v; }
    repair_all(g, g->mode);
}

#ifndef LEAD_OPEN
#define LEAD_OPEN 0.65f
#endif
static const int SEASON_SLOTS = 19;                      /* a humour holds the prestige for this many slots in AUTO: one turn of the wheel, four minutes at 4 s */

/* once a slot: the prestige, the mood, a conversation, a coined word, and, at the end of a word, a step of the mode */
static void lang_slot(lang_t *g, float slot_s, event_t *ev)
{
    hroot_g = g->hroot;
    event_t loc; if (!ev) ev = &loc;
    memset(ev, 0, sizeof *ev);
    int pos = (int)(g->slot % NSYL);
    g->slot++;
    if (g->visit > 0.0f) { g->visit -= slot_s; if (g->visit <= 0.0f) { g->visit = 0.0f; repair_all(g, g->mode); } }       /* the visit ends: back to the home mode */
    if (g->renovat == 0) g->holder = (uint8_t)((g->slot / (uint32_t)SEASON_SLOTS + g->hoff) % NS);
    else g->holder = (uint8_t)(g->renovat - 1);
    for (int i = 0; i < NS; i++) {                       /* the humour that holds the prestige thickens; the others thin */
        float tau = i == g->holder ? 80.0f : 55.0f, k = slot_s / tau;
        if (k > 1.0f) k = 1.0f;
        g->mood[i] += ((i == g->holder ? 1.0f : 0.0f) - g->mood[i]) * k;
    }
    float S = g->solve * 0.01f;
    int p = (pos + 1) % NSYL;                            /* the slot about to sound */
    if (p == 0 && !g->sp[S_PIANO].muted && lr_f(g) < 0.6f + 0.4f * g->coagula * 0.01f) lang_talk(g, g->holder != S_PIANO && !g->sp[g->holder].muted && lr_f(g) < LEAD_OPEN ? g->holder : S_PIANO, ev);   /* the piano opens each of its words by teaching a neighbour one of its syllables; when another humour rules, that one opens most of them */
    else if (lr_f(g) > 0.45f + 0.5f * g->coagula * 0.01f) { if (ev) { ev->kind = EV_QUIET; ev->at = g->slot; } }
    else lang_talk(g, -1, ev);
    {   int h = lr_n(g, NS);                              /* a voice coins a syllable of its own; the one with the prestige never stops changing */
        if (!g->sp[h].muted && !g->sp[h].fixed && lr_f(g) < 0.05f * S * (HOT[h] ? 1.0f : 0.3f) + (h == g->holder ? 0.4f : h == OPP[g->holder] ? 0.24f : 0.0f)) {
            int q = lr_n(g, NSYL); syl_t *y = &g->sp[h].s[q];
            if (lr_n(g, 2)) y->c = DIA_C[h][lr_n(g, 6)]; else y->v = DIA_V[h][lr_n(g, 3)];
            y->org = (uint8_t)h; y->bor = HOT[h] ? 2 : 1; if (lr_f(g) < VISIT_P) { g->vdir = y->bor; g->visit = VISIT_SECS; }                 /* a coinage borrows its colour from a neighbouring mode: brighter from the hot humours, darker from the cold */
            repair_all(g, g->mode);
            if (ev && ev->kind != EV_LEARN) { ev->kind = EV_COIN; ev->from = ev->to = (uint8_t)h; ev->pos = (uint8_t)q; ev->c = y->c; ev->v = y->v; }
        }
    }
    if (p == 0) {                                         /* a new word begins: the mode may move one step toward the mood */
        static const float MOFF[NS] = {0.0f, 2.0f, 3.0f, 5.0f};   /* each humour's own mode: Lydian, Mixolydian, Dorian, Phrygian; ALGORITHM turns them all together */
        float ms = 0.001f, mx = 0.0f;
        for (int i = 0; i < NS; i++) { ms += g->mood[i]; mx += g->mood[i] * MOFF[i]; }
        float want = mx / ms + (float)g->base_mode - 3.0f;
        int target = (int)g->mode;
        if (want > (float)g->mode + 0.6f) target = g->mode + 1;
        else if (want < (float)g->mode - 0.6f) target = g->mode - 1;
        if (target < 0) target = 0;
        if (target >= NMODE) target = NMODE - 1;
        if (target != g->mode) {
            g->mode = (uint8_t)(g->mode + (target > g->mode ? 1 : -1));
            repair_all(g, g->mode);
            if (ev && ev->kind == EV_NONE) { ev->kind = EV_MODE; ev->mode = g->mode; ev->at = g->slot; }
        }
    }
    if (p == 0) {                                         /* a new word: the harmony may move its root, to a place where nobody clashes */
        static const float W[7] = {0.10f, 0.08f, 0.15f, 0.22f, 0.22f, 0.15f, 0.08f};     /* by the step up from where it is: fourths and fifths are favoured */
        float w[7], tot = 0.0f; int ok[7];
        for (int h = 0; h < 7; h++) {
            hroot_g = h; ok[h] = 1;
            for (int q = 0; q < NVS && ok[h]; q++) if (slot_clash(g, g->mode, q)) ok[h] = 0;
        }
        for (int h = 0; h < 7; h++) {
            int d = (h - (int)g->hroot + 7) % 7;
            w[h] = ok[h] ? W[d] * (d == 0 ? 1.0f + 2.0f * (1.0f - g->cx) : 1.0f) * (h == 0 && g->hroot != 0 ? 1.6f : 1.0f) : 0.0f;
            tot += w[h];
        }
        if (tot > 0.0f) {
            float r = lr_f(g) * tot; int pick = (int)g->hroot, was = pick;
            for (int h = 0; h < 7; h++) { if (r < w[h]) { pick = h; break; } r -= w[h]; }
            g->hroot = (uint8_t)pick; hroot_g = pick;
            if (pick != was) {
                repair_all0(g, g->mode);
                int bad = 0;
                for (int q = 0; q < NVS; q++) if (slot_clash(g, g->mode, q)) bad = 1;
                if (bad) { g->hroot = (uint8_t)was; hroot_g = was; repair_all0(g, g->mode); }
            }
        }
        hroot_g = g->hroot;
    }
    {   /* the language's complexity: a coined syllable adds to it, a learned one levels it, and it erodes slowly; the piano's chords follow it */
        g->cx += (ev->kind == EV_COIN ? 0.20f : 0.0f) - (ev->kind == EV_LEARN ? 0.02f : 0.0f) - 0.02f * slot_s / 60.0f;
        if (g->cx < 0.0f) g->cx = 0.0f;
        if (g->cx > 1.0f) g->cx = 1.0f;
        int lv = g->cx < 0.2f ? 0 : g->cx < 0.4f ? 1 : g->cx < 0.7f ? 2 : 3;
        if (lv != pn_level) { pn_level = lv; repair_all(g, g->mode); }
    }
}

/* the notes a voice sounds in a slot (midi): its own first, then the ones it may add that clash with nobody; returns how many */
static int key_semis(const lang_t *g) { int s = (7 * (int)g->key) % 12; return s > 6 ? s - 12 : s; }   /* each step up the circle is a fifth, folded to stay within a tritone of home */
static int lang_notes(const lang_t *g, int who, int pos, int *out)
{
    int vs = (int)(g->slot % NVS);                          /* pos is vs % NSYL */
    (void)pos;
    hroot_g = g->hroot;
    int em = emode(g, g->mode, vs);
    uint8_t pc[8]; int own, deg = csyl_at(g, who, vs)->deg, n = voice_pcs(who, em, deg, pc, &own, vs, 0), k = 0;
    static const int8_t ADD[NS][4] = {{0, 0, 0, 0}, {0, 4, 0, 0}, {0, 0, 0, 0}, {0, 2, 4, 6}};
    uint8_t ok_pc[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    for (int i = 0; i < n; i++) {
        int ok = 1;
        if (i >= own) {
            for (int o = 0; o < NS && ok; o++) {
                if (o == who || g->sp[o].muted) continue;
                uint8_t b[8]; int ob; voice_pcs(o, em, csyl_at(g, o, vs)->deg, b, &ob, vs, 0);
                for (int j = 0; j < ob; j++) if (clash_pc(pc[i], b[j])) { ok = 0; break; }
            }
        }
        if (ok && who == S_PIANO && i >= own)               /* the piano's own notes must not clash among themselves either */
            for (int j = 0; j < i && ok; j++) if (ok_pc[j] && (pn_level >= 2 ? ((pc[i] - pc[j] + 12) % 12 == 1 || (pc[j] - pc[i] + 12) % 12 == 1) : clash_pc(pc[i], pc[j]))) ok = 0;
        ok_pc[i] = (uint8_t)ok;
        if (ok) {
            int m = midi_of(who, em, deg + hroot_g + (who == S_PIANO ? PN_LV[pn_level][i] : ADD[who][i])); if (hroot_g > 3) m -= 12;
            if (who == S_PIANO && m > 92) m -= 12;
            out[k++] = m;
        }
    }
    if (who == S_PIANO && k < 3) {                           /* a chord stripped to a dyad falls back to root, fifth and octave */
        static const int8_t FB[3] = {0, 4, 7}; k = 0;
        for (int i = 0; i < 3; i++) { int m = midi_of(who, em, deg + hroot_g + FB[i]); if (hroot_g > 3) m -= 12; if (m > 92) m -= 12; out[k++] = m; }
    }
    return k;
}
