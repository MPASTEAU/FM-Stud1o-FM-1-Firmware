/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* 1.5.5, fixes and UI, on the real UI sources (with the stubs of tests/ui_test.c):
 *   PAN        (#199) a bipolar value (-64..63, F_BIPCT) reads -100..+100 %: +100 at the top (was +98), the stored
 *              range and the sound unchanged; the MIXER strip's number the same
 *   (and SELECT PAGE, PROJECT ERASE, CLEAN INIT; OCT- on the press as in 1.5.1 (1.5.6: #205 taken
 *   out), next to the SEQ layer's OCT+, FILL)
 * Built and run by tests/run_tests.sh. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

/* ---------------------------------------------------------------- PAN --- */
static int fmt_is(const param_desc_t *d, int32_t v, const char *want)
{
    char val[12];
    const char *unit;
    param_format(d, v, val, &unit);
    if (!str_eq(val, want))
        printf("  %s %d: \"%s\", want \"%s\"\n", d->label, (int)v, val, want);
    return str_eq(val, want) && str_eq(unit, "%");
}
static int pan_range(void)
{
    int bad = 0, ok = 1;
    int32_t v, last = -1000;
    char val[12];
    const char *unit;
    ok &= fmt_is(&TP[P_PAN], 63, "+100") && fmt_is(&TP[P_PAN], -64, "-100") && fmt_is(&TP[P_PAN], 0, "0");
    ok &= fmt_is(&TP[P_PAN], 32, "+50") && fmt_is(&TP[P_PAN], -32, "-50") && fmt_is(&TP[P_PAN], 1, "+1") &&
          fmt_is(&TP[P_PAN], -1, "-1");
    for (v = -64; v <= 63; v++) {                       /* every value: rising, never twice the same number */
        int32_t n = 0, i;
        param_format(&TP[P_PAN], v, val, &unit);
        for (i = val[0] == '+' || val[0] == '-'; val[i]; i++)
            n = n * 10 + (val[i] - '0');
        if (val[0] == '-')
            n = -n;
        ok &= n > last && n >= -100 && n <= 100;
        last = n;
    }
    bad += check("PAN (#199): -64..63 read -100..+100 %, +100 at the top (was +98), rising, each value its own", ok);
    ok = fmt_is(&TP[P_M1AMT], 63, "+100") && fmt_is(&TP[P_ED_FLT], -64, "-100") &&
         TP[P_PAN].min == -64 && TP[P_PAN].max == 63 && TP[P_PAN].def == 0;
    bad += check("  every bipolar value the same (MOD AMT, ENV FLT); the stored range -64..63 as before", ok);
    return bad;
}

/* a HELP hint fits its footer row with every word (as tests/ui_test.c test_help) */
static int help_fits(const char *s)
{
    khint_t kh[3];
    char b[48];
    uint32_t n = help_parse(s, kh, b, sizeof b), i;
    int32_t w = 6 * ((int32_t)n - 1);
    int ok = n >= 2u && n <= 3u;
    for (i = 0; i < n; i++) {
        ok &= kh[i].key < KC_COUNT && kh[i].act[0] != 0;
        w += kh_w(kh[i].key, kh[i].act);
    }
    if (!ok || w > 224) printf("  help: \"%s\" %u hints, %d px of 224\n", s, n, w);
    return ok && w <= 224;
}

/* --------------------------------------------------- SELECT = PAGE --- */
static int title_is(const char *t) { return !ui.home && str_eq(cur_page()->title, t); }
static int select_page(void)
{
    int bad = 0, ok;
    int16_t b0;
    uint8_t before[32];
    uint32_t i;
    ui_power_on();
    memcpy(before, favorites.factory[15], 32);
    ok = menu_get(MI_SELECT) == 0u && str_eq(MI_NAME[MI_SELECT], "SELECT") && MI_TAB[MI_SELECT] == MTAB_CONTROL &&
         MI_SELECT < MI_VALUES && str_eq(menu_vname(MI_SELECT, 0), "PATTERN") && str_eq(menu_vname(MI_SELECT, 1), "LIST") &&
         mtab_rows(MTAB_CONTROL) <= MTAB_ROWS;
    go_title("ENV"); frame();
    b0 = song.g[G_BPM];
    turn(EN_SELECT, 2);
    ok &= ui.confirm == CF_NEW_PAT && ps_num(0) == 1u;  /* (Dah: past the last: NEW PATTERN 2? asked) */
    press(B_OCTUP);
    ok &= ui.confirm == CF_NEW_FROM;                    /* (Dah: then from what: EMPTY first) */
    press(B_OCTUP);
    ok &= song.g[G_BPM] == b0 && ps_num(0) == 2u && title_is("ENV");
    turn(EN_SELECT, -1);
    ok &= ps_num(0) == 1u;
    bad += check("SELECT (#188): MENU > CONTROL > SELECT, BPM by default (Dah: SELECT the pattern, OCT+ + SELECT the tempo)", ok);

    menu_put(MI_SELECT, 1);
    ok = menu_get(MI_SELECT) == 1u && favorites.factory[15][24] == (uint8_t)(before[24] | 0x10u);
    for (i = 0; i < 32u; i++)
        ok &= i == 24u || favorites.factory[15][i] == before[i];
    {   /* saved with the settings; settings from before it read BPM */
        persist_t p;
        settings_export(&p);
        ui_prefs2 = 0;
        ok &= settings_import(&p, (int)sizeof p) == 1 && menu_get(MI_SELECT) == 1u;
        p.favorites.factory[15][24] &= (uint8_t)~0x10u;
        ok &= settings_import(&p, (int)sizeof p) == 1 && menu_get(MI_SELECT) == 0u;
        menu_put(MI_SELECT, 1);
    }
    bad += check("  PAGE: a bit of its own (MENU's 1.2 flags, bit 4), kept with the settings; 0 (older settings) = BPM", ok);

    b0 = song.g[G_BPM];                                 /* (LIST, 1.5.5's PAGE: the page's list, not the pages) */
    go_title("ENV"); frame();
    turn(EN_SELECT, 1);
    ok = title_is("ENV") && song.g[G_BPM] == b0 && ps_num(0) == 2u;   /* (Dah: no list: the pattern) */
    go_title("SONG"); frame();                          /* (Dah) where SELECT did KNOB 1's (SONG, PATTERN, FILE ..):
                                                         * the pattern too */
    turn(EN_SELECT, -1);
    ok &= title_is("SONG") && song.g[G_BPM] == b0 && ps_num(0) == 1u;
    bad += check("  LIST (Dah): the pattern where SELECT did what KNOB 1 does (SONG, PATTERN, FILE ..), and with no list (ENV)", ok);

    go_home(); frame();
    b0 = song.g[G_BPM];
    turn(EN_SELECT, 1);
    ok = ui.home && song.g[G_BPM] == b0 && ps_num(0) == 2u;
    bad += check("  LIST: on HOME SELECT is the pattern (Dah)", ok);

    go_title("ENV"); frame();
    b0 = song.g[G_BPM];
    btn_down(B_GLO); frame();
    turn(EN_SELECT, 3);
    ok = song.g[G_BPM] == b0 + 3 && ui.layer == LAYER_GLO;
    btn_up(B_GLO); frame();
    ok &= title_is("ENV");
    btn_down(B_LFO); frame();                           /* LFO held (MOMENTARY): no page */
    turn(EN_SELECT, 1);
    ok &= title_is("ENV");
    btn_up(B_LFO); frame();
    bad += check("  LIST: GLO + SELECT is the tempo; nothing with LFO held", ok);

    menu_put(MI_SELECT, 0);                             /* (Dah: CLOCK's page and its hint gone) */
    return bad;
}

/* ---------------------------------------------- OCT- on the press (1.5.6) --- */
/* 1.5.6: 1.5.5's "OCT- held + a knob = default" (#205) is taken out to keep OCT- as it was: the octave moves when OCT-
 * is pressed (as in 1.5.1), and a knob turned with OCT- held is an ordinary turn. EDIT 2's hint is EDIT 1's again */
static int oct_press(void)
{
    int bad = 0, ok;
    track_t *t;
    int16_t v;
    uint32_t mv;
    ui_power_on();
    t = TSEL;
    go_title("ENV"); frame();
    song.octave = 0;
    btn_down(B_OCTDN); frame();
    ok = song.octave == 0;                              /* (Dah: nothing on the press) */
    btn_up(B_OCTDN); frame();
    ok &= song.octave == -1;                            /* (on the release) */
    press(B_OCTDN);
    ok &= song.octave == -2;
    press(B_OCTUP);
    ok &= song.octave == -1;
    btn_down(B_OCTDN); frame();
    btn_down(B_OCTUP); frame(); btn_up(B_OCTUP); btn_up(B_OCTDN); frame(); frame();
    ok &= song.octave == -1 && ka.st == 1u;             /* (both: ASSIGN, the octave as it was) */
    press(B_OCTDN);
    ok &= !ka.st && song.octave == -1;                  /* (OCT-: ASSIGN off) */
    for (v = 0; v < 5; v++) press(B_OCTDN);
    ok &= song.octave == -3;                            /* (stops at -3) */
    song.octave = 0;
    bad += check("OCT- (Dah): the octave down on its release, OCT+ up, both together ASSIGN (OCT- leaves it), -3 the floor", ok);

    t->p[P_ATK] = 50;
    btn_down(B_OCTDN); frame();
    turn(EN_K1, 2);
    ok = t->p[P_ATK] == 52 && !str_eq(ui.msg, "ATK DEFAULT");
    btn_up(B_OCTDN); frame();
    ok &= song.octave == -1;
    song.octave = 0;
    go_title("EDIT 2");
    ok &= str_eq(help_page(), "[EDIT]HOLD: ENGINES");   /* (Dah: no knob in a hint) */
    bad += check("  OCT- held + KNOB: an ordinary turn (no default), the octave as pressed; EDIT 2's hint as EDIT 1's", ok);

    hold(B_HOME);
    ok = ui.menu != 0;
    mv = menu_get(ui.menu_sel);
    press(B_OCTDN);
    ok &= ui.menu != 0 && song.octave == 0;             /* MENU: OCT- steps the setting back (as before), no octave */
    menu_put(ui.menu_sel, mv);                          /* (the setting as it was) */
    press(B_HOME);
    ok &= ui.menu == 0;
    bad += check("  the menu: OCT- is the menu's as before (the setting back), the octave untouched", ok);
    return bad;
}

/* ------------------------------------------- SAVE > PATTERN --- */
/* the track's patterns (pstore.c): KNOB 1 OPEN, 2 COPY, 3 NEW, 4 DELETE (the dialog), OCT+ does it; REC deletes too */
static int project_erase_ui(void)
{
    int bad = 0, ok;
    char a[24], b[24];
    ui_power_on();
    song.playing = 0;
    song.sel = 0;
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 100};
    go_page(GR_PATTERN); frame();
    ok = act_cols() == 14u && str_eq(act_name(0), "PATTERN") && str_eq(act_name(1), "COPY") && str_eq(act_name(2), "NEW") &&
         str_eq(act_name(3), "DELETE");
    turn(EN_K2, 1);
    ok &= ui.act == 2u && act_ready();
    press(B_OCTUP);
    ok &= ps_num(0) == 2u && ps_num(1) == 2u && ps_exists(0, 1) && trk[0].step[0].n == 1u && trk[0].step[0].note[0] == 60u;
    turn(EN_K3, 1);
    press(B_OCTUP);                                     /* (Dah: NEW asks, then what it starts with: EMPTY first) */
    ok &= ui.confirm == CF_NEW_PAT;
    press(B_OCTUP);
    ok &= ui.confirm == CF_NEW_FROM && np_cur == 0u;
    press(B_OCTUP);
    ok &= !ui.confirm && ps_num(0) == 3u && ps_num(1) == 3u && trk[0].step[0].time != ST_NOTE && ps_exists(0, 2);
    turn(EN_K1, -1);                                    /* (KNOB 1: the one before, every track on it at once) */
    ok &= ps_num(0) == 2u && ps_num(1) == 2u && trk[0].step[0].note[0] == 60u;
    turn(EN_K1, 1);
    ok &= ps_num(0) == 3u;
    turn(EN_K4, 1);
    press(B_OCTUP);
    confirm_text(a, b);
    ok &= ui.confirm == CF_DEL_PAT && str_eq(a, "DELETE PATTERN 3?");
    press(B_OCTDN);
    ok &= !ui.confirm && ps_exists(0, 3);
    bad += check("SAVE > PATTERN (Dah): KNOB 1 the pattern (every track on it), 2 COPY, 3 NEW (empty), 4 DELETE (the dialog)", ok);

    press(B_REC);
    ok = ui.confirm == CF_DEL_PAT && !song.rec;
    confirm_text(a, b);
    ok &= str_eq(a, "DELETE PATTERN 3?");
    press(B_OCTDN);
    ok &= !ui.confirm && ps_exists(0, 3);
    bad += check("  REC asks \"DELETE PATTERN 3?\" (no recording armed), OCT- keeps it", ok);

    press(B_REC);
    press(B_OCTUP);
    ok = !ui.confirm && !ps_exists(0, 3) && ps_num(0) != 3u && str_eq(ui.msg, "PATTERN DELETED");
    pattern_go(0, 2);
    ok &= trk[0].step[0].n == 1u && trk[0].step[0].note[0] == 60u;
    pattern_del(0, 1);
    pattern_del(0, 2);
    ok &= ps_num(0) == 1u && trk[0].step[0].time != ST_NOTE && !ps_exists(0, 2);
    bad += check("  OCT+ deletes it, the track on another; the last one: emptied", ok);

    turn(EN_K1, 1);
    ok = !act_ready();                                  /* (OPEN: the one played already) */
    ok &= help_page() == H_SAVE;                        /* (Dah: the quick save's, SAVE held: no knob, no PRESETS) */
    bad += check("  OPEN on the one played: nothing to do; the HELP hint the quick save's ([SAVE] HOLD)", ok);
    return bad;
}

/* --------------------------------------------------------- CLEAN INIT --- */
/* a sound with everything added: sends, INSERT, LFO / ENV amounts, MOD, GLIDE, MONO, its E1..E8 off their defaults */
static void dress(track_t *t)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(30 + i);
    t->p[P_ITYPE] = 2; t->p[P_IMIX] = 90;
    t->p[P_LD_FLT] = 20; t->p[P_LD_PIT] = -9; t->p[P_LD_AMP] = 40; t->p[P_ED_FLT] = 33; t->p[P_ED_SHP] = -12;
    t->p[P_M1SRC] = 1; t->p[P_M1DST] = 2; t->p[P_M1AMT] = 50; t->p[P_M3AMT] = -20;
    t->p[P_GLIDE] = 60; t->p[P_VOICE] = V_MONO; t->p[P_SPRD] = 70;
    t->p[P_ATK] = 80; t->p[P_SUS] = 10; t->p[P_REL] = 100;
    t->p[P_LEVEL] = 77; t->p[P_PAN] = -30;
}
static int clean_is(const track_t *t, uint32_t e, int16_t lvl, int16_t pan)
{
    const engine_t *en = ENGINES[e];
    uint32_t i;
    int ok = t->eng_req == e && t->p[P_LEVEL] == lvl && t->p[P_PAN] == pan;
    for (i = 0; i < 4u; i++)
        ok &= t->p[P_DIST + i] == 0;
    ok &= t->p[P_ITYPE] == 0 && t->p[P_LD_FLT] == 0 && t->p[P_LD_PIT] == 0 && t->p[P_LD_AMP] == 0 && t->p[P_ED_FLT] == 0 &&
          t->p[P_ED_SHP] == 0 && t->p[P_M1SRC] == 0 && t->p[P_M1DST] == 0 && t->p[P_M1AMT] == 0 && t->p[P_M3AMT] == 0 &&
          t->p[P_GLIDE] == 0 && t->p[P_VOICE] == V_POLY && t->p[P_SPRD] == 0;
    for (i = 0; i < 8u; i++)
        ok &= t->p[P_E0 + i] == (e == ENGI_FM6 && i == 7u ? (int16_t)FM6_OWN : en->edit[i].def);
    if (e == ENGI_DRUM)
        ok &= t->p[P_ATK] == en->presets[0].env[0] && t->p[P_SUS] == en->presets[0].env[2] &&
              t->p[P_REL] == en->presets[0].env[3];
    else
        ok &= t->p[P_ATK] == 0 && t->p[P_SUS] == 127 && t->p[P_REL] == CLEAN_REL;
    if (e == ENGI_FM6) {
        uint8_t v[FP_SIZE + 1u];
        fm6_unpack(FM6_INIT, v);
        fm6_sanitize(v);
        ok &= !memcmp(v, fm6_patch[trk_index(t)], FP_SIZE) && fm6_slot[trk_index(t)] == FM6_OWN;
    }
    return ok;
}
/* a note on track t after the load: it sounds (some energy, below full scale), and ends after its release */
static int clean_sounds(track_t *t, uint32_t note)
{
    int32_t o[2u * CTL];
    uint32_t b, i, mq = song.master_q12, act = 0;
    uint64_t e = 0;
    int32_t pk = 0;
    song.master_q12 = 4096;
    for (b = 0; b < 256u && (b < 1u || t->xf_on || t->eng_req != t->engine); b++)
        mix_block(o, CTL);
    trk_note_on(t, note, 100);
    for (b = 0; b < 96u; b++) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            e += (uint64_t)a;
            if (a > pk) pk = a;
        }
    }
    trk_note_off(t, note);
    for (b = 0; b < 1500u; b++)
        mix_block(o, CTL);
    for (i = 0; i < NVOICE; i++)
        act += t->v[i].active;
    song.master_q12 = mq;
    if (!(e > 0u && pk < 32767 && !act))
        printf("  %s: energy %llu peak %d voices left %u\n", ENGINES[t->engine % NENGINES]->name, (unsigned long long)e,
               (int)pk, act);
    return e > 0u && pk < 32767 && !act;
}
/* (Dah) DESIGN (EDIT's layer): OCT- (o B_OCTDN) or OCT+ held there 0.8 s: INIT, CLEAN INIT (their dialogs); the octave
 * as it was */
static void design_hold(uint32_t o)
{
    int32_t oct = song.octave;
    btn_down(B_EDIT);
    frame();
    btn_down(o);
    frames(800);
    btn_up(o);
    frame();
    btn_up(B_EDIT);
    frame();
    if (song.octave != oct)
        printf("  DESIGN + OCT held: the octave moved (%d -> %d)\n", oct, song.octave);
}
static int clean_init(void)
{
    int bad = 0, ok = 1, ok3 = 1;
    uint32_t r, e;
    track_t *t;
    char a[24], b[24];
    for (r = 0; r < NENG_SHOWN; r++) {                 /* every engine one can pick: DESIGN + OCT+ held, CLEAN */
        step_t st[NSTEP];
        ui_power_on();
        song.playing = 0;
        t = TSEL;
        e = eng_vis(r);
        set_engine(e);
        dress(t);
        my_steps(t);
        memcpy(st, t->step, sizeof st);
        go_home(); frame();
        design_hold(B_OCTUP);
        ok &= ui.confirm == CF_CLEAN_SOUND;
        press(B_OCTUP);
        ok &= !ui.confirm && msg_is("CLEAN INIT") && !memcmp(st, t->step, sizeof st);
        if (!clean_is(t, e, 77, -30)) {
            printf("  CLEAN INIT on %s: not clean\n", ENGINES[e]->name);
            ok = 0;
        }
        ok3 &= clean_sounds(t, e == ENGI_DRUM ? 36u : 60u);
    }
    bad += check("CLEAN INIT (#190), every engine: its E1..E8 defaults, no sends, INSERT OFF, no LFO / ENV / MOD amounts, POLY,", ok);
    bad += check("  each engine's clean sound plays a note (heard, below full scale) and ends after its release", ok3);

    ui_power_on();
    t = TSEL;
    set_engine(ENGI_FM6);
    dress(t);
    go_home(); frame();
    design_hold(B_OCTDN);
    ok = ui.confirm == CF_INIT_SOUND && song.octave == 0;
    press(B_OCTUP);
    ok &= msg_is("SOUND INIT") && t->p[P_E7] == 0 && t->p[P_DLY] == ENGINES[ENGI_FM6]->presets[0].fx[2] - 1;
    bad += check("  DESIGN + OCT- held: INIT as before (the first preset, its sends), the octave kept", ok);

    ui_power_on();
    go_home(); frame();
    design_hold(B_OCTUP);
    ok = ui.confirm == CF_CLEAN_SOUND && song.octave == 0;
    confirm_text(a, b);
    ok &= str_eq(a, "CLEAN INIT SOUND?") && str_eq(b, "NO FX, NO MOD");
    dress(TSEL);
    press(B_OCTUP);
    ok &= msg_is("CLEAN INIT") && clean_is(TSEL, TSEL->eng_req, 77, -30);
    bad += check("  DESIGN + OCT+ held: the dialog \"CLEAN INIT SOUND?\", the octave kept", ok);

    {   /* (Dah) DESIGN: its keys play; OCT+ tapped there the octave; STYLE BASS, a roll: MONO, its ranges */
        const param_desc_t *d;
        int32_t o0;
        ui_power_on();
        song.playing = 0;
        t = TSEL;
        set_engine(0);
        go_home(); frame();
        btn_down(B_EDIT); frames(700);
        ok = layer_open() == LAYER_EDIT;
        key_down(white(3)); frame();
        ok &= gates() > 0u;
        key_up(white(3)); frame();
        o0 = song.octave;
        press(B_OCTUP);
        ok &= song.octave == o0 + 1 && layer_open() == LAYER_EDIT;
        bad += check("  DESIGN: a key plays (a gate), OCT+ tapped there moves the octave", ok);
        {   /* (Dah) LIVE MODE on: DESIGN's keys are LIVE's, as everywhere (none sounds) */
            uint32_t g0;
            key_up(white(3)); frame(); blocks(400);
            live_mode = 1; frame();
            g0 = gates();
            key_down(white(3)); frame();
            ok = layer_open() == LAYER_EDIT && song.grid == 4u && gates() == g0;
            key_up(white(3)); frame();
            live_mode = 0; frame();
            bad += check("  DESIGN, LIVE MODE on: the keys are LIVE's (none sounds)", ok);
        }
        {   /* (the bug: a key let go while EDIT is held picked an engine) */
            uint32_t e0 = TSEL->eng_req, k2;
            for (k2 = 0; k2 < 6u; k2++) {
                key_down(white(k2)); frame();
                key_up(white(k2)); frame();
            }
            bad += check("  DESIGN: keys played and let go there leave the engine as it is", TSEL->eng_req == e0);
        }
        dc.style = 3;                                    /* BASS */
        dc.dose = 2;
        t->p[P_VOICE] = V_POLY;
        t->p[P_ATK] = 100;
        fm1_ms += 1000;
        layer_knob(3, 1);
        d = &TP[P_ATK];
        ok = t->p[P_VOICE] == V_MONO && t->p[P_ATK] <= d->min + (d->max - d->min) / 16 && dc.ok && dc.b;
        d = &TP[P_REL];
        ok &= t->p[P_REL] <= d->min + (d->max - d->min) * 4 / 16;
        fm1_ms += 1000;
        layer_knob(3, -1);                               /* the sound before */
        ok &= t->p[P_VOICE] == V_POLY && t->p[P_ATK] == 100 && !dc.b;
        bad += check("  DESIGN: STYLE BASS rolled: MONO, ATTACK and RELEASE in its ranges; KNOB 4 left: the sound before", ok);
        btn_up(B_EDIT); frame();
        {   /* DRUM: DICE rolls the lanes (each a VOICE of its kind), left the lanes before; KNOB 3 HUMAN, kept in the patch */
            uint32_t tr = song.sel, l, kind = 1, chg = 0, before[DV_NLANE];
            ui_power_on();
            song.playing = 0;
            set_engine(ENGI_DRUM);
            go_home(); frame();
            btn_down(B_EDIT); frames(700);
            for (l = 0; l < DV_NLANE; l++)
                before[l] = dl_get(tr, l, DL_VOICE) * 100u + dl_get(tr, l, DL_TUNE);
            dc.style = 0;
            fm1_ms += 1000;
            layer_knob(3, 1);
            for (l = 0; l < DV_NLANE; l++) {
                uint32_t v = dl_get(tr, l, DL_VOICE), r;
                chg += before[l] != v * 100u + dl_get(tr, l, DL_TUNE);
                if (v && dl_syn(v) < 0) {
                    r = dl_role(v);
                    kind &= (r < DVT_COUNT ? DV_TYPE_LANE[r] : r & 7u) == l;
                }
            }
            fm1_ms += 1000;
            layer_knob(3, -1);
            ok = chg >= 4u && kind && dc.b == 0u && dl_get(tr, 0, DL_VOICE) * 100u + dl_get(tr, 0, DL_TUNE) == before[0];
            bad += check("  DESIGN on DRUM: DICE rolls the lanes, each a voice of its own kind; left: the lanes before", ok);
            layer_knob(2, 1); layer_knob(2, 1); layer_knob(2, 1);
            ok = dh_get(tr) == 3u;
            layer_knob(2, -1); layer_knob(2, -1); layer_knob(2, -1); layer_knob(2, -1);
            ok &= dh_get(tr) == 0u;
            bad += check("  DESIGN on DRUM: KNOB 3 HUMAN 0..7 in the track's patch", ok);
            btn_up(B_EDIT); frame();
        }
    }
    {   /* (Dah) LIVE MODE on a SEQ page (its keys record): DESIGN opened over it, LIVE's keys */
        btn_up(B_EDIT); frame(); ui_power_on(); song.playing = 0; set_engine(0);
        live_mode = 1; open_family(FAM_SEQ); frame();
        ok = song.grid == 0u;
        btn_down(B_EDIT); frames(700);
        btn_up(B_EDIT); frame();
        key_down(white(3)); frame();
        ok &= layer_open() == LAYER_EDIT && song.grid == 4u && gates() == 0u;
        key_up(white(3)); frame();
        press(B_EDIT); frames(5);
        ok &= !layer_open() && song.grid == 0u;
        live_mode = 0; frame();
        bad += check("  DESIGN over a SEQ page, LIVE MODE on: the keys LIVE's, the SEQ page's again after", ok);
    }
    return bad;
}

/* OCT- (on the press again in 1.5.6) next to 1.5.5's other OCT- / layer users: the SEQ layer's OCT+ (QUANTIZE's APPLY)
 * and FILL (GLO + E4) leave the octave alone; a plain OCT- after
 * them still lowers it. (MIDI LEARN's OCT- clear: tests/midi_control_test.c checks the octave stays) */
static int oct_layers(void)
{
    int bad = 0, ok;
    ui_power_on();
    go_page(GR_ROLL); frame();
    song.octave = 0;
    btn_down(B_SEQ); frame();
    btn_down(B_OCTUP); frame(); btn_up(B_OCTUP); frame();   /* (Dah: open; its first row LEN: OCT+ nothing) */
    lys.sq_row = 2;                                     /* (Dah: the QUANTIZE row, KNOB 1's) */
    btn_down(B_OCTUP); frame(); btn_up(B_OCTUP); frame();   /* (Dah) SEQ: OCT+ APPLY (QUANTIZE ON, nothing nudged) */
    ok = song.octave == 0;                              /* (Dah: no APPLY any more: OCT+ nothing there, no octave) */
    btn_up(B_SEQ); frames(400);
    if (ui.lock) {                                      /* (Dah: held open, it stays: SEQ again closes it) */
        btn_down(B_SEQ); frame(); btn_up(B_SEQ); frames(400);
    }
    bad += check("OCT+ in the SEQ layer: QUANTIZE's APPLY; no octave", ok);

    btn_down(B_GLO); frames(100);
    key_down(key_at(0, 6)); frames(50);                /* E4: FILL while held */
    ok = seq_fill == 1u && ui.layer == LAYER_GLO;
    key_up(key_at(0, 6)); frames(50);
    ok &= !seq_fill;
    btn_up(B_GLO); frames(400);
    if (ui.lock) {                                      /* (Dah: held open, it stays: GLO again closes it) */
        btn_down(B_GLO); frame(); btn_up(B_GLO); frames(400);
    }
    ok &= song.octave == 0;
    press(B_OCTDN);
    ok &= song.octave == -1;
    song.octave = 0;
    bad += check("  FILL (GLO + E4) as before, the octave untouched; a plain OCT- after it the octave down", ok);
    return bad;
}

/* (Dah) every menu alike: MENU (HOME held) one list, KNOB 1 the row (across the old tabs), KNOB 2 its value; another
 * button closes it and acts (a page button: its page), PLAY plays in it, HOME closes it; the held layers' lists the
 * same (KNOB 1 the row, gliding); no knob, SELECT, ALGORITHM or PRESETS in any footer or help */
static int knob_named(const char *h)
{
    return strstr(h, "[K1") || strstr(h, "[K2") || strstr(h, "[K3") || strstr(h, "[K4");
}
static int menus_alike(void)
{
    int bad = 0, ok;
    uint32_t i, n = 0;
    ui_power_on();
    go_home(); frame();
    hold(B_HOME);
    ui.menu_sel = MI_HOME;                              /* (DISPLAY's last row) */
    turn(EN_K1, 1);
    ok = ui.menu == 1 && ui.menu_sel == MI_HOLD && menu_tab() == MTAB_CONTROL;   /* (on into CONTROL's first) */
    turn(EN_K1, -1);
    ok &= ui.menu_sel == MI_HOME;
    ui.menu_sel = MI_LEDS;
    i = menu_get(MI_LEDS);
    turn(EN_K2, 1);
    ok &= menu_get(MI_LEDS) == (i + 1u) % menu_n(MI_LEDS) || menu_get(MI_LEDS) == menu_n(MI_LEDS) - 1u;
    ok &= menu_nvis() + 9u == MI_COUNT;                /* (every row but CLICK .. TUNE, T1..T4 CHANNEL and HELP (Dah:
                                                         * gone): no tabs) */
    for (i = 0; i < menu_nvis(); i++)
        n += menu_pos(menu_vis(i)) == i;
    ok &= n == menu_nvis() && menu_vis(menu_nvis() - 1u) == MI_FACTORY;   /* (FACTORY RESET the last) */
    bad += check("MENU: one list (no tabs), KNOB 1 the row across DISPLAY into CONTROL, KNOB 2 the value", ok);
    press(B_PLAY);
    ok = ui.menu == 1 && (song.playing || transport_req == 1u);
    press(B_PLAY); frames(100);
    press(B_LFO);
    ok &= ui.menu == 0 && !ui.home && cur_page()->fam == FAM_LFO;
    hold(B_HOME);
    ok &= ui.menu == 1;
    press(B_HOME);
    ok &= ui.menu == 0;
    bad += check("  PLAY plays in it; another button closes it and acts (LFO: its page); HOME closes it", ok);
    {   /* FACTORY RESET: the last row; OCT+ asks (the dialog, the menu closed), OCT- cancels, OCT+ answers */
        char a[24], b[24];
        hold(B_HOME);
        ui.menu_sel = MI_FACTORY;
        ok = ui.menu == 1 && oct_leds() == OCT_BREATH && str_eq(menu_label(MI_FACTORY), "FACTORY RESET");
        press(B_OCTUP);
        confirm_text(a, b);
        ok &= ui.menu == 0 && ui.confirm == CF_FACTORY && str_eq(a, "FACTORY RESET?") && str_eq(b, "ERASES ALL BUT SAMPLES");
        frame();
        press(B_OCTDN);
        ok &= !ui.confirm && ui.menu == 0;
        hold(B_HOME);
        ui.menu_sel = MI_FACTORY;
        press(B_OCTUP);
        ok &= ui.confirm == CF_FACTORY;
        press(B_OCTUP);                                 /* (no flash here: factory_reset erases nothing) */
        ok &= !ui.confirm && host_reboots == 0u;
        bad += check("  FACTORY RESET (the last row): OCT+ the dialog, OCT- cancels it, OCT+ answers it", ok);
    }
    ok = 1;
    for (i = 0; i < NELEM(HELP_PAGE); i++)
        ok &= !knob_named(HELP_PAGE[i].hint) && !strstr(HELP_PAGE[i].hint, "[PRESETS]") &&
              !strstr(HELP_PAGE[i].hint, "[ALGO") && !strstr(HELP_PAGE[i].hint, "[SELECT]");
    for (i = 0; i < LAYER_N; i++)
        ok &= !knob_named(HELP_LAYER[i]) && LAYERS[i].foot[0].key != KC_K14 && LAYERS[i].foot[1].key != KC_K14;
    ok &= !strstr(H_HOME, "[ALGO") && FX_KEY_FOOT[0].key != KC_PRESETS && FX_LATCH_FOOT[1].key != KC_K14;
    bad += check("  no knob, SELECT, ALGORITHM or PRESETS in a footer or a HELP hint", ok);
    go_page(GR_ROLL); frame();
    btn_down(B_REC); frames(900); btn_up(B_REC); frames(100);
    ok = ui.layer == LAYER_REC && lys.sq_row == 0u;
    turn(EN_K1, 1);
    ok &= lys.sq_row == 1u && (mr.dy != 0 || (ui_prefs & PREF_ANIM_OFF));
    turn(EN_K1, 5);
    ok &= lys.sq_row == 2u;                             /* (a step a turn, as the MENU's) */
    for (i = 0; i < 7u; i++) turn(EN_K1, 1);
    ok &= lys.sq_row == 6u;                             /* (the last, LIVE CLICK: it stops; Dah: REC STARTS PLAY gone) */
    press(B_LFO);
    ok &= !ui.layer;
    bad += check("  REC's list: KNOB 1 the row (gliding), stops at the last; another button closes it", ok);
    return bad;
}

/* (Dah) REC's rule (step recording: armed, stopped; live: armed, playing, QUANTIZE OFF nudged too): one key alone on a
 * step holding that note alone takes it out (with its tail), onto other notes it replaces them, keys together (or held
 * while another of them is) make the step exactly their notes; on an empty step the note is written */
static int has_note(const step_t *st, uint32_t note)
{
    uint32_t j;
    for (j = 0; j < st->n && st->note[j] != note; j++)
        ;
    return st_kind(st) == ST_NOTE && j < st->n;
}
static int only(const step_t *st, uint32_t a, uint32_t b)   /* exactly a (and b; 0 none) */
{
    return st_kind(st) == ST_NOTE && st->n == (b ? 2u : 1u) && has_note(st, a) && (!b || has_note(st, b)) && !st_cont(st);
}
static track_t *rule_setup(void)
{
    track_t *t;
    ui_power_on();
    rp_put(RP_COUNTIN, 0);                              /* (Dah: COUNT-IN OFF, NOTE the default: PLAY at once) */
    t = TSEL;
    t->p[P_VOICE] = V_POLY;
    track_defaults_steps(t);
    go_page(GR_ROLL);
    cursor_set(3);
    frame();
    press(B_REC);
    return t;
}
static int rec_keeps(void)
{
    int bad = 0, ok = 1;
    uint32_t i, kE = 7, kF = 8, kG = 10, kC = 5, E, F, G, C, done;
    track_t *t = rule_setup();
    E = kb_map(t, kE); F = kb_map(t, kF); G = kb_map(t, kG); C = kb_map(t, kC);
    ok &= song.rec == 1u && !song.playing && E != F && E != G;
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    tap_k(kE);
    ok &= st_kind(&t->step[3]) == ST_REST && !t->step[3].n;
    bad += check("REC on STEP (stopped): E alone, E played: removed (a REST)", ok);
    t->step[3] = (step_t){{(uint8_t)C, (uint8_t)E, (uint8_t)G}, 3, ST_NOTE, 0, 100};
    tap_k(kE);
    bad += check("  a chord C E G, E played: E alone", only(&t->step[3], E, 0));
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    tap_k(kF);
    bad += check("  E, F played: F", only(&t->step[3], F, 0));
    track_defaults_steps(t);
    key_down(kC); key_down(kE); frame(); key_up(kC); key_up(kE); frame();
    ok = only(&t->step[3], C, E);
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    key_down(kC); key_down(kE); frame(); key_up(kC); key_up(kE); frame();
    ok &= only(&t->step[3], C, E);
    bad += check("  C and E pressed together: C E (an empty step, a step holding E: never a removal)", ok);
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    key_down(kE); frame();
    ok = st_kind(&t->step[3]) == ST_REST;
    key_down(kG); frame();
    ok &= only(&t->step[3], E, G);
    key_up(kE); key_up(kG); frame();
    ok &= only(&t->step[3], E, G);
    bad += check("  E held: removed; G pressed while E is held: E G; all let go: E G", ok);
    track_defaults_steps(t);                            /* a long E (3 steps), then a C going on from it */
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    t->step[4].time = ST_TIE; t->step[5].time = ST_TIE;
    tap_k(kE);
    ok = st_kind(&t->step[3]) == ST_REST && st_kind(&t->step[4]) == ST_REST && st_kind(&t->step[5]) == ST_REST;
    t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
    t->step[4].time = ST_TIE; t->step[5] = (step_t){{(uint8_t)E, (uint8_t)C}, 2, ST_NOTE, 0, 100};
    st_set_cont(&t->step[5], 1u);                       /* (E going on, C starting) */
    tap_k(kF);
    ok &= only(&t->step[3], F, 0) && st_kind(&t->step[4]) == ST_REST && only(&t->step[5], C, 0);
    bad += check("  a long E taken out / replaced: its TIEs and its going on after it gone (C kept)", ok);
    /* live: QUANTIZE OFF, E a little early and a little late onto step 4 (index 3) holding E alone: removed */
    for (done = 0; done < 2u; done++) {
        uint32_t len, cur;
        t = rule_setup();
        song.rec = 1u << song.sel;
        t->p[P_SLEN] = 16;
        t->p[P_SQNT] = 0;
        t->step[3] = (step_t){{(uint8_t)E}, 1, ST_NOTE, 0, 100};
        transport_req = 1;
        blocks(2);
        len = 0;
        for (i = 0; i < 4000u; i++) {                   /* (to step 3, 80 % in: early for step 4; or step 4, 20 % in) */
            cur = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
            if (t->seq_idx == (done ? 3u : 2u) && t->seq_pos > (done ? cur / 5u : cur * 4u / 5u))
                break;
            blocks(1);
        }
        key_down(kE); frame(); blocks(2); key_up(kE); frame();
        len = st_kind(&t->step[3]) == ST_REST && !t->step[3].n;
        transport_req = 2; blocks(8); frame(); song.rec = 0;
        bad += check(done ? "REC playing, QUANTIZE OFF: E a little late onto a step holding E alone: removed"
                          : "REC playing, QUANTIZE OFF: E a little early onto a step holding E alone: removed", (int)len);
    }
    {   /* live: E then G held together onto an empty step: E G; across loops, notes on other steps build up */
        t = rule_setup();
        song.rec = 1u << song.sel;
        t->p[P_SLEN] = 16;
        transport_req = 1;
        blocks(2);
        for (i = 0; i < 4000u && t->seq_idx != 5u; i++)
            blocks(1);
        key_down(kE); frame(); key_down(kG); frame(); blocks(1); key_up(kE); key_up(kG); frame();
        for (i = 0; i < 4000u && t->seq_idx != 9u; i++)
            blocks(1);
        key_down(kC); frame(); blocks(1); key_up(kC); frame();
        transport_req = 2; blocks(8); frame(); song.rec = 0;
        bad += check("REC playing: E and G held together onto step 6: E G; then C on step 10: both kept",
                     has_note(&t->step[5], E) && has_note(&t->step[5], G) && has_note(&t->step[9], C));
    }
    return bad;
}

/* (Dah) inside a chord going on (step recording, POLY): a key on a note going on ends it at the step before (the
 * others go on), a new note starts there and lasts as long as the notes it joins; heard so through the sequencer */
static int goes(const step_t *s, uint32_t x)            /* NOTE step s carries x on from the step before */
{
    uint32_t k;
    for (k = 0; k < s->n && k < 4u && s->note[k] != x; k++)
        ;
    return st_kind(s) == ST_NOTE && k < s->n && ((st_cont(s) >> k) & 1u);
}
static int starts(const step_t *s, uint32_t x)
{
    return has_note(s, x) && !goes(s, x);
}
typedef struct { uint8_t ons, offs, on_at, off_at; } ce_t;
static void ce_listen(track_t *t, const uint32_t *nt, ce_t *h, uint32_t nn)   /* one loop of 16 from step 1 */
{
    uint32_t va[NVOICE], i, j, b, loops = 0, last = 0;
    uint8_t vg[NVOICE];
    memset(h, 0, nn * sizeof *h);
    for (i = 0; i < NVOICE; i++) {                      /* (before PLAY: step 1 may sound in its first block) */
        va[i] = t->v[i].age;
        vg[i] = 0;
    }
    transport_req = 1;
    for (b = 0; b < 40000u && loops < 1u; b++) {
        blocks(1);
        if (t->seq_idx < last)
            loops++;
        last = t->seq_idx;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint8_t g = (uint8_t)(v->active && v->gate), on = v->age != va[i], off = vg[i] && !g;
            for (j = 0; j < nn && nt[j] != v->note; j++)
                ;
            if (j < nn && on && !loops && !h[j].ons++)  /* (the loop's: the next one's start aside) */
                h[j].on_at = (uint8_t)last;
            if (j < nn && off && !on && !h[j].offs++)
                h[j].off_at = (uint8_t)(loops ? 16u + last : last);
            va[i] = v->age;
            vg[i] = g;
        }
    }
    transport_req = 2;
    blocks(8);
    frame();
}
static int chord_inside(void)
{
    int bad = 0, ok;
    uint32_t i, k, kE = 7, kC = 5, kG = 10, kA = 99, C, E, G, A, nt[4];
    ce_t h[4];
    track_t *t = rule_setup();
    C = kb_map(t, kC); E = kb_map(t, kE); G = kb_map(t, kG);
    for (k = 0; k < 27u; k++)
        if (kb_map(t, k) == E + 5u)
            kA = k;
    A = E + 5u;
    t->p[P_SLEN] = 16;
    t->step[0] = (step_t){{(uint8_t)C, (uint8_t)E, (uint8_t)G}, 3, ST_NOTE, 0, 100};
    for (i = 1; i < 16u; i++)
        t->step[i].time = ST_TIE;
    ok = kA < 27u && note_len(t, 0) == 16u;
    cursor_set(9); frame();
    tap_k(kE);
    ok &= st_kind(&t->step[8]) == ST_TIE && t->step[9].n == 2u && goes(&t->step[9], C) && goes(&t->step[9], G) &&
          !has_note(&t->step[9], E);
    for (i = 10; i < 16u; i++)
        ok &= st_kind(&t->step[i]) == ST_TIE;
    ok &= note_run(t, 0, C, C) == 16u && note_run(t, 0, E, E) == 9u && note_run(t, 0, G, G) == 16u;
    bad += check("inside a chord C E G (LEN 16), E pressed at step 10: E ends at 9, C G go on to 16", ok);
    tap_k(kA);
    ok = t->step[9].n == 3u && goes(&t->step[9], C) && goes(&t->step[9], G) && starts(&t->step[9], A) &&
         note_run(t, 9, A, A) == 7u && note_run(t, 0, C, C) == 16u;
    for (i = 10; i < 16u; i++)
        ok &= st_kind(&t->step[i]) == ST_TIE;
    bad += check("  then A pressed there: A starts at 10, going on with C G to 16", ok);
    nt[0] = C; nt[1] = E; nt[2] = G; nt[3] = A;
    ce_listen(t, nt, h, 4);
    ok = h[0].ons == 1u && h[0].on_at == 0u && h[2].ons == 1u && h[2].on_at == 0u && h[1].ons == 1u &&
         h[1].on_at == 0u && h[1].offs == 1u && (h[1].off_at == 8u || h[1].off_at == 9u) && h[3].ons == 1u &&
         h[3].on_at == 9u;
    ok &= h[3].offs == 1u && h[3].off_at >= 15u;       /* (C G: on into the next loop's C E G) */
    if (!ok)
        for (k = 0; k < 4u; k++)
            printf("  note %u: %u on (step %u), %u off (step %u)\n", nt[k], h[k].ons, h[k].on_at + 1u, h[k].offs, h[k].off_at + 1u);
    bad += check("  played: C G A E on once each (C E G at 1, A at 10), E off at 9's end, A at 16's", ok);
    cursor_set(9); frame();
    tap_k(kA);
    ok = t->step[9].n == 2u && !has_note(&t->step[9], A) && note_run(t, 0, C, C) == 16u;
    for (i = 10; i < 16u; i++)
        ok &= st_kind(&t->step[i]) == ST_TIE;
    tap_k(kG);
    ok &= t->step[9].n == 1u && goes(&t->step[9], C) && note_run(t, 0, G, G) == 9u && note_run(t, 0, C, C) == 16u;
    cursor_set(12); frame();
    key_down(kC); key_down(kE); frame(); key_up(kC); key_up(kE); frame();   /* (both at once: C ends, E comes in) */
    ok &= t->step[12].n == 1u && starts(&t->step[12], E) && note_run(t, 12, E, E) == 4u && note_run(t, 0, C, C) == 12u;
    for (i = 13; i < 16u; i++)
        ok &= st_kind(&t->step[i]) == ST_TIE;
    bad += check("  A again: out; G: ends at 9; C and E together at 13: C ends, E comes in to 16", ok);
    cursor_set(0); frame();
    tap_k(kC);
    ok = only(&t->step[0], C, 0) && note_run(t, 0, C, C) == 1u && note_run(t, 12, E, E) == 4u;
    bad += check("  on the chord's first step the rules as before: C alone pressed, C alone (the others' tails out)", ok);
    {   /* full: 4 notes going on, a fifth: 4 NOTES MAX */
        uint32_t kx = 99;
        track_defaults_steps(t);
        t->step[0] = (step_t){{(uint8_t)C, (uint8_t)E, (uint8_t)G, (uint8_t)A}, 4, ST_NOTE, 0, 100};
        for (i = 1; i < 16u; i++)
            t->step[i].time = ST_TIE;
        for (k = 0; k < 27u; k++)
            if (kb_map(t, k) != C && kb_map(t, k) != E && kb_map(t, k) != G && kb_map(t, k) != A && kb_map(t, k) != KB_SILENT)
                kx = k;
        cursor_set(5); frame();
        tap_k(kx);
        ok = msg_is("4 NOTES MAX") && st_kind(&t->step[5]) == ST_TIE && note_run(t, 0, C, C) == 16u;
        bad += check("  4 notes going on, a fifth pressed: 4 NOTES MAX, nothing changed", ok);
    }
    {   /* a long pattern: the chord over page 0's end (LEN 128, steps 61 .. 72), E ends at 66 */
        track_defaults_steps(t);
        t->p[P_SLEN] = 128;
        *ed_st(t, 60) = (step_t){{(uint8_t)C, (uint8_t)E, (uint8_t)G}, 3, ST_NOTE, 0, 100};
        for (i = 61; i < 72u; i++) {
            step_t *s = ed_st(t, i);
            memset(s, 0, sizeof *s);
            s->time = ST_TIE;
        }
        cursor_set(66); frame();
        tap_k(kE);
        tap_k(kA);
        ok = note_run(t, 60, C, C) == 12u && note_run(t, 60, E, E) == 6u && starts(ui_st(t, 66), A) &&
             note_run(t, 66, A, A) == 6u && st_kind(ui_st(t, 72)) != ST_TIE;
        bad += check("  a long pattern (LEN 128, a chord over page 0's end): E ends at 66, A from 67 to 72", ok);
    }
    press(B_REC);
    return bad;
}

/* (Dah) SAVE > FILE: KNOB 1 the projects' list, OPEN COPY NEW on KNOB 2..4; DELETE is OCT- held 0.5 s (the dialog;
 * NO PROJECT, STOP FIRST), its release no tap; the footer says it */
static int file_page(void)
{
    int bad = 0, ok;
    khint_t kh[4];
    uint32_t okm, n, i;
    char ha[16], hb[16];
    ui_power_on();
    go_page(GR_FILE);
    frame();
    ok = act_cols() == 14u && str_eq(act_name(0), "PROJECT") && str_eq(act_name(1), "OPEN") && str_eq(act_name(3), "NEW");
    turn(EN_K1, 1);
    ok &= ui.act == 0u;                                 /* (KNOB 1: the list, no action picked) */
    n = foot_keys(kh, &okm, ha, hb);
    for (i = 0; i < n && !(kh[i].key == KC_OCTDN && str_eq(kh[i].act, "(HOLD) DELETE")); i++)
        ;
    ok &= i < n;
    bad += check("SAVE > FILE: KNOB 1 the list, KNOB 2..4 OPEN COPY NEW; the footer OCT- (HOLD) DELETE", ok);
    btn_down(B_OCTDN);
    frames(700);
    btn_up(B_OCTDN);
    frame();
    ok = !ui.confirm && msg_is("NO PROJECT") && cur_page()->graph == GR_FILE;
    song.playing = 1;
    btn_down(B_OCTDN);
    frames(700);
    btn_up(B_OCTDN);
    frame();
    ok &= !ui.confirm && msg_is("STOP FIRST");
    song.playing = 0;
    bad += check("  OCT- held 0.5 s: DELETE asked (no project: NO PROJECT; playing: STOP FIRST), never without the dialog", ok);
    return bad;
}

/* (Dah) OCT- held 0.5 s deletes the track picked, any one (asked): on MIXER and on HOME; STOP FIRST, ONE TRACK AT LEAST */
static int del_track_hold(void)
{
    int bad = 0, ok;
    ui_power_on();
    song.ntrk = 4;
    trk_count_changed();
    track_select(0);
    go_home();
    frame();
    btn_down(B_OCTDN); frames(700); btn_up(B_OCTDN); frame();
    ok = ui.confirm == CF_DEL_TRK && ui.confirm_trk == 0u;
    press(B_OCTUP);                                     /* (yes) */
    ok &= !ui.confirm && trk_count() == 3u && msg_is("TRACK DELETED");
    bad += check("HOME: OCT- held asks DELETE TRACK 1? (the first: any one), OCT+ deletes it, 3 tracks", ok);
    song.playing = 1;
    btn_down(B_OCTDN); frames(560); btn_up(B_OCTDN); frame();
    ok = !ui.confirm && msg_is("STOP FIRST");
    song.playing = 0;
    song.ntrk = 1;
    trk_count_changed();
    btn_down(B_OCTDN); frames(560); btn_up(B_OCTDN); frame();
    ok &= !ui.confirm && msg_is("ONE TRACK AT LEAST");
    bad += check("  playing: STOP FIRST; one track: ONE TRACK AT LEAST", ok);
    return bad;
}

/* (Dah) REC's held menu: LOOP CUE (ON by default) and REC MODE (OVERDUB by default, REPLACE), bits 6 and 5 of the byte
 * MENU > LEDS's INV level is in (kept by LEDS), into seq.c (loop_cue, rec_replace) every frame */
static int rec_rows(void)
{
    int bad = 0, ok;
    ui_power_on();
    frame();
    ok = ly_rows(LAYER_REC) == 7u && rl_get(3) == 1u && rl_get(4) == 0u && loop_cue && !rec_replace &&
         str_eq(rl_name(4, 0), "OVERDUB") && str_eq(rl_name(4, 1), "REPLACE") && str_eq(REC_RL[3], "LOOP CUE");
    rec_set(3, 0);
    rec_set(4, 1);
    frame();
    ok &= rl_get(3) == 0u && rl_get(4) == 1u && !loop_cue && rec_replace;
    menu_put(MI_LEDS, LEDS_ROWS - 1u);                  /* (LEDS INV HI: its level beside them) */
    menu_put(MI_LEDS, 0);
    frame();
    ok &= rl_get(3) == 0u && rl_get(4) == 1u;
    bad += check("REC layer: LOOP CUE ON, REC MODE OVERDUB by default; OFF / REPLACE set, kept through MENU > LEDS", ok);
    /* (Dah) CLICK OUT (SOUND by default, VISUAL, BOTH) and LIVE CLICK (OFF by default: LIVE MODE clicks nothing) */
    ok = rl_get(5) == 0u && rl_get(6) == 0u && click_out == 1u && str_eq(rl_name(5, 1), "VISUAL") &&
         str_eq(REC_RL[6], "LIVE CLICK");
    rec_set(5, 1);
    frame();
    ok &= rl_get(5) == 1u && click_out == 2u;
    rec_set(5, 2);
    live_mode = 1;
    frame();
    ok &= click_out == 0u;
    rec_set(6, 1);
    frame();
    ok &= rl_get(6) == 1u && click_out == 3u;
    menu_put(MI_LEDS, LEDS_ROWS - 1u);
    menu_put(MI_LEDS, 0);
    frame();
    ok &= rl_get(5) == 2u && rl_get(6) == 1u && click_out == 3u;
    click_seen = 2;                                     /* (a bar's first: the panel inverted, then back) */
    frame();
    ok &= !click_seen;
    live_mode = 0;
    rec_set(5, 0);
    rec_set(6, 0);
    frame();
    ok &= click_out == 1u;
    bad += check("REC layer: CLICK OUT SOUND by default, VISUAL / BOTH; LIVE CLICK OFF (LIVE: none), ON; kept through LEDS", ok);
    ui_leds_inv &= (uint8_t)~REC_BITS;
    frame();
    return bad;
}

/* (Dah) GLO > SONG: the GRID (where PLAY / RESTART start) and the section picked, the last moved wins: the VIEW's GRID
 * moved into section 3, then section 2 picked: from 2's start; the GRID moved again: from it; playing, a section picked
 * moves it for the next PLAY (the song plays on) */
static int song_grid(void)
{
    int bad = 0, ok;
    uint32_t r, k;
    ui_power_on();
    chain_defaults(&chain_config);
    chain_config.count = 3;
    for (r = 0; r < 3u; r++) {
        for (k = 0; k < NTRK; k++)
            chain_config.row[r].slot[k] = k ? (uint8_t)CHAIN_SILENT : 1u;
        chain_config.row[r].repeat = 1;
    }
    trk[0].p[P_SLEN] = 64;                              /* (a section: four bars) */
    go_page(GR_SONG);
    frame();
    song_view_knob(0, 5);                               /* (VIEW: GRID five bars on: section 2, its 2nd bar) */
    ok = chain_from_row == 1u && chain_from_u == SG_BARU;
    ui.song_row = 0;
    turn(EN_K1, 2);                                     /* (section 3 picked) */
    ok &= ui.song_row == 2u && chain_from_row == 2u && chain_from_u == 0u;
    turn(EN_K1, -1);
    ok &= chain_from_row == 1u && chain_from_u == 0u;
    song_view_knob(0, -3);
    ok &= chain_from_row == 0u && chain_from_u == SG_BARU;   /* (the GRID last: it wins) */
    bad += check("SONG: the GRID and the section picked, the last moved decides where PLAY starts", ok);
    ok = !chain_prepare();
    blocks(40); frame();
    ok &= chain.running && chain.row == 0u;
    turn(EN_K1, 1);                                     /* (section 3: song_row 1 -> 2) */
    ok &= chain.running && chain.row == 0u && chain_from_row == 2u && chain_from_u == 0u;
    transport_req = 2;
    blocks(8); frame();
    chain.running = chain.armed = 0;
    ok &= !chain_prepare();
    blocks(8); frame();
    ok &= chain.running && chain.row == 2u;
    transport_req = 2;
    blocks(8); frame();
    chain.running = chain.armed = 0;
    bad += check("  playing: a section picked, the song plays on; the next PLAY from it", ok);
    return bad;
}

/* (Dah) SAVE held 0.7 s: the project open saved over itself (no project open here: the NAME page, FILE's COPY, a new
 * one); its release opens no SAVE page; playing: STOP FIRST */
static int save_hold(void)
{
    int bad = 0, ok;
    uint32_t pg;
    ui_power_on();
    go_home();
    frame();
    hold(B_SAVE);
    ok = name_on() && nm.kind == NK_ARCH_SAVE && ui.home;
    press(B_OCTDN);                                     /* (NAME cancelled) */
    ok &= !name_on() && ui.home;
    go_page(GR_ROLL);
    pg = ui.page;
    song.playing = 1;
    btn_down(B_SAVE); frames(750);
    ok &= msg_is("STOP FIRST") && !name_on();
    btn_up(B_SAVE); frame();
    ok &= ui.page == pg && !ui.home;
    song.playing = 0;
    press(B_SAVE);
    ok &= cur_page()->fam == FAM_SAVE;                  /* (a tap: the SAVE pages as before) */
    bad += check("SAVE held: the project open saved (none: the NAME page, a new one; playing: STOP FIRST), no page", ok);
    return bad;
}

/* FINE LEN (ui_input.c step_edit, ui.c note_set_len10): SEQ > STEP's KNOB 3 on a note, turned slowly a tenth a detent,
 * fast a whole step; the LEN card "1.3" */
static int fine_len(void)
{
    track_t *t;
    uint32_t i, a, b;
    ui_power_on();
    song.sel = 0;
    t = &trk[0];
    track_defaults_steps(t);
    t->p[P_SLEN] = 16;
    t->p[P_VOICE] = V_POLY;
    t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0};
    go_page(GR_ROLL);
    ui.cursor = 0;
    frame();
    for (i = 0; i < 3u; i++) {
        memset(ui.enc_t, 0, sizeof ui.enc_t);          /* (a slow hand: a new turn each detent) */
        turn(EN_K3, 1);
    }
    a = note_len10(t, 0) * (fine_at(&motion, 0, 1) == 3u);
    for (i = 0; i < 6u; i++) {                         /* (a detent a frame: fast) */
        host_enc[panel.enc[EN_K3]] += panel.dir[EN_K3];
        frame();
    }
    b = note_len10(t, 0);
    memset(ui.enc_t, 0, sizeof ui.enc_t);
    turn(EN_K3, -1);
    return check("FINE LEN: KNOB 3 slowly 1 -> 1.3 (its tenths on step 2), fast 1.4 then a step a detent (6.4), back 6.3",
                 a == 13u && b == 64u && note_len10(t, 0) == 63u &&
                 fine_at(&motion, 0, 6) == 3u);   /* (fast: the first detent of a turn a tenth, then a step each) */
}

/* (Dah) SUSTAIN: ARP OFF, ARP 2 HOLD ON: a key latches its note, pressed again lets it go; another track picked,
 * the latched ones keep sounding; HOLD off: all let go */
static uint32_t trk_gates(uint32_t p)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[p].v[i].gate != 0;
    return n;
}
static int sustain(void)
{
    int bad = 0, ok;
    ui_power_on();
    song.playing = 0;
    track_select(0); frame();
    set_engine(0);
    TSEL->p[P_AMODE] = 0;
    TSEL->p[P_AHOLD] = 1;
    TSEL->p[P_VOICE] = V_POLY;
    go_home(); frame(); blocks(20);
    key_down(white(3)); frame(); key_up(white(3)); frame(); blocks(4);
    ok = trk_gates(0) == 1u;
    key_down(white(5)); frame(); key_up(white(5)); frame(); blocks(4);
    ok &= trk_gates(0) == 2u;
    key_down(white(3)); frame(); key_up(white(3)); frame(); blocks(4);
    ok &= trk_gates(0) == 1u;
    ok &= (play_leds() >> white(5) & 1u) && !(play_leds() >> white(3) & 1u);
    bad += check("SUSTAIN (ARP OFF, HOLD ON): a key latches, again lets go", ok);
    track_select(1); frame();
    trk[1].p[P_AMODE] = trk[1].p[P_AHOLD] = 0;
    key_down(white(1)); frame(); blocks(2);
    ok = trk_gates(0) == 1u && trk_gates(1) >= 1u;
    key_up(white(1)); frame(); blocks(2);
    ok &= trk_gates(0) == 1u && trk_gates(1) == 0u;
    trk[0].p[P_AHOLD] = 0; blocks(2); frame();
    ok &= trk_gates(0) == 0u;
    bad += check("SUSTAIN: another track plays, the latched note keeps on; HOLD off lets it go", ok);
    track_select(0); frame();
    {   /* MIDI IN, ROUT SEL: a key latches on the track selected, another track picked keeps it, again lets go */
        int16_t r0 = song.g[G_ROUTE];
        song.g[G_ROUTE] = ROUTE_SEL; blocks(2);
        TSEL->p[P_AHOLD] = 1;
        midi_note_event(0, 60, 100); blocks(2); midi_note_event(0, 60, 0); blocks(2);
        ok = trk_gates(0) == 1u && !midi_owners[0];
        track_select(1); frame(); blocks(2);
        midi_note_event(0, 60, 100); blocks(2);
        ok &= trk_gates(0) == 1u && trk_gates(1) >= 1u;
        midi_note_event(0, 60, 0); blocks(2);
        ok &= trk_gates(0) == 1u && !trk_gates(1);
        track_select(0); frame(); blocks(2);
        midi_note_event(0, 60, 100); midi_note_event(0, 60, 0); blocks(2);
        ok &= !trk_gates(0);
        /* the ARP on: HOLD keeps its notes over another track picked too */
        TSEL->p[P_AMODE] = 1; blocks(2);
        midi_note_event(0, 60, 100); blocks(2); midi_note_event(0, 60, 0); blocks(2);
        track_select(1); frame(); blocks(2);
        ok &= trk[0].nheld == 1u;
        track_select(0); frame();
        TSEL->p[P_AMODE] = TSEL->p[P_AHOLD] = 0; blocks(2);
        ok &= !trk[0].nheld && !trk_gates(0);
        song.g[G_ROUTE] = r0; blocks(2);
        bad += check("SUSTAIN: MIDI IN with ROUT SEL latches too, kept over another track; the ARP's HOLD as well", ok);
    }
    {   /* two chords that share notes, in every VOIC: the first let go leaves the second whole; a mono track */
        uint32_t two, one, a;
        uint8_t w[16];
        int32_t vc;
        ok = 1;
        TSEL->p[P_AHOLD] = 1;
        TSEL->p[P_CHRD] = 2;
        for (vc = TP[P_VOIC].min; vc <= TP[P_VOIC].max; vc++) {
            TSEL->p[P_VOIC] = (int16_t)vc;
            key_down(white(6)); key_up(white(6)); blocks(2);
            one = trk_gates(0);
            memcpy(w, SUS_BITS(0), sizeof w);
            key_down(white(4)); key_up(white(4)); blocks(2);
            two = trk_gates(0);
            ok &= one > 1u && two > one;
            for (a = 0; a < 16u; a++)
                ok &= (SUS_BITS(0)[a] & w[a]) == w[a];
            key_down(white(4)); key_up(white(4)); blocks(2);
            ok &= trk_gates(0) == one && !memcmp(w, SUS_BITS(0), sizeof w);
            key_down(white(6)); key_up(white(6)); blocks(2);
            ok &= !trk_gates(0) && !sus_any(0);
        }
        TSEL->p[P_VOIC] = TP[P_VOIC].def;
        TSEL->p[P_CHRD] = 0;
        TSEL->p[P_VOICE] = V_MONO;
        key_down(white(4)); key_up(white(4)); blocks(2);
        ok &= trk_gates(0) == 1u;
        TSEL->p[P_AMODE] = 1; blocks(2);
        ok &= !sus_any(0) && !TSEL->nheld;
        TSEL->p[P_AMODE] = TSEL->p[P_AHOLD] = 0;
        blocks(4);
        bad += check("SUSTAIN: two chords sharing notes, MONO; the ARP on lets go", ok);
    }
    return bad;
}

/* (Dah) DRONE: HOLD ON, a chord tied over the pattern: no new attack over the loop's end; LIVE's pattern change: the
 * note both chords have goes on, a longer track changes with the selected one; HOLD OFF: struck again as before. The
 * notes latched while recording hand over to the pattern picked. No preview while notes are held */
static void dr_run(uint32_t n)
{
    int32_t o[2u * CTL];
    while (n--) {
        live_pat_poll();
        mix_block(o, CTL);
    }
}
static void dr_pat(track_t *t, uint32_t len, uint32_t a, uint32_t b)
{
    uint32_t i;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = (int16_t)len;
    t->step[0].n = 2;
    t->step[0].note[0] = (uint8_t)a;
    t->step[0].note[1] = (uint8_t)b;
    t->step[0].vel = 100;
    for (i = 1; i < len; i++)
        t->step[i].time = ST_TIE;
}
static uint32_t dr_age(uint32_t p, uint32_t note)       /* the voice holding note: its age (0: none) */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[p].v[i].gate && trk[p].v[i].note == note)
            return trk[p].v[i].age;
    return 0;
}
static int drone(void)
{
    int bad = 0, ok, h;
    uint32_t syn = 0;
    uint32_t p, a, b, k;
    for (h = 1; h >= 0; h--) {
        ui_power_on();
        song.playing = 0;
        song.g[G_BPM] = 120;
        for (p = 0; p < 2u; p++) {
            track_select(p);
            set_engine(0);
            TSEL->p[P_VOICE] = V_POLY;
            TSEL->p[P_AHOLD] = (int16_t)h;
            TSEL->p[P_SUS] = 127;
        }
        track_select(0);
        dr_run(8);
        dr_pat(&trk[0], 16, 60, 65);
        dr_pat(&trk[1], 32, 48, 53);
        ok = !pattern_go_all(2);
        dr_pat(&trk[0], 16, 60, 64);
        dr_pat(&trk[1], 32, 48, 55);
        ok &= !pattern_go_all(1);
        transport_req = 1;
        dr_run(400);
        a = dr_age(0, 60);
        ok &= a && dr_age(0, 65) && dr_age(1, 53);
        dr_run(2800);                                   /* (a loop on) */
        ok &= h ? dr_age(0, 60) == a : dr_age(0, 60) != a;
        b = dr_age(1, 48);
        live_pat = 2;                                   /* (in track 2's last quarter; track 1's end is its middle) */
        while (ps_num(0) != 2u)
            dr_run(1);
        dr_run(3000);
        ok &= !live_pat && dr_age(0, 64) && !dr_age(0, 65) && (dr_age(0, 60) == a) == h;
        ok &= dr_age(1, 55) && !dr_age(1, 53);
        if (h)
            ok &= dr_age(1, 48) == b;
        transport_req = 2;
        dr_run(4);
        ok &= !trk_gates(0) && !trk_gates(1);
        bad += check(h ? "DRONE (HOLD ON): held chords go on over the loop and LIVE's change, only what differs moves" :
                         "DRONE: HOLD OFF, struck again at each loop, as before", ok);
    }
    ui_power_on();                                      /* recorded with the keys latched */
    song.playing = 0;
    track_select(0);
    set_engine(0);
    dr_run(8);
    TSEL->p[P_VOICE] = V_POLY;
    TSEL->p[P_AHOLD] = 1;
    TSEL->p[P_SUS] = 127;
    memset(TSEL->step, 0, sizeof TSEL->step);
    ok = !pattern_go_all(2);
    dr_pat(TSEL, 16, 62, 69);
    ok &= !pattern_go_all(1);
    song.rec = 1;
    go_home();
    frame();
    transport_req = 1;
    dr_run(20);
    key_down(white(3)); key_up(white(3));
    key_down(white(5)); key_up(white(5));
    dr_run(3000);
    a = trk_gates(0);
    dr_run(3000);
    ok &= a == 2u && trk_gates(0) == 2u && sus_any(0) && TSEL->step[0].n == 2u;
    song.rec = 0;
    live_pat = 2;
    while (ps_num(0) != 2u)
        dr_run(1);
    dr_run(600);
    ok &= !sus_any(0) && trk_gates(0) == 2u && dr_age(0, 62) && dr_age(0, 69);
    transport_req = 2;
    dr_run(4);
    ok &= !trk_gates(0);
    bad += check("DRONE: a chord latched while recording loops, then hands over to the pattern picked", ok);
    key_down(white(3)); key_up(white(3)); dr_run(4);    /* no preview: latched on track 1, a sound picked on track 2 */
    track_select(1); frame(); dr_run(4);
    set_engine(0); dr_run(20);
    pv_req = 2; dr_run(4);
    ok = !trk_gates(1) && trk_gates(0) == 1u;
    pv_req = 2u | 0x80u; dr_run(4);                     /* (DICE's is heard) */
    ok &= trk_gates(1) == 1u;
    dr_run(1200);
    trk[0].p[P_AHOLD] = 0; dr_run(4);
    pv_req = 2; dr_run(4);
    ok &= trk_gates(1) == 1u && !trk_gates(0);
    dr_run(1200);
    bad += check("HOLD: a sound picked while notes are held plays no preview; nothing held, it does", ok);
    ok = 1;                                             /* DICE on every engine and STYLE: in range, undone exactly */
    track_select(0); frame();
    for (p = 0; p < NENG_SHOWN; p++) {
        uint32_t e = eng_vis(p), i, r;
        int16_t was[P_COUNT];
        if (e == ENGI_DRUM)
            continue;
        set_engine(e); dr_run(20);
        for (k = 0; k < 4u * DC_NSTYLE * 6u; k++) {
            dc.dose = (uint8_t)(k % 4u);
            dc.style = (uint8_t)(k / 4u % DC_NSTYLE);
            if (TSEL->eng_req != e) { set_engine(e); dr_run(8); }
            memcpy(was, TSEL->p, sizeof was);
            dc.ok = 0;
            fm1_ms += 1000;
            dc_knob(1);
            r = TSEL->eng_req % NENGINES;
            if (dc.dose == 3u) {
                syn |= 1u << r;
                if (r == e || r == ENGI_DRUM || ENGINES[r] == &ENG_SLICE || !eng_fits(0, r))
                    ok = 0;
            } else
                ok &= r == e;
            for (i = 0, r = 0; i < P_COUNT; i++) {
                const param_desc_t *d = param_desc_of(TSEL->eng_req, i);
                if (TSEL->p[i] < d->min || TSEL->p[i] > d->max)
                    r = 1;
            }
            if (TSEL->p[P_SUS] && TSEL->p[P_ED_PIT] && dc.dose == 2u)
                r = 2;
            if (dc.style && TSEL->p[P_VOICE] != DC_SV[dc.style])
                r = 3;
            fm1_ms += 1000;
            dc_knob(-1);
            if (memcmp(was, TSEL->p, sizeof was) || TSEL->eng_req != e)
                r = 4;
            fm1_ms += 1000;
            dc_knob(1);
            fm6_poll();
            if (r) {
                printf("  DICE %s style %u dose %u: %u\n", ENGINES[e]->name, dc.style, dc.dose, r);
                ok = 0;
            }
        }
    }
    pv_req = 0;
    ok &= __builtin_popcount(syn) >= 10;                /* (SYNTH: all of them come up) */
    bad += check("DICE: every engine, STYLE and DOSE in range, in tune, undone exactly", ok);
    return bad;
}

/* (Dah) the MASTER's keys: the linked tracks' holds moved, cut, brought back; the root lit; an unlinked track left alone;
 * a drone pattern moved in its middle, its steps as written; recorded, the notes without the move */
static uint32_t ms_down(uint32_t note)                  /* FM-1 key of a MIDI note */
{
    return note - 53u - 12u * (uint32_t)song.octave;
}
static void ms_hit(uint32_t note)
{
    key_down(ms_down(note)); frame(); key_up(ms_down(note)); frame(); dr_run(4);
}
/* (Dah) a sound changed under notes held: they stop and start again on it (a latch, a key, the pattern's), one let go in
 * between does not; DICE and a preset alike */
static int sound_again(void)
{
    int bad = 0, ok = 1;
    uint32_t a, k, e;
    ui_power_on();
    song.playing = 0;
    track_select(0);
    for (k = 0; k < 4u; k++) {                          /* latched POLY, a key MONO, .. on two engines */
        e = k & 1u ? ENGI_FM6 : 0u;
        set_engine(e); dr_run(20);
        TSEL->p[P_AHOLD] = k < 2u;
        TSEL->p[P_AMODE] = 0;
        TSEL->p[P_VOICE] = k < 2u ? V_POLY : V_MONO;
        go_home(); frame(); song.octave = 0;
        key_down(ms_down(60)); if (k < 2u) key_up(ms_down(60));
        dr_run(40);
        a = dr_age(0, 60);
        ok &= a != 0u;
        apply_preset(1);
        if (k >= 2u) TSEL->p[P_VOICE] = V_MONO;
        dr_run(8);
        ok &= dr_age(0, 60) > a && trk_gates(0) == 1u;
        a = dr_age(0, 60);
        dc.dose = 2; dc.style = 1; dc.ok = 0; fm1_ms += 1000;
        dc_knob(1);
        dr_run(8);
        ok &= dr_age(0, 60) > a;
        TSEL->p[P_AHOLD] = 0;
        key_up(ms_down(60)); dr_run(4);
        ok &= !trk_gates(0) && !snd_cap && !snd_trk;
    }
    set_engine(0); dr_run(20);
    TSEL->p[P_AHOLD] = 0;
    TSEL->p[P_VOICE] = V_POLY;
    key_down(ms_down(60)); key_down(ms_down(64)); dr_run(20);
    snd_cut(TSEL);
    key_up(ms_down(64));
    snd_back(TSEL);
    dr_run(4);
    ok &= dr_age(0, 60) && !dr_age(0, 64);
    key_up(ms_down(60)); dr_run(2000);
    pv_req = 0;
    bad += check("SOUND: a preset or DICE under held notes: they stop and start again on it, clean", ok);
    return bad;
}

/* (Dah) a hold recorded: round the whole loop, never struck again; STOP lets every hold go; PLAY brings the recorded one
 * back at once, wherever in the loop it was pressed; one latched before PLAY is recorded from step 1; the ARP's too let go */
static int hold_rec(void)
{
    int bad = 0, ok, md;
    uint32_t a, b, i, q;
    for (md = 0; md < 6; md++) {                        /* QUANTIZE ON / 50 %; pressed together, apart, before PLAY */
        ui_power_on();
        ms_reset();
        song.playing = 0;
        song.g[G_BPM] = 120;
        track_select(0);
        set_engine(0); dr_run(20);
        TSEL->p[P_VOICE] = V_POLY;
        TSEL->p[P_AHOLD] = 1;
        TSEL->p[P_AMODE] = 0;
        TSEL->p[P_SUS] = 127;
        TSEL->p[P_SQNT] = md & 1 ? 3 : 1;
        TSEL->p[P_SLEN] = 16;
        memset(TSEL->step, 0, sizeof TSEL->step);
        go_home(); frame(); song.octave = 0;
        q = (uint32_t)md / 2u;
        song.rec = 1;
        if (q == 2u) {
            key_down(ms_down(60)); key_up(ms_down(60)); key_down(ms_down(67)); key_up(ms_down(67)); dr_run(4);
        }
        cin_wait = q == 2u;                             /* (COUNT-IN NOTE: the hold is the note) */
        cin_bars = 0;
        transport_req = 1;
        dr_run(920);
        ok = song.playing && (q == 2u || TSEL->seq_idx >= 4u);
        if (q < 2u) {
            key_down(ms_down(60)); key_up(ms_down(60));
            if (q) dr_run(700);
            key_down(ms_down(67)); key_up(ms_down(67));
        }
        dr_run(4);
        a = dr_age(0, 60); b = dr_age(0, 67);
        dr_run(9000);
        ok &= a && b && dr_age(0, 60) == a && dr_age(0, 67) == b && trk_gates(0) == 2u;
        ok &= q < 2u || (st_kind(&TSEL->step[0]) == ST_NOTE && TSEL->step[0].n == 2u);
        song.rec = 0;
        transport_req = 2; dr_run(4);
        ok &= !trk_gates(0) && !sus_any(0);
        for (i = 0; i < 2u; i++) {
            transport_req = 1; dr_run(3);
            a = dr_age(0, 60); b = dr_age(0, 67);
            ok &= a && b && trk_gates(0) == 2u;
            dr_run(9000);
            ok &= dr_age(0, 60) == a && dr_age(0, 67) == b && trk_gates(0) == 2u;
            transport_req = 2; dr_run(4);
            ok &= !trk_gates(0);
        }
        if (!ok) printf("  hold recorded, case %d: a %u b %u gates %u\n", md, a, b, trk_gates(0));
        bad += check(q == 2u ? "HOLD recorded: latched before PLAY, from step 1; STOP lets go, PLAY brings it back" :
                     q ? "HOLD recorded: two keys apart: round the loop, not struck again; STOP, PLAY" :
                         "HOLD recorded: a chord in the middle: round the loop, not struck again; STOP, PLAY", ok);
    }
    TSEL->p[P_AMODE] = 1; dr_run(2);
    key_down(ms_down(60)); key_up(ms_down(60)); dr_run(10);
    ok = TSEL->nheld == 1u;
    memset(TSEL->step, 0, sizeof TSEL->step);
    transport_req = 1; dr_run(50); transport_req = 2; dr_run(4);
    ok &= !TSEL->nheld;
    bad += check("HOLD: STOP lets the ARP's go too", ok);
    return bad;
}

/* (Dah) PHYS and GRAIN on any two tracks at a time: a third refused; the part whose region is taken plays on, its state
 * moved; one given up, another track can have it; every region still one part's */
static int big_two(void)
{
    int bad = 0, ok = 1;
    uint32_t p, r, g, a;
    for (g = 8, r = 0; r < 28u; r++) {
        uint32_t x = (r * 5u) % 8u, y = (x + 1u + r % 7u) % 8u, z = (y + 1u) % 8u;
        z = z == x ? (z + 1u) % 8u : z;
        ui_power_on();
        song.playing = 0;
        for (p = 0; p < 8u; p++)
            set_engine_of(&trk[p], p & 1u ? ENGI_DRUM : ENGI_FM6);
        dr_run(20);
        for (p = 0; p < 8u; p++) {
            trk[p].p[P_VOICE] = V_POLY;
            trk_note_on(&trk[p], p & 1u ? 36u : 60u, 100);
        }
        dr_run(6);
        a = 0;
        for (p = 0; p < 8u; p++)
            a += trk[p].v[0].active;
        ok &= a == 8u;
        set_engine_of(&trk[x], ENGI_PHYS); dr_run(12);
        set_engine_of(&trk[y], g); dr_run(12);
        ok &= trk[x].engine == ENGI_PHYS && trk[y].engine == g && !eng_fits(z, ENGI_PHYS) && eng_fits(x, g);
        for (p = 0, a = 0; p < 8u; p++) {
            a |= 1u << ENG_REG(p);
            if (p != x && p != y)
                ok &= trk[p].engine == (p & 1u ? ENGI_DRUM : ENGI_FM6) && ENG_REG(p) >= NPART_BIG && trk[p].v[0].active;
        }
        ok &= a == 0xFFu && ENG_REG(x) < NPART_BIG && ENG_REG(y) < NPART_BIG;
        for (p = 0; p < 8u; p++)                        /* they all still sound */
        {
            trk_all_off(&trk[p]);
            trk_note_on(&trk[p], p & 1u && p != x && p != y ? 38u : 60u, 100);
            trk[p].peak = 0;
            dr_run(200);
            ok &= trk[p].peak > 100;
        }
        set_engine_of(&trk[z], ENGI_PHYS); dr_run(12);  /* (refused: ANALOG) */
        ok &= trk[z].engine == 0u;
        set_engine_of(&trk[x], 0); dr_run(12);
        set_engine_of(&trk[z], ENGI_PHYS); dr_run(12);
        ok &= trk[z].engine == ENGI_PHYS && ENG_REG(z) < NPART_BIG && trk[y].engine == g;
    }
    bad += check("PHYS and GRAIN: any two tracks at a time, a third refused, the others play on", ok);
    for (ok = 1, r = 0; r < 64u; r++) {                 /* a track deleted: the large regions go with their tracks */
        uint32_t x = r % 8u, y = (x + 1u + r / 8u % 7u) % 8u, d = (r * 3u + r / 8u) % 8u, n;
        ui_power_on(); song.playing = 0; song.ntrk = 8; trk_count_changed();
        for (p = 0; p < 8u; p++)
            set_engine_of(&trk[p], p & 1u ? ENGI_DRUM : ENGI_FM6);
        dr_run(20);
        set_engine_of(&trk[x], ENGI_PHYS); dr_run(12);
        set_engine_of(&trk[y], 8); dr_run(12);
        track_delete(d); dr_run(12);
        for (a = n = p = 0; p < 8u; p++) {
            a |= 1u << ENG_REG(p);
            if (p < 7u && eng_big(trk[p].engine)) { n++; ok &= ENG_REG(p) < NPART_BIG; }
        }
        ok &= a == 0xFFu && song.ntrk == 7u && n == 2u - (d == x || d == y);
        if (d != x) ok &= trk[x - (x > d)].engine == ENGI_PHYS;
        for (p = 0; p < 7u; p++) {
            trk[p].p[P_VOICE] = V_POLY; trk[p].peak = 0;
            trk_note_on(&trk[p], trk[p].engine == ENGI_DRUM ? 36u : 60u, 100); dr_run(200);
            ok &= trk[p].peak > 100;
        }
    }
    bad += check("PHYS and GRAIN: a track deleted, before, after or one of them: their memory with them, all sound", ok);
    ui_power_on();
    return bad;
}

/* (Dah) a hit placed on the DRUM grid, by a key or the HIT knob: heard stopped, never while it plays */
static int place_quiet(void)
{
    int bad = 0, ok = 1;
    uint32_t m, w;
    ui_power_on(); ms_reset(); song.playing = 0;
    track_select(0); set_engine(ENGI_DRUM); dr_run(8);
    memset(TSEL->step, 0, sizeof TSEL->step);
    go_title("STEP"); frame();
    for (m = 0; m < 2u; m++) {
        if (m) { transport_req = 1; dr_run(20); frame(); ok &= song.playing; }
        for (w = 0; w < 2u; w++) {
            pv_req = pv_want = 0;
            ui.lane = 2;
            grid_edit(2, -1); ok &= !pv_req;
            if (w) grid_edit(2, 1); else grid_keys(1u << 2);
            ok &= (pv_req != 0) == !m;
        }
        pv_req = pv_want = 0;
    }
    transport_req = 2; dr_run(8);
    bad += check("DRUM grid: a hit placed (key, HIT knob) heard stopped, silent while playing", ok);
    ui_power_on();
    return bad;
}
/* (Dah) LIVE's chords */
static int ms_is(uint32_t k, uint32_t a, uint32_t b, uint32_t c)
{
    return dr_age(k, a) && dr_age(k, b) && dr_age(k, c) && trk_gates(k) == 3u;
}
static uint32_t wk(uint32_t p) { uint32_t k; for (k = 0; k < 27u && (key_black(k) || key_place(k) != p); k++) ; return k; }   /* white key p */
static void lk(uint32_t p) { key_down(wk(7u + p)); frame(); key_up(wk(7u + p)); frame(); dr_run(4); }   /* chord key 1 .. 8 */
static void go_live(void) { mx_master = 0; go_home(); live_f = 1; frame(); frame(); dr_run(2); }
static uint32_t pr_sound(uint32_t k) { uint32_t i, m = 0; for (i = 0; i < 128u; i++) if (sus_held(k, i)) m |= 1u << i % 12u; return m; }
static void ml_bars(uint32_t n16) { uint32_t a = mlp.abs; while (mlp.abs < a + n16) { dr_run(1); } dr_run(40); frame(); }
static void lv_pads(const char *c)                      /* these chords on the keys */
{
    prog_t g; uint32_t i;
    pr_parse(c, &g);
    for (i = 0; i < g.n; i++) { memset(&lc.pad[i], 0, sizeof lc.pad[i]); lc.pad[i].sh = (int8_t)(g.off[i] > 6u ? (int32_t)g.off[i] - 12 : g.off[i]); lc.pad[i].q = g.ty[i]; }
}
static void lv_scene(void)                              /* 1 C E G held, 2 a bass C, 3 DRUM, 4 E G held, not following */
{
    static const uint8_t N[4][3] = {{60, 64, 67}, {48, 0, 0}, {0, 0, 0}, {64, 67, 0}};
    uint32_t p, i;
    ui_power_on(); ms_reset();
    song.playing = 0;
    for (p = 0; p < 4u; p++) {
        track_select(p); song.octave = p == 1u ? -1 : 0;
        set_engine(p == 2u ? ENGI_DRUM : 0); dr_run(8);
        trkx[p].rsv &= (uint8_t)~MS_UNLINK;
        if (p == 2u) continue;
        TSEL->p[P_VOICE] = V_POLY; TSEL->p[P_AHOLD] = 1; TSEL->p[P_SUS] = 127;
        go_home(); frame();
        for (i = 0; i < 3u && N[p][i]; i++) ms_hit(N[p][i]);
    }
    trkx[3].rsv |= MS_UNLINK;
    track_select(0); song.octave = 0;
    go_live();
}
static int live_chords(void)
{
    int bad = 0, ok;
    uint32_t i, j, x, p, could = 0, kept = 0;
    lv_scene();
    ok = ms_x.h == 0u && ms_x.key == 1u && pr.s.mood == 3u && pr.s.num == 1u && !lc.cur;
    for (i = 0; i < 8u; i++) {
        ok &= lc.pad[i].q != 0;
        for (j = 0; j < i; j++) ok &= lc.pad[i].q != lc.pad[j].q || lc.pad[i].sh != lc.pad[j].sh;
    }
    ok &= ms_is(0, 60, 64, 67) && dr_age(1, 48) && trk_gates(3) == 2u;
    bad += check("LIVE: eight chords ready, in the key of what is held; nothing moves by itself", ok);
    lv_pads("0M 9m 5M 7M 0m 10M 8M 7d");
    p = dr_age(0, 60);
    lk(2);                                              /* C to Am: C E go on */
    ok = ms_is(0, 60, 64, 69) && dr_age(0, 60) == p && dr_age(1, 45) && trk_gates(1) == 1u && lc.cur == 2u;
    lk(3); ok &= ms_is(0, 60, 65, 69) && dr_age(0, 60) == p && dr_age(1, 53);
    lk(4); ok &= ms_is(0, 59, 62, 67) && dr_age(1, 43);
    lk(5); ok &= pr_sound(0) == 0x89u;
    ok &= dr_age(3, 64) && dr_age(3, 67) && trk_gates(3) == 2u && song.sel == 0u && !trk_gates(2);
    bad += check("LIVE: a chord's key: the pad its nearest notes, the shared ones not struck again; the bass its root", ok);
    lk(5); ok = ms_is(0, 60, 64, 67) && dr_age(1, 48) && !lc.cur;
    lk(3); lk(3); ok &= ms_is(0, 60, 64, 67);
    bad += check("LIVE: the same key again: back as written", ok);
    lk(3);
    btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame();
    ok = lc_view() && !ui.layer && ui.home;
    turn(EN_K1 + 3u, -1); frame(); dr_run(4);            /* FOLLOW OFF: track 1 back, the bass stays on F */
    ok &= ms_is(0, 60, 64, 67) && dr_age(1, 53) && !ms_linked(0);
    turn(EN_K1 + 3u, 1); frame(); dr_run(4);
    ok &= ms_is(0, 60, 65, 69) && ms_linked(0);
    track_select(2); turn(EN_K1 + 3u, 1); frame(); ok &= !ms_linked(2); track_select(0);
    turn(EN_K1 + 2u, 1); frame(); ok &= song.g[G_MKEY] == 1; song.g[G_MKEY] = 0; frame();
    bad += check("LIVE: EDIT the chords' view; FOLLOW a track out and in, KEY", ok);
    /* every set, DICE too */
    lk(3);
    ok = 1; pr.s.mood = 0; pr.s.num = 0;
    for (i = 0; i < PR_NMOOD * PR_NB + 60u; i++) {
        uint32_t cur = lc.cur, was = pr_sound(0);
        fm1_ms += 300;
        if (i < PR_NMOOD * PR_NB) turn(EN_PRESET, 1); else turn(EN_K1 + 1u, 1);
        frame(); dr_run(2);
        ok &= pr_sound(0) == was && (!cur || lc.cur == LC_OFFSET);   /* (nothing sounding moves) */
        for (j = 0; j < 8u; j++) {
            uint32_t r = (uint32_t)(lc.pad[j].sh + 12) % 12u, q = lc.pad[j].q, pc, now, ag[128];
            for (x = 0; x < j; x++) ok &= lc.pad[x].q != q || lc.pad[x].sh != lc.pad[j].sh;
            was = pr_sound(0);
            for (x = 0; x < 128u; x++) ag[x] = sus_held(0, x) ? dr_age(0, x) : 0u;
            lc_key(wk(8u + j)); dr_run(1);
            now = pr_sound(0);
            pc = pr_pcs(r, q);
            if (!q || (now & ~pc) || !(now >> r & 1u) || pr_bits(now) != 3u || pr_sound(1) != 1u << r || lc.cur != j + 1u) {
                printf("  set %u chord %u (%u %u): %03x not in %03x\n", i, j, r, q, now, pc); ok = 0;
            }
            could += pr_bits(was & now);
            for (x = 0; x < 128u; x++) if (ag[x] && sus_held(0, x)) { kept++; ok &= dr_age(0, x) == ag[x]; }
        }
    }
    printf("  %u notes shared, %u went on\n", could, kept);
    ok &= kept * 10u >= could * 8u;
    bad += check("LIVE: PRESETS' 112 sets and 60 of DICE's: eight different chords, the right notes, those shared go on", ok);
    {   static lc_pad_t a[8], b[8];
        memcpy(a, lc.pad, sizeof a); fm1_ms += 300; turn(EN_K1 + 1u, 1); frame(); memcpy(b, lc.pad, sizeof b);
        ok = memcmp(a, b, sizeof a) != 0;
        fm1_ms += 300; turn(EN_K1 + 1u, -1); frame(); ok &= !memcmp(a, lc.pad, sizeof a);
        fm1_ms += 300; turn(EN_K1 + 1u, 1); frame(); ok &= !memcmp(b, lc.pad, sizeof b);
        for (i = 0; i < 12u; i++) { fm1_ms += 300; turn(EN_K1 + 1u, -1); frame(); }
        ok &= !pr.hi;
        turn(EN_K1, pr.s.mood ? -1 : 1); frame(); ok &= pr.s.num == 1u;
    }
    bad += check("LIVE: DICE left the sets before, right again those after; MOOD", ok);
    btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame();
    ok = !lc_view(); i = live_cut[0];
    turn(EN_PRESET, -1); frame(); ok &= live_cut[0] != i; live_cut[0] = 0;
    bad += check("LIVE: EDIT back: PRESETS the volume", ok);
    return bad;
}
static int live_own(void)
{
    int bad = 0, ok;
    uint32_t i;
    static const uint8_t V[4] = {52, 57, 60, 71};        /* Am9 of one's own: E A C B */
    lv_scene();
    lv_pads("0M 9m 5M 7M 0m 10M 8M 7d");
    lk(4);
    /* a chord played on another track, not held there: the last one played */
    trk[4].p[P_AHOLD] = 0; if (song.ntrk < 5u) song.ntrk = 5;
    track_select(4); set_engine(0); dr_run(8); TSEL->p[P_VOICE] = V_POLY; TSEL->p[P_AHOLD] = 0; TSEL->p[P_AMODE] = 0;
    go_home(); frame(); song.octave = 0;
    key_down(ms_down(55)); key_up(ms_down(55)); dr_run(4);
    for (i = 0; i < 4u; i++) { song.octave = V[i] < 53u ? -1 : 0; dr_run(1); key_down(ms_down(V[i])); }
    song.octave = 0;
    for (i = 0; i < 27u; i++) key_up(i);
    dr_run(4); go_live();
    btn_down(B_REC); frame(); lk(2); btn_up(B_REC); frame();
    ok = lc.pad[1].n == 4u && lc.pad[1].sh == -3 && lc.cur == 4u && mlp.st == MLP_OFF && !song.rec && ui.layer != LAYER_REC;
    lk(2);
    ok &= dr_age(0, 52) && dr_age(0, 71) && trk_gates(0) == 3u && dr_age(1, 45);   /* (three notes: the lowest, the highest) */
    if (!ok) { printf("  n %u sh %d q %u:", lc.pad[1].n, lc.pad[1].sh, lc.pad[1].q); for (i = 0; i < 128u; i++) if (sus_held(0, i)) printf(" %u", i); printf(" bass"); for (i = 0; i < 128u; i++) if (sus_held(1, i)) printf(" %u", i); printf("\n"); }
    bad += check("LIVE: REC + a key keeps the last chord played, as voiced; the others follow its root", ok);
    lk(2); track_select(0); go_live();                  /* the one held: C E G, an octave apart */
    ok = ms_is(0, 60, 64, 67);
    mx_master = 0; go_home(); frame(); song.octave = 0; dr_run(2);
    ms_hit(64); song.octave = 1; dr_run(1); ms_hit(76); song.octave = 0;   /* C G E' */
    ok &= ms_is(0, 60, 67, 76);
    go_live(); btn_down(B_REC); frame(); lk(1); btn_up(B_REC); frame();
    lk(3); ok &= !ms_is(0, 60, 67, 76); lk(1); ok &= ms_is(0, 60, 67, 76);
    btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame();
    turn(EN_PRESET, 1); frame(); turn(EN_PRESET, 1); frame();
    ok &= lc.pad[0].n == 3u && lc.pad[1].n == 4u && !lc.pad[2].n;
    lk(3); lk(1); ok &= ms_is(0, 60, 67, 76);
    btn_down(B_REC); frame(); lk(1); btn_up(B_REC); frame();   /* the same again: the set's */
    ok &= !lc.pad[0].n && lc.pad[0].q && lc.pad[1].n == 4u;
    bad += check("LIVE: the chord held kept too, exactly; it stays through the sets; the same again frees the key", ok);
    ms_reset(); ui_power_on();
    return bad;
}
/* the sounds at one loudness (snd_level.c), DICE's sounds all heard, its kits each lane of its own kind */
static int even_sounds(void)
{
    int bad = 0, ok = 1, und = 1;
    uint32_t e, k, i, n = 0, weak = 0, p;
    int32_t pk, u, lo = 999, hi = 0;
    int16_t was[P_COUNT];
    static uint8_t pat[FP_SIZE + 1u], old[FP_SIZE + 1u];
    ui_power_on(); song.playing = 0; track_select(0);
    apply_preset(3);
    bad += check("SOUND: no trim of its own before (as every project stored)", !TSEL->p[P_TRIM] && trk_lvl(TSEL) == LEVEL_Q12[TSEL->p[P_LEVEL] & 127]);
    snd_norm = 1;
    for (p = 0; p < NENG_SHOWN; p++) {
        e = eng_vis(p);
        if (e == ENGI_DRUM)
            continue;
        set_engine(e); dr_run(8);
        for (k = 0; k < ENGINES[e]->npresets; k++) {
            int16_t lv = TSEL->p[P_LEVEL], atk;
            if (preset_orig(ENGINES[e], k) != k)
                continue;
            apply_preset(k); dr_run(8);
            atk = TSEL->p[P_ATK];
            ok &= TSEL->p[P_LEVEL] == lv && atk == ENGINES[e]->presets[k].env[0] && !lvl_own && !snd_trk && !TSEL->xf_on;
            if (lv_open(TSEL)) {
                pk = 0; u = lv_note(TSEL, trk_vmode(TSEL) == V_POLY ? 48u : 43u, &pk);
                ins_rest(TSEL); u += lv_note(TSEL, trk_vmode(TSEL) == V_POLY ? 64u : 60u, &pk);
                lv_close(TSEL);
                u = u / 2 + TSEL->p[P_TRIM]; n++;
                if (TSEL->p[P_TRIM] < 63 && !TSEL->p[P_CHOR]) { lo = u < lo ? u : lo; hi = u > hi ? u : hi; }
            } else ok = 0;
            dr_run(4);
        }
    }
    printf("  %u presets, dry ones %.1f dB apart\n", n, (double)(hi - lo) * 15 / 64);
    bad += check("SOUND: every preset's loudness evened, LEVEL ATK and the rest as they were", ok && n > 60 && hi - lo <= 30);
    /* held under a load: plays on; another track untouched */
    ok = 1;
    set_engine(0); go_home(); frame(); dr_run(20);
    trk[1].p[P_LEVEL] = 100; trk_note_on(&trk[1], 60, 100);
    key_down(ms_down(60)); dr_run(20);
    for (k = 0; k < 6u; k++) { apply_preset(k); ok &= trk_gates(1) == 1u; dr_run(12); ok &= trk_gates(0) == 1u; }
    key_up(ms_down(60)); dr_run(4); ok &= !trk_gates(0); trk_note_off(&trk[1], 60); dr_run(400);
    bad += check("SOUND: measured under a held note: it plays on after, the other tracks as they are", ok);
    ok = 1;
    for (k = 0; k < 13u * 14u; k++) {                   /* DICE: heard, undone to the bit */
        e = eng_vis(k % 13u);
        if (e == ENGI_DRUM) continue;
        if (TSEL->eng_req != e) { set_engine(e); dr_run(8); }
        memcpy(was, TSEL->p, sizeof was);
        dc.dose = 2; dc.style = (uint8_t)(k / 13u % DC_NSTYLE); dc.ok = 0; fm1_ms += 1000;
        dc_knob(1); pv_req = 0; dr_run(8);
        if (lv_open(TSEL)) {
            pk = 0; u = lv_note(TSEL, trk_vmode(TSEL) == V_POLY ? 48u : 43u, &pk);
            ins_rest(TSEL); u += lv_note(TSEL, trk_vmode(TSEL) == V_POLY ? 64u : 60u, &pk);
            lv_close(TSEL);
            weak += u / 2 + TSEL->p[P_TRIM] < LV_TARGET - 50;
        }
        fm1_ms += 1000; dc_knob(-1); pv_req = 0;
        und &= !memcmp(was, TSEL->p, sizeof was);
        dr_run(4);
    }
    printf("  weak: %u\n", weak);
    bad += check("DICE: none silent, its undo exact, the trim too", und && weak <= 3u);
    set_engine(ENGI_DRUM); dr_run(8);
    for (ok = und = 1, n = 0, k = 0; k < 40u * DD_NSTYLE; k++) {
        uint32_t c0 = dd_char, l, same = 0;
        uint8_t v0[8];
        memcpy(was, TSEL->p, sizeof was);
        memcpy(old, fm6_patch[0], sizeof old);
        for (l = 0; l < 8u; l++) v0[l] = (uint8_t)dl_get(0, l, DL_VOICE);
        dc.style = (uint8_t)(k % DD_NSTYLE); dc.ok = 0; fm1_ms += 1000;
        dc_knob(1); pv_req = 0; dr_run(4);
        memcpy(pat, fm6_patch[0], sizeof pat);
        for (l = 0; l < 8u; l++) {
            uint32_t v = dl_get(0, l, DL_VOICE), r = dl_role(v), st = dl_get(0, l, DL_STACK);
            int32_t sy = dl_syn(v);
            static const uint8_t SET[8] = {0, 1, 2, 3, 3, 4, 4, 4};
            ok &= v && (sy >= 0 ? sy == SET[l] : r < DVT_COUNT ? DV_TYPE_LANE[r] == l : (r & 7u) == l);
            ok &= !st || (l == DV_SNARE && st == DV_CLAP + 1u);
            same += v == v0[l];
        }
        ok &= dd_char && ((DD_SC[dc.style] >> (dd_char - 1u)) & 1u) && (dd_char != c0 || !(DD_SC[dc.style] & (DD_SC[dc.style] - 1u)));
        n += same;
        if (k % 5u == 0u) {
            fm1_ms += 1000; dc_knob(-1); pv_req = 0;
            if (k > 5u) und &= !memcmp(old, fm6_patch[0], sizeof old);
            for (l = 0; l < 8u; l++) und &= dl_get(0, l, DL_VOICE) == v0[l];
            und &= !memcmp(was, TSEL->p, sizeof was);
            fm1_ms += 1000; dc_knob(1); pv_req = 0;
            und &= !memcmp(pat, fm6_patch[0], sizeof pat);
            dr_run(4);
        }
    }
    printf("  pieces the same as before: %.1f of 8\n", (double)n / (40.0 * DD_NSTYLE));
    bad += check("DICE on DRUM: each lane its own kind, another character each time", ok && n < 40u * DD_NSTYLE * 3u);
    bad += check("DICE on DRUM: left the kit before (lanes, layers, levels), right the roll again", und);
    snd_norm = 0;
    ui_power_on();
    return bad;
}
static int live_midi(void)                              /* a MIDI keyboard plays the lead while the FM-1's keys change the chords */
{
    int bad = 0, ok = 1;
    uint32_t p, h;
    lv_scene();
    lv_pads("0M 9m 5M 7M 0m 10M 8M 7d");
    song.ntrk = 5; track_select(4); set_engine(0); dr_run(8);
    TSEL->p[P_VOICE] = V_POLY; TSEL->p[P_SUS] = 127;
    song.g[G_ROUTE] = ROUTE_SEL;
    for (h = 0; h < 2u; h++) {                          /* its HOLD off, on */
        TSEL->p[P_AHOLD] = (int16_t)h; TSEL->p[P_AMODE] = 0; dr_run(4);
        go_live(); lc_go(0, 0); dr_run(4);
        midi_note_event(0, 76, 100); dr_run(4);
        p = dr_age(4, 76);
        ok &= p && trk_gates(4) == 1u && ms_is(0, 60, 64, 67);
        lk(2);
        ok &= ms_is(0, 60, 64, 69) && dr_age(1, 45) && lc.cur == 2u;
        if (!h) ok &= dr_age(4, 76) == p && trk_gates(4) == 1u;   /* (the note held by hand: as it is) */
        midi_note_event(0, 76, 0); dr_run(4);
        if (!h) ok &= !trk_gates(4);
        midi_note_event(0, 79, 100); dr_run(4);         /* a chord on: the key played is the note heard */
        ok &= dr_age(4, 79) && ms_is(0, 60, 64, 69) && lc.cur == 2u;
        midi_note_event(0, 79, 0); dr_run(4);
        if (h) { midi_note_event(0, 79, 100); midi_note_event(0, 79, 0); dr_run(4); ok &= !dr_age(4, 79); }
    }
    bad += check("LIVE: a MIDI keyboard plays the track picked, as it is, while the FM-1's keys change the chords", ok);
    ms_reset(); ui_power_on();
    return bad;
}
static int live_pats(void)                              /* the white keys: patterns 1 .. 8, OCT+ 9 .. 16 */
{
    int bad = 0, ok;
    uint32_t n;
    uint8_t nums[PS_NUM];
    ui_power_on(); ms_reset(); song.playing = 0;
    track_select(0); set_engine(0); dr_run(8);
    dr_pat(TSEL, 16, 60, 64);
    for (n = 2; n <= 12u; n++) { ok = !pattern_go_all(n); dr_pat(TSEL, 16, 40 + n, 50 + n); frame(); }
    n = ps_list_all(nums);
    go_live();
    ok = n == 12u && !lc.pg;
    key_down(wk(2)); frame(); key_up(wk(2)); frame(); ok &= ps_num(0) == 3u;
    press(B_OCTUP); frame();
    ok &= lc.pg == 1u && song.octave == 0;
    key_down(wk(2)); frame(); key_up(wk(2)); frame(); ok &= ps_num(0) == 11u;
    key_down(wk(6)); frame(); key_up(wk(6)); frame(); ok &= ps_num(0) == 11u;   /* (15: not there) */
    press(B_OCTDN); frame(); ok &= !lc.pg;
    key_down(wk(0)); frame(); key_up(wk(0)); frame(); ok &= ps_num(0) == 1u;
    key_down(wk(9)); frame(); key_up(wk(9)); frame(); ok &= ps_num(0) == 1u && lc.cur == 2u;
    lk(2);
    bad += check("LIVE: the left keys patterns 1 .. 8, OCT+ 9 .. 16, OCT- back; the right ones never a pattern", ok);
    ms_reset(); ui_power_on();
    return bad;
}
static int live_loop(void)
{
    int bad = 0, ok;
    uint32_t p, a, h;
    ui_power_on(); ms_reset();
    song.playing = 0; song.octave = 0;
    track_select(0); set_engine(0); dr_run(8);
    TSEL->p[P_VOICE] = V_POLY; TSEL->p[P_AHOLD] = 1; TSEL->p[P_SUS] = 127;
    dr_pat(TSEL, 16, 60, 64);
    TSEL->step[0].n = 3; TSEL->step[0].note[2] = 67;
    go_live(); lv_pads("0M 9m 5M 7M 0m 10M 8M 7d");
    transport_req = 1; dr_run(700); frame();
    ok = ms_is(0, 60, 64, 67);
    p = dr_age(0, 60);
    dr_run(9000); frame(); ok &= ms_is(0, 60, 64, 67) && dr_age(0, 60) == p && !lc.cur;
    lk(3); ok &= ms_is(0, 60, 65, 69) && dr_age(0, 60) == p;
    a = dr_age(0, 65); dr_run(9000); ok &= ms_is(0, 60, 65, 69) && dr_age(0, 65) == a && TSEL->step[0].note[1] == 64u;
    lk(3); ok &= ms_is(0, 60, 64, 67);
    bad += check("LIVE: a drone pattern: a chord in its middle, on round its loop, back; playing, none comes by itself", ok);
    transport_req = 2; dr_run(8);
    press(B_REC); frame();
    ok = mlp.st == MLP_ARM && !song.rec;
    transport_req = 1; dr_run(700); frame();
    ok &= mlp.st == MLP_REC && ms_is(0, 60, 64, 67);
    ml_bars(15u - mlp.abs); lk(3);                      /* F, a hair early */
    ok &= ms_is(0, 60, 65, 69);
    ml_bars(32u - mlp.abs); lk(4);                      /* G, a hair late */
    ml_bars(47u - mlp.abs);
    press(B_REC); frame();                              /* closed: 3 bars */
    ok &= mlp.st == MLP_OFF && mlp.bars == 3u && mlp.n == 3u && !mlp.ev[0].at && mlp.ev[1].at == 16u && mlp.ev[2].at == 32u && mlp.ev[1].p == 3u && !song.rec;
    bad += check("LIVE: LOOP: REC arms, PLAY starts it, chords on the 1/8 nearest, REC closes it on the bar", ok);
    while ((mlp.abs - mlp.base) % 48u) dr_run(1);
    dr_run(20);
    ok = ms_is(0, 60, 64, 67);
    a = dr_age(0, 60);
    ml_bars(16); ok &= ms_is(0, 60, 65, 69) && dr_age(0, 60) == a && lc.cur == 3u;
    ml_bars(16); ok &= ms_is(0, 59, 62, 67);
    ml_bars(16); ok &= ms_is(0, 60, 64, 67);
    lk(2); ok &= ms_is(0, 60, 64, 69) && !mlp_on();     /* a hand on the keys: the LOOP stops */
    ml_bars(40); ok &= ms_is(0, 60, 64, 69) && lc.cur == 2u;
    press(B_REC); frame(); ok &= mlp_on();              /* on again, from its start at the bar */
    ml_bars(8); ok &= ms_is(0, 60, 64, 67) && !lc.cur;
    ml_bars(16); ok &= ms_is(0, 60, 65, 69);
    press(B_REC); frame(); dr_run(4); ok &= !mlp_on() && ms_is(0, 60, 64, 67);   /* off: as written */
    ml_bars(40); ok &= ms_is(0, 60, 64, 67);
    bad += check("LIVE: LOOP: round it goes; a chord by hand stops it, REC starts it, REC stops it: as written", ok);
    transport_req = 2; dr_run(8); frame();
    ok = ps_find(0, 0) >= 0;
    btn_down(B_REC); frame(); btn_up(B_REC); frame();
    lc.pad[5].n = 3; lc.pad[5].v[0] = -12; lc.pad[5].v[1] = 3; lc.pad[5].v[2] = 7; mlp.dirty = 1; frame();
    {
        static lc_pad_t was[8]; pr_set_id id = pr.s;
        memcpy(was, lc.pad, sizeof was); p = ms_x.key; h = ms_x.h;
        ms_reset(); ok &= !mlp.bars && !lc.pad[0].q; frame();
        ok &= mlp.bars == 3u && mlp.n == 3u && mlp.ev[2].at == 32u && mlp.ev[2].p == 4u && ms_x.key == p && ms_x.h == h && mlp_on() &&
              !memcmp(was, lc.pad, sizeof was) && !memcmp(&id, &pr.s, sizeof id);
        {   uint8_t old[14] = {128, 1, 1, 1};           /* (a MASTER progression of before: left, no harm) */
            old[6] = 0; old[8] = 64; ps_put(0, 0, old, 10); ms_reset(); frame(); frame();
            ok &= !mlp.bars && lc.pad[0].q && !lc.pad[5].n; }
    }
    bad += check("LIVE: the chords and the LOOP kept with the project; an old MASTER progression left out", ok);
    press(B_REC); frame(); transport_req = 1; dr_run(20); lk(3); ml_bars(17); press(B_REC); frame();
    ok = mlp.bars == 1u;
    btn_down(B_REC); frame(); press(B_OCTDN); frame(); btn_up(B_REC); frame();
    ok &= !mlp.bars && mlp.st == MLP_OFF && ui.layer != LAYER_REC && !lc.pg;
    transport_req = 2; dr_run(8);
    go_home(); frame(); press(B_REC); frame(); ok &= song.rec != 0u; song.rec = 0;   /* (elsewhere REC is REC) */
    transport_req = 2; dr_run(8);
    bad += check("LIVE: REC + OCT- clears the LOOP; on HOME REC arms the track as ever", ok);
    /* recorded on a moved track: as played */
    ms_reset(); TSEL->p[P_AHOLD] = 0; dr_run(4);
    memset(TSEL->step, 0, sizeof TSEL->step); TSEL->step[0].note[0] = 60;
    go_live(); lv_pads("0M 9m 5M 7M 0m 10M 8M 7d");
    lk(3); go_home(); frame(); song.octave = 0;
    transport_req = 1; dr_run(900);
    song.rec = 1;
    key_down(ms_down(69)); dr_run(300); key_up(ms_down(69)); dr_run(20);
    song.rec = 0;
    for (p = 0, h = 0; p < 16u; p++)
        if (st_kind(&TSEL->step[p]) == ST_NOTE && TSEL->step[p].n) h = TSEL->step[p].note[0];
    ok = h == 64u;
    for (p = 0, h = 0; p < 2800u; p++) { dr_run(1); h |= dr_age(0, 69) != 0u; }
    ok &= h;
    transport_req = 2; dr_run(8);
    bad += check("LIVE: a note recorded under a chord plays back as it was played", ok);
    {
        uint32_t l[64], c;
        TSEL->p[P_AHOLD] = 1; TSEL->p[P_AMODE] = 1; dr_run(4);
        TSEL->nheld = 3; TSEL->held[0] = 60; TSEL->held[1] = 64; TSEL->held[2] = 67;
        held_key[0][0] = held_key[0][1] = held_key[0][2] = 0;
        TSEL->p[P_AOCT] = 1;
        arp_list(TSEL, l, &c);
        ok = lc.cur == 3u && c == 3u && l[0] == 60u && l[1] == 65u && l[2] == 69u;
        TSEL->nheld = 0;
    }
    bad += check("LIVE: the ARP's held chord as well", ok);
    ms_reset(); ui_power_on();
    return bad;
}

/* (Dah) LIVE, its chords, patterns, the MASTER and transport at random: for the sanitizers (FUZZ=n steps; short in the suite) */
static int live_fuzz(void)
{
    const char *e = getenv("FUZZ"), *sd = getenv("SEED");
    uint32_t i, k, n = e ? (uint32_t)atoi(e) : 1500u, r = sd ? (uint32_t)atoi(sd) * 7919u + 1u : 99u;
    ui_power_on(); ms_reset(); song.playing = 0; song.ntrk = 8; snd_norm = 1;   /* (as the device: sounds measured) */
#define RR(m) ((r = r * 1664525u + 1013904223u) >> 8) % (m)
    for (k = 0; k < 8u; k++) {
        track_select(k); song.octave = 0; set_engine(k == 3u ? ENGI_DRUM : k == 5u ? ENGI_FM6 : 0); dr_run(4);
        if (k != 3u) { TSEL->p[P_VOICE] = V_POLY; TSEL->p[P_AHOLD] = 1; TSEL->p[P_SUS] = 127; if (k & 1u) dr_pat(TSEL, 16, 50 + k, 57 + k); }
    }
    go_home(); frame();
    for (i = 0; i < n; i++) {
        uint32_t op = RR(24);
        if (getenv("FUZZV")) { printf("%u %u\n", i, op); fflush(stdout); }
        fm1_ms += RR(300);
        switch (op) {
        case 0: if (RR(8)) go_live(); else { mx_master = 1; go_home(); } break;
        case 1: if (!(RR(5))) { mx_master = 0; track_select(RR(8)); go_home(); } break;
        case 2: transport_req = 1; break;
        case 3: if (!(RR(4))) transport_req = 2; break;
        case 4: case 5: case 6: k = 48u + RR(27); key_down(ms_down(k)); dr_run(2); key_up(ms_down(k)); break;
        case 7: turn(EN_PRESET, RR(2) ? 1 : -1); break;
        case 8: case 9: case 10: case 11: turn(EN_K1 + RR(4), RR(2) ? 1 : -1); break;
        case 12: press(B_EDIT); break;
        case 13: press(B_REC); break;
        case 14: btn_down(B_REC); frame(); if (RR(4)) lk(1u + RR(8)); else press(B_OCTDN); btn_up(B_REC); break;
        case 15: press(RR(2) ? B_OCTDN : B_OCTUP); break;
        case 16: btn_down(RR(2) ? B_OCTDN : B_OCTUP); frames(600); btn_up(B_OCTDN); btn_up(B_OCTUP); break;
        case 17: TSEL->p[P_AMODE] = (int16_t)(RR(3) ? 0 : 1 + RR(4)); break;
        case 18: song.rec ^= (uint8_t)(1u << RR(8)); break;
        case 19: k = RR(8); trk[k].p[P_AHOLD] ^= 1; break;
        case 20: midi_note_event(RR(8), 30 + RR(60), RR(2) ? 100 : 0); break;
        case 21: k = RR(8); if (k != 3u) dr_pat(&trk[k], 1u + RR(64), 40 + RR(40), 40 + RR(40)); break;
        case 22: if (!mx_master && !song.playing && !(RR(4))) { go_live(); ms_reset(); } break;
        default: dr_run(200u + RR(900)); break;
        }
        frame(); dr_run(1u + RR(30));
        if (mlp.n > MLP_MAX || (mlp.st != MLP_REC && !mlp.n != !mlp.bars) || lc.cur > LC_OFFSET || lc.sh < -12 || lc.sh > 12) {
            printf("  step %u op %u: n %u bars %u cur %u sh %d\n", i, op, mlp.n, mlp.bars, lc.cur, lc.sh); break; }
    }
    k = check("LIVE at random: every screen, key and knob; its LOOP whole", i == n);
    mlp_clear(); ms_reset(); ui_power_on();
    return (int)k;
}

int main(void)
{
    int bad = pan_range() + select_page() + oct_press() + project_erase_ui() + clean_init() + oct_layers() + menus_alike() + rec_keeps() + chord_inside() + file_page() + del_track_hold() + rec_rows() + song_grid() + save_hold() + fine_len() + sustain() + drone() + sound_again() + hold_rec() + big_two() + place_quiet() + live_chords() + live_own() + even_sounds() + live_midi() + live_pats() + live_loop() + live_fuzz();
    printf("%s\n", bad ? "1.5.5 UI TEST FAILED" : "1.5.5 ui tests passed");
    return bad != 0;
}
