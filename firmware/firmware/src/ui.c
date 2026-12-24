/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca user interface. Four columns map to KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "RainFM 1.22"   /* RainFM (chuvaFM até a 0.4): o Sloop 2.8.5 (sobre o Felucca) com outras telas, sons e o criador de músicas.
                                        * O menu SOBRE mostra o que vem depois do nome (telas_ritmo.c ri_sobre: + 7) */
#endif
static void project_save(uint32_t slot);
static void arrangement_save(void);
static void panel_setup(void);
static void project_load(uint32_t slot);
static void project_erase(uint32_t slot);        /* SAVE > PROJECT > ERASE (2.6) */
static int project_used(uint32_t slot);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_arp_of(uint32_t k, int16_t *a);   /* (2.7.1) user preset k's arp, MODE … ORDER: upreset.c */
static int up_load(uint32_t k);
static int up_load_to(track_t *t, uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
UI_SMALL static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC C_HI                   /* amber everywhere; white is the only accent */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? C_WHITE : TE_COL[(c) & 3u])   /* LIVE: one colour per knob */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: four 60 px columns, 4 px inset */
/* Terminus 8x16 (S) and 16x32 (L) */
#define Y_HEAD 0
#define H_HEAD 20
#define Y_LABEL 26
#define Y_VALUE 44
#define Y_GAUGE 64
#define Y_SEP_END 70
#define Y_GRAPH 74
#define H_GRAPH 124
#define G_OY 24                       /* graphs draw in the lower 100 px; the focus readout sits on top */
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t home;
    uint8_t page;                /* index into PAGES */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t note_k;              /* (2.7.2) NOTES: the note of the cursor's chord (0..n-1) */
    uint8_t zoom;                /* (2.7.2) NOTES: the steps shown, NV_ZOOM[zoom] (PRESETS) */
    uint8_t sheet;               /* (2.7.2) NOTES / DRUMS grid: the sheet (OCT+ held) open: 1 + its row; 0 closed */
    uint8_t sheet_last;          /* (2.8.1) the sheet row last used (0..5): OCT+ reopens on it (quick MOVE) */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about (HOME held) */
    uint8_t menu_sel;
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t arm, arm_t;          /* destructive action armed: param id, frames left to confirm */
    uint32_t rec_t0;             /* REC press time (btn_hold) */
    uint8_t confirm;             /* 1 = "clear the sequence?" (REC held on SEQ / ARP), 2 = "clear track n?" (TRACKS) */
    uint8_t confirm_trk;         /* the track the dialog clears */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    /* layers (ui_layers.c): a function button held, the keys and knobs do something else */
    uint8_t layer;               /* the layer drawn (LY_*), LY_PLAY = none */
    uint8_t layer_btn;           /* its button (B_*), NB = none */
    uint8_t layer_used;          /* a key / knob / OCT was used while it was held: no tap on release */
    uint32_t layer_t0;           /* its press time (ms) */
    uint8_t step_page;           /* SEQ layer: the 16 steps shown (page x 16) */
    uint16_t step_held;          /* SEQ layer: the step keys held (white key index) */
    uint32_t step_sess;          /* SEQ layer: the undo session of this hold */
    uint8_t lock_par;            /* SEQ layer, a step held + KNOB 4: the parameter it locks (the last sound
                                  * parameter a knob changed on a page of the selected track; P_ED_FLT at boot) */
    uint8_t hold_kind;           /* a hold to confirm: 1 = clear the track (REC), 2 = save (SAVE) */
    uint32_t hold_t0;            /* (ms) */
    uint8_t hold_trk;
    uint32_t tap_ms[4];          /* tap tempo: the last taps */
    uint8_t tap_n;
    char msg[28];
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][32];
    char focus_l[8], focus_v[8], focus_u[8];   /* the touched column, shown large */
    char big_l[4][8], big_v[4][10], big_u[4][8];   /* the four columns, for the big values (2.4: pages without a graph) */
    uint16_t big_c[4];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    uint8_t graph_top;           /* the graph strip's top G_OY rows hold something */
} ui;

UI_SMALL static const page_t *cur_page(void) { return &PAGES[ui.page]; }
/* chuvaFM: as três telas de HOME: 0 a principal, 1 escolher o som (PAGES "PRESETS"), 2 o criador de músicas (tela_criador.c). HOME em
 * qualquer outra tela vai à 0; numa delas, à seguinte (home_vai) */
static uint8_t home_n;
static uint8_t drum_page, drum_cursor;           /* drum_page: 0 grade, 1 kit, 2 um tambor, 3 grade larga. Sempre a de PAGES[ui.page].id[0] */
static int tc_shown(void);                       /* tela_criador.c */
static void tc_abre(void);
UI_SMALL static int criador_aberto(void) { return home_n == 2u && tc_shown(); }
/* a ordem mostrada dos kits (drums.c); o número guardado não muda. STUB da NAVEGAÇÃO até a frente SONS entregar os dela: defina
 * TEM_KIT_LISTA e KITS_NA_LISTA (quantos a lista mostra) em drums.c */
#ifndef TEM_KIT_LISTA
#define KITS_NA_LISTA DRUM_KITS
UI_SMALL static uint32_t kit_da_lista(uint32_t pos) { return pos; }
UI_SMALL static uint32_t lista_do_kit(uint32_t kit) { return kit; }
#endif
UI_SMALL static void kit_gira(int32_t s)         /* PRESETS na faixa de bateria: o kit seguinte / anterior da lista, parando nas pontas */
{
    int32_t p = clamp((int32_t)lista_do_kit((uint32_t)clamp(TDRUM->p[P_E0], 0, DRUM_KITS - 1)) + s, 0, KITS_NA_LISTA - 1);
    TDRUM->p[P_E0] = (int16_t)kit_da_lista((uint32_t)p);
}
UI_SMALL static uint32_t kit_fam(uint32_t p)     /* o lugar p da lista: 0 fábrica, 1 USR, 2 SYN, 3 os do chuvaFM */
{
    uint32_t k = kit_da_lista(p);
    return k < DRUM_USR ? 0u : k < DRUM_SYN ? 1u : k < DRUM_NOVO ? 2u - BOARD_SMK37 : 3u - BOARD_SMK37;
}
UI_SMALL static void kit_grupo(int32_t d)        /* o primeiro kit do grupo seguinte, ou do anterior (como preset_grupo) */
{
    uint32_t p = lista_do_kit((uint32_t)TDRUM->p[P_E0]), q, f;
    p = p < KITS_NA_LISTA ? p : KITS_NA_LISTA - 1u;
    q = p, f = kit_fam(p);
    if (d > 0) {
        while (q < KITS_NA_LISTA && kit_fam(q) == f)
            q++;
        if (q == KITS_NA_LISTA)
            return;
    } else {
        while (q && kit_fam(q) == f)
            q--;
        f = kit_fam(q);
        while (q && kit_fam(q - 1u) == f)
            q--;
    }
    TDRUM->p[P_E0] = (int16_t)kit_da_lista(q);
}
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* ui_input.c */
static void layer_screen_draw(void);                            /* ui_layers.c */
static void hold_screen_draw(void);
static uint8_t layer_shown;

UI_SMALL static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_shown(&PAGES[i]))
            return i;
    for (i = 0; i < NPAGES && PAGES[i].fam != fam; i++)
        ;
    return i % NPAGES;
}

/* transient message in the top bar: a + b. chuvaFM: ui_dica, uma segunda linha que diz o que fazer (0: não há) */
static const char *ui_dica;
#if BOARD_SMK37
static uint8_t smk_aviso;                        /* o recado de agora é da roda (smk37_ui.c): 1 a esquerda, 2 a direita, 3 o efeito de FX + PITCH */
static uint8_t smk_barra[2];                     /* a barra dele: onde começa e a largura */
#endif
UI_SMALL static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui_dica = 0;
#if BOARD_SMK37
    smk_aviso = 0;
#endif
}

UI_SMALL static void ui_message(const char *s) { ui_say(s, ""); }

static uint8_t song_store_armed, song_load_armed;   /* ui_song.c */
UI_SMALL static void larga_arma(void)            /* saiu da tela: o "DE NOVO" dela não vale mais */
{
    if (ui.arm || song_store_armed || song_load_armed)
        ui.arm = song_store_armed = song_load_armed = ui.msg_t = 0;
}
static void preset_grupo(int frente);
UI_SMALL static void page_entered(void)
{
    const page_t *pg = cur_page();
    larga_arma();
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ && pg->scope != SC_DRUM;
    if (pg->scope == SC_DRUM)
        drum_page = pg->id[0];
    if (pg->scope == SC_STEP)                    /* NOTAS: 16 passos; NOTAS 2: todos, ou 8 bem grandes se forem só 16 (NV_ZOOM) */
        ui.zoom = (uint8_t)(str_eq(pg->title, "NOTES") ? 0 : trk_len(TSEL) > 16u ? 2 : -1);
    if (pg->scope == SC_SONG)
        rec_wait = 0;                            /* (an arm does not follow into the song page) */
    ui.sheet = 0;
    if (!ui.home && pg->fam == FAM_MIDI && pg->id[0] == G_CH1 && song.g[G_ROUTE]) {   /* (2.6) GLO > MIDI while MIDI 2 >
                                                                                   * IN sets the channels aside */
        if (song.g[G_ROUTE] == 1)
            ui_message("ENTRADA SÓ RELÓGIO");
        else {
            char b[10];
            str_cpy(b, "IN CH ", sizeof b);
            fmt_int(b + 6, song.g[G_ROUTE] - 1);
            ui_say(b, ": SÓ A ESCOLHIDA");
        }
    }
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* the white value / focus box was the old page's */
    ui.force = 1;
}

/* (2.6) GLO > MIDI: two tracks never share a channel (it would play the first only, the other silent): a channel
 * turned (a knob, the editor, a backup) onto one another track has goes on to the next free one, the way it was
 * turned, and says whose it was. Every frame (ui_input) */
UI_SMALL static void midi_chan_fix(void)
{
    static const uint8_t ID[4] = {G_CH1, G_CH2, G_CH3, G_DRCH};
    static int16_t was[4] = {-1, -1, -1, -1};
    uint32_t k, j;
    for (k = 0; k < 4u; k++) {
        int32_t v = song.g[ID[k]], dir, owner = -1;
        if (was[k] < 0 || v == was[k] || !v) {
            was[k] = (int16_t)v;
            continue;
        }
        dir = v > was[k] ? 1 : -1;
        for (;;) {
            int32_t o = -1;
            for (j = 0; j < 4u; j++)
                if (j != k && song.g[ID[j]] == v)
                    o = (int32_t)j;
            if (o < 0)
                break;
            if (owner < 0)
                owner = o;
            v += dir;
            if (v < 1) {                                /* (down past 1: OFF, never taken) */
                v = 0;
                break;
            }
            if (v > 16) {                               /* (none free up there: as it was) */
                v = was[k];
                break;
            }
        }
        if (owner >= 0) {
            char b[8];
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, song.g[ID[k]]);
            ui_say(b, owner == 3 ? " É DA BATERIA" : owner == 0 ? " É DA FAIXA 1" : owner == 1 ? " É DA FAIXA 2" : " É DA FAIXA 3");
            song.g[ID[k]] = (int16_t)v;
        }
        was[k] = (int16_t)v;
    }
}

UI_SMALL static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }
/* LEN (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussions #178, #173): a NOTE step's length is the step and
 * the TIE steps after it (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer:
 * the steps after it become clean TIEs (a REST or an empty step; it stops at the next step holding notes, which stays,
 * and at LEN); shorter: its last TIEs become RESTs (one holding notes keeps them). The steps' locks and nudges stay;
 * the turns on one step are one undo (ui_input.c). Returns the length it got */
UI_SMALL static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
UI_SMALL static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--) {
        if (!t->step[i + n - 1u].n)                    /* (a TIE holding notes, from TIME or an older SLOOP, */
            memset(&t->step[i + n - 1u], 0, sizeof(step_t));   /* keeps them, as TIME would) */
        t->step[i + n - 1u].time = ST_REST;
    }
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        memset(&t->step[i + n], 0, sizeof(step_t));
        t->step[i + n].time = ST_TIE;
    }
    return n;
}
/* ---- (2.8.3) LEN under later notes ----
 * POLY: a note's LEN runs on under the notes after it: it joins their steps as a note going on (SF_CONT, as a
 * recording over held notes writes it, seq.c rec_hold), 4 notes a step at most; after them, a NOTE of its notes only,
 * all going on, carries it (the others end there). A long bass under a melody, programmed. MONO / LEGATO parts play one
 * note at a time: it stops there and says so. The step format is 2.7's: a project of 2.8.3 opens in 2.7 and later.
 * The work: seq.c span_len / span_set (a free take uses them too); span_why: why it stopped short */
UI_SMALL static uint32_t note_span(const track_t *t, uint32_t i)   /* LEN: the steps step i's notes sound */
{
    uint8_t s[4];
    uint32_t ns;
    if (!step_on(&t->step[i]) || !(ns = span_notes(&t->step[i], s)))
        return note_len(t, i);
    return span_len(t, i, s, ns);
}
UI_SMALL static uint32_t note_span_set(track_t *t, uint32_t i, uint32_t want)
{
    uint8_t s[4];
    uint32_t ns;
    span_why = 3;
    if (!step_on(&t->step[i]) || !(ns = span_notes(&t->step[i], s)))
        return note_set_len(t, i, want);
    return span_set(t, i, s, ns, want);
}

/* a synth step's velocity as it plays (seq.c step_vel: ACC 127, else its VEL, 96 when 0, through its first note's level) */
UI_SMALL static uint32_t step_vel_shown(const step_t *st)
{
    uint32_t base = (st->flags & SF_ACCENT) ? 127u : (st->vel ? st->vel : 96u);
    return lvl_vel(st->lvl & 3u, base);
}
/* step i of track t has something to play (synth: notes, drums: a lane) */
UI_SMALL static int trk_step_on(const track_t *t, uint32_t i)
{
    return is_drum(t) ? dstep_mask(&t->dstep[i % NSTEP]) != 0u : step_on(&t->step[i % NSTEP]);
}

UI_SMALL static void step_clear(step_t *st)
{
    memset(st, 0, sizeof *st);
    st->time = ST_REST;
}

/* undo / redo (EDIT + OCT- / OCT+): the marked pattern and the one now swap places. chuvaFM: e, atrás deles, as mudanças mais
 * antigas (seq.c undo_antes), uma por vez: cada passada gravada por cima é uma */
UI_SMALL static int undo_swap(int redo)
{
    track_t *t;
    int16_t len;
    uint32_t i;
    if (!undo.valid)
        return 0;
    fm1_irq_off();
    if ((uint32_t)!!redo != undo.undone) {               /* a de agora já foi: a vizinha */
        if (redo ? undo_i + 1u >= undo_n : !undo_i) {
            fm1_irq_on();
            return 0;
        }
        undo_antes[undo_i] = undo;
        undo_i = (uint8_t)(redo ? undo_i + 1u : undo_i - 1u);
        undo = undo_antes[undo_i];
    }
    t = &trk[undo.trk % NTRK];
    for (i = 0; i < NSTEP; i++) {
        step_t x = t->step[i];
        int8_t m = t->micro[i];
        t->step[i] = undo.st[i];
        undo.st[i] = x;
        t->micro[i] = undo.micro[i];                     /* (2.7) and its nudge */
        undo.micro[i] = m;
    }
    len = t->p[P_SLEN];
    t->p[P_SLEN] = undo.len;
    undo.len = len;
    undo.undone = (uint8_t)!redo;
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
    return 1;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
UI_SMALL static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
    ui.note_k = 0;
}

UI_SMALL static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
    if (ui.note_k && ui.note_k >= TSEL->step[ui.cursor].n)
        ui.note_k = (uint8_t)(TSEL->step[ui.cursor].n ? TSEL->step[ui.cursor].n - 1u : 0u);
}

/* ---- SLOOP 2.7.2: SEQ > NOTES, the synth tracks' note editor (after Melodee's NOTES page, keremimo, GPL-3.0: the
 * idea, not its code; SLOOP keeps its steps). The note under edit: step ui.cursor, note ui.note_k of its chord. KNOB 1
 * walks the notes (a chord's one by one) and the empty steps; a note's TIEs are its length, not stops. KNOB 2 its
 * pitch, KNOB 3 its length (note_set_len), KNOB 4 its FORCE, PRESETS the zoom; OCT+ held its sheet (SLIDE, NUDGE,
 * FILL, MOVE, COPY, DELETE). The drum grid (ui_studio.c) has the same sheet for a hit */
static const uint8_t NV_ZOOM[4] = {8, 16, 32, 64};
static const char *const FORCE_N[5] = {"GHOST", "SOFT", "NORM", "HARD", "ACC"};
static const uint8_t F_LVL[4] = {LV_GHOST, LV_SOFT, LV_NORM, LV_HARD};
static const char *const SHEET_N[6] = {"SLIDE", "NUDGE", "FILL", "MOVE", "COPY", "DELETE"};
static const char *const FILL_N[3] = {"NORMAL", "FILL", "NO FILL"};
static const char *const DSHEET_N[6] = {"RATCHET", "NUDGE", "FILL", "MOVE", "COPY", "DELETE"};
UI_SMALL static void note_walk(int32_t dir)
{
    track_t *t = TSEL;
    uint32_t len = trk_len(t), i = ui.cursor % len, guard = len;
    const step_t *st = &t->step[i];
    if (dir > 0 && step_on(st) && ui.note_k + 1u < st->n) {
        ui.note_k++;
        return;
    }
    if (dir < 0 && step_on(st) && ui.note_k) {
        ui.note_k--;
        return;
    }
    do                                                  /* (the TIEs belong to the note before them) */
        i = dir > 0 ? (i + 1u) % len : (i + len - 1u) % len;
    while (--guard && t->step[i].time == ST_TIE);
    cursor_set((int32_t)i);
    if (dir < 0 && step_on(&t->step[i]))
        ui.note_k = (uint8_t)(t->step[i].n - 1u);       /* (back: the chord's last note) */
}
UI_SMALL static uint32_t note_force(const step_t *st, uint32_t k)   /* 0 GHOST .. 3 HARD, 4 ACC (the step's accent) */
{
    uint32_t l = (st->lvl >> (2u * k)) & 3u;
    if (st->flags & SF_ACCENT)
        return 4u;
    return l == LV_GHOST ? 0u : l == LV_SOFT ? 1u : l == LV_HARD ? 3u : 2u;
}
UI_SMALL static void note_force_set(step_t *st, uint32_t k, uint32_t f)
{
    uint32_t sh = 2u * k;
    st->lvl = (uint8_t)((st->lvl & ~(3u << sh)) | (uint32_t)F_LVL[f > 3u ? 3u : f] << sh);
    st->flags = (uint8_t)((st->flags & ~SF_ACCENT) | (f == 4u ? SF_ACCENT : 0u));
}
static uint8_t drop2(uint32_t v, uint32_t k)            /* a 2-bit field per note: note k's taken out */
{
    return (uint8_t)((v & ((1u << (2u * k)) - 1u)) | ((v >> (2u * k + 2u)) << (2u * k)));
}
UI_SMALL static void note_del_one(step_t *st, uint32_t k)   /* note k out of a chord's step */
{
    uint32_t j, c;
    for (j = k; j + 1u < st->n; j++)
        st->note[j] = st->note[j + 1u];
    st->lvl = drop2(st->lvl, k);
    st->rat = drop2(st->rat, k);
    c = (st->flags & SF_CONT_ALL) / SF_CONT0;
    c = (c & ((1u << k) - 1u)) | ((c >> (k + 1u)) << k);
    st->flags = (uint8_t)((st->flags & ~SF_CONT_ALL) | c * SF_CONT0);
    st->n--;
}
UI_SMALL static void note_del(track_t *t, uint32_t i, uint32_t k)   /* one note of a chord; the last one: the step */
{
    step_t *st = &t->step[i];
    uint32_t j, c;
    if (!step_on(st))
        return;
    if (st->n <= 1u) {
        note_span_set(t, i, 1);                         /* (its TIEs: RESTs; 2.8.3: where it went on under others, out) */
        step_clear(st);
        return;
    }
    {   /* (2.8.3) one note of a chord: the chord back to one step, then the others as long again (its going on: gone) */
        uint32_t w = note_span(t, i);
        if (w > 1u && w != note_len(t, i)) {
            note_span_set(t, i, 1);
            note_del_one(st, k);
            note_span_set(t, i, w);
            return;
        }
    }
    for (j = k; j + 1u < st->n; j++)
        st->note[j] = st->note[j + 1u];
    st->lvl = drop2(st->lvl, k);
    st->rat = drop2(st->rat, k);
    c = (st->flags & SF_CONT_ALL) / SF_CONT0;
    c = (c & ((1u << k) - 1u)) | ((c >> (k + 1u)) << k);
    st->flags = (uint8_t)((st->flags & ~SF_CONT_ALL) | c * SF_CONT0);
    st->n--;
}
UI_SMALL static int step_free(const track_t *t, uint32_t i)   /* nothing there: no note, no TIE */
{
    return !step_on(&t->step[i]) && t->step[i].time != ST_TIE;
}
/* a note (its step, TIEs, nudge, fill, locks) one step on or back (copy: to just after it, the original stays);
 * the steps it goes to must be free, inside the pattern. Returns where it is now, or -1 */
UI_SMALL static int32_t note_shift(track_t *t, uint32_t i, int32_t dir, int copy)
{
    uint32_t len = trk_len(t), n = note_len(t, i), j, to;
    if (!step_on(&t->step[i]) || note_span(t, i) != n)
        return -1;                                      /* (2.8.3: one going on under later notes: LEN 1 first) */
    to = copy ? i + n : dir > 0 ? i + 1u : i - 1u;
    if ((!copy && dir < 0 && i == 0u) || to + n > len)
        return -1;
    for (j = 0; j < n; j++)
        if ((to + j < i || to + j >= i + n) && !step_free(t, to + j))
            return -1;
    fm1_irq_off();
    if (copy) {
        for (j = 0; j < n; j++)
            t->step[to + j] = t->step[i + j];
    } else if (dir > 0) {
        for (j = n; j > 0; j--)
            t->step[i + j] = t->step[i + j - 1u];
        step_clear(&t->step[i]);
    } else {
        for (j = 0; j < n; j++)
            t->step[i - 1u + j] = t->step[i + j];
        step_clear(&t->step[i + n - 1u]);
    }
    t->micro[to] = t->micro[i];
    step_fill_set(t, to, step_fill(t, i));
    for (j = 0; j < NLOCK; j++)
        if (t->lock[j].step == i) {
            if (!copy)
                t->lock[j].step = (uint8_t)to;
            else {
                int k = lock_find(t, to, t->lock[j].param, 1);
                if (k >= 0) {
                    t->lock[k].step = (uint8_t)to;
                    t->lock[k].param = t->lock[j].param;
                    t->lock[k].val = t->lock[j].val;
                }
            }
        }
    if (!copy) {
        t->micro[i] = 0;
        step_fill_set(t, i, FC_NORM);
    }
    fm1_irq_on();
    return (int32_t)to;
}
/* (2.7.2) OCT+ on the NOTES page and the drum grid: a tap acts on release (its job until now), a hold (0.4 s) opens the
 * sheet. Returns pressed without OCT+ while it is down; *ev: 1 tapped, 2 held. OCT- pressed meanwhile: OCT+ as before */
static uint8_t octp;
static uint32_t octp_t;
UI_SMALL static uint32_t octp_filter(uint32_t pressed, uint32_t *ev)
{
    uint32_t ub = 1u << panel.btn[B_OCTUP];
    *ev = 0;
    if (pressed & ub) {
        octp = 1;
        octp_t = fm1_ms;
        pressed &= ~ub;
    }
    if (octp == 1u && (fm1_in.buttons & (1u << panel.btn[B_OCTDN]))) {
        octp = 0;
        return pressed | ub;                            /* (both: the octave back to 0, as before) */
    }
    if (octp && !(fm1_in.buttons & ub)) {
        *ev = octp == 1u;
        octp = 0;
    } else if (octp == 1u && fm1_ms - octp_t >= 400u) {
        octp = 2;
        *ev = 2;
    }
    return pressed;
}
/* (2.8.1) the sheet (NOTES, the drum grid) as a strip along the bottom, over the knob area, so the
 * sequencer itself stays fully visible: the row KNOB 1 picks is lit in the middle with its value, the
 * rows before and after it faint on each side, and six dots for the place in the list. OCT+ acts, OCT- closes. */
UI_SMALL static void sheet_bar(int32_t y, const char *const *lab, const char *const *val, uint32_t sel, uint16_t acc)
{
    uint32_t prev = (sel + 5u) % 6u, next = (sel + 1u) % 6u, i;
    int32_t x = 6, lw = text_w(&FONT_S, lab[sel]);
    int32_t vw = val[sel] && val[sel][0] ? text_w(&FONT_S, val[sel]) + 6 : 0;
    cv_rect(0, y, 240, 16, C_BLACK);                   /* the strip */
    cv_rect(0, y, 240, 1, C_LINE);
    cv_text(x, y + 2, &FONT_S, lab[prev], C_DIM);      /* the row before (faint) */
    x += text_w(&FONT_S, lab[prev]) + 10;
    cv_rect(x - 3, y + 1, lw + vw + 6, 14, acc);       /* the row under edit, lit */
    cv_text(x, y + 2, &FONT_S, lab[sel], C_WHITE);
    if (vw)
        cv_text(x + lw + 6, y + 2, &FONT_S, val[sel], C_WHITE);
    x += lw + vw + 10;
    cv_text(x, y + 2, &FONT_S, lab[next], C_DIM);      /* the row after (faint) */
    for (i = 0; i < 6u; i++)                            /* the place in the six */
        cv_rect(200 + (int32_t)i * 6, y + 6, 4, 4, i == sel ? acc : C_DIM);
}

UI_SMALL static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 6);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* chuvaFM: andar pelas páginas. Um botão abre SEMPRE a sua primeira página, venha de onde vier; o mesmo botão de novo vai para a
 * seguinte e para na última; SELECT anda para os dois lados e também para nas pontas; HOME volta para a principal. FX (0.4): uma fila
 * só, da faixa e da música toda misturadas (o selo em cima diz de quem é) */
/* as páginas do botão agora: quantas, em idx (16), e a mostrada em *cur (-1: não está entre elas) */
UI_SMALL static uint32_t page_lista(uint32_t fam, uint8_t *idx, int32_t *cur)
{
    uint32_t i, n = 0;
    *cur = -1;
    for (i = 0; i < NPAGES && n < 16u; i++) {
        if (PAGES[i].fam != fam || !page_shown(&PAGES[i]))
            continue;
        if (i == ui.page)
            *cur = (int32_t)n;
        idx[n++] = (uint8_t)i;
    }
    return n;
}
UI_SMALL static void page_vai(uint32_t i)
{
    ui.page = (uint8_t)i;
    ui.home = 0;
    page_entered();
}
UI_SMALL static void open_family(uint32_t fam)
{
    uint8_t idx[16];
    int32_t cur;
    uint32_t n;
    if (ui.home || cur_page()->fam != fam) {
        page_vai(page_first(fam));
        return;
    }
    n = page_lista(fam, idx, &cur);                          /* o mesmo botão de novo */
    if (cur >= 0 && n > 1u)                                  /* (na última: a primeira. SELECT continua parando nas pontas) */
        page_vai(idx[((uint32_t)cur + 1u) % n]);
}

/* SELECT numa página: a anterior / a seguinte, parando nas pontas. Em SAVE, nas partes: a parte, de A a D. 0: aqui SELECT é a velocidade
 * (a principal) */
UI_SMALL static int page_walk(int32_t s)
{
    uint8_t idx[16];
    int32_t cur, to;
    uint32_t n;
    if (cur_page()->graph == GR_BROWSE) {        /* HOME 2: o grupo de sons; na bateria, o kit */
        if (is_drum(TSEL))
            kit_grupo(s > 0 ? 1 : -1);
        else
            preset_grupo(s > 0);
        return 1;
    }
    if (ui.home || cur_page()->fam == FAM_TRK)
        return 0;
    if (cur_page()->graph == GR_SLOTS) {
        song.g[G_SLOT] = (int16_t)clamp(song.g[G_SLOT] + s, 1, 4);
        ui.arm = 0;
        ui.hot_col = 0, ui.hot_t = 40;
        return 1;
    }
    n = page_lista(cur_page()->fam, idx, &cur);
    if (n && cur >= 0 && (to = clamp(cur + s, 0, (int32_t)n - 1)) != cur)
        page_vai(idx[to]);
    return 1;
}

/* the page shown is one the selected track has (2.6: EDIT > FILTER, ANALOG only): after a track or engine change, the previous page of
 * the family that it has, else the first. chuvaFM: em SEQ, trocar de faixa troca entre as notas e a bateria. Once a frame */
UI_SMALL static void page_fix(void)
{
    uint32_t i = ui.page, fam = PAGES[i].fam;
    if (ui.home || page_shown(&PAGES[i]))
        return;
    if (fam == FAM_EDIT || fam == FAM_FX)
        while (i && PAGES[i].fam == fam && !page_shown(&PAGES[i]))
            i--;
    page_vai(PAGES[i].fam == fam && page_shown(&PAGES[i]) ? i : page_first(fam));
}

UI_SMALL static void go_home(void)
{
#if FELUCCA_ARRANGER
    ui.home = 0;
    ui.page = (uint8_t)page_first(FAM_TRK);
#else
    ui.home = 1;
#endif
    home_n = 0;
    larga_arma();
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
}
static void vis_open(void);                      /* ui_vis.c */
UI_SMALL static void home_vai(uint32_t n)        /* HOME 1, 2, 3, 4 (n 0 a 3) */
{
    go_home();
    home_n = (uint8_t)n;
    if (n == 1u)
        while (PAGES[ui.page].graph != GR_BROWSE)
            ui.page++;
    if (n == 2u && !tc_shown())                  /* (já ligado, de outra vez: só volta para a tela dele) */
        tc_abre();
}

/* ------------------------------------------------------- track setup --- */
/* LIVE: no factory sequence patterns. Loading a sound (factory or user preset) never
 * writes the sequencer: every pattern is the one the player records or enters. */

/* the parts' sounds at power-on (engine, preset): bass, pad, lead */
static const uint8_t TRK_DEF[NPART][2] = {{0, 0}, {1, 0}, {4, 5}};   /* ANALOG 808 BOOM, DIGITAL RHODES, SAMPLE LOFI FLUTE */
UI_SMALL static uint32_t trk_def_engine(uint32_t i) { return i < NPART ? TRK_DEF[i][0] : 0u; }

UI_SMALL static int seq_is_empty(const track_t *t) { return track_empty(t); }

UI_SMALL static void track_defaults_steps(track_t *t) { steps_clear(t); }

/* what loading a sound (factory or user preset) leaves alone: the mix (LEVEL, PAN, MUTE:
 * the TRACKS faders, and the track FILTER), the pattern parameters (LEN, DIV, SWING, GATE) and the key the part plays
 * in (ROOT, SCALE, QNT, CHORD: the song's; SEL + key sets the root of every part). The SLICER is
 * part of the sound: a factory preset turns it OFF (its defaults), a user preset brings its own */
UI_SMALL static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_SLEN && i <= P_SGATE) ||
           (i >= P_ROOT && i <= P_QUANT) || i == P_CHORD || i == P_TFLT || i == P_STRUM || i == P_VLEAD;
}

/* preset pi of the engine the track asked for: the whole sound (not the pattern parameters) */
/* SLOOP 2.7: a sound loaded while the track's arpeggiator runs keeps it: its settings (MODE … ORDER, never written: the
 * audio ISR never sees them change) and the notes it holds (seq.c arp_keep_req: the panic of this track leaves them).
 * With the arp OFF, or the arp the old sound brought (2.7.1), a preset brings its own arp, as before */
UI_SMALL static int arp_param(uint32_t i) { return i >= P_AMODE && i <= P_AORDER; }
/* 2.7.1: is the arp that runs the sound's own, as the sound brought it (8BIT ARP, a user preset with an arp)? Then the
 * next sound replaces it with its own (most often OFF), as up to 2.6: only an arp you turned on or changed goes on.
 * (2.7 kept any running arp: after 8BIT ARP, every sound arpeggiated.) The sound loaded: t->engine (not eng_req,
 * already the new one when the ENGINE changes), t->preset, or user_of(t) */
UI_SMALL static int arp_is_sounds(const track_t *t)
{
    int16_t a[8];
    uint32_t i, k = user_of(t);
    if (k < UP_SLOTS) {
        if (up_arp_of(k, a))
            return 0;
    } else {
        const engine_t *e = ENGINES[t->engine % NENGINES];
        const preset_t *pr;
        if (t->user || !e->npresets)
            return 0;
        pr = &e->presets[t->preset % e->npresets];
        for (i = 0; i < 8u; i++)
            a[i] = (int16_t)(i < 4u && pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);
    }
    for (i = 0; i < 8u; i++)
        if (t->p[P_AMODE + i] != a[i])
            return 0;
    return 1;
}
UI_SMALL static void set_engine_of(track_t *t, uint32_t ei);
UI_SMALL static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i;
    int keep_arp = t != TMAO && t->p[P_AMODE] != 0 && !arp_is_sounds(t), kbd_hold = !t->p[P_AMODE] && t->p[P_AHOLD];   /* (2.7: KBD HOLD stays on) */
    if (is_drum(t))
        return;
    i = som_novo(t->eng_req, pi);                     /* (um som que saiu: engines.c) */
    if (i) {
        set_engine_of(t, i & 31u);
        apply_preset_to(t, i >> 5);
        return;
    }
    if (keep_arp)
        arp_keep_req |= (uint8_t)(1u << trk_index(dono(t)));   /* (before the panic below; o som da direita: a faixa dividida) */
    sound_change(t);                                  /* (2.6: what sounds fades out with the old sound, no click) */
    panic_req |= (uint8_t)(1u << trk_index(dono(t)));       /* MONO/POLY may change: release what sounds */
    t->user = 0;
    t->bal = 0;                                      /* (0.5: o BALANÇO é do som; um de fábrica não tem) */
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets)
        return;
    pi %= e->npresets;
    t->preset = (uint8_t)pi;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i) && !(keep_arp && arp_param(i)) && !(kbd_hold && i == P_AHOLD))
            t->p[i] = TP[i].def;                     /* sounds the same after any edit (not the pattern, not the mix) */
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)e->presets[pi].e[i];
    t->p[P_ATK] = e->presets[pi].env[0];
    t->p[P_DEC] = e->presets[pi].env[1];
    t->p[P_SUS] = e->presets[pi].env[2];
    t->p[P_REL] = e->presets[pi].env[3];
    t->p[P_ED_FLT] = e->presets[pi].fenv;
    t->p[P_ED_FX] = preset_trim(t->eng_req % NENGINES, pi);  /* level-matched (tools/level_presets.py) */
    t->p[P_VOICE] = e->presets[pi].mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
    {   /* the rest of the patch: sends, arpeggiator (never a pattern: LIVE) */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++) {
            t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
            if (!keep_arp)
                t->p[P_AMODE + i] = (int16_t)(pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);
        }
        preset_extras(t->p, pr);                     /* glide, pitch / LFO modulation, voice mode */
    }
    if (t == TMAO)
        t->p[P_AMODE] = t->p[P_AHOLD] = 0;          /* (o arpejo é da faixa dividida: o som da direita não tem o seu) */
    else if (!keep_arp)
        arp_load[trk_index(t) % NPART] = 0;          /* (chuvaFM: o LOAD é do arpejo) */
    fm6_track_loaded(t);                             /* FM6: the preset's patch (its PTCH) */
}

#include "fx_clean.c"            /* chuvaFM: EDIT + FX limpa os efeitos, com volta */

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
UI_SMALL static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t i;
    if (is_drum(t))
        return;
    fm1_irq_off();
    locks_restore(t);                                 /* (a lock in force: its base first, then the new sound) */
    sound_change(t);                                  /* (2.6: the sound as it is, before anything new is written) */
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, 0);
    fm1_irq_on();
}

UI_SMALL static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
UI_SMALL static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

UI_SMALL static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
UI_SMALL static void select_engine(uint32_t e)
{
    if (is_drum(TSEL))
        return;
    set_engine(e);                                   /* (sem recado: o nome do som já está na tela) */
    ui.force = 1;
}

/* (0.5, etapa 12) dentro de cada grupo, a ordem é a do desenho: iguais juntos (HOME 2, depois VCO), parecidos vizinhos
 * (_estudo/ordem-por-desenho.md) */
/* the factory presets as one list by kind (basses, keys, organs, pads, leads, plucks and bells, stabs,
 * the rest), then the used user presets: the PRESETS knob and the PRESETS page browse it. By name: an
 * engine's preset table may change order; tests/ui_pages_test.c checks every preset is here once */
enum { BK_BASS, BK_KEYS, BK_PAD, BK_LEAD, BK_WIND, BK_VOZ, BK_PLUCK, BK_STAB, BK_FX, BK_USR, BK_N };
static const char *const BANK_KIND[] = {"BASS", "KEYS", "PAD", "LEAD", "WIND", "VOZ", "PLCK", "STAB", "FX", "USR"};
/* (0.5, etapa 10c) lugar: o número do som para sempre, o que os favoritos e o Program Change guardam. Até 184 é a posição na lista da etapa 9b;
 * os novos começam em 230, e assim entram em qualquer ponto da lista sem deslocar nenhum. tela: o desenho (telas_motor.c) x 8 + a variante */
enum { MI_NADA, MI_PIANO, MI_CORDAS, MI_SANFONA, MI_SOPRO, MI_METAIS, MI_ORGAO, MI_ARCO, MI_BAIXO,
       MI_DN = 16, MI_VOZ = MI_DN, MI_NUVEM, MI_HARPA, MI_CHUVA, MI_DISCO, MI_SOBE, MI_MAR, MI_VENTO, MI_RADIO, MI_CHIADO, MI_SINO };    /* telas_desenhos.c */
#define DES(x) (MI_##x * 8)
static const struct { uint8_t kind, e, lugar, tela; const char *name; } BANK[] = {
    {BK_BASS, 0, 0, 0, "808 BOOM"}, {BK_BASS, 0, 1, 0, "808 DIRTY"}, {BK_BASS, 0, 2, 0, "808 SLIDE"}, {BK_BASS, 0, 3, 0, "SUB BASS"},
    {BK_BASS, 0, 4, 0, "PLUGG BASS"}, {BK_BASS, 0, 8, 0, "FUNK BASS"}, {BK_BASS, 0, 9, 0, "MONO BASS"}, {BK_BASS, 0, 21, 0, "SAW BASS"},
    {BK_BASS, 0, 5, 0, "REESE"}, {BK_BASS, 0, 6, 0, "WOBBLE"}, {BK_BASS, 0, 7, 0, "ACID 303"}, {BK_BASS, 3, 16, 0, "GB BASS"},
    {BK_BASS, 3, 20, 0, "NES BASS"}, {BK_BASS, 4, 17, 0, "UP BASS"}, {BK_BASS, 4, 18, 0, "DEEP BASS"}, {BK_BASS, 1, 10, 0, "FM BASS"},
    {BK_BASS, 1, 11, 0, "BASS GTR"}, {BK_BASS, ENGI_FM6, 13, 0, "ROUND BASS"}, {BK_BASS, 6, 14, 0, "FAT BASS"}, {BK_BASS, 2, 12, 0, "CZ BASS"},
    {BK_BASS, ENGI_PHYS, 19, 0, "PLUCK BASS"}, {BK_BASS, ENGI_CORDAS, 22, 0, "BABY BASS"}, {BK_BASS, ENGI_SANFONA, 23, 0, "SANF BAIXO"},
    {BK_BASS, 5, 15, 0, "WOW BASS"},
    {BK_KEYS, 4, 24, 0, "GRAND PNO"}, {BK_KEYS, 4, 27, 0, "DUSTY PNO"}, {BK_KEYS, 4, 37, 0, "LOFI KEYS"}, {BK_KEYS, ENGI_PIANO, 25, 0, "PIANO"},
    {BK_KEYS, ENGI_PIANO, 26, 0, "FELT PNO"}, {BK_KEYS, ENGI_PIANO, 29, 0, "HONKYTONK"}, {BK_KEYS, ENGI_PIANO, 30, 0, "TUMBAO"},
    {BK_KEYS, 1, 28, DES(PIANO), "M1 PIANO"}, {BK_KEYS, 1, 31, DES(PIANO), "FM GRAND"}, {BK_KEYS, 1, 32, 0, "RHODES"},
    {BK_KEYS, 1, 33, 0, "DX RHODES"}, {BK_KEYS, 1, 34, 0, "WURLI"}, {BK_KEYS, 1, 35, 0, "AFRO KEYS"}, {BK_KEYS, 1, 36, 0, "CLAV"},
    {BK_KEYS, ENGI_FM6, 39, 0, "TINE EP"}, {BK_KEYS, 2, 38, 0, "SOFT KEYS"}, {BK_KEYS, 7, 40, 0, "SOUL ORGAN"}, {BK_KEYS, 7, 41, 0, "GOSPEL"},
    {BK_KEYS, 7, 42, 0, "JAZZ ORGAN"}, {BK_KEYS, 7, 43, 0, "DIRTY B3"}, {BK_KEYS, 7, 44, 0, "HOUSE ORGN"}, {BK_KEYS, 7, 46, 0, "ROCK ORGAN"},
    {BK_KEYS, 7, 48, 0, "REGGAE ORG"}, {BK_KEYS, ENGI_FM6, 45, DES(ORGAO), "DRAWBARS"}, {BK_KEYS, 7, 47, 0, "CHAPEL"},
    {BK_KEYS, ENGI_SANFONA, 50, 0, "SANFONA"}, {BK_KEYS, ENGI_SANFONA, 51, 0, "SANF CHEIA"}, {BK_KEYS, ENGI_SANFONA, 52, 0, "ACORD CUMBIA"},
    {BK_KEYS, ENGI_SANFONA, 53, 0, "BANDONEON"}, {BK_KEYS, ENGI_SANFONA, 54, 0, "ESCALETA"},
    {BK_PAD, 0, 55, 0, "WARM PAD"}, {BK_PAD, 0, 56, 0, "DARK STR"}, {BK_PAD, 0, 57, 0, "ATMOS PAD"}, {BK_PAD, 0, 78, 0, "SINE PAD"},
    {BK_PAD, 6, 58, 0, "SAW PAD"}, {BK_PAD, 6, 79, 0, "PULSE PAD"}, {BK_PAD, ENGI_FM6, 61, 0, "SOFT PAD"}, {BK_PAD, 1, 60, 0, "GLASS PAD"},
    {BK_PAD, 2, 62, 0, "CZ STRING"}, {BK_PAD, 2, 74, 0, "CZ PAD"}, {BK_PAD, 8, 63, 0, "LOFI CLOUD"}, {BK_PAD, 8, 66, 0, "SHIMMER"},
    {BK_PAD, 8, 67, 0, "DRONE"}, {BK_PAD, 8, 65, 0, "STR CLOUD"}, {BK_PAD, 8, 64, 0, "VIBE HAZE"}, {BK_PAD, 8, 77, 0, "HORN CLOUD"},
    {BK_PAD, 8, 76, 0, "PNO FREEZE"}, {BK_PAD, 6, 59, DES(ARCO), "ENSEMBLE"}, {BK_PAD, ENGI_PHYS, 71, DES(ARCO), "CELLO BOW"},
#if SMP_NFINAS > 3u
    {BK_PAD, 4, 72, 0, "CELOS FINO"},
#endif
    {BK_PAD, ENGI_PHYS, 70, 0, "BOWED MTL"}, {BK_PAD, ENGI_PHYS, 73, 0, "GLASS BOWL"},
    {BK_LEAD, 0, 80, 0, "SUPERSAW"}, {BK_LEAD, 0, 82, 0, "FAT LEAD"}, {BK_LEAD, 0, 81, 0, "G-FUNK LD"}, {BK_LEAD, 0, 90, 0, "PWM LEAD"},
    {BK_LEAD, 3, 86, 0, "GAME LEAD"}, {BK_LEAD, 3, 87, 0, "WAVE LEAD"}, {BK_LEAD, 6, 91, 0, "SQR LEAD"}, {BK_LEAD, 6, 83, 0, "SYNC LEAD"},
    {BK_LEAD, 6, 84, 0, "HOOVER"}, {BK_LEAD, 2, 88, 0, "CZ LEAD"},
#if SMP_NFINAS > 2u
    {BK_WIND, 4, 94, 0, "TROMP FINO"},
#endif
    {BK_WIND, ENGI_METAIS, 107, 0, "TROMPETE"}, {BK_WIND, ENGI_METAIS, 108, 0, "TROMBONE"}, {BK_WIND, ENGI_METAIS, 109, 0, "METAIS SALSA"},
    {BK_WIND, ENGI_METAIS, 110, 0, "METAIS CAI"}, {BK_WIND, ENGI_FM6, 111, DES(METAIS), "BRASS SECT"}, {BK_WIND, 4, 112, 0, "HORN STAB"},
    {BK_WIND, 5, 106, 0, "HARMONICA"}, {BK_WIND, 4, 92, 0, "SAX FINO"}, {BK_WIND, ENGI_SOPRO, 103, 0, "SAX"},
    {BK_WIND, ENGI_METAIS, 104, 0, "SAX SOLO"}, {BK_WIND, ENGI_METAIS, 105, 0, "NAIPE SAX"}, {BK_WIND, 4, 93, 0, "CLARIN FINO"},
    {BK_WIND, ENGI_SOPRO, 101, 0, "CLARINETE"}, {BK_WIND, ENGI_METAIS, 102, 0, "CLARIN CHORO"}, {BK_WIND, ENGI_SOPRO, 95, 0, "FLAUTA"},
    {BK_WIND, ENGI_SOPRO, 100, 0, "QUENA"}, {BK_WIND, ENGI_SOPRO, 99, 0, "PIFANO"}, {BK_WIND, 0, 96, DES(SOPRO), "PAN FLUTE"},
    {BK_WIND, 4, 97, 0, "LOFI FLUTE"}, {BK_WIND, 8, 98, 0, "FLUTE DUST"},
    {BK_VOZ, 5, 68, 0, "CHOIR AAH"}, {BK_VOZ, 5, 69, 0, "SOUL OOH"}, {BK_VOZ, 5, 233, 0, "CORO ELAS"}, {BK_VOZ, 5, 234, 0, "CORO GRAVE"},
    {BK_VOZ, 5, 235, 0, "SUSSURRO"}, {BK_VOZ, 5, 75, 0, "VOX PAD"}, {BK_VOZ, 5, 85, 0, "TALKBOX"}, {BK_VOZ, 5, 89, 0, "ROBOT"},
    {BK_VOZ, 5, 236, 0, "LA LA"}, {BK_VOZ, 5, 237, 0, "FALA"},
    {BK_PLUCK, ENGI_CORDAS, 136, 0, "VIOLAO"}, {BK_PLUCK, ENGI_CORDAS, 142, 0, "VIOLAO RIT"}, {BK_PLUCK, ENGI_CORDAS, 141, 0, "VIOLAO 7C"},
    {BK_PLUCK, ENGI_PHYS, 143, DES(CORDAS), "NYLON GTR"}, {BK_PLUCK, ENGI_PHYS, 144, DES(CORDAS), "STEEL GTR"},
    {BK_PLUCK, ENGI_PHYS, 145, DES(CORDAS), "MUTED GTR"}, {BK_PLUCK, ENGI_FM6, 129, DES(CORDAS), "NYLON PICK"},
    {BK_PLUCK, ENGI_PHYS, 130, DES(CORDAS), "STR PLUCK"}, {BK_PLUCK, ENGI_CORDAS, 140, 0, "REQUINTO"},
    {BK_PLUCK, ENGI_PHYS, 146, DES(CORDAS) + 5, "KOTO"}, {BK_PLUCK, ENGI_CORDAS, 137, 0, "VIOLA"},
    {BK_PLUCK, ENGI_PHYS, 147, DES(CORDAS) + 2, "BANJO"}, {BK_PLUCK, ENGI_CORDAS, 138, 0, "CAVACO"},
    {BK_PLUCK, ENGI_PHYS, 148, DES(CORDAS) + 3, "TANPURA"}, {BK_PLUCK, ENGI_CORDAS, 139, 0, "TRES CUB"}, {BK_PLUCK, 1, 124, DES(HARPA), "HARP"},
    {BK_PLUCK, ENGI_PHYS, 132, DES(HARPA), "PHYS HARP"}, {BK_PLUCK, 1, 115, DES(SINO), "PLUGG BELL"}, {BK_PLUCK, 1, 116, DES(SINO), "TRAP BELL"},
    {BK_PLUCK, ENGI_FM6, 127, DES(SINO), "GLASS BELL"}, {BK_PLUCK, 1, 156, DES(SINO), "TUBE BELL"}, {BK_PLUCK, ENGI_PHYS, 150, DES(SINO), "BIG BELL"},
    {BK_PLUCK, 1, 117, DES(SINO) + 1, "MUSIC BOX"}, {BK_PLUCK, 1, 122, DES(SINO) + 1, "CELESTA"}, {BK_PLUCK, 1, 121, DES(SINO) + 1, "GLOCKEN"},
    {BK_PLUCK, ENGI_PHYS, 133, DES(SINO) + 1, "BELL TREE"}, {BK_PLUCK, ENGI_PHYS, 149, DES(SINO) + 1, "CHIMES"},
    {BK_PLUCK, ENGI_PHYS, 152, 0, "STEEL PAN"}, {BK_PLUCK, ENGI_PHYS, 151, 0, "VIBRA BAR"}, {BK_PLUCK, ENGI_PHYS, 134, 0, "MODAL BAR"},
    {BK_PLUCK, ENGI_PHYS, 135, 0, "THUMB PNO"}, {BK_PLUCK, ENGI_PHYS, 131, 0, "SITAR"}, {BK_PLUCK, ENGI_PHYS, 153, 0, "WOOD BLOCK"},
    {BK_PLUCK, 1, 123, 0, "STEEL DRUM"}, {BK_PLUCK, 1, 118, 0, "KALIMBA"}, {BK_PLUCK, 1, 119, 0, "MARIMBA"}, {BK_PLUCK, 1, 120, 0, "XYLOPHONE"},
    {BK_PLUCK, 1, 157, 0, "FM PLUCK"}, {BK_PLUCK, ENGI_FM6, 128, 0, "WOOD BARS"}, {BK_PLUCK, 4, 125, 0, "VIBES"}, {BK_PLUCK, 0, 113, 0, "TRAP PLUCK"},
    {BK_PLUCK, 3, 126, 0, "8BIT ARP"}, {BK_PLUCK, 3, 154, 0, "1BIT BEEP"}, {BK_PLUCK, 2, 114, 0, "RESO PLUCK"}, {BK_PLUCK, 2, 155, 0, "CZ RESO"},
    {BK_STAB, 6, 158, 0, "MIN STAB"}, {BK_STAB, 6, 160, 0, "RAVE STAB"}, {BK_STAB, 6, 167, 0, "POWER STAB"}, {BK_STAB, 6, 164, 0, "80S POLY"},
    {BK_STAB, 6, 159, 0, "MIN7 STAB"}, {BK_STAB, 6, 161, 0, "DUB CHORD"}, {BK_STAB, 3, 166, 0, "CHIP CHORD"}, {BK_STAB, 0, 162, 0, "SYN BRASS"},
    {BK_STAB, 2, 163, 0, "CZ BRASS"}, {BK_STAB, 4, 165, 0, "STRING STB"},
    {BK_FX, 4, 168, 0, "GM KIT"}, {BK_FX, ENGI_PHYS, 170, 0, "MEMB TOMS"}, {BK_FX, ENGI_PHYS, 169, 0, "HAND DRUM"},
    {BK_FX, ENGI_PHYS, 172, 0, "CONGA"}, {BK_FX, ENGI_PHYS, 171, 0, "TABLA"}, {BK_FX, ENGI_PHYS, 173, 0, "TIMPANI"}, {BK_FX, 3, 180, 0, "CHIP NOISE"},
    {BK_FX, ENGI_NOISE, 174, DES(CHUVA), "RAIN"}, {BK_FX, ENGI_NOISE, 230, DES(CHUVA), "TEMPESTADE"}, 
    {BK_FX, ENGI_NOISE, 175, DES(MAR), "OCEAN"}, {BK_FX, ENGI_NOISE, 176, DES(VENTO), "VENTO"},
    {BK_FX, ENGI_NOISE, 177, DES(DISCO), "VINYL"}, {BK_FX, ENGI_NOISE, 179, DES(RADIO), "RADIO"}, {BK_FX, ENGI_NOISE, 178, DES(SOBE), "RISER"},
#if !BOARD_SMK37                                    /* (1.22) o SMK-37 não tem as gavetas USR: nada delas na lista */
    {BK_USR, 4, 181, 0, "USR1 SOM"}, {BK_USR, 4, 182, 0, "USR2 SOM"}, {BK_USR, 4, 183, 0, "USR3 SOM"}, {BK_USR, 4, 184, 0, "USR4 SOM"},
#endif
#if FELUCCA_SLICE
    {BK_FX, ENGI_SLICE, 240, 0, "BREAK 16"}, {BK_FX, ENGI_SLICE, 241, 0, "CHOP 8"}, {BK_FX, ENGI_SLICE, 242, 0, "REVERSE"},
#if !BOARD_SMK37
    {BK_FX, ENGI_SLICE, 243, 0, "USR SLICE"},
#endif
#endif
};
#define NBANK (sizeof BANK / sizeof BANK[0])
static uint8_t bank_pi[NBANK];                       /* the preset index of each entry in its engine */
static uint8_t bank_ready;
UI_SMALL static void bank_resolve(void)
{
    uint32_t i, k;
    for (i = 0; i < NBANK; i++) {
        const engine_t *e = ENGINES[BANK[i].e % NENGINES];
        bank_pi[i] = 0xFF;
        for (k = 0; k < e->npresets; k++)
            if (str_eq(e->presets[k].name, BANK[i].name))
                bank_pi[i] = (uint8_t)k;
    }
    bank_ready = 1;
}
/* (0.5, etapa 9a) o VIOLAO ACO saiu da lista: é o VIOLAO com TIPO em STEEL. Projetos, criador e sons guardados o pedem pelo motor e preset, e o
 * favorito dele fica, com este número no lugar do da lista */
#define SOM_FORA 0x4000u
#define CD_ACO 1u
static int som_fora(const track_t *t) { return t->eng_req == ENGI_CORDAS && t->preset == CD_ACO; }
#define LUGAR_ACORDEAO 49u                           /* o número que era dele: a SANFONA é a seguinte (50) */
#define LUGAR_JANELA 231u                            /* .. e o da JANELA e o da TEMPESTADE gravada (232): engines.c diz quem ficou no lugar */
UI_SMALL static uint32_t banco_do_lugar(uint32_t n)  /* o som da lista cujo número é n; NBANK: nenhum */
{
    uint32_t k = 0;
    n = n == LUGAR_JANELA ? LUGAR_RAIN : n == LUGAR_JANELA + 1u ? LUGAR_TEMPESTADE : n + (n == LUGAR_ACORDEAO);
    while (k < NBANK && BANK[k].lugar != n)
        k++;
    return k;
}
UI_SMALL static uint32_t base_pos_de(const track_t *t, uint32_t *total)   /* list index of t's preset (no favourites) */
{
    uint32_t i, cur = 0;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e == t->eng_req && bank_pi[i] == (som_fora(t) ? 0u : t->preset))       /* (o VIOLAO ACO: no lugar do VIOLAO) */
            cur = i;
    if (user_of(t) < UP_SLOTS)
        cur = NBANK + up_rank(user_of(t));
    *total = NBANK + up_count();
    return cur;
}
UI_SMALL static uint32_t base_pos(uint32_t *total) { return base_pos_de(TSOM, total); }

/* list index n (< total) -> engine, *k its preset; NENGINES = user preset, *k its slot (no favourites) */
UI_SMALL static uint32_t base_at(uint32_t n, uint32_t *k)
{
    if (!bank_ready)
        bank_resolve();
    if (n == SOM_FORA) {
        *k = CD_ACO;
        return ENGI_CORDAS;
    }
    if (n >= NBANK) {
        *k = up_nth(n - NBANK);
        return NENGINES;
    }
    *k = bank_pi[n] == 0xFF ? 0u : bank_pi[n];
    return BANK[n].e;
}
UI_SMALL static const char *base_kind(uint32_t n) { return n < NBANK ? BANK_KIND[BANK[n].kind] : "USER"; }

/* SLOOP 2.7: favourites (PRESETS page, KNOB 4): up to 16 sounds at the top of the PRESETS list, kept in the FM-1's
 * settings (project.c, the settings' side record). An entry: a factory sound, its BANK index; a user preset, FAV_USER |
 * its slot (an erased one is left out of the list). Program Change keeps the list without them (pc_poll) */
#define FAV_N 20u
#define FAV_NONE 0xFFFFu
#define FAV_USER 0x8000u
static uint16_t fav[FAV_N] = {[0 ... FAV_N - 1u] = FAV_NONE};
static uint8_t fav_dirty;                            /* changed since the settings were written */
static int8_t fav_at = -1;                           /* the favourite the selected track's sound was loaded from */
UI_SMALL static uint32_t fav_list(uint32_t *b)                /* the favourites as base list indices, in order */
{
    uint32_t i, n = 0;
    for (i = 0; i < FAV_N; i++) {
        uint32_t f = fav[i];
        if (f == FAV_NONE)
            continue;
        if (f & FAV_USER) {
            if (!up_used(f & 0xFFu))
                continue;
            b[n++] = NBANK + up_rank(f & 0xFFu);
        } else if (f < NBANK || f == SOM_FORA) {
            b[n++] = f;
        }
    }
    return n;
}
UI_SMALL static uint32_t fav_key_de(const track_t *t)         /* t's sound as a favourite entry */
{
    uint32_t i;
    if (!bank_ready)
        bank_resolve();
    if (user_of(t) < UP_SLOTS)
        return FAV_USER | user_of(t);
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e == t->eng_req && bank_pi[i] == t->preset)
            return i;
    return som_fora(t) ? SOM_FORA : FAV_NONE;
}
#define fav_key() fav_key_de(TSOM)
UI_SMALL static int fav_has(uint32_t key)
{
    uint32_t i;
    for (i = 0; i < FAV_N; i++)
        if (key != FAV_NONE && fav[i] == key)
            return 1;
    return 0;
}
UI_SMALL static void fav_toggle(int add)                      /* KNOB 4 on the PRESETS page: right adds, left removes */
{
    uint32_t key = fav_key(), i;
    if (key == FAV_NONE || is_drum(TSEL))
        return;
    if (add) {
        if (fav_has(key)) {
            ui_message("JÁ É FAVORITO");
            return;
        }
        for (i = 0; i < FAV_N && fav[i] != FAV_NONE; i++)
            ;
        if (i == FAV_N) {
            ui_message("20 FAVORITOS: CHEIO");
            return;
        }
        fav[i] = (uint16_t)key;
        ui_message("NOS FAVORITOS");
    } else {
        for (i = 0; i < FAV_N && fav[i] != key; i++)
            ;
        if (i == FAV_N)
            return;
        for (; i + 1u < FAV_N; i++)                  /* (the order kept) */
            fav[i] = fav[i + 1u];
        fav[FAV_N - 1u] = FAV_NONE;
        fav_at = -1;
        ui_message("SAIU DOS FAVORITOS");
    }
    fav_dirty = 1;
    ui.force = 1;
}
/* chuvaFM 0.3: depois do registro, KNOBS DA HOME, com a marca e a conta dele. O Sloop e o chuvaFM 0.2 leem só o que vem antes; quando um
 * deles guarda os ajustes, isto some e o conjunto volta a TOCAR */
#define KNB_MAGIC 0x32424E4Bu                       /* "KNB2": chuvaFM 0.4. Os do 0.3 ("KNB1") não valem: os knobs voltam ao padrão novo, uma vez */
static uint8_t knob_conj, knob_meu[4];
/* (2.7) the settings' side record: the theme (40 bytes, zero: none), then the favourites (ui.c fav) with a magic and a
 * CRC. A 2.7 beta wrote the theme alone (the rest erased: no favourites); an older SLOOP never reads it */
#define FAVS_MAGIC 0x32564146u                      /* "FAV2": com TROMP FINO e CELOS FINO na lista */
#define FAVS_V1 0x31564146u                         /* "FAV1", do chuvaFM 0.1: a lista era sem eles */
typedef struct {
    theme_t th;
    uint32_t fmagic;
    uint16_t fav[16];
    uint32_t fcrc;
    uint32_t kmagic;
    uint8_t k[8];                                   /* o conjunto, as quatro funções, 3 livres */
    uint32_t kcrc;
    uint16_t fav2[FAV_N - 16u];                     /* (1.22) do 17º em diante. Uma versão antiga deixa aqui a memória apagada, que é FAV_NONE */
} side_rec_t;
#define SIDE_FAV(r, i) (*((i) < 16u ? &(r)->fav[i] : &(r)->fav2[(i) - 16u]))
/* (0.5) os lugares, na lista da 0.4, dos sons que saíram: NZ ARCADE, SCRATCH, NZ METAL, HISS, NZ SNARE, BITCRUSH (tests/retorno05_pedidos.mjs
 * confere). Os favoritos guardam o lugar na lista e são gravados com os números da 0.4: ela abre */
static const uint8_t FAV_FORA[6] = {89, 172, 180, 182, 184, 185};
/* o número, na lista da 0.4, do som n de agora. Antes da conta acima, a etapa 9a: VENTO (era WIND) e OCEAN foram dos PADS para depois da RAIN, o VIOLAO ACO saiu */
#define FAV_VENTO 74u                               /* onde o VENTO estava; o OCEAN logo depois */
#define FAV_ACO 139u
#define FAV_CHUVA 177u
UI_SMALL static uint32_t fav_04(uint32_t n)
{
    uint32_t i;
    n = n == SOM_FORA ? FAV_ACO : n < FAV_VENTO ? n : n < FAV_ACO - 2u ? n + 2u : n < FAV_CHUVA - 2u ? n + 3u :
        n < FAV_CHUVA ? FAV_VENTO + FAV_CHUVA - 1u - n : n + 1u;
    for (i = 0; i < 6u; i++)                         /* (do menor lugar para o maior) */
        n += n >= FAV_FORA[i];
    return n;
}
UI_SMALL static void side_fill(side_rec_t *r)                /* what the settings' side record holds now */
{
    uint32_t i;
    memset(r, 0, sizeof *r);
    if (theme_valid)
        r->th = theme;
    r->fmagic = FAVS_MAGIC;
    for (i = 0; i < FAV_N; i++)                     /* (0.5) guardado com os números da 0.4 */
        SIDE_FAV(r, i) = fav[i] < FAV_USER ? (uint16_t)fav_04(fav[i] < NBANK ? BANK[fav[i]].lugar : fav[i]) : fav[i];
    r->fcrc = st_crc32(&r->fmagic, 4u + sizeof r->fav);
    r->kmagic = KNB_MAGIC;
    r->k[0] = knob_conj;
    memcpy(r->k + 1, knob_meu, 4);
    r->kcrc = st_crc32(&r->kmagic, 12u);
}
UI_SMALL __attribute__((noinline)) static void side_take(side_rec_t *r)                /* a side record read back: what checks out (theme, favourites) */
{
    if (theme_check(&r->th)) {
        theme = r->th;
        theme_valid = 1;
    }
    if ((r->fmagic == FAVS_MAGIC || r->fmagic == FAVS_V1) && r->fcrc == st_crc32(&r->fmagic, 4u + sizeof r->fav)) {
        uint32_t i;
        memset(fav, 0xFF, sizeof fav);                  /* (todos FAV_NONE) */
        for (i = 0; i < FAV_N; i++) {
            uint32_t k, f = SIDE_FAV(r, i);
            if (r->fmagic == FAVS_V1 && f < 190u)       /* (um som de fábrica: o lugar dele na lista nova) */
                f += (f >= 72u) + (f >= 96u);
            f += f == LUGAR_ACORDEAO;                   /* (0.5) o som que saiu some dos favoritos; os outros, no lugar de agora */
            if (f - fav_04(LUGAR_JANELA) < 2u)
                f = fav_04(f == fav_04(LUGAR_JANELA) ? LUGAR_RAIN : LUGAR_TEMPESTADE);
            if (f >= FAV_USER)
                fav[i] = (uint16_t)f;
            if (f == fav_04(SOM_FORA))
                fav[i] = SOM_FORA;
            for (k = 0; k < NBANK; k++)
                if (fav_04(BANK[k].lugar) == f && !fav_has(k))      /* (o ACORDEAO e a SANFONA, os dois favoritos: fica um) */
                    fav[i] = (uint16_t)k;
        }
    }
    if (r->kmagic == KNB_MAGIC && r->kcrc == st_crc32(&r->kmagic, 12u)) {
        knob_conj = r->k[0] & 3u;
        memcpy(knob_meu, r->k + 1, 4);              /* (kf_do_knob confere cada uma) */
    }
}
/* o favorito f é o som de t, que está no lugar cur da lista? (o VIOLAO ACO não tem lugar: cur é o do VIOLAO) */
static int fav_igual(uint32_t f, uint32_t cur, const track_t *t) { return f == (som_fora(t) ? SOM_FORA : cur); }
/* the PRESETS list: the favourites, then every factory sound by kind, then the user presets */
UI_SMALL static uint32_t preset_pos(uint32_t *total)
{
    uint32_t b[FAV_N], nf = fav_list(b), cur = base_pos(total);
    *total += nf;
    if (fav_at >= 0 && (uint32_t)fav_at < nf && fav_igual(b[fav_at], cur, TSOM))
        return (uint32_t)fav_at;
    return nf + cur;
}
UI_SMALL static uint32_t preset_at(uint32_t n, uint32_t *k)
{
    uint32_t b[FAV_N], nf = fav_list(b);
    return base_at(n < nf ? b[n] : n - nf, k);
}
UI_SMALL static const char *preset_kind(uint32_t n)
{
    uint32_t b[FAV_N], nf = fav_list(b);
    return n < nf ? "FAV" : base_kind(n - nf);
}

/* list index n into track t (2.6: MIDI Program Change, any track); 0 done, 1 no such sound */
UI_SMALL static int preset_go_to(track_t *t, uint32_t n)
{
    uint32_t k, total, e;
    if (is_drum(t))
        return 1;
    if (!bank_ready)
        bank_resolve();
    total = NBANK + up_count();
    k = banco_do_lugar(n);                           /* (0.5: o número do som, não a posição; do 185 em diante, os seus) */
#if BOARD_SMK37
    if (k == NBANK && n < 185u)                      /* (os números dos USR: nada muda) */
        return 1;
#endif
    n = k < NBANK ? k : n - 185u + NBANK;
    if (n >= total)
        return 1;
    e = base_at(n, &k);                              /* (2.7: the list without the favourites: PC n as before) */
    if (e == NENGINES)
        return up_load_to(t, k);
    if (e != t->eng_req)
        set_engine_of(t, e);
    apply_preset_to(t, k);
    ui.force = 1;
    return 0;
}
/* MIDI Program Change (2.6, after Felucca 1.5.1, PR #179 by @renebohne): seq.c queues it per track (the track its
 * channel plays, GLO > MIDI); here, in the main loop (a flash read, a sound loaded): a synth track takes the n-th sound
 * of the PRESETS list (0 the first factory sound, the user presets after the factory ones), the drum track kit n. A
 * number past the end does nothing (no wrap).
 * (2.7.2) a Program Change is only 7 bits (0..127), too few for the whole list (the factory sounds plus the user
 * presets). Bank Select (CC 0) before it extends the reach: bank 0 the sounds 0..127, bank 1 the sounds 128..255 (the
 * rest of the factory list, then the user presets), and PC_USER_BANK the user presets straight (PC n = user preset n).
 * Bank 0 and no CC 0 are the old behaviour. The drum track ignores the bank (one GM kit). */
#define PC_USER_BANK 8u
UI_SMALL static void pc_poll(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        uint32_t r = pc_req[i], n, bank = pc_bank[i];
        char b[12];
        if (!r)
            continue;
        pc_req[i] = 0;
        n = r - 1u;
        if (is_drum(&trk[i])) {
            if (n >= DRUM_KITS)
                continue;
            trk[i].p[P_E0] = (int16_t)n;
            if (&trk[i] == TSEL)
                sync_reload = 1;
        } else if (bank == PC_USER_BANK) {           /* (2.7.2) user presets straight: PC n = user slot n (0..31) */
            if (up_load_to(&trk[i], n))              /* (an empty slot or past the end: nothing; after 2.8.3: it
                                                      * read the result the wrong way round: "PROG n" for an empty
                                                      * slot, no message for a preset loaded) */
                continue;
        } else {                                     /* (2.7.2) linear: bank 0 the sounds 0..127, bank 1 128..255 */
            n = bank * 128u + (r - 1u);
            if (preset_go_to(&trk[i], n))
                continue;
        }
        str_cpy(b, "T1 PROG ", sizeof b);
        b[1] = (char)('1' + i);
        fmt_int(b + 8, (int32_t)n);
        ui_message(b);
        ui.force = 1;
    }
}
UI_SMALL static void lista_troca(track_t *t, uint32_t n)        /* o som do lugar n da lista (com os favoritos) em t */
{
    uint32_t k, e = preset_at(n, &k);
    if (e == NENGINES) {
        if (t == TMAO) {                             /* (o projeto guarda só motor e preset do som da direita) */
            ui_message("MEUS SONS: SÓ NA ESQUERDA");
            return;
        }
        up_load_to(t, k);
        return;
    }
    if (e != t->eng_req)
        set_engine_of(t, e);
    apply_preset_to(t, k);
    ui.force = 1;
}
UI_SMALL static void lista_poe(track_t *t, uint32_t n)          /* .. e os efeitos que a pessoa mexeu ficam (fx_clean.c) */
{
#if FX_FICA
    int16_t fx[FXC_N];
    fxm_leva(t, fx, 1);
    lista_troca(t, n);
    fxm_leva(t, fx, 0);
#else
    lista_troca(t, n);
#endif
}
UI_SMALL static void preset_go(uint32_t n)                    /* load list index n into the selected track (o lado azul) */
{
    uint32_t b[FAV_N];
    if (is_drum(TSEL))
        return;                                      /* one GM kit: nothing to browse */
    fav_at = (int8_t)(n < fav_list(b) ? (int32_t)n : -1);
    lista_poe(TSOM, n);
}
UI_SMALL static int lista_nome_ok(uint32_t n)                /* há um som no lugar n da lista */
{
    uint32_t total;
    preset_pos(&total);
    return n < total;
}
UI_SMALL static void lista_nome(uint32_t n, char *b)          /* o nome do som do lugar n da lista, b com 13 */
{
    uint32_t k, e = preset_at(n, &k);
    if (e == NENGINES)
        up_name(k, b);
    else
        str_cpy(b, ENGINES[e]->presets[k % ENGINES[e]->npresets].name, 13);
}

/* ---- teclado dividido (SEL, página 3): KNOB 1 liga, KNOB 2 o som da esquerda, KNOB 3 o da direita, KNOB 4 a tecla. Mudar a divisão
 * solta as notas que soam (o soltar de cada uma iria para o outro lado); desligada, o som da direita para de vez */
#if BOARD_SMK37
#define SMK_MAO_VOLTA(l) ((l) ? smk_mao_volta() : (void)0)          /* (o som de um pad NOTA devolve o lugar) */
#else
#define SMK_MAO_VOLTA(l) ((void)0)
#endif
UI_SMALL static track_t *lado_trk(uint32_t lado) { SMK_MAO_VOLTA(lado); return lado ? TMAO : split_on && !is_drum(TSEL) ? &trk[mao_trk % NPART] : TSEL; }
static int8_t lado_fav[2] = {-1, -1};           /* (como fav_at: o favorito de onde veio o som de cada lado) */
UI_SMALL static uint32_t lado_pos(uint32_t lado)
{
    uint32_t b[FAV_N], total, nf = fav_list(b), cur = base_pos_de(lado_trk(lado), &total);
    int32_t f = lado_fav[lado & 1u];
    return f >= 0 && (uint32_t)f < nf && fav_igual(b[f], cur, lado_trk(lado)) ? (uint32_t)f : nf + cur;
}
UI_SMALL static void mao_solta(int cala)
{
    uint32_t i;
    fm1_irq_off();
    memset(mao_tem, 0, sizeof mao_tem);              /* (0.5: divisão nova, os lados anotados pelas teclas recomeçam) */
    trk_all_off(&trk[mao_trk % NPART]);              /* (e o som da direita junto) */
    for (i = 0; cala && i < NVOICE; i++)
        TMAO->v[i].active = TMAO->v[i].gate = TMAO->v[i].stage = 0;
    fm1_irq_on();
}
UI_SMALL static void mao_liga(int liga)
{
    if (is_drum(TSEL)) {
        ui_message("A BATERIA NÃO DIVIDE");
        return;
    }
    if (split_on && mao_trk != song.sel) {           /* (revisão: não tira a divisão de outra faixa sem ele pedir) */
        ui_message("OUTRA FAIXA ESTÁ DIVIDIDA");
        return;
    }
    SMK_MAO_VOLTA(1);
    mao_trk = song.sel;
    mao_solta(1);                                    /* (e a desta: o soltar de cada nota vai para o lado de agora) */
    split_on = (uint8_t)liga, mao_lado = (uint8_t)liga;
    maos_modo = 1;
}
UI_SMALL static void mao_onde(uint32_t k)
{
    mao_solta(0);
    split_key = (uint8_t)clamp((int32_t)k, 5, 22);
}
UI_SMALL static void lado_anda(uint32_t lado, int32_t d)
{
    uint32_t b[FAV_N], total, nf = fav_list(b), n = lado_pos(lado), k;
    mao_lado = (uint8_t)lado;
    if (is_drum(TSEL) || !d)
        return;
    if (split_on && mao_trk != song.sel) {           /* (revisão: mexia na faixa dividida sem mostrar) */
        ui_message("OUTRA FAIXA ESTÁ DIVIDIDA");
        return;
    }
    int32_t m = (int32_t)n, st = d > 0 ? 1 : -1;
    base_pos_de(lado_trk(lado), &total);
    do                                               /* (a direita pula MEUS SONS: o projeto guarda só motor e preset) */
        m += st;
    while (lado && m >= 0 && m < (int32_t)(total + nf) && preset_at((uint32_t)m, &k) == NENGINES);
    if (m < 0 || m >= (int32_t)(total + nf))
        return;
    lado_fav[lado & 1u] = (int8_t)((uint32_t)m < nf ? m : -1);
    lista_poe(lado_trk(lado), (uint32_t)m);
}

/* chuvaFM: a lista de sons não dá a volta: s sons para lá ou para cá de cur, parando nas pontas */
UI_SMALL static void preset_anda(uint32_t cur, int32_t s, uint32_t total)
{
    uint32_t to = (uint32_t)clamp((int32_t)cur + s, 0, (int32_t)total - 1);
    if (to != cur)
        preset_go(to);
}
/* PRESETS: o som seguinte da lista (com os favoritos no começo), em toda tela que troca o som; na bateria, o kit (chuvaFM 0.4) */
UI_SMALL static void presets_gira(int32_t s)
{
    uint32_t total, cur = preset_pos(&total);
    if (is_drum(TSEL))
        kit_gira(s);
    else
        preset_anda(cur, s, total);                  /* (chuvaFM: para nas pontas da lista) */
}
/* o grupo do lugar n da lista: 0 os favoritos, 1 + BK_* os de fábrica, depois os do usuário */
UI_SMALL static uint32_t preset_grupo_de(uint32_t n, uint32_t nf)
{
    return n < nf ? 0u : n - nf < NBANK ? 1u + BANK[n - nf].kind : 1u + BK_N;
}
/* o primeiro som do grupo seguinte (frente) ou do anterior; na ponta, fica */
UI_SMALL static void preset_grupo(int frente)
{
    uint32_t b[FAV_N], nf = fav_list(b), total, n = preset_pos(&total), g = preset_grupo_de(n, nf);
    if (frente) {
        while (n < total && preset_grupo_de(n, nf) == g)
            n++;
        if (n == total)
            return;
    } else {
        while (n && preset_grupo_de(n, nf) == g)
            n--;
        g = preset_grupo_de(n, nf);                  /* (no primeiro grupo: volta ao começo dele) */
        while (n && preset_grupo_de(n - 1u, nf) == g)
            n--;
    }
    preset_go(n);
}

/* HOME 2, SEL + ALGORITHM: outro motor, na ordem da lista: dentro do grupo, cada motor que faz sons dele uma vez (o primeiro som desse motor
 * ali); no fim do grupo, o seguinte. Assim o grupo do topo anda sempre da esquerda para a direita */
UI_SMALL static int motor_abre(uint32_t i)       /* o som i é o primeiro do seu motor no seu grupo? */
{
    uint32_t j;
    for (j = i; j && BANK[j - 1u].kind == BANK[i].kind; j--)
        if (BANK[j - 1u].e == BANK[i].e)
            return 0;
    return 1;
}
UI_SMALL static void preset_motor(int frente)
{
    uint32_t b[FAV_N], nf = fav_list(b), total, n = base_pos(&total), i;
    if (n >= NBANK)                              /* (nos seus sons: para a esquerda, o último motor da lista) */
        i = NBANK;
    else
        for (i = n; !motor_abre(i) || BANK[i].e != BANK[n].e; i--)
            ;
    do {
        if (frente ? ++i >= NBANK : !i--)
            return;
    } while (!motor_abre(i));
    preset_go(nf + i);
}

/* ---- os knobs da HOME 1 (menu KNOBS DA HOME): três conjuntos prontos e o PERSONALIZADO. KF: as funções, com o nome e o que fazem;
 * cl: de onde é id (a faixa, a página PX_*, a música, TOCAR: seq.c toc, ENERGIA); bat: a função que a substitui na bateria (KF_NADA: não
 * serve lá) */
enum { KC_T, KC_PX, KC_G, KC_TOC, KC_EN, KC_MAO, KC_EF, KC_FAV };
enum { KF_FORCA, KF_ACORDE, KF_REPETIR, KF_SUBIR, KF_FILTRO, KF_ECO, KF_SALA, KF_BRILHO, KF_SWING, KF_PASSOS, KF_GATE, KF_ENERGIA,
       KF_VOLUME, KF_LADO, KF_CORO, KF_SUJEIRA, KF_DESLIZA, KF_DEDILHA, KF_SOME, KF_TEMPO, KF_GERAL, KF_POEIRA, KF_TOQUE, KF_DEDT, KF_MAOS,
       KF_EFEITO, KF_FAV,
       KF_N,       /* (o número fica guardado no PERSONAL: função nova entra no fim) */
      
       KF_DOBRA = KF_N, KF_VBAT, KF_NADA };      /* (estas duas, só na bateria) */
static const struct { const char *nome, *diz; uint8_t cl, id, bat; } KF[] = {
    {"FORÇA", "SÓ NO SEU TOQUE", KC_TOC, TOC_FORCA, KF_FORCA},
    {"ACORDE", "UMA TECLA, VÁRIAS NOTAS", KC_TOC, TOC_ACORDE, KF_DOBRA},
    {"REPETIR", "SEGURE: A NOTA REPETE", KC_TOC, TOC_REPETE, KF_REPETIR},
    {"SUBIR", "SÓ NO SEU TOQUE", KC_TOC, TOC_SOBE, KF_FORCA},          /* (na bateria não há altura: a força) */
    {"FILTRO", "DA FAIXA", KC_T, P_TFLT, KF_FILTRO},
    {"ECO", "DA FAIXA", KC_PX, PX_ECO, KF_ECO},
    {"SALA", "DA FAIXA", KC_PX, PX_SALA, KF_SALA},
    {"ABRE", "CADA NOTA ABRE MAIS", KC_T, P_ED_FLT, KF_VBAT},
    {"SWING", "DA MÚSICA TODA", KC_G, G_SWING, KF_SWING},
    {"TAMANHO", "DA FAIXA", KC_T, P_SLEN, KF_PASSOS},
    {"GATE", "QUANTO DURA CADA NOTA", KC_T, P_SGATE, KF_VBAT},
    {"ENERGIA", "DA MÚSICA TODA", KC_EN, 0, KF_ENERGIA},
    {"VOLUME", "DA FAIXA INTEIRA", KC_T, P_LEVEL, KF_VBAT},
    {"LADO", "DA FAIXA", KC_T, P_PAN, KF_LADO},
    {"CORO", "DA FAIXA", KC_T, P_CHOR, KF_NADA},
    {"SUJEIRA", "DA FAIXA", KC_T, P_DIST, KF_NADA},
    {"DESLIZA", "UMA NOTA ESCORRE NA OUTRA", KC_T, P_GLIDE, KF_NADA},
    {"DEDILHA", "O ACORDE EM CASCATA", KC_T, P_STRUM, KF_NADA},
    {"SOME", "O FIM DE CADA NOTA", KC_T, P_REL, KF_NADA},
    {"TEMPO", "DA MÚSICA TODA", KC_G, G_BPM, KF_TEMPO},
    {"GERAL", "FILTRO DA MÚSICA TODA", KC_G, G_FILT, KF_GERAL},
    {"POEIRA", "CHIADO DE DISCO", KC_G, G_DUST, KF_POEIRA},
    {"VOL TOQUE", "SÓ NO SEU TOQUE", KC_TOC, TOC_VOL, KF_TOQUE},
    {"DEDILHA", "SÓ NO SEU TOQUE", KC_TOC, TOC_DED, KF_REPETIR},       /* (0.4: o acorde de TOCAR em cascata; na bateria, REPETIR) */
    {"MÃOS", "QUE SOM O TECLADO TOCA", KC_MAO, 0, KF_NADA},           /* (0.5, etapa 2b: ESQUERDA, AS DUAS, DIREITA, na faixa dividida) */
    {"EFEITO", "DA FAIXA", KC_EF, 0, KF_EFEITO},
    {"FAVORITO", "ESTE SOM", KC_FAV, 0, KF_REPETIR},
    {"DOBRA", "", KC_TOC, TOC_DOBRA, KF_DOBRA},
    {"VOLUME", "", KC_G, G_DRLVL, KF_VBAT},
};
_Static_assert(sizeof KF / sizeof KF[0] == KF_NADA, "uma linha por função");
enum { KJ_TOCAR, KJ_FAIXA, KJ_RITMO, KJ_MEU, KJ_N };
static const char *const KJ_NOME[KJ_N] = {"TOCAR", "FAIXA", "RITMO", "CUSTOM"};
static uint8_t knob_conj, knob_meu[4] = {KF_FORCA, KF_FILTRO, KF_ECO, KF_VOLUME};     /* guardados com os ajustes (side_fill) */
static uint8_t kp_on;                            /* a tela de escolher os do PERSONALIZADO (ui_input.c kp_input) */
static uint32_t kp_t;                            /* aberta desde (ms) */
UI_SMALL static void toc_zera(void)              /* TOCAR volta ao neutro */
{
    static const int16_t N[TOC_N] = TOC_NEUTRO;
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        memcpy(toc_f[i], N, sizeof N);
}
UI_SMALL static uint32_t kf_do_knob(uint32_t k)
{
    static const uint8_t TOCAR[4] = {KF_EFEITO, KF_ACORDE, KF_FAV, KF_VOLUME};
    k &= 3u;
    return !knob_conj ? TOCAR[k] : knob_conj < KJ_MEU ? knob_conj * 4u + k : knob_meu[k] % KF_N;
}
static const char *const N_TFORCA[] = {"FRACA", "LEVE", "NORMAL", "FORTE"};
static const char *const N_TREP[] = {"OFF", "1/4", "1/8", "1/16", "1/32"};
static const char *const N_TDOBRA[] = {"OFF", "2X", "3X", "4X"};
static const char *const N_ENERG[] = {"FUNDO", "DESCE", "NORMAL", "CRESCE", "MÁXIMO"};
static const char *const N_MAOS[] = {"ESQUERDA", "AS DUAS", "DIREITA"};
static const param_desc_t TOCD[TOC_N + 2u] = {
    {"FORCE", F_ENUM, 0, 3, 2, N_TFORCA, 0}, {"CHORD", F_ENUM, 0, 5, 0, N_CHORD, 0}, {"RPT", F_ENUM, 0, 4, 0, N_TREP, 0},
    {"UP", F_SEMI, -12, 12, 0, 0, 0}, {"MULT", F_ENUM, 0, 3, 0, N_TDOBRA, 0}, {"VOL", F_INT, 0, 100, 100, 0, 0}, {"STRUM", F_INT, 0, 60, 0, 0, 0}, {"ENERG", F_ENUM, 0, 4, 2, N_ENERG, 0}, {"HANDS", F_ENUM, 0, 2, 1, N_MAOS, 0}};
#include "efeito_home.c"
/* o knob k da HOME 1 na faixa escolhida: o ajuste, onde está o valor e a função em *f. 0: não serve na bateria */
static int16_t en_v;
UI_SMALL static const param_desc_t *home_param(uint32_t k, int16_t **vp, uint32_t *f)
{
    uint32_t q = *f = kf_do_knob(k), id;
    if (is_drum(TSEL))
        q = KF[q].bat;
    if (q == KF_NADA)
        return 0;
    *f = q;
    id = KF[q].id;
    switch (KF[q].cl) {
    case KC_PX:
        return px_desc(TSEL, id, vp);
    case KC_G:
        *vp = &song.g[id];
        return &GP[id];
    case KC_TOC:
        *vp = &toc[id];
        return &TOCD[id];
    case KC_EN:
        en_v = (int16_t)(energia + 2);
        *vp = &en_v;
        return &TOCD[TOC_N];
    case KC_EF:
        *vp = &en_v;
        return eh_le(&en_v);
    case KC_FAV:
        en_v = (int16_t)fav_has(fav_key());
        *vp = &en_v;
        return &EF_FAV;
    case KC_MAO:
        *vp = &maos_modo;
        return &TOCD[TOC_N + 1u];
    default:
        *vp = &TSEL->p[id];
        return &TP[id];
    }
}

static uint32_t trk_t;                           /* quando a faixa escolhida mudou, e se o aviso ainda corre */
static uint8_t trk_aviso;
/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
UI_SMALL static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    song.sel = (uint8_t)i;
    trk_t = fm1_ms, trk_aviso = 1;                   /* (a tela avisa qual é: telas_estudio.c es_aviso) */
    rec_follow(i);                                   /* LIVE: recording follows the selected track */
    ui.entry_open = 0;
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
}

