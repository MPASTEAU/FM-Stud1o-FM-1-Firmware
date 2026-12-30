/* SPDX-License-Identifier: GPL-3.0-only */
/* (Dah) PROGRESSIONS for the MASTER's LOOP: a bank by MOOD (PRESETS turns through it) and DICE, which changes one chord
 * (SMALL), takes another of the mood (MID), makes one up (WILD: each chord after one that follows it somewhere in the mood,
 * the last leading back to the first), or writes a PART B that A's end leads into and that leads back to A. The parts
 * before are kept (DICE left). EDIT on the MASTER's page: its knobs. Included by ui.c.
 *
 * A chord: semitones over the home note (0 .. 11), its type's letter, its length: 1 bar, ':' 2, '.' half. */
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
static struct {
    uint8_t on, mood, num, dose, spd;                /* on: its knobs shown; num: 1.. of the mood (0: none, or changed);
                                                      * spd: lengths x 1 2 4 */
    uint8_t hn, hi;                                  /* the parts rolled: how many, which one plays */
    uint32_t rnd, t;
    struct { mlp_part_t p[2]; uint8_t form, mood, num; } h[PR_HIST];
} pr XRAM_BSS;
static uint32_t pr_rand(void)
{
    pr.rnd = pr.rnd ? pr.rnd : fm1_ms | 1u;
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
static void pr_from(const mlp_part_t *p, prog_t *g)   /* a part as chords (a recorded one: its first ones) */
{
    uint32_t i;
    memset(g, 0, sizeof *g);
    for (i = 0; i < p->n && i < PR_MAXC; i++) {
        uint32_t e = i + 1u < p->n ? mlp_pos(&p->ev[i + 1u]) : p->bars * 16u, l = (e - mlp_pos(&p->ev[i])) / 8u >> pr.spd;
        g->off[i] = (uint8_t)((p->ev[i].sh + 48) % 12);
        g->ty[i] = (uint8_t)(p->ev[i].at >> 12);
        g->len[i] = (uint8_t)(l < 1u ? 1u : l > 128u ? 128u : l);
        g->n++;
    }
}
/* no linked track in CHORD yet: those that hold or play chords (three notes) are, else a progression would only slide them */
static void pr_link(void)
{
    uint32_t k, i, m, any = 0, to = 0;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        if (!ms_linked(k))
            continue;
        any |= ms_mode(k) == MSM_CHORD;
        for (m = i = 0; sus_any(k) && i < 128u; i++)
            m += (uint32_t)sus_bit(SUS_BITS(k), i);
        m = t->p[P_AMODE] && t->nheld > m ? t->nheld : m;
        for (i = 0; i < (uint32_t)t->p[P_SLEN] && i < NSTEP; i++)
            m = st_kind(seq_at(t, i)) == ST_NOTE && seq_at(t, i)->n > m ? seq_at(t, i)->n : m;
        to |= (m > 2u) << k;
    }
    if (any || !to)
        return;
    fm1_irq_off();
    for (k = 0; k < NTRK; k++)
        if (to >> k & 1u)
            trkx[k].rsv = (uint8_t)((trkx[k].rsv & (MS_UNLINK - 1u)) | MSM_CHORD << MS_MODE_S);
    ms_req |= MSR_REDO;
    fm1_irq_on();
}
static void pr_put(const prog_t *g, uint32_t k)      /* onto part k: from the next bar */
{
    static mlp_part_t q XRAM_BSS;
    uint32_t i, at = 0;
    pr_link();
    for (i = 0; i < g->n; i++) {
        q.ev[i].at = (uint16_t)(at | (uint32_t)g->ty[i] << 12);
        q.ev[i].sh = (int8_t)(g->off[i] > 6u ? (int32_t)g->off[i] - 12 : g->off[i]);
        q.ev[i].h = MLP_HOME;
        at += (uint32_t)g->len[i] * 8u << pr.spd;
    }
    q.n = g->n;
    at = (at + 15u) / 16u;
    q.bars = (uint8_t)(at < 1u ? 1u : at > MLP_BARS ? MLP_BARS : at);
    fm1_irq_off();
    mlp.st = MLP_OFF;
    mlp.p[k & 1u] = q;
    mlp.off = 0;
    mlp.re = 1;
    mlp.dirty = 1;
    fm1_irq_on();
    ui.force = 1;
}
static void pr_drop(void)                            /* a recording under way: given up, its part empty */
{
    fm1_irq_off();
    if (mlp.st == MLP_REC)
        mlp.p[mlp.rp].n = mlp.p[mlp.rp].bars = 0;
    mlp.st = MLP_OFF;
    fm1_irq_on();
}
static uint32_t pr_slot(void) { return mlp.p[0].bars | mlp.p[1].bars ? mlp_cur() : MLP_FORM[mlp.form % MLP_NFORM][0] == 'B'; }

/* the history: what is there now goes in before a roll */
static void pr_hset(uint32_t i)
{
    pr.h[i].p[0] = mlp.p[0];
    pr.h[i].p[1] = mlp.p[1];
    pr.h[i].form = mlp.form;
    pr.h[i].mood = pr.mood;
    pr.h[i].num = pr.num;
}
static void pr_keep(void)                            /* what plays kept, a place after it for the new one */
{
    uint32_t i;
    pr_hset(pr.hi);
    if (pr.hi + 1u < PR_HIST)
        pr.hi++;
    else
        for (i = 0; i + 1u < PR_HIST; i++)
            pr.h[i] = pr.h[i + 1u];
    pr.hn = (uint8_t)(pr.hi + 1u);
}
static void pr_back(int32_t s)                       /* -1 the one before, 1 the one after */
{
    uint32_t i;
    if (s < 0 ? !pr.hi : pr.hi + 1u >= pr.hn) {
        ui_message("NONE BEFORE");
        return;
    }
    pr_hset(pr.hi);
    i = pr.hi = (uint8_t)(pr.hi + s);
    fm1_irq_off();
    mlp.st = MLP_OFF;
    mlp.p[0] = pr.h[i].p[0];
    mlp.p[1] = pr.h[i].p[1];
    mlp.form = pr.h[i].form;
    mlp.fi = 0;
    mlp.re = 1;
    mlp.dirty = 1;
    fm1_irq_on();
    pr.mood = pr.h[i].mood;
    pr.num = pr.h[i].num;
    ui.force = 1;
}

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
static int pr_same(const prog_t *a, const prog_t *b)
{
    uint32_t i;
    for (i = 0; a->n == b->n && i < a->n && a->off[i] == b->off[i] && a->ty[i] == b->ty[i]; i++)
        ;
    return a->n == b->n && i == a->n;
}
static uint32_t pr_small(uint32_t mood, prog_t *g)   /* one chord (not the first; returned) another of the mood, two notes in
                                                      * common; 0: none */
{
    prog_t b;
    uint32_t k, i, j, pass, seen = 0, no = 0, nt = 0;
    if (g->n < 2u)
        return 0;
    k = 1u + pr_rand() % (g->n - 1u);
    for (pass = 2; pass && !seen; pass--)
        for (i = 0; i < PR_NB * 2u; i++) {           /* (the mood's, and the next one's: borrowed) */
            pr_parse(PR_BANK[(mood + i / PR_NB) % PR_NMOOD][i % PR_NB], &b);
            for (j = 0; j < b.n; j++)
                if (b.off[j] != g->off[k] && b.off[j] != g->off[k - 1u] && b.off[j] != g->off[(k + 1u) % g->n] &&
                    pr_bits(pr_pcs(b.off[j], b.ty[j]) & pr_pcs(g->off[k], g->ty[k])) >= pass && !(pr_rand() % ++seen)) {
                    no = b.off[j];
                    nt = b.ty[j];
                }
        }
    if (!seen)
        return 0;
    g->off[k] = (uint8_t)no;
    g->ty[k] = (uint8_t)nt;
    return k;
}
static void pr_partb(uint32_t mood, const prog_t *a, prog_t *out)
{
    uint32_t i, k, la = 0, lb;
    int32_t best = -999;
    prog_t g;
    for (i = 0; i < a->n; i++)
        la += a->len[i];
    for (k = 0; k < 24u; k++) {
        int32_t v;
        if (k & 1u)
            pr_wild(mood, &g);
        else
            pr_parse(PR_BANK[mood][pr_rand() % PR_NB], &g);
        if (pr_same(a, &g) || !g.n)
            continue;
        for (lb = i = 0; i < g.n; i++)
            lb += g.len[i];
        v = 3 * pr_lead(mood, a->off[a->n - 1u], a->ty[a->n - 1u], g.off[0], g.ty[0]) +
            3 * pr_lead(mood, g.off[g.n - 1u], g.ty[g.n - 1u], a->off[0], a->ty[0]) + (g.off[0] != a->off[0] ? 8 : 0) +
            (lb == la ? 4 : 0) + pr_worth(mood, &g) / 2 + (int32_t)(pr_rand() % 6u);
        if (v > best) {
            best = v;
            *out = g;
        }
    }
}
/* the screens' work: PRESETS, and the knobs of EDIT's view */
static void pr_load(uint32_t mood, uint32_t num)
{
    prog_t g;
    pr_drop();
    pr.mood = (uint8_t)mood;
    pr.num = (uint8_t)num;
    pr_parse(PR_BANK[mood][num - 1u], &g);
    pr_put(&g, pr_slot());
}
static void pr_pick(int32_t s)                       /* PRESETS: the next one, over the moods */
{
    int32_t i = (int32_t)(pr.mood * PR_NB) + (pr.num ? (int32_t)pr.num - 1 + (s > 0 ? 1 : -1) : s > 0 ? 0 : -1);
    i = (i + (int32_t)(PR_NMOOD * PR_NB)) % (int32_t)(PR_NMOOD * PR_NB);
    pr.on = 1;
    pr_load((uint32_t)i / PR_NB, (uint32_t)i % PR_NB + 1u);
}
static void pr_dice(int32_t s)
{
    prog_t g, a, w;
    uint32_t k = pr_slot(), i;
    int32_t best = -999;
    if (fm1_ms - pr.t < 250u)
        return;
    pr.t = fm1_ms;
    if (s < 0 || pr.hi + 1u < pr.hn) {
        pr_drop();                    /* (back; right again: forward, then new ones) */
        pr_back(s < 0 ? -1 : 1);
        return;
    }
    pr.rnd ^= fm1_ms;
    pr_drop();
    k = pr_slot();
    pr_from(&mlp.p[k], &g);
    pr_keep();
    if (pr.dose == 3u) {                             /* PART B */
        pr_from(&mlp.p[0], &a);
        if (!a.n) {
            pr_wild(pr.mood, &a);
            pr_put(&a, 0);
        }
        pr_partb(pr.mood, &a, &g);
        pr_put(&g, 1);
        if (!mlp.form)
            mlp.form = 2;
        pr.num = 0;
        return;
    }
    if (pr.dose == 0u && (i = pr_small(pr.mood, &g)) != 0u) {   /* (in its place: the loop goes on) */
        mlp_ev_t *e = &mlp.p[k].ev[i];
        fm1_irq_off();
        e->at = (uint16_t)(mlp_pos(e) | (uint32_t)g.ty[i] << 12);
        e->sh = (int8_t)(g.off[i] > 6u ? (int32_t)g.off[i] - 12 : g.off[i]);
        e->h &= 15u;
        mlp.dirty = 1;
        fm1_irq_on();
        pr.num = 0;
        ui.force = 1;
        return;
    }
    if (pr.dose < 2u) {                              /* (SMALL with nothing to change: as MID) */
        do
            i = 1u + pr_rand() % PR_NB;
        while (i == pr.num);
        pr_load(pr.mood, i);
        return;
    }
    a = g;
    for (i = 0; i < 16u; i++) {
        int32_t v;
        pr_wild(pr.mood, &w);
        v = pr_worth(pr.mood, &w) + (int32_t)(pr_rand() % 12u) - (pr_same(&a, &w) ? 100 : 0);
        if (v > best) {
            best = v;
            g = w;
        }
    }
    pr.num = 0;
    pr_put(&g, k);
}
static void pr_speed(int32_t s)                      /* OCT- twice as long, OCT+ half */
{
    uint32_t k, i;
    pr_drop();
    int ok = s > 0 ? pr.spd > 0u : pr.spd < 3u;
    for (k = 0; k < 2u; k++)
        ok &= s > 0 ? !(mlp.p[k].bars & 1u) : mlp.p[k].bars <= MLP_BARS / 2u;
    if (!ok) {
        ui_message(s > 0 ? "NO FASTER" : "NO SLOWER");
        return;
    }
    fm1_irq_off();
    for (k = 0; k < 2u; k++) {
        mlp_part_t *p = &mlp.p[k];
        for (i = 0; i < p->n; i++) {
            uint32_t at = mlp_pos(&p->ev[i]);
            p->ev[i].at = (uint16_t)((p->ev[i].at & 0xF000u) | (s > 0 ? at / 2u : at * 2u));
        }
        p->bars = (uint8_t)(s > 0 ? p->bars / 2u : p->bars * 2u);
    }
    mlp.re = 1;
    mlp.dirty = 1;
    fm1_irq_on();
    pr.spd = (uint8_t)(s > 0 ? pr.spd - 1u : pr.spd + 1u);
    ui.force = 1;
}
static void pr_knob(uint32_t k, int32_t s)
{
    if (k == 0u) {
        uint32_t m = (uint32_t)clamp((int32_t)pr.mood + (s > 0 ? 1 : -1), 0, (int32_t)PR_NMOOD - 1);
        if (m != pr.mood)
            pr_load(m, 1);
    } else if (k == 1u) {
        fm1_irq_off();
        if (s < 0 && !mlp.form && !mlp.off) {        /* (left of A: OFF, the tracks back where they were) */
            mlp.off = 1;
            ms_req |= MSR_ZERO;
        } else if (s > 0 && mlp.off)
            mlp.off = 0;
        else
            mlp.form = (uint8_t)clamp((int32_t)mlp.form + (s > 0 ? 1 : -1), 0, (int32_t)MLP_NFORM - 1);
        mlp.fi = 0;
        mlp.re = 1;
        mlp.dirty = 1;
        fm1_irq_on();
        if (mlp.form && !mlp.p[1].bars)
            ui_message("NO B: DICE PART B");
        ui.force = 1;
    } else if (k == 2u)
        pr.dose = (uint8_t)clamp((int32_t)pr.dose + (s > 0 ? 1 : -1), 0, 3);
    else
        pr_dice(s);
}
static const char *pr_name(char *b, const mlp_ev_t *e)   /* a change's chord by name (b: 8) */
{
    static const char *const SF[CT_N] = {"", "", "m", "M7", "m7", "7", "M9", "m9", "+9", "s4", "s2", "dim", "m+9", "9", "6"};
    uint32_t h = e->h & 15u, q = e->at >> 12;
    h = h < 12u ? h : ms_home();
    str_cpy(b, N_NOTE[(uint32_t)((int32_t)h + e->sh + 48) % 12u], 8);
    str_cpy(b + str_len(b), SF[q < CT_N ? q : 0u], 5);
    return b;
}
