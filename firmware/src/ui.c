/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Inter Tight, three sizes), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static int project_save(uint32_t slot);
static void panel_setup(void);
static void project_load(uint32_t slot);
static int project_used(uint32_t slot);
static uint32_t chain_prepare(void);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_info(uint32_t slot, char *b, uint16_t *len48, uint32_t *den, uint8_t *n);
static int project_rename(uint32_t slot, const char *name);
static int project_erase(uint32_t slot);
static int project_new(void);                    /* (project.c) */
static uint32_t pfs_list(uint8_t *ids);           /* (projfs.c, the projects) */
static int pfs_there(uint32_t id);
static int pfs_name(uint32_t id, char *b);
static uint32_t pfs_pct(uint32_t id);
static uint32_t pfs_mem_pct(void);
static uint32_t pfs_cur(void);
static int project_open(uint32_t id);
static int project_save_cur(void);
static int pfs_busy(void);
static int project_new_file(void);
static int project_copy(const char *name);
static int project_rename_cur(const char *name);
static int project_delete(uint32_t id);
static void file_enter(void);
static uint32_t proj_wire_gen_ui(void);
static uint32_t ps_num(uint32_t k);              /* (pstore.c, ui_pattern.c) */
static int pt_ready(uint32_t c);
static void pt_enter(void);         /* (project.c: proj_wire_gen, a save / load / open changed something) */
static void project_cur_name(char *b);
static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
#include "favorites.c"
#include "category.c"                   /* sound categories (Discussion #90): PRESETS > LIST */
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in a byte no engine uses (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.factory[15][30])
#define PREF_LATCH 1u                          /* MENU > FX LATCH ON (#40) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
#define PREF_ACCEL 4u                          /* MENU > KNOB ACCEL ON (#52): fast turns of wide values x2..x8 */
#define PREF_USB_FIXED 8u                      /* MENU > USB LEVEL FIXED: USB audio at the full level, MASTER after */
#define PREF_BPM_LOCK 16u                      /* MENU > BPM LOCK ON (#58): SELECT sets the tempo only with GLO held */
#define PREF_LARGE 32u                         /* MENU > LARGE ON (#15, Discussion #80): big knob labels and values
                                                * (ui_draw.c large_kind); clear in every older setting = OFF */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_OFF 128u                  /* MENU > RESTORE LAST OFF (1.2, Discussion #130): no autosave written, none
                                                * restored at power-on (project.c); clear in every older setting = ON */
#define fx_latch ui_prefs
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (1.1, Discussion #131; click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6 (1.2): MENU > SCALE LEDS ON (Discussion #127,
 * ui_input.c scale_leds; 0 in older settings = OFF). Bit 7 (1.5.5, #208): MENU > MIDI > AUTO SELECT ON */
#define ui_rec_prefs (favorites.factory[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS (0x40u << 8)
#define PREF_MIDI_FOLLOW (0x80u << 8)          /* 1.5.5 (#208): MENU > MIDI > AUTO SELECT ON, bit 7 of ui_rec_prefs (0 in
                                                * every older setting = OFF; ui_input.c midi_follow) */
/* 1.2: three more two-valued MENU settings, bits of another byte no engine uses, saved with the settings; 0 in older
 * settings = today's behaviour (append-only, as ui_prefs): bit 0 DISPLAY > SCOPE MIX (Discussion #165, fx.c scope_mix),
 * bit 1 CONTROL > STEP PREVIEW ON (Discussion #169, ui_input.c step_preview), bit 2 CONTROL > CHORD ENTRY ADD (#155,
 * ui_input.c seq_entry). 1.5: bit 3 SYSTEM > HELP ON (Discussion #156, ui_help.c). 1.5.5: bit 4 CONTROL > SELECT PAGE
 * (Discussion #188, ui_input.c: SELECT steps the pages; 0 = BPM, as before); bit 5 MIDI > SCREEN WAKE PANEL (scr_input:
 * only the panel wakes SCREEN OFF, as up to 1.5.1; 0, every older setting, = +MIDI, the default: a note-on too).
 * 1.5.6: bit 6 SELECT's second bit (#84: sel_mode). Bit 7 free */
#define ui_prefs2 (favorites.factory[15][24])
#define PREF_X 0xFF0000u                       /* (menu_items.c MENU_FLAGS: a bit of ui_prefs2, << 16) */
#define PREF_SCOPE_MIX (0x01u << 16)
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_HELP (0x08u << 16)
#define PREF_SEL_PAGE (0x10u << 16)
#define PREF_WAKE_PANEL (0x20u << 16)
#define PREF_SEL_HI (0x40u << 16)
#define PREF_CPU2_ON (0x80u << 16)              /* MENU > SYSTEM > 2ND CORE ON (the default): the second core from the next
                                                 * power-on (main.c); clear = OFF, one core as 1.6 (every older setting:
                                                 * 1.6 never set bit 7). It turns itself OFF when core 1 misreads
                                                 * (hal/fm1_cpu1.h). (The 1.6.1 dual-core beta build had it the other
                                                 * way round, 0 AUTO / 1 OFF) */
/* MENU > CONTROL > SELECT: 0 BPM, 1 PAGE (1.5.5, #188), 2 MODW, 3 VEL (1.5.6, #84: ui_input.c sel_play), bit 4 and bit 6 of
 * ui_prefs2 (0 in every older setting = BPM; 1.5.5's PAGE keeps its bit; firmware before 1.5.6 reads MODW as BPM and
 * VEL as PAGE (its bit 4), before 1.5.5 both as BPM) */
enum { SEL_BPM, SEL_PAGE, SEL_MODW, SEL_VEL, SEL_N };
static uint32_t sel_mode(void) { return ((ui_prefs2 >> 4) & 1u) | ((ui_prefs2 >> 5) & 2u); }
/* 1.3 (Discussions #112, #134): MENU > DISPLAY > HOME, what the HOME page shows under its four cards: 0 SCOPE (the
 * oscilloscope, as before), 1 TRACKS (the four tracks as rows: ui_graph.c draw_home_tracks), 2 LEVELS (1.5, #134: the
 * rows of TRACKS, and KNOB 1..4 the LEVEL of T1..T4 in place of the engine's four: home_param). A byte of its own no
 * engine uses, saved with the settings; 0 in older settings = SCOPE; an unknown value (a later firmware's view) reads as
 * SCOPE and is kept as saved (1.3 / 1.4 read LEVELS so) */
#define ui_home_view (favorites.factory[15][26])
/* 1.5.6 (#212): MENU > DISPLAY > LEDS INV LO / INV HI: INV with the idle LEDs at the steady mid level (ui_input.c
 * ui_leds) instead of lit. The mode stays INV (settings_leds, panel.c: so firmware before 1.5.6 reads plain INV) and
 * this byte no engine uses holds the level: 1 LO, 2 HI; 0 (every older setting) or another value = INV as before.
 * Saved with the settings; read only while LEDS is INV (menu_items.c leds_row) */
#define ui_leds_inv (favorites.factory[15][25])
#define LEDS_INV_LV (ui_leds_inv & 0x03u)            /* (its bits 2..7: REC's) */
#define REC_NOCUE 0x40u                                 /* (Dah) REC's layer > LOOP CUE OFF (seq.c seq_enter; 0: ON) */
#define REC_REPLACE 0x20u                               /* (Dah) REC's layer > REC MODE REPLACE (seq.c rec_note; 0:
                                                         * OVERDUB) */
#define REC_CLKOUT 0x0Cu                                /* (Dah) REC's layer > CLICK OUT: 0 SOUND, 1 VISUAL (the
                                                         * screen flashes), 2 BOTH */
#define REC_LIVECLK 0x10u                               /* (Dah) REC's layer > LIVE CLICK ON: LIVE MODE clicks too */
#define REC_BITS 0xFCu
#define REC_PLAY 0x80u                                  /* (Dah) REC's layer > PLAY ON: arming REC stopped starts the
                                                         * transport (OFF, the default: armed, it waits for PLAY) */
static uint32_t leds_inv(void) { return settings_leds == LEDS_INV && LEDS_INV_LV - 1u < 2u ? LEDS_INV_LV : 0u; }
enum { HV_TRACKS, HV_SCOPE, HV_LEVELS, HV_COUNT };   /* (Dah: TRACKS first, the default) */
/* (Dah) LIVE: HOME's third page (HOME, MIXER, LIVE: home_tap), drawn on HOME's frame (ui.home set): HOME's four knobs,
 * the selected track's LIVE volume and MUTE, its pattern playing; the panel's keys its own (ui_input.c live_keys) */
static uint8_t live_f __attribute__((section(".pool")));   /* (no .bss: its headroom) */
/* (Dah) LIVE MODE: PLAY held 0.7 s turns it on or off (playing too), PLAY started from LIVE turns it on: the keys are
 * LIVE's on every page (ui_input.c live_keys), PLAY blinks */
static uint8_t live_mode __attribute__((section(".pool")));
static uint32_t play_t0 __attribute__((section(".pool")));   /* PLAY's press time (ui_input.c btn_hold) */
static int live_on(void);                            /* (below: ui.home and live_f) */
static int home_tracks(void) { return !live_f && (ui_home_view == HV_TRACKS || ui_home_view == HV_LEVELS); }
static int home_levels(void) { return !live_f && ui_home_view == HV_LEVELS; }
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    if (f == RP_COUNTIN)                                /* (Dah) NOTE the default, stored as 0 (OFF 1, ON 2) */
        return v == 0u ? 2u : v == 1u ? 0u : 1u;
    return v == 0u ? 1u : v == 1u ? 0u : v;             /* (LEVEL: LOW MID HIGH, MID stored as 0; Dah: CLICK REC the
                                                         * same way, stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_out = (uint8_t)(live_mode && !(ui_leds_inv & REC_LIVECLK) ? 0u : ((ui_leds_inv & REC_CLKOUT) >> 2) + 1u);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)(rp_get(RP_COUNTIN) == 1u);
    cin_wait = (uint8_t)(rp_get(RP_COUNTIN) == 2u);
    loop_cue = !(ui_leds_inv & REC_NOCUE);
    rec_replace = (ui_leds_inv & REC_REPLACE) != 0u;
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_COUNTIN ? (v == 2u ? 0u : v == 0u ? 1u : 2u) : v == 1u ? 0u : v == 0u ? 1u : v % 3u;   /* (the
                                                         * default, 1, stored as 0; COUNT-IN's, NOTE) */
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* MENU > STYLE (ui_menu.c): ST_FLAT ST_LINE (gfx.c) in another byte no engine uses, saved with the settings;
 * 0 in older ones = FLAT; 2, the retired PIXEL (1.0.1), reads as LINE; anything else unknown as FLAT (settings_persist.c). gfx.c draws from its copy, ux.style
 * (ui_draw.c style_apply) */
#define ui_style (favorites.factory[15][29])
static void draw_gaps(uint32_t y, uint32_t h);        /* (ui_draw.c) */

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME)   /* the knob just turned: accent */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..24, four cards 28..72 (57 px at x 3 + 59 c),
 * the panel 76..198 (a SURF area; the graphs live in it), footer 202..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28                    /* the cards */
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
#define Y_GRAPH 76                    /* the panel */
#define H_GRAPH 122
#define Y_FOOT 202
#define H_FOOT 38
/* MENU > LARGE (large_kind below): on the value pages the cards are tall (28..132) and the panel a strip
 * (136..198); elsewhere (lists, rolls, layers) the layout above, its card labels in M */
#define LG_CARD_H 104
#define LG_Y_GRAPH 136
#define LG_H_GRAPH 62

static struct {
    uint8_t home;
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t lane;                /* SEQ > STEP on a DRUM track (the grid): the lane the keys and KNOB 3 / 4 edit */
    uint8_t auto_id, auto_trk;   /* (Dah) STEP's automation lane: the parameter (+ 1, 0 none picked) and its track */
    uint8_t plk_lane, plk_trk;   /* .. the grid: the lane and the track of the hits plk_rm takes away */
    uint64_t plk_rm, plk_acc;    /* .. the grid's step keys pressed on a hit (bit = step): it goes when the key is let
                                  * go, unless the key was held for a lock (its accent: plk_acc) */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about + credits, 3 info (1.2) (HOME held) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[5];         /* MENU: the row last picked in each tab, from its first (ALGORITHM comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t help_t;              /* 1.5, MENU > HELP ON: frames the page's hint stays in the footer (ui_help.c) */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint8_t fl_del;              /* SAVE > FILE: KNOB 2 turned on past NEW, DELETE picked */
    uint8_t fsel;                /* SAVE > FILE: the project picked, its id */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t save_t0;           /* SAVE press time (btn_hold) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    uint8_t song_row;            /* SONG: the section selected, count selects + ADD */
    uint8_t song_trk;            /* SONG: the lane (track) selected, 0..NTRK-1; NTRK: SEC, the whole section (its CUT) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint8_t lock;                /* #83: the layer locked open by a double tap (LAYER_*), 0 = none (ui_layer.c) */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[24];
    char msg2[24];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][32];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    int16_t roll_bpm;            /* the BPM last drawn */
    struct {                     /* MIDI LEARN (midi_learn.c; here, not loose globals: the audio ISR's data keeps its
                                  * layout and its cost, tests/target_budget.py) */
        uint8_t on;              /* MIDI LEARN is on */
        uint8_t pick, trk, id;   /* a parameter picked (1): its track and P_* id */
        volatile uint8_t io[2];  /* midi_control.c ml_arm, ml_heard */
    } ml;
    volatile uint8_t mpc[NTRK];  /* MIDI Program Change per track, 0x80 | program, 0 none (midi_control.c mpc_io: here
                                  * for the same reason as ml.io; midi_pc_poll) */
} ui;
static int live_on(void) { return ui.home && live_f; }

enum { CF_NONE, CF_OVR_PROJ, CF_OVR_USER,
       CF_DEL_ROW, CF_INIT_SOUND, CF_CLEAR_PAT, CF_ERASE_USER, CF_ERASE_PROJ, CF_CLEAN_SOUND,
       CF_NEW_PROJ, CF_OPEN_ARCH, CF_DEL_ARCH, CF_OVR_ARCH, CF_ADD_TRACK, CF_DEL_PAT, CF_NEW_PAT, CF_ADD_FX, CF_PICK_FX, CF_LOAD_USER, CF_DEL_TRK, CF_NEW_FROM, CF_FACTORY, CF_CLR_LANE };   /* (+ a track) */   /* (SAVE > FILE's NEW OPEN DELETE SAVE) */
                                  /* ui.confirm: TOOLS' clears; SAVE over a used slot;
                                   * USER ERASE; PROJECT ERASE (1.5.5, #199); CLEAN INIT (1.5.5, #190) */

/* MENU > DISPLAY > SCREEN OFF (1.1.5): after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default since 1.1.5.1), 5, 15, 30, 60 minutes, kept in a byte no engine uses, saved
 * with the settings (SCR_CODE). 1.1.5 stored value ^ 3, 0 (its default and every older setting) being 30 MIN; 1.1.5.1
 * reads that 0 as NEVER (the new default: the panel went dark for good on 1.1.5, see lcd.c lcd_power) and keeps the
 * other codes, 30 MIN now 4. Unknown codes read as NEVER.
 * Input is the panel's: a button or key held or pressed, a knob turned (not the editor or MASTER, an analogue pot);
 * 1.5.5: with MENU > MIDI > SCREEN WAKE +MIDI (the default; PANEL: the panel only, as before) a MIDI IN note-on too,
 * USB or TRS, on any channel that plays a track (seq.c midi_seen: the ISR only sets its bit), not clock, CC or SysEx.
 * The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no value, until everything
 * is let go and the knobs rest for SCR_EAT_MS; a MIDI note that wakes it is not: it plays, as every MIDI note does.
 * A dialog, the count-in and the UPDATE MODE countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.factory[15][27])
/* MENU > ANIM IDLE (1.2, Discussion #135; menu_items.c, ui_input.c idle_leds): bit 0, the LEDs' idle animation, in a
 * byte no engine uses, kept with the settings; 0 in every older setting = off. The other bits: 0 (room for a delay) */
#define ui_idle (favorites.factory[15][10])
#define SCR_DEF 0u                                     /* NEVER (1.1.5.1; 1.1.5: 30 MIN) */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (1.1.5: 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: 1.1.5's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
static uint8_t mf_seen;          /* 1.5.5 (#208): the MIDI IN notes of this pass (seq.c midi_seen, taken at every pass's
                                  * start: ui_input.c midi_take), bit per track; AUTO SELECT's (midi_follow) */
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (mf_seen && !(ui_prefs2 & (PREF_WAKE_PANEL >> 16))) {     /* +MIDI: a note-on since the last pass keeps it on,
                                                                 * wakes it; nothing swallowed (the note has played) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scrn.st = SCR_WAKE;
    }
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui.force = 1;
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
static const page_t *cur_page(void) { return page_over ? page_over : &PAGES[ui.page]; }

/* MENU > LARGE (#15, Discussion #80: what KNOB 1..4 do, in bigger type). Per page type:
 *   LK_TALL  HOME and the value pages (EDIT ENV LFO MOD FX SLICER SCL CHORD ARP VOICE, MIXER, CLOCK,
 *            TOOLS): tall cards (a K1..K4 keycap, the icon, the label in M, the value in L,
 *            in M or S when L is too wide or lacks a glyph for any value of the knob (#251: one size per knob,
 *            ui_draw.c span_face), the unit under it, the gauge), the panel a strip: HOME's
 *            scope, ENV's ADSR, LFO's wave, MIXER's four tracks (name, state, meter) small; the
 *            page's title and number in L on the others (their charts cannot be read that small);
 *   LK_LABEL the list and graph pages (PRESETS, USER, PROJECT, SONG, the piano roll and the drum grid,
 *            AUTOMATION, SLICES), HOME with MENU > HOME TRACKS (1.3) and the quick layers' maps: the layout as it
 *            is, the card labels in M;
 *   LK_OFF   LARGE off; the menu (its own LARGE: ui_menu.c), the dialogs and NAME keep their own layout in every case. */
enum { LK_OFF, LK_LABEL, LK_TALL };
static uint32_t large_kind(void)
{
    uint32_t g;
    if (!(ui_prefs & PREF_LARGE))
        return LK_OFF;
    if (ui.layer || ui.menu)                            /* (Dah: the menus: HOME's look, their rows in M) */
        return LK_LABEL;
    if (ui.home)                                        /* (HOME > TRACKS: its rows need the panel, the cards as on */
        return home_tracks() ? LK_LABEL : LK_TALL;      /* a list page; the rows' names in M: draw_home_tracks) */
    g = cur_page()->graph;
    return g == GR_FILE || g == GR_PATTERN || g == GR_USER || g == GR_SONG || g == GR_ROLL ||
           g == GR_SLICES || g == GR_EVENTS || (g >= GR_DLANE && g <= GR_DSYN5) ? LK_LABEL : LK_TALL;
}
/* the geometry of the page shown: the cards' height, the panel's top and height */
static int name_on(void);
#define home_bare() (ui.menu || ui.layer || (!name_on() && large_kind() != LK_TALL))   /* (Dah: every menu
                                                         * (MENU, the held layers) in HOME's look, LARGE or not) */   /* (Dah: HOME's
                                                         * look, the FX pages too) */   /* (Dah) HOME: no footer, the panel down to the screen's foot,
                                                         * its cards knobs (HOME_CARD_H) */
#define HOME_CARD_H 40
#define HOME_HEAD_H 18                                  /* (Dah) HOME's header: one size of text, lower */
static uint32_t head_h(void) { return home_bare() ? HOME_HEAD_H : H_HEAD; }
static uint32_t card_y(void) { return home_bare() ? HOME_HEAD_H + 3u : Y_LABEL; }
static uint32_t card_h(void) { return large_kind() == LK_TALL ? LG_CARD_H : home_bare() ? HOME_CARD_H : CARD_H; }
static uint32_t graph_y(void) { return large_kind() == LK_TALL ? LG_Y_GRAPH : home_bare() ? card_y() + HOME_CARD_H + 4u : Y_GRAPH; }
/* (Dah) the footer's first row has nothing to show (no OCT+ hint, MIDI LEARN line, DRUM grid page, STEP's lane, no
 * layer, NAME or menu over it): the panel takes its rows, FOOT_GAIN more (graph_h); the footer keeps its second */
#define FOOT_GAIN 18u
static int foot_free(void);
#define HOME_FOOT_H 17                                  /* (Dah) HOME's footer: its shortcuts, the sound's name */
#define H_GRAPH_BARE (240u - HOME_FOOT_H - graph_y() - 2u)
static uint32_t graph_h(void)
{
    return large_kind() == LK_TALL ? LG_H_GRAPH : home_bare() ? H_GRAPH_BARE : foot_free() ? H_GRAPH + FOOT_GAIN : H_GRAPH;
}
/* (Dah) the list pages' rows: as many as the panel holds (17 px a row), an odd count (the one picked in the middle) */
static uint32_t list_n(void)
{
    int32_t n = ((int32_t)graph_h() - 6) / 17;
    n = n < 7 ? 7 : n > 11 ? 11 : n;
    return (uint32_t)(n | 1);
}
static int large_face_has(const char *s)                /* every glyph of s in the sparse L face */
{
    for (; *s; s++)
        if (glyph_at(&AF_L, fold(&AF_L, (uint8_t)*s)) < 0)
            return 0;
    return 1;
}
static int32_t ink_w(const aafont_t *f, const char *s)
{
    int32_t b[4];
    text_ink(f, s, b);
    return b[2] > b[0] ? b[2] - b[0] : 0;
}

/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_FX, LAYER_GLO, LAYER_SCL, LAYER_EDIT, LAYER_SEQ, LAYER_REC, LAYER_N };
static void draw_layer(void);
static const char *layer_head(void);
static int layer_locked(void);
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

/* FM operator pages belong to DIGITAL; they never appear on other instruments (without FELUCCA_FM4: never). SLICES:
 * a SLICE track's (ui_slice.c); LANES / LANES 2 a DRUM track's (its lane levels); FILTER an ANALOG track's; OPERATOR, OP ENV, OPERATOR 2 an FM6
 * track's (its patch's operators, ui_fm6op.c) */
static int fx_unit_on(const track_t *t, uint32_t u);    /* ui_graph_fx.c */
static int page_visible(uint32_t i)
{
    if (PAGES[i].fam == FAM_FX && PAGES[i].scope == SC_TRACK) {   /* (Dah) an effect's page:
                                                         * while it is in the chain (CHAIN adds it) */
        uint32_t id = PAGES[i].id[0];
        if (str_eq(PAGES[i].title, "DIST")) return fx_unit_on(fx_tsel(), 0);
        if (id == P_ITYPE || id == P_IMIX) return fx_unit_on(fx_tsel(), 1);
        if (id == P_SLCR) return fx_unit_on(fx_tsel(), 2);
        if (id == P_EQLO) return fx_unit_on(fx_tsel(), 3);
        if (id == P_DKSRC) return fx_unit_on(fx_tsel(), 4);
        if (str_eq(PAGES[i].title, "COMP")) return fx_unit_on(fx_tsel(), 8);
    }
    if (PAGES[i].fam == FAM_FX && PAGES[i].scope == SC_GLOBAL && PAGES[i].id[0] == G_DMIX)
        return 0;                                       /* (Dah: DELAY 2's MIX: the MASTER's DELAY's fourth knob) */
    if (PAGES[i].fam == FAM_FX && PAGES[i].scope == SC_GLOBAL) {   /* (Dah) CHORUS DELAY REVERB: the same */
        uint32_t id = PAGES[i].id[0];
        return fx_unit_on(fx_tsel(), id == (PS_TRK | P_CHOR) ? 5u : id == (PS_TRK | P_REV) ? 7u : 6u);
    }
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] >= P_LN0 && PAGES[i].id[0] <= P_LN7)
        return TSEL->eng_req % NENGINES == ENGI_DRUM;
    if (PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] == P_VOICE)   /* (Dah) VOICE: VCE GLIDE GLMOD PRIO, nothing a DRUM kit
                                                         * reads (always POLY, no glide: voice.c trk_vmode) */
        return !ENGINES[TSEL->eng_req % NENGINES]->oneshot;
    if (PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] == P_SPRD)   /* (Dah) VOICE 3: SPREAD, POLY and UNISON's (fx.c) */
        return ui_vmode(TSEL) == V_POLY || ui_vmode(TSEL) == V_UNISON;
    if (PAGES[i].fam == FAM_ENV && PAGES[i].id[0] == P_ED_FLT)   /* (Dah) ENV DEST: nothing for a kit, FM6 (params.c
                                                         * env_unused; ENV itself shows why) */
        return !env_unused(TSEL);
    if (PAGES[i].id[0] == P_FTYPE)                    /* FILTER (1.5, #104): ANALOG's */
        return ENGINES[TSEL->eng_req % NENGINES] == &ENG_ANALOG;
    if (PAGES[i].graph >= GR_FMOP && PAGES[i].graph <= GR_FMENV)
        return TSEL->eng_req % NENGINES == ENGI_FM6;
    if (PAGES[i].graph == GR_DLANE || PAGES[i].graph == GR_DLANE2)   /* DESIGN, DESIGN 2: DRUM's lanes (ui_drumlane.c) */
        return TSEL->eng_req % NENGINES == ENGI_DRUM;
    if (PAGES[i].graph >= GR_DSYN && PAGES[i].graph <= GR_DSYN5)      /* SYN TONE .. SYN METAL: the lane picked plays a */
        return TSEL->eng_req % NENGINES == ENGI_DRUM && dl_syn_of(song.sel, ui.lane % NLANE) >= 0;   /* layer set */
#if FELUCCA_SLICE
    if (PAGES[i].graph == GR_SLICES)
        return ENGINES[TSEL->eng_req % NENGINES] == &ENG_SLICE;
#else
    if (PAGES[i].graph == GR_SLICES)
        return 0;
#endif
    return !(PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK &&
             PAGES[i].id[0] <= P_FM4_LEVEL) || (FELUCCA_FM4 && TSEL->eng_req % NENGINES == ENGI_DIGITAL);
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar, right of the transport and the BPM: a + b */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = (uint8_t)(24u + 3u * str_len(ui.msg) / 2u);   /* (Dah: the longer, the longer it stays: ~0.4 s + 25 ms
                                                         * a letter) */
    ui.msg2[0] = 0;
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* (Dah) the layer whose "HOLD [X] QUICK" shows (0 none): HOME's look says what it does, whole (ui_draw.c) */
static uint8_t ly_hint;
static const char *const LY_LONG[7][2] = {{"", ""}, {"HOLD [FX]", "PERFORMANCE EFFECTS ON THE KEYS"},
                                          {"HOLD [GLO]", "TEMPO, SWING, TUNE, CLOCK, TAP"},
                                          {"HOLD [SCL]", "ROOT, SCALE AND CHORD ON THE KEYS"},
                                          {"HOLD [EDIT]", "AN ENGINE ON EACH KEY"},
                                          {"HOLD [SEQ]", "THE SEQUENCE TOOLS ON THE KEYS"},
                                          {"HOLD [REC]", "THE RECORDING SETTINGS"}};
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */
/* a missing sample (ui_input.c sample_notice): NO SAMPLE (SAMPLE NOT FOUND, the SLICES page's, is 4 px too wide
 * for the header's 130 px after the icon) */
#define MSG_NO_SAMPLE MSG_NOFILE "NO SAMPLE"

static int chain_busy(void) { return chain.running || chain.armed; }
/* (Dah) SONG's VIEW (OCT+ opens it: its knobs MOVE ZOOM FOLLOW, ui_input.c): px a bar, the view's left edge when not
 * following (content px), FOLLOW (playing: the playhead held in the middle; on by default), the frame a section was
 * picked last (its block shown a while, then the playhead again) */
#define SG_ZOOM0 24u
static uint8_t mx_master;                               /* (Dah) MIXER: the MASTER picked (SELECT past the last track) */
/* (Dah) LIVE, EDIT's view: its CHORDS (seq.c, ms_loop.c lc) */
static int lc_view(void) { return lc.view && live_on() && !ui.menu; }
/* the key the chords move in, G_MKEY's or (AUTO) guessed from the linked tracks: a track's SCALE and ROOT, else the seven
 * notes that hold the most of what their patterns and holds play, the home note their tonic. Main loop (prog.c lc_poll);
 * a guess stays while they are moved */
static __attribute__((noinline)) void ms_guess(void)
{
    uint32_t key = (uint32_t)clamp(song.g[G_MKEY], 0, 36), k, i, j, pcs = 0, best = 0, h = ms_x.h;
    if (!key && lc.cur && ms_x.mask)
        return;
    for (k = 0; !key && k < NTRK; k++) {
        const track_t *t = &trk[k];
        uint32_t m = scale_mask(t), r = (uint32_t)t->p[P_ROOT] % 12u;
        if (!ms_linked(k))
            continue;
        m = (m << r | m >> (12u - r)) & 0xFFFu;
        for (i = 0; m != 0xFFFu && !key && i < 36u; i++)   /* (from its own root's names) */
            if (ms_mask((i / 12u) * 12u + (i + r) % 12u + 1u) == m)
                key = (i / 12u) * 12u + (i + r) % 12u + 1u;
        for (i = 0; i < (uint32_t)t->p[P_SLEN] && i < NSTEP; i++) {
            const step_t *s = seq_at(t, i);
            for (j = 0; st_kind(s) == ST_NOTE && j < s->n && j < 4u; j++)
                pcs |= 1u << s->note[j] % 12u;
        }
        for (i = 0; sus_any(k) && i < 128u; i++)
            if (sus_bit(SUS_BITS(k), i))
                pcs |= 1u << i % 12u;
        for (i = 0; t->p[P_AMODE] && i < t->nheld && i < 16u; i++)
            pcs |= 1u << t->held[i] % 12u;
    }
    for (i = 0; !key && i < 24u; i++) {
        uint32_t m = ms_mask(i + 1u) & pcs, sc = i % 12u == h ? i < 12u ? 3u : 2u : i < 12u ? 1u : 0u;
        for (; m; m &= m - 1u)
            sc += 4u;
        if (sc > best) {
            best = sc;
            j = i;
        }
        if (i == 23u)
            key = j + 1u;
    }
    if (key != ms_x.key || !ms_x.mask) {
        ms_x.key = (uint8_t)key;
        ms_x.mask = (uint16_t)ms_mask(key);
        if (lc.cur) {
            fm1_irq_off();
            ms_req |= MSR_REDO;
            fm1_irq_on();
        }
    }
}
static track_t *fx_tsel(void) { return mx_master ? &mtrk : TSEL; }   /* (Dah) FX's pages: the track's chain, the MASTER's */
static uint8_t sg_pend, sg_prow;                         /* (Dah) SONG: 1 a section to add before sg_prow, 2 sg_prow to
                                                         * delete; OCT+ does it, OCT- drops it (blinking meanwhile) */
static struct { uint8_t on, nofollow, zoom, run; int32_t at; uint32_t touch, gu; } sgw;   /* (run: the song playing last
                                                         * frame; gu: the GRID, where PLAY starts, 1/48 quarters) */
static uint32_t sg_zoom(void) { return sgw.zoom ? sgw.zoom : SG_ZOOM0; }
/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation or song preparation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || chain_busy() || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}
static void chain_play_ui(void)
{
    uint32_t rc = chain_prepare();
    if (!rc) {
        ui.force = 1;
    } else if (rc >= 3u) {
        char b[8] = "A EMPTY";
        b[0] = (char)('A' + rc - 3u);
        ui_say("PATTERN ", b);
    } else {
        ui_message(rc == 1u ? "ADD A SECTION" : "STOP FIRST");
    }
}


/* parameter locks: the parameter KNOB k locks on a step held, HOME's four (Dah: always, whatever page was shown last), 0xFF = none */
static uint32_t lock_id(uint32_t k)
{
    uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    return id < P_COUNT && motion_param(id) ? id : 0xFFu;
}

static void au_enter(void);
/* 1.5 (Discussion #156): MENU > HELP ON: a page entered (here, go_home) shows its hint in the footer for ~2 s
 * (ui_help.c, ui_draw.c draw_foot) */
#define HELP_FRAMES 160u                       /* (Dah: ~2.5 s, 16 ms a count: ui_draw.c) */
static int help_on(void) { return 0; }   /* (Dah) HELP gone: the flash is full (its hints, ui_help.c, built out; the
                                         * MENU's row hidden; the bit kept: PREF_HELP) */
/* 1.5.5 (#208): a MIDI IN note into track k lights its number cushion for MLIT_MS (the header's for the selected track,
 * HOME TRACKS / LEVELS, the MIXER); midi_lit_ms[k]: fm1_ms | 1 of the last (ui_input.c midi_take), 0 none */
#define MLIT_MS 90u
static uint32_t midi_lit_ms[NTRK];
static int midi_lit(uint32_t k) { return midi_lit_ms[k % NTRK] && (fm1_ms | 1u) - midi_lit_ms[k % NTRK] < MLIT_MS; }
static void help_start(void) { ui.help_t = (uint8_t)(help_on() ? HELP_FRAMES : 0u); }
/* (Dah) a message over HOME's look's knobs on two lines (ui_draw.c cards_msg): the first as ui.msg, the second here */
static const char *cards_b;
static char cards_a[24];
static uint8_t cards_big;                              /* (Dah) the message a confirmation: big (ui_big) */
static void cards_say(const char *a, const char *b)
{
    ui_message(a);
    cards_big = 0;
    str_cpy(cards_a, ui.msg, sizeof cards_a);
    cards_b = b;
    ui.msg_t = (uint8_t)clamp(30 + 3 * (int32_t)(str_len(a) + str_len(b)) / 2, 45, 110);   /* (Dah: by what there is to
                                                         * read: ~0.5 s + 25 ms a letter, ~1.8 s at most) */
}
/* (Dah) a confirmation, BIG: a in the large face (its glyphs: tools/gen_aa_font.py L_CHARS) in a window centred over
 * the page, b (a project's name) under it, ~1 s (ui_draw.c msg_popup); playing: the header's small line, as any */
static char big_b[16] __attribute__((section(".pool")));
static void ui_big(const char *a, const char *b)
{
    str_cpy(big_b, b, sizeof big_b);
    cards_say(a, big_b);
    cards_big = 1;
    ui.msg_t = 60;
}
static void page_entered(void)
{
    const page_t *pg = cur_page();
    if (!ui.home && pg->graph == GR_EVENTS)      /* AUTOMATION: the cursor inside LEN */
        au_enter();
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = pg->graph == GR_USER ? 4u : 0u;     /* the save screen is ready for OCT+ */
    if (pg->graph == GR_PATTERN)
        pt_enter();                                  /* (on the pattern the track plays) */
    if (pg->graph == GR_FILE)
        file_enter();                               /* (on the project open) */
    ui.fl_del = 0;
    help_start();
    ui.force = 1;
}

static int step_on(const step_t *st) { return st_kind(st) == ST_NOTE && (st->n || st->hit); }
/* 1.5.1 (#199): a step whose CHANCE, RATCH or NUDGE is off its default: marked on the roll and the grid (ui_graph.c).
 * Not VEL: every recorded step has one */
static int step_detailed(const step_t *st)
{
    return step_chance_v(st) != 100u || step_ratchet(st) > 1u || step_nudge(st) != 0;
}

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->hit = st->acc = 0;
    st->probability = 0;
}

/* LEN (1.5, Discussions #178, #173): a NOTE step's length on the piano roll is the step and the TIE steps after it
 * (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer: the steps after it
 * become clean TIEs (a REST or an empty step; it stops at the next step holding notes or hits, a REST's kept ones too,
 * which stays, and at LEN);
 * shorter: its last TIEs become RESTs (step_clear). The steps' locks stay. Returns the length it got.
 * (overlaps) Each note its own: the notes starting at the step (none: those going on there), each made that long, the
 * steps after it carrying it on beside what they hold (core.h st_cont; a TIE made explicit where the notes differ). On a
 * POLY track a note goes on over the steps of others (beside them, a chord of 4 at most); it stops at a step starting it
 * again, at hits, at a REST's kept notes. MONO / LEGATO / UNISON (and a kit): at the next step holding notes, as ever */
static const step_t *ui_st(const track_t *t, uint32_t i);   /* (pstore.c: step i of LEN_MAX, page 0 on the track) */
static step_t *ed_st(track_t *t, uint32_t i);
static uint32_t ui_len(const track_t *t) { return (uint32_t)clamp(t->p[P_SLEN], 1, LEN_MAX); }
/* the notes the pattern sounds at step i (as its steps say, chance aside), into q (their number): from the last step
 * before that says them all (a REST, a NOTE step with none going on), on (none in the whole loop: from nothing) */
static uint32_t pat_at(const track_t *t, uint32_t i, uint8_t *q)
{
    uint32_t len = ui_len(t), k, n = 0;
    uint8_t w[4];
    const step_t *s;
    i %= len;
    for (k = 0; k + 1u < len; k++) {
        s = ui_st(t, (i + len - k) % len);
        if (st_kind(s) == ST_REST || (st_kind(s) == ST_NOTE && !st_cont(s)))
            break;
    }
    for (k++; k--;) {
        memcpy(w, q, 4);
        n = pat_after(ui_st(t, (i + len - k) % len), w, n, q);
    }
    return n;
}
/* the notes of NOTE step i a length is about (x, their number): those starting there, else those going on there */
static uint32_t note_mine(const track_t *t, uint32_t i, uint8_t *x)
{
    const step_t *s = ui_st(t, i);
    uint32_t c = st_cont(s), k, n = 0;
    for (k = 0; k < s->n && k < 4u; k++)
        if (!((c >> k) & 1u) || c == (1u << s->n) - 1u)
            x[n++] = s->note[k];
    return n;
}
/* note x sounding at step i: its steps from i on; to (not x): the steps carrying it on after i say `to` now (the note
 * starting at i moved: a TIE carries it by itself) */
static uint32_t note_run(track_t *t, uint32_t i, uint32_t x, uint32_t to)
{
    uint32_t len = ui_len(t), n = 1, k;
    for (; i + n < len; n++) {
        const step_t *s = ui_st(t, i + n);
        if (st_kind(s) == ST_TIE)
            continue;
        for (k = 0; k < s->n && k < 4u && (s->note[k] != x || !((st_cont(s) >> k) & 1u)); k++)
            ;
        if (st_kind(s) != ST_NOTE || k == s->n || k == 4u)
            break;
        if (to != x)
            ed_st(t, i + n)->note[k] = (uint8_t)to;
    }
    return n;
}
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint8_t x[4];
    uint32_t m = note_mine(t, i, x), k, n = 1, r;
    if (!m) {                                       /* (hits only) */
        while (i + n < ui_len(t) && st_kind(ui_st(t, i + n)) == ST_TIE)
            n++;
        return n;
    }
    for (k = 0; k < m; k++)
        n = (r = note_run((track_t *)t, i, x[k], x[k])) > n ? r : n;
    return n;
}
/* note x goes on into step j (on) or no longer (off), q (*qn) the notes sounding before it, then after it: j beside its
 * other notes (a TIE there made explicit, back to a TIE when it is that), the TIE after it made explicit when x came in
 * (it would carry x on). 0: not done (x starts at j, j full) */
static int pat_cont(track_t *t, uint32_t j, uint32_t x, int on, uint8_t *q, uint32_t *qn)
{
    uint32_t len = ui_len(t), np, k, ok = 1;
    uint8_t po[4], w[4];
    step_t *s = ed_st(t, j);
    if (on && (st_kind(s) == ST_REST || (st_kind(s) == ST_NOTE && !s->n && !s->hit)))
        step_clear(s);                              /* (an empty step: a clean one) */
    np = pat_after(s, q, *qn, po);
    st_explicit(s, q, *qn);
    for (k = 0; k < s->n && s->note[k] != x; k++)
        ;
    if (on && ((k < s->n && !((st_cont(s) >> k) & 1u)) || k == 4u))
        ok = 0;
    else if (on) {
        if (k == s->n)
            s->note[s->n++] = (uint8_t)x;
        st_set_cont(s, st_cont(s) | 1u << k);
    } else if (k < s->n && ((st_cont(s) >> k) & 1u))
        st_del(s, k);
    st_canon(s, q, *qn);
    if (st_kind(s) == ST_REST && !s->n && !s->hit)
        step_clear(s);
    memcpy(w, q, 4);
    *qn = pat_after(s, w, *qn, q);
    if (ok && on && j + 1u < len)
        st_hold_off(ed_st(t, j + 1u), po, np);
    return (int)ok;
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = ui_len(t), n = note_len(t, i), k, m, l, j, qn, got = 1;
    uint8_t x[4], q[4], w[4];
    if (!(m = note_mine(t, i, x)) || trk_vmode(t) != V_POLY || drum_track(t)) {   /* (hits only; MONO: as ever) */
        for (; n > want && n > 1u; n--)
            step_clear(ed_st(t, i + n - 1u));
        for (; n < want && i + n < len && !ui_st(t, i + n)->n && !ui_st(t, i + n)->hit; n++) {
            step_t *s = ed_st(t, i + n);
            step_clear(s);
            s->time = ST_TIE;
        }
        return n;
    }
    for (k = 0; k < m; k++) {                       /* each note: from step i on, what sounds (q) along */
        l = note_run(t, i, x[k], x[k]);
        qn = pat_at(t, i, q);
        for (j = i + 1u; j < i + l; j++)
            if (j >= i + want)
                (void)pat_cont(t, j, x[k], 0, q, &qn);
            else {
                memcpy(w, q, 4);
                qn = pat_after(ui_st(t, j), w, qn, q);
            }
        for (l = l < want ? l : want; l < want && i + l < len; l++) {
            const step_t *s = ui_st(t, i + l);
            if (s->hit || (st_kind(s) == ST_REST && s->n) || !pat_cont(t, i + l, x[k], 1, q, &qn))
                break;
        }
        got = l > got ? l : got;
    }
    return got;
}

/* FINE LEN (core.h MOTION_FINE): a note's length in tenths of a step: its steps (note_len), the last one's tenths when
 * it has some (a record of the motion store on it, shared by the notes ending there) */
static uint32_t note_len10(const track_t *t, uint32_t i)
{
    uint32_t n = note_len(t, i), f = fine_at(&motion, trk_index(t), i + n - 1u);
    return f ? (n - 1u) * 10u + f : n * 10u;
}
/* .. set to want (tenths, 1..): its steps (note_set_len), the tenths on the last (none on a whole length; the step it
 * ended on before loses its own). The length it got, in tenths (no room for the record: whole, "AUTOMATION FULL") */
static int notes_end(const track_t *t, uint32_t e)   /* a note (a hit) sounding at step e ends there */
{
    uint32_t len = ui_len(t), qn, k, j;
    uint8_t q[4];
    const step_t *s = ui_st(t, e), *nx;
    step_t c;
    if (e >= len || st_kind(s) == ST_REST || (st_kind(s) == ST_NOTE && !s->n && !s->hit))
        return 0;
    qn = pat_at(t, e, q);
    c = *ui_st(t, (e + 1u) % len);                  /* (a copy: another page read after it would move it) */
    nx = &c;
    if (st_kind(nx) == ST_TIE)
        return 0;
    if (st_kind(s) == ST_NOTE && s->hit)
        return 1;
    for (k = 0; k < qn; k++) {
        for (j = 0; st_kind(nx) == ST_NOTE && j < nx->n && j < 4u && (nx->note[j] != q[k] || !((st_cont(nx) >> j) & 1u)); j++)
            ;
        if (st_kind(nx) != ST_NOTE || j == nx->n || j == 4u)
            return 1;
    }
    return 0;
}
static uint32_t note_set_len10(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t w = (want + 9u) / 10u, n = note_len(t, i), got;
    got = note_set_len(t, i, w ? w : 1u);
    if (i + n - 1u != i + got - 1u && !notes_end(t, i + n - 1u))
        (void)fine_put(t, i + n - 1u, 0);           /* (where it ended: kept for the notes still ending there) */
    if (got != w || !(want % 10u)) {
        (void)fine_put(t, i + got - 1u, 0);
        return got * 10u;
    }
    if (fine_put(t, i + got - 1u, want % 10u))
        return got * 10u;
    return want;
}
/* (main loop, a frame) a FINE LEN no note ends at (page 0's steps, notes_end: an edit took the note away or on) goes: it
 * would shorten the next note to end there */
static void fine_prune(void)
{
    uint32_t i;
    for (i = 0; !chain.running && i < motion.count; i++) {
        const motion_event_t *e = &motion.event[i];
        uint32_t k = MP_TRK(e), s = MP_STEP(e), len;
        if (e->param != MOTION_FINE || s + 1u >= NSTEP)
            continue;
        len = (uint32_t)clamp(trk[k].p[P_SLEN], 1, LEN_MAX);
        if (s >= len || len > NSTEP || notes_end(&trk[k], s))
            continue;                               /* (past LEN: kept for it; long patterns: their own pages, kept) */
        (void)fine_put(&trk[k], s, 0);
        i--;
    }
}

/* ------------------------------------------------------- the DRUM grid --- */
/* SEQ > STEP on a DRUM track is the grid: 8 lanes x the 16 steps of a page. The white keys are the
 * steps of the page shown (a tap toggles the selected lane there), black keys 1..8 select the lane (and play
 * it), black key 9 held is ACC (white keys toggle accents, their LEDs show them), black keys 10 / 11 the page
 * down / up. KNOB 1 STEP, 2 LANE, 3 HIT, 4 ACC edit the cursor step. A sound load never converts the
 * steps: the grid shows a step's notes on their lanes (eng_drum.c step_lanes) and an edit makes the lane its
 * own (grid_own). Live recording on a DRUM track writes hits (seq.c rec_note) */
static int grid_on(void) { return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_ROLL && drum_track(TSEL); }
static int detail_on(void);
/* (Dah) the DRUM grid's keys are its steps while the track is armed (REC); else they play the drums */
static uint32_t grid_write(void) { return grid_on() && (((song.rec >> song.sel) & 1u) || detail_on()); }   /* (DETAIL: they pick the step) */
/* SEQ > DETAIL (1.5.1, Discussion #199; params.c, between STEP and AUTOMATION): a step page as STEP (the cursor, the
 * roll's keys, the grid's lane and page keys), its knobs the cursor step's CHANCE RATCH NUDGE VEL (ui_input.c sd_turn),
 * its panel their lanes (ui_graph.c graph_detail). No state of its own: the page is what says so */
/* (Dah) STEP's automation lane (the footer's first row on the piano roll, ui_draw.c): the parameter it shows and SELECT
 * edits at the cursor: the last one turned on the track's pages or locked from STEP, else its first automated one;
 * 0xFF none */
/* (Dah) the lanes STEP shows: the parameters the track's automation moves (any of them: ENV, ARP, the EQ, ..), the one
 * turned last first, up to 4; their number */
static uint32_t lane_ids(const track_t *t, uint8_t *ids)
{
    uint32_t i, j, n = 0, k = trk_index(t);
    if (ui.auto_id && ui.auto_trk == k && motion_param(ui.auto_id - 1u))
        ids[n++] = (uint8_t)(ui.auto_id - 1u);
    for (i = 0; i < motion.count && n < 4u; i++) {
        uint32_t id = MOTION_ID(&motion.event[i]);
        if (MP_TRK(&motion.event[i]) != k || (motion.event[i].param & MOTION_LOCK) || id >= P_COUNT)
            continue;
        for (j = 0; j < n && ids[j] != id; j++)
            ;
        if (j == n)
            ids[n++] = (uint8_t)id;
    }
    return n;
}
static uint32_t lane_id(const track_t *t)               /* the one SELECT edits: the first; 0xFF none */
{
    uint8_t ids[4];
    return lane_ids(t, ids) ? ids[0] : 0xFFu;
}
/* the value parameter id has at step si on track t as the lane draws it: its lock there, else the automation's last
 * event at or before si (from the loop's end before the first), else the track's own value; *pt: a point there */
static int16_t lane_value(const track_t *t, uint32_t si, uint32_t id, int *pt)
{
    uint32_t i, k = trk_index(t), best = 0, found = 0, last = 0, lfound = 0;
    int16_t v, bv = 0, lv = 0;
    *pt = 0;
    if (motion_lock_get(t, si, id, &v)) {
        *pt = 1;
        return v;
    }
    for (i = 0; i < motion.count; i++) {
        const motion_event_t *e = &motion.event[i];
        uint32_t st = MP_STEP(e);
        if (MP_TRK(e) != k || MOTION_ID(e) != id || (e->param & MOTION_LOCK))
            continue;
        if (st <= si && (!found || st >= best)) best = st, bv = e->value, found = 1;
        if (!lfound || st >= last) last = st, lv = e->value, lfound = 1;
        if (st == si) *pt = 1;
    }
    return found ? bv : lfound ? lv : motion_base_value(t, id);
}
static uint32_t act_cols(void);
static int name_on(void);
static int detail_on(void);
static int foot_free(void)
{
    const page_t *pg = cur_page();
    if (ui.menu || ui.confirm || name_on() || ui.ml.on || large_kind() == LK_TALL)   /* (a layer: not, the panel would jump) */
        return 0;
    if (ui.home)
        return 1;
    if (act_cols() || (pg->graph == GR_ROLL && (drum_track(TSEL) || !detail_on())))   /* (the grid's page line, the lane) */
        return 0;
    return 1;
}
static int detail_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->scope == SC_STEP && str_eq(cur_page()->title, "DETAIL");
}
/* GLO > SONG (1.2): the white keys A B C D (A3 B3 C4 D4, white places 2..5: seq.c song_key) set the selected cell's slot;
 * they do not sound there, the other keys play as anywhere (seq.c keyboard_block: song.grid 3) */
static int song_keys_on(void) { return !ui.home && !ui.menu && !ui.confirm && !ui.layer && cur_page()->graph == GR_SONG; }

/* black key place p (seq.c key_place) held, 0 = not */
static int black_held(uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) && key_place(k) == p)
            return (int)(((fm1_in.notes & ~kb_layer) >> k) & 1u);
    return 0;
}

/* lane l of step s from now on is its hit alone: the step's lane notes become hits (nothing sounds different),
 * a note of another pitch on the lane (a low tom 41) becomes the lane's own */
static void grid_own(step_t *s, uint32_t l)
{
    uint32_t k, j = 0;
    step_to_grid(s);
    for (k = 0; k < s->n; k++)
        if (drum_lane(s->note[k]) == l)
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[j++] = s->note[k];
    for (k = j; k < 4u; k++)
        s->note[k] = 0;
    s->n = (uint8_t)j;
    st_set_cont(s, 0);                           /* (a kit's notes never go on) */
}

/* lane l of step i: on 1, off 0, toggled 2 */
static void grid_hit(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = ed_st(t, i % LEN_MAX);
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_lanes(s) & b);
    if (st_kind(s) != ST_NOTE) {                    /* a REST or a TIE: an empty step (nothing to turn off) */
        if (!on)
            return;
        step_clear(s);
        s->time = ST_NOTE;
    }
    grid_own(s, l % NLANE);
    if (on) {
        s->hit |= (uint8_t)b;
    } else {
        s->hit &= (uint8_t)~b;
        s->acc &= (uint8_t)~b;
        if (!s->n && !s->hit)
            step_clear(s);
    }
}

/* the accent of lane l at step i (on 1, off 0, toggled 2); an accent on an empty lane adds the hit */
static void grid_acc(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = ed_st(t, i % LEN_MAX);
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_accents(s) & b);
    if (on)
        grid_hit(t, i, l, 1);                    /* (the same page: s holds) */
    if (!(step_lanes(s) & b))
        return;
    grid_own(s, l % NLANE);
    if (s->flags & SF_ACCENT) {                  /* a step accent: each hit's own from now on */
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
    s->acc = (uint8_t)(on ? s->acc | b : s->acc & ~b);
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

/* COLOR's value v (the menu, the editor): a built-in palette, or CUSTOM when one is stored */
static void palette_choose(uint32_t v)
{
    if (v >= palette_n())                              /* (CUSTOM with none stored: nothing changes) */
        return;
    if (v >= NPALETTES) {
        ui_cpal_flags |= CPAL_ACTIVE;
    } else {
        ui_cpal_flags &= (uint8_t)~CPAL_ACTIVE;
        settings.palette = v;
    }
    palette_apply();
    ui.force = 1;
}

/* SEQ > STEP / DETAIL follows the play position (1.6, #242, Discussion #238): a melodic pattern longer than the 16
 * steps on the screen shows the bank the playhead is in while the transport plays (ui.bank only: the cursor, the
 * pattern and the saved project are untouched; DRUM's grid keeps its bank, its keys edit what the grid shows). The
 * roll is left alone ("held") from the moment a knob moves the cursor or edits the cursor's step, or step entry has the
 * keys: the bank goes back to the cursor's, so what is being edited stays on the screen. Following starts again after
 * FOLLOW_MS without that, or once the playhead has gone one pass round the pattern, whichever is first. The transport
 * stopped, another track, or the roll left: nothing held any more */
#define FOLLOW_MS 3000u
static struct {
    uint32_t t;                                        /* fm1_ms of the last touch of the cursor's step */
    uint16_t prev, steps;                              /* the playhead at the last poll, the steps it has gone since */
    uint8_t hold;
} follow;

static void follow_hold(void)
{
    follow.hold = 1;
    follow.t = fm1_ms;
    follow.prev = TSEL->seq_idx;
    follow.steps = 0;
    ui.bank = (uint8_t)(ui.cursor / 16u);
}

/* every pass of ui_input() */
static void follow_poll(void)
{
    uint32_t len = (uint32_t)TSEL->p[P_SLEN], want;
    if (!song.playing || ui.home || ui.menu || ui.confirm || cur_page()->graph != GR_ROLL || drum_track(TSEL)) {
        follow.hold = 0;
        return;
    }
    if (len <= 16u)
        return;
    if (ui.entry_open)                                 /* step entry has the keys: stay at the cursor */
        follow_hold();
    if (follow.hold) {
        uint32_t idx = TSEL->seq_idx;
        follow.steps = (uint16_t)(follow.steps + (idx + len - follow.prev) % len);
        follow.prev = (uint16_t)idx;
        if (fm1_ms - follow.t < FOLLOW_MS && follow.steps < len)
            return;
        follow.hold = 0;
    }
    want = TSEL->seq_idx / 16u;
    if (want * 16u < len && want != ui.bank)
        ui.bank = (uint8_t)want;
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* a page button tapped (1.2, Discussion #153: SEQ STEP <-> AUTOMATION, GLO SONG (its only page: GLOBAL became HOME's
 * CLOCK, SYSTEM went to the MENU), SAVE USER -> PRESETS -> PHRASES -> PROJECT -> TOOLS (1.5, #173: PRESETS second; up
 * to 1.4.1 the last; Dah: FILE -> PATTERN -> MY PRESETS); HOME: home_tap). From another
 * family the family's page shown last (SAVE: USER); one that is not the family's any more (a page that moved, as GLOBAL
 * and SYSTEM in 1.2), or not shown for this track, gives the family's first */
static void fx_tap(void);                               /* (Dah: ui_input.c, FX's own way) */
static void open_family(uint32_t fam)
{
    if (fam == FAM_FX) {
        fx_tap();
        return;
    }
    if (!ui.home && cur_page()->fam == fam) {          /* same button again: next page */
        uint32_t n, i = ui.page;
        for (n = 0; n < NPAGES; n++) {
            i = (i + 1u) % NPAGES;
            if (PAGES[i].fam == fam && page_visible(i)) break;
        }
        ui.page = (uint8_t)i;
    } else if (fam == FAM_SAVE || fam == FAM_GLO) {
        uint32_t i;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].graph == (fam == FAM_GLO ? GR_SONG : GR_FILE)) break;   /* (GLO: SONG, then its FX) */
        ui.page = (uint8_t)i;                         /* SAVE enters FILE, the projects (was USER, the sound) */
    } else {
        uint32_t i = ui.fam_last[fam];
        ui.page = (uint8_t)(i && i < NPAGES && PAGES[i].fam == fam && page_visible(i) ? i : page_first(fam));
    }
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
    page_entered();
}

static void go_home(void)
{
    ui.home = 1;
    live_f = 0;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
    help_start();
}

/* HOME tapped (1.2): HOME -> MIXER -> LIVE (Dah) -> HOME; from any
 * other page HOME. HOME's pages are FAM_TRK's, in PAGES order, always from the first (none remembered). Held: the menu
 * (ui_input) */
static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (live_on()) {
        go_home();                                    /* (Dah) LIVE: HOME again */
    } else if (ui.home) {
        ui.fam_last[FAM_TRK] = 0;                     /* (open_family: the family's first, the MIXER) */
        open_family(FAM_TRK);
    } else if (cur_page()->fam == FAM_TRK && i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);                         /* (on HOME's page again: the next one) */
    } else if (cur_page()->fam == FAM_TRK) {
        go_home();                                    /* (Dah) after the MIXER: LIVE */
        live_f = 1;
    } else {
        go_home();
    }
}


/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n || t->step[i].hit)
            return 0;
    return 1;
}

/* A load: a sound load (a factory or user preset, an engine jump, TOOLS INIT, the editor's PRESET / G_ENGSEL /
 * UP_LOAD: LOAD_SOUND) changes the sound only; a pattern load (LOAD_PAT) the steps and the pattern parameters only.
 * A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c motion_sound_loaded);
 * a pattern load drops it all (the steps it was on are gone) */
enum { LOAD_SOUND = 1, LOAD_PAT = 2 };
static uint8_t load_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * felucca_init / project_load raise it, so their loads are all inner ones */
/* the header's slot letter (ui_draw.c head_slot): the PROJECT slot each track's working pattern came from (the last
 * PROJECT load or save: 1..4 = A..D; 0 none: power-on, the editor's restore) and pat_from_sig() of
 * it then: an edit since shows the letter with a mark */
static uint8_t pat_from[NTRK];
static uint32_t pat_from_h[NTRK];
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion held while the sound changes (motion_wait): bit 0 set */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t)      /* (its other pages: their revision) */
{
    return fnv(2166136261u ^ pg_rev[trk_index(t) % NTRK] * 0x9E3779B1u, t->step, sizeof t->step);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = trk_index(t);
    for (uint32_t j = 0; j < motion.count; j++)
        if (MP_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
/* the track's pattern as a song plays it from a slot: the steps, LEN DIV SWING GATE, QUANTIZE, the automation (the
 * editable ones: while a song plays the header shows the section's slot instead) */
static uint32_t pat_from_sig(const track_t *t)
{
    int16_t q = t->p[P_SQNT];
    uint32_t h = fnv(fnv(steps_sig(t), &t->p[P_SLEN], 4u * sizeof t->p[0]), &q, sizeof q);
    return h ^ motion_sig(t);
}
static void pat_from_set(uint32_t slot)             /* every track's pattern is slot's now (1..4), 0 none */
{
    for (uint32_t k = 0; k < NTRK; k++) {
        pat_from[k] = (uint8_t)slot;
        pat_from_h[k] = pat_from_sig(&trk[k]);
    }
}

/* load_begin: a pattern load drops the track's motion (its steps go); a sound load holds it (motion_wait
 * while the sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & LOAD_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = 1u;
    motion_wait(t, 1);
}

/* MOMENTARY (ui_input.c mom_turn: LFO held, the knobs' changes go back when it is let go): the values turned, where
 * they are (a track's p[], song.g[]) and what they were. In the main loop's pool (no .bss) */
#define MOM_N 8u
static struct {
    uint8_t n;                                    /* values held, 0 = none */
    int16_t *vp[MOM_N];
    int16_t v[MOM_N];
} mom __attribute__((section(".pool")));
static void mom_restore(void)                     /* LFO let go: every value back */
{
    while (mom.n) {
        mom.n--;
        *mom.vp[mom.n] = mom.v[mom.n];
    }
}
static void mom_back(const track_t *t)            /* a sound load into t (0: a project): its values back first */
{
    uint32_t i, k = 0;
    for (i = 0; i < mom.n; i++)
        if (!t || (mom.vp[i] >= t->p && mom.vp[i] < t->p + P_COUNT) || (mom.vp[i] >= song.g && mom.vp[i] < song.g + G_COUNT)) {
            *mom.vp[i] = mom.v[i];                /* (a global: back too) */
        } else {
            mom.vp[k] = mom.vp[i];
            mom.v[k++] = mom.v[i];
        }
    mom.n = (uint8_t)k;
}
/* (Dah) track t silent for a change of its sound (voice.c snd_take): waits for the fade, ~4 ms, 12 at most (the audio
 * stopped). Not in the tests nor the browser, whose audio runs in this same loop: at once */
static void snd_cut(track_t *t)
{
    uint32_t me = trk_index(t) + 1u, i, any = 0;
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].active;
    if (!any || snd_trk || (snd_cap && trk[(snd_cap - 1u) % NTRK].xf_on))   /* (none sounding; one still on its way) */
        return;
    snd_cap = 0;
#if defined(__MACH__) || (defined(FELUCCA_WEB) && FELUCCA_WEB)
    fm1_irq_off();
    snd_take(t);
    t->xf = 0;
    for (i = 0; i < NVOICE; i++)
        t->v[i].active = 0;
    snd_trk = (uint8_t)me;
    fm1_irq_on();
#else
    {
        uint32_t t0 = fm1_ticks();
        snd_trk = (uint8_t)me;
        while ((snd_cap != me || t->xf) && fm1_ticks() - t0 < 12000u * FM1_TICKS_PER_US)
            ;
    }
#endif
}
static void snd_back(track_t *t)
{
    if (snd_trk == trk_index(t) + 1u)
        snd_trk = 0;
}
#include "snd_level.c"
static void load_begin(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t);
    if ((what & LOAD_SOUND) && !load_depth)
        snd_cut(t);
    if (what & LOAD_SOUND) {
        mom_back(t);                              /* (MOMENTARY: the sound as it was, then the load) */
        drum_mute[i] = 0;                         /* (1.4.1: the lanes' mutes go with the sound) */
    }
    if (load_depth++)
        return;
    motion_restore(t);
    load_motion_hold(t, what);
}

static void load_end(track_t *t)
{
    if (--load_depth)
        return;
    if ((load_mo & 1u) && !lvl_skip)
        (void)snd_level(t);                       /* (Dah) as loud as the others: its trim */
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        motion_wait(t, 0);
        load_mo = 0;
    }
    motion_rebase(t);
    snd_back(t);
}

static int param_kept(uint32_t i);

static void pg_del(uint32_t k, uint32_t num);
static uint32_t ps_num(uint32_t k);
static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
    pg_del(trk_index(t), ps_num(trk_index(t)));     /* (its other pages) */
}

/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the TRACKS faders), the arpeggiator (ARP, ARP 2),
 * the scale and key map (SCL), the pattern parameters (LEN, DIV, SWING, GATE; 1.2: QUANTIZE) and the SLICER
 * insert, which chops whatever the track plays in time with its sequencer */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}

/* a retired preset kept as an alias, so stored preset numbers stay valid: SAMPLE 1, once TRANH, is PIANO
 * (tools/gen_samples.py SMP_SET_ORIG). It loads as the original; browsing skips it. -> the preset k stands for.
 * (SAMPLE 4, once PERC, is past SMP_NPRESETS: apply_preset_to loads it as DRUM) */
static uint32_t preset_orig(const engine_t *e, uint32_t k)
{
    return e->presets == SMP_PRESET_TABLE && k < SMP_NSETS ? SMP_SET_ORIG[k] : k;
}

/* the presets of engine e that browsing shows before preset k (k = npresets: all of them) */
static uint32_t preset_rank(const engine_t *e, uint32_t k)
{
    uint32_t i, n = 0;
    if (e->presets != SMP_PRESET_TABLE)
        return k;
    for (i = 0; i < k; i++)
        n += preset_orig(e, i) == i;
    return n;
}

#define preset_shown(e) (!eng_fits(song.sel, e) ? 0u : ENGINES[e]->npresets - (ENGINES[e]->presets == SMP_PRESET_TABLE ? SMP_NALIAS : 0u))   /* (none of an engine the track cannot play) */

#if !FELUCCA_FM4
static void set_engine_of(track_t *t, uint32_t ei);
/* DIGITAL (engine 1, retired): a track that holds it anyway plays FM6's first sound (FM Stud1o: no DIGITAL sound to
 * convert, the conversion of 1.0 is gone) */
static void fm4_track(track_t *t) { set_engine_of(t, ENGI_FM6); }
#endif

static void set_engine_of(track_t *t, uint32_t ei);
/* preset pi of the engine the track asked for: the sound only (not the steps, not param_kept) */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i;
#if !FELUCCA_FM4
    if (t->eng_req % NENGINES == ENGI_DIGITAL) {
        fm4_track(t);
        return;
    }
#endif
    if (t->eng_req % NENGINES == ENGI_SAMPLE && pi == SMP_SET_PERC) {   /* SAMPLE preset 4 was PERC (retired, a stored */
        set_engine_of(t, ENGI_DRUM);                  /* number: the editor's PRESET, a favourite): DRUM's kit */
        return;                                       /* (core.h drum_from_perc) */
    }
    load_begin(t, LOAD_SOUND);
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets) {
        load_end(t);
        return;
    }
    pi = preset_orig(e, pi % e->npresets);
    t->preset = (uint8_t)pi;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i))                           /* sounds the same after any edit */
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)e->presets[pi].e[i];
    t->p[P_ATK] = e->presets[pi].env[0];
    t->p[P_DEC] = e->presets[pi].env[1];
    t->p[P_SUS] = e->presets[pi].env[2];
    t->p[P_REL] = e->presets[pi].env[3];
    t->p[P_ED_FLT] = e->presets[pi].fenv;
    t->p[P_VOICE] = e->presets[pi].mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
    {   /* the sends */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++)
            t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
    }
    fm6_track_loaded(t);                              /* FM6: the preset's patch (its SLOT) */
    drum_track_loaded(t);                             /* DRUM: the kit's lanes (DESIGN back to its defaults) */
    load_end(t);
}

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e;
    uint32_t i;
    if (!eng_fits((uint32_t)(t - trk), ei % NENGINES))   /* (PHYS GRAIN: two tracks at a time) */
        ei = 0;
#if !FELUCCA_FM4
    if (ei % NENGINES == ENGI_DIGITAL)               /* DIGITAL (retired): FM6 */
        ei = ENGI_FM6;
#endif
    e = ENGINES[ei % NENGINES];
    load_begin(t, LOAD_SOUND);
    fm1_irq_off();
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0);
    fm1_irq_on();
    load_end(t);
}

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

/* CLEAN INIT (1.5.5, #190): the engine's basic sound, nothing added: E1..E8 at the engine's own defaults (not its first
 * preset's), every other sound value at its default (TP: no FX sends DIST CHO DLY REV, INSERT OFF, no LFO or ENV DEST
 * amounts, the MOD slots off, no GLIDE, POLY), the ENV neutral (ATK 0, SUS 100 %, a short REL; DRUM: its kit's own, so
 * the hits ring as they should); FM6 the init voice (one sine carrier, ALGORITHM 1; SLOT OWN). What INIT keeps stays
 * (param_kept: LEVEL PAN MUTE, ARP, SCL, the sequence, SLICER, the chord keys); the steps stay. INIT
 * itself is unchanged (the engine's defaults and its first preset) */
#define CLEAN_REL 40                                   /* ~18 ms */
static void clean_engine_of(track_t *t)
{
    uint32_t ei = t->eng_req % NENGINES, i;
    const engine_t *e = ENGINES[ei];
#if !FELUCCA_FM4
    if (ei == ENGI_DIGITAL) {                         /* (retired: it becomes FM6, fm4_track) */
        set_engine_of(t, ei);
        return;
    }
#endif
    load_begin(t, LOAD_SOUND);
    set_engine_of(t, ei);                             /* (nested in this load) */
    fm1_irq_off();
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    if (ei == ENGI_DRUM && e->npresets) {
        t->p[P_ATK] = e->presets[0].env[0];
        t->p[P_DEC] = e->presets[0].env[1];
        t->p[P_SUS] = e->presets[0].env[2];
        t->p[P_REL] = e->presets[0].env[3];
    } else {
        t->p[P_ATK] = 0;
        t->p[P_SUS] = TP[P_SUS].max;
        t->p[P_REL] = CLEAN_REL;
    }
    fm1_irq_on();
    if (ei == ENGI_FM6) {                             /* the init voice as the track's own patch (SLOT: OWN) */
        uint8_t v[FP_SIZE + 1u];
        fm6_unpack(FM6_INIT, v);
        fm6_set_patch(trk_index(t), v);
        fm6_adopt(trk_index(t));
    }
    load_end(t);
}
static void clean_engine(void) { clean_engine_of(TSEL); }

/* MIDI Program Change (1.5.1, #179 by renebohne): program n on track t, as the PRESETS list numbers the engine's sounds
 * from 0: its n-th preset, the aliases skipped (preset_orig), loaded as from there (the track's own settings kept).
 * DRUM: its n-th KIT, the retired variants skipped (enum_orig); FM6: its presets (F1..F8),
 * then the voice bank's B1..B32 through SLOT as the knob loads them (fm6_poll; the rest of the sound stays), an empty
 * one ignored. A program past the last is ignored, not wrapped: a number is always the same sound */
static volatile uint8_t *const mpc_io = ui.mpc;
static void midi_pc_load(track_t *t, uint32_t n)
{
    uint32_t e = t->eng_req % NENGINES, k;
    if (e == ENGI_DRUM) {
        const param_desc_t *d = param_desc_of(e, P_E0);
        for (k = (uint32_t)d->min; k <= (uint32_t)d->max && (enum_orig(d, (int32_t)k) != (int32_t)k || n--); k++)
            ;
        if (k <= (uint32_t)d->max)
            t->p[P_E0] = (int16_t)k;
        return;
    }
    if (n >= preset_shown(e)) {
        int32_t s = (int32_t)(FM6_OWN + 1u + n - preset_shown(e));
        if (e == ENGI_FM6 && fm6_bank_slot(s) >= 0 && fm6_slot_ok(s))
            t->p[P_E7] = (int16_t)s;
        return;
    }
    for (k = 0; preset_orig(ENGINES[e], k) != k || n--; k++)   /* the n-th shown preset */
        ;
    apply_preset_to(t, k);
}
static void midi_pc_poll(void)                       /* main loop (ui_input) */
{
    uint32_t k, v;
    for (k = 0; k < NTRK; k++) {
        if (!ui.mpc[k])
            continue;
        fm1_irq_off();                               /* (the ISR may note another meanwhile) */
        v = ui.mpc[k];
        ui.mpc[k] = 0;
        fm1_irq_on();
        midi_pc_load(&trk[k], v & 127u);
        ui.force = 1;
    }
}

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
static void select_engine(uint32_t e)
{
    set_engine(e);
    ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
    ui.force = 1;
}

/* the presets of every engine (in ENGINE_ORDER), then the used user presets, as one list (the PRESETS knob and the
 * PRESETS page browse it) */
static uint32_t preset_all_pos(uint32_t *total)          /* list index of the selected track's preset */
{
    uint32_t n = 0, cur = 0, e, r;
    for (r = 0; r < NENG_SHOWN; r++) {                  /* (engines.c ENGINE_ORDER) */
        const engine_t *en = ENGINES[e = eng_vis(r)];
        if (e == TSEL->eng_req)
            cur = n + preset_rank(en, preset_orig(en, TSEL->preset % (en->npresets ? en->npresets : 1u)));
        n += preset_shown(e);
    }
    if (user_of(TSEL) < UP_SLOTS)
        cur = n + up_rank(user_of(TSEL));
    *total = n + up_count();
    return cur;
}

/* list index n (< total) -> engine, *k its preset; NENGINES = user preset, *k its slot. (Dah) The PRESETS knob's list:
 * every sound (the PRESETS page, its LIST categories and FAV gone) */
static uint32_t preset_all_at(uint32_t n, uint32_t *k)
{
    uint32_t e = 0, i, r;
    for (r = 0; r < NENG_SHOWN && n >= preset_shown(eng_vis(r)); r++)
        n -= preset_shown(eng_vis(r));
    if (r == NENG_SHOWN) {
        *k = up_nth(n);
        return NENGINES;
    }
    e = eng_vis(r);
    for (i = 0; preset_orig(ENGINES[e], i) != i || n--; i++)    /* the n-th shown preset */
        ;
    *k = i;
    return e;
}

/* the category of the sound track t plays: its user preset's, else its factory preset's (the NAME screen's default) */
static uint32_t track_cat(const track_t *t)
{
    uint32_t u = user_of(t);
    return u < UP_SLOTS ? up_cat(u) : preset_cat(t->eng_req % NENGINES, t->preset);
}

/* #197: a settings change made by a knob (MENU's, a project's) is written
 * later, as MENU's are when it closes: a write erases a flash sector with the interrupts off (~40 ms), which stops the
 * LED scan (every LED but one column's goes dark: a flash of the whole panel) and the audio. Written once the view it
 * was made in is left (another page, HOME, a layer opened or let go, the MENU) or after SET_LATER_MS without panel
 * input (ui.c scrn.idle; the autosave's wait), never on every detent; settings_poll still waits for the transport */
#define SET_LATER_MS 10000u
static struct { uint8_t on, page, home, layer; } set_later __attribute__((section(".pool")));   /* (.bss as before) */
static void settings_later(void)
{
    set_later.on = 1;
    set_later.page = ui.page;
    set_later.home = ui.home;
    set_later.layer = ui.layer;
}
static void settings_later_poll(void)                  /* ui_input, every pass */
{
    if (set_later.on && (set_later.page != ui.page || set_later.home != ui.home || set_later.layer != ui.layer ||
                         ui.menu || fm1_ms - scrn.idle >= SET_LATER_MS)) {
        set_later.on = 0;
        settings_save();
    }
}
static void preset_go(uint32_t n)                    /* load list index n into the selected track (the sound only) */
{
    uint32_t k, e = preset_all_at(n, &k);
    if (e == NENGINES) {
        up_load(k);
    } else {
        if (e != TSEL->eng_req)
            select_engine(e);
        apply_preset(k);
    }
    ui.force = 1;
}

/* the EDIT layer's KNOB 2 (ui_layer.c): the selected track's engine only: its factory presets, then the used user presets
 * made with it (slot order). List index of the current sound; *total the length */
static uint32_t eng_list_pos(uint32_t *total)
{
    const engine_t *en = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t e = TSEL->eng_req % NENGINES, np = preset_shown(e), u = user_of(TSEL), k, n = 0;
    uint32_t cur = np ? preset_rank(en, preset_orig(en, TSEL->preset % en->npresets)) : 0u;   /* (#124: the aliases
                                        * skipped, as on PRESETS: SAMPLE 1 loads as 0, so counting it stuck KNOB 2) */
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && up_engine(k) == e) {
            if (k == u)
                cur = np + n;
            n++;
        }
    *total = np + n;
    return cur;
}

static void eng_list_step(int32_t direction)         /* the next / previous sound of the engine (wraps) */
{
    uint32_t total, cur = eng_list_pos(&total), e = TSEL->eng_req % NENGINES, np = preset_shown(e), k, n;
    if (total < 2u)
        return;
    n = (cur + (direction > 0 ? 1u : total - 1u)) % total;
    if (n < np) {
        for (k = 0; preset_orig(ENGINES[e], k) != k || n--; k++)   /* the n-th shown preset */
            ;
        apply_preset(k);
    } else {
        n -= np;
        for (k = 0; k < UP_SLOTS; k++)
            if (up_used(k) && up_engine(k) == e && !n--) {
                up_load(k);
                break;
            }
    }
    ui.force = 1;
}

/* (Dah) PRESETS turned: its list full screen ~1 s (ui_graph.c draw_list_full) */
static uint32_t pl_ms, tl_ms;                           /* (.. ALGORITHM turned: the tracks' list, the same way) */
static int32_t tl_dy, pp_dy, lu_dy, lf_dy, ch_dy;
/* (Dah) ASSIGN, HOME's four knobs (ui_input.c ka_*; the panel and the cards: ui_graph.c graph_assign, ui_draw.c): st 0
 * off, 1 the source, 2 OK?, 3 the knob, 4 the knob reset */
static struct { uint8_t st, src, dst, srck, pg; } ka;   /* (srck: the card the source was turned on) */         /* (dst: the HOME knob picked, 0xFF none yet) */
static int ka_blink(void) { return ka.st == 1u && ((fm1_ms / 300u) & 1u); }   /* (the cards: while a source is asked) */   /* (ch_dy: FX > CHAIN's) */      /* (lu_dy, lf_dy: MY PRESETS', FILE's) */                             /* (pp_dy: SAVE > PATTERN's rows gliding) */
static uint8_t tl_pat;                                  /* (Dah) .. GLO + ALGORITHM: the patterns' list */
static int tl_on(void) { return tl_ms && (uint32_t)((int32_t)(fm1_ms - tl_ms) + 1) < 1001u && !ui.menu && !ui.confirm; }
static int pl_on(void) { return pl_ms && (uint32_t)((int32_t)(fm1_ms - pl_ms) + 1) < 1001u; }   /* (fm1_ms | 1: a ms ahead) */
static void preset_step(int32_t direction)
{
    uint32_t total, cur = preset_all_pos(&total);
    int32_t d = clamp(direction, -(int32_t)total + 1, (int32_t)total - 1);   /* (Dah: every detent a sound) */
    pl_ms = fm1_ms | 1u;
    if (!total) return;
    if (!d)
        d = direction > 0 ? 1 : -1;
    preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
              (uint32_t)(((int32_t)cur + d + (int32_t)total * 8) % (int32_t)total));
    if (!song.playing && !chain_busy() && !(ui_idle & 2u))   /* (Dah) stopped, MENU > PREVIEW ON: the sound heard
                                                         * (seq.c seq_preview) */
        pv_req = (uint8_t)(song.sel + 1u);
}

/* HOME: the track KNOB k edits (MENU > HOME LEVELS, 1.5: track k; else the selected one) and what: the engine's four
 * main parameters, or (LEVELS) the track's LEVEL, as the GLO layer's knobs */
static track_t *home_trk(uint32_t k) { return home_levels() && trk_bank() + (k & 3u) < trk_count() ? &trk[trk_bank() + (k & 3u)] : TSEL; }   /* (Dah: past the project's tracks, the selected one) */
static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    uint32_t a = trkx[song.sel % NTRK].home[k & 3u];   /* (Dah) ASSIGN's: the parameter given it, else the engine's */
    uint32_t id = home_levels() ? (uint32_t)P_LEVEL : a && a <= P_COUNT ? a - 1u : ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    *vp = &home_trk(k)->p[id];
    return track_desc(home_trk(k), id);
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
static int8_t oct_trk[NTRK];                            /* (Dah) each track's octave (the keys': a sub two down, the
                                                         * plucks one up), back when it is selected again */
static void track_select(uint32_t i)
{
    if (i < trk_count() && mx_master) {
        song.octave = oct_trk[song.sel % NTRK];         /* (the MASTER's own goes) */
        mx_master = 0;                          /* (Dah: a track picked: the MASTER no more) */
        ui.force = 1;
    }
    if (i >= trk_count() || i == song.sel)
        return;
    if ((mix_solo >> (song.sel % NTRK)) & 1u)          /* (Dah) the track soloed: the SOLO goes along, the others normal */
        mix_solo = (uint8_t)(1u << (i % NTRK));
    if ((song.rec >> (song.sel % NTRK)) & 1u)          /* (Dah) armed: REC goes along (playing on, the take on it) */
        song.rec = (uint8_t)((song.rec & ~(1u << (song.sel % NTRK))) | 1u << (i % NTRK));
    oct_trk[song.sel % NTRK] = (int8_t)song.octave;     /* (Dah: the octave goes with the track) */
    song.octave = oct_trk[i % NTRK];
    song.sel = (uint8_t)i;
    fm1_irq_off();                                     /* (Dah) MIDI OUT CC102 on channel 9 + i: a mixer shows it (the
                                                     * out ring is the audio ISR's) */
    midi_out_event(0x0Bu | (0xB8u + i % NTRK) << 8 | 102u << 16 | 127u << 24);
    fm1_irq_on();
    ui.entry_open = 0;
    ui.hot_t = 0;
    ui.cursor = 0;
    ui.bank = 0;
    follow.hold = 0;                             /* (1.6, #242: the roll follows the new track's playhead) */
    sync_reload = 1;
    ui.force = 1;
}

/* the project's tracks (song.ntrk, trk_count): one more, on its power-on sound (TRK_DEF) with no steps, and
 * selected; the last one off (its sound back to that, its steps and automation gone, its notes let go) */
static const char *track_def_name(uint32_t k)
{
    const engine_t *e = ENGINES[TRK_DEF[k % NTRK][0] % NENGINES];
    return TRK_DEF[k % NTRK][1] < e->npresets ? e->presets[TRK_DEF[k % NTRK][1]].name : e->name;
}
/* SAVE > FILE: the project picked (one of pfs_list), on the one open when it is there */
static void file_enter(void)
{
    uint8_t ids[32];
    uint32_t n = pfs_list(ids), i;
    for (i = 0; i < n && ids[i] != pfs_cur(); i++)
        ;
    ui.fsel = i < n ? ids[i] : n ? ids[0] : 0u;
}
static void file_move(int32_t steps)
{
    uint8_t ids[32];
    uint32_t n = pfs_list(ids), i;
    if (!n)
        return;
    for (i = 0; i < n && ids[i] != ui.fsel; i++)
        ;
    i = (uint32_t)clamp((int32_t)(i < n ? i : 0u) + (steps > 0 ? 1 : -1), 0, (int32_t)n - 1);
    if (ids[i] != ui.fsel)                              /* (Dah: the projects glide to it) */
        lf_dy = clamp(lf_dy + (steps > 0 ? 13 : -13), -52, 52);   /* (26 px a row: graph_file) */
    ui.fsel = ids[i];
    ui.force = 1;
}
static void track_reset(uint32_t k)
{
    track_t *t = &trk[k % NTRK];
    load_depth++;
    set_engine_of(t, TRK_DEF[k % NTRK][0]);
    apply_preset_to(t, TRK_DEF[k % NTRK][1]);
    track_defaults_steps(t);
    pat_from[k % NTRK] = 0;
    trkx_defaults(&trkx[k % NTRK]);
    load_depth--;
}
static void track_add(void)
{
    uint32_t k = trk_count();
    if (k >= NTRK)
        return;
    track_reset(k);
    if (k)
        trk[k].p[P_SQNT] = trk[0].p[P_SQNT];           /* (Dah: QUANTIZE, one for every track) */
    song.ntrk = (uint8_t)(k + 1u);
    track_select(k);
    ui_message("TRACK ADDED");
}
/* (Dah) the project's track count went down (a project opened): nothing left on the tracks past it */
static void trk_count_changed(void)
{
    uint32_t n = trk_count();
    song.rec &= (uint8_t)((1u << n) - 1u);              /* (no arm, no solo on a hidden track) */
    perf_solo &= (uint8_t)((1u << n) - 1u);
    mix_solo &= (uint8_t)((1u << n) - 1u);
    if (ui.song_trk < NTRK && ui.song_trk >= n)
        ui.song_trk = NTRK;                             /* (SONG's lane: SEC) */
    if (song.sel >= n)
        track_select(n - 1u);
}
#include "pstore.c"                               /* each track's patterns */

#include "ui_slice.c"                             /* EDIT > SLICES: SLICE's slices by hand (an action page too) */
#include "prog.c"                                 /* (Dah) LIVE's chords */
#include "ui_events.c"                            /* SEQ > AUTOMATION: the four HOME knobs' lanes */
#include "midi_learn.c"                           /* MIDI LEARN (1.5): GLO + D4, a knob, a CC */

/* (Dah) a track deleted (MIXER or HOME, OCT- held, answered; stopped): track d gone (its sound, patterns, pages,
 * automation, its SONG lane), the ones after it one down with everything of theirs (TD: their state, the heap's records,
 * the motion store, the SONG's lanes, the bits of track masks) and everything that names one (SIDECHAIN SRC and SRC 2,
 * MIDI LEARN's map: the deleted one's gone); the last, now a copy, then goes as before */
#define TD(a) {(uint8_t *)(a), sizeof (a)[0]}
static const struct { uint8_t *p; uint16_t n; } TD_ARR[] = {
    TD(trk), TD(trkx), TD(fm6_patch), TD(fm6_slot), TD(fm6_own), TD(fm6_lfo), TD(ps_cur), TD(drum_mute), TD(song.mch),
    TD(oct_trk), TD(pat_from), TD(pat_from_h), TD(eq), TD(ins), TD(sl), TD(cmp_trk), TD(motion_base), TD(motion_active),
    TD(motion_locked), TD(chord_last), TD(drum_drv)};
static void td_move(uint8_t *d, const uint8_t *s, uint32_t n) { while (n--) *d++ = *s++; }   /* (down: d before s) */
static uint32_t td_bits(uint32_t m, uint32_t d) { return (m & ((1u << d) - 1u)) | (m >> (d + 1u)) << d; }
static uint32_t td_ref(uint32_t v, uint32_t d) { return v == d + 1u ? 0u : v > d + 1u ? v - 1u : v; }   /* (a track + 1) */
static void track_delete(uint32_t d)
{
    uint32_t n = trk_count(), k, i, at, e;
    pgc_flush_all();
    for (k = 0; k < n; k++)
        (void)pg_sync(k);                               /* (the pages' automation into their records) */
    panic_req = (uint8_t)((1u << NTRK) - 1u);
    for (k = 1; k <= PS_NUM; k++) {                     /* d's patterns, pages and SONG lane gone */
        ps_del(d, k);
        pg_del(d, k);
    }
    fm1_irq_off();
    ms_reset();
    for (i = 0; i < NELEM(TD_ARR); i++)
        td_move(TD_ARR[i].p + d * TD_ARR[i].n, TD_ARR[i].p + (d + 1u) * TD_ARR[i].n, (n - 1u - d) * TD_ARR[i].n);
    e = ENG_REG(d);                                     /* (their memory regions with them, PHYS and GRAIN's large ones;
                                                         * the last, a copy: no engine that needs one) */
    for (k = d; k + 1u < n; k++)
        eng_reg[k] = (uint8_t)(ENG_REG(k + 1u) ^ k);
    eng_reg[n - 1u] = (uint8_t)(e ^ (n - 1u));
    trk[n - 1u].engine = trk[n - 1u].eng_req = 0;
    for (i = 0; i < NVOICE; i++)
        trk[n - 1u].v[i].active = 0;
    eng_mem_owner[n - 1u] = 0;
    for (k = d; k + 1u < n; k++) {                      /* (moved: silent, the engine's memory as at a switch) */
        for (i = 0; i < NVOICE; i++)
            trk[k].v[i].active = 0;
        eng_mem_owner[k] = 0;
        eng_mem_claim(&trk[k]);
        fm6_pgen[k]++;
        pg_ring_drop(k);
    }
    fm1_irq_on();
    for (at = 0; at + 4u <= ps_used; at += 4u + ps_rlen(at))   /* the heap's records: their track */
        if (ps_heap[at] > d && ps_heap[at] < n)
            ps_heap[at]--;
    for (i = k = 0; i < motion.count; i++) {            /* the motion store: d's out, the others' track */
        motion_event_t *m = &motion.event[i];
        if (MP_TRK(m) == d)
            continue;
        if (MP_TRK(m) > d)
            m->place = (uint16_t)(m->place - (1u << 6));
        motion.event[k++] = *m;
    }
    motion.count = k;
    for (i = 0; i < CHAIN_ROWS; i++) {                  /* the SONG's lanes */
        td_move(&chain_config.row[i].slot[d], &chain_config.row[i].slot[d + 1u], NTRK - 1u - d);
        chain_config.row[i].slot[NTRK - 1u] = (uint8_t)CHAIN_SILENT;
    }
    for (k = 0; k < n; k++) {                           /* SIDECHAIN SRC, SRC 2 */
        trk[k].p[P_DKSRC] = (int16_t)td_ref((uint32_t)trk[k].p[P_DKSRC], d);
        trkx[k].sc2 = (uint8_t)td_ref(trkx[k].sc2, d);
    }
    for (i = 0; i < ML_N; i++)                          /* MIDI LEARN: track bits 7..8 */
        if ((e = ml_get(i)) != 0u)
            ml_put(i, ((e >> 7) & 3u) == d ? 0u : ((e >> 7) & 3u) > d ? e - (1u << 7) : e);
    song.rec = (uint8_t)td_bits(song.rec, d);
    mix_solo = (uint8_t)td_bits(mix_solo, d);
    perf_solo = (uint8_t)td_bits(perf_solo, d);
    seq_off = (uint8_t)td_bits(seq_off, d);
    k = n - 1u;                                         /* the last: a copy now, gone */
    track_reset(k);
    pg_ring_drop(k);
    ps_cur[k] = 0;
    ps_gen++;
    pgc_drop(NTRK);
    song.ntrk = (uint8_t)k;
    trk_count_changed();
    track_select(d < k ? d : k - 1u);
    ui_message("TRACK DELETED");
}

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SAVE > USER, PROJECT, EDIT > SLICES): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    if (ui.home)
        return 0;
    if (pg->graph == GR_SONG)
        return 1u;                               /* PLAY / STOP (also the PLAY button) */
    if (pg->graph == GR_USER)
        return 14u;                              /* LOAD ERASE SAVE */
    if (pg->graph == GR_SLICES)
        return slice_page_ok() ? 12u : 0u;       /* SPLIT JOIN (a SLICE track only) */
    if (pg->graph == GR_FILE)
        return 14u;                              /* (Dah) FILE: KNOB 1 the project; OPEN COPY NEW (OCT- held: DELETE) */
    if (pg->graph == GR_PATTERN)
        return 14u;                              /* (Dah) PATTERN: KNOB 1 the pattern; COPY NEW DELETE */
    return 0;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (SONG has PLAY only) */
static uint32_t act_col(void)
{
    return !ui.home && cur_page()->graph == GR_SONG ? 1u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    static const char *const UP_GO[3] = {"LOAD", "DELETE", "SAVE"};
    if (cur_page()->graph == GR_SONG)
        return sg_pend == 1u ? "ADD" : sg_pend ? "DELETE" : "HOLD VIEW";   /* (Dah: OCT+ held, the VIEW; a section pending:
                                                         * OCT+ does it) */
    if (cur_page()->graph == GR_USER)                   /* (Dah: DELETE, not ERASE; SAVE over one: REPLACE) */
        return (c + 2u) % 3u == 2u && up_used(ui.uslot) ? "REPLACE" : UP_GO[(c + 2u) % 3u];
    if (cur_page()->graph == GR_SLICES)
        return c == 3u ? "JOIN" : "SPLIT";
    if (cur_page()->graph == GR_PATTERN || cur_page()->graph == GR_FILE) {   /* (Dah) */
        static const char *const FL_ACT[4] = {"OPEN", "COPY", "NEW", "DELETE"};
        return !(c & 3u) ? cur_page()->graph == GR_PATTERN ? "PATTERN" : "PROJECT" :
               FL_ACT[cur_page()->graph == GR_PATTERN ? c & 3u : (c - 1u) & 3u];   /* (FILE: OPEN COPY NEW from KNOB 2) */
    }
    return "SAVE";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a used slot, stopped for
 * a flash write */
static int act_ready(void)
{
    uint32_t c = act_col();
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_SONG)
        return 1;
    if (cur_page()->graph == GR_USER)
        return c == 3u ? !song.playing : up_used(ui.uslot) && (c == 1u || !song.playing);
#if FELUCCA_SLICE
    if (cur_page()->graph == GR_SLICES)
        return slice_act_ready(c);
#endif
    if (cur_page()->graph == GR_PATTERN)                /* (Dah) OPEN another, COPY / NEW: a number free, DELETE */
        return pt_ready(c);
    if (cur_page()->graph == GR_FILE)                   /* (Dah) OPEN another project, COPY, NEW, DELETE one there */
        return c == 1u ? pfs_there(ui.fsel) && ui.fsel != pfs_cur() : 1;
    return !song.playing;
}
