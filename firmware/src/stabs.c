/* SPDX-License-Identifier: GPL-3.0-only */
/* STABS: house chord stabs for the M-VAVE FM-1, on Dinghy's platform (Felucca / SLOOP / OberVave's, see LICENSING.md).
 *
 *   keys       one key = one chord: the key is the root, the chord type is the sound's (ALGORITHM turns it)
 *   PRESETS    16 sounds: three wavetable layers each, a filter, an envelope, a chord, a little variation
 *   ALGORITHM  chord type      SELECT  inversion (0..3)
 *   KNOB 1..4  cutoff / filter envelope / length (0 = hold) / variation: they change the sound you are on, and stay
 *   OCT- OCT+  the octave (kept in flash)
 *   PLAY       starts / stops the transport (our own tempo; with a MIDI clock coming in, the master leads)
 *   GLO        the GLOBAL page: KNOB 1 MIDI channel, KNOB 2 SYNC, KNOB 3 tempo, KNOB 4 the click; GLO or HOME = back
 *   MIDI in    a note = a chord on that root (velocity, pitch bend, sustain pedal, CC 7 volume); program change = preset;
 *              CC 74 cutoff, CC 71 resonance
 *   MASTER     the volume (platform.c)
 *
 * Variation: every hit may differ a little (VARI): a few cents of detune per note, the filter a touch more or less
 * open, and with more of it the chord's inversion changes from hit to hit.
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division. The tables come
 * from tools/gen_stab_tables.py (a computer computes them, the chip reads them). */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define APP_NAME "STABS"
#define STORE_MAGIC 0x42415453u                 /* "STAB": this firmware's settings (store.h) */
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#include "platform.c"
#include "stab_tables.h"

/* ---- chords and sounds */
typedef struct { const char *name; uint8_t n; int8_t iv[5]; } chord_t;
static const chord_t CHORD[] = {
    {"MIN7", 4, {0, 3, 7, 10, 0}},   {"MIN9", 5, {0, 3, 7, 10, 14}}, {"MAJ7", 4, {0, 4, 7, 11, 0}},
    {"DOM9", 4, {0, 4, 10, 14, 0}},  {"SUS4", 4, {0, 5, 7, 10, 0}},   {"MIN11", 4, {0, 10, 15, 17, 0}},
    {"MIN", 4, {0, 3, 7, 12, 0}},    {"MAJ", 4, {0, 4, 7, 12, 0}},    {"POWER", 3, {0, 7, 12, 0, 0}},
};
#define NCHORD 9u

typedef struct { uint8_t wt; int8_t oct; int8_t fine; uint8_t lvl; } layer_t;   /* wave 0..7, octave -1..1, 1/512 semitone, 0..127 */
typedef struct {
    uint8_t chord, inv;                         /* chord type, inversion 0..3 */
    layer_t L[3];
    uint8_t cut;                                /* filter cutoff 0..255 */
    uint8_t res;                                /* resonance 0..127 */
    uint8_t fenv;                               /* the filter envelope's depth 0..255 */
    uint8_t fdec;                               /* ... and its decay 0..127 */
    uint8_t att, dec, sus, rel;                 /* amp envelope 0..127 */
    uint8_t len;                                /* 0 = hold while the key is down, else the stab's length 1..127 */
    uint8_t vari;                               /* variation 0..127 */
    uint8_t width;                              /* stereo spread 0..127 */
    uint8_t gain;                               /* 0..127 (100 = nominal) */
} patch_t;

typedef struct { const char *name; patch_t p; } preset_t;
/* waves: 0 SAW 1 SQR 2 PW25 3 SOFT 4 ORGAN 5 VOX 6 HOLLOW 7 BRASS (tools/gen_stab_tables.py) */
static const preset_t PRE[] = {
    /*  name        chord inv  layer 0            layer 1             layer 2           cut res fenv fdec att dec sus rel len vari wid gain */
    {"DEEP M7",   {0, 0, {{0, 0, 0, 100}, {0, 0, 10, 90}, {1, -1, 0, 70}},    110, 40, 140, 64, 4, 60, 55, 50, 72, 10, 60, 100}},
    {"WARM M9",   {1, 0, {{3, 0, 0, 100}, {0, 0, -8, 70}, {4, 0, 8, 60}},     95, 30, 120, 70, 6, 66, 50, 60, 78, 12, 70, 100}},
    {"BRASS HIT", {2, 0, {{7, 0, 0, 110}, {0, 0, 6, 80}, {2, -1, 0, 60}},     70, 25, 200, 50, 50, 70, 80, 55, 70, 8, 50, 100}},
    {"PIANO 9",   {3, 0, {{2, 0, 0, 100}, {3, 1, 0, 60}, {1, -1, 0, 50}},     120, 20, 100, 62, 2, 72, 0, 56, 0, 6, 40, 100}},
    {"ORGAN M",   {6, 0, {{4, 0, 0, 100}, {4, 0, 5, 60}, {1, 1, 0, 30}},      160, 10, 30, 40, 14, 20, 110, 30, 66, 0, 40, 100}},
    {"VOX STAB",  {1, 0, {{5, 0, 0, 110}, {5, 0, 9, 70}, {3, 1, -9, 40}},     140, 15, 60, 60, 22, 66, 60, 60, 76, 14, 80, 100}},
    {"HOLLOW",    {4, 0, {{6, 0, 0, 100}, {6, 0, 12, 80}, {3, 0, -12, 60}},   100, 35, 110, 70, 8, 64, 60, 60, 74, 10, 70, 100}},
    {"CHICAGO",   {0, 1, {{0, 0, 0, 100}, {0, 0, 14, 100}, {0, 0, -14, 100}}, 85, 45, 170, 58, 3, 58, 50, 48, 68, 20, 90, 90}},
    {"DETROIT",   {5, 0, {{1, 0, 0, 100}, {0, 0, 6, 70}, {2, 0, -6, 70}},     105, 38, 150, 56, 3, 60, 50, 50, 70, 14, 70, 100}},
    {"RAVE",      {7, 0, {{0, 0, 0, 100}, {0, 0, 12, 90}, {0, 1, -12, 60}},   150, 20, 90, 48, 2, 50, 55, 40, 62, 16, 100, 90}},
    {"SOFT PAD",  {2, 0, {{3, 0, 0, 100}, {4, 0, 7, 70}, {0, 0, -7, 40}},     80, 15, 40, 80, 70, 90, 100, 80, 0, 10, 100, 100}},
    {"BELLS",     {2, 0, {{6, 1, 0, 100}, {4, 1, 0, 60}, {3, 0, 0, 80}},      130, 10, 20, 70, 1, 84, 0, 70, 0, 4, 60, 100}},
    {"POWER",     {8, 0, {{0, 0, 0, 100}, {0, 0, 8, 80}, {1, -1, 0, 80}},     90, 30, 130, 52, 2, 54, 50, 46, 70, 8, 40, 100}},
    {"ROUGH M7",  {0, 0, {{0, 0, 0, 100}, {1, 0, 4, 80}, {2, 0, -4, 80}},     75, 55, 180, 54, 2, 52, 45, 44, 66, 70, 90, 95}},
    {"SUB M7",    {0, 0, {{3, -1, 0, 120}, {3, 0, 0, 80}, {0, 0, 5, 40}},     70, 30, 100, 66, 3, 64, 55, 52, 78, 6, 30, 100}},
    {"OFFBEAT",   {1, 2, {{0, 0, 0, 100}, {0, 0, -10, 90}, {4, 0, 10, 50}},   92, 42, 160, 54, 2, 54, 45, 46, 60, 18, 80, 95}},
};
#define NPRE ((uint32_t)(sizeof PRE / sizeof PRE[0]))

/* ---- the sound (runs in the audio ISR: keep it short, no flash writes, no screen) */
#define NV 8u                                   /* voices: one note of a chord each (a chord = 3..5 of them) */
#define ENV_ONE (1 << 22)
#define KILL (1 << 12)                          /* -60 dB: a voice that fell this far is over */
#define VBASE 10000                             /* one voice's gain at gain 100, Q15 (about 0.3) */
typedef struct {
    /* written by the main loop, then start_seq is raised (the ISR takes it all at the next block) */
    const int16_t *tbl[3];
    uint32_t inc[3];                            /* phase step per frame, unbent */
    int32_t w[3];                               /* layer weights, Q15 (they sum to ~1) */
    int32_t gl, gr;                             /* gains, Q15 (patch gain, velocity, pan) */
    uint32_t att, dec, rel, fdec, life;         /* att: Q22 per chunk; dec, rel, fdec: Q16 per chunk; life: chunks to auto-release */
    int32_t sus, fenv_amt, cut_base, q14;
    volatile uint32_t start_seq, rel_seq;
    uint8_t root, held;
    uint32_t age;
    /* the ISR's */
    uint32_t seen_start, seen_rel, stage;
    volatile uint32_t active;
    uint32_t ph[3];
    int32_t aenv, acur, fenv, low, band;
} voice_t;
static voice_t V[NV];
static volatile uint32_t click_on;              /* the click on the beat (the GLOBAL page) */
static uint32_t click_left, click_wait, click_inc, click_ph, vib_ph;

static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;               /* 4x(1-|x|), Q15 */
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15; /* + 0.225 (y|y| - y) */
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

/* 24 times a quarter while the transport runs (kit_clock.h, in the ISR): a beat clicks, the bar's first one higher */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    if (tick % 24u || !click_on) return;
    click_wait = ofs;
    click_left = 265;                           /* 6 ms */
    click_ph = 0;
    click_inc = tick % 96u ? 155826907u : 233740360u;   /* 1.6 kHz, 2.4 kHz */
}
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

/* the kit's MIDI in (kit_midi.h) plays chords: the pedal and the channel are already applied */
static void play(uint32_t note, uint32_t vel);
static void stop(uint32_t note);
static void all_off(void);
static void midi_cc(uint32_t n, uint32_t v);
static volatile uint32_t prog_req;              /* a program change waits here for the main loop (0 = none, else n + 1) */
#define MIDI_NOTE(on, note, vel) ((on) ? play(note, vel) : stop(note))
#define MIDI_PANIC() all_off()
#define MIDI_CC(n, v) midi_cc(n, v)
#define MIDI_PROGRAM(n) (prog_req = (uint32_t)(n) + 1u)
#include "kit_midi.h"

static void render_voice(voice_t *v, int32_t *out, uint32_t n, uint32_t scale, int32_t vol)
{
    uint32_t c, i, l, st[3];
    int32_t gl, gr;
    if (v->seen_start != v->start_seq) {        /* a new note */
        v->seen_start = v->start_seq;
        v->seen_rel = v->rel_seq;
        v->stage = 0;
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
        v->aenv = v->acur = 0;
        v->fenv = ENV_ONE;
        v->low = v->band = 0;
        v->active = 1;
    }
    if (!v->active) return;                     /* silent: costs nothing */
    if (v->seen_rel != v->rel_seq) {            /* the key came up */
        v->seen_rel = v->rel_seq;
        if (v->stage < 3u) v->stage = 3;
    }
    for (l = 0; l < 3u; l++)
        st[l] = (uint32_t)(((uint64_t)v->inc[l] * scale) >> 16);
    gl = (v->gl * vol) >> 15;                   /* (all of this is 32-bit: the sizes are in the comments) */
    gr = (v->gr * vol) >> 15;
    for (c = 0; c < n >> 4; c++) {              /* 16 frames a chunk: the envelopes and the filter move once a chunk */
        int32_t da, f, q = v->q14, low = v->low, band = v->band, acur = v->acur, ci;
        uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
        const int16_t *t0 = v->tbl[0], *t1 = v->tbl[1], *t2 = v->tbl[2];
        int32_t w0 = v->w[0], w1 = v->w[1], w2 = v->w[2];
        switch (v->stage) {
        case 0:                                 /* attack: a line up */
            v->aenv += (int32_t)v->att;
            if (v->aenv >= ENV_ONE) { v->aenv = ENV_ONE; v->stage = 1; }
            break;
        case 1:                                 /* decay towards the sustain level */
            v->aenv += (((v->sus - v->aenv) >> 4) * (int32_t)v->dec) >> 12;   /* 2^18 * rate (< 2^13) fits */
            if (!v->sus && v->aenv < KILL) { v->active = 0; v->aenv = 0; }
            break;
        default:                                /* release */
            v->aenv -= ((((v->aenv >> 4) * (int32_t)v->rel) >> 12) + 1);
            if (v->aenv < KILL) { v->active = 0; v->aenv = 0; }
            break;
        }
        if (v->life && v->stage < 3u && !--v->life) v->stage = 3;   /* the stab's length is up */
        v->fenv -= ((v->fenv >> 4) * (int32_t)v->fdec) >> 12;
        ci = v->cut_base + (((v->fenv >> 14) * v->fenv_amt) >> 8);
        f = (int32_t)FTAB[ci < 0 ? 0 : ci > 255 ? 255 : ci];
        da = (v->aenv - acur) >> 4;             /* a line over the 16 frames: no steps in the level */
        for (i = 0; i < 16u; i++) {
            int32_t x, s, a, b, hp, y;
            uint32_t ix, fr;
            ix = ph0 >> 24; fr = (ph0 >> 16) & 255u; a = t0[ix]; b = t0[(ix + 1u) & 255u];
            s = a + (((b - a) * (int32_t)fr) >> 8);
            x = (s * w0) >> 15;
            ix = ph1 >> 24; fr = (ph1 >> 16) & 255u; a = t1[ix]; b = t1[(ix + 1u) & 255u];
            s = a + (((b - a) * (int32_t)fr) >> 8);
            x += (s * w1) >> 15;
            ix = ph2 >> 24; fr = (ph2 >> 16) & 255u; a = t2[ix]; b = t2[(ix + 1u) & 255u];
            s = a + (((b - a) * (int32_t)fr) >> 8);
            x += (s * w2) >> 15;
            ph0 += st[0]; ph1 += st[1]; ph2 += st[2];
            low += (f * band) >> 14;                /* a state-variable filter (Chamberlin), f <= 1.0 (Q14): */
            hp = x - low - ((q * band) >> 14);      /* (31000 * 60000 and 16384 * 120000 both fit in 32 bits) */
            if (hp > 120000) hp = 120000; else if (hp < -120000) hp = -120000;
            band += (f * hp) >> 14;
            if (band > 60000) band = 60000; else if (band < -60000) band = -60000;
            if (low > 60000) low = 60000; else if (low < -60000) low = -60000;
            acur += da;
            y = (low * (acur >> 7)) >> 15;          /* 60000 * 2^15 fits */
            out[2u * (c * 16u + i)] += (y * gl) >> 15;
            out[2u * (c * 16u + i) + 1u] += (y * gr) >> 15;
        }
        v->ph[0] = ph0; v->ph[1] = ph1; v->ph[2] = ph2;
        v->low = low; v->band = band; v->acur = acur;
        if (!v->active) return;
    }
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t vi, i, scale;
    int32_t pitch, vol;
    clock_audio(n);                             /* the transport first: its ticks for this block */
    pitch = bend_q12();
    vib_ph += 137130000u;                       /* the mod wheel's vibrato: 5.5 Hz (2^32 * 5.5 * 256 / 44100 a block) */
    pitch += (sine(vib_ph) * (int32_t)midi_mod) >> 11;   /* up to +-1/2 semitone (32767 * 127 >> 11 = 2031) */
    scale = pitch_q16(pitch);
    vol = midi_vol_q15();
    for (vi = 0; vi < NV; vi++)
        render_voice(&V[vi], out, n, scale, vol);
    for (i = 0; i < n && click_left; i++) {     /* the click */
        int32_t s;
        if (click_wait) { click_wait--; continue; }
        click_ph += click_inc;
        s = sine(click_ph) * (int32_t)click_left / 1060;   /* (fades out) */
        out[2u * i] += s;
        out[2u * i + 1u] += s;
        click_left--;
    }
}

/* ---- what survives a power-off (add yours, up to SECTOR_MAX bytes) */
#define SET_VER 3u
static struct { uint8_t oct, ch, ver, sync_int, tempo, click, link, preset; patch_t cur; } set = {0, 0, SET_VER, 0, 120, 0, 0, 0, {0}};
#define CUR (set.cur)                           /* the sound you are on, with what the knobs did to it */
static uint32_t s_dirty, s_t, p_dirty;          /* a change to save (2 s after the last), a change to draw */

static void patch_check(patch_t *p)
{
    uint32_t l;
    if (p->chord >= NCHORD) p->chord = 0;
    if (p->inv > 3u) p->inv = 3;
    for (l = 0; l < 3u; l++) {
        p->L[l].wt &= 7u;
        if (p->L[l].oct < -1) p->L[l].oct = -1;
        if (p->L[l].oct > 1) p->L[l].oct = 1;
        if (p->L[l].lvl > 127u) p->L[l].lvl = 127;
    }
    if (p->res > 127u) p->res = 127;
    if (p->fdec > 127u) p->fdec = 127;
    if (p->att > 127u) p->att = 127;
    if (p->dec > 127u) p->dec = 127;
    if (p->sus > 127u) p->sus = 127;
    if (p->rel > 127u) p->rel = 127;
    if (p->len > 127u) p->len = 127;
    if (p->vari > 127u) p->vari = 127;
    if (p->width > 127u) p->width = 127;
    if (p->gain > 127u) p->gain = 127;
}
static void set_check(void)
{
    if ((int8_t)set.oct < -1 || (int8_t)set.oct > 2) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.click &= 1u;
    if (set.link > 1u) set.link = 0;            /* (CONTROL is never where a power-on starts) */
    if (set.preset >= NPRE) set.preset = 0;
    patch_check(&set.cur);
}
static void set_preset(uint32_t i)
{
    set.preset = (uint8_t)(i % NPRE);
    set.cur = PRE[set.preset].p;
}
static void set_load(void)
{
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {   /* nothing saved (or another version): the defaults */
        set.oct = 0; set.ch = 0; set.ver = SET_VER; set.sync_int = 0; set.tempo = 120; set.click = 0; set.link = 0;
        set_preset(0);
    }
    set_check();
}
static void changed(void) { s_dirty = 1; s_t = fm1_ms; p_dirty = 1; }

/* ---- hits (main loop): one key, one chord */
static const uint32_t INC_C9[12] = {            /* MIDI 120..131 (C9..B9); lower octaves shift right */
    815363807u, 863847862u,915214929u,969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
static uint32_t ages, stab_seed = 0x2545F491u;   /* (libc.c has an rng() of its own, so this one has another name) */
static uint32_t rnd(void) { stab_seed ^= stab_seed << 13; stab_seed ^= stab_seed >> 17; stab_seed ^= stab_seed << 5; return stab_seed; }
static int32_t rnd_pm(int32_t range) { return range ? (int32_t)(rnd() % (2u * (uint32_t)range + 1u)) - range : 0; }   /* -range..+range */
static uint32_t last_root = 255;

static uint32_t mip(uint32_t note) { return note <= 50u ? 0u : note <= 62u ? 1u : note <= 74u ? 2u : note <= 86u ? 3u : note <= 98u ? 4u : 5u; }

static void play(uint32_t root, uint32_t vel)
{
    const patch_t *p = &CUR;
    const chord_t *ch = &CHORD[p->chord % NCHORD];
    int32_t iv[5], n = ch->n, inv = p->inv, i, k;
    uint32_t used = 0, sum = 0, l, vgain;
    if (root > 127u || !vel) return;
    if (p->vari >= 32u) inv += (int32_t)(rnd() % ((p->vari >> 5) + 1u));   /* a different inversion now and then */
    if (inv > n - 1) inv = n - 1;
    for (i = 0; i < n; i++) iv[i] = ch->iv[i];
    for (k = 0; k < inv; k++) {                 /* each step lifts the lowest note an octave */
        int32_t m = 0;
        for (i = 1; i < n; i++) if (iv[i] < iv[m]) m = i;
        iv[m] += 12;
    }
    for (l = 0; l < 3u; l++) sum += p->L[l].lvl;
    if (!sum) sum = 1;
    vgain = 16384u + vel * 129u;                /* velocity: half .. full */
    for (i = 0; i < n; i++) {
        uint32_t vi, pick = 0, best = 0xFFFFFFFFu;
        int32_t note = (int32_t)root + iv[i], pan, cut;
        voice_t *v;
        while (note > 119) note -= 12;
        for (vi = 0; vi < NV; vi++) {           /* a free voice, else the quietest one that is let go, else the oldest */
            uint32_t score;
            if (used >> vi & 1u) continue;
            v = &V[vi];
            if (v->seen_start != v->start_seq) score = 0xFFFFFFF0u;                      /* (just started: leave it) */
            else if (!v->active) score = 0u;
            else if (v->held) score = 0x80000000u + v->age;
            else score = 1u + (uint32_t)v->aenv;
            if (score < best) { best = score; pick = vi; }
        }
        used |= 1u << pick;
        v = &V[pick];
        v->root = (uint8_t)root; v->held = 1; v->age = ++ages;
        pan = n > 1 ? ((i * 2 - (n - 1)) * (int32_t)p->width * 32767) / ((n - 1) * 127) : 0;   /* the chord fanned out */
        v->gl = (int32_t)(((uint32_t)(VBASE * (int32_t)p->gain / 100) * vgain >> 15) * (uint32_t)(32767 - (pan > 0 ? pan : 0)) >> 15);
        v->gr = (int32_t)(((uint32_t)(VBASE * (int32_t)p->gain / 100) * vgain >> 15) * (uint32_t)(32767 + (pan < 0 ? pan : 0)) >> 15);
        for (l = 0; l < 3u; l++) {
            int32_t ln = note + 12 * p->L[l].oct;
            int32_t bend = p->L[l].fine * 8 + rnd_pm((int32_t)p->vari * 2);   /* 1/4096 semitone: a few cents of drift */
            if (ln < 0) ln = 0;
            if (ln > 127) ln = 127;
            v->inc[l] = (uint32_t)(((uint64_t)(INC_C9[(uint32_t)ln % 12u] >> (10u - (uint32_t)ln / 12u)) * pitch_q16(bend)) >> 16);
            v->tbl[l] = WT[mip((uint32_t)ln)][p->L[l].wt & 7u];
            v->w[l] = (int32_t)((uint32_t)p->L[l].lvl * 32767u / sum);
        }
        v->att = ATTSTEP[p->att & 127u];
        v->dec = RATEQ16[p->dec & 127u];
        v->rel = RATEQ16[p->rel & 127u];
        v->fdec = RATEQ16[p->fdec & 127u];
        v->sus = (int32_t)p->sus * 32768;
        v->fenv_amt = p->fenv;
        cut = (int32_t)p->cut + rnd_pm((int32_t)p->vari / 3);   /* the filter a touch more or less open */
        v->cut_base = cut < 0 ? 0 : cut > 255 ? 255 : cut;
        v->q14 = 31000 - (int32_t)p->res * 218; /* damping: 1.9 (none) .. 0.2 (a lot) */
        v->life = LENCH[p->len & 127u];
        v->start_seq++;                         /* last: now the ISR takes it */
    }
    last_root = root;
}
static void stop(uint32_t root)
{
    uint32_t vi;
    for (vi = 0; vi < NV; vi++)
        if (V[vi].held && V[vi].root == root) { V[vi].held = 0; V[vi].rel_seq++; }
}
static void all_off(void)
{
    uint32_t vi;
    for (vi = 0; vi < NV; vi++) { V[vi].held = 0; V[vi].rel_seq++; }
}
static int quiet(void)                          /* nothing sounds, not even a release */
{
    uint32_t vi;
    for (vi = 0; vi < NV; vi++)
        if (V[vi].active || V[vi].seen_start != V[vi].start_seq) return 0;
    return 1;
}
static void midi_cc(uint32_t n, uint32_t v)     /* CC 74 the cutoff, CC 71 the resonance */
{
    if (n == 74u) { CUR.cut = (uint8_t)(v * 2u); changed(); }
    else if (n == 71u) { CUR.res = (uint8_t)v; changed(); }
}

#include "kit_link.h"                           /* the FM-1 as the VIBE FM's controller */
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() (all_off(), clock_stop())
#include "kit_backup.h"                         /* the backup page: settings, blobs, slots to a file and back */

/* ---- the screen: the name, the sound and its knobs, the keyboard with what sounds, the octave; or the GLOBAL page */
#define C_ACC RGB(255, 170, 60)                 /* amber */
#define C_KEY RGB(210, 210, 210)
#define C_OFF RGB(90, 90, 90)
#define C_TXT RGB(200, 200, 200)
#define KEY0 53u                                /* key 0 = F3 (the keys play chords a octave lower: see ROOT_SHIFT) */
#define ROOT_SHIFT 12                           /* a key's chord is rooted an octave below the key */
static int black(uint32_t note) { return (0x54Au >> (note % 12u)) & 1u; }

static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static char *put_bpm(char *p, uint32_t bpm10)
{
    p = put_u(p, bpm10 / 10u);
    *p++ = '.';
    *p++ = (char)('0' + bpm10 % 10u);
    return put(p, " BPM");
}

static void draw_head(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 8, 240, &FONT_S, "STABS", C_ACC, 1);
}

static void draw_patch(void)                    /* the sound, its chord and the four knobs' values */
{
    char s[40], *p;
    draw_text_box(0, 30, 240, &FONT_L, PRE[set.preset % NPRE].name, C_WHITE, 1);
    p = put(s, CHORD[CUR.chord % NCHORD].name);
    p = put(p, "  INV ");
    p = put_u(p, CUR.inv);
    draw_text_box(0, 72, 240, &FONT_S, s, C_ACC, 1);
    p = put(s, "CUT ");
    p = put_u(p, CUR.cut);
    p = put(p, " ENV ");
    p = put_u(p, CUR.fenv);
    draw_text_box(0, 94, 240, &FONT_S, s, C_TXT, 1);
    p = put(s, "LEN ");
    if (CUR.len) p = put_u(p, CUR.len); else p = put(p, "HOLD");
    p = put(p, " VAR ");
    p = put_u(p, CUR.vari);
    draw_text_box(0, 112, 240, &FONT_S, s, C_TXT, 1);
}

static void draw_keys(uint32_t lit)             /* bit k: key k is the root of a chord that sounds */
{
    uint32_t k, w = 0;
    cv_begin(240, 56, C_BLACK);
    for (k = 0; k < 27u; k++)                   /* 16 white keys of 14 px from x = 8 */
        if (!black(KEY0 + k)) {
            cv_rect(8 + (int32_t)w * 14, 0, 13, 56, lit >> k & 1u ? C_ACC : C_KEY);
            w++;
        }
    for (k = 0, w = 0; k < 27u; k++)            /* the black ones on the line between two white */
        if (black(KEY0 + k))
            cv_rect(8 + (int32_t)w * 14 - 5, 0, 9, 34, lit >> k & 1u ? C_ACC : C_BLACK);
        else
            w++;
    cv_blit(0, 140);
}

static void draw_status(int32_t oct, uint32_t ch)
{
    char s[24], *p = put(s, "OCT ");
    *p++ = oct < 0 ? '-' : '+';
    *p++ = (char)('0' + (oct < 0 ? -oct : oct));
    p = put(p, "  MIDI ");
    if (ch) { p = put(p, "CH "); put_u(p, ch); } else put(p, "OMNI");
    draw_text_box(0, 220, 240, &FONT_S, s, C_OFF, 1);
}

static void draw_midi(uint32_t src, uint32_t bpm10, uint32_t ext, uint32_t run)   /* where notes came from, the tempo */
{
    char s[40], *p = s;
    *p = 0;
    if (src) p = put(p, src == 2u ? "TRS IN  " : "USB IN  ");
    p = put(p, ext ? "SYNC " : run ? "PLAY " : "");
    put_bpm(p, ext ? (bpm10 + 5u) / 10u * 10u : bpm10);   /* (a master's tempo is measured to ~0.3 %: whole BPM) */
    draw_text_box(0, 200, 240, &FONT_S, s, run ? C_TXT : C_OFF, 1);
}

static void draw_global(void)                   /* the GLOBAL page, all of it */
{
    char s[40], *p;
    lcd_fill(0, 30, 240, 170, C_BLACK);
    draw_text_box(0, 30, 240, &FONT_S, "GLOBAL", C_ACC, 1);
    p = put(s, "K1 MIDI CH   ");
    if (set.ch) put_u(p, set.ch); else put(p, "OMNI");
    draw_text_box(0, 60, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 80, 240, &FONT_S, set.sync_int ? "K2 SYNC  INTERNAL" : "K2 SYNC  AUTO", C_TXT, 1);
    p = put(s, "K3 TEMPO  ");
    put_u(p, set.tempo);
    draw_text_box(0, 100, 240, &FONT_S, s, C_TXT, 1);
    draw_text_box(0, 120, 240, &FONT_S, set.click ? "K4 CLICK  ON" : "K4 CLICK  OFF", C_TXT, 1);
#if !BOARD_SMK37
    p = put(s, "SEL VIBE LINK  ");
    put(p, LINK_NAME[link_mode % 3u]);
    draw_text_box(0, 140, 240, &FONT_S, s, C_TXT, 1);
#endif
    draw_text_box(0, 170, 240, &FONT_S, "REC = TAP   GLO = BACK", C_OFF, 1);
}

/* ---- MIDI in: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t idle_ok;
static void app_idle(void)
{
    if (idle_ok) midi_poll(1);
}

static int32_t step_clamp(int32_t v, int32_t e, int32_t lo, int32_t hi)
{
    v += e;
    return v < lo ? lo : v > hi ? hi : v;
}

static void app_main(void)
{
    uint32_t prev = 0, k, lit_drawn = ~0u, status_drawn = ~0u;
    uint32_t midi_drawn = ~0u, page = 0, page_drawn = ~0u;   /* page: 0 the sound, 1 GLOBAL */
    uint8_t held[27] = {0};                     /* the root each key plays */
    set_load();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    click_on = set.click;
    link_set(set.link);

    draw_head();
    p_dirty = 1;

    for (;;) {
        uint32_t keys, down, up, rel, b, lit = 0, st;
        int32_t oct = (int8_t)set.oct, e;
        uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * oct - ROOT_SHIFT);
        if (mirror_poll()) {                    /* FM-1 Mirror opened (or rows were lost): everything drawn again */
            draw_head();
            lit_drawn = status_drawn = midi_drawn = page_drawn = ~0u;
            p_dirty = 1;
        }
        if (backup_poll()) { platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        platform_poll();
        clock_poll();

        if (link_mode == 2u) {                  /* VIBE LINK CONTROL: the panel is the VIBE's */
            int32_t o = oct;
            if (link_control(&o)) { draw_head(); lit_drawn = status_drawn = midi_drawn = page_drawn = ~0u; p_dirty = 1; prev = fm1_in.notes; }
            if (o != oct) { set.oct = (uint8_t)o; s_dirty = 1; s_t = fm1_ms; }
            set.link = link_mode;
            midi_poll(0);                       /* (MIDI in still plays nothing here: the voices were stopped) */
            all_off();
            continue;
        }

        keys = fm1_in.notes;                    /* bit k: key k (0 = F3 .. 26 = G5) */
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {             /* (a key stops the chord it started: the octave may change meanwhile) */
            if (down >> k & 1u) { held[k] = (uint8_t)(base + k); key_note(1, held[k], 100); }
            if (up >> k & 1u) key_note(0, held[k], 0);
        }

        b = fm1_input_edges(&rel);              /* buttons pressed since the last call (bit = button id) */
        link_buttons(b, rel);                   /* (VIBE LINK ON: they go out as well) */
        link_master();
        if (b & (1u << BTN_OCT_DOWN) && oct > -1) { set.oct = (uint8_t)(oct - 1); s_dirty = 1; s_t = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); s_dirty = 1; s_t = fm1_ms; }
        if (b & (1u << BTN_PLAY)) clock_toggle();
        if (b & (1u << BTN_GLO)) page ^= 1u;
        if (b & (1u << BTN_HOME)) page = 0;
        if ((e = link_enc_take(ENC_PRESETS)) != 0) {   /* the sound: 16 of them, round and round */
            set_preset((uint32_t)((int32_t)set.preset + e + (int32_t)NPRE * 64) % NPRE);
            changed();
        }
        if (prog_req) {                         /* a MIDI program change */
            set_preset(prog_req - 1u);
            prog_req = 0;
            changed();
        }
        if (page == 1u) {                       /* GLOBAL */
            int32_t c;
            uint32_t chg = 0;
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); chg = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.tempo + e; set.tempo = (uint8_t)(c < 40 ? 40 : c > 240 ? 240 : c); clk_tempo = set.tempo; chg = 1; }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { set.click = e > 0; click_on = set.click; chg = 1; }
            if (b & (1u << BTN_REC)) { clock_tap(); set.tempo = (uint8_t)clk_tempo; chg = 1; }
            if (b & (1u << BTN_SEL)) { link_set(link_mode + 1u); set.link = link_mode; chg = 1; }
            if (chg) { s_dirty = 1; s_t = fm1_ms; page_drawn = ~0u; }
            if (link_mode == 2u) { all_off(); continue; }
        } else {                                /* the sound's own controls: they change the sound you are on */
            if ((e = link_enc_take(ENC_ALGORITHM)) != 0) { CUR.chord = (uint8_t)((int32_t)(CUR.chord + e + (int32_t)NCHORD * 64) % (int32_t)NCHORD); changed(); }
            if ((e = link_enc_take(ENC_SELECT)) != 0) { CUR.inv = (uint8_t)step_clamp(CUR.inv, e, 0, 3); changed(); }
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { CUR.cut = (uint8_t)step_clamp(CUR.cut, e * 4, 0, 255); changed(); }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { CUR.fenv = (uint8_t)step_clamp(CUR.fenv, e * 4, 0, 255); changed(); }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { CUR.len = (uint8_t)step_clamp(CUR.len, e, 0, 127); changed(); }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { CUR.vari = (uint8_t)step_clamp(CUR.vari, e * 2, 0, 127); changed(); }
        }
        midi_ch = set.ch;

        midi_poll(0);

        oct = (int8_t)set.oct;
        base = (uint32_t)((int32_t)KEY0 + 12 * oct - ROOT_SHIFT);
        for (k = 0; k < NV; k++)                /* the chords that are held, on the keys of this octave */
            if (V[k].held && V[k].root >= base && V[k].root < base + 27u)
                lit |= 1u << (V[k].root - base);
        for (k = 0; k < 27u; k++)
            fm1_led_key(KEY_LED(k), lit >> k & 1u);
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        fm1_led_key(BTN_GLO, page == 1u);
        {
            static uint32_t beat_seen, beat_t;   /* PLAY: lit while it runs, out for a moment on each beat */
            if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
            fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
        }

        idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
        if (page != (page_drawn & 0xFFu) || page_drawn == ~0u) {
            page_drawn = page;
            if (page == 1u) draw_global();
            else { lcd_fill(0, 30, 240, 170, C_BLACK); lit_drawn = midi_drawn = ~0u; p_dirty = 1; }
        }
        if (page == 0u) {                       /* redraw only what changed */
            if (p_dirty) { p_dirty = 0; draw_patch(); }
            if (lit != lit_drawn) { lit_drawn = lit; draw_keys(lit); }
            if ((st = midi_src | clock_bpm10() << 2 | (uint32_t)clk_ext() << 14 | clk_run << 15) != midi_drawn) {
                midi_drawn = st; draw_midi(midi_src, clock_bpm10(), (uint32_t)clk_ext(), clk_run);
            }
        }
        if ((st = (uint32_t)(oct + 2) | (uint32_t)set.ch << 4) != status_drawn) { status_drawn = st; draw_status(oct, set.ch); }
        idle_ok = 0;

        if (s_dirty && quiet() && !clk_run && fm1_ms - s_t > 2000u) {   /* 2 s after the change, silent and stopped (an
                                                 * erase stalls the sound and the clock) */
            set_check();
            settings_save(&set, sizeof set);
            s_dirty = 0;
        }
    }
}
