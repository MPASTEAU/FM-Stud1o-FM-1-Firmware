/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* VOICE: formant oscillator, sung vowels from the keyboard. 4 voices.
 * After D. H. Klatt, "Software for a cascade/parallel formant synthesizer",
 * JASA 67 (1980): a glottal source (derivative of a Rosenberg (1971) pulse,
 * no DC) into four two-pole resonators in cascade, F1 -> F2 -> F3 -> F4.
 * Design follows klattsch by Tony Gies (MIT, design reference only, no code
 * copied). Formant data from Klatt (1980) and Hillenbrand et al. (1995).
 *
 *   source  rising half-sine while opening (Tp), falling quarter-sine while
 *           closing (Tn), 0 while closed; the closure step goes through blep()
 *   BUZZ    open quotient 0.9 .. 0.35 and a one-pole spectral tilt
 *   BREATH  noise, louder while the glottis is open, mixed before the
 *           resonators; at the top the voicing fades out (whisper)
 *   F1..F4  y = A x + B y1 + C y2, C = -r^2, B = 2 r cos(2 pi F / FS),
 *           A = 1 - B - C (unity gain at DC), Q30 coefficients per block;
 *           F4 is fixed at 3300 Hz and moves only with SHIFT / key tracking
 *   PRES    out = y + k (y - y[-1]), a first-difference shelf; k follows BUZZ
 *
 * Voice state: ph[0] glottal phase, ph[1..2] F4 y1 / y2, s[0..5] F1..F3
 * y1 / y2, s[6] tilt, s[7] TALK progress (Q24, bits 0..24) and the note's
 * random vowel (bits 25..31). Formant key tracking is fixed at 30 / 127. */
#define FMT_FOLOW 30
#define FMT_TALK_MASK 0x01FFFFFF

/* formants (Hz) of A E I O U: adult male means, Hillenbrand et al., JASA 97
 * (1995) (/a/ hod, /E/ head, /i/ heed, /o/ hoed, /u/ who'd); bandwidths (Hz)
 * in the range of Klatt (1980) and of measured vowel bandwidths */
static const uint16_t VOWEL_F[5][3] = {
    {768, 1333, 2522}, {580, 1799, 2605}, {342, 2322, 3000}, {497, 910, 2459}, {378, 997, 2343},
};
static const uint8_t VOWEL_B[5][3] = {
    {90, 100, 160}, {70, 100, 170}, {50, 120, 200}, {70, 80, 150}, {60, 80, 150},
};
/* 2^(k/12), Q16, k = 0..12 */
static const uint32_t SEMI_Q16[13] = {
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072,
};

/* 2^(st16 / 192) in Q16 (st16 in 1/16 semitone), clamped to 1/16 .. 16.
 * Divisions by constants are written as multiplies: -Os keeps them as divides */
static uint32_t fmt_ratio(int32_t st16)
{
    int32_t o, k;
    uint32_t r;
    st16 = clamp(st16, -4 * 192, 4 * 192 - 1) + 4 * 192;   /* 0 .. 8 octaves */
    o = (st16 * 2731) >> 19;                            /* / 192, exact for 0 .. 1535 */
    k = st16 - o * 192;
    r = SEMI_Q16[k >> 4] + (((SEMI_Q16[(k >> 4) + 1] - SEMI_Q16[k >> 4]) * (uint32_t)(k & 15)) >> 4);
    return o >= 4 ? r << (o - 4) : r >> (4 - o);
}

/* the three formants of vowel position pos (0..127 << 8, A E I O U), Hz * 16 */
static void vowel_at(int32_t pos, int32_t *f, int32_t *b)
{
    int32_t x = (clamp(pos, 0, 127 << 8) * 33027) >> 20, i = x >> 8, fr = x & 255, j;   /* * 4 / 127 */
    if (i >= 4) {
        i = 3;
        fr = 256;
    }
    for (j = 0; j < 3; j++) {
        f[j] = (VOWEL_F[i][j] << 4) + (((VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr) >> 4);
        b[j] = (VOWEL_B[i][j] << 4) + (((VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) >> 4);
    }
}

typedef struct { int32_t a, b, c; } fres_t;

/* Dah: the choir, after the Roland VP-330's Human Voice and its ensemble. POLY (a choir: not a MONO lead or bass):
 *   each voice  a vibrato of its own, 4.9 .. 5.7 Hz (the note's random bits), up to 22 cents, coming in over ~0.4 s
 *               after the note as a singer's does, and a fixed detune of +-3 cents: the voices never beat in step
 *   the part    an ensemble on the voices' sum: three taps of one 23 ms line around 9 ms, each moved by a slow
 *               (0.63 Hz, +-1.5 ms) and a fast (6.1 Hz, +-0.25 ms) LFO, 120 degrees apart, mixed with the dry:
 *               one voice sounds as many (the BBD ensemble of the string and choir machines)
 * In the part's engine memory (eng_mem: 2.1 KB, every part) */
#define FE_LEN 1024u
typedef struct {
    int16_t buf[FE_LEN];
    uint32_t w, lph[2], time;
    int32_t d[3];                                       /* each tap's delay at the end of the last block, Q8 samples */
    uint32_t on[NVOICE];                                /* each voice's note-on, in blocks (its vibrato's onset) */
    uint32_t quiet;                                     /* samples of silence written in a row: FE_LEN, the line is empty */
} fmt_mem_t;
static fmt_mem_t *fmt_of(const track_t *t) { return (fmt_mem_t *)ENG_MEM(t - trk); }
static int fmt_choir(const track_t *t) { return t->p[P_VOICE] == V_POLY; }
static void formant_post(track_t *t, int32_t *out, uint32_t n)
{
    fmt_mem_t *M = fmt_of(t);
    uint32_t i, k, w = M->w;
    int32_t wet[CTL], any = 0;
    M->time++;
    M->lph[0] += 1963458u;                              /* 0.63 Hz, a block of 32 */
    M->lph[1] += 19011260u;                             /* 6.1 Hz */
    M->w = w + n;
    for (i = 0; i < n; i++)
        any |= out[i];
    if (!any && M->quiet >= FE_LEN) {                   /* (Dah) nothing in, nothing left in the line: nothing out (it ran on
                                                         * in silence, 5 % of a core a track) */
        M->d[0] = M->d[1] = M->d[2] = 0;
        return;
    }
    M->quiet = any ? 0 : M->quiet + n;
    for (i = 0; i < n; i++) {
        M->buf[(w + i) & (FE_LEN - 1u)] = (int16_t)clamp(out[i] >> 2, -32768, 32767);
        wet[i] = 0;
    }
    if (!fmt_choir(t)) {
        M->d[0] = M->d[1] = M->d[2] = 0;
        return;
    }
    for (k = 0; k < 3u; k++) {                          /* a tap over the block (all of it written: 300 samples behind) */
        int32_t d1 = (400 << 8) + ((sine_i(M->lph[0] + k * 1431655765u) * 66) >> 7) +
                     ((sine_i(M->lph[1] + k * 1431655765u) * 11) >> 7);
        int32_t d = M->d[k] ? M->d[k] : d1, dq = n ? (d1 - d) / (int32_t)n : 0;
        const int16_t *buf = M->buf;
        M->d[k] = d1;
        for (i = 0; i < n; i++, d += dq) {
            uint32_t at = w + i - (uint32_t)(d >> 8);
            int32_t a = buf[at & (FE_LEN - 1u)], b = buf[(at - 1u) & (FE_LEN - 1u)];
            wet[i] += a + (((b - a) * (d & 255)) >> 8);
        }
    }
    for (i = 0; i < n; i++)
        out[i] = ((out[i] + (wet[i] << 2)) * 13) >> 5;  /* dry + the three taps, about the level of the dry alone */
}
#if FELUCCA_CPU2
/* breath noise: an xorshift for all a part's voices (one per part, as the two cores render parts at once) */
_Static_assert(NTRK == 8, "formant_nz: a seed per part");
static int32_t formant_nz[NTRK] = {0x2545F491, 0x2545F491, 0x2545F491, 0x2545F491,
                                   0x2545F491, 0x2545F491, 0x2545F491, 0x2545F491};
#define FORMANT_NZ(t) formant_nz[C1_PI(t)]
#else
static int32_t formant_nz = 0x2545F491;                 /* breath noise, one xorshift for all voices (one core) */
#define FORMANT_NZ(t) formant_nz
#endif

/* Klatt resonator coefficients (Q30) for F, BW in Hz * 16 */
static void fres_coef(fres_t *r, uint32_t f16, uint32_t bw16)
{
    int32_t s = sine_i(f16 * 3044u);                    /* sin(pi F / FS), Q15 (2^32 / (2 FS) / 16) */
    int32_t x = (int32_t)(bw16 * 4781u);                /* pi BW / FS, Q30 (<= 0.2) */
    int32_t x2 = (int32_t)(((int64_t)x * x) >> 30), x3 = (int32_t)(((int64_t)x2 * x) >> 30);
    int32_t x4 = (int32_t)(((int64_t)x3 * x) >> 30);
    int32_t e = (1 << 30) - x + (x2 >> 1) - (int32_t)(((int64_t)x3 * 178956971) >> 30)   /* exp(-x): x^3 / 6, */
                + (int32_t)(((int64_t)x4 * 44739243) >> 30);                            /* x^4 / 24 */
    int32_t cs = (1 << 30) - 2 * s * s;                 /* cos(2 pi F / FS) = 1 - 2 sin^2, Q30 */
    r->b = (int32_t)(((int64_t)e * cs) >> 29);          /* 2 r cos */
    r->c = -(int32_t)(((int64_t)e * e) >> 30);          /* -r^2 */
    r->a = (1 << 30) - r->b - r->c;
}

static void formant_note_on(track_t *t, voice_t *v)
{
    fmt_of(t)->on[(uint32_t)(v - t->v) % NVOICE] = fmt_of(t)->time;   /* (Dah: its vibrato starts over) */
    v->s[7] = (int32_t)((noise32(&FORMANT_NZ(t)) >> 25) << 25);   /* TALK starts over; a random vowel (RAND) */
    if (!v->env && !v->env_out) {                       /* a fresh voice (not a retrigger): from rest */
        uint32_t i;
        v->ph[0] = 0;                                   /* the opening starts at zero: no click */
        v->ph[1] = v->ph[2] = 0;
        for (i = 0; i < 7u; i++)
            v->s[i] = 0;
    }
}

/* a resonator over the block x, in place (its last two outputs *p1, *p2) */
static __attribute__((noinline)) void fres_run(const fres_t *r, int32_t *x, uint32_t n, int32_t *p1, int32_t *p2)
{
    int32_t a = r->a, b = r->b, c = r->c, y1 = *p1, y2 = *p2;
    for (; n; n--) {
        int32_t y = (int32_t)(((int64_t)a * *x + (int64_t)b * y1 + (int64_t)c * y2 + (1 << 29)) >> 30);
        y2 = y1;
        *x++ = y1 = y;
    }
    *p1 = y1;
    *p2 = y2;
}
static void formant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t z[CTL];
    fres_t r1, r2, r3, r4;
    int32_t fa[3], ba[3], fb[3], bb[3], k, j, buzz, oq, tilt, gv, gn, og, ogk;
    uint32_t inc = m->inc, i, te, tp, rp, rn, ratio, bws, f0;
    if (fmt_choir(t)) {                                 /* (Dah) the singer's vibrato and the voice's own detune */
        const fmt_mem_t *M = fmt_of(t);
        uint32_t r = ((uint32_t)v->s[7] >> 25) & 127u, age = M->time - M->on[(uint32_t)(v - t->v) % NVOICE];
        int32_t dep = age >= 551u ? 419 : (int32_t)((419u * age) / 551u);   /* 22 cents, in over ~0.4 s */
        int32_t vib = (sine_i(M->time * ((4900u + r * 6u) * 3117u) + (r << 25)) * dep) >> 15;
        vib += ((int32_t)r - 64) * 57 / 64;             /* +-3 cents */
        inc += (uint32_t)(((int64_t)inc * vib) >> 15);
    }
    uint32_t ph = v->ph[0];
    int32_t y1 = v->s[0], y2 = v->s[1], y3 = v->s[2], y4 = v->s[3], y5 = v->s[4], y6 = v->s[5];
    int32_t y7 = (int32_t)v->ph[1], y8 = (int32_t)v->ph[2], lp = v->s[6], nst = FORMANT_NZ(t);

    /* vowel: VOWEL -> VOWL2 over TALK after note-on; ENV / LFO -> FLT move both */
    k = 0;
    if (p[P_E2]) {
        uint32_t g = ((uint32_t)v->s[7] & FMT_TALK_MASK) + ENV_LIN[p[P_E2] & 127];
        g = g > (1u << 24) ? 1u << 24 : g;
        v->s[7] = (int32_t)(((uint32_t)v->s[7] & ~(uint32_t)FMT_TALK_MASK) | g);
        k = (int32_t)(g >> 9);                          /* Q15 */
        k = (k * (65536 - k)) >> 15;                    /* ease out: the mouth opens fast, then settles */
    }
    {   /* RAND: both vowels move towards this note's random vowel (0 = off, 127 = fully random) */
        int32_t rv = (int32_t)(((uint32_t)v->s[7] >> 25) << 8), v0 = p[P_E0] << 8, v1 = p[P_E1] << 8;
        v0 += ((rv - v0) * p[P_E7] * 258) >> 15;
        v1 += ((rv - v1) * p[P_E7] * 258) >> 15;
        vowel_at(v0 + m->cutoff, fa, ba);
        vowel_at(v1 + m->cutoff, fb, bb);
    }
    /* SHIFT (semitones) and FOLOW (key tracking around C4, fixed), one ratio for all four */
    ratio = fmt_ratio(p[P_E3] * 16 + ((FMT_FOLOW * (v->pitch_cur - 60 * 16) * 516) >> 16));   /* FOLOW / 127 */
    bws = fmt_ratio((64 - p[P_E6]) * 4);                /* Q: bandwidth x2.5 .. x0.4 */
    f0 = (uint32_t)(((uint64_t)inc * 705600u) >> 32);   /* F0 in Hz * 16 */
    for (j = 0; j < 3; j++) {
        int32_t f = fa[j] + (((fb[j] - fa[j]) * k) >> 15), b = ba[j] + (((bb[j] - ba[j]) * k) >> 15);
        f = (int32_t)(((int64_t)f * ratio) >> 16);
        b = (int32_t)(((((int64_t)b * ratio) >> 16) * bws) >> 16);
        if (j == 0 && (uint32_t)f < f0 + (f0 >> 4) && f > 0) {   /* sung high: F1 follows F0 (sopranos do), */
            b = (int32_t)(((int64_t)b * (int32_t)(f0 + (f0 >> 4))) / f);   /* same Q: no boom on the fundamental */
            f = (int32_t)(f0 + (f0 >> 4));
        }
        fa[j] = clamp(f, 60 * 16, 7000 * 16);
        ba[j] = clamp(b, 20 * 16, 1500 * 16);
    }
    fres_coef(&r1, (uint32_t)fa[0], (uint32_t)ba[0]);
    fres_coef(&r2, (uint32_t)fa[1], (uint32_t)ba[1]);
    fres_coef(&r3, (uint32_t)fa[2], (uint32_t)ba[2]);
    fres_coef(&r4, (uint32_t)clamp((int32_t)((3300u * 16u * (uint64_t)ratio) >> 16), 60 * 16, 7000 * 16),
              (uint32_t)clamp((int32_t)((((250u * 16u * (uint64_t)ratio) >> 16) * bws) >> 16), 20 * 16, 1500 * 16));

    /* source: BUZZ (+ SHP modulation, + velocity) -> open quotient and tilt */
    buzz = clamp((p[P_E4] << 8) + m->shape - (64 << 8) + (v->vel - 96) * 40, 0, 127 << 8);
    oq = 58982 - ((buzz * 284) >> 8);                   /* Q16: 0.90 .. 0.35 */
    tilt = 2500 + ((buzz * 109) >> 8);                  /* one-pole coefficient Q14: dark .. open */
    te = (uint32_t)oq << 16;                            /* closure (end of the open phase) */
    tp = (te >> 8) * 166u;                              /* opening: 65 % of it, closing 35 % */
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - p[P_E5] * p[P_E5] * 2;                 /* BREATH: voicing fades at the top */
    gn = p[P_E5] * 258;                                 /* noise: Q15, up to 1.0 */
    og = 13000 - ((p[P_E6] - 64) * 50);                 /* output: narrower bands ring louder */
    og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - v->pitch_cur) / 4)) >> 16);   /* 1.5 dB / oct: low notes are sparse pulses */
    ogk = (og >> 2) * (4 + (buzz >> 10));               /* presence k = 1 .. 4.9 */

    for (i = 0; i < n; i++) {                           /* (passes over the block, few values each: all in one loop
                                                         * most of them were spilled, half its time) */
        int32_t e;
        if (ph < tp)                                    /* opening: + sin(pi u) * Tn / Tp */
            e = (sine_i(((ph >> 16) * rp) << 1) * 17644) >> 15;
        else if (ph < te)                               /* closing: - sin(pi / 2 u) */
            e = -sine_i(((ph - tp) >> 16) * rn);
        else
            e = 0;
        if (ph - te < inc || ph - te > 0xFFFFFFFFu - inc)
            e += blep(ph - te, inc) >> 1;               /* the closure step, band-limited */
        z[i] = e;
        ph += inc;
    }
    for (i = 0; i < n; i++) {
        lp += ((z[i] - lp) * tilt) >> 14;
        z[i] = (lp * gv) >> 15;
    }
    if (gn) {
        uint32_t q = ph - inc * n;
        for (i = 0; i < n; i++, q += inc) {
            int32_t nz = (((int32_t)(noise32(&nst) >> 16) - 32768) * gn) >> 15;
            z[i] += q < te ? nz : nz >> 1;              /* aspiration follows the glottal opening */
        }
    }
    for (i = 0; i < n; i++)                             /* F1 -> F2 -> F3 -> F4, Q30, rounded; the signal x 64 inside: */
        z[i] <<= 6;                                     /* the rounding dead band of F1 (+-0.5 / A, ~340 at 270 Hz) */
    fres_run(&r1, z, n, &y1, &y2);                      /* stays below 6 LSB */
    fres_run(&r2, z, n, &y3, &y4);
    fres_run(&r3, z, n, &y5, &y6);
    for (i = 0; i < n; i++) {
        int32_t a = (int32_t)(((int64_t)r4.a * z[i] + (int64_t)r4.b * y7 + (int64_t)r4.c * y8 + (1 << 29)) >> 30);
        y8 = y7;
        y7 = clamp(a, -(1 << 28), 1 << 28);             /* int32 state stays far from overflow */
        z[i] = soft_knee(clamp((int32_t)(((int64_t)y7 * og + (int64_t)(y7 - y8) * ogk) >> 21), -200000, 200000), 24000);
    }
    voice_out(out, z, n, m, 1);
    v->ph[0] = ph;
    v->ph[1] = (uint32_t)y7;
    v->ph[2] = (uint32_t)y8;
    FORMANT_NZ(t) = nst;
    v->s[0] = y1;
    v->s[1] = y2;
    v->s[2] = y3;
    v->s[3] = y4;
    v->s[4] = y5;
    v->s[5] = y6;
    v->s[6] = lp;
}

static const preset_t FORMANT_PRESETS[] = {
    /* VOWEL VOWL2 TALK SHIFT | BUZZ BREATH Q RAND */
    {"CHOIR AAH", {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 70, 15, 90), PAT(5)},
    {"VOX LEAD", {32, 0, 0, 2, 90, 8, 72, 0}, {6, 70, 105, 55}, 0, 1, FX(0, 20, 45, 40), PAT(4)},
    {"WOW BASS", {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(10, 0, 10, 10), PAT(8)},
    {"WHISPER", {0, 95, 88, 3, 50, 120, 50, 0}, {50, 90, 110, 90}, 0, 0, FX(0, 40, 30, 70), PAT(5)},
};

static const engine_t ENG_FORMANT = {
    .name = "VOICE",
    .page_title = {"VOWL", "TONE"},
    .edit = {
        {"VOWL", F_INT, 0, 127, 0, 0, 0},
        {"VOWL2", F_INT, 0, 127, 64, 0, 0},
        {"TALK", F_TIME, 0, 127, 0, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"Q", F_PCT, 0, 127, 64, 0, 0},
        {"RAND", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = FORMANT_PRESETS,
    .npresets = NELEM(FORMANT_PRESETS),
    .note_on = formant_note_on,
    .render = formant_render,
    .knob = {P_E0, P_E4, P_E5, P_E2},
    .poly = 4,
    .mem = sizeof(fmt_mem_t),
};
