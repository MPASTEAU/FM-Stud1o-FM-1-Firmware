/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) the console's `bench` (FELUCCA_BENCH=1 builds only, never shipped): what each engine's presets and each effect
 * cost on the FM-1 itself, in 1/100 % of one core (a block of CTL samples' time = 10000). Track 4 is borrowed, silent, with
 * the interrupts off a few ms at a time, and put back as it was. Lines: V engine preset (1 voice) (4 voices); F effect */
#define BN 3u                                           /* the track */
#define BB 48u                                          /* blocks timed */
#define BENCH_BLOCK (24000000u / 1000u * CTL * 1000u / 44118u)
static uint32_t bench_pc(uint32_t ticks) { return ticks * 100u / BB * 100u / BENCH_BLOCK; }
static uint32_t bench_voices(uint32_t e, uint32_t pi, uint32_t nv)
{
    static const uint8_t N[4] = {48, 55, 60, 67};
    track_t *t = &trk[BN];
    track_t *keep = (track_t *)(void *)&proj_scratch;
    uint8_t pk[FP_SIZE + 1u], ps = fm6_slot[BN];
    const preset_t *p = &ENGINES[e]->presets[pi];
    uint32_t i, t0, k;
    int32_t b[CTL];
    k = fm1__lock();
    memcpy(keep, t, sizeof *t);
    memcpy(pk, fm6_patch[BN], sizeof pk);
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = p->e[i];
    t->p[P_ATK] = 0;
    t->p[P_DEC] = p->env[1];
    t->p[P_SUS] = 127;
    t->p[P_REL] = p->env[3];
    t->p[P_ED_FLT] = p->fenv;
    memset(t->v, 0, sizeof t->v);
    t->engine = t->eng_req = (uint8_t)e;
    t->xf_on = 0;
    if (e == ENGI_FM6)
        (void)fm6_load_slot(BN, (uint32_t)p->e[7]);
    eng_mem_claim(t);
    for (i = 0; i < nv; i++)
        trk_note_on(t, e == ENGI_DRUM ? DRUM_LANE_NOTE[i] : N[i], 100);
    for (i = 0; i < 8u; i++)
        (void)track_render(t, b, CTL);
    t0 = fm1_ticks();
    for (i = 0; i < BB; i++)
        (void)track_render(t, b, CTL);
    t0 = fm1_ticks() - t0;
    memcpy(t, keep, sizeof *t);
    memset(t->v, 0, sizeof t->v);
    memcpy(fm6_patch[BN], pk, sizeof pk);
    fm6_pgen[BN]++;
    fm6_slot[BN] = ps;
    eng_mem_claim(t);
    fm1__unlock(k);
    return bench_pc(t0);
}
static uint32_t bench_fx(uint32_t f)
{
    track_t *t = &trk[BN];
    track_t *keep = (track_t *)(void *)&proj_scratch;
    trkx_t kx = trkx[BN];
    uint32_t i, j, t0, sum = 0, k = fm1__lock(), rt = fx.rtype;
    int32_t b[CTL], w[CTL], x = 12345;
    memcpy(keep, t, sizeof *t);
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    t->p[P_DIST] = f == 1u ? 64 : 0;
    t->p[P_ITYPE] = (int16_t)(f >= 2u && f < 10u ? f - 1u : 0u);
    if (f == 10u) {
        eq_four(t->p, &trkx[BN].eq, 0);
        trkx[BN].eq.f |= EQF_IN;
        t->p[P_EQ1G] = 30; t->p[P_EQ2G] = -30; t->p[P_EQ3G] = 20; t->p[P_EQ3F] = 25;
    }
    if (f >= 11u && f < 14u)
        fx.rtype = (uint8_t)(f - 11u);
    for (i = 0; i < BB + 8u; i++) {
        for (j = 0; j < CTL; j++) {
            x = x * 1103515245 + 12345;
            b[j] = x >> 19;
            w[j] = 0;
        }
        t0 = fm1_ticks();
        if (f <= 10u)
            fx_chain(t, b, CTL, &mx[0]);
        else if (f < 14u)
            fx_rev_run(b, w, CTL, (int32_t)f - 11);
        else if (f == 14u)
            fx_cd(b, b, w, CTL);
        else
            for (j = 0; j < CTL; j++)
                master_out(&b[j], &w[j]);
        if (i >= 8u)
            sum += fm1_ticks() - t0;
    }
    memcpy(t, keep, sizeof *t);
    trkx[BN] = kx;
    fx.rtype = (uint8_t)rt;
    fx_cut = 1;
    fm1__unlock(k);
    return bench_pc(sum);
}
static void con_bench(void)
{
    static const char *const FN[] = {"none", "DIST", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASR", "FLANG", "CHOR", "EQ4",
                                     "ROOM", "SPRING", "HALL", "CHO+DLY", "MASTER_OUT"};
    uint32_t e, p, i;
    for (e = 0; e < NENGINES; e++)
        for (p = 0; p < ENGINES[e]->npresets && ENGINES[e]->presets; p++) {
            if (e == ENGI_DIGITAL || !ENGINES[e]->presets[p].name)
                continue;
            con_puts("V ");
            con_puts(ENGINES[e]->name);
            con_puts(" ");
            con_dec((int32_t)p);
            con_puts(" ");
            con_dec((int32_t)bench_voices(e, p, 1));
            con_puts(" ");
            con_dec((int32_t)bench_voices(e, p, 4));
            con_puts("\r\n");
        }
    for (i = 0; i < NELEM(FN); i++) {
        con_puts("F ");
        con_puts(FN[i]);
        con_puts(" ");
        con_dec((int32_t)bench_fx(i));
        con_puts("\r\n");
    }
    con_puts("done\r\n");
}
