/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) The sounds at one loudness: a sound loaded (a preset, a user preset, INIT, DICE: ui.c load_end, ui_layer.c
 * dc_knob) is played to itself before it is heard, two notes of one voice, and P_TRIM set so that it is as loud as the
 * others. P_TRIM is the sound's own (0 as every sound before it; kept by projects and user presets, back with DICE's
 * undo), a gain after its DIST and INSERT (fx.c trk_lvl): LEVEL, PAN and the sends are never touched. A sound edited
 * afterwards keeps its trim: a knob does what it did.
 * The main loop renders the notes itself, off the mix, while the audio ISR leaves the track alone (voice.c lvl_own: its
 * notes wait as at an engine switch, engine_block; the other tracks play on). ~10..60 ms.
 * Loudness: a low cut and a +4 dB shelf over 1.5 kHz (about BS.1770's K weighting), the mean square over ~90 ms at its
 * highest; a note is left once that stops rising (a slow ATK is shortened for it: it would only be waited for) */
#ifdef __MACH__
static uint8_t snd_norm;                                /* (host tests: off, their reference renders as they are) */
#else
#define snd_norm 1
#endif
static uint8_t lvl_skip;                                /* load_end: this load brings its own trim */
#define LV_TARGET 242                                   /* the loudness aimed at (lv_note's units, 15 / 64 dB) */
#define LV_WEAK 43                                      /* +10 dB wanted: too weak a sound (DICE rolls again) */
#define LV_MAXB 900u                                    /* blocks a note at most (0.65 s of sound) */

static int32_t lv_note(track_t *t, uint32_t note, int32_t *peak)   /* one note's loudness, 15 / 64 dB a unit, 0 nothing */
{
    int32_t b[CTL], dc = 0, lp = 0, st[3] = {0, 0, 0}, e = 0, top = 0;
    uint32_t i, j, at = 0;
    voice_t *v = &t->v[0];
    for (i = 0; i < NVOICE; i++) {
        t->v[i].active = t->v[i].gate = t->v[i].stage = 0;
        t->v[i].env = t->v[i].env_out = 0;
    }
    t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
    t->m_vel = 100;
    v->fine = 0;
    v->pitch_cur = 0;                                   /* (no glide from the note before) */
    voice_start(t, v, note, 100, 0);
    for (i = 0; i < LV_MAXB && (i < 192u || i - at < 128u) && v->active; i++) {
        int32_t s = 0;
        (void)track_render(t, b, CTL);
        dist_run(t, st, b, CTL, trkx[trk_index(t)].din);
        if (t->p[P_ITYPE])
            track_insert(t, b, CTL);
        for (j = 0; j < CTL; j++) {
            int32_t x = clamp(b[j], -300000, 300000), a = x < 0 ? -x : x;
            if (a > *peak)
                *peak = a;
            dc += (x - dc) >> 7;
            x -= dc;
            lp += ((x - lp) * 49) >> 8;
            x = clamp(x + (((x - lp) * 150) >> 8), -500000, 500000) >> 4;
            s += (x * x) >> 5;                          /* (CTL 32: the block's mean square) */
        }
        e += (s - e) / 128;
        if (e > top + (top >> 4)) {
            top = e;
            at = i;
        }
    }
    if (top < 2)
        return 0;
    i = 31u - (uint32_t)__builtin_clz((uint32_t)top);
    j = (i >= 8u ? (uint32_t)top >> (i - 8u) : (uint32_t)top << (8u - i)) & 255u;
    return (int32_t)(((i << 8 | j) * 411u) >> 13);      /* 10 log10, in 15 / 64 dB */
}

/* t taken from the audio ISR to be played here, its sound in place (silent: snd_cut) / given back. 0: not now */
static struct { uint32_t ph, rnd; int32_t val, fade; int16_t atk; uint8_t vel; } lv_was;
static int lv_open(track_t *t)
{
    uint32_t k = trk_index(t), i, any = 0;
    if (!snd_norm || k >= NTRK)
        return 0;
    if (t->eng_req == ENGI_FM6)
        fm6_poll();                                     /* (its voice there) */
    fm1_irq_off();
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].active;
    if (lvl_own || (any && snd_trk != k + 1u) || (t->xf_on && t->xf) || !eng_fits(k, t->eng_req)) {
        fm1_irq_on();
        return 0;
    }
    lvl_own = (uint8_t)(k + 1u);
    t->xf_on = 1;                                       /* (its notes wait: voice.c trk_note_on, engine_block) */
    t->xf = 0;
    t->engine = eng_idx(t->eng_req);
    (void)eng_region(k);
    eng_mem_owner[k] = 0;
    eng_mem_claim(t);
    fm1_irq_on();
    lv_was.ph = t->lfo_ph;
    lv_was.rnd = t->lfo_rnd;
    lv_was.val = t->lfo_val;
    lv_was.fade = t->lfo_fade;
    lv_was.vel = t->m_vel;
    lv_was.atk = t->p[P_ATK];
    if (t->p[P_ATK] > 20)
        t->p[P_ATK] = 20;
    return 1;
}
static void lv_close(track_t *t)
{
    uint32_t i;
    ins_rest(t);
    fm1_irq_off();
    t->p[P_ATK] = lv_was.atk;
    for (i = 0; i < NVOICE; i++) {
        t->v[i].active = t->v[i].gate = t->v[i].stage = 0;
        t->v[i].env = t->v[i].env_out = 0;
        t->v[i].pitch_cur = 0;
    }
    t->lfo_ph = lv_was.ph;
    t->lfo_rnd = lv_was.rnd;
    t->lfo_val = lv_was.val;
    t->lfo_fade = lv_was.fade;
    t->m_vel = lv_was.vel;
    eng_mem_owner[trk_index(t)] = 0;                    /* (zeros again before its next note) */
    lvl_own = 0;
    fm1_irq_on();
}

/* t's sound measured, P_TRIM set -> how far below the aim it was (over LV_WEAK: too weak to be brought there well; a
 * note of the two all but silent counts as such); 0 not measured */
static int32_t snd_level(track_t *t)
{
    int32_t a, b, need, tr, pk = 0, i;
    if (!lv_open(t))
        return 0;
    i = t->engine == ENGI_DRUM;                         /* (a kit: its kick and snare) */
    ins_rest(t);
    a = lv_note(t, i ? DRUM_LANE_NOTE[DV_KICK] : trk_vmode(t) == V_POLY ? 48u : 43u, &pk);
    ins_rest(t);
    b = lv_note(t, i ? DRUM_LANE_NOTE[DV_SNARE] : trk_vmode(t) == V_POLY ? 64u : 60u, &pk);
    need = LV_TARGET - (a + b) / 2;
    i = clamp(t->p[P_CHOR], 0, 127);
    tr = clamp(need - i * i * 51 / 16129, -64, 63);     /* (CHORUS adds to it: up to 12 dB) */
    while (tr > 0 && (int32_t)(((int64_t)pk * eq_gain_q12(tr)) >> 12) > 45000)   /* (a short, sharp sound: its peaks) */
        tr--;
    if ((a < b ? a : b) < LV_TARGET - 100)
        need += 100;
    t->p[P_TRIM] = (int16_t)tr;
    lv_close(t);
    return need;
}

/* a DRUM kit's lanes (bits of m) balanced: LANES' levels brought down where a piece is louder than its place in a kit
 * (LV_LANE: the plain kit's, a little under). Main loop, the track silent */
static const int16_t LV_LANE[DV_NLANE] = {240, 236, 218, 210, 222, 240, 216, 222};
static void snd_lanes(track_t *t, uint32_t m)
{
    uint32_t l;
    if (!lv_open(t))
        return;
    for (l = 0; l < DV_NLANE; l++)
        if ((m >> l) & 1u) {
            int32_t pk = 0, over, v = 127, g;
            t->p[P_LN0 + l] = 127;
            ins_rest(t);
            over = lv_note(t, DRUM_LANE_NOTE[l], &pk) - LV_LANE[l];
            if (over > 0) {
                g = eq_gain_q12(clamp(-over, -64, 0));
                while (v > 48 && v * v * 4 / 63 > g)    /* (square law: 127 is 4096) */
                    v--;
            }
            t->p[P_LN0 + l] = (int16_t)v;
        }
    lv_close(t);
}
