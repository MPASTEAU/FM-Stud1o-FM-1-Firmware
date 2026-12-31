/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca quick layers: while a page button is held, the keys and KNOB 1..4
 * are its shortcuts and its map shows over the page. One table (LAYERS) drives the gesture, the keys, the knobs,
 * the LEDs and the overlay:
 *   FX   HOLD  the performance effects (perform.c) and the track mutes while held; KNOB 1..4 its macros. The white
 *              keys' effects are the user's (1.2): a white key held in the layer (FX held or locked) + PRESETS turned
 *              steps that key through NONE and the effects (it holds the new one at once), EDIT puts the key's default
 *              back; kept with the settings (fx_keys) when the layer closes
 *   GLO  SET   black keys 1..4 (F#3 G#3 A#3 C#4) T1..T4 MUTE (latched; lit = sounding), F3..B3 SOLO T1..T4 while
 *              held (HOLD cells, a corner triangle), C4 UNMUTE ALL, D4 MIDI LEARN on / off (1.5, midi_learn.c), E4 FILL
 *              while held (1.5.5, #209: the steps' FILL / !FILL conditions, seq.c seq_fill; HOLD), F4 TAP
 *              tempo; KNOB 1..4 T1..T4 LEVEL;
 *              GLO + PLAY: from the top without stopping
 *   SCL  SET   any key: its note name is ROOT; KNOB 1..4 ROOT SCL CHRD VOIC (LY_SCL: the SCL page's first two,
 *              the CHORD page's two; QNT TRN stay on SCL); the LEDs show the root lit and the scale's notes breathing
 *   EDIT SET   (Dah) DESIGN: the keys play (the selected track, as without the layer: not the layer's), OCT± tapped
 *              the octave, OCT- held INIT, OCT+ held CLEAN INIT (their dialogs); KNOB 1 ENG, 2 STYLE, 3 the DICE's
 *              dose, 4 DICE (dc_knob below); the panel the STYLEs and the sound. (Up to 1.6: the white keys the engines, INIT,
 *              CLEAN, the black keys an engine's quick actions, EQA below, none now reached)
 *   SEQ  SET   (1.2, on every page; up to 1.1.5 SEQ held opened SONG) (Dah) the selected track's QUANTIZE and CLEAR
 *              ALL (ui_tools.c): the PRESETS knob the QUANTIZE amount, OCT+ APPLY; F3 CLEAR ALL (its dialog); KNOB 1..4
 *              LEN DIV SWING GATE (the PATTERN page's up to 1.1.5)
 *   REC  SET   (1.1.5, on every page; REC's tap still arms / disarms) the white keys from F3: CLEAR (the selected
 *              track's steps and automation, no dialog), CLICK (OFF REC ON), COUNT-IN (OFF 1 BAR
 *              2 BARS), CLICK LEVEL (LOW MID HIGH), each press the next value; KNOB 1..3 the same three. The settings
 *              are MENU > AUDIO's (ui.c rp_get / rp_put: one store), saved when the layer closes. Replaces the old REC held on SEQ (Discussion #91:
 *              the CLEAR Tn SEQUENCE? dialog and its "HOLD: CLEAR" hint)
 * The gesture: let go before HOLD (the menu: 0.3 .. 0.6 s) with nothing else touched: a tap, the button's page.
 * Held past HOLD alone: the map (a peek), letting go does nothing. A key, a knob or a button meanwhile: a combo,
 * the map at once, no tap. Keys pressed with the button down are the layer's (seq.c keyboard_block): silent, no
 * MIDI, never recorded; keys held before stay notes. Only one layer at a time: a second layer button is ignored.
 * PLAY and REC work in every layer (GLO held + PLAY: RESTART; GLO's lock: PLAY as always, #183); SAVE, HOME, SEQ and
 * the other page buttons are swallowed. In SET layers OCT± do not shift the octave (OCT- held: RESET SETTINGS in GLO
 * REC SEQ, layer_reset). A HOLD key's effect lasts until the key is let go, the map with
 * it. No layer in the menu, a dialog, NAME or the UPDATE MODE countdown. After a tap, until the layer has been opened
 * once: "HOLD [GLO] QUICK" (the seen bits are kept with the settings, favorites.c spare byte).
 * The lock (Discussion #83): a double tap (the second press within LY_DTAP_MS of the first tap, both let go before
 * HOLD, nothing else touched) opens the map and keeps it open with no button held (ui.lock): ly_down() counts the lock
 * as the button held, so the keys (seq.c keyboard_block: kb_lock), KNOB 1..4, OCT- act exactly as held (PLAY starts
 * and stops: GLO's RESTART needs GLO held, layer_play). A tap of its button closes it (the press hands it back to the
 * button: held on, a peek; let go, closed; never a tap), so do another page button, HOME, SAVE, SEQ (each then acts as
 * always), the menu, a dialog, NAME. The first tap is not deferred (a single tap opens its page at once, no lag): it
 * opens the page and remembers the page it left (lys.nv); the second tap locks the layer over that page, put back, so
 * a double tap leaves the page as it was. A first tap that acted instead of opening a page (EDIT on STEP: clear the
 * step; on USER / PROJECT: rename) arms no double tap: two quick taps there still act twice. */
#include "ui_tools.c"                                   /* SEQ TOOLS' actions */
enum { LK_HOLD, LK_SET };
typedef struct {
    uint8_t btn, kind, fam;            /* the button, HOLD / SET, the family whose first page KNOB 1..4 edit */
    const char *head;                  /* (FAM_HOME: the layer's own knobs) the header over the map */
    khint_t foot[3];                   /* the footer's key hints (a third with no word: none) */
} layer_t;
static const layer_t LAYERS[LAYER_N] = {
    {0, 0, 0, "", {{0, 0}, {0, 0}, {0, 0}}},
    {B_FX, LK_HOLD, FAM_HOME, "FX", {{KC_KEYS, "EFFECTS"}, {0, 0}, {0, 0}}},   /* (Dah: the header the menu's name, as
                                                         * every page's; no knob in the footer: the cards say them) */
    {B_GLO, LK_SET, FAM_HOME, "GLO", {{KC_OCTDN, "(HOLD) RESET SETTINGS"}}},
    {B_SCL, LK_SET, FAM_SCL, "SCL", {{KC_KEYS, "ROOT"}, {0, 0}, {0, 0}}},
    {B_EDIT, LK_SET, FAM_HOME, "DESIGN", {{KC_KEYS, "PLAY"}, {KC_OCTDN, "HOLD INIT"}, {KC_OCTUP, "CLEAN"}}},
    {B_SEQ, LK_SET, FAM_SEQ, "SEQ", {{KC_OCTDN, "(HOLD) RESET SETTINGS"}}},
    {B_REC, LK_SET, FAM_HOME, "REC", {{KC_OCTDN, "(HOLD) RESET SETTINGS"}}},
};
static const uint8_t LY_KC[LAYER_N] = {0, KC_FX, KC_GLO, KC_SCL, KC_EDIT, KC_SEQ, KC_REC};
/* (Dah) GLO's menu: its rows' globals (the 5th: MIDI LEARN) */
static const uint8_t GLO_G[4] = {G_BPM, G_SWING, G_TUNE, G_CLOCK};
/* SCL's knobs: the key and its chord (cur_page() while the layer edits or draws them: page_over) */
static const page_t LY_SCL = {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_CHRD, P_VOIC}};
/* SEQ TOOLS' knobs: LEN DIV SWING GATE (the length the tools work in; up to 1.1.5 the PATTERN page's) */
static const page_t LY_SEQ = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {0xFF, 0xFF, P_SSWING, P_SGATE}};   /* (Dah: KNOB 1
                                                         * the rows, KNOB 2 the row's value: LEN, DIV, QUANTIZE) */
static const page_t LY_SEQ_LEN = {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, 0xFF, 0xFF}};   /* (Dah: the
                                                         * LEN row's, PRESETS) */
static const page_t *ly_page(uint32_t l) { return l == LAYER_SCL ? &LY_SCL : l == LAYER_SEQ ? &LY_SEQ : 0; }
#define LY_OPEN 2u                     /* ui.ly_t0: the map opened (no tap any more) */
#define LY_COMBO 4u                    /* .. by a combo */
#define LY_DEAD 8u                     /* .. pressed where there is no layer: does nothing */
#define LY_INIT ((uint32_t)NENG_SHOWN) /* EDIT: the white key of INIT, the one after the engines (13: E5), its map cell */
#define LY_CLEAN (LY_INIT + 1u)         /* .. and CLEAN INIT's, the next (1.5.5, #190: F5) */
typedef char ly_init_fits[LY_CLEAN < 16u ? 1 : -1];   /* (a white key: F3 .. G5) */
#define layer_seen (favorites.factory[15][31])   /* bit l: layer l opened once (a byte no engine uses) */
static const khint_t FX_LATCH_FOOT[3] = {{KC_KEYS, "ON / OFF"}, {KC_OCTDN, "ALL OFF"}, {0, 0}};
static const khint_t FX_KEY_FOOT[3] = {{KC_EDIT, "DEFAULT"}, {0, 0}, {0, 0}};   /* (a key held; Dah: no knob named) */
static const khint_t GLO_LOCK_FOOT[3] = {{KC_OCTDN, "(HOLD) RESET SETTINGS"}, {0, 0}, {0, 0}};   /* (locked: PLAY plays, #183) */
/* the FX layer's key map (perform.c perf_map_of / perf_map_put: 16 x 5 bits; all 0, every older setting: the default
 * map) in 10 bytes no engine uses, kept with the settings */
#define fx_keys (&favorites.factory[15][14])

static struct {
    uint8_t l, trk, oct;               /* SET: the layer and the selected track when it opened; OCT- / OCT+ pressed
                                        * in a SET layer (bits) */
    uint8_t rp_dirty;                  /* REC: a setting changed (settings_save when the layer lets go); FX: the key map */
    uint8_t fxk;                       /* FX: the white key pressed last in the layer (+ 1; 0 none): PRESETS assigns it */
    uint8_t sq_row;                    /* (Dah) SEQ: the row picked (0 QUANTIZE, 1 CLEAR ALL; SELECT) */
    uint32_t eqh;                      /* EDIT: the keys (bits 0..26) of the HOLD quick actions held */
    uint32_t solo;                     /* GLO: the keys held that solo */
    uint32_t fill;                     /* GLO: the keys held that FILL (E4; 1.5.5) */
    uint32_t tap[4];                   /* GLO TAP: the last taps (fm1_ms) */
    uint8_t ntap;
    uint8_t quiet;                     /* #39: a layer closed after it opened: KNOB 1..4 do nothing until quiet_t + */
    uint32_t quiet_t;                  /* LY_QUIET_MS (fm1_ms) */
    uint8_t dt_l, dt_hint, dtap, eat;   /* (Dah: eat: SEQ's press that closed its lock, no new arming) */       /* #83: the layer of the last tap that opened a page (0 none), its hint said; the
                                        * press now armed is that tap's second (a double tap) */
    uint32_t dt_ms;                    /* .. when that tap was let go (fm1_ms) */
    struct { uint8_t home, page, act, seq, fam[FAM_COUNT], rec, go; } nv;   /* .. the page it left (put back by the
                                        * lock); REC: the arming before its tap, the transport that tap started */
} lys;
#define LY_QUIET_MS 250u
#define LY_DTAP_MS 300u                /* #83: the second press of a double tap at most this long after the first tap */

static int layer_allowed(void) { return !ui.menu && !ui.confirm && !ui.uboot && !name_on(); }
static uint32_t ly_bit(uint32_t l) { return 1u << panel.btn[LAYERS[l].btn]; }
static uint32_t ly_down(uint32_t l) { return l && ((fm1_in.buttons & ly_bit(l)) != 0u || ui.lock == l); }   /* (locked: held) */
static uint32_t layer_bits(void)
{
    uint32_t l, m = 0;
    for (l = LAYER_FX; l < LAYER_N; l++)
        m |= ly_bit(l);                                 /* (1.2: every layer on every page, SEQ's too) */
    return m;
}
static uint32_t layer_btn(void) { return LAYERS[ui.layer % LAYER_N].btn; }
static const char *layer_head(void) { return ui.layer == LAYER_FX && perf_latch_on ? "FX LATCH" : LAYERS[ui.layer % LAYER_N].head; }
static uint32_t layer_open(void) { return ui.ly && (ui.ly_t0 & LY_OPEN) && ly_down(ui.ly) && layer_allowed() ? ui.ly : 0u; }
static int layer_set_open(void)                 /* (FX LATCH: FX is one too, OCT- turns all off) */
{
    return layer_open() && (LAYERS[layer_open()].kind == LK_SET || (layer_open() == LAYER_FX && perf_latch_on));
}
static uint32_t layer_held(void) { return ui.ly && ly_down(ui.ly) && layer_allowed(); }

/* each pass, before the keys: what the ISR (seq.c keyboard_block) gives to a layer. Armed: its button; none
 * armed: any layer button not already down (one pressed meanwhile is armed below; one held over from before
 * is ignored, its keys stay notes); armed but dead (pressed under a dialog, a menu or NAME that has closed
 * since): nothing, its keys stay notes and FX starts no effect with no map shown; FX's effects only with FX */
static void layer_masks(void)
{
    uint32_t m = !layer_allowed() || (ui.ly && (ui.ly_t0 & LY_DEAD)) ? 0u
               : ui.ly ? ly_bit(ui.ly) : layer_bits() & ~fm1_in.buttons;
    kb_mask = m & ~ly_bit(LAYER_EDIT);                  /* (Dah: DESIGN, EDIT's: its keys play) */
    perf_mask = m & ly_bit(LAYER_FX);
    kb_lock = (uint8_t)(m && ui.lock && ui.lock != LAYER_EDIT ? 1u | (ui.lock == LAYER_FX ? 2u : 0u) : 0u);   /* (no button
                                                         * held: the ISR's) */
}

/* a layer button pressed (its edge) while none is armed: it is now, a dead one where no layer opens */
static void layer_arm(uint32_t pressed, uint32_t now)
{
    uint32_t l;
    if (ui.ly)
        return;
    if (lys.eat) {                                      /* (the press that closed SEQ, REC: no tap, no layer) */
        l = lys.eat;
        lys.eat = 0;
        if (pressed & ly_bit(l))
            return;
    }
    for (l = LAYER_FX; l < LAYER_N; l++)
        if (pressed & ly_bit(l)) {
            ui.ly = (uint8_t)l;
            ui.ly_t0 = (now & ~15u) | 1u | (layer_allowed() ? 0u : LY_DEAD);
            lys.dtap = lys.dt_l == l && fm1_ms - lys.dt_ms <= LY_DTAP_MS;   /* (#83: the second tap of a double tap?) */
            lys.dt_l = 0;
            return;
        }
}

/* the armed layer lets go (its button up, or its lock closed): FX's macros snap back (FX LATCH: they stay); one that
 * opened, or a combo: KNOB 1..4 quiet for a while (#39: the knob still turning is not the page's) */
static void layer_let_go(uint32_t quiet)
{
    if (ui.ly == LAYER_FX && !perf_latch_on)
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    if (lys.rp_dirty) {                                 /* REC: its settings kept, as MENU does when it closes (FX: the map) */
        lys.rp_dirty = 0;
        settings_save();                                /* (deferred while playing) */
    }
    if (quiet) {
        lys.quiet = 1;
        lys.quiet_t = fm1_ms;
    }
    ui.ly_t0 = 0;
    ui.ly = 0;
    ui.lock = 0;
}

/* #83, each pass before the layer's buttons are read: a locked layer closes. Its own button pressed: the lock goes,
 * the button held keeps it open (a peek: let go, it closes, no tap). Another button but PLAY, REC and OCT- / OCT+
 * (another page button, another layer's, HOME, SAVE, SEQ): closed now, and that button acts as always. Any other
 * button pressed between the taps of a double tap: no double tap */
static uint32_t fx_key_held(void);
static void layer_lock_input(uint32_t pressed)
{
    uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if (ui.lock == LAYER_FX && fx_key_held())           /* (FX's lock, a key held: EDIT puts its default back) */
        keep |= 1u << panel.btn[B_EDIT];
    if (lys.dt_l && (pressed & ~ly_bit(lys.dt_l)))
        lys.dt_l = 0;
    if (!ui.lock)
        return;
    if ((pressed & ly_bit(ui.lock)) && ui.lock >= LAYER_GLO) {   /* (Dah) GLO, SCL, EDIT, SEQ, REC held open:
                                                         * its button closes it */
        lys.eat = (uint8_t)ui.lock;
        if (ui.lock == LAYER_REC)
            ui.rec_t0 |= 2u;                            /* (that press no tap: no arming) */
        layer_let_go(1);
    } else if (pressed & ly_bit(ui.lock))
        ui.lock = 0;
    else if (pressed & ~keep)
        layer_let_go(1);
}
static int layer_locked(void) { return ui.lock && ui.layer == ui.lock; }   /* (the map's header: the lock's mark) */

static void layer_opened(uint32_t l);
/* #83: the second tap of a double tap: the page the first one left comes back, and the layer locks open over it */
static void layer_lock(uint32_t l, uint32_t now)
{
    ui.home = lys.nv.home;
    ui.page = lys.nv.page;
    memcpy(ui.fam_last, lys.nv.fam, sizeof ui.fam_last);
    ui.act = lys.nv.act;
    song.seq_mode = lys.nv.seq;
    ui.entry_open = 0;
    if (lys.dt_hint || l == LAYER_REC)
        ui.msg_t = 0;                                   /* (the first tap's "HOLD [..] QUICK", REC's) */
    if (l == LAYER_REC) {                               /* REC: the arming as before the first tap, and the */
        song.rec = lys.nv.rec;                          /* transport it started stopped again */
        if (lys.nv.go && transport_req == 1u)
            transport_req = 0;
        else if (lys.nv.go && (song.playing || seq_counting()))
            transport_req = 2;
        ui.force = 1;
    }
    ui.lock = (uint8_t)l;
    ui.ly_t0 = (now & ~15u) | 1u | LY_OPEN;
    ui.force = 1;
    layer_opened(l);
}

/* the layer opened: once seen, no more hint */
static void layer_opened(uint32_t l)
{
    if (!((layer_seen >> l) & 1u)) {
        layer_seen |= (uint8_t)(1u << l);
        settings_save();                                /* (deferred while playing) */
    }
    lys.l = (uint8_t)l;
    lys.trk = song.sel;
    lys.sq_row = 0;
    mr.dy = 0;                                          /* (its list at once) */
}

/* the armed button: 0, or the layer whose button was tapped (let go) */
static uint32_t layer_gesture(uint32_t now, uint32_t combo)
{
    uint32_t *t0 = &ui.ly_t0, l = ui.ly;
    if (!l)
        return 0;
    if (!layer_allowed()) {
        *t0 |= LY_DEAD;
        ui.lock = 0;                                    /* (the menu, a dialog, NAME: the lock closes) */
    }
    if (ly_down(l)) {
        if (!(*t0 & (LY_OPEN | LY_DEAD)) &&
            (combo || now - (*t0 & ~15u) >= (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= LY_OPEN | (combo ? LY_COMBO : 0u);
            layer_opened(l);
        }
        return 0;
    }
    if (l >= LAYER_GLO && (*t0 & LY_OPEN) && !(*t0 & (LY_DEAD | LY_COMBO)) && !combo && !ui.lock) {   /* (Dah) GLO SCL EDIT SEQ REC held open: it
                                                         * stays when let go (its button again, or another, closes it) */
        ui.lock = (uint8_t)l;
        return 0;
    }
    l = *t0 & (LY_OPEN | LY_DEAD) || combo ? 0u : l;   /* (a knob turned as it was let go: a combo, no tap) */
    if (l && lys.dtap) {                                /* #83: a double tap: locked open (no tap) */
        lys.dtap = 0;
        layer_lock(l, now);
        return 0;
    }
    layer_let_go(*t0 & LY_OPEN || combo);
    return l;
}

/* #39: KNOB 1..4 belong to no page while a layer lets go: the frame its button is let go (the turns read then
 * were made with it held), while its map still shows (its keys held after it), and LY_QUIET_MS after it closed.
 * Their turns are dropped there (ui_input); before, they edited the page under the layer (an ARP page: ARP on) */
static int layer_knobs_quiet(void)
{
    if (lys.quiet && fm1_ms - lys.quiet_t >= LY_QUIET_MS)
        lys.quiet = 0;
    return layer_allowed() && (ui.ly || ui.layer || lys.quiet);
}

/* the map shows while the button is held open, and after it while its keys are still held */
static void layer_show(void)
{
    uint32_t show = layer_allowed() ? (layer_open() ? layer_open() : kb_layer ? ui.layer : 0u) : 0u;
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
    }
}

/* a tap: the button's page; the hint until its layer has been opened once (unless the tap said something, or
 * opened NAME: EDIT on USER / PROJECT renames; never over a dialog or the menu) */
static void layer_tap(uint32_t l)
{
    uint8_t m = ui.msg_t;
    int acted;
    uint32_t was = ui.home ? 0xFFu : cur_page()->fam;   /* (Dah: the family the tap leaves) */
    lys.nv.home = ui.home;                              /* (#83: the page this tap leaves, for a double tap) */
    lys.nv.page = ui.page;
    lys.nv.act = ui.act;
    lys.nv.seq = song.seq_mode;
    memcpy(lys.nv.fam, ui.fam_last, sizeof lys.nv.fam);
    lys.nv.rec = song.rec;
    if (l == LAYER_REC) {                               /* REC: arms / disarms (no page); said nothing: no double tap */
        uint32_t idle = !song.playing && !seq_counting() && transport_req != 1u;
        acted = !rec_tap();
        lys.nv.go = (uint8_t)(idle && transport_req == 1u);
    } else {
        acted = page_tap(LAYERS[l].btn);
    }
    lys.dt_hint = 0;
    if (l != LAYER_REC && help_on() && ui.msg_t == m && !name_on() && !ui.confirm && !ui.menu && !song.playing &&
        !chain_busy() &&
        (ui.home || cur_page()->fam != was)) {          /* (Dah: arriving from elsewhere, every time; not a tap within) */
        ui_say("HOLD [", KC[LY_KC[l]].label);
        str_cpy(ui.msg + str_len(ui.msg), "] QUICK", sizeof ui.msg - str_len(ui.msg));
        ui.msg_t = (uint8_t)clamp(60 + 3 * (int32_t)(str_len(LY_LONG[l < 7u ? l : 0][0]) + str_len(LY_LONG[l < 7u ? l : 0][1])) / 2,
                                  75, 140);             /* (Dah: by its sentence's length, as cards_say; HELP's line
                                                         * under it: ~0.5 s more) */
        ly_hint = (uint8_t)l;                           /* (Dah: HOME's look says it whole, over the knobs) */
        lys.dt_hint = 1;
    }
    if (!acted && !name_on() && !ui.confirm && !ui.menu) {   /* a page opened: a second tap soon locks the layer */
        lys.dt_l = (uint8_t)l;
        lys.dt_ms = fm1_ms;
    }
}

/* EDIT: a sound load in the layer */
static uint32_t snd_id(void) { return TSEL->eng_req | (uint32_t)TSEL->preset << 8 | (uint32_t)TSEL->user << 16; }
static void edit_load(uint32_t e, int32_t step)
{
    if (e < NENGINES) {
        if (e == TSEL->eng_req % NENGINES)
            return;                                     /* its engine already: the sound stays */
        select_engine(e);
        ui.force = 1;
    } else {
        eng_list_step(step);
    }
}

/* (Dah) DESIGN (EDIT's layer): the keys play, KNOB 1 the engine, 2 the STYLE, 3 DICE's dose, 4 DICE; OCT- held INIT, OCT+
 * held CLEAN INIT (layer_oct). DICE (KNOB 4: turned right a roll, at most one each DC_MS; left the sound before it,
 * right again the roll, ...): the selected track's sound rolled, its engine kept. KNOB 3 the dose: SMALL (+-15 % of a
 * value's range), MID (+-40 %, a list value one in three, one TRAIT), both from where the sound is; WILD a sound anew:
 * one of the engine's presets or two crossed (dc_base), moved a little, its lists and intervals rolled, and two TRAITS
 * (dc_trait: one strong character each, the rest left alone: all of it rolled flat sounds average every time); SYNTH: WILD,
 * the engine rolled too (dc_engine: any the track can play but DRUM and SLICE).
 * Never LEVEL PAN TUNE nor out of tune: intervals are octaves, fifths, fourths; a PITCH envelope only down to SUS 0; a
 * sample's source one that has data. One roll kept to go back to (swapped: its engine's).
 * The STYLE (KNOB 2): ANY as above; the others hold the envelope and the sends in their own ranges (a value outside
 * brought in), take the traits that suit them and set the voice: PAD slow in, long out, chorus and reverb, POLY; SHORT
 * no attack, a short decay, low sustain, POLY; BASS short, sustained, dry, its engine's filter half shut at most, MONO;
 * LEAD sustained, some delay, MONO; KEYS a quick attack, a medium decay, POLY; DRONE slow in and out, held at full, a
 * slow LFO always moving it, reverb, POLY */
static const uint8_t DC_COM[] = {P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT, P_ED_SHP, P_LRATE, P_LWAVE, P_LD_FLT, P_LD_SHP,
                                 P_LD_AMP, P_DIST, P_CHOR, P_DLY, P_REV, P_DETUNE, P_SPRD, P_VOICE,
                                 P_ED_PIT, P_LD_PIT, P_GLIDE, P_FTYPE, P_ITYPE, P_IA, P_IB, P_IC, P_IMIX,
                                 P_TRIM};              /* (the sound's gain: measured, snd_level.c) */
#define DC_NOLD 18u                                     /* (those moved by SMALL and MID; the rest the traits' only) */
static const uint8_t DC_HI[] = {6, 12, 16, 8, 16, 16, 16, 16, 9, 9, 6, 7, 9, 9, 9, 8, 16, 0};   /* /16: the caps */
static const uint8_t DC_LO[] = {0, 2, 3, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};          /* /16: the floors */
#define DC_NSTYLE 7
#define DC_DRONE 6u
static const char *const DC_STYLE[DC_NSTYLE] = {"ANY", "PAD", "SHORT", "BASS", "LEAD", "KEYS", "DRONE"};
static const uint8_t DC_SI[7] = {0, 1, 2, 3, 12, 13, 14};   /* the style's: ATK DEC SUS REL, CHOR DLY REV */
static const uint8_t DC_SR[DC_NSTYLE - 1][7][2] = {   /* each style's ranges (/16), DC_SI's order */
    {{4, 9}, {6, 14}, {10, 16}, {6, 12}, {4, 12}, {0, 6}, {6, 12}},    /* PAD */
    {{0, 1}, {4, 8}, {0, 3}, {2, 5}, {0, 6}, {0, 8}, {0, 7}},          /* SHORT */
    {{0, 1}, {2, 10}, {6, 16}, {1, 4}, {0, 2}, {0, 2}, {0, 2}},        /* BASS */
    {{0, 2}, {4, 12}, {9, 16}, {2, 6}, {0, 6}, {3, 9}, {1, 6}},        /* LEAD */
    {{0, 1}, {6, 12}, {4, 11}, {3, 7}, {0, 8}, {0, 4}, {2, 8}},        /* KEYS */
    {{8, 11}, {8, 14}, {15, 16}, {10, 13}, {2, 10}, {0, 7}, {7, 13}},  /* DRONE */
};
static const uint8_t DC_SV[DC_NSTYLE] = {0xFF, V_POLY, V_POLY, V_MONO, V_MONO, V_POLY, V_POLY};   /* its voice (0xFF: kept) */
enum { DT_FILTER, DT_MOVE, DT_DIRT, DT_SWIRL, DT_ZAP, DT_VIB, DT_RAW, DT_TREM, DT_SPACE, DT_SHAPE, DT_N };
#define DT(k) (1u << DT_##k)
static const uint16_t DC_ST[DC_NSTYLE] = {               /* the traits each STYLE takes */
    (1u << DT_N) - 1u,
    DT(FILTER) | DT(MOVE) | DT(SWIRL) | DT(VIB) | DT(RAW) | DT(TREM) | DT(SPACE),
    DT(FILTER) | DT(DIRT) | DT(SWIRL) | DT(ZAP) | DT(RAW) | DT(SPACE),
    DT(FILTER) | DT(MOVE) | DT(DIRT) | DT(RAW),
    DT(FILTER) | DT(MOVE) | DT(DIRT) | DT(SWIRL) | DT(VIB) | DT(RAW) | DT(SPACE),
    DT(FILTER) | DT(MOVE) | DT(SWIRL) | DT(RAW) | DT(TREM) | DT(SPACE),
    DT(FILTER) | DT(MOVE) | DT(DIRT) | DT(SWIRL) | DT(RAW) | DT(TREM) | DT(SPACE),
};
#define DC_N (sizeof DC_COM + 8u)
static const char *const DC_DOSE[4] = {"SMALL", "MID", "WILD", "SYNTH"};   /* (SYNTH: WILD on a synth picked at random) */
#define DC_MS 150u
static struct { int8_t v[48]; uint8_t eng, ok, b, dose, style, eng2; uint32_t rnd, t; } dc;   /* v: the other side (b: on the roll);
                                                         * every value fits 8 bits; on DRUM its lanes */
_Static_assert(DC_N <= 48u && DV_NLANE * DL_NF <= 48u, "DICE: the sound kept");
#define DD_NSTYLE 7                                    /* (DRUM's STYLEs: dd_roll below) */
static uint32_t dc_nstyle(void) { return TSEL->eng_req % NENGINES == ENGI_DRUM ? DD_NSTYLE : DC_NSTYLE; }
static uint32_t dc_rand(void)
{
    uint32_t x = dc.rnd ? dc.rnd : fm1_ms * 2654435761u | 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return dc.rnd = x;
}
static void dc_hear(void)                               /* stopped: the sound heard (seq.c seq_preview), as a
                                                         * sound picked (whatever MENU > PREVIEW: a roll is to hear) */
{
    if (!song.playing && !chain_busy() && !sus_any(song.sel % NTRK))   /* (its notes latched: heard already) */
        pv_req = (uint8_t)(song.sel + 1u) | 0x80u;      /* (heard beside notes held on other tracks) */
}
static uint32_t dc_id(uint32_t i) { return i < sizeof DC_COM ? DC_COM[i] : P_E0 + i - sizeof DC_COM; }
/* (Dah) DICE on a DRUM track: a kit rolled as one, each lane a piece of its own kind (a kick lane a kick). A roll takes a
 * CHARACTER (DD_C: which machines, and where the kick, the snare and clap, the hats and the percussion lie: pitch,
 * length, brightness, bite), never the one before it twice running, a machine of it most lanes come from, and for some
 * lanes a layered voice (SYN 1..5: the kick's, the snare's, the clap's, the hats', one percussion's) made anew by that
 * lane's own recipe (DD_R). The STYLE says which characters. The two hats go together, the open one longer. The lanes
 * are then evened out (snd_level.c snd_lanes). The keys held (they play in DESIGN): only their lanes rolled, the layer
 * sets the others play left alone. KNOB 3 there is HUMAN (eng_drum.c DH_AT), not the dose */
static const char *const DD_STYLE[DD_NSTYLE] = {"ANY", "DEEP", "TIGHT", "LO-FI", "ACOUSTIC", "HARD", "SYNTH"};
#define DD_NC 12u
static const uint16_t DD_SC[DD_NSTYLE] = {0xFFF, 0x201, 0x406, 0x808, 0x010, 0x042, 0x1A0};   /* the characters of each STYLE */
typedef struct { int8_t t0, t1; uint8_t d0, d1, n0, n1, s0, s1; } dd_rng_t;   /* TUNE (+-), DECAY, TONE, SNAP */
static const struct { uint8_t kits, own, syn; dd_rng_t g[4]; } DD_C[DD_NC] = {
    /* kits: bit k (80 10 66 55 77 DEEP TIGHT PERC); own: Felucca's drums; syn: x / 8 a layered voice */
    {0x21, 1, 2, {{-6, 0, 70, 99, 10, 45, 15, 55}, {-4, 2, 45, 75, 25, 55, 40, 70}, {-3, 3, 30, 60, 30, 55, 30, 60}, {-9, -1, 55, 90, 20, 50, 25, 60}}},   /* 0 BOOM */
    {0x42, 1, 1, {{-2, 3, 35, 62, 50, 80, 55, 95}, {-1, 4, 35, 65, 50, 80, 55, 90}, {0, 4, 30, 55, 55, 80, 45, 80}, {-3, 5, 35, 60, 50, 75, 45, 80}}},    /* 1 PUNCH */
    {0x46, 1, 2, {{-1, 5, 5, 30, 40, 75, 40, 90}, {1, 7, 5, 28, 50, 85, 40, 85}, {1, 7, 14, 35, 55, 90, 30, 70}, {0, 9, 5, 30, 45, 80, 35, 80}}},         /* 2 DRY */
    {0x5C, 1, 1, {{-8, -2, 30, 65, 5, 30, 10, 60}, {-9, -3, 35, 70, 5, 32, 25, 70}, {-10, -3, 25, 65, 5, 35, 35, 80}, {-9, -2, 35, 70, 5, 40, 15, 60}}},   /* 3 DUST */
    {0x94, 1, 0, {{-3, 3, 35, 65, 35, 65, 30, 65}, {-3, 3, 38, 68, 35, 65, 40, 75}, {-2, 3, 35, 65, 40, 65, 35, 65}, {-5, 6, 40, 75, 35, 65, 30, 70}}},    /* 4 WOOD */
    {0x18, 0, 4, {{0, 6, 25, 60, 55, 90, 40, 90}, {0, 8, 25, 60, 60, 95, 50, 95}, {-6, 8, 15, 60, 55, 95, 20, 90}, {-2, 12, 20, 70, 55, 95, 30, 90}}},     /* 5 DIGI */
    {0x42, 1, 5, {{-4, 1, 45, 80, 60, 95, 80, 99}, {-3, 3, 45, 80, 60, 95, 70, 99}, {-2, 4, 30, 70, 60, 95, 60, 95}, {-7, 3, 40, 80, 55, 90, 60, 99}}},    /* 6 HARD */
    {0x00, 1, 8, {{-3, 3, 35, 75, 35, 75, 35, 75}, {-4, 6, 30, 75, 30, 80, 35, 80}, {-6, 8, 20, 65, 30, 80, 30, 80}, {-9, 12, 25, 80, 30, 80, 30, 80}}},   /* 7 SYNTH */
    {0x98, 1, 4, {{0, 5, 20, 50, 45, 80, 30, 70}, {3, 10, 20, 55, 60, 95, 30, 70}, {4, 12, 25, 80, 60, 95, 10, 50}, {4, 14, 55, 95, 55, 95, 30, 80}}},     /* 8 GLASS */
    {0x21, 1, 3, {{-5, 2, 80, 99, 25, 70, 40, 99}, {1, 8, 25, 55, 55, 90, 50, 90}, {3, 9, 14, 35, 60, 90, 25, 60}, {2, 12, 15, 50, 50, 85, 40, 80}}},       /* 9 LONG */
    {0xC4, 0, 3, {{2, 8, 5, 25, 25, 60, 5, 45}, {4, 12, 2, 22, 40, 80, 20, 60}, {4, 11, 12, 30, 60, 95, 15, 50}, {5, 15, 5, 30, 40, 80, 20, 60}}},          /* 10 CLICK */
    {0x5A, 1, 2, {{-5, 1, 40, 75, 20, 50, 60, 99}, {-7, 0, 50, 90, 25, 60, 50, 95}, {-7, 0, 45, 85, 20, 55, 50, 90}, {-9, 0, 50, 90, 20, 55, 40, 90}}},    /* 11 GRIT */
};
/* a layered voice's values, least and most (drum_voice.c DS_*: level pitch bend sweep decay drive wave; noise's level
 * filter cut reso decay claps space; metal's level band decay), by lane: KICK SNARE CLAP HATS, then TOM RIM BELL */
static const uint8_t DD_R[7][DS_NF][2] = {
    {{88, 99}, {14, 25}, {12, 48}, {3, 9}, {15, 26}, {0, 5}, {0, 1}, {0, 38}, {2, 2}, {50, 92}, {0, 1}, {4, 24}, {0, 0}, {0, 0}, {0, 0}, {7, 7}, {20, 20}},
    {{45, 85}, {36, 48}, {0, 14}, {2, 7}, {9, 16}, {0, 3}, {0, 1}, {82, 99}, {1, 2}, {55, 84}, {0, 1}, {42, 66}, {0, 0}, {0, 0}, {0, 38}, {3, 12}, {25, 48}},
    {{0, 0}, {42, 42}, {0, 0}, {5, 5}, {10, 10}, {0, 0}, {0, 0}, {88, 99}, {1, 1}, {52, 74}, {0, 2}, {48, 68}, {2, 5}, {0, 3}, {0, 0}, {7, 7}, {30, 30}},
    {{0, 0}, {60, 60}, {0, 0}, {0, 0}, {5, 5}, {0, 0}, {0, 0}, {50, 95}, {2, 2}, {78, 95}, {0, 1}, {32, 46}, {0, 0}, {0, 0}, {65, 99}, {6, 14}, {34, 50}},
    {{82, 97}, {34, 54}, {2, 20}, {4, 10}, {14, 22}, {0, 3}, {0, 1}, {0, 28}, {0, 1}, {30, 62}, {0, 1}, {8, 28}, {0, 0}, {0, 0}, {0, 0}, {7, 7}, {30, 30}},
    {{78, 96}, {60, 80}, {0, 20}, {0, 3}, {4, 11}, {0, 4}, {0, 1}, {15, 50}, {1, 1}, {60, 86}, {0, 2}, {4, 20}, {0, 0}, {0, 0}, {0, 25}, {2, 12}, {5, 20}},
    {{45, 78}, {58, 84}, {0, 4}, {0, 4}, {13, 23}, {0, 2}, {0, 1}, {0, 20}, {2, 2}, {70, 90}, {0, 0}, {5, 25}, {0, 0}, {0, 0}, {40, 85}, {0, 8}, {42, 74}},
};
static uint8_t dd_old[DS_NSET * DS_NF + DV_NLANE + 1u] XRAM_BSS;   /* the other side of a roll, with dc.v's lanes: the layer sets,
                                                         * LANES' levels, the trim */
static uint8_t dd_char;                                 /* the last roll's character + 1 */
static int32_t dc_rg(int32_t a, int32_t b) { return a + (int32_t)(dc_rand() % (uint32_t)(b - a + 1)); }
static uint32_t dc_in(uint32_t a, uint32_t b) { return a + dc_rand() % (b - a + 1u); }
static void dd_roll(track_t *t, uint32_t lanes)
{
    static const uint8_t G[DV_NLANE] = {0, 1, 1, 2, 2, 3, 3, 3}, SET[DV_NLANE] = {0, 1, 2, 3, 3, 4, 4, 4},
                         RC[DV_NLANE] = {0, 1, 2, 3, 3, 4, 5, 6};
    uint8_t b[DV_NLANE * DL_NF], s[DS_NSET * DS_NF];
    uint32_t tr = trk_index(t), l, f, k, n, c, kit = DV_NKIT, made = 0, busy = 0, hat = 0;
    uint32_t perc = DV_TOM + dc_rand() % 3u, cs = DD_SC[dc.style % DD_NSTYLE];
    int32_t ht = 0;
    const typeof(DD_C[0]) *C;
    for (k = 0; k < 40u; k++) {                         /* the character: another one when the STYLE has two */
        c = dc_rand() % DD_NC;
        if (((cs >> c) & 1u) && (c + 1u != dd_char || !(cs & (cs - 1u))))
            break;
    }
    if (k == 40u)
        for (c = 0; !((cs >> c) & 1u); c++)
            ;
    dd_char = (uint8_t)(c + 1u);
    C = &DD_C[c];
    for (k = 0; C->kits && kit == DV_NKIT; k++)         /* its machine */
        if ((C->kits >> (n = dc_rand() % DV_NKIT)) & 1u)
            kit = n;
    for (k = 0; k < DS_NSET; k++)
        for (f = 0; f < DS_NF; f++)
            s[k * DS_NF + f] = (uint8_t)ds_get(tr, k, f);
    for (l = 0; l < DV_NLANE; l++) {
        for (f = 0; f < DL_NF; f++)
            b[l * DL_NF + f] = (uint8_t)dl_get(tr, l, f);
        if (!((lanes >> l) & 1u) && dl_syn(b[l * DL_NF + DL_VOICE]) >= 0)
            busy |= 1u << dl_syn(b[l * DL_NF + DL_VOICE]);   /* (a layer set a lane left alone plays) */
    }
    for (l = 0; l < DV_NLANE; l++) {
        uint8_t v[DVT_COUNT + DV_NKIT];
        uint8_t *x = b + l * DL_NF;
        const dd_rng_t *R = &C->g[G[l]];
        uint32_t was = x[DL_VOICE], set = SET[l], syn;
        if (!((lanes >> l) & 1u))
            continue;
        syn = !((busy >> set) & 1u) && (l < DV_TOM || l == perc) && dc_rand() % 8u < C->syn;
        if (l == DV_HATO && ((lanes >> DV_HATC) & 1u))
            syn = made >> 3 & 1u;                       /* (the hats: the closed one's) */
        if (syn) {
            if (!((made >> set) & 1u))
                for (f = 0; f < DS_NF; f++)
                    s[set * DS_NF + f] = (uint8_t)dc_in(DD_R[RC[l]][f][0], DD_R[RC[l]][f][1]);
            made |= 1u << set;
            x[DL_VOICE] = (uint8_t)(DL_NVOICE + set);
        } else if (l == DV_HATO && hat)
            x[DL_VOICE] = (uint8_t)hat;
        else {
            n = 0;
            for (k = 0; C->own && k < DVT_COUNT; k++)
                if (DV_TYPE_LANE[k] == l)
                    v[n++] = (uint8_t)(1u + k);
            for (k = 0; k < DV_NKIT; k++)
                if ((C->kits >> k) & 1u)
                    v[n++] = (uint8_t)(1u + DVT_COUNT + k * DV_NLANE + l);
            for (k = 0; k < 8u; k++) {                  /* (its machine's three in five; not the piece there now) */
                x[DL_VOICE] = kit < DV_NKIT && dc_rand() % 5u < 3u ? (uint8_t)(1u + DVT_COUNT + kit * DV_NLANE + l) :
                              v[dc_rand() % n];
                if (x[DL_VOICE] != was)
                    break;
            }
            if (l == DV_HATC)                           /* (the open one of the same) */
                hat = x[DL_VOICE] > DVT_COUNT ? x[DL_VOICE] + 1u : 1u + DVT_HATO;
        }
        k = (uint32_t)dc_rg(R->t0, R->t1) & 0xFFu;
        if (l == DV_HATC)
            ht = (int8_t)k;
        else if (l == DV_HATO && ((lanes >> DV_HATC) & 1u))
            k = (uint32_t)ht & 0xFFu;
        x[DL_TUNE] = (uint8_t)(DL_DEF[DL_TUNE] + (int8_t)k);
        x[DL_DECAY] = (uint8_t)dc_in(R->d0, R->d1);
        if (l == DV_HATO)
            x[DL_DECAY] = (uint8_t)clamp((int32_t)x[DL_DECAY] + 25, 40, 99);
        x[DL_TONE] = (uint8_t)dc_in(R->n0, R->n1);
        x[DL_SNAP] = (uint8_t)dc_in(R->s0, R->s1);
        x[DL_STACK] = (uint8_t)(l == DV_SNARE && dc_rand() % 10u == 0u ? DV_CLAP + 1u : 0u);   /* (a clap on the snare, now and then) */
    }
    dl_set_all(tr, b);
    if (made)
        ds_set_all(tr, s);
    snd_lanes(t, lanes);
}
static void dd_swap(track_t *t)                         /* dd_old <-> the track's */
{
    uint32_t tr = trk_index(t), k, f;
    uint8_t s[DS_NSET * DS_NF], c;
    for (k = 0; k < DS_NSET; k++)
        for (f = 0; f < DS_NF; f++) {
            s[k * DS_NF + f] = dd_old[k * DS_NF + f];
            dd_old[k * DS_NF + f] = (uint8_t)ds_get(tr, k, f);
        }
    ds_set_all(tr, s);
    for (k = 0; k <= DV_NLANE; k++) {
        int16_t *p = &t->p[k < DV_NLANE ? P_LN0 + k : P_TRIM];
        c = dd_old[DS_NSET * DS_NF + k];
        dd_old[DS_NSET * DS_NF + k] = (uint8_t)*p;
        *p = k < DV_NLANE ? (int16_t)c : (int8_t)c;
    }
}
static void dd_keep(const track_t *t)
{
    uint32_t tr = trk_index(t), k, f;
    for (k = 0; k < DS_NSET; k++)
        for (f = 0; f < DS_NF; f++)
            dd_old[k * DS_NF + f] = (uint8_t)ds_get(tr, k, f);
    for (k = 0; k <= DV_NLANE; k++)
        dd_old[DS_NSET * DS_NF + k] = (uint8_t)t->p[k < DV_NLANE ? P_LN0 + k : P_TRIM];
}
static uint32_t dd_held(void)                           /* the lanes of the keys held (playing them) */
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        if (((fm1_in.notes >> k) & 1u) && kb_note[k] != KB_SILENT)
            m |= 1u << drum_lane(kb_note[k]);
    return m;
}
static int32_t dc_pm(int32_t a, int32_t b) { int32_t x = dc_rg(a, b); return dc_rand() & 256u ? x : -x; }   /* +- a..b */
static int16_t *dc_p(int16_t *n, uint32_t id)           /* parameter id's place in a roll */
{
    uint32_t i;
    for (i = 0; i < DC_N - 1u && dc_id(i) != id; i++)
        ;
    return n + i;
}
static int dc_cut(const param_desc_t *d) { return d->fmt == F_CUTOFF || str_eq(d->label, "CUT"); }
/* a value picked, not slid: a list, an interval, a sample, an FM6 voice: rolled -> 1 (x: in, out), or 0 a value to
 * slide; -1 left alone */
static int dc_pick(uint32_t e, const param_desc_t *d, int32_t *x)
{
    static const int8_t IV[10] = {0, 0, 12, -12, 7, -5, 5, 19, 24, -24};
    uint32_t k;
    int32_t y;
    if (str_eq(d->label, "SET") || (ENGINES[e] == &ENG_GRAIN && str_eq(d->label, "SRC"))) {
        for (k = 0; k < 8u; k++)
            if (!smp_set_missing((uint32_t)(y = dc_rg(d->min, d->max)))) {
                *x = y;
                return 1;
            }
        return -1;
    }
    if (str_eq(d->label, "SRC"))
        return -1;
    if (e == ENGI_FM6 && str_eq(d->label, "SLOT")) {
        for (k = 0; k < 12u; k++)
            if ((y = dc_rg(d->min, d->max)) != (int32_t)FM6_OWN && fm6_slot_ok(y)) {
                *x = y;
                return 1;
            }
        *x = (int32_t)(dc_rand() % FM6_NFACTORY);
        return 1;
    }
    if (e == ENGI_FM6 && str_eq(d->label, "ALG")) {     /* (0: the voice's own) */
        *x = dc_rand() % 3u ? 0 : dc_rg(1, d->max);
        return 1;
    }
    if (d->fmt == F_SEMI) {
        if (str_eq(d->label, "SHIFT"))                  /* (VOICE's formants, not its pitch) */
            *x = dc_rg(-9, 9);
        else if (d->label[0] == 'I')                    /* (TRIO's INT2 INT3) */
            *x = IV[dc_rand() % 10u];
        else                                            /* (SAMPLE GRAIN SLICE: the whole sound: octaves) */
            *x = IV[dc_rand() % 4u];
        return 1;
    }
    if (d->fmt == F_ENUM) {
        *x = dc_rg(d->min, d->max);
        return 1;
    }
    return d->max <= d->min || d->fmt == F_OCT || d->fmt == F_NOTE || d->fmt == F_BPM || d->fmt == F_STEPS ||
           d->fmt == F_DB ? -1 : 0;
}
/* WILD's start: a preset of engine e, one time in two crossed with another (the envelope and the sends one's, each of
 * its own values one's or the other's), then moved */
static void dc_base(uint32_t e, int16_t *n)
{
    static const uint8_t FXD[4] = {0, 24, 28, 36};      /* (ui.c apply_preset_to FX_DEF) */
    const engine_t *g = ENGINES[e];
    const preset_t *a, *b, *q;
    uint32_t i;
    if (!g->npresets)
        return;
    a = &g->presets[preset_orig(g, dc_rand() % g->npresets)];
    b = dc_rand() & 64u ? a : &g->presets[preset_orig(g, dc_rand() % g->npresets)];
    for (i = 0; i < sizeof DC_COM; i++)
        if (DC_COM[i] != P_VOICE)
            n[i] = TP[DC_COM[i]].def;
    q = dc_rand() & 64u ? a : b;
    for (i = 0; i < 4u; i++) {
        n[i] = q->env[i];
        n[11u + i] = (int16_t)(a->fx[i] ? a->fx[i] - 1 : FXD[i]);
    }
    n[4] = q->fenv;
    for (i = 0; i < 8u; i++) {
        const param_desc_t *d = param_desc_of(e, P_E0 + i);
        int32_t x = (dc_rand() & 64u ? a : b)->e[i], y = x, w = (d->max - d->min) * 14 / 100;
        int k = dc_pick(e, d, &y);
        if (k > 0 && (d->fmt == F_INT || dc_rand() % 5u < 2u))   /* (FM6's voice always; a list two in five) */
            x = y;
        else if (!k && w)
            x = clamp(x + dc_rg(-w, w), d->min, d->max);
        n[sizeof DC_COM + i] = (int16_t)x;
    }
}
/* one strong character, k of DT_* */
static void dc_trait(uint32_t e, int16_t *n, uint32_t k)
{
#define N(id) (*dc_p(n, id))
    uint32_t i, st;
    switch (k) {
    case DT_FILTER:                                     /* a filter that speaks: low, resonant, opened (or shut) by the ENV */
        N(P_ED_FLT) = (int16_t)(dc_rand() % 4u ? dc_rg(24, 60) : -dc_rg(15, 40));
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = param_desc_of(e, P_E0 + i);
            if (dc_cut(d))
                n[sizeof DC_COM + i] = (int16_t)(N(P_ED_FLT) > 0 ? dc_rg(28, 66) : dc_rg(80, 120));
            else if (str_eq(d->label, "RES"))
                n[sizeof DC_COM + i] = (int16_t)dc_rg(45, 105);
        }
        if (ENGINES[e] == &ENG_ANALOG)
            N(P_FTYPE) = (int16_t)dc_rg(0, 2);
        break;
    case DT_MOVE:                                       /* it never stands still */
        N(P_LRATE) = (int16_t)dc_rg(8, 92);
        N(P_LWAVE) = (int16_t)dc_rg(0, TP[P_LWAVE].max);
        N(P_LD_FLT) = (int16_t)dc_pm(14, 42);
        N(P_LD_SHP) = (int16_t)dc_pm(12, 45);
        break;
    case DT_DIRT:                                       /* SOFT HARD FOLD FUZZ (DRIVE TONE LEVEL) or CRUSH (BITS RATE LPF) */
        i = (uint32_t)dc_rg(IT_SOFT, IT_CRUSH);
        N(P_ITYPE) = (int16_t)i;
        N(P_IA) = (int16_t)(i == IT_CRUSH ? dc_rg(28, 90) : dc_rg(35, 105));
        N(P_IB) = (int16_t)(i == IT_CRUSH ? dc_rg(30, 105) : dc_rg(50, 120));
        N(P_IC) = (int16_t)(i == IT_CRUSH ? dc_rg(70, 127) : dc_rg(56, 80));
        N(P_IMIX) = (int16_t)dc_rg(55, 127);
        break;
    case DT_SWIRL:                                      /* PHASR FLANG CHOR (RATE DEPTH FDBK), wide */
        N(P_ITYPE) = (int16_t)dc_rg(IT_CRUSH + 1, IT_N - 1);
        N(P_IA) = (int16_t)dc_rg(8, 70);
        N(P_IB) = (int16_t)dc_rg(50, 127);
        N(P_IC) = (int16_t)dc_rg(20, 100);
        N(P_IMIX) = (int16_t)dc_rg(50, 110);
        N(P_SPRD) = (int16_t)dc_rg(40, 120);
        break;
    case DT_ZAP:                                        /* the pitch falls (or climbs) onto the note, gone at SUS 0 */
        N(P_ED_PIT) = (int16_t)(dc_rand() % 4u ? dc_rg(12, 63) : -dc_rg(12, 63));
        N(P_ATK) = 0;
        N(P_DEC) = (int16_t)dc_rg(28, 62);
        N(P_SUS) = 0;
        break;
    case DT_VIB:                                        /* a player's vibrato, notes sliding */
        N(P_LD_PIT) = (int16_t)dc_rg(1, 4);
        N(P_LWAVE) = (int16_t)dc_rg(0, 1);
        N(P_LRATE) = (int16_t)dc_rg(74, 90);
        N(P_GLIDE) = (int16_t)dc_rg(12, 60);
        break;
    case DT_RAW:                                        /* the engine's own values anywhere */
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = param_desc_of(e, P_E0 + i);
            int32_t x = n[sizeof DC_COM + i], y = d->max - d->min;
            int p = dc_pick(e, d, &x);
            if (!p)
                x = dc_cut(d) ? dc_rg(48, d->max) : dc_rg(d->min, d->max - (str_eq(d->label, "RES") ? y / 8 : 0));
            n[sizeof DC_COM + i] = (int16_t)x;
        }
        break;
    case DT_TREM:
        N(P_LD_AMP) = (int16_t)dc_rg(45, 105);
        N(P_LRATE) = (int16_t)dc_rg(35, 98);
        N(P_LWAVE) = (int16_t)dc_rg(0, TP[P_LWAVE].max);
        break;
    case DT_SPACE:
        N(P_DLY) = (int16_t)dc_rg(20, 95);
        N(P_REV) = (int16_t)dc_rg(65, 115);
        break;
    default:                                            /* SHAPE: another STYLE's envelope (ANY) */
        st = dc_rand() % (DC_NSTYLE - 1u);
        for (i = 0; i < 4u; i++)
            n[i] = (int16_t)dc_rg(127 * DC_SR[st][i][0] / 16, 127 * DC_SR[st][i][1] / 16);
        break;
    }
#undef N
}
/* a roll is heard: what makes each engine silent, bounded. Material that dies on its own (PHYS struck, SLICE) starts at
 * once and is not faded again; with a slow attack PHYS is bowed */
static void dc_safe(uint32_t e, int16_t *n)
{
    static const struct { char l[5]; uint8_t lo, hi; } B[] = {
        {"PW", 14, 114}, {"FREQ", 52, 127}, {"DENS", 40, 127}, {"SIZE", 24, 127}, {"ACC", 80, 127}, {"DAMP", 36, 118},
        {"BRIT", 28, 127}, {"DCAY", 48, 127}, {"TONE", 36, 127}, {"RES", 0, 112},
    };
    const engine_t *g = ENGINES[e];
    int16_t *q = n + sizeof DC_COM;
    uint32_t i, j;
    for (i = 0; i < 8u; i++) {
        const param_desc_t *d = param_desc_of(e, P_E0 + i);
        for (j = 0; j < NELEM(B); j++)
            if (str_eq(d->label, B[j].l) && d->max == 127 && (q[i] < B[j].lo || q[i] > B[j].hi))
                q[i] = (int16_t)dc_rg(B[j].lo, B[j].hi);
        if (dc_cut(d) && q[i] < 28)
            q[i] = (int16_t)dc_rg(28, 60);
    }
    if (e == ENGI_PHYS && n[0] > 24) {
        q[0] = PM_MODAL;
        if (q[6] < 70)
            q[6] = (int16_t)dc_rg(75, 120);
        q[2] = q[2] < 56 ? (int16_t)dc_rg(56, 120) : q[2];
    } else if (e == ENGI_PHYS || g == &ENG_SLICE) {
        n[0] = n[0] > 6 ? 6 : n[0];
        n[2] = n[2] < 100 ? 127 : n[2];
        *dc_p(n, P_ED_PIT) = 0;
    } else if (g == &ENG_GRAIN && n[1] < 64 && n[2] < 40) {   /* (short: short grains) */
        n[1] = (int16_t)dc_rg(76, 96);
        q[2] = (int16_t)dc_rg(24, 60);
    }
}
/* SYNTH: the engine rolled, another than e when there is one (its own order's; no drums, no slices of a break) */
static uint32_t dc_engine(uint32_t e)
{
    uint32_t k, x;
    for (k = 0; k < 40u; k++) {
        x = eng_vis(dc_rand() % NENG_SHOWN);
        if (x != e && x != ENGI_DRUM && ENGINES[x] != &ENG_SLICE && ENGINES[x]->npresets && eng_fits(song.sel, x))
            return x;
    }
    return e;
}
/* the track's engine e, its values n (DC's order) between dc_begin and dc_end: under a sound load's silence */
static void dc_begin(track_t *t, uint32_t e)
{
    if (e != t->eng_req % NENGINES)
        load_begin(t, LOAD_SOUND);                      /* (its automation follows, as an engine picked) */
    else
        snd_cut(t);                                     /* (what is held fades, then plays the new sound) */
}
static void dc_put(track_t *t, uint32_t e, const int16_t *n)
{
    uint32_t i, was = t->eng_req % NENGINES;
    fm1_irq_off();
    t->eng_req = (uint8_t)e;
    for (i = 0; i < DC_N; i++) {
        const param_desc_t *d = param_desc_of(e, dc_id(i));
        t->p[dc_id(i)] = (int16_t)clamp(n[i], d->min, d->max);
    }
    if (e != was)
        t->preset = t->user = 0;
    fm1_irq_on();
    if (e != was)
        fm6_track_loaded(t);
    else
        fm6_poll();                                     /* (FM6: its voice there before the notes) */
}
static void dc_end(track_t *t, uint32_t chg)            /* chg: the engine changed */
{
    if (chg) {
        lvl_skip = 1;                                   /* (its trim is there) */
        load_end(t);
        lvl_skip = 0;
        sync_reload = 1;
    } else
        snd_back(t);
}
/* one roll of engine e into n (the sound it starts from) */
static void dc_roll(uint32_t e, int16_t *n)
{
    uint32_t i, st = dc.style % DC_NSTYLE, m = 0, k, j;
    if (dc.dose >= 2u)
        dc_base(e, n);
    else
        for (i = 0; i < DC_N; i++) {
            const param_desc_t *d = param_desc_of(e, dc_id(i));
            int32_t r = d->max - d->min, lo = d->min, hi = d->max, v = n[i], w = r * (dc.dose ? 40 : 15) / 100, x = v;
            int p;
            if ((i >= DC_NOLD && i < sizeof DC_COM) || dc_id(i) == P_VOICE)
                continue;
            p = dc_pick(e, d, &x);
            if (p) {                                /* (MID: one in three) */
                n[i] = (int16_t)(p > 0 && dc.dose && !(dc_rand() % 3u) ? x : v);
                continue;
            }
            if (i < sizeof DC_COM && d->fmt == F_BIPCT) {   /* (around the middle) */
                lo = (d->min + d->max) / 2 - r / 2 * DC_HI[i] / 16;
                hi = (d->min + d->max) / 2 + r / 2 * DC_HI[i] / 16;
            } else if (i < sizeof DC_COM) {
                lo = d->min + r * DC_LO[i] / 16;
                hi = d->min + r * DC_HI[i] / 16;
            } else if (d->fmt == F_CUTOFF)
                lo = d->min + r * 6 / 16;           /* (never shut) */
            lo = v < lo ? v : lo;                   /* (a value past them: as far, no further) */
            hi = v > hi ? v : hi;
            n[i] = (int16_t)clamp(v + dc_rg(-w, w), lo, hi);
        }
    for (k = 0; k < dc.dose && k < 2u; k++) {                 /* the traits: MID one, WILD two */
        for (j = 0; j < 32u; j++) {
            i = dc_rand() % DT_N;
            if (((DC_ST[st] & ~m) >> i) & 1u)
                break;
        }
        if (j == 32u || (i == DT_SHAPE && (m & DT(ZAP))) || ((m & (DT(DIRT) | DT(SWIRL))) && (i == DT_DIRT || i == DT_SWIRL)))
            continue;                               /* (one INSERT; ZAP keeps its envelope) */
        m |= 1u << i;
        dc_trait(e, n, i);
    }
    if (n[2] && *dc_p(n, P_ED_PIT) && (m || dc.dose >= 2u))   /* (sustained: in tune) */
        *dc_p(n, P_ED_PIT) = 0;
    for (j = 0; st && j < 7u; j++) {                /* the STYLE's ranges: a value outside brought in */
        i = DC_SI[j];
        if (m & DT(SPACE) && j >= 5u && st != 3u)
            continue;
        {
            int32_t lo = 127 * DC_SR[st - 1u][j][0] / 16, hi = 127 * DC_SR[st - 1u][j][1] / 16;
            if (n[i] < lo || n[i] > hi)
                n[i] = (int16_t)dc_rg(lo, hi);
        }
    }
    if ((m & DT(ZAP)) && st)
        n[2] = 0;
    if (st == 3u)                                   /* BASS: its filter half shut at most */
        for (i = 0; i < 8u; i++)
            if (dc_cut(param_desc_of(e, P_E0 + i)) && n[sizeof DC_COM + i] > 80)
                n[sizeof DC_COM + i] = (int16_t)dc_rg(40, 80);
    if (st == DC_DRONE) {                           /* DRONE: held at full, always moving, slowly */
        if (n[6] > 44)
            n[6] = (int16_t)dc_rg(4, 44);
        if (!n[8] && !n[9])
            n[8u + (dc_rand() >> 9 & 1u)] = (int16_t)dc_pm(12, 34);
        if (e == ENGI_SAMPLE)
            n[sizeof DC_COM + 3u] = 1;              /* (LOOP) */
    }
    if (m & DT(DIRT))                               /* (one dirt at a time) */
        n[11] = n[11] > 24 ? 24 : n[11];
    if (dc.dose >= 2u)
        dc_safe(e, n);
    if (DC_SV[st] != 0xFFu)
        *dc_p(n, P_VOICE) = DC_SV[st];
}
#define DC_TRIES 5u
static void dc_swap(void);
static void dc_knob(int32_t s)                          /* KNOB 4 */
{
    track_t *t = TSEL;
    uint32_t i, e = t->eng_req % NENGINES;
    if (fm1_ms - dc.t < DC_MS)
        return;
    dc.t = fm1_ms;
    if (dc.ok && dc.eng == e && (s < 0) == dc.b) {      /* (left on the roll, right on the one before: the other) */
        dc_swap();
        return;
    }
    if (s < 0)
        return;
    if (e == ENGI_DRUM) {                               /* (the lanes, the one before kept: dc.v's bytes) */
        uint8_t *o = (uint8_t *)dc.v;
        uint32_t tr = song.sel % NTRK, l, f, m = dd_held();
        for (l = 0; l < DV_NLANE; l++)
            for (f = 0; f < DL_NF; f++)
                o[l * DL_NF + f] = (uint8_t)dl_get(tr, l, f);
        dc.eng = (uint8_t)e;
        dc.ok = 1;
        dc.b = 1;
        snd_cut(t);
        dd_keep(t);
        dd_roll(t, m ? m : 0xFFu);
        (void)snd_level(t);
        snd_back(t);
        ui.force = 1;
        if (!m)
            dc_hear();
        return;
    }
    {
        int16_t n[DC_N], best[DC_N];
        uint32_t k, chg, t0 = fm1_ticks();
        int32_t need = 0, least = 0;
        for (i = 0; i < DC_N; i++) {
            n[i] = t->p[dc_id(i)];
            dc.v[i] = (int8_t)n[i];
        }
        dc.eng = (uint8_t)e;
        dc.ok = 1;
        dc.b = 1;
        dc.eng2 = (uint8_t)e;
        if (dc.dose >= 3u)
            e = dc_engine(e);
        dc.eng = (uint8_t)e;
        chg = e != t->eng_req % NENGINES;
        dc_begin(t, e);
        for (k = 0; k < DC_TRIES; k++) {                /* (one too weak to be heard well: again, else the best) */
            for (i = 0; i < DC_N; i++)
                n[i] = dc.v[i];
            dc_roll(e, n);
            dc_put(t, e, n);
            need = snd_level(t);
            if (!k || need < least) {
                least = need;
                for (i = 0; i < DC_N; i++)
                    best[i] = t->p[dc_id(i)];
            }
            if (need <= LV_WEAK || fm1_ticks() - t0 > 250000u * FM1_TICKS_PER_US)
                break;
        }
        if (need > least)
            dc_put(t, e, best);
        dc_end(t, chg);
    }
    ui.force = 1;
    dc_hear();
}
static void dc_swap(void)                               /* the sound before the roll / the roll */
{
    track_t *t = TSEL;
    uint32_t i;
    if (!dc.ok || dc.eng != t->eng_req % NENGINES) {
        dc.ok = 0;
        return;
    }
    if (dc.eng == ENGI_DRUM) {                          /* (the lanes: bytes) */
        uint8_t *o = (uint8_t *)dc.v, cur[DV_NLANE * DL_NF];
        uint32_t tr = song.sel % NTRK, l, f;
        for (l = 0; l < DV_NLANE; l++)
            for (f = 0; f < DL_NF; f++)
                cur[l * DL_NF + f] = (uint8_t)dl_get(tr, l, f);
        snd_cut(t);
        dl_set_all(tr, o);
        dd_swap(t);
        snd_back(t);
        memcpy(o, cur, sizeof cur);
        dc.b ^= 1u;
        ui.force = 1;
        dc_hear();
        return;
    }
    {
        int16_t n[DC_N];
        for (i = 0; i < DC_N; i++) {
            n[i] = dc.v[i];
            dc.v[i] = (int8_t)t->p[dc_id(i)];
        }
        i = dc.eng;
        dc.eng = dc.eng2;
        dc.eng2 = (uint8_t)i;
        {
            uint32_t chg = dc.eng != t->eng_req % NENGINES;
            dc_begin(t, dc.eng);
            dc_put(t, dc.eng, n);
            dc_end(t, chg);
        }
    }
    dc.b ^= 1u;
    ui.force = 1;
    dc_hear();
}

/* GLO TAP: from the third tap the tempo of the taps (the last 4); 2 s without one starts over. INT clock only */
static void glo_tap(void)
{
    uint32_t n = lys.ntap, i;
    if (song.g[G_CLOCK]) {
        ui_message("TAP: CLK IS EXT");
        return;
    }
    if (n && fm1_ms - lys.tap[n - 1u] > 2000u)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            lys.tap[i] = lys.tap[i + 1u];
        n = 3;
    }
    lys.tap[n++] = fm1_ms;
    lys.ntap = (uint8_t)n;
    if (n >= 3u && lys.tap[n - 1u] != lys.tap[0]) {
        song.g[G_BPM] = (int16_t)clamp((int32_t)(60000u * (n - 1u) / (lys.tap[n - 1u] - lys.tap[0])),
                                       GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}

static uint32_t ly_rows(uint32_t l) { return l == LAYER_REC ? 7u : 5u; }   /* (Dah) GLO SEQ REC: their lists' rows */
/* (Dah) SEQ: F3 CLEAR ALL (the dialog closes the layer); the other keys nothing. The PRESETS knob: QUANTIZE */
static void seq_key(uint32_t p)                         /* (Dah: 0 CLEAR TRACK, 1 CLEAR PATTERN: every track's) */
{
    if (p > 1u)
        return;
    if (chain_busy())
        ui_message("STOP TO EDIT");
    else
        confirm_open(CF_CLEAR_PAT, ps_num(song.sel) | (p ? 0x80u : 0u));
}
static void seq_row(int32_t s)                         /* (Dah) KNOB 1: the list's rows (GLO, SEQ, REC), gliding */
{
    uint32_t was = lys.sq_row;
    lys.sq_row = (uint8_t)clamp((int32_t)lys.sq_row + (s > 0 ? 1 : -1), 0, (int32_t)ly_rows(ui.ly) - 1);
    ml_glide(was, lys.sq_row);
    ui.force = 1;
}
static void seq_presets(int32_t s)                     /* (Dah) KNOB 2, PRESETS: the row picked's value (LEN DIV QUANTIZE) */
{
    if (chain_busy())
        ui_message("STOP TO EDIT");
    else if (lys.sq_row <= 1u) {
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(FAM_SEQ);
        page_over = &LY_SEQ_LEN;
        edit_param(lys.sq_row, s);
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    } else if (lys.sq_row == 2u)
        qz_turn(TSEL, s);
    else                                                /* (Dah) CLEAR TRACK / PATTERN: KNOB 2 turned asks it (the dialog) */
        seq_key(lys.sq_row - 3u);
    ui.force = 1;
}

/* REC's settings, row r (G3 A3 B3, KNOB 1..3): CLICK, COUNT-IN, CLICK LEVEL as MENU > AUDIO steps them (ui.c rp_*) */
static const uint8_t RL_F[3] = {RP_CLICK, RP_COUNTIN, RP_LEVEL};
/* (Dah) rows 3, 4, 6, a bit of ui.c ui_leds_inv each: LOOP CUE (its bit says OFF), REC MODE OVERDUB / REPLACE, LIVE
 * CLICK; row 5 two: CLICK OUT SOUND / VISUAL / BOTH (the click and the count-in heard, the screen flashing, or both) */
static const uint8_t RL_BIT[4] = {REC_NOCUE, REC_REPLACE, REC_CLKOUT, REC_LIVECLK};
static const char *const CLKOUT_N[3] = {"SOUND", "VISUAL", "BOTH"};
static const char *rl_name(uint32_t r, uint32_t v)
{
    return r == 4u ? (v ? "REPLACE" : "OVERDUB") : r == 5u ? CLKOUT_N[v % 3u] : r >= 3u ? (v ? "ON" : "OFF") :
           (r == 0u ? CLICK_N : r == 1u ? COUNTIN_N : CLKLVL_N)[v % 3u];
}
static uint32_t rl_get(uint32_t r)
{
    return r == 5u ? (ui_leds_inv & REC_CLKOUT) >> 2 : r >= 3u ? ((ui_leds_inv & RL_BIT[r - 3u]) != 0u) ^ (r == 3u) :
           rp_get(RL_F[r]);
}
static void rec_set(uint32_t r, uint32_t v)
{
    if (v == rl_get(r))
        return;
    if (r == 5u)
        ui_leds_inv = (uint8_t)((ui_leds_inv & ~REC_CLKOUT) | v << 2);
    else if (r >= 3u)
        ui_leds_inv ^= RL_BIT[r - 3u];
    else
        rp_put(RL_F[r], v);
    lys.rp_dirty = 1;
}
static void rec_key(uint32_t p)
{
    uint32_t r = p - 1u, v;
    if (p == 0u)                                        /* (Dah: no CLEAR here: SEQ's) */
        return;
    v = (rp_get(RL_F[r]) + 1u) % 3u;                    /* the next value, round (Dah: COUNT-IN OFF / ON / NOTE) */
    rec_set(r, v);
    ui_say(r == 2u ? "CLICK LEVEL " : r ? "COUNT-IN " : "CLICK ", rl_name(r, v));
}

/* FX: the effects' names (the message; NONE: PF_N) and the map's cells' */
static const char *const PF_NAME[PF_NFX + 1] = {"REPEAT 1/8", "REPEAT 1/16", "REPEAT 1/32", "REVERSE", "LPF", "HPF",
    "TAPE STOP", "FREEZE", "OCT UP", "OCT DN", "FLANGER", "PHASER", "REV THROW", "ECHO THROW", "NONE"};
static const char *const PF_CELL[PF_NFX] = {"1/8", "1/16", "1/32", "REV", "LPF", "HPF", "STOP", "FRZ", "OCT+", "OCT-",
    "FLNG", "PHSR", "VERB", "ECHO"};
static const char W_NOTE[16] = {'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'A', 'B', 'C', 'D', 'E', 'F', 'G'};
/* each pass: the map from the settings to the ISR (a change: seq.c makes a key held take its new effect) */
static void fx_map_sync(void)
{
    uint32_t p, e;
    for (p = 0; p < PF_KEYS; p++)
        if (perf_map[p] != (e = perf_map_of(fx_keys, p))) {
            perf_map[p] = (uint8_t)e;
            perf_remap = 1;
        }
}
/* the white key PRESETS assigns: the last pressed in the FX layer, while still held (+ 1; 0 none) */
static uint32_t fx_key_held(void)
{
    return lys.fxk && ui.ly == LAYER_FX && ((kb_layer >> (lys.fxk - 1u)) & 1u) ? lys.fxk : 0u;
}
/* "B4 FLANGER": white key k's note (F3 .. G5) and effect e */
static void fx_say(uint32_t k, uint32_t e, const char *tail)
{
    uint32_t p = key_place(k);
    char n[4] = {W_NOTE[p % 16u], (char)('3' + (p >= 4u) + (p >= 11u)), ' ', 0};
    ui_say(n, PF_NAME[e < PF_NFX ? e : PF_NFX]);
    str_cpy(ui.msg + str_len(ui.msg), tail, sizeof ui.msg - str_len(ui.msg));
}
/* PRESETS turned (s) in the FX layer: the key held steps through NONE and the effects, round; none held: how */
static void fx_assign(int32_t s)
{
    uint32_t k = fx_key_held(), p, i, n = PF_NFX + 1u;
    if (!k) {
        ui_message("HOLD A KEY: ASSIGN");
        return;
    }
    p = key_place(--k);
    i = perf_map_of(fx_keys, p);                        /* (the list: NONE, then the effects in order) */
    i = i < PF_NFX ? i + 1u : 0u;
    i = (i + (s > 0 ? 1u : n - 1u)) % n;
    perf_map_put(fx_keys, p, i ? i - 1u : PF_N);
    lys.rp_dirty = 1;
    fx_map_sync();
    fx_say(k, i ? i - 1u : PF_N, "");
    ui.force = 1;
}
/* EDIT with a key held in the FX layer: its default effect back */
static void fx_default(void)
{
    uint32_t k = fx_key_held(), p;
    if (!k)
        return;
    p = key_place(--k);
    perf_map_put(fx_keys, p, PF_DEF[p]);
    lys.rp_dirty = 1;
    fx_map_sync();
    fx_say(k, PF_DEF[p], " (DEF)");
    ui.force = 1;
}

/* 1.4.1 ENGINE QUICK ACTIONS: the EDIT layer's black keys (1..11: F#3 .. F#5) do what the selected track's engine
 * offers there: EQA, per engine up to 11, black key n the n-th; past them (and on an engine with none) a key is dark
 * and does nothing. An action: its cell's name, HOLD (on while its key is held: act down, then up; a corner triangle,
 * breathes) or SET (act on each press), its handler and its LED (on: lit). They are performance state: no sound load,
 * not recorded. A new engine's actions: a table and its row in EQA.
 *   DRUM  1..8 MUTE of the lanes KICK .. BELL (eng_drum.c drum_mute; the cells the kit's names), latched: lit =
 *         sounding, dark = muted (as GLO's track mutes); the cell of a muted lane as a muted track's (KEY) */
enum { EQ_SHOW_SEL, EQ_SHOW_MUTE };                /* the cell: on = the selection's fill; on = idle, off = KEY */
typedef struct {
    uint8_t kind, show, arg;                       /* LK_HOLD / LK_SET, EQ_SHOW_*, the handler's argument */
    const char *(*name)(const track_t *t, uint32_t arg);   /* the cell's (2 .. 3 characters) */
    void (*act)(track_t *t, uint32_t arg, uint32_t down);  /* SET: pressed (down 1); HOLD: pressed, let go (0) */
    uint32_t (*on)(const track_t *t, uint32_t arg);        /* the LED lit, the cell's state */
} eqa_t;
typedef struct { uint8_t eng, n; const eqa_t *a; } eqa_set_t;

static void eqa_drum_mute(track_t *t, uint32_t l, uint32_t down)
{
    uint32_t k = trk_index(t) % NPART;
    if (!down)
        return;
    drum_mute[k] ^= (uint8_t)(1u << l);
    ui_say(drum_lane_name(t, l), (drum_mute[k] >> l) & 1u ? " MUTED" : " ON");
}
static uint32_t eqa_drum_on(const track_t *t, uint32_t l) { return !((drum_mute[trk_index(t) % NPART] >> l) & 1u); }
#define EQA_LANE(l) {LK_SET, EQ_SHOW_MUTE, l, drum_lane_abbr, eqa_drum_mute, eqa_drum_on}
static const eqa_t EQA_DRUM[NLANE] = {EQA_LANE(0), EQA_LANE(1), EQA_LANE(2), EQA_LANE(3), EQA_LANE(4), EQA_LANE(5),
    EQA_LANE(6), EQA_LANE(7)};
static const eqa_set_t EQA[] = {
    {ENGI_DRUM, NLANE, EQA_DRUM},
};
typedef char eqa_fits[NLANE <= 11 ? 1 : -1];       /* (11 black keys) */

static uint32_t eqa_count(const track_t *t)        /* the actions of t's engine (black keys 1..n) */
{
    uint32_t i, e = t->eng_req % NENGINES;
    for (i = 0; i < NELEM(EQA); i++)
        if (EQA[i].eng == e)
            return EQA[i].n;
    return 0;
}
static const eqa_t *eqa_of(const track_t *t, uint32_t p)   /* black key p's (0 = F#3), 0 none */
{
    uint32_t i, e = t->eng_req % NENGINES;
    for (i = 0; i < NELEM(EQA); i++)
        if (EQA[i].eng == e)
            return p < EQA[i].n ? &EQA[i].a[p] : 0;
    return 0;
}
/* black key k (its place p) pressed in the EDIT layer */
static void eqa_key(uint32_t k, uint32_t p)
{
    const eqa_t *a = eqa_of(TSEL, p);
    if (!a)
        return;
    if (a->kind == LK_HOLD)
        lys.eqh |= 1u << k;
    a->act(TSEL, a->arg, 1);
    ui.force = 1;
}
/* each pass: the HOLD actions whose keys were let go */
static void eqa_release(void)
{
    uint32_t r = lys.eqh & ~kb_layer, k;
    const eqa_t *a;
    lys.eqh &= ~r;
    for (k = 0; r && k < 27u; k++)
        if (((r >> k) & 1u) && (a = eqa_of(TSEL, key_place(k))) != 0 && a->kind == LK_HOLD) {
            a->act(TSEL, a->arg, 0);
            ui.force = 1;
        }
}
/* the map's signature of the actions: their LEDs and names */
static uint32_t eqa_sig(void)
{
    uint32_t i, n = eqa_count(TSEL), h = n;
    for (i = 0; i < n; i++) {
        const eqa_t *a = eqa_of(TSEL, i);
        h = h * 33u + a->on(TSEL, a->arg) + (uint32_t)(uintptr_t)a->name(TSEL, a->arg) * 7u;
    }
    return h;
}

/* a key pressed in layer l (k: 0 = F3 .. 26 = G5) */
static void layer_key(uint32_t l, uint32_t k)
{
    uint32_t p = key_place(k);
    if (l == LAYER_FX) {
        if (!key_black(k) && p < PF_KEYS)
            lys.fxk = (uint8_t)(k + 1u);                /* (PRESETS assigns it while held) */
    } else if (l == LAYER_GLO) {                        /* (Dah: the mutes, solos on MIXER; LEARN a row) */
        if (key_black(k)) {
        } else if (p == 7u) {
            glo_tap();
        } else if (p == 5u) {
            ml_toggle();                                /* D4: MIDI LEARN on / off (its row too) */
        } else if (p == 6u) {
            lys.fill |= 1u << k;                        /* E4: FILL while held (layer_keys) */
        }
    } else if (l == LAYER_SCL) {
        TSEL->p[P_ROOT] = (int16_t)((k + 5u) % 12u);    /* the key's note name (F3 = F) */
    } else if (l == LAYER_EDIT) {                       /* (Dah) DESIGN: the keys play (seq.c), nothing here */
    } else if (l == LAYER_REC) {
        if (!key_black(k) && p < 4u)
            rec_key(p);
    } else if (l == LAYER_SEQ) {
        if (!key_black(k))
            seq_key(p);
    }
}
/* each pass: the keys the layer got now; then GLO's solo: the tracks of its keys still held (perform.c) */
static void layer_keys(uint32_t keys)
{
    uint32_t k, l = layer_open() ? layer_open() : ui.layer, s = 0;
    for (k = 0; keys && k < 27u; k++)
        if ((keys >> k) & 1u)
            layer_key(l, k);
    if (lys.eqh)
        eqa_release();
    lys.solo &= kb_layer;
    lys.fill &= kb_layer;
    if (seq_fill != (lys.fill != 0u)) {                 /* (1.5.5: the steps' FILL / !FILL from the next step) */
        seq_fill = (uint8_t)(lys.fill != 0u);
        ui.force = 1;
    }
    for (k = 0; k < 27u; k++)
        if ((lys.solo >> k) & 1u)
            s |= 1u << (trk_bank() + key_place(k));    /* (the bank's tracks) */
    perf_solo = (uint8_t)(s | mix_solo);                /* (Dah: and MIXER's SOLO, kept) */
}

/* KNOB 1..4 in the open layer: its own (FX macros, GLO levels, EDIT's sound), else the four of its page */
static void layer_knob(uint32_t k, int32_t s)
{
    uint32_t l = layer_open();
    if (l == LAYER_FX) {                                /* perform.c perf_k, not recorded */
        if (k == 3u && !perf_harm_on())
            s = -s;                                     /* DEPTH (100 - perf_k[3]) rises to the right (#40: it fell) */
        perf_k[k] = (int8_t)clamp(perf_k[k] + accel(EN_K1 + k, s, k ? 100 : 200), k ? 0 : -100, 100);   /* (#126) */
    } else if (l == LAYER_GLO) {                        /* (Dah) as SEQ: KNOB 1 the rows, KNOB 2 the row's value */
        if (k == 0u) {
            seq_row(s);
        } else if (k == 1u && lys.sq_row == 4u) {
            ml_toggle();                                /* MIDI LEARN on / off (midi_learn.c) */
        } else if (k == 1u) {
            uint32_t g = GLO_G[lys.sq_row % 4u];
            int32_t d = g == G_BPM ? accel(EN_K2, s, GP[g].max - GP[g].min) : g == G_SWING ? (s > 0 ? 5 : -5) : s > 0 ? 1 : -1;
            if (g == G_CLOCK && song.playing)
                ui_message("STOP TO CHANGE");
            else
                song.g[g] = (int16_t)clamp(song.g[g] + d, GP[g].min, GP[g].max);
        }
    } else if (l == LAYER_EDIT) {                       /* ENG, No. */
        if (k == 0u)
            edit_load(eng_step(TSEL->eng_req, s), 0);
        else if (k == 1u)
            dc.style = (uint8_t)clamp((int32_t)(dc.style % dc_nstyle()) + (s > 0 ? 1 : -1), 0, (int32_t)dc_nstyle() - 1);   /* (Dah) the STYLE */
        else if (k == 3u)
            dc_knob(s);                                 /* (Dah) DICE */
        else if (TSEL->eng_req % NENGINES == ENGI_DRUM)
            dh_set(song.sel, (uint32_t)clamp((int32_t)dh_get(song.sel) + (s > 0 ? 1 : -1), 0, 7));   /* .. DRUM: HUMAN */
        else
            dc.dose = (uint8_t)clamp((int32_t)dc.dose + (s > 0 ? 1 : -1), 0, 3);   /* .. its dose */
    } else if (l == LAYER_REC) {                        /* (Dah) as SEQ: KNOB 1 the rows, KNOB 2 the row's value (CLEAR: asked) */
        if (k == 0u) {
            seq_row(s);
        } else if (k == 1u)
            rec_set(lys.sq_row, (uint32_t)clamp((int32_t)rl_get(lys.sq_row) + (s > 0 ? 1 : -1), 0,
                                                 lys.sq_row >= 3u && lys.sq_row != 5u ? 1 : 2));
    } else if (l == LAYER_SEQ && k == 0u) {            /* (Dah) SEQ: KNOB 1 the rows */
        seq_row(s);
    } else if (l == LAYER_SEQ && k == 1u) {            /* (Dah) .. KNOB 2 the row's value */
        seq_presets(s);
    } else if (l) {                                     /* the page's knobs, wherever the page is */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        edit_param(k, s);
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    }
}

/* PLAY with GLO held open: RESTART (from the top, playing on); stopped: PLAY. 1 = done here. GLO's lock is not
 * held: PLAY starts and stops there as in every layer (#183: locked, PLAY restarted and never stopped) */
static int layer_play(void)
{
    if (layer_open() != LAYER_GLO || !(fm1_in.buttons & ly_bit(LAYER_GLO)) || chain.armed)
        return 0;
    if (song.g[G_CLOCK] && song.playing) {
        ui_message("RESTART: CLK IS EXT");
        return 1;
    }
    if (chain.running && !chain_seek_req) {             /* (Dah) the song playing: from SONG's GRID (its line) */
        chain_seek_req = 1;
        transport_req = 2;
    } else if (!song.playing && !ui.home && cur_page()->graph == GR_SONG)
        chain_play_ui();
    else
        transport_req = song.playing ? 3u : 1u;
    return 1;
}

/* OCT- / OCT+ pressed with a SET layer's button down (FX LATCH: FX's) before it opened: a combo, so it opens now,
 * before oct_taps and layer_oct read it (else the press was nobody's: no ALL OFF, no octave) */
static void layer_oct_open(uint32_t pressed)
{
    uint32_t l = ui.ly, oct = 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
    if ((pressed & oct) && l && !(ui.ly_t0 & (LY_OPEN | LY_DEAD)) && layer_held() &&
        (LAYERS[l].kind == LK_SET || (l == LAYER_FX && perf_latch_on))) {
        ui.ly_t0 |= LY_OPEN | LY_COMBO;
        layer_opened(l);
    }
}

/* OCT- / OCT+ in a SET layer: no octave (FX LATCH: OCT- all off). Returns the taps left */
/* (Dah) OCT- held in GLO, REC or SEQ's menu: its settings back to their defaults (GLO: TEMPO SWING TUNE CLOCK, MIDI
 * LEARN off; REC: CLICK COUNT-IN LEVEL, REC STARTS PLAY off; SEQ: the track's LEN DIV SWING GATE QUANTIZE) */
static void layer_reset(uint32_t l)
{
    uint32_t k;
    if (l == LAYER_GLO) {
        for (k = 0; k < 4u; k++)
            song.g[GLO_G[k]] = GP[GLO_G[k]].def;
        if (ui.ml.on)
            ml_toggle();
    } else if (l == LAYER_REC) {
        ui_rec_prefs &= 0xC0u;                          /* (the three fields 0: their defaults; bits 6, 7 the MENU's) */
        ui_leds_inv &= (uint8_t)~REC_BITS;
        rp_apply();
        lys.rp_dirty = 1;
    } else if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return;
    } else {
        for (k = P_SLEN; k <= P_SGATE; k++)
            TSEL->p[k] = TP[k].def;
        qz_all(TP[P_SQNT].def);
    }
    ui_message("SETTINGS RESET");
    ui.force = 1;
}
static uint32_t layer_oct(uint32_t pressed, uint32_t oct)
{
    static uint32_t rs_ms;
    uint32_t lo = layer_open();
    if (lo && (lo == LAYER_GLO || lo == LAYER_REC || lo == LAYER_SEQ) && ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u)) {
        if (!rs_ms)
            rs_ms = fm1_ms | 1u;
        else if (rs_ms != 2u && (int32_t)(fm1_ms - rs_ms) >= 700) {
            layer_reset(lo);
            rs_ms = 2u;                                 /* (once a hold) */
        }
    } else
        rs_ms = 0;
    {   /* (Dah) DESIGN: OCT- held INIT, OCT+ held CLEAN INIT (their dialogs); tapped, the octave */
        static uint32_t ed_ms;
        uint32_t b = ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1;
        if (lo != LAYER_EDIT || (b != 1u && b != 2u))
            ed_ms = 0;
        else if (!ed_ms)
            ed_ms = fm1_ms | 1u;
        else if (ed_ms != 2u && (int32_t)(fm1_ms - ed_ms) >= 700) {
            ed_ms = 2u;
            if (b == 1u)
                oct_dn_used = 1;
            else
                oct_up_used = 1;
            if (chain_busy())
                ui_message("STOP TO EDIT");
            else
                confirm_open(b == 1u ? CF_INIT_SOUND : CF_CLEAN_SOUND, song.sel);
        }
    }
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], mine;
    if (layer_set_open() && lo != LAYER_EDIT)
        lys.oct |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    mine = oct & lys.oct;
    if ((mine & 2u) && lys.l == LAYER_SEQ) {           /* (Dah) SEQ: OCT+ nothing (no APPLY: QUANTIZE plays as set;
                                                         * CLEAR ALL: KNOB 2) */
    } else if ((mine & 2u) && lys.l == LAYER_SEQ) {     /* (Dah) SEQ: OCT+ APPLY, QUANTIZE written */
        if (chain_busy())
            ui_message("STOP TO EDIT");
        else
            (void)qz_apply(&trk[lys.trk % NTRK]);
        ui.force = 1;
        mine &= ~2u;
    }
    if ((mine & 1u) && lys.l == LAYER_FX) {            /* (FX LATCH) OCT-: every effect and macro off */
        perf_latched = 0;
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
        ui_message("FX ALL OFF");
    }                                                   /* (the other SET layers: OCT- eaten; held: layer_reset) */
    lys.oct &= (uint8_t)(((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1);
    return oct & ~mine;
}

/* --------------------------------------------------------- the LEDs --- */
/* lit = in effect now (held, the value, a track sounding), breathing = can be pressed (*br: dark .. ~60 % and
 * back, ~1.1 s, hal/fm1_input.h fm1_led_breath; was a hard 250 ms blink, #119), dark = nothing there */
static uint32_t layer_leds(uint32_t *br)
{
    uint32_t k, m = 0, n = 0, l = ui.layer, held = perf_held | perf_latched, ok = perf_avail();
    uint32_t mask = scale_mask(TSEL), root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    const eqa_t *a;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), b = (uint32_t)key_black(k), on = 0, can = 0, e;
        if (l == LAYER_FX) {                            /* effects breathe, held lit, a too-long REPEAT dark */
            e = perf_key(k);
            can = e < PF_N && ((ok >> e) & 1u);
            on = can && ((held >> e) & 1u);
        } else if (l == LAYER_GLO) {                    /* (Dah) FILL (held lit), TAP breathe */
            on = !b && ((p == 6u && seq_fill) || (p == 5u && ui.ml.on));
            can = !b && (p == 5u || p == 6u || (p == 7u && !song.g[G_CLOCK]));
        } else if (l == LAYER_SCL) {                    /* the root lit, the scale's notes breathe */
            e = (k + 5u + 12u - root) % 12u;
            on = e == 0u;
            can = (mask >> e) & 1u;
        } else if (l == LAYER_EDIT && !b) {             /* the engine lit, the others and INIT breathe */
            on = p < NENG_SHOWN && p < LY_INIT && eng_vis(p) == TSEL->eng_req % NENGINES;
            can = p < NENG_SHOWN && p < LY_INIT ? 1u : (p == LY_INIT || p == LY_CLEAN) && !chain_busy();
        } else if (l == LAYER_EDIT && (a = eqa_of(TSEL, p)) != 0) {   /* the quick actions: on lit (DRUM: sounding), */
            on = a->on(TSEL, a->arg) != 0u;             /* a HOLD one off breathes, none dark */
            can = a->kind == LK_HOLD;
        } else if (l == LAYER_SEQ) {                    /* (Dah) CLEAR ALL breathes (not while a song plays) */
            can = !b && p == 0u && !chain_busy();
        } else if (l == LAYER_REC && !b && p < 4u) {    /* a setting on (LEVEL: the click on) lit, the rest breathe; */
            on = p == 1u ? rp_get(RP_CLICK) != 0u : p == 2u ? rp_get(RP_COUNTIN) != 0u :   /* CLEAR: something to */
                 p == 3u && rp_get(RP_CLICK) != 0u;    /* clear, not while a song plays */
            can = p != 0u;                              /* (Dah: no CLEAR: SEQ's) */
        }
        m |= on << k;
        n |= (can & !on) << k;
    }
    if (br)
        *br = n;
    return m;
}

/* ------------------------------------------------------ the overlay --- */
/* One template, every menu's (Dah: as the MENU's): HOME's header with the menu's name (FX, GLO, SCL, EDIT, SEQ, REC;
 * the lock when held open), the cards KNOB 1..4 as HOME's knobs, the panel to the footer band (graph_y, graph_h): a
 * list (GLO SEQ REC: ui_menu.c ml_draw) or the map of the keys as cells filling it (the key's note name, a Fukiai
 * icon, a name; FX's 16 white keys: the note and the effect's short name, 4 a row); the footer the keys and buttons
 * (never a knob: the cards say them). A cell: RAISE
 * (can be pressed), the selection's fill (the value now, SET), the accent (held, HOLD), DIM (cannot now: pressing
 * it says why), KEY (a muted track, as the MUTE badge); HOLD cells in a SET layer: a corner triangle */
static const char B_NOTE[4] = {'F', 'G', 'A', 'C'};     /* black keys 1..4: F# G# A# C# */
#define LC_X(c) (6 + 58 * (int32_t)(c))                 /* cell column c: 54 px wide, 4 px apart */
#define LC_W 54
enum { LS_OFF, LS_SEL, LS_HELD, LS_WAIT, LS_DIM, LS_MUTE };
/* 1.5 (#173): | LS_ALT, an idle (OFF, DIM) cell of the FX map's 2nd and 4th columns in a fill of its own, the columns
 * light / dark in turn as the piano roll's keys, so the effects are told apart at a glance: SURF -> TEXT 22 % (the
 * idle RAISE is 12 %); LINE (idle cells unfilled) 10 %; MONO (its one grey) none */
#define LS_ALT 0x10u
static uint16_t lc_alt(void)
{
    return ux.raise == UI_BW_GREY && ux.dim == UI_BW_GREY ? T_RAISE : ux_mix(T_SURF, T_TEXT, ux.style ? 10 : 22);
}

static uint16_t lc_fill(uint32_t st, uint16_t *ink)
{
    uint32_t alt = st & LS_ALT;
    st &= ~LS_ALT;
    *ink = st == LS_DIM ? T_DIM : T_THEME;
    if (st == LS_MUTE) {
        *ink = T_INK;
        return T_KEY;
    }
    if (st == LS_HELD) {
        *ink = T_BG;
        return T_ACCENT;
    }
    if (st == LS_SEL || st == LS_WAIT) {
        *ink = T_INK;
        return T_THEME;
    }
    return alt ? lc_alt() : T_RAISE;
}
/* a cell at x, y, h px high: big (h > 30) the icon over the name; a name: compact, the icon at the right (none: no
 * icon); else a black key's: two icons at the right. tri: a HOLD cell in a SET layer */
/* a cell's box: its fill on the panel. LINE: a RAISE (idle) cell is not filled, and 1 px rules divide the
 * cells: one in the gap left of a cell (not the first column) and one in the gap above it (not the first row), each
 * across the gap's corner, so they meet in a grid. Cells are 4 px apart from x 6, y 4. Returns the fill */
static uint16_t lc_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill)
{
    if (ux.style) {
        if (fill == T_RAISE)
            fill = T_SURF;
        if (x > 7)                                       /* (not the first column: x 6) */
            cv_rule(x - 2, y > 4 ? y - 4 : y, 1, h + (y > 4 ? 4 : 0));
        if (y > 4)
            cv_rule(x > 7 ? x - 4 : x, y - 2, w + (x > 7 ? 4 : 0), 1);
    }
    cv_rrect(x, y, w, h, 4, fill, T_SURF);
    return fill;
}
static void lcell(int32_t x, int32_t y, int32_t h, const char *note, uint32_t icon, uint32_t icon2, const char *name,
                  uint32_t st, int tri)
{
    uint16_t ink, fill = lc_fill(st, &ink), idle = fill == T_RAISE || ((st & LS_ALT) && fill == lc_alt());
    fill = lc_box(x, y, LC_W, h, fill);
    if (note && h > 30)
        cv_text_on(x + 5, y + 3, &AF_S, note, idle ? T_MID : ink, fill);
    else if (note) {                                       /* (a key's row: the note on the name's line) */
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell note centred up/down");
        cv_text_on(x + 5, y + CAP_IN(S, h), &AF_S, note, idle ? T_MID : ink, fill);
    }
    if (h > 30) {                                   /* the icon's cell over the name, 6 px between, centred */
        int32_t t = y + HALF_UP(h - (16 + 6 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_icon_in(x, t, LC_W, 0, 16, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + 22 - AF_S_CAP_Y, LC_W, &AF_S, name, ink, fill);
    } else if (name && h > 24 && !note && icon >= ICON_COUNT) {   /* (no icon: the name alone on the middle) */
        GFX_HOOK_ALIGN(x, y, x + LC_W, y + h, AL_HV, "layer cell name centred");
        cv_text_in(x, y + CAP_IN(S, h), LC_W, &AF_S, name, ink, fill);
    } else if (name && h > 24 && !note) {                  /* the icon over the name, 12 px, 4 px between their inks,
                                                         * centred by their ink (Dah: EDIT's engines) */
        int32_t b[4], ih, t;
        icon_ink(12, icon, b);
        ih = b[3] - b[1];
        t = y + HALF_UP(h - (ih + 4 + AF_S_CAP_H));
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V | AL_N(2), "layer cell icon + name centred up/down");
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_icon_in(x, t - b[1], LC_W, 0, 12, icon, ink, fill);
        GFX_HOOK_ALIGN(x, 0, x + LC_W, 0, AL_H | AL_PASS, "layer cell icon / name centred across");
        cv_text_in(x, t + ih + 4 - AF_S_CAP_Y, LC_W, &AF_S, name, ink, fill);
    } else if (name && *name) {                           /* a key's row: the icon and the name on its middle */
        if (!note && icon < ICON_COUNT) {                  /* (the EDIT layer: the engine's icon instead of the key) */
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_icon_in(x + 3, y, 0, h, 12, icon, ink, fill);
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_text_r(x + LC_W - 3, y + CAP_IN(S, h), &AF_S, name, ink, fill);
        } else {
            GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
            cv_text_r(x + LC_W - 5, y + CAP_IN(S, h), &AF_S, name, ink, fill);
        }
    } else if (!name) {                                    /* (an empty name: the note alone) */
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
        cv_icon_in(x + LC_W - 31, y, 0, h, 12, icon, ink, fill);
        GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer key cell icon / name centred up/down");
        cv_icon_in(x + LC_W - 17, y, 0, h, 12, icon2, ink, fill);
    }
    if (tri) {
        int32_t j;
        for (j = 0; j < 4; j++)
            cv_rect(x + LC_W - 7 + j, y + 2 + j, 4 - j, 1, ink);
    }
}
static void bnote(char *n, uint32_t t) { n[0] = B_NOTE[t]; n[1] = '#'; n[2] = 0; }

/* (Dah) the grids (FX, SCL, EDIT) fill the panel to its foot: rows rows from y 4, `foot` px kept under them; the row
 * pitch (a row and its 4 px gap) */
static int32_t lc_pitch(uint32_t rows, int32_t foot) { return ((int32_t)graph_h() - 4 - foot) / (int32_t)rows; }
static void layer_fx(void)
{
    uint32_t held = perf_kill ? 0u : perf_held | perf_latched, act = perf_act, ok = perf_avail(), p, e, st;
    uint32_t ed = fx_key_held() ? key_place(fx_key_held() - 1u) : PF_KEYS;
    int32_t pt = lc_pitch(5u, 0), h = pt - 4;          /* (Dah: the white keys' four rows and the mutes', to the foot) */
    char n[3] = {0, 0, 0};
    for (p = 0; p < PF_KEYS; p++) {                     /* the white keys F3 .. G5, 4 a row: the effect each holds */
        e = perf_map[p];
        st = p == ed ? LS_SEL : e >= PF_NFX || !((ok >> e) & 1u) ? LS_DIM : !((held >> e) & 1u) ? LS_OFF
           : (act >> e) & 1u ? LS_HELD : LS_WAIT;       /* (the key PRESETS assigns: the selection's fill) */
        n[0] = W_NOTE[p];
        lcell(LC_X(p % 4u), 4 + pt * (int32_t)(p / 4u), h, n, 0, 0, e < PF_NFX ? PF_CELL[e] : "",
              st | (p & 1u ? LS_ALT : 0u), 0);           /* (#173: the 2nd and 4th columns' idle cells their own fill) */
    }
    for (e = 0; e < 4u; e++) {                          /* the mutes of the black keys 1..4 (the bank's tracks) */
        bnote(n, e);
        lcell(LC_X(e), 4 + 4 * pt, h, n, ICON_MUTE, trk_icon(trk_bank() + e, 0), 0,
              (held >> (PF_M1 + trk_bank() + e)) & 1u ? LS_MUTE : LS_OFF, 0);
    }
}
static const char *glo_val(uint32_t r, char *b)        /* (Dah) the GLO layer's row r's value */
{
    const char *u;
    if (r == 4u)
        return ui.ml.on ? "ON" : "OFF";
    param_format(&GP[GLO_G[r]], song.g[GLO_G[r]], b, &u);
    if (GLO_G[r] == G_TUNE) {                          /* (cents) */
        char *e = b;
        while (*e)
            e++;
        e[0] = ' ', e[1] = 'C', e[2] = 'T', e[3] = 0;
    }
    return b;
}
static void layer_scl(void)                             /* KNOB 2's scales, 4 x 4, the one now selected */
{
    uint32_t i, sc = (uint32_t)TSEL->p[P_SCALE];
    int32_t p = lc_pitch(4u, 0), h = p - 4;             /* (Dah: the four rows fill the panel to its foot) */
    for (i = 0; i < 16u && i <= (uint32_t)TP[P_SCALE].max; i++) {
        int32_t x = LC_X(i % 4u), y = 4 + p * (int32_t)(i / 4u);
        uint16_t ink, fill = lc_fill(i == sc ? LS_SEL : LS_OFF, &ink);
        fill = lc_box(x, y, LC_W, h, fill);
        GFX_HOOK_ALIGN(x, y, x + LC_W, y + h, AL_HV, "scale cell name centred");
        cv_text_in(x, y + CAP_IN(S, h), LC_W, &AF_S, TP[P_SCALE].names[i], ink, fill);
    }
}
/* 1.4.1: the engine's quick actions (black keys 1..n) in a row of n cells under the engines at y, 18 px high, 4 px
 * apart (8: 25 px, as SEQ TOOLS' lanes; 11: 17 px): the name; SET EQ_SHOW_MUTE: off a muted track's KEY; a HOLD one's
 * corner triangle */
#define LE_FOOT 22                                       /* (Dah) EDIT: the sound's row (or the actions') under the grid */
/* (Dah) DESIGN's panel, the sound pictured as it goes: the output (a scope over the top, triggered on a rising zero
 * crossing, auto-scaled: fx.c scope_buf), under it the selected track's envelope (ATK DEC SUS REL, as graph_adsr) and
 * its LFO's cycle (the wave, its depth's colour: DIM unused) with where it is now (a note sounding: the accent); the
 * sound's row at the foot. Redrawn each frame (draw_layer: the scope's place in its sig) */
static void dz_scope(int32_t x0, int32_t y0, int32_t w, int32_t h, uint16_t c)
{
    int16_t *snap = ui_tmp;
    uint32_t sw = scope_w, i, trig = 0;
    int32_t cy = y0 + h / 2, a = h / 2 - 2, py = cy, x, peak = 1500;
    for (i = 0; i < SCOPE_N; i++) {
        snap[i] = scope_buf[(sw + i) & (SCOPE_N - 1u)];
        peak = snap[i] > peak ? snap[i] : -snap[i] > peak ? -snap[i] : peak;
    }
    for (i = 1; i < SCOPE_N - (uint32_t)w; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    cv_rect(x0, cy, w, 1, T_RAISE);
    for (x = 0; x < w; x++) {
        int32_t y = cy - snap[trig + (uint32_t)x] * a / peak;
        if (x)
            cv_line_t(x0 + x - 1, py, x0 + x, y, c, 2);
        py = y;
    }
}
static void dz_env(const track_t *t, int32_t x0, int32_t y0, int32_t w, int32_t h, uint16_t c)
{
    int32_t a = 2 + t->p[P_ATK] * (w / 4) / 127, d = 3 + t->p[P_DEC] * (w / 4) / 127, r = 3 + t->p[P_REL] * (w / 4) / 127;
    int32_t top = y0 + 2, bot = y0 + h - 2, sus = t->p[P_SUS] * 1000 / 127, x1 = x0 + a, x3 = x0 + w - r, i, px, py;
    int32_t e = 32768;
#define DZY(lvl) (bot - (lvl) * (bot - top) / 1000)
    cv_rect(x0, bot + 1, w, 1, T_RAISE);
    cv_line_t(x0, bot, x1, top, c, 2);
    px = x1;
    py = top;
    for (i = 1; i <= d; i++) {
        e = (e * (32768 - 150733 / d)) >> 15;
        cv_line_t(px, py, x1 + i, DZY(sus + ((1000 - sus) * e >> 15)), c, 2);
        px = x1 + i;
        py = DZY(sus + ((1000 - sus) * e >> 15));
    }
    cv_line_t(px, py, x3, DZY(sus), c, 2);
    px = x3;
    py = DZY(sus);
    e = 32768;
    for (i = 1; i <= r; i++) {
        e = (e * (32768 - 150733 / r)) >> 15;
        cv_line_t(px, py, x3 + i, DZY(sus * e >> 15), c, 2);
        px = x3 + i;
        py = DZY(sus * e >> 15);
    }
#undef DZY
}
static void dz_lfo(track_t *t, int32_t x0, int32_t y0, int32_t w, int32_t h, uint16_t c)
{
    uint32_t ph = (uint32_t)t->p[P_LPHASE] << 25;
    int32_t x, cy = y0 + h / 2, a = h / 2 - 2, py = cy, used = t->p[P_LD_PIT] | t->p[P_LD_FLT] | t->p[P_LD_SHP] |
                                                            t->p[P_LD_AMP];
    cv_rect(x0, cy, w, 1, T_RAISE);
    for (x = 0; x < w; x++) {
        int32_t v = lfo_wave(t, ph + (uint32_t)x * (0xFFFFFFFFu / (uint32_t)w)), y;
        if (t->p[P_LWAVE] == 4)
            v = (int32_t)((x / 6 * 2654435761u) >> 16) - 32768;
        y = cy - v * a / 32768;
        if (x)
            cv_line_t(x0 + x - 1, py, x0 + x, y, used ? c : T_DIM, 2);
        py = y;
    }
    if (lfo_live(t))                                    /* where it is now, a note sounding */
        cv_rect(x0 + (int32_t)((t->lfo_ph - ph) / (0xFFFFFFFFu / (uint32_t)w)), y0, 2, h, T_ACCENT);
}
static void layer_edit(void)
{
    int32_t sy = (int32_t)graph_h() - LE_FOOT, top = sy - 6, sh = top * 55 / 100, bh = top - sh - 8;
    uint16_t c = ux.trk[song.sel % NTRK];
    dz_scope(6, 4, 228, sh, c);
    GFX_HOOK_ALIGN(6, sh + 8, 116, sh + 8 + 10, AL_V, "design env label");
    cv_text(6, sh + 8 - AF_S_CAP_Y, &AF_S, "ENV", T_DIM);
    cv_text(124, sh + 8 - AF_S_CAP_Y, &AF_S, "LFO", T_DIM);
    dz_env(TSEL, 6, sh + 20, 110, bh - 12, c);
    dz_lfo(TSEL, 124, sh + 20, 110, bh - 12, c);
    engine_sound_row(sy + 1);
}

/* (Dah) GLO, SEQ, REC: their rows in the list every menu shows (ui_menu.c ml_draw, as the MENU's): KNOB 1 the row,
 * KNOB 2 its value. A row: its label, its value at the right (THEME; ON / OFF a switch, as the MENU's), KNOB 2's cap
 * before it on the one picked; SEQ's CLEAR TRACK / CLEAR PATTERN an icon before the label, no value (KNOB 2 asks) */
typedef struct { const char *label, *val; uint16_t vc; uint8_t icon, sw; } lrow_t;
static const char *const GLO_RL[5] = {"TEMPO", "SWING", "TUNE", "CLOCK", "MIDI LEARN"};
static const char *const SEQ_RL[5] = {"LEN", "DIV", "QUANTIZE", "CLEAR TRACK", "CLEAR PATTERN"};
static const char *const REC_RL[7] = {"CLICK", "COUNT-IN", "LEVEL", "LOOP CUE", "REC MODE", "CLICK OUT", "LIVE CLICK"};   /* (Dah: REC STARTS PLAY
                                                         * gone: COUNT-IN NOTE starts it) */
static const char *seq_val(uint32_t r, char *b)        /* (Dah) the SEQ layer's row r's value: LEN, DIV, QUANTIZE */
{
    const char *u;
    if (r == 2u)
        return N_QNT[clamp(TSEL->p[P_SQNT], 0, 4)];
    param_format(&TP[r ? P_SDIV : P_SLEN], TSEL->p[r ? P_SDIV : P_SLEN], b, &u);
    return b;
}
static const char *ly_lab(uint32_t k)
{
    return ui.layer == LAYER_GLO ? GLO_RL[k % 5u] : ui.layer == LAYER_REC ? REC_RL[k % 7u] : SEQ_RL[k % 5u];
}
/* row k of the layer's list, its value in b; the value's place (1000: its top), -1 none */
static int32_t ly_row(uint32_t k, lrow_t *r, char *b)
{
    int32_t ratio = -1;
    r->label = ly_lab(k);
    r->vc = T_THEME;
    r->icon = ICON_NONE;
    r->sw = 0;
    if (ui.layer == LAYER_GLO) {
        r->val = glo_val(k, b);
        if (k == 4u)
            r->sw = (uint8_t)(1u + ui.ml.on), ratio = ui.ml.on ? 1000 : 0;
        else {
            const param_desc_t *g = &GP[GLO_G[k]];
            ratio = g->max > g->min ? (song.g[GLO_G[k]] - g->min) * 1000 / (g->max - g->min) : 0;
        }
    } else if (ui.layer == LAYER_REC) {
        uint32_t v = rl_get(k), n = k >= 3u && k != 5u ? 2u : 3u;
        r->val = rl_name(k, v);
        if (n == 2u && k != 4u)                         /* (REC MODE: its word) */
            r->sw = (uint8_t)(1u + (v != 0u));
        ratio = (int32_t)(v * 1000u / (n - 1u));
    } else if (k >= 3u) {                               /* (SEQ) CLEAR TRACK / PATTERN: KNOB 2 asks it (the dialog) */
        r->val = "";
        r->icon = ICON_CLEAR;
        r->vc = chain_busy() ? T_DIM : T_TEXT;
    } else {
        uint32_t id = k == 2u ? P_SQNT : k ? P_SDIV : P_SLEN;
        r->val = seq_val(k, b);
        if (k == 2u && !TSEL->p[P_SQNT])
            r->vc = T_DIM;
        ratio = TP[id].max > TP[id].min ? (TSEL->p[id] - TP[id].min) * 1000 / (TP[id].max - TP[id].min) : 0;
    }
    return ratio;
}
static void ly_paint(uint32_t k, int32_t y, int32_t h, int32_t xr, int big, int hk)
{
    const aafont_t *f = big || menu_large() ? &AF_M : &AF_S;
    int32_t vy = y + (f == &AF_M ? CAP_IN(M, h) : CAP_IN(S, h)), x = xr, lx = MR_LX, le;
    char b[16];
    lrow_t r;
    (void)ly_row(k, &r, b);
    if (r.icon != ICON_NONE) {                          /* (CLEAR's: its icon before the label) */
        if (hk) GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer list row icon centred up/down");
        lx += cv_icon_in(lx, y, 0, h, 12, r.icon, chain_busy() ? T_DIM : T_MID, T_RAISE) + 6;
    }
    if (hk) GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer list row name centred up/down");
    le = cv_text_on(lx, vy, f, r.label, r.icon != ICON_NONE ? r.vc : T_TEXT, T_RAISE);
    if (r.sw) {
        menu_switch(xr, y, h, r.sw == 2u);
        x = xr - 26;
    } else if (r.val[0]) {
        if (hk) GFX_HOOK_ALIGN(0, y, 0, y + h, AL_V, "layer list row value centred up/down");
        x = cv_text_r(xr, vy, f, r.val, r.vc, T_RAISE);
    } else
        x = xr + 6;                                     /* (no value: the cap at the right) */
    if (big && x - 6 - kc_w(KC_K2) >= le + 6)          /* (KNOB 2's cap before its value, as the MENU's) */
        cv_keycap(x - 6 - kc_w(KC_K2), y + (h - KC_H) / 2, KC_K2, T_KEY, T_INK, T_RAISE);
}
/* the list's room: the panel, but SEQ's rows exactly (its preview under them) */
static int32_t ly_list_end(void)
{
    int32_t full = (int32_t)graph_h() - MP_PAD;
    if (ui.layer == LAYER_SEQ) {
        int32_t e = MP_PAD + 5 * (mr_h() + 2) - 2;
        return e < full ? e : full;
    }
    return full;
}
static void layer_list(void)
{
    ml_draw(ly_paint, ly_lab, ly_rows(ui.layer), lys.sq_row % ly_rows(ui.layer), MP_PAD, ly_list_end());
}
static void layer_seq(void)
{
    int32_t full = (int32_t)graph_h(), y = ly_list_end() + 6, ph = full - 4 - y;
    layer_list();
    if (ph >= 14 && lys.sq_row == 3u) {                 /* (Dah) under the rows, what a CLEAR would empty: the track as
                                                         * HOME's row (CLEAR TRACK), the pattern as SAVE's (CLEAR PATTERN) */
        track_t *t = TSEL;
        rk_row_t R;
        int32_t oy = cv_oy;
        R.t = t;
        R.c = song.sel;
        R.sel = 1;
        R.mute = t->p[P_MUTE] != 0;
        R.len = (uint32_t)clamp(t->p[P_SLEN], 1, LEN_MAX);
        R.nc = hv_cols();
        R.off = 0;
        R.tc0 = ux.trk[song.sel % NTRK];
        R.tc = R.mute ? T_DIM : R.tc0;
        R.bg = ux_mix(T_SURF, R.tc0, 16);
        R.rh = ph > 26 ? 26 : ph;
        rk_view(t, 1, &R.p0, &R.ph);
        cv_oy = oy + y;
        rk_paint(&R, -3);
        cv_oy = oy;
    } else if (ph >= 14 && lys.sq_row == 4u)
        pt_mini(ps_num(song.sel), 16, y, 208, ph > 30 ? 30 : ph, T_SURF);
}
static void layer_glo(void) { layer_list(); }
static void layer_rec(void) { layer_list(); }

static void layer_cards(uint32_t l)
{
    char val[12];
    if (l == LAYER_FX) {                                /* FILTER CRUSH THROW DEPTH */
        int32_t m = perf_k[0];
        fmt_int(val, m < 0 ? -m : m);
        draw_column(0, "FILTER", m ? val : "OFF", m < 0 ? "LP" : m > 0 ? "HP" : "", m ? VAL(0u) : T_DIM, (m + 100) * 5,
                    ICON_CUTOFF);
        fmt_int(val, perf_k[1]);
        draw_column(1, "CRUSH", perf_k[1] ? val : "OFF", perf_k[1] ? "%" : "", perf_k[1] ? VAL(1u) : T_DIM,
                    perf_k[1] * 10, ICON_BITS);
        fmt_int(val, perf_k[2]);
        draw_column(2, "THROW", perf_k[2] ? val : "OFF", perf_k[2] ? "%" : "", perf_k[2] ? VAL(2u) : T_DIM,
                    perf_k[2] * 10, ICON_DELAY);
        if (perf_harm_on()) {                           /* OCT UP / DN playing: KNOB 4 is its shimmer (SHIMR) */
            fmt_int(val, perf_k[3]);
            draw_column(3, "SHIMR", perf_k[3] ? val : "OFF", perf_k[3] ? "%" : "", perf_k[3] ? VAL(3u) : T_DIM,
                        perf_k[3] * 10, ICON_FEEDBACK);
        } else {
            fmt_int(val, 100 - perf_k[3]);
            draw_column(3, "DEPTH", val, "%", VAL(3u), (100 - perf_k[3]) * 10, ICON_MIX);
        }
    } else if (l == LAYER_EDIT) {
        engine_columns();
        {
            uint32_t dr = TSEL->eng_req % NENGINES == ENGI_DRUM, ns = dr ? DD_NSTYLE : DC_NSTYLE, st = dc.style % ns;
            char hb[4];
            draw_column(1, "STYLE", dr ? DD_STYLE[st] : DC_STYLE[st], "", VAL(1u), (int32_t)(st * 1000u / (ns - 1u)), ICON_NONE);
            if (dr) {                                   /* (DRUM: KNOB 3 HUMAN) */
                fmt_int(hb, (int32_t)dh_get(song.sel));
                draw_column(2, "HUMAN", dh_get(song.sel) ? hb : "OFF", "", dh_get(song.sel) ? VAL(2u) : T_DIM,
                            (int32_t)dh_get(song.sel) * 1000 / 7, ICON_NONE);
            }
        }
        {   /* (Dah) DICE: the roll sounding (NEW), the one before it (OLD), none yet (ROLL) */
            uint32_t on = dc.ok && dc.eng == TSEL->eng_req % NENGINES;
            draw_column(3, "DICE", on ? (dc.b ? "NEW" : "OLD") : "ROLL", "", on ? VAL(3u) : T_DIM, on ? (int32_t)dc.b * 1000 : 0,
                        ICON_PROB);
        }
        if (TSEL->eng_req % NENGINES != ENGI_DRUM)
            draw_column(2, "DOSE", DC_DOSE[dc.dose & 3u], "", VAL(2u), dc.dose * 1000 / 3, ICON_NONE);
    } else if (l == LAYER_SCL) {                        /* the page's four (LY_SCL) */
        uint8_t h = ui.home, pg = ui.page;
        ui.home = 0;
        ui.page = (uint8_t)page_first(LAYERS[l].fam);
        page_over = ly_page(l);
        draw_columns();
        page_over = 0;
        ui.home = h;
        ui.page = pg;
    } else {                                            /* (Dah) GLO SEQ REC, as the MENU: KNOB 1 the row (n/N), KNOB 2
                                                         * its value; SEQ: KNOB 3 4 SWING GATE (its page's) */
        uint32_t n = ly_rows(l), r = lys.sq_row % n;
        char rb[8];
        lrow_t R;
        int32_t ratio = ly_row(r, &R, val);
        fmt_int(rb, (int32_t)r + 1);
        str_cpy(rb + str_len(rb), "/", 2);
        fmt_int(rb + str_len(rb), (int32_t)n);
        if (l == LAYER_SEQ) {
            uint8_t h = ui.home, pg = ui.page;
            ui.home = 0;
            ui.page = (uint8_t)page_first(LAYERS[l].fam);
            page_over = ly_page(l);
            col_from = 2;                               /* (KNOB 3 4 the page's, once: 1 and 2 ROW VALUE below, each
                                                         * card drawn once a frame or its cache flips, the knobs flash) */
            draw_columns();
            col_from = 0;
            page_over = 0;
            ui.home = h;
            ui.page = pg;
        } else {
            draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
            draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
        }
        draw_column(0, "ROW", rb, "", VAL(0u), (int32_t)(r * 1000u / (n - 1u)), ICON_NONE);
        draw_column(1, "VALUE", R.val[0] ? R.val : "ASK", "", R.val[0] ? VAL(1u) : T_ACCENT, ratio, ICON_NONE);   /* (CLEAR:
                                                         * KNOB 2 asks it) */
    }
}

/* the panel: where its two canvases meet (panel_bands), in a gap between two rows of cells or of the list */
static int32_t layer_split(uint32_t l)
{
    return l == LAYER_FX ? 2 + 2 * lc_pitch(5u, 0) : l == LAYER_SCL ? 2 + 2 * lc_pitch(4u, 0)
         : l == LAYER_EDIT ? 2 + 2 * lc_pitch(2u, LE_FOOT)
         : ml_split(ly_rows(l), lys.sq_row % ly_rows(l), MP_PAD, ly_list_end());
}
static void layer_body(void)
{
    uint32_t l = ui.layer % LAYER_N;
    if (l == LAYER_FX)
        layer_fx();
    else if (l == LAYER_GLO)
        layer_glo();
    else if (l == LAYER_SCL)
        layer_scl();
    else if (l == LAYER_SEQ)
        layer_seq();
    else if (l == LAYER_REC)
        layer_rec();
    else
        layer_edit();
}
static void draw_layer(void)
{
    uint32_t l = ui.layer % LAYER_N, sig = l * 7919u + ux.gen * 977u;
    static uint8_t fx_foot;                             /* FX: the footer for a key held (EDIT DEFAULT) */
    if (fx_foot != (l == LAYER_FX && fx_key_held())) {
        fx_foot = (uint8_t)(l == LAYER_FX && fx_key_held());
        ui.force = 1;
    }
    ml_tick();                                          /* (the list's glide) */
    layer_cards(l);
    if (l == LAYER_FX)
    {
        uint32_t p;
        sig += (perf_kill ? 0u : perf_held | perf_latched) * 31u + perf_latch_on * 11u + perf_act * 131u + perf_avail() * 7u + (uint32_t)perf_harm_on() * 3u +
               fx_key_held() * 4099u;
        for (p = 0; p < PF_KEYS; p++)                   /* (the key map) */
            sig = sig * 33u + perf_map[p];
    }
    else if (l == LAYER_GLO)
        sig += (uint32_t)song.g[G_CLOCK] * 5u + ui.ml.on * 7u + seq_fill * 1009u + lys.sq_row * 65537u +
               (uint32_t)song.g[G_BPM] * 131u + (uint32_t)song.g[G_SWING] * 257u + (uint32_t)(song.g[G_TUNE] + 64) * 8191u;
    else if (l == LAYER_SCL)
        sig += (uint32_t)TSEL->p[P_SCALE] * 31u;
    else if (l == LAYER_REC)
        sig += (uint32_t)ui_rec_prefs * 31u + (uint32_t)(ui_leds_inv & REC_BITS) * 7u + (uint32_t)chain_busy() * 3u + steps_sig(TSEL) * 5u + song.sel * 977u +
               lys.sq_row * 65537u;
    else if (l == LAYER_SEQ)
        sig += (uint32_t)chain_busy() * 3u + song.sel * 977u + (uint32_t)TSEL->p[P_SQNT] * 131u + steps_sig(TSEL) * 7u +
               (uint32_t)TSEL->p[P_SLEN] * 257u + (uint32_t)TSEL->p[P_SDIV] * 8191u + lys.sq_row * 65537u + ps_gen * 3u;   /* (Dah:
                                                         * QUANTIZE, the steps' nudges, the row picked) */
    else
        sig += snd_id() * 31u + (uint32_t)chain_busy() * 3u + up_gen * 101u + scope_w * 2654435761u +
               (uint32_t)(TSEL->p[P_ATK] + TSEL->p[P_DEC] * 131 + TSEL->p[P_SUS] * 8191 + TSEL->p[P_REL] * 65537) * 7u +
               TSEL->lfo_ph;                            /* (Dah: DESIGN's pictures move, each frame) */
    sig += graph_h() * 40503u + (uint32_t)(uint16_t)mr.dy * 1000003u + ui_prefs * 7u;   /* (the list gliding: its panel) */
    if (ui.force || sig != ui.layer_sig) {
        ui.layer_sig = sig;
        panel_bands(layer_body, layer_split(l));
    }
    if (ui.force) {                                     /* the footer: what the keys and buttons do (no knob) */
        const khint_t *ft = l == LAYER_FX && fx_key_held() ? FX_KEY_FOOT : l == LAYER_FX && perf_latch_on ? FX_LATCH_FOOT :
                            l == LAYER_GLO && ui.lock == LAYER_GLO ? GLO_LOCK_FOOT :
                            LAYERS[l].foot;
        khint_t kh[3];
        char hb[48];
        uint32_t n = ft[2].act ? 3u : ft[1].act ? 2u : 1u, i;
        for (i = 0; i < n; i++)
            kh[i] = ft[i];
        if (help_on() && n < 3u) {                      /* 1.5, HELP ON: what the keys do not say, after them */
            khint_t hk[3];
            uint32_t m = help_parse(HELP_LAYER[l], hk, hb, sizeof hb);
            int32_t w = -6;
            for (i = 0; i < n; i++)
                w += kh_w(kh[i].key, kh[i].act) + 6;
            for (i = 0; i < m && n < 3u; i++)           /* (each whole, where it fits) */
                if ((w += kh_w(hk[i].key, hk[i].act) + 6) <= 232)
                    kh[n++] = hk[i];
        }
        menu_foot(kh, n, 7u);
        ui.foot_sig = 0;
    }
}
