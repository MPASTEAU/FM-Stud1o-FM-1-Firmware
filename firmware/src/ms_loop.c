/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) the MASTER's LOOP: what its keys do (the shift of the linked tracks, their holds cut or back), recorded once and
 * played round, in bars, whatever the patterns' lengths; or a progression (prog.c), its chords typed. REC on the MASTER's
 * page arms it; the first key starts it on its bar (stopped: PLAY does, with the shift there is), REC again closes it on
 * the nearest bar. Keys land on the 1/8 nearest. A key pressed while it plays holds until the loop's next change.
 * Two of them, A and B, in a FORM. Included by seq.c; the audio ISR runs it before the tracks' steps, on the metronome's
 * 1/16 (clk_pos), so a step and a change together strike once. Kept in the project as the pattern heap's record 0 of
 * track 1 (pstore.c; mlp_store, main loop) */
#define MLP_MAX 60u                                  /* changes */
#define MLP_BARS 64u
enum { MLP_OFF, MLP_ARM, MLP_REC };
#define MLP_HOME 15u
typedef struct { uint16_t at; int8_t sh; uint8_t h; } mlp_ev_t;   /* at: in 1/16, its chord's type (CT_*) << 12; h: the home
                                                      * note's class (MLP_HOME: what it is then), 128 cut */
typedef struct { mlp_ev_t ev[MLP_MAX]; uint8_t n, bars; } mlp_part_t;
#define MLP_NFORM 5u
static const char MLP_FORM[MLP_NFORM][5] = {"A", "B", "AB", "AABA", "AAAB"};
static const uint8_t MLP_FLEN[MLP_NFORM] = {1, 1, 2, 4, 4};
static struct {
    mlp_part_t p[2];
    uint32_t abs, base;                              /* 1/16 since PLAY; the start of the part playing */
    uint8_t st, dirty, load, skip;                   /* dirty: to store (2: say so); load: to read back; skip: the tracks
                                                      * whose next step starts in this block (ms_apply) */
    uint8_t form, fi, re, rp, off;                            /* the FORM, where in it; off: it does not play; re: a new part, from the next bar */
} mlp XRAM_BSS;
static uint32_t mlp_cur(void)                        /* the part playing (an empty one: the other) */
{
    uint32_t k = MLP_FORM[mlp.form % MLP_NFORM][mlp.fi & 3u] == 'B';
    if (mlp.st == MLP_REC)                           /* (recording: the one it began in, its bars not known yet) */
        return mlp.rp;
    return mlp.p[k].bars || !mlp.p[k ^ 1u].bars ? k : k ^ 1u;
}
static uint32_t mlp_pos(const mlp_ev_t *e) { return e->at & 0xFFFu; }
static int mlp_on(void) { return mlp.st == MLP_OFF && !mlp.off && mlp.p[mlp_cur()].bars; }

static void mlp_put(uint32_t at)
{
    mlp_part_t *p = &mlp.p[mlp_cur()];
    uint32_t i, cut = 0;
    if (p->n && mlp_pos(&p->ev[p->n - 1u]) == at)
        p->n--;
    if (p->n >= MLP_MAX)
        return;
    for (i = 0; i < NTRK; i++)
        cut |= (uint32_t)(ms_linked(i) && sus_is_cut(i));
    p->ev[p->n].at = (uint16_t)(at | (uint32_t)ms_x.q << 12);
    p->ev[p->n].sh = (int8_t)ms_now();
    p->ev[p->n++].h = (uint8_t)(ms_x.h | cut << 7);
}
static void mlp_begin(uint32_t base)
{
    mlp_part_t *p = &mlp.p[mlp.rp = (uint8_t)mlp_cur()];
    mlp.st = MLP_REC;
    p->n = p->bars = 0;
    mlp.re = 0;
    mlp.base = base;
    mlp_put(0);
}
/* the MASTER did something (ms_key, ms_serve) */
static __attribute__((noinline)) void mlp_note(void)
{
    uint32_t half = clk_pos != CLK_START && clk_pos >= div_samples(2) / 2u;
    if (!song.playing || mlp.st == MLP_OFF)
        return;
    if (mlp.st == MLP_ARM)
        mlp_begin((mlp.abs + 8u) / 16u * 16u);
    else
        mlp_put(mlp.abs < mlp.base ? 0u : (2u * (mlp.abs - mlp.base) + half + 2u) / 4u * 2u);
}
static __attribute__((noinline)) void mlp_go(const mlp_ev_t *e, uint32_t n)
{
    uint32_t k, q = e->at >> 12, h = e->h & 15u, was = ms_x.q;
    if (q >= CT_N)
        q = CT_KEY;
    h = h < 12u ? h : ms_home() % 12u;
    was = was != q || (q && h != ms_x.h);
    ms_x.h = (uint8_t)h;
    ms_x.q = (uint8_t)q;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u, cl;
        if (!ms_linked(k))
            continue;
        cl = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
        if (t->seq_pos >= 0x7FFFFFFFu || (t->seq_pos + n >= cl && st_kind(seq_at(t, (t->seq_idx + 1u) % len)) != ST_TIE))
            mlp.skip |= (uint8_t)(1u << k);
        ms_apply(k, e->sh - ms_sh[k], (uint32_t)(e->h >> 7) | (was && ms_mode(k) == MSM_CHORD ? 4u : 0u), 1);
        mlp.skip = 0;
    }
}
static const mlp_ev_t *mlp_at(const mlp_part_t *p, uint32_t pos)   /* the change in force there */
{
    uint32_t i, j = p->n - 1u;
    for (i = 0; i < p->n; i++)
        if (mlp_pos(&p->ev[i]) <= pos)
            j = i;
    return &p->ev[j];
}
/* REC pressed (or STOP while it records: go 0): closed on the nearest bar */
static void mlp_close(uint32_t go)
{
    mlp_part_t *p = &mlp.p[mlp_cur()];
    uint32_t d = mlp.abs < mlp.base ? 0u : mlp.abs - mlp.base, b = (d + 8u) / 16u;
    b = b < 1u ? 1u : b > MLP_BARS ? MLP_BARS : b;
    while (p->n > 1u && mlp_pos(&p->ev[p->n - 1u]) >= b * 16u)
        p->n--;
    p->bars = (uint8_t)b;
    mlp.st = MLP_OFF;
    mlp.off = 0;
    mlp.dirty = 2;
    if (go && d >= b * 16u) {                        /* (a little late: round already) */
        mlp.base += b * 16u;
        mlp.fi = (uint8_t)((mlp.fi + 1u) % MLP_FLEN[mlp.form % MLP_NFORM]);
        p = &mlp.p[mlp_cur()];
        mlp_go(mlp_at(p, mlp.abs - mlp.base), 0);
    }
}
static __attribute__((noinline)) void mlp_step(uint32_t n)   /* a 1/16 starts in this block */
{
    const mlp_part_t *p;
    uint32_t at, i;
    if (mlp.st == MLP_ARM && !mlp.abs)               /* (PLAY, armed) */
        mlp_begin(0);
    if (mlp.st == MLP_REC && mlp.abs >= mlp.base + MLP_BARS * 16u)
        mlp_close(1);
    if (!mlp_on())
        return;
    if (mlp.re) {                                    /* (another progression: on the bar) */
        if (mlp.abs & 15u)
            return;
        mlp.re = 0;
        mlp.base = mlp.abs;
    }
    if (mlp.abs < mlp.base)
        return;
    p = &mlp.p[mlp_cur()];
    if (mlp.abs - mlp.base >= p->bars * 16u) {       /* its end: the FORM's next */
        mlp.base = mlp.abs;
        mlp.fi = (uint8_t)((mlp.fi + 1u) % MLP_FLEN[mlp.form % MLP_NFORM]);
        p = &mlp.p[mlp_cur()];
    }
    at = mlp.abs - mlp.base;
    for (i = 0; i < p->n; i++)
        if (mlp_pos(&p->ev[i]) == at)
            mlp_go(&p->ev[i], n);
}
static void mlp_tick(uint32_t n)
{
    if (clk_pos == CLK_START) {
        mlp.abs = 0;
        if (mlp.st != MLP_REC)
            mlp.base = mlp.fi = 0;
        mlp_step(n);
    } else if (clk_pos + n >= div_samples(2)) {
        mlp.abs++;
        mlp_step(n);
    }
}
/* REC on the MASTER's page: arm, or arm no more; recording: close */
static void mlp_tap(void)
{
    if (mlp.st == MLP_REC)
        mlp_close(1);
    else
        mlp.st = mlp.st == MLP_ARM ? MLP_OFF : MLP_ARM;
}
static void mlp_clear(void)
{
    mlp.st = MLP_OFF;
    mlp.p[0].n = mlp.p[0].bars = mlp.p[1].n = mlp.p[1].bars = 0;
    mlp.form = mlp.fi = mlp.re = mlp.off = 0;
    mlp.dirty = 1;
}
static void mlp_reset(void)                          /* another project (or tracks moved): read back from the heap */
{
    mlp_clear();
    mlp.dirty = 0;
    mlp.load = 1;
}
