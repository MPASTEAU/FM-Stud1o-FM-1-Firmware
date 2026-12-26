/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* I2S output (ALNK0 -> external codec) and the
 * audio ISR: per half buffer, blocks of CTL samples: mix_block (fx.c: events ->
 * each synth part -> dist -> level / pan -> sends -> buses -> master) -> USB audio (uac_tap) -> the metronome's
 * click (click.c, the DAC only) -> 24-bit stereo. */
/* registers: hal/fm1_audio.h */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define DAC_TICKS 544u            /* TIMER4 ticks per I2S frame (24 MHz / 44,117.6 Hz) */
#define CPU_AVG (4096u / HALF_FRAMES)   /* halves the load meter averages: ~93 ms whatever the half */
#define OUT_SHIFT 7               /* Q15 -> 24-bit, -6 dBFS ceiling (M0f ran clean at -18 dBFS) */

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));
/* (Dah) a half rendered ahead: the ISR first hands it to the DMA, then renders the next one here. A step where every track
 * strikes runs code gone from the flash's cache (up to 0.8 ms of misses: a half took 3.4 ms of its 2.9 now and then, a
 * click); now it may take up to twice its time and the DMA still gets its half: the ones after catch up. 2.9 ms more
 * latency (a key: ~7 ms in all). In the RAM the RAM-run debug kept (app.ld XRAM) */
static int32_t ahead[HALF_WORDS]
#ifndef __MACH__
    __attribute__((section(".xram"), aligned(4)))
#endif
    ;

/* diagnostics, kept across resets and UBOOT entry: read with `fm1t memr` */
#define DBG_MAGIC 0x44424731u                       /* "DBG1" */
struct felucca_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;           /* where the main loop is (breadcrumbs) */
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;   /* as found at boot */
} felucca_dbg __attribute__((section(".noinit")));
static volatile uint32_t audio_halves, audio_max_us;
static volatile uint32_t t5_nested_ticks;              /* TIMER4 ticks TIMER5 spent nested in this ISR (main.c) */
static uint32_t audio_cpu_rem;                         /* keep the fractional IIR step: no low-load bias */

static void audio_block(int32_t *out, uint32_t n)       /* mix (fx.c), then Q15 -> 24 bit */
{
    uint32_t i;
    mix_block(out, n);
#if FELUCCA_UAC
    uac_tap(out, n);                                    /* the USB audio input: the same master output */
#endif
    if (fx_usb_fixed)                                   /* USB LEVEL FIXED: USB took the full level, the DAC */
        usb_fixed_dac(out, n);                          /* (speaker, headphones) gets MASTER's (fx.c) */
    if (!scope_mix)                                     /* the HOME scope (SCOPE OUT): the music, before the click */
        for (i = 1; i < n; i += 2u)                     /* (MIX: fx.c mix_block took it) */
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)out[2u * i];
    click_render(out, n);                               /* the metronome (click.c): the DAC only, not USB */
    for (i = 0; i < n; i++) {
        out[2u * i] *= 1 << OUT_SHIFT;
        out[2u * i + 1u] *= 1 << OUT_SHIFT;
    }
    PRF_LAP(PRF_OUT);
}

#if FELUCCA_PROF
static __attribute__((noinline)) void prf_half(void)   /* a half's laps into the sums and worsts (fx.c prf_lap) */
{
    uint32_t k;
    prf_halves++;
    for (k = 0; k < PRF_N; k++) {
        prf_sum[k] += prf_cur[k];
        if (prf_cur[k] > prf_max[k])
            prf_max[k] = prf_cur[k];
        prf_cur[k] = 0;
    }
}
#endif

/* Overload: two halves in a row above 100 % (the render plus TIMER5 nested in it), fade one voice over the
 * next block, and one more each half while it lasts. Keep each part's
 * lowest POLY note and MONO / LEGATO / UNISON lead, as the shared budget does. */
static volatile uint8_t shed_req;
static uint8_t shed_over;                              /* bit k: the half k halves ago was over it */
#define SHED_TICKS ((HALF_FRAMES * 1000000u / FS) * FM1_TICKS_PER_US)   /* a whole half (Dah: 85 % before the one ahead) */
static uint32_t shed_count;

/* end of a half: all = its ticks, TIMER5 nested in it included -> the render alone in us. The deadline sees
 * both; shed after 2 overloaded halves in a row (out of line: keeps the ISR's render loops as they were) */
static __attribute__((noinline)) uint32_t shed_check(uint32_t all)
{
    shed_over = (uint8_t)(shed_over << 1 | (all > SHED_TICKS));
    if ((shed_over & 3u) == 3u)
        shed_req = 1;
    return (all - t5_nested_ticks) / FM1_TICKS_PER_US;
}

static void shed_voice(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && !v->gate && v->stage != 4u && (!best || v->env < best->env))
                best = v;
        }
    if (best) {
        voice_kill(best);
        shed_count++;
        return;
    }
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t), low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && v->gate && v->stage != 4u &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u))) {
                if (!best || v->age < best->age)
                    best = v;
            }
        }
    }
    if (best) {
        voice_kill(best);
        shed_count++;
    }
}

void fm1_alnk0_irq(void)                       /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint8_t p;
    uint32_t t0;
    felucca_dbg.in_audio = 1;                   /* first: TIMER5 nests from here on (main.c) */
    p = fm1_audio_pending();
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us;
        int32_t *o = &abuf[half * HALF_WORDS];
        for (b = 0; b < HALF_WORDS; b++)
            o[b] = ahead[b];
        fm1_audio_ack_half();
        if (fm1_audio_free_half() != half)
            felucca_dbg.late++;                         /* the DMA was there first: more than a half behind */
#ifndef __MACH__
        else {                                          /* .. so far that a half went by without us */
            static uint8_t last;
            if (last == half + 1u)
                felucca_dbg.late++;
            last = (uint8_t)(half + 1u);
        }
#endif
        o = ahead;
        if (shed_req) {
            shed_req = 0;
            shed_voice();
        }
#if FELUCCA_PROF
        prf_t = t0;
#endif
#if FELUCCA_UAC
        uac_render_start();
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL) {
#ifdef FM1_INPUT_LAT
            kb_out_tick = t0 + (2u * HALF_FRAMES + b) * DAC_TICKS;   /* when this block plays (seq.c kb_lat) */
#endif
#if FELUCCA_CPU2 && defined(C1_TICKS)
            {                                       /* (what a block takes besides its parts, its worst lately: mix_plan) */
                uint32_t bt = fm1_ticks();
                audio_block(o + 2u * b, CTL);
                bt = fm1_ticks() - bt;
                bt = bt > mix_pt ? bt - mix_pt : 0u;
                mix_rest = (uint16_t)(bt > mix_rest ? (bt < 60000u ? bt : 60000u) : mix_rest - (mix_rest >> 7));
            }
#else
            audio_block(o + 2u * b, CTL);
#endif
        }
        audio_halves++;
#if FELUCCA_PROF
        prf_half();
#endif
        us = shed_check(fm1_ticks() - t0);
        if (us > audio_max_us)
            audio_max_us = us;
        {
            uint32_t now_q8 = (us * 256u) / (HALF_FRAMES * 1000000u / FS);
            uint32_t load = song.cpu_q8 * (CPU_AVG - 1u) + now_q8 + audio_cpu_rem;
            if (now_q8 > song.cpu_peak_q8)
                song.cpu_peak_q8 = now_q8;              /* (Dah: MENU > INFO's PEAK) */
            song.cpu_q8 = load / CPU_AVG;
            audio_cpu_rem = load % CPU_AVG;
        }
        felucca_dbg.halves++;
        felucca_dbg.last_us = us;
        if (us > felucca_dbg.max_us)
            felucca_dbg.max_us = us;
        felucca_dbg.cpu_q8 = song.cpu_q8;
    }
    felucca_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)                   /* codec and ALNK0 bring-up (fm1_audio.h) */
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = ahead[i % HALF_WORDS] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}
