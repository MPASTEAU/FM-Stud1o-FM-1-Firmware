/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST and INSERT (1.5), then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix. */
#ifndef FX_SKIP
#define FX_SKIP 1                /* the buses, the EQs and master_out skipped at rest (each exactly what running gives);
                                  * 0: always run (tests/skip_test.c: the same output, sample for sample) */
#endif
#define DLY_LEN 65536u           /* 1.49 s: 1/4 fits from 41 BPM, 1/4D from 61, 1/2 from 81 */
#define CHO_LEN 2048u
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
static int16_t rev_comb[1116 + 1188 + 1277 + 1356] __attribute__((section(".pool")));
static union {                          /* ROOM's allpasses; SPRING's allpass chain (int32: no clamps) */
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    uint32_t cho_q, dly_q;               /* samples (at least) since a write into the chorus' line other than 0, into
                                          * the delay's other than dly_c */
    int32_t dly_c;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 2 HALL) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
} fx;

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* HALL (G_RTYPE 2, 1.2): a smooth, dense, stereo reverb, again in ROOM's buffers (its few states and one block
 * of work in the pool, no .bss). ROOM's 4 combs each ring on their own (the metallic tone); here every echo
 * goes round 8 lines that all feed each other, and they run at half the rate (22.05 kHz: the same memory holds
 * twice the time, so twice the resonances, at half the work; the tail stops near 10 kHz, as a hall's air
 * does). The send (every other sample of it, low-passed 1 2 1; ROOM's level) -> a low cut (~110 Hz: no boom
 * in a long tail) -> 2 allpass diffusers (rev_ap: a drum's click smeared into a burst) -> into the 8 lines
 * (rev_comb, mutually prime lengths, 21 .. 34 ms). Lines 1, 2, 4, 7 are read through slow sines (+-HL_MOD
 * samples, between samples; 0.37 or 0.74 Hz, each in its own phase): the resonances drift instead of ringing.
 * Lines 0, 3, 5, 6, read at their ends, go through a one-pole low-pass (DAMP: the mixing takes every echo
 * through them); every
 * line through its gain (from its length: all decay alike; RT60 below the damping 0.5 s at SIZE 0, 4 s at
 * 90, 9 s at 127; ~2.4 s heard at 90 with DAMP 60); then the 8 x 8 mixing: a conference matrix (Paley,
 * order 8: every line feeds the 7 others, +-1 each, none itself: no flutter at a line's own length), with
 * the send added. Stereo: left lines 0 3 4 -7, right 1 2 5 6 (sums spread over the matrix's rows); the wet
 * bus (mono) gets left + right, rev_side left - right, which mix_block adds to the left and takes from the
 * right (rev_side_mix). Back to 44.1 kHz between samples. Rounding: a loud line's gain rounds to the nearest
 * (the tail decays as it should), a quiet one's towards zero (it ends in exact silence: no limit cycle), and
 * the low-passes keep their steps' remainders (no offset). (Dah) The lines' 16 bits hold the reverb 2^e times larger
 * (hl.e 0 .. HL_EMAX): their roundings, gathered for the tail's seconds, were a hiss of about -75 dBFS under any note,
 * however quiet. A quiet one runs at 2^3 (-18 dB of it); a loud mix halves it all before it would clip, down to 2^0
 * (as it always was); quiet again for a while under a note, doubled again
 * (rev_scale: every line, a fraction of a block's time); a tail alone keeps its scale: it dies away as it always did. */
#define HL_NL 8u                         /* lines */
#define HL_NAP 2u                        /* diffusers */
#define HL_NC (CTL / 2u)                 /* a block at half the rate */
#define HL_MOD 8                         /* the taps' swing, samples (read 2 .. 18 samples short of the end) */
#define HL_LPM 0x69u                     /* the lines with a low-pass */
#define HL_KD(d) (32767 - (d) * 180)     /* its coefficient (Q15) for DAMP d: none at 0 .. ~1 kHz at 127 */
#define HL_LOUD 32                       /* a line this loud (two samples' sum) rounds its gain to the nearest */
#define HL_EMAX 3u
#define HL_HOT 16384                     /* a line's sample at this: the scale halved; all under HL_HOT / 4: doubled .. */
#define HL_UP 200u                       /* .. after as many blocks (~0.15 s) */
#define HL_OUT 4                         /* the outputs' gain: the level of ROOM's tail */
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};   /* (+1 each: the mirror) */
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};               /* Q14: 0.7, 0.625 */
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
static struct {                          /* HALL's state (in the pool: no .bss) */
    uint16_t i[HL_NL], d[HL_NAP];        /* the lines' write indices, the diffusers' */
    int32_t lp[HL_NL], le[HL_NL];        /* the low-passes and their steps' remainders */
    int32_t x, m, s, hp, he;             /* the send's last sample, its low cut and that step's remainder; the
                                          * last mid and side out (half rate) */
    int16_t g[HL_NL], sz;                /* the lines' gains / sqrt(7) (Q14), for SIZE sz - 1 (0: none yet) */
    uint32_t ph;                         /* the taps' drift */
    uint8_t side;                        /* sd holds this block's stereo difference (HALL running) */
    uint8_t q;                           /* blocks in a row that wrote nothing but 0 into the lines and diffusers */
    uint8_t e, up;                       /* (Dah) the lines' scale 2^e; blocks in a row quiet enough for the next one */
    int32_t nz;                          /* (this block's writes ORed: 0 none) */
    int32_t sd[CTL];                     /* the block's left minus right (mix_block: rev_side_mix) */
    int32_t bx[HL_NC], l[HL_NC], r[HL_NC];   /* the block at half the rate: the diffused send, left, right */
    int16_t y[HL_NL][HL_NC];             /* the lines' ends, then what goes back into them */
} hl __attribute__((section(".pool")));
#define rev_side (hl.sd)

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*). */
static int32_t eq_gain_q12(int32_t g);                  /* fx_eq.c */
/* (Dah) what SIDECHAIN's, COMP's and DIST's pages show live (ui_graph_more.c fxv_take), taken until the page reads it:
 * the watched track's level before and after the effect (its loudest), the effect's dip or reduction (Q15), a hit;
 * dv_watch the tracks watched (a bit each), dv_unit the effect (DV_DUCK DV_COMP DV_DIST) */
enum { DV_DUCK, DV_COMP, DV_DIST, DV_SLCR, DV_INS, DV_CHO, DV_DLY, DV_REV };
static volatile int32_t dv_pre, dv_post, dv_att;
static volatile uint8_t dv_hit, dv_watch, dv_unit;
#define DV_ON(t, u) (dv_unit == (u) && ((dv_watch >> ((uint32_t)((t) - trk) % NTRK)) & 1u))
/* .. kept DVR_K blocks at a time (5.8 ms) in a ring the pages draw (the newest at dvr_w - 1): before, after, the dip
 * (bit 15 of dvr_att: a hit) */
#define DVR_N 224u
#define DVR_K 8u
static uint16_t dvr_pre[DVR_N], dvr_post[DVR_N], dvr_att[DVR_N];
static volatile uint32_t dvr_w;
static uint8_t dvr_k;
static __attribute__((noinline)) void dv_push(void)
{
    uint32_t w;
    if (++dvr_k < DVR_K)
        return;
    dvr_k = 0;
    w = dvr_w % DVR_N;
    dvr_pre[w] = (uint16_t)(dv_pre > 65535 ? 65535 : dv_pre);
    dvr_post[w] = (uint16_t)(dv_post > 65535 ? 65535 : dv_post);
    dvr_att[w] = (uint16_t)((dv_att > 32767 ? 32767 : dv_att) | (dv_hit ? 32768 : 0));
    dv_pre = dv_post = dv_att = 0;
    dv_hit = 0;
    dvr_w++;
}
static __attribute__((noinline)) void dv_level(const int32_t *b, uint32_t n, int post)   /* (the block's loudest, into dv_pre / dv_post) */
{
    uint32_t i;
    int32_t m = 0;
    for (i = 0; i < n; i++) {
        int32_t a = b[i] < 0 ? -b[i] : b[i];
        m = a > m ? a : m;
    }
    if (post) { if (m > dv_post) dv_post = m; }
    else if (m > dv_pre) dv_pre = m;
}
static void dist_run(const track_t *t, int32_t *st, int32_t *b, uint32_t n, int32_t din)   /* st: the low cut's, the
                                                         * two poles'; din: the IN gain (-64..63) */
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0;
    if (din) {
        int32_t gi = eq_gain_q12(din);
        for (i = 0; i < (int32_t)n; i++)
            b[i] = (int32_t)(((int64_t)b[i] * gi) >> 12);
    }
    if (!d)
        return;                                         /* states kept: switching on does not click */
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = clamp(32000 - d * 95 + t->p[P_DCOL] * 240, 1500, 32700);   /* tone: transparent at low drive .. ~3 kHz, Q15;
                                                         * (Dah) COLOR darker / brighter around it */
    mk = 30000 - d * 120;                                /* make-up */
    if (t->p[P_DOUT])
        mk = (mk * eq_gain_q12(t->p[P_DOUT])) >> 12;     /* (Dah) OUT: +-15 dB */
    b0 = softclip(bias);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        st[0] += (x - st[0] + 64) >> 7;                    /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - st[0], -230000, 230000);              /* (x >> 2) * g fits 32 bits; the clip is flat out there */
        y = softclip((((x >> 2) * g) >> 10) + bias) - b0;   /* >> 2 first: no overflow for loud poly */
        st[1] += mulq15(y - st[1], k);                      /* two poles: tames the fizz */
        st[2] += mulq15(st[1] - st[2], k);
        b[i] = mulq15(st[2], mk);
    }
}
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t st[3] = {t->dist_hp, t->dist_lp1, t->dist_lp2};
    if (!t->p[P_DIST])
        return;
    if (dv_unit == DV_DIST && ((dv_watch >> ((uint32_t)(t - trk) % NTRK)) & 1u))
        dv_level(b, n, 0);
    dist_run(t, st, b, n, trkx[(uint32_t)(t - trk) % NTRK].din);
    if (dv_unit == DV_DIST && ((dv_watch >> ((uint32_t)(t - trk) % NTRK)) & 1u))
        dv_level(b, n, 1);
    t->dist_hp = st[0]; t->dist_lp1 = st[1]; t->dist_lp2 = st[2];
}

/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
/* x * g >> 12 with no 32-bit overflow for a loud mix: x's two low bits taken apart, not dropped (dropped, each track and
 * the master rounded to 4 steps of 16 bits: a hiss of its own under every note, 3..9 dB over this one) */
static inline int32_t gain12(int32_t x, int32_t g) { return (((x >> 2) * g) >> 10) + (((x & 3) * g) >> 12); }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - (d << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
/* (Dah) a one-pole step d * k >> sh that never stops short of its target (a floored step left a DC offset at rest) */
static inline int32_t sb_mv(int32_t d, int32_t k, int32_t sh)
{
    int32_t s = (d * k) >> sh;
    return s ? s : d > 0 ? 1 : d < 0 ? -1 : 0;
}
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += sb_mv(m - sb_lp1, 692, 15);
    sb_lp2 += sb_mv(sb_lp1 - sb_lp2, 692, 15);
    sb_lp3 += sb_mv(sb_lp2 - sb_lp3, 692, 15);
    sb_lp4 += sb_mv(sb_lp3 - sb_lp4, 692, 15);
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += sb_mv(t - sb_h1, 1, 5);
    u = t - sb_h1;
    sb_h2 += sb_mv(u - sb_h2, 1, 5);
    u -= sb_h2;
    sb_hl += sb_mv(u - sb_hl, 1, 3);
    return sb_hl + (sb_hl >> 1);      /* x1.5 (#180: x3 peaked at 1.5 .. 3.5 x a full-scale kick, the limiter */
}                                     /* pulled the mix down up to 16 dB on each hit and the buzz took over) */

static inline void master_out(int32_t *l, int32_t *r)
{
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (fx_lowcut) {                  /* two one-pole high-passes, error feedback as dc_block (the */
        uint32_t sh = fx_lowcut == 2u ? 5u : 6u;    /* rounded step stopped at |x - lc| < 32: an offset) */
        int32_t b = fx_lowcut == 2u ? spk_bass((*l + *r) >> 1) : 0;
        *l = lowcut1(*l, &lc_l1, &lce[0], sh);
        *l = lowcut1(*l, &lc_l2, &lce[1], sh) + b;
        *r = lowcut1(*r, &lc_r1, &lce[2], sh);
        *r = lowcut1(*r, &lc_r2, &lce[3], sh) + b;
    }
    *l = softclip(*l);                /* (Dah) no limiter: its 0.1 ms attack cut a loud bass's every crest flat at */
    *r = softclip(*r);                /* -6 dBFS, heard as a crackle. The tanh alone, the ceiling: round, no corner */
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    uint32_t bpm = song.g[G_BPM] >= 40 ? (uint32_t)song.g[G_BPM] : 120u;   /* (BPM 0 for a moment, #282: no divide by 0) */
    return song.g[G_CLOCK] && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / bpm;
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

/* (Dah) LIVE (HOME's third page, ui.c live_on): each track's volume for the live set, 100 % less live_cut[] (0: the
 * MIXER's LEVEL as it is), squared (50 %: a quarter, -12 dB), back to 100 % at PLAY and STOP (seq.c live_reset); a
 * MUTE asked for there, done at the track's pattern start (seq.c seq_track) */
static volatile uint8_t live_cut[NTRK] __attribute__((section(".pool")));
static volatile uint8_t live_mreq[NTRK] __attribute__((section(".pool")));
/* (Dah) LIVE's fades (seq.c lf_block), each track's: lf_arm bit 0 VOLUME FADE, bit 1 FILTER FADE asked (black keys 9,
 * 10), the next phrase's start (the longest pattern's) starting them; lf_run the same, running (lf_in: up, from muted);
 * lf_vc the volume's cut, lf_fc the filter's (0 none .. 128: all), as far as they went; lf_z the filter's states (two
 * one-poles, 12 dB: the sum, the side) */
static volatile uint8_t lf_arm[NTRK] __attribute__((section(".pool")));
static volatile uint8_t lf_run[NTRK] __attribute__((section(".pool")));
static volatile uint8_t lf_in[NTRK] __attribute__((section(".pool")));
static volatile uint8_t lf_vc[NTRK] __attribute__((section(".pool")));
static volatile uint8_t lf_fc[NTRK] __attribute__((section(".pool")));
static int32_t lf_z[NTRK][4] __attribute__((section(".pool")));
/* (Dah) a mixer's FILTER knobs (MIDI IN SEL, channel 9 + track: CC103 LOW PASS, CC104 HIGH PASS, midi_control.c;
 * 0 none .. 128: all; not kept), mx_z the HIGH PASS's states as lf_z */
static volatile uint8_t mx_lp[NTRK] __attribute__((section(".pool")));
static volatile uint8_t mx_hp[NTRK] __attribute__((section(".pool")));
static int32_t mx_z[NTRK][4] __attribute__((section(".pool")));
/* (Dah) a joystick that springs back (the MPK mini Plus's: MIDI IN CC12 left / right, CC2 up / down, 0 at its middle,
 * 127 pushed either way; midi_control.c): CC12 closes the track's LOW PASS (as a mixer's, the further of them), CC2
 * opens its DELAY and REVERB sends towards 100; let go, all as it was */
static volatile uint8_t joy_lp[NTRK] __attribute__((section(".pool")));
static volatile uint8_t joy_snd[NTRK] __attribute__((section(".pool")));
static inline int32_t joy_send(const track_t *t, int32_t g)   /* a send (x 258) with the joystick's */
{
    int32_t j = joy_snd[(uint32_t)(t - trk) % NTRK];
    return j && g < 100 * 258 ? g + (100 * 258 - g) * j / 127 : g;
}
static int32_t trk_lvl(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127], v = 100 - (int32_t)live_cut[k];
    if (t->p[P_TRIM]) {                                 /* (Dah) the sound's own (snd_level.c) */
        lvl = (lvl * eq_gain_q12(clamp(t->p[P_TRIM], -64, 63))) >> 12;
        lvl = lvl > 24000 ? 24000 : lvl;                /* (gain12: 32 bits for eleven full voices) */
    }
    v -= (v * lf_vc[k]) >> 7;
    return v >= 100 ? lvl : (lvl * ((v * v * 26844) >> 16)) >> 12;   /* (v * v Q12: 100 % 4096, no division) */
}
#include "perform.c"                                 /* the FX hold layer's effects (the master) */
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* the delay's TIME (params.c N_DTIME): N_DIV's ten (div_samples), then 1.5.1's dotted 1/8D 1/16D 1/4D (10, 11, 12: 3/4,
 * 3/8, 3/2 of a quarter); at most DLY_LEN - 1 samples (1.486 s): 1/4D clamps at 60 BPM and below (1/2 below 81) */
static const uint8_t DIV_DOT[3] = {2, 3, 1};           /* 3 quarters >> this */
static uint32_t delay_samples(void)
{
    uint32_t d = (uint32_t)song.g[G_DTIME];
    uint32_t s = d - 10u < 3u ? (beat_samples() * 3u) >> DIV_DOT[d - 10u] : div_samples(d);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

/* ROOM (G_RTYPE 0): 4 damped combs + 2 allpasses (Freeverb-like, mono), added to out */
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + song.g[G_RSIZE] * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    for (i = 0; i < n; i++) {
        int32_t a = 0;
        int16_t *c = rev_comb;
        int32_t in = mulq15(rev_in[i], 2580);           /* 1/8 at -4 dB: level as before the allpass fix */
        for (k = 0; k < 4u; k++) {
            int32_t o = c[fx.comb_i[k]];
            fx.comb_lp[k] = o + mulq15(fx.comb_lp[k] - o, 32767 - damp);
            c[fx.comb_i[k]] = (int16_t)clamp(in + mulq15(fx.comb_lp[k], size), -32768, 32767);
            if (++fx.comb_i[k] >= REV_COMB[k])
                fx.comb_i[k] = 0;
            a += o;
            c += REV_COMB[k];
        }
        c = rev_ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[fx.ap_i[k]];
            int32_t v = a + (o >> 1);
            c[fx.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
            a = o - a;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++fx.ap_i[k] >= REV_AP[k])
                fx.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a;
    }
}

/* m / 2^sh rounded towards zero (a product that feeds back must not floor: a loop of floors
 * holds an offset and a little noise for ever) */
static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
/* HALL's and SPRING's scale (hl.e) to 2^e: all the reverb holds moved by as much (down: towards zero, as a tail's
 * roundings). One runs at a time: the other's states are 0 */
static __attribute__((noinline)) void rev_scale(uint32_t e)
{
    int32_t up = (int32_t)e - hl.e, *q[] = {&hl.hp, &fx.sp_lp, &fx.sp_hp};
    uint32_t i, sh = (uint32_t)(up < 0 ? -up : up);
#define RS(v) (up > 0 ? (v) * (1 << sh) : sh_tz(v, sh))
    for (i = 0; i < sizeof rev_comb / 2u; i++)
        rev_comb[i] = (int16_t)RS(rev_comb[i]);
    if (fx.rtype == 1u)
        for (i = 0; i < sizeof rev_u.sp / 4u; i++)
            rev_u.sp[i] = RS(rev_u.sp[i]);
    else
        for (i = 0; i < sizeof rev_u.ap / 2u; i++)
            rev_ap[i] = (int16_t)RS(rev_ap[i]);
    for (i = 0; i < HL_NL; i++)
        hl.lp[i] = RS(hl.lp[i]);
    for (i = 0; i < 3u; i++)
        *q[i] = RS(*q[i]);
#undef RS
    hl.e = (uint8_t)e;
    hl.up = 0;
}
/* after a block: pk its lines' peak (its bits), fed: a send came in: the next block's scale */
static void rev_scale_next(int32_t pk, int fed)
{
    hl.up = (uint8_t)(fed && pk < HL_HOT / 4 && hl.e < HL_EMAX ? hl.up + 1u : 0u);
    if (pk >= HL_HOT && hl.e)
        rev_scale(hl.e - 1u);
    else if (hl.up >= HL_UP)
        rev_scale(hl.e + 1u);
}

/* SPRING (see the top), added to out; its line at HALL's scale (hl.e: rev_scale) */
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)song.g[G_RSIZE];
    int32_t g = 19661 + (int32_t)s * 85;                /* the loop's gain: 0.6 .. 0.93 */
    int32_t kl = 26000 - song.g[G_RDAMP] * 160;         /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp, pk = 0, e, rn, fed;
    for (i = 0; i < n; i++)
        pk |= rev_in[i] ^ (rev_in[i] >> 31);
    fed = pk != 0;
    for (k = hl.e; k && pk >= 65536 >> k; k--)         /* (a loud send: the scale it fits in) */
        ;
    if (k < hl.e)
        rev_scale(k);
    e = hl.e;
    rn = (1 << e) >> 1;
    pk = 0;
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -256, 256);   /* SIZE glides (a sample a block at most) */
    L = fx.sp_size >> 8;
    fx.sp_ph += 2u * LFO_INC[24];                       /* the wobble: a slow sine, 1.5 samples deep */
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * 3) >> 8);   /* the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i] * (1 << e), 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);
        o = fx.sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;           /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {                   /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = (x - ap[j + k]) * SP_A;         /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        x = clamp(x, -32768, 32767);
        pk |= x ^ (x >> 31);
        ln[wp & SP_MASK] = (int16_t)x;
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += ((t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2 + rn) >> e;
    }
    rev_scale_next(pk, fed);
}

/* HALL's helpers */
/* 2^-x, x Q16 (0 .. 16): Q15 (32768 at x = 0). 2^-x = 2^u / 2^(i + 1), u = 1 - frac(x); 2^u by a cubic (1e-4) */
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
/* the lines' gains for SIZE s: RT60 = 0.5 s * 2^(s / 30); a line of D samples (22.05 kHz) loses 60 dB in
 * RT60 * 22050 / D passes: g = 2^(-D * 3 log2(10) / (22050 * RT60)) = 2^(-D * 59.2 / 65536 * 2^(-s / 30)),
 * at most 0.99, over sqrt(7) (the matrix's rows have 7 entries of +-1: / sqrt(7) makes it orthogonal) */
static __attribute__((noinline)) void hall_gains(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        hl.g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    hl.sz = (int16_t)(s + 1);
}

/* an allpass diffuser over x[0 .. n) from q (its next samples, no wrap): its state rounded towards zero */
static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        hl.nz |= v;
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
/* a line's end over y[0 .. n) from b (no wrap; b[n] is still the line's: its mirror at the end): between b[i]
 * and b[i + 1], f / 256 of the way (rounded to the nearest: it stays between the two), times its gain g (Q14).
 * The gain's product: rounded to the nearest while the line is loud (lo 0: the tail decays as it should; a
 * truncation would make it die early, the sooner the quieter), towards zero once it is quiet (lo 1: the last
 * steps of the tail, which then ends in exact silence) */
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g, int lo)
{
    uint32_t i;
    if (lo)
        for (i = 0; i < n; i++)
            y[i] = (int16_t)sh_tz((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g, 14);
    else
        for (i = 0; i < n; i++)
            y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
/* a line's end over y[0 .. n) from b (no wrap), through the low-pass (kd, Q15; the state *lp and its step's
 * remainder *le), times its gain g (rounded as hall_end's) */
static inline void hall_end_lp(const int16_t *b, int16_t *y, uint32_t n, int32_t g, int lo, int32_t *lp, int32_t *le,
                               int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le, e;
    if (lo)
        for (i = 0; i < n; i++) {
            e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
            y[i] = (int16_t)sh_tz(l * g, 14);
        }
    else
        for (i = 0; i < n; i++) {
            e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
            y[i] = (int16_t)((l * g + 8192) >> 14);
        }
    *lp = l;
    *le = r;
}
/* the block's HL_NC samples of a circular buffer of len from index d in at most two runs, no wrap inside them:
 * body with s (the run's start in the block) and k (its length); d moves on */
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

/* HALL (see the top): a block of the send (n = CTL samples: audio.c) -> the mid added to out, the side into
 * rev_side. At half the rate (HL_NC samples) in passes over the block, each with few states (every line is
 * longer than a block: what the lines give in this block was written before it): the send, every other
 * sample, low cut, diffusers (hl.bx); the lines' ends at their drifting taps, low-passed, scaled (hl.y); the
 * outputs and the matrix; back into the lines; the outputs back to 44.1 kHz. */
#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))   /* the drift: 0.37 Hz (even lines), 0.74 Hz (odd) */
/* HALL at rest: its lines and diffusers all 0 (HL_QUIET blocks of 0 written: longer than any of them), its states 0
 * (the remainders of the low cut and the low-passes may stay: at 0 in they hold, and give 0), the send 0: a block
 * gives 0 and writes 0, so only the indices and the drift move on (the same state, bit for bit, as running it),
 * hl.side 0 (rev_side was 0 already). 1: so (the block skipped) */
#define HL_QUIET ((743u + HL_NC) / HL_NC + 1u)
static int hall_still(const int32_t *rev_in)
{
    uint32_t i, k, d;
    int32_t a = 0;
    for (i = 0; i < CTL; i++)
        a |= rev_in[i];
    for (k = 0; k < HL_NL; k++)
        a |= hl.lp[k];                                  /* (its remainder holds: lp 0, 0 in) */
    if (a)
        return 0;
    hl.ph += HL_LFO;
    for (k = 0; k < HL_NAP; k++) {
        d = hl.d[k] + HL_NC;
        hl.d[k] = (uint16_t)(d >= HL_AP[k] ? d - HL_AP[k] : d);
    }
    for (k = 0; k < HL_NL; k++) {
        d = hl.i[k] + HL_NC;
        hl.i[k] = (uint16_t)(d >= HL_LEN[k] ? d - HL_LEN[k] : d);
    }
    hl.side = 0;
    return 1;
}
static __attribute__((noinline)) void rev_hall(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int16_t *b = rev_comb, *a = rev_ap;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(song.g[G_RDAMP]);
    int32_t xp = hl.x, hp, he = hl.he, mp = hl.m, sp = hl.s, pk = 0, e, rn, fed;
    (void)n;
    if (hl.sz != song.g[G_RSIZE] + 1)
        hall_gains(song.g[G_RSIZE]);
    if (FX_SKIP && hl.q >= HL_QUIET && !(xp | hl.hp | mp | sp) && hall_still(rev_in))
        return;                                         /* (silent: what it would give, nothing) */
    e = hl.e;
    hp = hl.hp;
    hl.nz = 0;
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, v;   /* every other sample, 1 2 1 */
        xp = rev_in[2u * i + 1u];
        x = mulq15(clamp(x, -262143, 262143) << e, 2580);   /* (ROOM's level, at the lines' scale) */
        v = x - hp + he;                                /* the low cut, its step's remainder kept */
        he = v & 31;
        hp += v >> 5;
        hl.bx[i] = x -= hp;
        pk |= x ^ (x >> 31);
    }
    hl.x = xp, hl.hp = hp, hl.he = he;
    fed = pk != 0;
    if (e && pk >= HL_HOT / 2) {                        /* (Dah) a loud send: the scale it fits in, before it goes in */
        for (k = (uint32_t)e; k && pk >= HL_HOT / 2; k--)
            pk >>= 1;
        for (i = 0; i < HL_NC; i++)
            hl.bx[i] >>= (uint32_t)e - k;
        rev_scale(k);
        e = (int32_t)k;
    }
    rn = (1 << e) >> 1;
    pk = 0;
    for (k = 0; k < HL_NAP; k++) {                      /* the diffusers */
        d = hl.d[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(a + d, HL_APG[k], hl.bx + s, m));
        hl.d[k] = (uint16_t)d;
        a += HL_AP[k];
    }
    hl.ph += HL_LFO;
    for (k = 0; k < HL_NL; k++) {                       /* the lines' ends */
        int32_t g = hl.g[k], f = 0, lo;
        if ((HL_LPM >> k) & 1u)
            d = hl.i[k];                                /* (low-passed: the line's end) */
        else {                                          /* (drifting: HL_MOD + 2 +- HL_MOD samples short of it) */
            uint32_t r = (uint32_t)(((HL_MOD + 2) << 8) +
                                    ((osc_sine(hl.ph * (1u + (k & 1u)) + k * 0x2C000000u) * HL_MOD) >> 7));
            f = (int32_t)(r & 255u);
            d = hl.i[k] + (r >> 8);
            d = d >= HL_LEN[k] ? d - HL_LEN[k] : d;
        }
        s = d + HL_LEN[k] / 2u;                         /* quiet? (two samples half a line apart) */
        s = s >= HL_LEN[k] ? s - HL_LEN[k] : s;
        lo = (b[d] < 0 ? -b[d] : b[d]) + (b[s] < 0 ? -b[s] : b[s]) < HL_LOUD;
        if ((HL_LPM >> k) & 1u) {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end_lp(b + d, hl.y[k] + s, m, g, lo, &hl.lp[k], &hl.le[k], kd));
        } else {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end(b + d, f, hl.y[k] + s, m, g, lo));
        }
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t y0 = hl.y[0][i], y1 = hl.y[1][i], y2 = hl.y[2][i], y3 = hl.y[3][i];
        int32_t y4 = hl.y[4][i], y5 = hl.y[5][i], y6 = hl.y[6][i], y7 = hl.y[7][i], x = hl.bx[i];
        int32_t t, p0, p1, p2, p3, p4, p5, p6;
        hl.l[i] = y0 + y3 + y4 - y7;                    /* the outputs */
        hl.r[i] = y1 + y2 + y5 + y6;
        /* the matrix: C = [0 1; -1 Q], Q (7 x 7) = chi(j - i), the quadratic character mod 7 (+1 at distances
         * 1 2 4, -1 at 3 5 6): row 1 + i of Q y = 2 (the three at +1) - (the sum of the 7) + y_1+i */
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        hl.y[0][i] = (int16_t)clamp(t + x, -32768, 32767);   /* (+ the send: signs spread over the rows) */
        hl.y[1][i] = (int16_t)clamp(2 * p0 + y1 - y0 + x, -32768, 32767);
        hl.y[2][i] = (int16_t)clamp(2 * p1 + y2 - y0 + x, -32768, 32767);
        hl.y[3][i] = (int16_t)clamp(2 * p2 + y3 - y0 + x, -32768, 32767);
        hl.y[4][i] = (int16_t)clamp(2 * p3 + y4 - y0 + x, -32768, 32767);
        hl.y[5][i] = (int16_t)clamp(2 * p4 + y5 - y0 + x, -32768, 32767);
        hl.y[6][i] = (int16_t)clamp(2 * p5 + y6 - y0 + x, -32768, 32767);
        hl.y[7][i] = (int16_t)clamp(2 * p6 + y7 - y0 - x, -32768, 32767);
        hl.nz |= hl.y[0][i] | hl.y[1][i] | hl.y[2][i] | hl.y[3][i] | hl.y[4][i] | hl.y[5][i] | hl.y[6][i] | hl.y[7][i];
        if (i & 1u)                                     /* (their peak's bits: every other sample is enough) */
            pk |= (hl.y[0][i] ^ (hl.y[0][i] >> 15)) | (hl.y[1][i] ^ (hl.y[1][i] >> 15)) | (hl.y[3][i] ^ (hl.y[3][i] >> 15)) |
                  (hl.y[4][i] ^ (hl.y[4][i] >> 15)) | (hl.y[6][i] ^ (hl.y[6][i] >> 15)) | (hl.y[7][i] ^ (hl.y[7][i] >> 15));
    }
    hl.q = hl.nz ? 0u : hl.q < 255u ? hl.q + 1u : 255u;
    b = rev_comb;
    for (k = 0; k < HL_NL; k++) {                       /* back into the lines (and the mirror after a wrap) */
        d = hl.i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = hl.y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        hl.i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {                       /* back to 44.1 kHz, between samples */
        int32_t mm = ((hl.l[i] + hl.r[i]) * HL_OUT + rn) >> e, ss = ((hl.l[i] - hl.r[i]) * HL_OUT + rn) >> e;
        out[2u * i] += (mp + mm) >> 1;
        out[2u * i + 1u] += mm;
        rev_side[2u * i] = (sp + ss) >> 1;
        rev_side[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    hl.m = mp, hl.s = sp;
    hl.side = 1;
    rev_scale_next(pk, fed);
}

/* a section with CUT started (song_chain.c chain_cut): the reverb and delay emptied at the next fx_buses */
static volatile uint8_t fx_cut;

/* the reverb's buffers and states to silence (the model changed) */
static void rev_clear(void)
{
    uint32_t i;
    for (i = 0; i < sizeof rev_comb / 2u; i++)
        rev_comb[i] = 0;
    for (i = 0; i < sizeof rev_u.ap / 2u; i++)          /* (int16: 997 of them, an odd count the int32 view misses one of) */
        rev_u.ap[i] = 0;
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = 0;
    for (i = 0; i < HL_NL; i++)
        hl.lp[i] = hl.le[i] = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
    hl.x = hl.m = hl.s = hl.hp = hl.he = 0;
    hl.e = HL_EMAX;                                     /* (from silence: the finest) */
    hl.up = 0;
}

#if FELUCCA_CPU2
/* the dry mix and the sends, as each core adds its parts into them (after Jangada: mx[1] is the second core's,
 * mix_block), and a part's own block (b; mx[0].b also the fade of a reverb model change, after the parts) */
typedef struct { int32_t l[CTL], r[CTL], c[CTL], d[CTL], v[CTL], b[CTL]; } mixsum_t;
static mixsum_t mx[2];
#define mix_l (mx[0].l)
#define mix_r (mx[0].r)
#define send_c (mx[0].c)
#define send_d (mx[0].d)
#define send_r (mx[0].v)
#define part_buf (mx[0].b)
#define SM_DECL , mixsum_t *sm                          /* mix_part / mix_spread: the sums they add into */
#define SM_ARG(x) , (x)
#define SM(f) (sm->f)
#else
/* one core: the arrays of 1.6, the same code (SM(l) = mix_l, ...; send_c .. mix_r are declared below) */
static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */
#define SM_DECL
#define SM_ARG(x)
#define SM(f) SM1_##f
#define SM1_l mix_l
#define SM1_r mix_r
#define SM1_c send_c
#define SM1_d send_d
#define SM1_v send_r
#define SM1_b part_buf
#endif

/* the model changed (to rt): the old one's block fades out (HALL's stereo difference with it), its buffers are
 * cleared, the new one starts from silence */
static __attribute__((noinline)) void rev_switch(const int32_t *rev_in, int32_t *wet, uint32_t n, int32_t rt)
{
    int32_t *t = part_buf, g = 65536, d = 65536 / (int32_t)n;
    uint32_t i;
    for (i = 0; i < n; i++)
        t[i] = 0;
    if (fx.rtype == 2u)
        rev_hall(rev_in, t, n);
    else if (fx.rtype)
        rev_spring(rev_in, t, n);
    else
        rev_room(rev_in, t, n);
    for (i = 0; i < n; i++, g -= d) {
        wet[i] += mulq16(t[i], (uint32_t)g);
        rev_side[i] = mulq16(rev_side[i], (uint32_t)g);   /* (HALL only: hl.side set) */
    }
    rev_clear();
    fx.rtype = (uint8_t)rt;
}

/* process the three buses for one block; sends in, wet stereo-equal out */
static void fx_rev_run(const int32_t *rev_in, int32_t *wet, uint32_t n, int32_t rt);
static void fx_buses_cut(void)
{
    uint32_t i;
    if (fx_cut) {                                       /* (CUT, the tails gone) */
        fx_cut = 0;
        rev_clear();
        for (i = 0; i < DLY_LEN; i++)
            dly_buf[i] = 0;
        fx.dly_lp = fx.dly_c = 0;
        fx.dly_q = 0;
    }
}
/* the CHORUS and DELAY buses: wet = their block */
static void fx_cd(const int32_t *cho_in, const int32_t *dly_in, int32_t *wet, uint32_t n)
{
    uint32_t i, dl = delay_samples();
    int32_t fb = song.g[G_DFDBK] * 230, col = 2000 + song.g[G_DCOLOR] * 240;
    int32_t dmix = song.g[G_DMIX] * 258;
    int32_t cdepth = song.g[G_CDEPTH] * 6;
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    if (pf.ew1 && fb < THR_FB)
        fb += mulq16(THR_FB - fb, (uint32_t)pf.ew1 << 1);   /* ECHO THROW (perform.c): more feedback while held, 0.7
                                                             * at most (the loop's gain below 1: it never runs away) */
    {   /* (each bus at rest, its line all 0 and no send: 0 out and 0 written, only its indices move on) */
        int32_t a = 0, z = 0;
        for (i = 0; i < n; i++)
            a |= cho_in[i];
        if (FX_SKIP && !a && fx.cho_q >= CHO_LEN) {
            fx.cho_ph += cinc * n;
            fx.cho_w += n;
            for (i = 0; i < n; i++)
                wet[i] = 0;
        } else {
            for (i = 0; i < n; i++) {
                int32_t r, w = clamp(cho_in[i] >> 1, -32768, 32767);
                /* chorus: modulated short delay, 5..15 ms */
                cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)w;
                z |= w;
                fx.cho_ph += cinc;
                r = (400 << 8) + ((osc_sine(fx.cho_ph) + 32768) * cdepth >> 8);   /* Q8 delay: read between samples */
                {
                    uint32_t ri = (uint32_t)r >> 8;
                    int32_t f = r & 255, c0 = cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)];
                    int32_t c1 = cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)];
                    wet[i] = (c0 + (((c1 - c0) * f) >> 8)) << 1;
                }
                fx.cho_w++;
            }
            fx.cho_q = z ? 0u : fx.cho_q + n;
        }
        for (i = 0, a = 0; i < n; i++)
            a |= dly_in[i];
        z = mulq15(fx.dly_c - fx.dly_lp, col);
        if (FX_SKIP && !a && fx.dly_q >= DLY_LEN && !z && clamp(mulq15(fx.dly_lp, fb), -32768, 32767) == fx.dly_c) {
            z = mulq15(fx.dly_c << 1, dmix);            /* (its line all dly_c, its low-pass held there: dly_c again, */
            for (i = 0; i < n; i++)                     /* the same out; the rounding may hold it off 0) */
                wet[i] += z;
            fx.dly_w += n;
        } else {
            uint32_t q = fx.dly_q;
            for (i = 0; i < n; i++) {
                /* delay with a low-passed feedback */
                int32_t x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)], w;
                fx.dly_lp += mulq15(x - fx.dly_lp, col);
                w = clamp((dly_in[i] >> 1) + mulq15(fx.dly_lp, fb), -32768, 32767);
                dly_buf[fx.dly_w & (DLY_LEN - 1u)] = (int16_t)w;
                q = w == fx.dly_c ? q + 1u : 0u;
                fx.dly_c = w;
                fx.dly_w++;
                wet[i] += mulq15(x << 1, dmix);
            }
            fx.dly_q = q < DLY_LEN ? q : DLY_LEN;
        }
        if (fx.cho_q > CHO_LEN)
            fx.cho_q = CHO_LEN;
    }
}
/* the REVERB bus, added to wet */
static void fx_rev(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    int32_t rt = song.g[G_RTYPE];
    rt = rt == 1 || rt == 2 ? rt : 0;
    hl.side = 0;
    fx_rev_run(rev_in, wet, n, rt);
}
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    fx_buses_cut();
    fx_cd(cho_in, dly_in, wet, n);
    fx_rev(rev_in, wet, n);
}
static void fx_rev_run(const int32_t *rev_in, int32_t *wet, uint32_t n, int32_t rt)
{
    if (rt != fx.rtype)
        rev_switch(rev_in, wet, n, rt);
    else if (rt == 2)
        rev_hall(rev_in, wet, n);
    else if (rt)
        rev_spring(rev_in, wet, n);
    else
        rev_room(rev_in, wet, n);
}

/* after the buses: HALL's stereo difference to the left and from the right of the dry mix (the wet bus adds the
 * same to both) */
static __attribute__((noinline)) void rev_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        l[i] += rev_side[i];
        r[i] -= rev_side[i];
    }
}

/* INSERT (1.5, Discussions #78 and #177): one effect per track, after DIST and before the SLICER, with a dry / wet
 * MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C (P_IA .. P_IC, what they mean: params.c
 * ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing as the old samplers), LPF (two one-pole low-passes at F_CUTOFF after them, #177);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): the FX layer's four all-pass stages (perform.c PH_A), mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (the FX
 *                        layer's squared triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH
 *                        127), feedback 0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter). With SPREAD (mix_spread) the insert
 * takes the mono sum b, as DIST does; the side passes it by.
 * Order: DIST -> INSERT -> SLICER: the insert colours the sound as DIST does; the SLICER's gate (and its STUT
 * recordings) comes after, so its edges stay sharp (no flanger feedback or phaser ringing smears them) and a STUT
 * repeats the processed sound. State in the pool, per track (ins[], 580 B each); noinline, its own loops: the audio
 * ISR's inlined path gains one test per part (track_t ins_run) */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_N };
#define IL_LEN 256u                     /* FLANG / CHOR: the line, samples (a power of 2: masked) */
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint32_t ph;                        /* the sweep's phase */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    int32_t px[PH_ST], py[PH_ST], fb;   /* PHASR: each stage's last input and output, the fed back */
    int16_t line[IL_LEN];               /* FLANG / CHOR, at a quarter (headroom) */
} ins_t;
static ins_t ins[NTRK] __attribute__((section(".pool")));

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }   /* MIX -> Q15 */
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)];
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE): the curve the INSERT
 * graph draws too */
static inline int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
        return softclip(v);
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;   /* a triangle of period 65536: +-16384 */
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);                            /* x 1.5 (no divide) */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000 : v) : softclip(v) >> 1;
    case IT_CRUSH:                                      /* sh: 16 - BITS; to the nearest step */
        return sh ? ((v + (1 << (sh - 1u))) >> sh) << sh : v;
    default:
        return v;
    }
}
static inline uint32_t ins_bits_sh(int32_t a) { return 15u - (uint32_t)(clamp(a, 0, 127) >> 3); }   /* BITS 1..16 */

/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF */
static __attribute__((noinline)) void ins_drive(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, ty = s->type, crush = ty == IT_CRUSH, sh = ins_bits_sh(t->p[P_IA]);
    uint32_t hold = INS_HOLD[clamp(t->p[P_IB], 0, 127) >> 3];
    int32_t a = t->p[P_IA], g = 4096 + a * a * 3;       /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t k = ins_lpk(crush ? t->p[P_IC] : t->p[P_IB]), lvl = crush ? 4096 : LEVEL_Q12[t->p[P_IC] & 127];
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y, v;
        s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
        if (crush) {
            if (!s->cnt) {
                s->hold = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                s->cnt = (uint8_t)hold;
            }
            s->cnt--;
            y = s->hold;
        } else {
            s->hp += ((x << 8) - s->hp) >> 8;            /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (s->hp >> 8), -230000, 230000);
            y = ins_shape(ty, ((v >> 3) * g) >> 9, 0);    /* (>> 3 first: 32 bits) */
        }
        y <<= 4;                                        /* (x16: the low cutoffs' rounding leaves no offset) */
        v = mulq16(y - s->lp1, (uint32_t)k);             /* TONE / LPF: two one-pole low-passes */
        y = v + s->lp1;
        s->lp1 = y + v;
        v = mulq16(y - s->lp2, (uint32_t)k);
        y = v + s->lp2;
        s->lp2 = y + v;
        y = (y + 8) >> 4;
        if (!crush) {
            y = (y * lvl) >> 12;                        /* LEVEL */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            y -= s->dc >> 8;
        }
        b[i] = pf_mix(x, y, s->w);
    }
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per track), DEPTH, FDBK */
static __attribute__((noinline)) void ins_swept(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[clamp(t->p[P_IA], 0, 127)] / CTL, dep = (uint32_t)clamp(t->p[P_IB], 0, 127);
    int32_t c = clamp(t->p[P_IC], 0, 127);
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = pf_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fbk = c * 180;                          /* 0 .. 0.7, Q15 */
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp((x + 4) >> 3, -16383, 16383), u = xs + ((s->fb * fbk + 16384) >> 15), y = u;
            uint32_t st;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (st = 0; st < PH_ST; st++) {            /* y = a (u - y1) + u1 */
                y = clamp(s->px[st] + ((a * (u - s->py[st]) + 8192) >> 14), -65535, 65535);
                s->px[st] = u;
                s->py[st] = y;
                u = y;
            }
            s->fb = clamp(y, -32767, 32767);
            y <<= 2;                                    /* (y: at an eighth) */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
            b[i] = pf_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);   /* (dry + all-passed) / 2 */
        }
        s->ph += n * inc;
        return;
    }
    {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);   /* 0 .. 0.4 / 0 .. 0.85, Q15 */
        uint32_t dq = dep * 516u;                       /* DEPTH, Q16 */
        for (i = 0; i < n; i++, s->ph += inc) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;                                 /* the delay, Q16 samples */
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            if (chorus) {
                d = (uint32_t)((140 << 16) + ((osc_sine(s->ph) * (int32_t)dep * 50) >> 5));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t tr = pf_tri(s->ph), sw = (tr * tr) >> 16;   /* longer near the short end (perform.c) */
                d = (11u << 16) + 209u * (((sw >> 1) * dq) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(s->wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
            s->line[s->wp] = (int16_t)clamp((x >> 2) + softclip(mulq15(v, fbk)), -32767, 32767);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            v <<= 1;                                    /* (v: at a quarter) */
            s->dc += ((v << 8) - s->dc) >> 9;           /* DC blocker (the line's clip on a loud lopsided wave) */
            b[i] = pf_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);   /* (dry + delayed) / 2 */
        }
    }
}

/* the INSERT at rest at once (mix_part: TYPE turned OFF while the part was silent, its fade never ran) */
static __attribute__((noinline)) void ins_rest(track_t *t)
{
    memset(&ins[(uint32_t)(t - trk) % NTRK], 0, sizeof(ins_t));
    t->ins_run = 0;
}

/* the track's INSERT on its block b (mix_part, mix_spread): nothing while TYPE is OFF or MIX is 0 and faded */
static __attribute__((noinline)) void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    ins_t *s = &ins[(uint32_t)(t - trk) % NTRK];
    int32_t ty = clamp(t->p[P_ITYPE], 0, IT_N - 1), tw;
    if (s->type != ty && !s->w)                         /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(t->p[P_IMIX]) : 0;
    if (!s->w) {
        if (!tw) {
            t->ins_run = 0;
            return;                                     /* dry: bit for bit */
        }
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
        s->type = (uint8_t)ty;
    }
    if (s->type >= IT_PHASER)
        ins_swept(s, t, b, n, tw);
    else
        ins_drive(s, t, b, n, tw);
    t->ins_run = s->w != 0;                             /* (mix_part calls again while it fades) */
}

/* the audio ISR's cost by stage (console.c `prof`, FELUCCA_PROF): each stage's TIMER4 ticks over a half (prf_cur, a
 * lap each: since the last one), then their sums and worst over the halves since the console last read them (audio.c
 * prf_half). PRF_EV: the events, the FX layer, the LFOs, the second core's sums; PRF_R + k part k's render (track_render),
 * PRF_F + k its chain and mix; PRF_BUS the CHORUS DELAY REVERB buses; PRF_MST the MASTER's chain; PRF_OUT the rest
 * (the master's level and limiter, USB, the click). One core's (a part the second core renders is not counted) */
enum { PRF_EV, PRF_R, PRF_F = PRF_R + NPART, PRF_BUS = PRF_F + NPART, PRF_MST, PRF_OUT, PRF_N };
#if FELUCCA_PROF
static uint32_t prf_t, prf_halves;
static uint32_t prf_cur[PRF_N], prf_sum[PRF_N], prf_max[PRF_N];
static __attribute__((noinline)) void prf_lap(uint32_t k)
{
    uint32_t t = fm1_ticks();
    prf_cur[k] += t - prf_t;
    prf_t = t;
}
#define PRF_LAP(k) prf_lap(k)
#else
#define PRF_LAP(k) ((void)0)
#endif

/* one block of the whole mix (shared with hostsim.c): events -> each part
 * -> dist -> INSERT -> SLICER -> level / pan / sends -> buses -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
static volatile int32_t master_pk;                       /* (Dah) the output's peak since MIXER last read it */
#if FELUCCA_CPU2
static int32_t wet[CTL];                                 /* (the dry mix and the sends: mx[0], above) */
#else
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL], mix_l[CTL], mix_r[CTL];
#endif

/* SPREAD (#148): a POLY or UNISON part whose SPRD is above 0. Its voices start left and right of PAN in turn (voice.c
 * voice_start; UNISON's detuned voices alternate), at PAN -/+ SPRD / 2 (SPRD 127: hard left and right), with the pan
 * law PAN has (the far side down, the near one as it is). track_render gives every voice (b, as always) and the left
 * ones (spread_buf); here d = left - right, the side signal, so for a pair of pans L = b (gla + glb) / 2 + d (gla - glb)
 * / 2 (R alike): the mono sum is b's, the level of a centre pan less by SPRD / 256 at most. b goes through DIST, the
 * SLICER and the FX layer's mute key as always; d gets the SLICER's gate and the mute's ramp (slicer_track_sd,
 * perf_mute_sd) and passes DIST by (the spread of a distorted chord is its voices' clean difference). The sends
 * take b, mono, as before. SPRD 0, MONO or LEGATO: mix_part's own loop, bit for bit as before. The cost: a block's
 * clear and sum of spread_buf, the side and a wider mix loop, per part; per voice none (it picks its buffer) */
/* (Dah) ORDER: DIST (0), INSERT (1), SLICER (2), EQ (3), SIDECHAIN (4), three bits each, the first in the low bits; the
 * 24 of D I S E (SIDECHAIN last: after the chain, as before) first, then the rest (params.c N_FXORD's order) */
static const uint16_t FX_ORDER[120] = {
    0x4688, 0x4650, 0x4681, 0x4611, 0x4642, 0x460A, 0x4443, 0x4283, 0x440B, 0x408B, 0x4213, 0x4053, 0x4458, 0x4298,
    0x44C8, 0x42D0, 0x4419, 0x4099, 0x44C1, 0x40D1, 0x421A, 0x405A, 0x42C2, 0x40CA, 0x22C4, 0x14C4, 0x2644, 0x3444,
    0x1684, 0x3284, 0x221C, 0x141C, 0x205C, 0x045C, 0x109C, 0x029C, 0x260C, 0x340C, 0x20CC, 0x04CC, 0x308C, 0x068C,
    0x1614, 0x3214, 0x10D4, 0x02D4, 0x3054, 0x0654, 0x22E0, 0x14E0, 0x2660, 0x3460, 0x16A0, 0x32A0, 0x2318, 0x1518,
    0x2858, 0x1898, 0x2708, 0x3508, 0x28C8, 0x3888, 0x1710, 0x3310, 0x18D0, 0x3850, 0x2223, 0x1423, 0x2063, 0x0463,
    0x10A3, 0x02A3, 0x2303, 0x1503, 0x2843, 0x1883, 0x210B, 0x050B, 0x280B, 0x088B, 0x1113, 0x0313, 0x1813, 0x0853,
    0x2621, 0x3421, 0x20E1, 0x04E1, 0x30A1, 0x06A1, 0x2701, 0x3501, 0x28C1, 0x3881, 0x2119, 0x0519, 0x2819, 0x0899,
    0x3111, 0x0711, 0x3811, 0x08D1, 0x1622, 0x3222, 0x10E2, 0x02E2, 0x3062, 0x0662, 0x1702, 0x3302, 0x18C2, 0x3842,
    0x111A, 0x031A, 0x181A, 0x085A, 0x310A, 0x070A, 0x380A, 0x08CA};
static inline uint32_t fx_order(const track_t *t) { return FX_ORDER[(uint32_t)t->p[P_FXORD] < 120u ? (uint32_t)t->p[P_FXORD] : 0u]; }
#include "fx_eq.c"                                      /* (Dah) the EQ, the chain's fourth unit */
/* (Dah) the FILTER FADE on track k's samples b (s 0 the sum, 1 the side): 10 kHz (none) down to 30 Hz as lf_fc goes
 * (or a mixer's LOW PASS, the further); a mixer's HIGH PASS (12 dB): from 30 Hz (none) up to ~1.5 kHz */
static __attribute__((noinline)) void lf_filter(uint32_t k, int32_t *b, uint32_t n, uint32_t s)
{
    uint32_t i, c = lf_fc[k] > mx_lp[k] ? lf_fc[k] : mx_lp[k], h = mx_hp[k], j = joy_lp[k] * 7u / 8u;
    c = j > c ? j : c;                              /* (the joystick: down to ~110, never silent) */
    int32_t g, a, *z = &lf_z[k][2u * s], *y = &mx_z[k][2u * s];
    if (!c) {
        z[0] = z[1] = 0;
    } else {
        g = (int32_t)EQ_G[(128u - c) * EQ_TOP >> 7];
        a = (g << 2) / ((65536 + g) >> 8);          /* g / (1 + g), Q10 (a loud sum's difference: no overflow) */
        for (i = 0; i < n; i++) {
            z[0] += ((b[i] - z[0]) * a) >> 10;
            z[1] += ((z[0] - z[1]) * a) >> 10;
            b[i] = z[1];
        }
    }
    if (!h) {
        y[0] = y[1] = 0;
        return;
    }
    g = (int32_t)EQ_G[h * EQ_TOP * 3u >> 9];
    a = (g << 2) / ((65536 + g) >> 8);
    for (i = 0; i < n; i++) {                       /* (two one-pole HIGH PASSes: 12 dB) */
        y[0] += ((b[i] - y[0]) * a) >> 10;
        b[i] -= y[0];
        y[1] += ((b[i] - y[1]) * a) >> 10;
        b[i] -= y[1];
    }
}
#include "fx_comp.c"                                    /* (Dah) the COMPRESSOR, after the chain; the MASTER's */
/* (Dah) the MASTER's chain (MIXER: the MASTER picked, FX): DIST and EQ in its ORDER, a track's parameters in mtrk's p[]
 * (MST_ID, the ones the project keeps: projfs.c), then its COMPRESSOR (G_MCOMP); the mix and the returns, left and
 * right each (a voice's scale: a quarter) */
static track_t mtrk __attribute__((section(".pool")));
static int32_t mdist[2][3];
#define MST_N 15u
#define MST_N5 14u                                      /* (projfs.c format 5's) */
#define MST_N4 12u                                      /* (projfs.c format 4's: before the COMPRESSOR's IN OUT) */
static const uint8_t MST_ID[MST_N] = {P_FXORD, P_DIST, P_DOUT, P_DCOL, P_EQLO, P_EQHI, P_EQ1F, P_EQ1G,
                                      P_EQ2F, P_EQ2G, P_EQ3F, P_EQ3G, P_IA, P_IB, P_PAN};   /* (P_IA P_IB: its COMP's IN
                                                         * OUT; P_PAN its DIST's IN) */
static uint8_t mst_ok;                                  /* (mtrk set: its defaults at least) */
static void mst_defaults(void)
{
    uint32_t i;
    mst_ok = 1;
    memset(&mtrk, 0, sizeof mtrk);
    for (i = 0; i < MST_N; i++)
        mtrk.p[MST_ID[i]] = TP[MST_ID[i]].def;
    mtrk.p[P_DIST] = 0;
    memset(&eq_mc, 0, sizeof eq_mc);                    /* (its EQ: the two cuts at rest) */
    mtrk.p[P_IA] = mtrk.p[P_IB] = mtrk.p[P_PAN] = 0;
    memset(mdist, 0, sizeof mdist);
}
static int mst_on(void)
{
    if (!mst_ok)
        mst_defaults();
    return song.g[G_MCOMP] > 0 || mtrk.p[P_DIST] || eq_units(&mtrk);
}
/* one channel of it (c: 0 left, 1 right; their states apart: the second core takes the right, mix_block) */
static __attribute__((noinline)) void mst_chain(uint32_t c, int32_t *l, uint32_t n)
{
    uint32_t o = fx_order(&mtrk), k, i;
    for (k = 0; k < 5u; k++) {
        uint32_t u = (o >> (3u * k)) & 7u;
        if (u == 0u && mtrk.p[P_DIST]) {
            for (i = 0; i < n; i++)
                l[i] >>= 2;
            dist_run(&mtrk, mdist[c], l, n, mtrk.p[P_PAN]);   /* (its IN: mtrk's P_PAN, unused there) */
            for (i = 0; i < n; i++)
                l[i] <<= 2;
        } else if (u == 3u)
            eq_run(&eq_m[c], &mtrk, l, n);
    }
}
static __attribute__((noinline)) void mst_tap(const int32_t *l, const int32_t *r, const int32_t *w, uint32_t n)
{
    uint32_t i, p = eq_wp;
    for (i = 0; i < n; i++, p = (p + 1u) & (EQ_RN - 1u))
        eq_ring[p] = (int16_t)clamp((((l[i] + r[i]) >> 1) + w[i]) >> 5, -32767, 32767);   /* (EQ page: the MASTER's) */
    eq_wp = (uint16_t)p;
    eq_wn++;
}
static int32_t duck_att[NPART];
static void duck_part_sd(track_t *t, int32_t *b, int32_t *d, uint32_t n);
static void duck_part(track_t *t, int32_t *b, uint32_t n);
/* (Dah) CHORUS DELAY REVERB placed in the chain (trkx tap: k, before its k-th place in ORDER; 0 after it, as always):
 * the send of the sound as it is there, added to its bus at once (the level and the clamp as at the end) */
static uint32_t send_taps(const track_t *t)             /* the sends placed earlier: a bit each (CHO DLY REV) */
{
    const trkx_t *x = &trkx[(uint32_t)(t - trk) % NTRK];
    return (x->tap[0] && t->p[P_CHOR]) | (x->tap[1] && t->p[P_DLY]) << 1 | (x->tap[2] && t->p[P_REV]) << 2;
}
static __attribute__((noinline)) void send_tap(const track_t *t, const int32_t *b, uint32_t n, uint32_t k SM_DECL)
{
    const trkx_t *x = &trkx[(uint32_t)(t - trk) % NTRK];
    int32_t lvl = trk_lvl(t), g[3] = {t->p[P_CHOR] * 258, t->p[P_DLY] * 258, t->p[P_REV] * 258};
    uint32_t j, i;
    for (j = 0; j < 3u; j++) {
        int32_t *bus = j == 0u ? SM(c) : j == 1u ? SM(d) : SM(v), xm;
        if (x->tap[j] != k || !g[j])
            continue;
        xm = 0x7FFFFFFF / (g[j] | 1);
        for (i = 0; i < n; i++)
            bus[i] += mulq15(clamp(gain12(b[i], lvl), -xm, xm), g[j]);
    }
}
static int trk_silenced(const track_t *t);              /* (below: MUTE, SOLO) */
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n SM_DECL)
{
    int32_t *d = SPREAD_BUF(t);
    uint32_t i;
    int32_t lvl = trk_lvl(t), pan = t->p[P_PAN], s = ((t->p[P_SPRD] > 0 ? t->p[P_SPRD] : 0) + 1) >> 1;
    int32_t pa = clamp(pan - s, -64, 63), pb = clamp(pan + s, -64, 63);
    int32_t gla = 4096 - (pa > 0 ? pa * 64 : 0), gra = 4096 + (pa < 0 ? pa * 64 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb * 64 : 0), grb = 4096 + (pb < 0 ? pb * 64 : 0);
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
    int32_t c = t->p[P_CHOR] * 258, dl = joy_send(t, t->p[P_DLY] * 258), r = joy_send(t, t->p[P_REV] * 258), pk = t->peak;
    int32_t xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    for (i = 0; i < n; i++)
        d[i] = (d[i] << 1) - b[i];                      /* left - right */
    {                                                   /* (Dah: in ORDER, as fx_chain; the SLICER on both) */
        uint32_t o = fx_order(t), k, tp = send_taps(t);
        for (k = 0; k < 5u; k++, o >>= 3) {
            if (tp)
                send_tap(t, b, n, k + 1u SM_ARG(sm));   /* (Dah: a send placed before this one) */
            if ((o & 7u) == 0u)
                track_dist(t, b, n);
            else if ((o & 7u) == 1u) {
                if (t->p[P_ITYPE] | t->ins_run) {
                    if (DV_ON(t, DV_INS)) dv_level(b, n, 0);
                    track_insert(t, b, n);              /* (the mono sum, as DIST) */
                    if (DV_ON(t, DV_INS)) dv_level(b, n, 1);
                }
            } else if ((o & 7u) == 2u)
            {
                if (DV_ON(t, DV_SLCR)) dv_level(b, n, 0);
                slicer_track_sd(t, b, d, n);
                if (DV_ON(t, DV_SLCR)) dv_level(b, n, 1);
            }
            else if ((o & 7u) == 3u) {
                if (eq_units(t) | eq[(uint32_t)(t - trk) % NTRK].on)
                    track_eq(t, b, n);                  /* (the mono sum: the side passes it by) */
            }                                   /* (4, the SIDECHAIN: last, below) */
        }
        if (trkx[(uint32_t)(t - trk) % NTRK].rsv0 | cmp_trk[(uint32_t)(t - trk) % NTRK].gr)
            comp_track(t, b, d, n);                     /* (Dah) the COMPRESSOR, then the SIDECHAIN: always last */
        if (t->p[P_DKSRC] | duck_att[(uint32_t)(t - trk) % NPART])
            duck_part_sd(t, b, d, n);                   /* (the side too) */
        if (tp & 1u) c = 0;                             /* (taken already) */
        if (tp & 2u) dl = 0;
        if (tp & 4u) r = 0;
    }
    lf_filter((uint32_t)(t - trk) % NTRK, b, n, 0);    /* (Dah: LIVE's FILTER FADE) */
    lf_filter((uint32_t)(t - trk) % NTRK, d, n, 1);
    eq_tap(t, b, n);
    if (dv_unit >= DV_CHO && DV_ON(t, dv_unit))
        dv_level(b, n, 0);                              /* (Dah: a send's page: the track going there) */
    if (((pf.mute >> (t - trk)) & 1u) || trk_silenced(t) || pf.mg[(t - trk) % NTRK] != 32768)
        perf_mute_sd((uint32_t)(t - trk), b, d, n);     /* (Dah: MUTE and SOLO's too: their ramp) */
    for (i = 0; i < n; i++) {
        int32_t x = gain12(b[i], lvl), a = x < 0 ? -x : x, y = gain12(d[i], lvl);
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            SM(c)[i] += mulq15(xs, c);
        if (dl)
            SM(d)[i] += mulq15(xs, dl);
        if (r)
            SM(v)[i] += mulq15(xs, r);
        SM(l)[i] += ((x * glm) >> 12) + ((y * gld) >> 12);
        SM(r)[i] += ((x * grm) >> 12) + ((y * grd) >> 12);
    }
    t->peak = pk;
}

/* a part's cost for the second core's split (mix_split, after Jangada's): its voices x its engine's cost per
 * voice (ENG_VCOST: the host's instructions per sample, tests/regress.c CPU at 8 notes held less the idle mix, over the
 * engine's voices), and the DIST, INSERT and sends while it sounds or its tail runs. ENGINES[] order; DIGITAL as FM6
 * when built, nothing when retired. An estimate: it only steers the split, the sound does not depend on it */
#if FELUCCA_CPU2
static uint16_t part_cost[NTRK];                        /* the last block's, per part */
static const uint16_t ENG_VCOST[NENGINES] = {163, FELUCCA_FM4 ? 181 : 0, 162, 67, 70, 174, 144, 143, 189, 309, 113, 134,
                                             181,
#if FELUCCA_SLICE
                                             129,
#endif
#if FELUCCA_GROWL
                                             125
#endif
};
#endif

/* ORDER (P_FXORD, params.c N_FXORD), the track's DIST (0), INSERT (1) and SLICER (2) in a row, two bits each,
 * first in the low bits. 0, D I S, is the chain as it always was */

static void fx_chain(track_t *t, int32_t *b, uint32_t n SM_DECL)
{
    uint32_t o = fx_order(t), k, tp = send_taps(t);
    for (k = 0; k < 5u; k++, o >>= 3) {
        if (tp)
            send_tap(t, b, n, k + 1u SM_ARG(sm));       /* (Dah: a send placed before this one) */
        switch (o & 7u) {
        case 0:
            track_dist(t, b, n);
            break;
        case 1:
            if (t->p[P_ITYPE] | t->ins_run) {
                if (DV_ON(t, DV_INS)) dv_level(b, n, 0);
                track_insert(t, b, n);                  /* the INSERT (1.5): off, nothing */
                if (DV_ON(t, DV_INS)) dv_level(b, n, 1);
            }
            break;
        case 2:
            if (DV_ON(t, DV_SLCR)) dv_level(b, n, 0);
            slicer_track(t, b, n);                      /* slicer.c: before the level, pan and sends */
            if (DV_ON(t, DV_SLCR)) dv_level(b, n, 1);
            break;
        case 3:
            if (eq_units(t) | eq[(uint32_t)(t - trk) % NTRK].on)
                track_eq(t, b, n);                      /* (Dah) the EQ: flat, nothing */
            break;
        default:                                        /* (4, the SIDECHAIN: last, below) */
            break;
        }
    }
    if (trkx[(uint32_t)(t - trk) % NTRK].rsv0 | cmp_trk[(uint32_t)(t - trk) % NTRK].gr)
        comp_track(t, b, 0, n);                         /* (Dah) the COMPRESSOR, then the SIDECHAIN: always last */
    if (t->p[P_DKSRC] | duck_att[(uint32_t)(t - trk) % NPART])
        duck_part(t, b, n);
    lf_filter((uint32_t)(t - trk) % NTRK, b, n, 0);    /* (Dah: LIVE's FILTER FADE) */
    eq_tap(t, b, n);
    if (dv_unit >= DV_CHO && DV_ON(t, dv_unit))
        dv_level(b, n, 0);                              /* (Dah: a send's page: the track going there) */
}

/* DUCK, the sidechain. A track whose DUCK names a source track (T1..T4) dips when that track starts a note
 * (voice.c duck_hit; a DRUM source: its KICK, SNARE and CLAP lanes): its level falls by DEPTH at once and comes back with REL's
 * time (P_DKREL -64..63: ~20 .. 400 ms, 0 ~210 ms; an exponential per block). Applied to the part's mono buffer after its FX chain, before LEVEL,
 * PAN and the sends: the sends dip with it. OFF: nothing runs (the track as before) */
static int32_t duck_env[NPART], duck_att[NPART];       /* the envelope (Q15), the dip applied last block (Q15) */
static uint8_t duck_hold[NPART];                        /* (Dah) blocks the dip stays full after a hit (~30 ms): it pumps */
/* (Dah) what DUCK's page shows live (ui_graph_more.c graph_duck), taken until the page reads it: the watched tracks'
 * level before and after the dip (their loudest), the deepest dip, a hit; the tracks watched (a bit each) */
#define DUCK_HOLD 12u                                   /* (Dah: dry: down a moment only) */
static void duck_part_sd(track_t *t, int32_t *b, int32_t *d, uint32_t n)   /* (d: SPREAD's side signal, dipped alike) */
{
    uint32_t k = (uint32_t)(t - trk) % NPART, src = (uint32_t)t->p[P_DKSRC], s2 = trkx[k % NTRK].sc2, i, hit;
    uint32_t wch = dv_unit == DV_DUCK && ((dv_watch >> k) & 1u);
    int32_t a0 = duck_att[k], a1 = 0;
    hit = (src && src <= NPART && ((duck_hit >> (src - 1u)) & 1u)) || (s2 && s2 <= NPART && ((duck_hit >> (s2 - 1u)) & 1u));
    if (src && src <= NPART) {
        if (hit) {                                      /* (Dah: either source) */
            duck_env[k] = 32767;
            duck_hold[k] = DUCK_HOLD;                   /* (Dah: held down a moment, then back) */
        } else if (duck_hold[k])
            duck_hold[k]--;
        else
            duck_env[k] = (duck_env[k] * (32768 - 47580 / (20 + (t->p[P_DKREL] + 64) * 3))) >> 15;   /* (Dah: back
                                                         * twice as fast: dry) */
        a1 = mulq15(duck_env[k], t->p[P_DKAMT] * 258);
    } else {
        duck_env[k] = 0;
        if (!a0)
            return;
    }
    {   /* (the dip from last block's to this one's, a step a sample: one divide a block) */
        int32_t acc = a0 << 8, da = ((a1 - a0) << 8) / (int32_t)n, pre = 0, post = 0, w = (int32_t)wch;
        for (i = 0; i < n; i++, acc += da) {
            int32_t x = b[i];
            b[i] -= ((b[i] >> 4) * (acc >> 8)) >> 11;
            if (w) {                                    /* (Dah: the page's live picture) */
                x = x < 0 ? -x : x;
                pre = x > pre ? x : pre;
                x = b[i] < 0 ? -b[i] : b[i];
                post = x > post ? x : post;
            }
            if (d)
                d[i] -= ((d[i] >> 4) * (acc >> 8)) >> 11;
        }
        if (w) {
            if (pre > dv_pre) dv_pre = pre;             /* (the loudest of them since the page last read) */
            if (post > dv_post) dv_post = post;
            if (a1 > dv_att)
                dv_att = a1;
            if (hit)
                dv_hit = 1;
        }
    }
    duck_att[k] = a1;
}
static void duck_part(track_t *t, int32_t *b, uint32_t n) { duck_part_sd(t, b, 0, n); }

/* one synth part into the dry mix and the sends of sm (mx[0]; mx[1] on the second core); a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
/* (Dah) a track off: its MUTE on, or another track soloed (perform.c perf_solo; a black key's mute of the FX layer is a
 * moment's: the track plays on under it). Its output and its sends ramp to 0 (perform.c perf_mute), then it is not
 * there at all: its voices gone, no render, no chain, nothing into the mix or the buses (their tails ring out); its
 * steps run on, its notes refused (voice.c trk_note_on: MUTE; SOLO's: let go here), its LFO and SLICER clock on. On
 * again: from silence, its next notes. As a SIDECHAIN source: a muted track's notes do not start, so it ducks
 * nothing; one soloed out still does (the pump of the soloed track as in the mix) */
static int trk_silenced(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    return t->p[P_MUTE] || (perf_solo && !((perf_solo >> k) & 1u));
}
static __attribute__((noinline)) void trk_off(track_t *t, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        v->active = v->gate = 0;
        v->stage = 0;
        v->env = v->env_out = 0;
    }
    t->nmono = 0;
    t->tail = 0;
#if FELUCCA_CPU2
    track_lfo_adv(t);                                   /* (as track_render: the rest after the parts) */
    part_cost[(uint32_t)(t - trk) % NTRK] = 0;
#else
    track_lfo_tick(t);
#endif
    slicer_track(t, 0, n);
}
static void mix_part(track_t *t, uint32_t n SM_DECL)
{
    int32_t *b = SM(b);
    uint32_t i, k = (uint32_t)(t - trk) % NTRK, sil = trk_silenced(t);
    uint32_t nr;
    if (lvl_own == k + 1u) {                            /* (Dah: the main loop measures its sound: snd_level.c) */
        slicer_track(t, 0, n);
        return;
    }
    if (sil && !pf.mg[k]) {
        trk_off(t, n);                                  /* (off, faded out: nothing of it) */
        return;
    }
    T_SPREAD(t) = t->p[P_SPRD] > 0 && (trk_vmode(t) == V_POLY || trk_vmode(t) == V_UNISON);   /* (SPREAD, mix_spread) */
    nr = track_render(t, b, n);
#if FELUCCA_CPU2
    if (sm == &mx[0])
#endif
        PRF_LAP(PRF_R + (uint32_t)(t - trk) % NPART);
#if FELUCCA_CPU2 && !defined(C1_TICKS)
    part_cost[(uint32_t)(t - trk) % NTRK] = (uint16_t)(nr * ENG_VCOST[t->engine % NENGINES] + (nr || t->tail ? 60u : 0u));
#endif
    if (nr)
        t->tail = t->p[P_ITYPE] ? 64 : 16;              /* blocks of DIST / INSERT state to run out after the last
                                                         * voice (the INSERT's: 46 ms, a flanger's feedback) */
    else if ((!t->tail || !(t->p[P_DIST] | t->p[P_ITYPE]) || !--t->tail) && !slicer_busy(t)) {
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (t->ins_run && !t->p[P_ITYPE])
            ins_rest(t);                                /* TYPE OFF while silent: no fade-out left for the next note */
        if (!sil && !((pf.act >> (PF_M1 + k)) & 1u))
            pf.mg[k] = 32768;                           /* (on, nothing sounding: open at once, no ramp on its next note) */
        else if (sil)
            pf.mg[k] = 0;                               /* (off, nothing sounding: off at once) */
        return;
    }
    if (T_SPREAD(t)) {
        mix_spread(t, b, n SM_ARG(sm));                 /* (its chain in ORDER, the DUCK after it) */
    } else {
        fx_chain(t, b, n SM_ARG(sm));                   /* DIST INSERT SLICER EQ SIDECHAIN, in ORDER */
        if (((pf.mute >> (t - trk)) & 1u) || sil || pf.mg[k] != 32768)
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer (Dah: MUTE, SOLO) */
    }
    if (!T_SPREAD(t)) {                                /* (the mix's values read after the calls: none is held over
                                                         * them, no spill in the loop: the ISR's cost as before 1.5) */
        int32_t lvl = trk_lvl(t), pan = t->p[P_PAN];
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t c = t->p[P_CHOR] * 258, d = joy_send(t, t->p[P_DLY] * 258), r = joy_send(t, t->p[P_REV] * 258), pk = t->peak;
        int32_t xmax;
        uint32_t tp = send_taps(t);
        if (tp) {                                       /* (Dah: the sends placed in the chain: taken there) */
            c = tp & 1u ? 0 : c;
            d = tp & 2u ? 0 : d;
            r = tp & 4u ? 0 : r;
        }
        xmax = c > d ? c : d;
        xmax = (c | d | r) ? 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1) : 0;   /* sends: loud chords at a high LEVEL */
        if (!(c | d | r))                               /* (Dah) no send: the dry sums only, no clamp, no tests */
            for (i = 0; i < n; i++) {
                int32_t x = gain12(b[i], lvl), a = x < 0 ? -x : x;
                if (a > pk)
                    pk = a;
                SM(l)[i] += (x * gl) >> 12;
                SM(r)[i] += (x * gr) >> 12;
            }
        else
        for (i = 0; i < n; i++) {
            int32_t x = gain12(b[i], lvl), a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                SM(c)[i] += mulq15(xs, c);
            if (d)
                SM(d)[i] += mulq15(xs, d);
            if (r)
                SM(v)[i] += mulq15(xs, r);
            SM(l)[i] += (x * gl) >> 12;
            SM(r)[i] += (x * gr) >> 12;
        }
        t->peak = pk;
    }
    if (pf.thr)
        perf_throw(t, b, SM(d), SM(v), n);              /* perform.c: REV / ECHO THROW (1.5.1), the sends towards full */
}

/* the HOME oscilloscope (ui_graph.c graph_scope): every other sample of the left channel. MENU > DISPLAY > SCOPE (1.2,
 * Discussion #165): OUT (0, the default) what goes out, after MASTER (audio.c audio_block, before the click); MIX the
 * mix before MASTER (and before the FX layer, SPEAKER EQ and the limiter), at the level MASTER at its top gives, so its
 * size does not follow the volume. The click is in neither */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static int16_t ui_tmp[SCOPE_N] __attribute__((section(".pool")));   /* (Dah) the main loop's scratch, a frame's: HOME's
                                                         * scope (ui_graph.c), the EQ's spectrum (ui_graph_eq.c) */
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)                         /* (gain12 at MASTER_FULL is x) */
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
}

/* the master with the FX layer's effects between its level and master_out (perform.c) */
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++) {
        mix_l[i] = gain12(mix_l[i] + wet[i], mg);
        mix_r[i] = gain12(mix_r[i] + wet[i], mg);
    }
    perf_block(mix_l, mix_r, n);
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        if ((l > r ? l : r) > master_pk)
            master_pk = l > r ? l : r;              /* (Dah) MIXER's MASTER meter */
    }
}

/* ---- the second core (hal/fm1_cpu1.h; after Jangada's, github.com/zednaked/jangada, GPL-3.0) renders some of
 * the parts of each block into its own sums (mx[1]) while this core renders the others; then this core adds them in
 * and goes on (the LFOs' blocks, the FX layer, the buses, the master) as with one core. The sums are integers, so the
 * order they add up in changes nothing: the output is bit for bit one core's. A part's render touches its own state
 * only (its track_t with its SPREAD, ENV SYNC and LFO phase, its voices, its SPREAD buffer,
 * its engine's memory) and what nobody writes meanwhile (song, the tables); what parts share is done before the
 * split (events_block: the notes, voice stealing; the FX layer's perf_begin) or after it (the LFOs' S&H draw from the
 * shared generator, part by part: voice.c track_lfo_end). tests/dualcore_test.c checks it, under ThreadSanitizer too.
 * Without a second core (the host, the browser, MENU > 2ND CORE OFF, one that did not answer or stopped) C1_RUN takes
 * nothing and this core renders them all */
#if FELUCCA_CPU2
#ifndef C1_RUN
#define C1_ON() 0                                       /* a second core is answering */
#define C1_RUN(fn, arg) 0                               /* hand it fn(arg): 1 = taken */
#define C1_WAIT() 0                                     /* wait for it: 0 = done */
#endif
#ifndef C1_SPLIT
#define C1_SPLIT() mix_split()
#endif
static uint32_t c1_blocks;                              /* blocks the second core took parts of (console) */

/* a part's block into the sums of sm; with C1_TICKS (the device: TIMER4, either core reads it) its cost is what it
 * took, the whole of it (render, chain, mix), for the next split; else ENG_VCOST's estimate (mix_part) */
static void mix_part_c(track_t *t, uint32_t n, mixsum_t *sm)
{
#ifdef C1_TICKS
    uint32_t t0 = C1_TICKS();
    mix_part(t, n, sm);
    t0 = C1_TICKS() - t0;
    part_cost[(uint32_t)(t - trk) % NTRK] = (uint16_t)(t0 < 65535u ? t0 : 65535u);
#else
    mix_part(t, n, sm);
#endif
}

static void c1_parts(uint32_t arg)                      /* arg: the parts (bit k = part k) | n << 8 */
{
    uint32_t i, n = arg >> 8;
    mixsum_t *sm = &mx[1];
    for (i = 0; i < n; i++)
        sm->l[i] = sm->r[i] = sm->c[i] = sm->d[i] = sm->v[i] = 0;
    for (i = 0; i < trk_count(); i++)                   /* (the project's tracks) */
        if (arg >> i & 1u)
            mix_part_c(&trk[i], n, sm);
}

static void c1_mst(uint32_t n) { mst_chain(1, mix_r, n); }   /* the MASTER chain's right channel */

/* which parts go to the second core: the split of the last block's costs that leaves the busier core the least; none
 * when that saves less than handing them over costs (C1_HAND). Once a half (every fourth block: the costs move
 * slowly; the sound does not depend on it) */
#ifdef C1_TICKS
#define C1_HAND 120u                                    /* (TIMER4 ticks: 5 us) */
#else
#define C1_HAND 40u
#endif
static uint32_t c1_split, c1_age;
#ifdef C1_TICKS
/* (Dah) before a block: the notes that just started are counted in the parts' costs (each a voice of its engine's: the
 * last block's cost knows nothing of them), so the split is right from their first block, not the half after; and when
 * all of it would not fit in the block's time, the quietest tails go now: a beat where every track strikes over the notes
 * before ran late (a click), the overload shed coming two halves too late. VT: a voice's cost, TIMER4 ticks a block, both
 * cores running (the console's bench, x 1.2). mix_rest: what a block takes besides its parts */
#define MIX_FIT (24000000u / 1000u * CTL * 1000u / 44118u * 115u / 100u)   /* (over it: a half ahead takes the rest, audio.c) */
static const uint16_t VT[NENGINES] = {500, 840, 465, 325, 495, 900, 775, 705, 480, 1380, 840, 535, 840,
#if FELUCCA_SLICE
                                      500,
#endif
#if FELUCCA_GROWL
                                      600
#endif
};
static uint8_t mix_nv[NTRK];                            /* the voices each part's cost was measured with */
static uint16_t mix_rest;
static uint32_t mix_pt;                                 /* this block's parts, both cores done: ticks (audio.c) */
static uint32_t mix_lo;                                 /* the busier core's share, as the split leaves it */
static uint32_t mix_split(void);
static uint32_t mix_busy(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active;
    return n;
}
static __attribute__((noinline)) uint32_t mix_plan(void)
{
    uint32_t i, j, k, m, chg = 0;
    for (i = 0; i < trk_count(); i++) {
        uint32_t n = mix_busy(&trk[i]);
        if (n > mix_nv[i])
            part_cost[i] = (uint16_t)(part_cost[i] + (n - mix_nv[i]) * VT[trk[i].engine % NENGINES]);
        chg |= n > mix_nv[i];
        mix_nv[i] = (uint8_t)n;
    }
    if (chg)
        c1_age = 0;
    m = mix_split();
    for (k = 0; chg && k < 12u && mix_lo + mix_rest > MIX_FIT; k++) {
        voice_t *best = 0;
        int32_t lv = 12000;                             /* (a tail louder than that stays: heard going) */
        for (i = 0, j = 0; i < NPART * NVOICE; i++) {
            voice_t *v = &trk[i / NVOICE].v[i % NVOICE];
            if (v->active && !v->gate && v->stage == 3u && !ENGINES[trk[i / NVOICE].engine]->oneshot && v->env_out < lv)
                best = v, lv = v->env_out, j = i / NVOICE;
        }
        if (!best)
            break;
        voice_kill(best);
        i = VT[trk[j].engine % NENGINES];
        part_cost[j] = (uint16_t)(part_cost[j] > i ? part_cost[j] - i : 0u);
        c1_age = 0;
        m = mix_split();
    }
    return m;
}
#undef C1_SPLIT
#define C1_SPLIT() mix_plan()
#define MIX_LO(x) (mix_lo = (x))
#else
#define MIX_LO(x) ((void)0)
#endif
static uint32_t mix_split(void)
{
    uint32_t m, i, best = 0, all = 0, lo, a = 0, g = 0;
    if (c1_age++ & 3u)
        return c1_split;
    for (i = trk_count(); i < NPART; i++)
        part_cost[i] = 0;                               /* (past the project's tracks: nothing to render) */
    for (i = 0; i < NPART; i++)
        all += part_cost[i];
    lo = all;
    MIX_LO(all);
    if (all <= C1_HAND)                                 /* (nothing to gain) */
        return c1_split = 0;
    for (m = 1; m < (1u << NPART); m++) {               /* every split in Gray code order: one part in or
                                                         * out a step, its cost added or taken off (8 parts: 255 steps,
                                                         * not 255 x 8) */
        uint32_t b = 1u << __builtin_ctz(m), w;
        g ^= b;
        a = g & b ? a + part_cost[__builtin_ctz(m)] : a - part_cost[__builtin_ctz(m)];
        if (g == (1u << NPART) - 1u)
            continue;                                   /* (all on the second core: never) */
        w = (a > all - a ? a : all - a) + C1_HAND;
        if (w < lo) {
            lo = w;
            best = g;
        }
    }
    MIX_LO(lo);
    return c1_split = best;
}
#endif

/* the mix and the returns the same value all through the block, each DC blocker settled on it (it gives 0, the
 * steps' remainders hold with 0 in), no LOWCUT nor BASS+: master_out would give 0 and stay as it
 * is. 1: so */
static __attribute__((noinline)) int out_still(uint32_t n, int32_t mg)
{
    uint32_t i;
    int32_t l = mix_l[0] + wet[0], r = mix_r[0] + wet[0], a;
    a = dc_l - (gain12(l, mg) << 6) | (dc_r - (gain12(r, mg) << 6));
    if (fx_lowcut)
        return 0;                                       /* (LOWCUT, BASS+: their states not checked, run) */
    for (i = 1; i < n && !a; i++)
        a = (mix_l[i] + wet[i] - l) | (mix_r[i] + wet[i] - r);
    return !a;
}

static void mix_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    int perf;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
    events_block(n);
    perf = perf_begin(n);                               /* the FX hold layer at work (perform.c) */
    PRF_LAP(PRF_EV);
#if FELUCCA_CPU2
    uint32_t m = C1_ON() ? C1_SPLIT() & ((1u << NPART) - 1u) : 0u;
    if (m && !C1_RUN(c1_parts, m | n << 8))
        m = 0;
    c1_blocks += m != 0;
#ifdef C1_TICKS
    mix_pt = C1_TICKS();
#endif
    for (i = 0; i < trk_count(); i++)                   /* (the project's tracks only) */
        if (!(m >> i & 1u)) {
            mix_part_c(&trk[i], n, &mx[0]);
            PRF_LAP(PRF_F + i);
        }
    if (m) {
        const mixsum_t *sm = &mx[1];
        if (C1_WAIT())                                  /* it stopped answering (held from now on): its parts here */
            c1_parts(m | n << 8);
        for (i = 0; i < n; i++) {
            mix_l[i] += sm->l[i];
            mix_r[i] += sm->r[i];
            send_c[i] += sm->c[i];
            send_d[i] += sm->d[i];
            send_r[i] += sm->v[i];
        }
    }
#ifdef C1_TICKS
    mix_pt = C1_TICKS() - mix_pt;
#endif
    for (i = 0; i < NPART; i++)                         /* the LFOs' blocks, part by part (voice.c) */
        track_lfo_end(&trk[i]);
#else
    for (i = 0; i < trk_count(); i++) {                 /* (one core: as 1.6; Dah: the project's tracks) */
        mix_part(&trk[i], n);
        PRF_LAP(PRF_F + i);
    }
#endif
    PRF_LAP(PRF_EV);
    duck_hit = 0;                                       /* (this block's DUCK triggers taken) */
    if (perf)
        perf_pre(mix_l, mix_r, send_d, send_r, n);
    fx_buses(send_c, send_d, send_r, wet, n);
    if (hl.side)
        rev_side_mix(mix_l, mix_r, n);                  /* HALL: stereo */
    PRF_LAP(PRF_BUS);
    if (mst_on()) {                                     /* (Dah) the MASTER's chain: the whole mix, its returns too */
        for (i = 0; i < n; i++) {
            mix_l[i] += wet[i];
            mix_r[i] += wet[i];
            wet[i] = 0;
        }
#if FELUCCA_CPU2
        {
            uint32_t c1 = C1_ON() && C1_RUN(c1_mst, n);   /* (the right on the second core meanwhile) */
            mst_chain(0, mix_l, n);
            if (!c1 || C1_WAIT())
                c1_mst(n);                              /* (none, or it stopped answering: here) */
        }
#else
        mst_chain(0, mix_l, n);
        mst_chain(1, mix_r, n);
#endif
        if (song.g[G_MCOMP] > 0)
            comp_master(mix_l, mix_r, n, (uint32_t)song.g[G_MCOMP], (uint32_t)clamp(song.g[G_MREL], 0, 127),
                        mtrk.p[P_IA], mtrk.p[P_IB]);   /* (IN, OUT: mtrk's P_IA P_IB) */
        else
            cmp_master.gr = 0;
    } else
        cmp_master.gr = 0;
    PRF_LAP(PRF_MST);
    if (eq_watch == NTRK + 1u)
        mst_tap(mix_l, mix_r, wet, n);
    if (dv_watch)
        dv_push();                                      /* (Dah: an effect's page: its picture) */
    if (scope_mix)
        scope_take_mix(n);
    if (perf) {
        perf_master(out, n);
        return;
    }
    if (FX_SKIP && out_still(n, mg)) {                             /* (the output's states at rest: 0 out) */
        for (i = 0; i < 2u * n; i++)
            out[i] = 0;
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t l = gain12(mix_l[i] + wet[i], mg);
        int32_t r = gain12(mix_r[i] + wet[i], mg);
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        if ((l > r ? l : r) > master_pk)
            master_pk = l > r ? l : r;              /* (Dah) MIXER's MASTER meter */
    }
}
