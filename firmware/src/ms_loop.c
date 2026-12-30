/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) LIVE's CHORDS, eight on its last white keys: a key takes every track that follows to its chord, at once, the notes
 * they share going on; again: back to the notes as written. Nothing moves unless a key is pressed, but for the LOOP: what
 * the keys did, recorded once and played round, in bars, whatever the patterns' lengths. REC arms it; the first key starts
 * it on its bar (stopped: PLAY does, with the chord there is), REC again closes it on the nearest bar, then stops it and
 * starts it. A key pressed while it plays stops it: the hand has the chords. Keys land on the 1/8 nearest. The audio ISR
 * runs it before the tracks' steps, on the metronome's 1/16 (clk_pos), so a step and a change together strike once. Kept
 * with the chords in the project as the pattern heap's record 0 of track 1 (pstore.c; mlp_store, main loop). Included by
 * seq.c */
#define LC_N 8u
#define LC_OFFSET 9u                                 /* cur: moved, by a chord no key has any more */
typedef struct { int8_t sh; uint8_t q, n; int8_t v[MS_VN]; } lc_pad_t;   /* the root over the home note, the type (CT_*; 0
                                                      * none), its own voicing (ms_x.v) */
static struct {
    lc_pad_t pad[LC_N];
    int8_t sh;                                       /* the shift now */
    uint8_t cur, pg, view;                           /* the chord on (0 as written); the patterns' page; EDIT's view */
    uint8_t hn, h[8];                                /* the last chord played by hand (lc_heard) */
} lc XRAM_BSS;
static volatile uint32_t lc_rec XRAM_BSS;            /* REC's button, a bit (the UI) */
#define MLP_MAX 60u                                  /* changes */
#define MLP_BARS 64u
enum { MLP_OFF, MLP_ARM, MLP_REC };
typedef struct { uint16_t at; uint8_t p; } mlp_ev_t;  /* at: in 1/16; p: the chord (0 as written) */
static struct {
    mlp_ev_t ev[MLP_MAX];
    uint8_t n, bars;
    uint32_t abs, base;                              /* 1/16 since PLAY; the start of this round */
    uint8_t st, dirty, load, skip;                   /* dirty: to store (2: say so); load: to read back; skip: the tracks
                                                      * whose next step starts in this block (ms_apply) */
    uint8_t off, re;                                 /* off: it does not play; re: from its start, on the next bar */
} mlp XRAM_BSS;
static int mlp_on(void) { return mlp.st == MLP_OFF && !mlp.off && mlp.bars; }

static __attribute__((noinline)) void lc_go(uint32_t p, uint32_t n)   /* chord p (0: as written); n: the block's steps' samples */
{
    static const lc_pad_t none;
    const lc_pad_t *c = p && p <= LC_N && lc.pad[p - 1u].q ? &lc.pad[p - 1u] : &none;
    uint32_t k;
    lc.cur = (uint8_t)(c == &none ? 0u : p);
    if (lc.sh == c->sh && ms_x.q == c->q && ms_x.vn == c->n && !memcmp(ms_x.v, c->v, sizeof c->v))
        return;
    lc.sh = c->sh;
    ms_x.q = c->q;
    ms_x.vn = c->n;
    memcpy(ms_x.v, c->v, sizeof c->v);
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u, cl;
        if (!ms_linked(k))
            continue;
        cl = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
        if (n && (t->seq_pos >= 0x7FFFFFFFu ||
                  (t->seq_pos + n >= cl && st_kind(seq_at(t, (t->seq_idx + 1u) % len)) != ST_TIE)))
            mlp.skip |= (uint8_t)(1u << k);
        ms_apply(k, lc.sh);
        mlp.skip = 0;
    }
}
static void lc_reset(void) { memset(&lc, 0, sizeof lc); }
/* a note played by hand on a track (seq.c key_on, midi_control.c): with those still held, the chord REC + a key keeps */
static __attribute__((noinline)) void lc_heard(const track_t *t, uint32_t x)
{
    uint32_t i, n = 0;
    for (i = 0; i < lc.hn; i++)
        if (lc.h[i] != x && (midi_local_held(t, lc.h[i]) || midi_note_held(t, lc.h[i])))
            lc.h[n++] = lc.h[i];
    if (n < sizeof lc.h)
        lc.h[n++] = (uint8_t)x;
    lc.hn = (uint8_t)n;
}

static void mlp_put(uint32_t at)
{
    if (mlp.n && mlp.ev[mlp.n - 1u].at == at)
        mlp.n--;
    if (mlp.n >= MLP_MAX)
        return;
    mlp.ev[mlp.n].at = (uint16_t)at;
    mlp.ev[mlp.n++].p = lc.cur > LC_N ? 0u : lc.cur;
}
static void mlp_begin(uint32_t base)
{
    mlp.st = MLP_REC;
    mlp.n = mlp.bars = mlp.re = 0;
    mlp.base = base;
    mlp_put(0);
}
static __attribute__((noinline)) void mlp_note(void)   /* a chord's key was pressed */
{
    uint32_t half = clk_pos != CLK_START && clk_pos >= div_samples(2) / 2u;
    if (!song.playing || mlp.st == MLP_OFF)
        return;
    if (mlp.st == MLP_ARM)
        mlp_begin((mlp.abs + 8u) / 16u * 16u);
    else
        mlp_put(mlp.abs < mlp.base ? 0u : (2u * (mlp.abs - mlp.base) + half + 2u) / 4u * 2u);
}
static __attribute__((noinline)) void lc_key(uint32_t k)   /* LIVE's key k (the ISR: at once) */
{
    uint32_t p = key_place(k), was = (uint32_t)mlp_on();
    if (key_black(k) || p < LC_N || p >= 2u * LC_N || !lc.pad[p - LC_N].q)
        return;
    p -= LC_N - 1u;
    if (was) {                                       /* (the LOOP's no more) */
        mlp.off = 1;
        mlp.dirty = 1;
    }
    lc_go(lc.cur == p && !was ? 0u : p, 0);
    mlp_note();
}
static const mlp_ev_t *mlp_at(uint32_t pos)          /* the change in force there */
{
    uint32_t i, j = mlp.n - 1u;
    for (i = 0; i < mlp.n; i++)
        if (mlp.ev[i].at <= pos)
            j = i;
    return &mlp.ev[j];
}
/* REC pressed (or STOP while it records: go 0): closed on the nearest bar */
static void mlp_close(uint32_t go)
{
    uint32_t d = mlp.abs < mlp.base ? 0u : mlp.abs - mlp.base, b = (d + 8u) / 16u;
    b = b < 1u ? 1u : b > MLP_BARS ? MLP_BARS : b;
    while (mlp.n > 1u && mlp.ev[mlp.n - 1u].at >= b * 16u)
        mlp.n--;
    mlp.bars = (uint8_t)b;
    mlp.st = MLP_OFF;
    mlp.off = 0;
    mlp.dirty = 2;
    if (go && d >= b * 16u) {                        /* (a little late: round already) */
        mlp.base += b * 16u;
        lc_go(mlp_at(mlp.abs - mlp.base)->p, 0);
    }
}
static __attribute__((noinline)) void mlp_step(uint32_t n)   /* a 1/16 starts in this block */
{
    uint32_t at, i;
    if (mlp.st == MLP_ARM && !mlp.abs)               /* (PLAY, armed) */
        mlp_begin(0);
    if (mlp.st == MLP_REC && mlp.abs >= mlp.base + MLP_BARS * 16u)
        mlp_close(1);
    if (!mlp_on())
        return;
    if (mlp.re) {
        if (mlp.abs & 15u)
            return;
        mlp.re = 0;
        mlp.base = mlp.abs;
    }
    if (mlp.abs < mlp.base)
        return;
    if (mlp.abs - mlp.base >= mlp.bars * 16u)
        mlp.base = mlp.abs;
    at = mlp.abs - mlp.base;
    for (i = 0; i < mlp.n; i++)
        if (mlp.ev[i].at == at)
            lc_go(mlp.ev[i].p, n);
}
static void mlp_tick(uint32_t n)
{
    if (clk_pos == CLK_START) {
        mlp.abs = 0;
        if (mlp.st != MLP_REC)
            mlp.base = 0;
        mlp_step(n);
    } else if (clk_pos + n >= div_samples(2)) {
        mlp.abs++;
        mlp_step(n);
    }
}
/* REC in LIVE: arm, or arm no more; recording: close; one there: stop it (the notes as written), start it */
static void mlp_tap(void)
{
    if (mlp.st == MLP_REC)
        mlp_close(1);
    else if (mlp.st == MLP_ARM || !mlp.bars)
        mlp.st = mlp.st == MLP_ARM ? MLP_OFF : MLP_ARM;
    else {
        mlp.off = (uint8_t)!mlp.off;
        mlp.re = song.playing;
        mlp.dirty = 1;
        if (mlp.off)
            lc_go(0, 0);
    }
}
static void mlp_clear(void)
{
    mlp.st = MLP_OFF;
    mlp.n = mlp.bars = mlp.off = mlp.re = 0;
    mlp.dirty = 1;
}
static void mlp_reset(void)                          /* another project (or tracks moved): read back from the heap */
{
    mlp_clear();
    mlp.dirty = 0;
    mlp.load = 1;
}
