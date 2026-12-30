/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) what LIVE's eight chord keys hold: a set, from a bank of progressions by MOOD (PRESETS turns through it) or made up
 * (DICE: each chord after one that follows it somewhere in the mood, the last leading back to the first), its chords first,
 * then others of the mood that go with them. A set is its mood, number and seed: the same again each time. Chords of one's
 * own (REC + a key: the chord held, or the last one played, as it was voiced) stay whatever the set. Included by ui.c.
 *
 * A chord: semitones over the home note (0 .. 11), its type's letter, its length (the bank's rhythm: not used). */
#define PR_MAXC 8u
#define PR_NMOOD 7u
#define PR_NB 16u                                    /* progressions a mood */
/*                              CT_:  MAJ MIN MAJ7 MIN7 DOM7 MAJ9 MIN9 ADD9 SUS4 SUS2 HDIM MADD9 DOM9 SIX */
static const char PR_LET[] = "?" "Mm" "Jnd" "Koasth" "bex";
static const char *const PR_MOOD[PR_NMOOD] = {"DARK", "FLOAT", "SAD", "LIGHT", "TENSE", "SOUL", "FILM"};
static const char *const PR_BANK[PR_NMOOD][PR_NB] = {
    {   /* DARK */
        "0b 8J 1J 7s.7M.", "0m 8M 5m 7M", "0b: 1J:", "0n 5n 8J 7d", "0o: 8K:", "0m 3M 8M 1M", "0m 10M 8M 7M", "0m 5m 1M 7M",
        "0b 1J 0b 10m", "0m: 8m:", "0m 11M 8m 7M", "0o 3K 1J 7d", "0m 2h 5m 8M", "0m: 3M 1M", "0n 8J 1J 5n", "0m 6M 5m 1M"},
    {   /* FLOAT */
        "0K: 5K:", "0K 3K 8K 10a", "0J: 2n:", "0a 4n 5J 5m", "0J: 10J:", "5K 4n 2o 0K", "0t 5a 9n 7t", "0K: 8K:",
        "0o: 5e:", "0a 10a 5a 0a", "5J 7x 4n 9n", "0K 3K 5K 8K", "0J: 4J:", "0J 2M 5J 0J", "0o: 10K:", "5K: 0K 9o"},
    {   /* SAD */
        "0m 8M 3M 10M", "0b 8K 3J 10s", "0M 4m 9m 5M", "0a: 5m:", "0m 5m 10M 3M", "0m 7m 8M 3M", "5J 5m 0J 9n", "0a 7M 9n 5a",
        "0M 4M 5M 5m", "0o 5o 8J 7s.7d.", "9n 5J 0a 7s", "0m 8J 5n 7n", "0m 10M 8M 5m", "0J 4d 9n 5m", "0m 10M 5m 8M", "0b 3J 5o 8K"},
    {   /* LIGHT */
        "0M 7M 9m 5M", "0a: 5a:", "0M 5M 9m 7M", "0a 9n 5a 7s", "5M 7M 0M 9m", "0J 4n 5J 7M", "0M 2m 5M 7M", "0M 10M 5M 0M",
        "0x 9n 2n 7d", "0M 5M 2m 5M", "0M 7M 5M:", "5J 0a 7M 9m", "0t.0M. 5t.5M.", "0M 2M 5M 0M", "9m 5M 0M 7M", "0M 4m 5M 7M"},
    {   /* TENSE */
        "0m: 1M:", "0m: 6m:", "0m 7d 0m 8M", "0m: 4m:", "0h: 1J:", "0m 2h 7d 0m", "0m: 11M:", "0m 5m 6M 7M",
        "0b: 9m:", "0m 2M 1M 0m", "0m 8M 2h 7d", "0s: 1M:", "0m: 1M.11M.0m", "0m 3m 6m 9m", "0m 1J 10m 7d", "0b 4m 8m 0b"},
    {   /* SOUL */
        "2o 7e 0K 9n", "0K 9o 2o 7e", "5J 4d 9n 0d", "0o 5e 0o 8J.7d.", "5K 4n 9o 0e", "0n 5n 10d 3J", "8K 7d 0o 0e", "0J 4d 9n 7n.0d.",
        "2n 4n 5J 7s", "0o 10o 8K 7d", "5K 5o 4n 9o", "0K 3K 8K 1K", "0n 2h 7d 0n", "5J 7d 4n 9n", "0o 3K 8K 7d", "2o 1J 0K:"},
    {   /* FILM */
        "0m: 8M: 3M: 5m:", "0M: 4m: 8M: 3m:", "0M: 8M:", "0m 3M 10M 5M", "0M: 3M:", "8M 10M 0m:", "0a 8a 3a 10a", "0m: 5M:",
        "0M: 6M:", "0m 8M 0m 10M", "0M 4M 8M 4M", "0m 10M 8J 7s.7M.", "0M: 9M:", "0m 2M 10M 0m", "0m 11M 10M 5M", "0M 10M 8M 10M"}};
typedef struct { uint8_t n, off[PR_MAXC], ty[PR_MAXC], len[PR_MAXC]; } prog_t;   /* len: half bars */


#define PR_HIST 8u
typedef struct { uint8_t mood, num; uint32_t seed; } pr_set_id;   /* num: 1.. of the mood; 0: made up, from seed */
static struct {
    pr_set_id s, h[PR_HIST];
    uint8_t hn, hi;                                  /* the sets rolled: how many, which one is there */
    uint32_t rnd, t;
} pr XRAM_BSS;
static uint32_t pr_rand(void)
{
    pr.rnd = pr.rnd ? pr.rnd : 1u;
    pr.rnd ^= pr.rnd << 13;
    pr.rnd ^= pr.rnd >> 17;
    pr.rnd ^= pr.rnd << 5;
    return pr.rnd >> 3;
}
static void pr_parse(const char *c, prog_t *g)
{
    uint32_t v, i;
    memset(g, 0, sizeof *g);
    while (*c && g->n < PR_MAXC) {
        if (*c == ' ') {
            c++;
            continue;
        }
        for (v = 0; *c >= '0' && *c <= '9'; c++)
            v = v * 10u + (uint32_t)(*c - '0');
        for (i = 1; i < CT_N - 1u && PR_LET[i] != *c; i++)
            ;
        c += *c != 0;
        g->off[g->n] = (uint8_t)(v % 12u);
        g->ty[g->n] = (uint8_t)i;
        g->len[g->n] = *c == ':' ? 4u : *c == '.' ? 1u : 2u;
        c += *c == ':' || *c == '.';
        g->n++;
    }
}
static uint32_t pr_pcs(uint32_t off, uint32_t ty)    /* a chord's notes over the home note, a bit each */
{
    const uint8_t *s = CT_SC[ty < CT_N ? ty : CT_MAJ];
    uint32_t m = 1u | 1u << s[2] | 1u << s[4] | (s[7] & 1u) << s[6] | (s[7] >> 1 & 1u) << s[1] | (s[7] >> 2 & 1u) << s[5];
    return (m << off | m >> (12u - off)) & 0xFFFu;
}
static uint32_t pr_bits(uint32_t v) { uint32_t n = 0; for (; v; v &= v - 1u) n++; return n; }
/* does chord b follow a somewhere in the mood (their roots)? */
static int pr_follows(uint32_t mood, uint32_t a, uint32_t b)
{
    prog_t g;
    uint32_t i, j;
    for (i = 0; i < PR_NB; i++) {
        pr_parse(PR_BANK[mood][i], &g);
        for (j = 0; j < g.n; j++)
            if (g.off[j] == a && g.off[(j + 1u) % g.n] == b)
                return 1;
    }
    return 0;
}
/* how well chord off/ty leads into off2/ty2 */
static int32_t pr_lead(uint32_t mood, uint32_t off, uint32_t ty, uint32_t off2, uint32_t ty2)
{
    uint32_t d = (off2 + 12u - off) % 12u, c = pr_bits(pr_pcs(off, ty) & pr_pcs(off2, ty2));
    int32_t v = d == 0u ? -4 : d == 5u ? 4 : d == 7u || d == 1u || d == 11u || d == 2u || d == 10u ? 2 : d == 6u ? 0 : 1;
    return v + (c == 1u || c == 2u ? 2 : c > 2u ? 1 : 0) + 3 * pr_follows(mood, off, off2);
}
static void pr_wild(uint32_t mood, prog_t *g)
{
    prog_t b;
    uint32_t i, j, k, seen;
    pr_parse(PR_BANK[mood][pr_rand() % PR_NB], &b);   /* its rhythm */
    memcpy(g, &b, sizeof b);
    if (g->n == 2u && (pr_rand() & 1u))              /* (two long ones: four) */
        for (g->n = 4u, i = 0; i < 4u; i++)
            g->len[i] = 2u;
    pr_parse(PR_BANK[mood][pr_rand() % PR_NB], &b);
    g->off[0] = b.off[0];
    g->ty[0] = b.ty[0];
    for (k = 1; k < g->n; k++) {                     /* the next: one of those that follow this one, all as likely */
        uint32_t no = g->off[0], nt = g->ty[0];
        for (seen = i = 0; i < PR_NB; i++) {
            pr_parse(PR_BANK[mood][i], &b);
            for (j = 0; j < b.n; j++) {
                uint32_t x = (j + 1u) % b.n;
                if (b.off[j] == g->off[k - 1u] && b.off[x] != g->off[k - 1u] && !(pr_rand() % ++seen)) {
                    no = b.off[x];
                    nt = b.ty[x];
                }
            }
        }
        g->off[k] = (uint8_t)no;
        g->ty[k] = (uint8_t)nt;
    }
}
static int32_t pr_worth(uint32_t mood, const prog_t *g)   /* a made up one: its turns, its variety, its way back */
{
    uint32_t i, m = 0;
    int32_t v = 0;
    for (i = 0; i < g->n; i++) {
        v += pr_lead(mood, g->off[i], g->ty[i], g->off[(i + 1u) % g->n], g->ty[(i + 1u) % g->n]);
        m |= 1u << g->off[i];
    }
    return v * 4 / (int32_t)(g->n ? g->n : 1u) + 5 * (int32_t)pr_bits(m) * 4 / (int32_t)(g->n ? g->n : 1u);
}
static void pr_chords(const pr_set_id *id, lc_pad_t *out)   /* the set's eight */
{
    prog_t g, b, w;
    uint32_t n = 0, i, j, k, m, seen = 0;
    int32_t best = -999, v;
    pr.rnd = id->seed * 2654435761u + 1u;
    if (id->num)
        pr_parse(PR_BANK[id->mood][id->num - 1u], &g);
    else
        for (g.n = 0, i = 0; i < 12u; i++) {
            pr_wild(id->mood, &w);
            v = pr_worth(id->mood, &w) + (int32_t)(pr_rand() % 12u);
            if (v > best) {
                best = v;
                g = w;
            }
        }
    memset(out, 0, LC_N * sizeof *out);
    for (i = 0; n < LC_N; i++) {
        uint32_t o = 0, t = 0;
        if (i < g.n) {
            o = g.off[i];
            t = g.ty[i];
        } else                                       /* then the mood's (the next ones', if it has no more): one that
                                                      * follows the last, a root not there yet first */
            for (best = -999, m = 0; m < PR_NMOOD && best == -999; m++)
                for (k = 0; k < PR_NB; k++) {
                    pr_parse(PR_BANK[(id->mood + m) % PR_NMOOD][k], &b);
                    for (j = 0; j < b.n; j++) {
                        uint32_t x, dup = 0, p = (uint32_t)(out[n - 1u].sh + 12) % 12u;
                        for (x = 0; x < n; x++)
                            dup |= (uint32_t)((out[x].sh + 12) % 12) == b.off[j] && out[x].q == b.ty[j];
                        if (dup)
                            continue;
                        v = pr_lead(id->mood, p, out[n - 1u].q, b.off[j], b.ty[j]) + (seen >> b.off[j] & 1u ? 0 : 7) +
                            (id->num ? 0 : (int32_t)(pr_rand() % 5u));
                        if (v > best) {
                            best = v;
                            o = b.off[j];
                            t = b.ty[j];
                        }
                    }
                }
        for (j = 0; j < n && !(out[j].q == t && (uint32_t)((out[j].sh + 12) % 12) == o); j++)
            ;
        if (j < n)
            continue;                                /* (twice in the progression) */
        out[n].sh = (int8_t)(o > 6u ? (int32_t)o - 12 : (int32_t)o);
        out[n++].q = (uint8_t)t;
        seen |= 1u << o;
    }
}
static void pr_use(uint32_t dirty)                   /* pr.s onto the keys; nothing sounding moves */
{
    static lc_pad_t p[LC_N] XRAM_BSS;
    uint32_t i;
    pr_chords(&pr.s, p);
    fm1_irq_off();
    for (i = 0; i < LC_N; i++)
        if (!lc.pad[i].n) {
            lc.pad[i] = p[i];
            if (lc.cur == i + 1u)
                lc.cur = LC_OFFSET;
        }
    if (dirty)
        mlp.dirty = 1;
    fm1_irq_on();
    ui.force = 1;
}
static void pr_pick(int32_t s)                       /* PRESETS: the next set, over the moods */
{
    int32_t i = (int32_t)(pr.s.mood * PR_NB) + (pr.s.num ? (int32_t)pr.s.num - 1 + (s > 0 ? 1 : -1) : s > 0 ? 0 : -1);
    i = (i + (int32_t)(PR_NMOOD * PR_NB)) % (int32_t)(PR_NMOOD * PR_NB);
    pr.s.mood = (uint8_t)((uint32_t)i / PR_NB);
    pr.s.num = (uint8_t)((uint32_t)i % PR_NB + 1u);
    pr_use(1);
}
static void pr_dice(int32_t s)                       /* right: a new set (or the one after); left: the one before */
{
    uint32_t i;
    if (fm1_ms - pr.t < 250u)
        return;
    pr.t = fm1_ms;
    pr.h[pr.hi] = pr.s;
    if (s < 0 ? !pr.hi : 0) {
        ui_message("NONE BEFORE");
        return;
    }
    if (s < 0 || pr.hi + 1u < pr.hn) {
        pr.hi = (uint8_t)(pr.hi + (s < 0 ? -1 : 1));
        pr.s = pr.h[pr.hi];
    } else {
        if (pr.hi + 1u < PR_HIST)
            pr.hi++;
        else
            for (i = 0; i + 1u < PR_HIST; i++)
                pr.h[i] = pr.h[i + 1u];
        pr.hn = (uint8_t)(pr.hi + 1u);
        pr.s.num = 0;
        pr.s.seed = (pr.s.seed ^ fm1_ms) * 1664525u + 1013904223u;
        pr.h[pr.hi] = pr.s;
    }
    pr_use(1);
}
static const char *pr_name(char *b, const lc_pad_t *c)   /* a chord by name (b: 8) */
{
    static const char *const SF[CT_N] = {"", "", "m", "M7", "m7", "7", "M9", "m9", "+9", "s4", "s2", "dim", "m+9", "9", "6"};
    str_cpy(b, N_NOTE[(uint32_t)((int32_t)ms_x.h + c->sh + 48) % 12u], 8);
    str_cpy(b + str_len(b), SF[c->q < CT_N ? c->q : 0u], 5);
    return b;
}
/* the root and type (*q) that explain these notes best (a bit a class), bass the lowest's class */
static uint32_t pr_what(uint32_t pcs, uint32_t bass, uint32_t *q)
{
    uint32_t r, t, best = 0;
    int32_t v, top = -999;
    *q = CT_MAJ;
    for (r = 0; r < 12u; r++)
        for (t = CT_MAJ; (pcs >> r & 1u) && t < CT_N; t++) {
            uint32_t c = pr_pcs(r, t);
            v = 6 * (int32_t)pr_bits(c & pcs) - 5 * (int32_t)pr_bits(pcs & ~c) - 3 * (int32_t)pr_bits(c & ~pcs) +
                (r == bass ? 7 : 0) + (ms_x.mask && !(c & ~ms_x.mask));
            if (v > top) {
                top = v;
                best = r;
                *q = t;
            }
        }
    return best;
}
/* each pass while LIVE has the keys and nothing is moved: the home note (the root of what the tracks that follow hold, or
 * play first), the key; the first set, minor or major as they are */
static __attribute__((noinline)) void lc_poll(void)
{
    uint32_t k, i, x, low = 128u, pcs = 0, q = CT_MIN, h;
    if (lc.cur || mlp_on() || mlp.st == MLP_REC || mlp.load)
        return;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        const step_t *s = 0;
        if (!ms_linked(k))
            continue;
#define LC_ADD(note) do { x = (note) & 127u; pcs |= 1u << x % 12u; low = x < low ? x : low; } while (0)
        if (t->p[P_AMODE] && t->nheld)
            for (i = 0; i < t->nheld && i < 16u; i++)
                LC_ADD(t->held[i]);
        else if (sus_any(k)) {
            for (i = 0; i < 128u; i++)
                if (sus_bit(SUS_BITS(k), i))
                    LC_ADD(i);
        } else {
            for (i = 0; !s && i < (uint32_t)t->p[P_SLEN] && i < NSTEP; i++)
                if (st_kind(seq_at(t, i)) == ST_NOTE && seq_at(t, i)->n)
                    s = seq_at(t, i);
            for (i = 0; s && i < s->n && i < 4u; i++)
                LC_ADD(s->note[i]);
        }
#undef LC_ADD
    }
    if (pcs)
        h = pr_what(pcs, low % 12u, &q);
    else {
        for (k = 0; k + 1u < NTRK && !ms_linked(k); k++)
            ;
        h = (uint32_t)trk[k].p[P_ROOT] % 12u;
    }
    if (h != ms_x.h) {
        ms_x.h = (uint8_t)h;
        ui.force |= lc.view;
    }
    ms_guess();
    for (i = 0; i < LC_N; i++)
        if (!lc.pad[i].q) {
            if (!pr.s.num && !pr.s.seed) {
                pr.s.mood = CT_SC[q][2] == 3u ? 2u : 3u;   /* (SAD, LIGHT) */
                pr.s.num = 1;
            }
            pr_use(0);
            break;
        }
}
/* REC + a chord's key: the chord held on the track (its HOLD, its ARP's), else the last one played by hand, kept there as it
 * was voiced; the same again: the set's chord back */
static __attribute__((noinline)) void lc_capture(uint32_t p)
{
    const track_t *t = TSEL;
    lc_pad_t c;
    uint8_t x[16];
    uint32_t i, j, n = 0, k = song.sel % NTRK, pcs = 0, q, r;
    char b[8];
    if (sus_any(k))
        n = ms_list(SUS_BITS(k), x);
    else if (t->p[P_AMODE] && t->nheld)
        for (; n < t->nheld && n < 16u; n++)
            x[n] = t->held[n];
    else
        for (; n < lc.hn; n++)
            x[n] = lc.h[n];
    for (i = 0; i < n; i++) {
        pcs |= 1u << x[i] % 12u;
        for (j = i; j && x[j - 1u] > x[j]; j--) {
            uint8_t y = x[j];
            x[j] = x[j - 1u];
            x[j - 1u] = y;
        }
    }
    if (pr_bits(pcs) < 2u) {
        ui_message("PLAY A CHORD FIRST");
        return;
    }
    memset(&c, 0, sizeof c);
    r = (pr_what(pcs, x[0] % 12u, &q) + 12u - ms_x.h) % 12u;
    c.sh = (int8_t)(r > 6u ? (int32_t)r - 12 : (int32_t)r);
    c.q = (uint8_t)q;
    for (i = 0; i < n && c.n < MS_VN; i++)
        c.v[c.n++] = (int8_t)((int32_t)x[i] - 60 - ms_x.h);
    if (!memcmp(&c, &lc.pad[p], sizeof c)) {
        lc.pad[p].n = 0;
        pr_use(1);
        ui_message("THE SET'S CHORD BACK");
        return;
    }
    fm1_irq_off();
    lc.pad[p] = c;
    if (lc.cur == p + 1u)
        lc.cur = LC_OFFSET;
    mlp.dirty = 1;
    fm1_irq_on();
    ui.force = 1;
    ui_say("KEPT: ", pr_name(b, &c));
}
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static void lc_knob(uint32_t k, int32_t s)           /* EDIT's view: MOOD DICE KEY FOLLOW */
{
    uint32_t i = song.sel % NTRK;
    if (k == 0u) {
        uint32_t m = (uint32_t)clamp((int32_t)pr.s.mood + (s > 0 ? 1 : -1), 0, (int32_t)PR_NMOOD - 1);
        if (m == pr.s.mood)
            return;
        pr.s.mood = (uint8_t)m;
        pr.s.num = 1;
        pr_use(1);
    } else if (k == 1u)
        pr_dice(s);
    else if (k == 2u) {
        song.g[G_MKEY] = (int16_t)clamp(song.g[G_MKEY] + accel(EN_K1 + 2u, s, 36), 0, 36);
        ms_guess();
    } else if (ms_fixed(&trk[i]))
        ui_message("NO PITCH THERE");
    else {
        fm1_irq_off();
        trkx[i].rsv = (uint8_t)((trkx[i].rsv & ~MS_UNLINK) | (s > 0 ? 0u : MS_UNLINK));
        ms_req |= MSR_REDO;
        fm1_irq_on();
    }
}
