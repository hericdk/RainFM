/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI input: LEDs, knobs and buttons, the layers (ui_layers.c), holds, SEQ step entry, panel setup. */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
#if !BOARD_SMK37                                    /* (as do SMK-37: smk37_ui.c) */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

UI_SMALL static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

UI_SMALL static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}
#endif

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_HOME, B_HOME};   /* button of each page family (TRACKS: HOME) */

UI_SMALL static uint32_t cur_fam(void) { return ui.home ? FAM_HOME : cur_page()->fam; }
UI_SMALL static uint32_t cur_btn(void)                      /* the button of the screen shown */
{
    return FAM_BTN[cur_fam()];
}

/* PLAY flashes on every beat, as heard (the sound leaves ~9 ms after it is rendered) */
UI_SMALL static int play_led(void)
{
    uint32_t p = clk_pos, lat = HALF_FRAMES * 3u / 2u * (uint32_t)song.g[G_BPM];
    if (!song.playing)
        return 0;
    p = p >= lat ? p - lat : p + BEAT_U - lat;
    return p < BEAT_U / 4u;
}

/* the keys' lights: what the layer held does, else the keys down and the drum hits */
/* what sounds on track t, as keys: the drum hits (each lights its key a few frames) or, on a synth
 * track, the voices still held, mapped back through the keyboard (octave, scale, chords; by
 * @renebohne, PR #11). Shown at once with menu NOTES on, on every screen and layer (keys_notes_dim) */
UI_SMALL static uint32_t keys_sounding(const track_t *t)
{
    uint32_t i, m = 0;
    if (is_drum(t)) {
        for (i = 0; i < DRUM_LANES; i++)
            if (pad_lit[i])
                m |= 1u << key_of_white(i);
        return m;
    }
#if TECLAS_ACESAS
    for (i = 0; i < NVOICE * (mao_aqui() ? 2u : 1u); i++) {                     /* (faixa dividida: as da mão direita também) */
        const voice_t *v = i < NVOICE ? &t->v[i] : &TMAO->v[i - NVOICE];
        if (v->active && v->gate && v->stage <= 2)
            m |= 1u << tecla_da(v->note);
    }
#else
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &t->v[i];
        if (v->active && v->gate && v->stage <= 2) {
            uint32_t k, note = v->note;
            for (k = 0; k < 27u; k++)
                if (kb_map(t, k) == note)
                    m |= 1u << k;
        }
    }
#endif
    if (t == TSEL)                                 /* + the notes just started, a few frames (pads_tick) */
        for (i = 0; i < 27u; i++)
            if (key_lit[i])
                m |= 1u << i;
    return m;
}

UI_SMALL static uint32_t scale_keys(uint32_t root_only)   /* SEL: the keys in the scale (or its roots only) */
{
    uint32_t i, m = 0, root = (uint32_t)trk[0].p[P_ROOT] % 12u, mask = SCALE_MASK[clamp(trk[0].p[P_SCALE], 0, NSCALES - 1)];
    for (i = 0; i < 27u; i++) {
        uint32_t d = (53u + i - root + 120u) % 12u;
        if ((mask >> d) & 1u && (!root_only || !d))
            m |= 1u << i;
    }
    return m;
}

UI_SMALL static uint32_t erase_lanes(const track_t *t)   /* EDIT erase, drum track: the sounds the pattern holds */
{
    uint32_t i, m = 0;
    if (is_drum(t))
        for (i = 0; i < trk_len(t); i++) {
            uint32_t l, d = dstep_mask(&t->dstep[i]);
            for (l = 0; d; l++, d >>= 1)
                if (d & 1u)
                    m |= 1u << key_of_white(l);
        }
    return m;
}

/* o arpejo toca: as teclas seguras ficam fracas (keys_guide), e forte só a do passo que soa */
UI_SMALL static int teclas_arp(void) { return TECLAS_ACESAS && !is_drum(TSEL) && TSEL->p[P_AMODE] && ui.layer == LY_PLAY; }
UI_SMALL static uint32_t keys_lit(void)
{
    uint32_t m = 0, i, blink = (fm1_ms / 125u) & 1u;
    track_t *t = TSEL;
    switch (ui.layer) {
    case LY_FX:
        return punch_req >= 0 ? 1u << punch_key_of_fx((uint32_t)punch_req) : 0u;
    case LY_STEP: {                                /* the steps that play; the playhead blinks */
        uint32_t len = trk_len(t);
        for (i = 0; i < 16u; i++) {
            uint32_t idx = ui.step_page * 16u + i, on;
            if (idx >= len)
                continue;
            on = is_drum(t) ? dstep_has(&t->dstep[idx], pen_lane) : step_on(&t->step[idx]);
            if (song.playing && idx == t->seq_idx)
                on = !on || blink;
            if (on)
                m |= 1u << key_of_white(i);
        }
        if (is_drum(t))
            m |= 1u << drum_black_key(pen_lane);       /* (2.7.1) the black key of the sound the steps are for */
        return m | fm1_in.notes;
    }
    case LY_SCALE:                                 /* the keys in the scale; the root blinks */
        if (lights_notes)                          /* NOTES: the scale goes dim (keys_notes_dim), what sounds lit */
            return (blink ? scale_keys(1) : 0u) | keys_sounding(t) | fm1_in.notes;
        return scale_keys(0) & ~(blink ? 0u : scale_keys(1));
    case LY_MIX:                                   /* tracks heard: 1..4; soloed: 5..8; a fill: 9, armed / on: 10; tap: the beat */
        for (i = 0; i < 4u; i++) {
            if (!trk_silent(&trk[i]))
                m |= 1u << key_of_white(i);
            if ((song.solo >> i) & 1u)
                m |= 1u << key_of_white(4u + i);
        }
        if (fill_now)
            m |= 1u << key_of_white(8);
        if (fill_arm || fill_bar_on)
            m |= 1u << key_of_white(9);
        if (play_led())
            m |= 1u << key_of_white(15);
        return m;
    case LY_ERASE:                                 /* the sounds the pattern holds (NOTES: dim, the hits lit) */
        return (lights_notes ? 0u : erase_lanes(t)) | fm1_in.notes | (lights_notes ? keys_sounding(t) : 0u);
    default:                                       /* playing, ARP roll, SAVE song, every page and the menu */
        break;
    }
    if (kb_grid) {                                 /* the DRUMS grid page: the sound's steps of this page */
        uint32_t len = trk_len(TDRUM), b0 = drum_cursor / 16u * 16u;
        for (i = 0; i < 16u; i++) {
            uint32_t idx = b0 + i, on;
            if (idx >= len)
                continue;
            on = dstep_has(&TDRUM->dstep[idx], drum_lane);
            if (song.playing && idx == TDRUM->seq_idx)
                on = !on || blink;
            if (on)
                m |= 1u << key_of_white(i);
        }
        return m | fm1_in.notes | 1u << drum_black_key(drum_lane);   /* (2.7.1) its sound's black key */
    }
#if TECLAS_ACESAS                                  /* o que soa na faixa escolhida acende a tecla (com SAVE segurado, só com MENU > NOTAS: as teclas são as partes) */
    m = teclas_arp() ? 0u : fm1_in.notes;
    if (is_drum(t) || lights_notes || ui.layer != LY_SONG)
        m |= keys_sounding(t);
#else
    m = fm1_in.notes;
    if (is_drum(t) || lights_notes)                /* the drum track: each hit lights its key; NOTES: the synths too */
        m |= keys_sounding(t);
#endif
    return m;
}

/* menu NOTES, on the layers whose keys are tiles (FX effects, SEQ steps, GLO mute / solo): what
 * sounds glows dimly under the tiles, which keep their full light. SEL (the scale) and EDIT on the
 * drum track (the sounds of the pattern): those glow, and what sounds is lit (keys_lit) */
UI_SMALL static uint32_t keys_notes_dim(void)
{
    if (!lights_notes)
        return 0u;
    switch (ui.layer) {
    case LY_FX:
    case LY_STEP:
    case LY_MIX:
        return keys_sounding(TSEL);
    case LY_SCALE:
        return scale_keys(0);
    case LY_ERASE:
        return erase_lanes(TSEL);
    default:
        return 0u;
    }
}

/* the keys' landmarks, dim: the first key of each row of the 4 x 4 grid on screen (white keys
 * 1, 5, 9, 13) while a layer is held, and on the drum track (its 16 sounds, 4 x 4 as on KIT) */
UI_SMALL static uint32_t keys_guide(void)
{
    if (ui.layer == LY_PLAY && !is_drum(TSEL))
        return teclas_arp() ? fm1_in.notes : abc_ligado(TSEL) ? 0x104111u : 0u;           /* a FALA no ABC: as vogais, A E I O U */
    return 1u << key_of_white(0) | 1u << key_of_white(4) | 1u << key_of_white(8) | 1u << key_of_white(12);
}

/* the keys the backlight lights (menu KEYS): the Cs, every white key, or every key; bit k = key k (0 = F3) */
UI_SMALL static uint32_t lights_keys_mask(void)
{
    uint32_t k, m = 0;
    if (!lights_lvl || !lights_keys)
        return 0u;
    for (k = 0; k < 27u; k++) {
        uint32_t pc = (53u + k) % 12u;             /* key 0 = F3 (53) */
        if (lights_keys == KEYS_ALL || (lights_keys == KEYS_C ? pc == 0u : ((0xAB5u >> pc) & 1u) != 0u))   /* 0xAB5: C D E F G A B */
            m |= 1u << k;
    }
    return m;
}

UI_SMALL __attribute__((noinline)) static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, dl[FM1_NCOL] = {0}, bl[FM1_NCOL] = {0};
    uint32_t k, c, keys, guide, back;
    static uint8_t ready;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    led_put(nl, panel.btn[ui.layer != LY_PLAY ? LAYER_BTN[ui.layer] : cur_btn()],
            ly_lock == LY_PLAY || ((fm1_ms / 300u) & 1u) != 0u || (fm1_in.buttons & ly_bit[ly_lock % LY_COUNT]) != 0u);   /* locked: blinks */
    led_put(nl, panel.btn[B_PLAY], play_led() || (song.playing && !song.rec && ft_on) ||
                                      (ci_on && ci_u % BEAT_U < BEAT_U / 4u));   /* (the count-in's beats) */
    led_put(nl, panel.btn[B_REC], song.rec != 0u || ft_on || (rec_wait && ((fm1_ms / 125u) & 1u)) ||
                                     (ui.hold_kind == 1u && ((fm1_ms / 60u) & 1u)));   /* blinks: armed; fast: clearing */
    if (ui.layer == LY_FX) {                       /* FX: OCT- / OCT+ lit while REV / ECHO THROW (2.6) */
        led_put(nl, panel.btn[B_OCTDN], ((thr_req | thr_ed) & 1u) != 0u);
        led_put(nl, panel.btn[B_OCTUP], ((thr_req | thr_ed) & 2u) != 0u);
    } else if (is_drum(TSEL)) {                    /* the drum track: OCT- / OCT+ lit while ghost / hard */
        led_put(nl, panel.btn[B_OCTDN], (fm1_in.buttons & dyn_bit[0]) != 0u);
        led_put(nl, panel.btn[B_OCTUP], (fm1_in.buttons & dyn_bit[1]) != 0u);
    } else {
        int32_t o = criador_aberto() ? tc_oit() : song.octave;
        led_put(nl, panel.btn[B_OCTDN], o < 0);
        led_put(nl, panel.btn[B_OCTUP], o > 0);
    }
    keys = keys_lit();
    guide = (keys_guide() | keys_notes_dim()) & ~keys;
    back = lights_keys_mask() & ~keys & ~guide;
#if !BOARD_SMK37                                    /* (as teclas do SMK-37 não têm luz: vai para os pads) */
    for (k = 0; k < 27u; k++) {
        led_put(nl, 14u + k, (int)((keys >> k) & 1u));
        led_put(dl, 14u + k, (int)((guide >> k) & 1u));
        led_put(bl, 14u + k, (int)((back >> k) & 1u));
    }
#endif
    if (lights_lvl)                                /* menu LIGHTS: every button glows, the lit ones stay full */
        for (k = 0; k < NB; k++)
            led_put(bl, panel.btn[k], 1);
#if BOARD_SMK37
    (void)c, (void)dl, (void)back;
    smk_leds(nl, keys, guide);
#else
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led[c] = nl[c];
        fm1_led_dim[c] = dl[c];
        fm1_led_bg[c] = (uint8_t)(bl[c] & ~nl[c]);
    }
    fm1_led_bg_ns = LIGHTS_NS[lights_lvl % LIGHTS_N];
#endif
}

/* ---------------------------------------------------------- input --- */
/* O giro dos knobs (RainFM): nos números que passam de 50, devagar anda de 1 em 1, médio de 2 em 2 e rápido
 * de 3 em 3. A medida é do Sloop 2.7, after JIANT FM by juanjiant-bit (github.com/juanjiant-bit/JIANT, GPL-3.0, its
 * ui_input.c accel, #52): the speed is the time per detent. Only the longer of this read's and the previous read's time
 * counts, and only while the turn goes on in one direction (both under ACC_GAP ms): a slow turn, the first two detents of a
 * turn, a single quick detent and a reversal are one value a detent, so turning back to correct never jumps. Ranges of 50
 * values or fewer, and lists of names (callers pass 0), never accelerate. MENU > SCREEN > KNOB ACCEL OFF: one value a
 * detent everywhere.
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 its ms per detent (127 slow) */
#define ACC_GAP 60u
#define ACC_MEDIO 45u                                    /* ms por clique: abaixo disto, 2 */
#define ACC_RAPIDO 24u                                   /* e disto, 3 */
UI_SMALL static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if (knob_accel_off || range <= 50 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP)
        i = 127u;                                       /* a new turn, or reversed */
    else if (pi < ACC_GAP) {
        a = i > pi ? i : pi;
        m = a < ACC_RAPIDO ? 3u : a < ACC_MEDIO ? 2u : 1u;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}

/* HOME 1, a principal: os quatro knobs que o menu KNOBS DA HOME escolheu (ui.c KF) */
UI_SMALL __attribute__((noinline)) static void tracks_edit(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    uint32_t f, id;
    const param_desc_t *d = home_param(slot, &vp, &f);
    int32_t v;
    if (!d) {
        ui_message("SÓ NAS FAIXAS 1 A 3");
        return;
    }
    if (f == KF_EFEITO) {
        eh_gira(steps);
        return;
    }
    if (f == KF_FAV) {
        fav_toggle(steps > 0);
        return;
    }
    if (f == KF_MAOS && !mao_aqui()) {                    /* (0.5, etapa 2b) MÃOS só age na faixa dividida */
        ui_message(split_on ? "OUTRA FAIXA ESTÁ DIVIDIDA" : NO_SMK("DIVIDA EM GLO 3", "DIVIDA EM GLOBE 3"));
        return;
    }
    id = KF[f].id;
    v = clamp(*vp + accel(EN_K1 + slot, steps, d->names ? 0 : d->max - d->min), d->min, d->max);
    if (KF[f].cl == KC_EN)
        energia = (int8_t)(v - 2);
    else
        *vp = (int16_t)v;
    if (f == KF_MAOS && v != 1)
        mao_lado = (uint8_t)(v >> 1);                     /* (o nome grande da HOME e PRESETS: o som que o teclado toca) */
    if (f == KF_DEDT && v && !toc[TOC_ACORDE])
        ui_message("PRECISA DE ACORDE");
    if (f == KF_ACORDE && v && (TSEL->p[P_VOICE] != V_POLY || TSEL->p[P_CHORD])) {
        ui_message(TSEL->p[P_CHORD] ? "A FAIXA JÁ TEM ACORDE" : "SOM DE UMA NOTA SÓ");
        ui_dica = TSEL->p[P_CHORD] ? NO_SMK("SEL, KNOB 4", "SCALE, K4") : NO_SMK("SEL, VOZES: PONHA VÁRIAS", "SCALE, VOZES: PONHA VÁRIAS");
        ui.msg_t = 150;
    }
    id = f == KF_ECO ? P_DLY : f == KF_SALA ? P_REV : KF[f].cl == KC_T ? id : P_COUNT;
    if (!is_drum(TSEL) && id < P_COUNT) {
        if (p_lockable(id))
            ui.lock_par = (uint8_t)id;
    }
}
/* PERSONALIZADO: KNOB 1 a 4 giram a lista de funções de cada um; HOME sai. Os primeiros instantes não contam: é o knob do menu ainda
 * girando */
#define KP_QUIETO 500u
UI_SMALL static void kp_abre(void)
{
    kp_on = 1;
    kp_t = fm1_ms;
    ui.hot_t = 0;
    ui.force = 1;
}
UI_SMALL static void knob_muda(void)                    /* guardar com os ajustes, quando der; TOCAR não fica ligado escondido */
{
    toc_zera();
    fav_dirty = 1;
    settings_later = 1;
}
static void enc_drop(void);
UI_SMALL static void kp_input(uint32_t pressed)
{
    uint32_t k;
    int32_t s;
    if (pressed >> panel.btn[B_PLAY] & 1u)
        toca_ou_para();
    for (k = 0; k < 4u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0 && fm1_ms - kp_t > KP_QUIETO) {
            s = clamp(knob_meu[k] % KF_N + s, 0, KF_N - 1);
            if (s != knob_meu[k])
                knob_muda();
            knob_meu[k] = (uint8_t)s;
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    enc_drop();
}

/* (2.7.2) NOTES: one undo per note edited (its pitch, length, force: EDIT + OCT- brings them back) */
UI_SMALL static void note_mark(void)
{
    static uint32_t sess, at = 0xFFFFu;
    uint32_t here = ui.cursor | (uint32_t)song.sel << 8;
    if (here != at || !undo.valid || undo.undone || undo.sess != sess) {
        sess = (undo_sess += 4u) | 3u;
        at = here;
    }
    undo_mark(TSEL, sess);
}
UI_SMALL static int on_notes_page(void)
{
    return !ui.home && song.seq_mode && cur_page()->scope == SC_STEP && !is_drum(TSEL);
}
/* the note's sheet (OCT+ held): KNOB 1 the row, KNOB 2 its value (MOVE: a step a detent); OCT+ acts (SLIDE on / off,
 * COPY: just after it, then MOVE moves the copy; DELETE), OCT- closes */
UI_SMALL static void note_sheet_knob(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t row = ui.sheet - 1u;
    if (slot == 0u) {
        ui.sheet = (uint8_t)(1 + clamp((int32_t)row + steps, 0, 5));
        ui.sheet_last = (uint8_t)(ui.sheet - 1u);          /* (2.8.1) reopen on this row next time */
        return;
    }
    if (slot != 1u)
        return;
    note_mark();
    switch (row) {
    case 0:
        st->flags = (uint8_t)(steps > 0 ? st->flags | SF_SLIDE : st->flags & ~SF_SLIDE);
        break;
    case 1:
        t->micro[ui.cursor] = (int8_t)clamp(t->micro[ui.cursor] + steps, MICRO_MIN, MICRO_MAX);
        break;
    case 2:
        step_fill_set(t, ui.cursor, (uint32_t)clamp((int32_t)step_fill(t, ui.cursor) % 3 + (steps > 0 ? 1 : -1), 0, 2));
        break;
    case 3: {
        int32_t n = steps;
        while (n) {
            int32_t to = note_shift(t, ui.cursor, n, 0), k = ui.note_k;
            if (to < 0) {
                ui_message(step_on(st) ? "SEM ESPAÇO" : "SEM NOTA");
                break;
            }
            cursor_set(to);
            ui.note_k = (uint8_t)k;
            n += n > 0 ? -1 : 1;
        }
        break;
    }
    default:
        break;
    }
    sync_reload = 1;
}
UI_SMALL static void note_sheet_do(void)               /* OCT+ tapped in the sheet */
{
    track_t *t = TSEL;
    uint32_t row = ui.sheet - 1u;
    note_mark();
    if (row == 0u) {
        t->step[ui.cursor].flags ^= SF_SLIDE;
    } else if (row == 4u) {
        int32_t to = note_shift(t, ui.cursor, 1, 1), k = ui.note_k;
        if (to < 0) {
            ui_message(step_on(&t->step[ui.cursor]) ? "SEM ESPAÇO" : "SEM NOTA");
            return;
        }
        cursor_set(to);
        ui.note_k = (uint8_t)k;
        ui.sheet = 4;                                     /* (MOVE: KNOB 2 moves the copy) */
        ui_message("COPIADO");
    } else if (row == 5u) {
        note_del(t, ui.cursor, ui.note_k);
        cursor_fix();
        ui.sheet = 0;
        ui_message("NOTA APAGADA");
    }
    sync_reload = 1;
}
/* the NOTES page's knobs (SEQ > NOTES, synth tracks; the drum track has its grid) */
UI_SMALL static void step_edit(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t k = ui.note_k;
    if (is_drum(t))
        return;
    if (ui.sheet) {
        note_sheet_knob(slot, steps);
        return;
    }
    if (slot > 1u && !step_on(st)) {                      /* chuvaFM: TAMANHO e FORÇA num passo vazio (o cursor, depois de tocar): a nota antes dele */
        int32_t i = ui.cursor;
        while (i >= 0 && !step_on(&t->step[i]))
            i--;
        if (i < 0) {
            ui_message("SEM NOTA ANTES DAQUI");
            return;
        }
        cursor_set(i);
        st = &t->step[i], k = 0;
    }
    switch (slot) {
    case 0:                                               /* NOTE: the notes, a chord's one by one, and the empty steps */
        for (; steps > 0; steps--)
            note_walk(1);
        for (; steps < 0; steps++)
            note_walk(-1);
        break;
    case 1:                                               /* PITCH: the note's; an empty step gets your last note */
        note_mark();
        if (!step_on(st)) {
            memset(st, 0, sizeof *st);
            st->note[0] = last_note;
            st->n = 1;
            st->time = ST_NOTE;
            ui.note_k = 0;
            break;
        }
        st->note[k] = (uint8_t)clamp(st->note[k] + steps, 1, 127);
        st->flags &= (uint8_t)~SF_CONT(k);               /* (2.7: a new pitch starts here, not held over from before) */
        last_note = st->note[k];
        break;
    case 2:                                               /* LEN: the note and the TIEs after it (2.6: ui.c note_set_len) */
        if (step_on(st)) {
            uint32_t was = note_span(t, ui.cursor), n;   /* (2.8.3: under later notes too, POLY) */
            note_mark();
            fm1_irq_off();
            n = note_span_set(t, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            fm1_irq_on();
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n >= (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP) ? "FIM DO PADRÃO"
                           : span_why == 2u ? "A PRÓXIMA NOTA CORTA AQUI" : span_why == 1u ? "CHEIO: 4 NOTAS" : "HÁ NOTA À FRENTE");
        }
        break;
    default:                                              /* FORCE: GHOST SOFT NORM HARD, ACC (the step's accent) */
        if (step_on(st)) {
            note_mark();
            note_force_set(st, k, (uint32_t)clamp((int32_t)note_force(st, k) + (steps > 0 ? 1 : -1), 0, 4));
        }
        break;
    }
}

/* a new project: every track empty, the default sounds, 90 BPM (TOOLS > NEW) */
UI_SMALL static void project_new(void)
{
    uint32_t i;
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        undo_mark(t, (undo_sess += 4u) | 3u);
        fm1_irq_off();
        if (i < NPART)
            sound_change(t);                            /* (2.6: what sounds fades out with its own sound) */
        track_defaults(t);
        if (i < NPART) {
            set_engine_of(t, TRK_DEF[i][0]);
            apply_preset_to(t, TRK_DEF[i][1]);
        }
        fm1_irq_on();
    }
#ifdef FELUCCA_CRIADOR
    cri_estado.pronta = 0;                              /* (o criador não segue a música que saiu) */
#endif
    toc_zera();
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    memset(drum_tune, 0, sizeof drum_tune);             /* (2.7) every drum sound as the kit has it */
    memset(drum_dec, 0, sizeof drum_dec);
    drum_mute = 0;                                      /* (2.6: the live mutes) */
    memset(arp_load, 0, sizeof arp_load);
    split_on = 0;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_DRCH && i != G_SYNC && i != G_MIDI && i != G_ROUTE && (i < G_CH1 || i > G_CHOTH) &&
            i != G_BEND && i != G_FXCH && i != G_DRMAP && i != G_RMCH && i != G_CLKOUT && i != G_FXFADE)                                                                     /* (the
                                                                 * FM-1's settings: GLO > MIDI 2.6) */
            song.g[i] = GP[i].def;
    song.solo = 0;
    song.octave = 0;
    sync_reload = 1;
    ui.force = 1;
}

/* (0.5, etapa 9b) o KNOB 1 da VCO, de v0 para v; devolve onde ele fica. O ENSEMBLE pula P+N e NOIS (o som virava chiado); o
 * NZ METAL e o WURLI param antes do fim (dali em diante somem ou caem), a corda dedilhada começa em 12; e o nível anda junto (fx_clean.c knob1_nivel) */
UI_SMALL __attribute__((noinline)) static int32_t knob1_ajusta(uint32_t id, int32_t v, int32_t v0)
{
    track_t *t = TSOM;
    uint32_t e = t->eng_req;
    if (id != knob1_de(t))
        return v;
    if (e == 6u && t->preset == 9u && (v == 7 || v == 8))
        v = v > v0 ? 9 : 6;
    if (e == ENGI_NOISE && t->preset == 3u && v > 64)
        v = 64;
    if (e == 1u && t->preset == 2u && v > 111)
        v = 111;
    if (e == ENGI_PHYS && t->p[P_E0] == 1 && id == P_E4 && v < 12)          /* (ONDE na ponta da corda: até 11 dB abaixo) */
        v = 12;
    knob1_nivel(t, v);
    return v;
}
UI_SMALL __attribute__((noinline)) static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    uint32_t id = px_lado(pg, pg->id[slot]);
    int32_t v;
    if (is_drum(TSEL) && !page_for_drum(pg))
        return;                                           /* "DRUM TRACK": nothing to edit here */
    if (pg->scope == SC_STEP) {
        step_edit(slot, steps);
        return;
    }
    if (pg->scope == SC_TRK) {
        tracks_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* HOME 2. KNOB 1: FILTRO, KNOB 2: SALA, KNOB 3: FAVORITO, KNOB 4: o volume.
                                                           * Grupo: SELECT, ou SEL + PRESETS; motor: SEL + ALGORITHM (h2_gesto) */
        tracks_edit(slot, steps);                         /* (os mesmos da HOME 1) */
        return;
    }
    if (pg->graph == GR_USER) {                           /* KNOB 1 slot; LOAD / ERASE / SAVE: GO buttons */
        static const char *const UP_GO[3] = {"ABRIR", "APAGAR", "GUARDAR"};
        if (slot == 0u) {
            ui.uslot = (uint8_t)clamp((int32_t)ui.uslot + steps, 0, UP_SLOTS - 1);
            ui.arm = 0;
            return;
        }
        if (slot < 3u && !up_used(ui.uslot)) {            /* (0.5) ABRIR e APAGAR numa gaveta sem som: diz logo, sem pedir de novo */
            ui_message("GAVETA VAZIA");
            return;
        }
        if (steps <= 0) {
            ui_message("GIRE PARA A DIREITA");
            return;
        }
        if (ui.arm != 0xE0u + slot) {                     /* one detent arms, a second one within ~1.5 s acts */
            ui.arm = (uint8_t)(0xE0u + slot);
            ui.arm_t = 90;
            ui_say("GIRE DE NOVO: ", UP_GO[slot - 1u]);
            return;
        }
        ui.arm = 0;
        up_ui(slot - 1u, ui.uslot);
        return;
    }
    if (pg->graph == GR_SLOTS && slot == 1u) {           /* 2.6: KNOB 2 ERASE, a GO button (the slot KNOB 1 picks) */
        if (steps <= 0)
            return;
        if (ui.arm != 0xE8u) {                            /* one detent arms, a second one within ~1.5 s acts */
            ui.arm = 0xE8u;
            ui.arm_t = 90;
            ui_say("DE NOVO: ", "APAGAR");
            return;
        }
        ui.arm = 0;
        project_erase((uint32_t)song.g[G_SLOT] - 1u);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min)
        return;
    v = d->names == ESYNC_NAMES || d->names == N_IBITS || d->names == N_IRATE ? names_turn(d, *vp, steps)   /* (a name a detent) */
                                    : clamp(*vp + accel(EN_K1 + slot, steps, d->names ? 0 : d->max - d->min), d->min, d->max);
    if (d == &VOZ_D[1]) {                                 /* LETRA: TECLA, ABC (o 71), e as sílabas prontas */
        if (*vp > FALA_ABC)                               /* (a criação CANTAR: os jeitos dela; na FALA não aparecem) */
            v = clamp(*vp + steps, FALA_CANTO, 127);
        else {
            v = *vp == FALA_ABC ? 1 : *vp + (*vp > 0);
            v = clamp(v + accel(EN_K1 + slot, steps, FALA_ABC), 0, FALA_ABC);
            v = v == 1 ? FALA_ABC : v - (v > 0);
        }
    }
    if (d->names == N_CD_INST)                            /* (0.5) os violões: NYLON, STEEL e MINI, o tipo 7 */
        v = clamp((*vp > 2 ? 2 : *vp) + steps, 0, 2), v = v > 1 ? 7 : v;
    if (pg->scope == SC_ENGINE)
        v = knob1_ajusta(id, v, *vp);
    if (pg->scope == SC_TRACK && (id == PX_QGRADE || id == PX_QFORCA)) {
        tempo_gira(id == PX_QFORCA, v - *vp);
        return;
    }
    if (pg->scope == SC_TRACK && id >= PX_AMODO && id < PX_N) {
        px_poe(TSEL, id, v);                              /* chuvaFM: um knob que mexe em mais de um parâmetro (params.c) */
        return;
    }
    *vp = (int16_t)v;
    if (id == P_VLEAD && pg->scope == SC_TRACK && !TSEL->p[P_CHORD])
        ui_message("PRECISA DE ACORDE");                  /* (0.5: SUAVE só age com o ACORDE ligado, na página TOM) */
    if (pg->scope != SC_GLOBAL && p_lockable(id))
        ui.lock_par = (uint8_t)id;                        /* the SEQ layer's lock parameter: the last one touched */
    if (!v)
        return;
    if (pg->scope == SC_GLOBAL && (id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND || id == G_NEWPRJ) &&
        ui.arm != id) {                                   /* one detent arms, a second one within ~1.5 s acts */
        *vp = 0;
        ui.arm = (uint8_t)id;
        ui.arm_t = 90;
        ui_say("DE NOVO: ", PT[ui.page][1u + slot] ? PT[ui.page][1u + slot] : d->label);
        return;
    }
    ui.arm = 0;
    if (pg->scope != SC_GLOBAL)
        return;
    switch (id) {                                         /* GO buttons: act, then back to 0 */
    case G_LOAD:
        *vp = 0;
        project_load((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_SAVE:
        *vp = 0;
        project_save((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_CLRSEQ:
        *vp = 0;
        undo_mark(TSEL, (undo_sess += 4u) | 3u);
        fm1_irq_off();
        track_defaults_steps(TSEL);
        fm1_irq_on();
        ui_message("FAIXA LIMPA");
        break;
    case G_INITSND:
        *vp = 0;
        set_engine(TSEL->eng_req);                              /* engine defaults + its first preset */
        ui_message("SOM ZERADO");
        ui.force = 1;
        break;
    case G_NEWPRJ:
        *vp = 0;
#if FELUCCA_ARRANGER
        if (song.playing && arrangement_enabled) {      /* (the song's stop would bring the old loop back) */
            ui_message("PARE A MÚSICA ANTES");
            break;
        }
#endif
        project_new();
        ui_message("NOVO (A A D FICAM)");
        break;
    default:
        break;
    }
}

/* SLOOP 2.6: the STEP page's entry from a MIDI keyboard, as from the keys (seq_entry): the notes played together on the
 * selected track (the one its channel plays: GLO > MIDI) become the cursor step, as they sounded (no chord built: the
 * keyboard plays the notes it sends); letting them all go moves on. Called every frame (the queue is read even off the
 * page). Stopped, a note for another track says which one it plays: the STEP page writes the selected one. Returns
 * whether notes of the entry are still held */
static uint32_t mi_held[4];
static uint8_t mi_ok;                                     /* the last frame reached the STEP page's entry (seq_entry: no
                                                         * layer, hold, menu, SONG or DRUMS page in the way) */
UI_SMALL static uint32_t midi_held(void) { return mi_held[0] | mi_held[1] | mi_held[2] | mi_held[3]; }
UI_SMALL __attribute__((noinline)) static void midi_entry(void)                              /* (top of ui_input: every frame) */
{
    {   /* (2.8.3) recording on a MONO / LEGATO sound, a key over a held one: it replaces it. Said once a session */
        static uint8_t mono_said;
        if (mono_hint && !mono_said) {
            mono_said = 1;
            ui_message("UMA NOTA: MUDE VOZES");
        }
        mono_hint = 0;
    }
    track_t *t = TSEL;
    int on_page = mi_ok && song.seq_mode && cur_page()->scope == SC_STEP && !is_drum(t) && !song.rec && !rec_wait && !ft_on;
    int rec_arm = song.rec || rec_wait || ft_on;          /* (2.6) recording, armed or a free take: on which track */
    uint32_t rec_trk = ft_on ? ft_trk % NTRK : song.sel % NTRK;
    static uint8_t rh_st, rh_trk;                         /* its hint: 0 off, 1 not said yet, 2 said (or not needed) */
    if (!rec_arm)
        rh_st = 0;
    else if (!rh_st || rh_trk != rec_trk)
        rh_st = 1, rh_trk = (uint8_t)rec_trk;
    mi_ok = 0;
    if (step_in_lost) {                                   /* (the queue overflowed: what is in it and what is held are
                                                         * unknown: all dropped) */
        step_in_lost = 0;
        step_in_r = step_in_w;
        mi_held[0] = mi_held[1] = mi_held[2] = mi_held[3] = 0;
    }
    while (step_in_r != step_in_w) {
        uint32_t ev = step_in_q[step_in_r % STEP_IN_Q], note = ev & 127u, tr = (ev >> 8) % NTRK;
        step_t *st = &t->step[ui.cursor];
        step_in_r++;
        if (!(ev & 0x80u)) {
            mi_held[note >> 5] &= ~(1u << (note & 31u));
            continue;
        }
        if (!on_page) {
            if (rh_st == 1u && tr != rec_trk) {           /* (2.6, a YouTube comment) the keyboard plays another track
                                                         * than the one recording: nothing is recorded, say why (once a
                                                         * take, and not when MIDI plays that track too: an external
                                                         * sequencer on the other tracks does not flash it) */
                char b[2] = {(char)('1' + tr), 0};
                ui_say("MIDI TOCA A FAIXA ", b);
                rh_st = 2;
            } else if (rec_arm && tr == rec_trk) {
                rh_st = 2;
            }
            continue;
        }
        if (&trk[tr] != t) {
            if (!song.playing) {
                char b[2] = {(char)('1' + tr), 0};
                ui_say("MIDI TOCA A FAIXA ", b);
            }
            continue;
        }
        mi_held[note >> 5] |= 1u << (note & 31u);
        if (!ui.entry_open) {
            ui.entry_open = 1;
            undo_mark(t, (undo_sess += 4u) | 3u);
            st->n = 0;
            st->lvl = st->rat = 0;
            st->flags &= (uint8_t)~(SF_CONT_ALL | SF_LEG);   /* (2.7: step entry: the step's own notes only) */
            st->time = ST_NOTE;
        }
        if (t->p[P_VOICE]) {
            st->note[0] = (uint8_t)note;
            st->n = 1;
        } else if (st->n < 4u) {
            st->note[st->n++] = (uint8_t)note;
        }
    }
    if (!on_page)
        mi_held[0] = mi_held[1] = mi_held[2] = mi_held[3] = 0;
}

/* SEQ step entry, acid style: the keys pressed together (POLY: up to 4, MONO:
 * the last one) become the cursor step; releasing all keys moves on. Not while recording or armed:
 * the keys record live then (they would be written twice) */
UI_SMALL __attribute__((noinline)) static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t k;
    mi_ok = 1;                                            /* (next frame, midi_entry may write) */
    if (is_drum(t) || song.rec || rec_wait || ft_on)
        return;
    for (k = 0; k < 27u; k++) {
        uint32_t note;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        if (!ui.entry_open) {
            ui.entry_open = 1;
            undo_mark(t, (undo_sess += 4u) | 3u);
            st->n = 0;
            st->lvl = st->rat = 0;
            st->flags &= (uint8_t)~(SF_CONT_ALL | SF_LEG);   /* (2.7: step entry: the step's own notes only) */
            st->time = ST_NOTE;
        }
        st->vel = (uint8_t)(toc[TOC_VOL] == 100 ? 0 : toc_vel(LV_NORM));
        st->lvl = (uint8_t)(toc_lvl() * 0x55u);           /* (chuvaFM, TOCAR: a força, e abaixo o acorde e o SUBIR: como soou) */
        if ((t->p[P_CHORD] || toc_acorde(t)) && !t->p[P_VOICE]) {            /* chord mode (2.4.1): the chord as it sounded (CHORD+,
                                                            * VLEAD), not only its root; (not played yet: built here) */
            uint8_t c[4];
            uint32_t m, j;
            if (kb_kind[k] == KS_NOTE && kb_n[k] && kb_root[k] == note) {
                m = kb_n[k] > 4u ? 4u : kb_n[k];
                memcpy(c, kb_nt[k], m);
            } else {
                m = chord_tipo(t, t->p[P_CHORD] ? (uint32_t)t->p[P_CHORD] : toc_acorde(t), toc_nota(t, note), c);
            }
            for (j = 0; j < m && st->n < 4u; j++)
                st->note[st->n++] = c[j];
        } else if (t->p[P_VOICE]) {
            st->note[0] = (uint8_t)toc_nota(t, note);
            st->n = 1;
        } else if (st->n < 4u) {
            st->note[st->n++] = (uint8_t)toc_nota(t, note);
        }
        last_note = (uint8_t)toc_nota(t, note);
    }
    if (ui.entry_open && !fm1_in.notes && !midi_held()) {
        if (step_adv_off)
            ui.entry_open = 0;                            /* (2.7.1) STEP ADVANCE OFF: the cursor stays, the next keys
                                                           * write the step again (a chord tried again) */
        else
            cursor_set(ui.cursor + 1);
    }
}

/* HOME: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
UI_SMALL static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* a layer button tapped (pressed and let go, nothing touched): its pages, as before the layers */
static int tc_toque(uint32_t camada);
static int tc_desfaz(void);
static void cri_limpou(uint32_t t);
UI_SMALL static void layer_tap(uint32_t layer)
{
#if BOARD_SMK37
    if (smk_toque_camada(layer))
        return;
#endif
    if (criador_aberto() && tc_toque(layer))                                  /* no criador de músicas, SEL trava a faixa */
        return;
    switch (layer) {
    case LY_FX:
        open_family(FAM_FX);
        break;
    case LY_ERASE:
        open_family(FAM_EDIT);
        break;
    case LY_STEP:
        open_family(FAM_SEQ);                             /* (na bateria, a grade dela: params.c page_shown) */
        break;
    case LY_ROLL:
        open_family(FAM_ARP);
        break;
    case LY_SCALE:
        open_family(FAM_SCL);
        break;
    case LY_MIX:
        open_family(FAM_GLO);
        break;
    case LY_SONG:                                         /* SAVE: as partes A a D, montar a música, meus sons, ferramentas */
        open_family(FAM_SAVE);
        break;
    default:
        break;
    }
}

/* a layer locked open: a layer button held + HOME tapped. The layer stays with the button let go (both
 * hands free for the keys and the knobs); any other button but PLAY, REC and OCT- / OCT+ lets it go
 * (and does only that: its press is eaten) */
static uint8_t home_eat;                                  /* HOME pressed to unlock: its tap is eaten */
UI_SMALL static void layer_unlock(void)
{
    if (ly_lock != LY_PLAY) {
        ly_lock = LY_PLAY;
        ui.force = 1;
    }
}

/* #39 of Felucca: a layer that showed lets go; KNOB 1..4 belong to no page for LY_QUIET_MS after (the knob still
 * turning as the button comes up is the layer's, not the page's under it). fm1_ms | 1, 0 = none */
#define LY_QUIET_MS 250u
static uint32_t ly_quiet_t;
static uint8_t ly_quiet_sel;                         /* (2.8.1) the layer that let go was FX: SELECT (its fade) quiet too */
UI_SMALL static int ly_quiet(void)
{
    if (ly_quiet_t && fm1_ms - (ly_quiet_t & ~1u) >= LY_QUIET_MS)
        ly_quiet_t = 0;
    return ly_quiet_t != 0;
}
/* (etapa 8) SEL segurado na HOME 2, nas faixas 1 a 3: PRESETS salta de grupo e ALGORITHM de motor (com SEL seguro os dois não faziam nada;
 * KNOB 1 a 4 seguem ACORDE, ESCALA, GUIA e SUBIR). A tela é a HOME 2, com os dois na legenda, até uma tecla ou um desses knobs mexer no
 * tom: aí é a do tom; girar PRESETS ou ALGORITHM traz a HOME 2 de volta. Preso com HOME, é a camada de sempre */
UI_SMALL __attribute__((noinline)) static void h2_gesto(uint32_t held)
{
    int32_t g, m;
    if (held != LY_SCALE || ly_lock != LY_PLAY || ui.home || cur_page()->graph != GR_BROWSE || is_drum(TSEL) || criador_aberto() ||
        vis_shown() || cam_on || kp_on || rec_wait || ft_on) {
        h2_sel = 0;
        return;
    }
    g = panel_enc(EN_PRESET), m = panel_enc(EN_ALGO);
    enc_hold |= 1u << EN_PRESET | 1u << EN_ALGO;
    if (g || m) {
        if (g)
            preset_grupo(g > 0);
        if (m)
            preset_motor(m > 0);
        ui.hot_col = m != 0, ui.hot_t = 40;
        ui.layer_used = h2_sel = 1;
    } else if (ui.layer == LY_PLAY && !ui.layer_used)
        h2_sel = 1;
}
/* the layers, once a frame: which one is held (or locked), the taps on release, its keys and knobs.
 * Returns 1 while one is held or locked (the page does not take the knobs then) */
UI_SMALL __attribute__((noinline)) static int layers_input(uint32_t note_edges, uint32_t *pressed, uint32_t home)
{
    static uint8_t down[LY_COUNT], used[LY_COUNT];
    static uint32_t t0[LY_COUNT];
    uint32_t l, now = fm1_ms, held = LY_PLAY, eat = 0, btn = fm1_in.buttons;
    static uint32_t fc_t;
    static uint8_t fc;                                    /* EDIT + FX (fx_clean.c): 1 FX apertado, 2 feito, até soltar FX */
    if (ly_lock != LY_PLAY) {
        uint32_t keep = 1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP];
        eat = *pressed & ~keep;
        if (eat) {
            layer_unlock();
            if (eat & 1u << panel.btn[B_HOME])
                home_eat = 1;
            *pressed &= ~eat;
        }
    }
    {   /* EDIT segurado + FX: um toque limpa o efeito da página; 1 s, todos da faixa. FX não é camada enquanto isso */
        uint32_t longo = 0;
        if (btn & ly_bit[LY_FX]) {
            if (!fc && !down[LY_FX] && (btn & ly_bit[LY_ERASE]))
                fc = 1, fc_t = now, used[LY_ERASE] = 1;
            longo = fc == 1u && now - fc_t >= FXC_HOLD_MS && (btn & ly_bit[LY_ERASE]);
            if (fc)
                btn &= ~ly_bit[LY_FX], *pressed &= ~ly_bit[LY_FX];
        }
        if (longo || (fc == 1u && !(fm1_in.buttons & ly_bit[LY_FX]) && now - fc_t < FXC_HOLD_MS)) {
            fx_clean((int)longo);
            fc = 2;
        }
        if (!(fm1_in.buttons & ly_bit[LY_FX]))
            fc = 0;
    }
    {   /* (0.5) EDIT segurado + SEL, ENV ou LFO: a página volta ao som guardado (fx_clean.c pag_limpa). SEL não vira camada enquanto isso */
        static const uint8_t QB[3] = {B_SCL, B_ENV, B_LFO}, QF[3] = {FAM_SCL, FAM_ENV, FAM_LFO};
        static uint32_t pl;                               /* os botões do gesto ainda apertados */
        uint32_t q;
        for (q = 0; q < 3u; q++) {
            uint32_t bit = 1u << panel.btn[QB[q]];
            if ((btn & ly_bit[LY_ERASE]) && (*pressed & bit) && down[LY_ERASE]) {
                pag_limpa(QF[q]);
                pl |= bit, used[LY_ERASE] = 1;
            }
        }
        pl &= fm1_in.buttons;
        btn &= ~pl, *pressed &= ~pl;
    }
    for (l = LY_FX; l < LY_COUNT; l++) {
        uint32_t d = (btn & ly_bit[l]) != 0u;
        if (d && !down[l]) {
            t0[l] = now;
            used[l] = (uint8_t)((eat & ly_bit[l]) != 0u);  /* (the press that unlocked: not a tap) */
        }
        if (d && note_edges)
            used[l] = 1;                                  /* a key while held: not a tap */
        if (!d && down[l] && !used[l] && now - t0[l] < TAP_MS && !ui.menu && !ui.confirm)
            layer_tap(l);
        if (!d && down[l] && l == LY_SONG)
            chain_release();                              /* SAVE let go: the section taps of the hold (ui_layers.c) */
        down[l] = (uint8_t)d;
        if (d && held == LY_PLAY)
            held = l;
    }
    if (held != LY_PLAY && home == BT_TAP && !home_eat) {  /* held + HOME: locked open */
        ly_lock = (uint8_t)held;
        used[held] = 1;
        ui.layer = (uint8_t)held;
        ui.force = 1;
    }
    if (held == LY_PLAY && ly_lock != LY_PLAY) {
        held = ly_lock;
        used[held] = 1;
    }
    punch.hold = (uint8_t)(held == LY_FX);
    if (held != LY_PLAY && held != ui.layer && ui.layer != LY_PLAY)
        ui.layer = (uint8_t)held;                         /* (from one layer straight to another) */
    if (held == LY_PLAY) {
        thr_req = 0;                                      /* (the THROWs: FX let go) */
        while (lk_r != lk_w) {                            /* a key let go after its layer: its release only */
            uint32_t e = lk_q[lk_r % LKQ];
            lk_r++;
            if ((e >> 8) == KB_GRID) {                    /* the DRUMS grid page: a step key */
                if (((e >> 7) & 1u) && grid_keys_on())
                    grid_key(e & 31u);
            } else if (!((e >> 7) & 1u)) {
                layer_key(e >> 8, e & 31u, 0);
            }
        }
        if (ui.layer != LY_PLAY) {
            ly_quiet_t = fm1_ms | 1u;                     /* a layer shown lets go: KNOB 1..4 quiet a while (#39) */
            ly_quiet_sel = h2_sel ? 2u : (uint8_t)(ui.layer == LY_FX);
            if (h2_sel)
                ui.hot_t = h2_sel = 0;                    /* (e a legenda volta à dos knobs, sem azul) */
              /* (2.8.1) FX: SELECT was the fade, its last detents are not the tempo */
            ui.layer = LY_PLAY;
            ui.step_held = 0;
            ui.force = 1;                                 /* the page comes back */
        }
        ui.step_sess = 0;
        h2_sel = 0;
        return 0;
    }
    ui.layer_used = 0;
    while (lk_r != lk_w) {                                /* the keys of SEQ, SEL, GLO (seq.c) */
        uint32_t e = lk_q[lk_r % LKQ];
        lk_r++;
        ui.layer_used = 1;
        layer_key(e >> 8, e & 31u, (e >> 7) & 1u);
    }
    layer_knobs(held);
    if (ui.layer_used)
        h2_sel = 0;                                       /* (a tela do tom) */
    h2_gesto(held);
    if (ui.layer_used)
        used[held] = 1;
    if (ui.layer == LY_PLAY && (used[held] || now - t0[held] >= SHOW_MS)) {
        ui.layer = (uint8_t)held;                         /* show it (not for a quick tap) */
        if (held == LY_STEP && (uint32_t)ui.step_page * 16u >= trk_len(TSEL))
            ui.step_page = 0;
    }
    {   /* FX + OCT- / OCT+, held (2.6, after Felucca 1.5.1): REV THROW / ECHO THROW (fx.c); with punch-ins too */
        uint32_t q = 0;
        if (held == LY_FX) {
            q = ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1;
            if (q)
                used[held] = 1;
        }
        if (q != thr_req)
            ui.force = 1;                                 /* (the layer's sub line says it) */
        thr_req = (uint8_t)q;
    }
    if (held == LY_ERASE) {                               /* EDIT + OCT- / OCT+: undo / redo */
        uint32_t ob = 1u << panel.btn[B_OCTDN], pb = 1u << panel.btn[B_OCTUP];
        static uint32_t prev;
        uint32_t b = fm1_in.buttons & (ob | pb), press = b & ~prev;
        prev = b;
        if (press) {
            used[held] = 1;
            int fb = press & ob ? fx_back() : 0;
            if (press & ob)
                ui_message(fb ? fb == 3 ? "AJUSTES DE VOLTA" : "EFEITOS DE VOLTA" : criador_aberto() && (fb = tc_desfaz()) != 0 ? fb == 2 ? "SUAS NOTAS SAÍRAM" : "SUA MÚSICA VOLTOU" : undo_swap(0) ? "DESFEITO" : "NADA PARA DESFAZER");
            else
                ui_message(undo_swap(1) ? "REFEITO" : "NADA PARA REFAZER");
        }
    }
    if (held == LY_STEP) {                                /* SEQ + OCT- / OCT+: the page; a step held: OCT- its nudge, locks and
                                                           * condition go, OCT+ its fill condition (normal, fill only, no fill) */
        uint32_t ob = 1u << panel.btn[B_OCTDN], pb = 1u << panel.btn[B_OCTUP];
        static uint32_t prev;
        uint32_t b = fm1_in.buttons & (ob | pb), press = b & ~prev, pages = (trk_len(TSEL) + 15u) / 16u;
        prev = b;
        if (press) {
            used[held] = 1;
            if ((press & ob) && ui.step_held)
                steps_held_clear();
            else if ((press & pb) && ui.step_held)
                steps_held_fill();
            else
                ui.step_page = (uint8_t)clamp((int32_t)ui.step_page + ((press & pb) ? 1 : -1), 0, (int32_t)pages - 1);
        }
    }
    return 1;
}

/* the REC screen while armed (ui_studio.c rec_screen_draw): KNOB 1 MODE free / tempo (an empty
 * project), KNOB 2 the length of the selected track (1 to 4 bars), KNOB 3 START note / count,
 * KNOB 4 QUANT on / off (2.7, seq.c rec_quant_off); MODE, START and QUANT are settings of the FM-1
 * (panel.c lights_word: saved once stopped) */
UI_SMALL __attribute__((noinline)) static void rec_knobs(void)
{
    int32_t s;
    uint32_t empty = (uint32_t)project_empty(), tempo = !empty || rec_tempo;
    if ((s = panel_enc(EN_K1)) != 0) {                 /* TAMANHO: LIVRE (só com tudo vazio), 1, 2, 3, 4 compassos */
        int16_t *p = &TSEL->p[P_SLEN];
        int32_t to = s > 0 ? (*p / 16 + 1) * 16 : (*p - 1) / 16 * 16;
        if (!tempo || (!to && empty)) {
            if (tempo == (uint32_t)(s < 0))
                rec_tempo = (uint8_t)(s > 0), settings_later = 1;
        } else if (to && to <= (int32_t)NSTEP)
            *p = (int16_t)to;
        ui.hot_col = 0, ui.hot_t = 40;
    }
    if ((s = panel_enc(EN_K2)) != 0 && tempo) {        /* CLIQUE: o mesmo de GLO 2 (NÃO, AO GRAVAR, SIM) */
        song.g[G_CLOCK] = (int16_t)clamp(song.g[G_CLOCK] + (s > 0 ? 1 : -1), 0, 2);
        ui.hot_col = 1, ui.hot_t = 40;
    }
    if ((s = panel_enc(EN_K3)) != 0 && tempo) {
        rec_count = (uint8_t)(s > 0);
        settings_later = 1;
        ui.hot_col = 2, ui.hot_t = 40;
    }
    if ((s = panel_enc(EN_K4)) != 0) {                 /* (2.7) QUANT: right ON, left OFF (the timing kept as nudges) */
        rec_quant_off = (uint8_t)(s < 0);
        settings_later = 1;
        ui.hot_col = 3, ui.hot_t = 40;
    }
}

/* REC: acts on the press (no lag). Held 0.7 s the press is undone and a ring fills: held on to the
 * end, the selected track is cleared (EDIT + OCT- brings it back); let go before, nothing happens.
 * (SAVE is the SONG layer: ui_layers.c; tapped, layer_tap) */
UI_SMALL static uint32_t holds_input(uint32_t pressed, uint32_t now_ms)      /* 1: no criador, REC foi um toque curto (vale ao soltar) */
{
    static uint8_t prev_rec, prev_wait, eaten, rec_on, save_on;   /* *_on: pressed, *_t0 its time */
    static uint32_t rec_t0, save_t0;
    uint32_t rb = 1u << panel.btn[B_REC], sb = 1u << panel.btn[B_SAVE];
    uint32_t rec_down = (fm1_in.buttons & rb) != 0u, save_down = (fm1_in.buttons & sb) != 0u;
    static uint32_t visto;                                /* a volta anterior passou por aqui */
    static uint8_t no_cri;                                /* o REC de agora foi apertado no criador: ele não grava */
    uint32_t cri = (uint32_t)criador_aberto(), toque = 0;
    if (on_song_page())
        rec_down = 0, pressed &= ~rb;                     /* (the song page: REC stores a section) */
    if (rec_on && (no_cri != cri || (cri && (pressed & ~rb || now_ms - visto > 250u))))   /* outra tela, o menu ou outro botão junto: nem limpa nem sorteia */
        rec_on = ui.hold_kind = 0, ui.force = 1;
    visto = now_ms;
    /* REC */
    if (pressed & rb) {
        eaten = (uint8_t)ft_owns_press();                 /* (the press closed a free take: seq.c) */
        prev_rec = song.rec;
        prev_wait = rec_wait;
        rec_t0 = now_ms;
        rec_on = 1;
        no_cri = (uint8_t)cri;
        if (!cri)
            rec_toggle();
    }
    if (rec_down && rec_on && !eaten && !ui.hold_kind && now_ms - rec_t0 >= 700u) {
        song.rec = prev_rec;                              /* a hold: the press is undone */
        rec_wait = prev_wait;
        ui.msg_t = 0;
        ui.hold_kind = 1;
        ui.hold_t0 = now_ms;
        ui.hold_trk = song.sel;
        ui.force = 1;
    }
    if (ui.hold_kind == 1u && rec_down && now_ms - ui.hold_t0 >= HOLD_CLEAR_MS) {
        track_t *t = &trk[ui.hold_trk % NTRK];
        char b[12] = "1 LIMPA";
        undo_mark(t, (undo_sess += 4u) | 3u);
        fm1_irq_off();
        track_defaults_steps(t);
        t->nheld = 0;                                     /* and the latched arp chord */
        t->arp_phys = 0;
        fm1_irq_on();
        b[0] = (char)('1' + ui.hold_trk);
        ui_say("FAIXA ", b);
        if (cri)
            cri_limpou(ui.hold_trk);
        ui.hold_kind = 0;
        rec_on = 0;                                       /* (until REC is up: nothing more) */
        ui.force = 1;
    }
    if (!rec_down) {
        toque = cri && rec_on && !ui.hold_kind;
        if (ui.hold_kind == 1u) {
            ui.hold_kind = 0;                             /* let go before the end: nothing */
            ui.force = 1;
        }
        rec_on = 0;
    }
    (void)sb, (void)save_down, (void)save_on, (void)save_t0;   /* (SAVE is a layer now: ui_layers.c) */
    return toque;
}

/* (2.7) REMOTE: the buttons held over MIDI (seq.c remote_cc) as the panel's (fm1_input.h fm1_remote_btn, read as closed);
 * one let go is released once the debounce has seen it down. REMOTE OFF: none */
UI_SMALL __attribute__((noinline)) static void remote_poll(void)
{
    static int16_t ch_was = -1;
    static uint8_t usb_was;
    uint32_t l, m = 0;
    int drop = !song.g[G_RMCH] || (ch_was > 0 && song.g[G_RMCH] != ch_was) || (usb_was && !usb.config);
    ch_was = song.g[G_RMCH];                        /* (OFF -> a channel: nothing held yet, what just came in stays) */
    usb_was = (uint8_t)(usb.config != 0);
    if (drop) {
        fm1_irq_off();                              /* REMOTE OFF, another channel, or the USB link gone (a let-go
                                                     * never coming: REC would clear a track): every button up */
        remote_lbl = remote_up = 0;
        fm1_irq_on();
#if BOARD_SMK37
        m = VER_BTN();
#endif
        fm1_remote_btn = m;
        return;
    }
    for (l = 0; l < NB; l++) {
        uint32_t b = 1u << panel.btn[l], lb = 1u << l;
        if ((remote_up & lb) && (fm1_in.buttons & b)) {
            fm1_irq_off();
            remote_lbl &= ~lb;
            remote_up &= ~lb;
            fm1_irq_on();
        }
        if (remote_lbl & lb)
            m |= b;
    }
#if BOARD_SMK37
    m |= VER_BTN();
#endif
    fm1_remote_btn = m;
}

/* chuvaFM: as camadas (PLAY segurado 1 s; quem desenha é ri_camadas). KNOB 1..4: direita ouve, esquerda cala a faixa 1..4; OCT- desfaz a
 * última mudança, uma passada gravada por vez, OCT+ refaz (EDIT + OCT também); ALGORITHM a faixa, PRESETS o volume dela, SELECT a
 * velocidade. PLAY e REC como sempre; HOME, ou PLAY segurado de novo, fecha; outro botão abre a página dele */
static int cam_shown(void) { return cam_on && !ui.menu && !ui.hold_kind; }
/* quantas passadas gravadas da faixa k ainda se desfazem (refaz 0), ou voltam (1) */
UI_SMALL static uint32_t cam_gravadas(uint32_t k, uint32_t refaz)
{
    uint32_t i, n = 0;
    for (i = 0; undo.valid && i < undo_n; i++) {
        const undo_t *u = i == undo_i ? &undo : &undo_antes[i];
        n += u->trk == k && (u->sess & 3u) == 1u && u->undone == refaz;
    }
    return n;
}
UI_SMALL __attribute__((noinline)) static void cam_input(uint32_t pressed, uint32_t home)
{
    uint32_t k, up = pressed >> panel.btn[B_OCTUP] & 1u;
    int32_t s;
    int16_t *v = is_drum(TSEL) ? &song.g[G_DRLVL] : &TSEL->p[P_LEVEL];
    if (home == BT_TAP) {
        cam_on = 0;
        go_home();
        return;
    }
    if (pressed >> panel.btn[B_PLAY] & 1u)
        toca_ou_para();
    if (up || pressed >> panel.btn[B_OCTDN] & 1u) {
        if (undo_swap((int)up))
            ui_say(up ? "VOLTOU: " : "DESFEITO: ", PT_FAIXA[undo.trk % NTRK]);
        else
            ui_message(up ? "NADA PARA REFAZER" : "NADA PARA DESFAZER");
    }
    for (k = 0; k < 4u; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0) {
            trk[k].p[P_MUTE] = (int16_t)(s < 0);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    if ((s = panel_enc(EN_PRESET)) != 0)
        *v = (int16_t)clamp(*v + accel(EN_PRESET, s, 127), 0, 127);
    if ((s = panel_enc(EN_ALGO)) != 0)
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    if ((s = panel_enc(EN_SELECT)) != 0) {
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, s, 200), GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;
    }
}

/* PRESETS e ALGORITHM, iguais em toda página que não é HOME (também em SAVE, montar a música: ui_song.c) */
UI_SMALL static void presets_e_algo(void)
{
    int32_t s;
    if (!on_notes_page() && (s = panel_enc(EN_PRESET)) != 0 && !ui.home && cur_page()->id[0] == PX_2M)
        ui_message(NO_SMK("GIRE KNOB 2 OU KNOB 3", "GIRE K2 OU K3"));            /* (DUAS MÃOS: cada lado tem o seu knob) */
    else if (!on_notes_page() && s) {
        /* PRESETS: o som seguinte da lista (a bateria: o kit), em toda página (0.5; antes só nas HOMES). Fora delas a janela lateral diz
         * qual entrou; na faixa dividida, o som do lado que ALGORITHM escolheu. Cada clique conta */
        presets_gira(s);
        h2_gira = 1;
        if (!ui.home && cur_fam() != FAM_TRK)
            trk_t = fm1_ms, trk_aviso = 2;
    }
    if ((s = panel_enc(EN_ALGO)) != 0 && !ft_on) {     /* ALGORITHM: the selected track, on every page (not in a take) */
        h2_gira = 1;
        if (split_on && song.sel == mao_trk && mao_lado != (s > 0)) {   /* a faixa dividida são dois lugares, a esquerda e a direita, */
            mao_lado = (uint8_t)(s > 0);                /* em toda página (0.5): PRESETS e as páginas do som mexem no lado escolhido */
            trk_t = fm1_ms, trk_aviso = 1;
            sync_reload = 1;
            ui.force = 1;
        } else {
            uint32_t era = song.sel;
            track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
            if (split_on && song.sel != era)
                mao_lado = s < 0;                       /* (chegando pela direita, o lado direito) */
        }
    }
}
UI_SMALL static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
    uint32_t home = btn_hold(&ui.home_t0, B_HOME, now, 1);
    int32_t s;
    int layered;
    enc_hold = 0;                                       /* (panel.c: every knob readable again this pass) */
    if (pressed || notes)
        ui_input_ms = fm1_ms;
#if BOARD_SMK37
    smk_entrada(&pressed);                              /* pads, < e >, KNOB BANK, K1 (smk37_ui.c) */
#endif
    remote_poll();                                      /* (2.7) the buttons over MIDI */
    play_confere(&pressed);                             /* chuvaFM: PLAY vale ao soltar; segurado, as camadas (essenciais.c) */
    maos_confere();
    if (!tempo_vale())
        qz_forca = 0;
    pc_poll();                                          /* MIDI Program Change: a sound (2.6, ui.c) */
    midi_chan_fix();                                    /* GLO > MIDI: no channel on two tracks (2.6, ui.c) */
    fm6_poll();                                         /* FM6: PTCH turned -> its patch */
    page_fix();                                         /* (a page the track does not have: its neighbour, 2.6) */
    midi_entry();                                       /* (the STEP page's MIDI notes: read every frame, 2.6) */
    kb_livre = (uint8_t)aj_shown();
    if (aj_shown()) {                                   /* chuvaFM: a ajuda: os botões são dela, com os das camadas; HOME (1 toque, 2
                                                         * segurado) é com ela também */
        punch.hold = 0;
        thr_req = 0;
        aj_input(pressed, home, notes);
        enc_drop();
        return;
    }
    if (ui.home_t0 && !ui.menu && !rec_wait && !ft_on && (s = panel_enc(EN_SELECT)) != 0) {
        ui.home_t0 |= 2u;                               /* chuvaFM: HOME segurado + SELECT: os desenhos que dançam (e nem toque nem menu) */
        if (!vis_shown()) {
            layer_unlock();
            go_home();
            vis_open();
        } else
            vis_select(s);
    }
    if (home == BT_HOLD) {                              /* HOME held: open the menu, or leave it */
        if (ui.menu) {
            menu_close();
        } else {
            layer_unlock();
            cam_on = kp_on = 0;
            ui.menu = 1;
            ui.menu_sel = 0;
            ui.confirm = 0;
            ui.force = 1;
            song.seq_mode = 0;
        }
    }
    kb_grid = (uint8_t)grid_keys_on();                  /* (seq.c: the keys are the grid's steps) */
    if (ui.menu) {                                      /* HOME / REC taps do nothing here */
        h2_sel = 0;
        punch.hold = 0;
        thr_req = 0;
        if (!ui.home_t0)
            menu_input(pressed);
        return;
    }
    if (!on_notes_page() && !on_drum_page())
        ui.sheet = 0;                                   /* (2.7.2: the sheet is the NOTES page's and the grid's) */
    if (cam_on && (rec_wait || pressed & ~(1u << panel.btn[B_PLAY] | 1u << panel.btn[B_REC] | 1u << panel.btn[B_OCTDN] |
                                           1u << panel.btn[B_OCTUP] | 1u << panel.btn[B_HOME])))
        cam_on = 0, ui.force = 1;
    if (kp_on && (home == BT_TAP || rec_wait || pressed & ~(1u << panel.btn[B_PLAY] | 1u << panel.btn[B_HOME]))) {
        kp_on = 0, ui.force = 1;                        /* (HOME sai; outro botão sai e faz o dele) */
        if (home == BT_TAP)
            home = BT_NONE;
    }
#if BOARD_SMK37
    layered = layers_input(notes | smk_usado, &pressed, home);
#else
    layered = layers_input(notes, &pressed, home);
#endif
    if (home_eat && !((fm1_in.buttons >> panel.btn[B_HOME]) & 1u)) {   /* (the HOME that unlocked: let go) */
        if (home == BT_TAP)
            home = BT_NONE;
        home_eat = 0;
    }
    pressed &= ~(ly_bit[LY_FX] | ly_bit[LY_ERASE] | ly_bit[LY_ROLL] | ly_bit[LY_STEP] | ly_bit[LY_SCALE] | ly_bit[LY_MIX] |
                 ly_bit[LY_SONG]);
    k = holds_input(pressed, fm1_ms);
    pressed &= ~((on_song_page() ? 0u : 1u << panel.btn[B_REC]) | (1u << panel.btn[B_SAVE]));
    pressed |= k << panel.btn[B_REC];
    if (layered || ui.hold_kind) {                      /* a layer / a hold: the rest waits */
        if (!punch.hold && (s = panel_enc(EN_SELECT)) != 0) {   /* (the tempo always; not on the PUNCH page, FX held
                                                         * or locked: SELECT is its fade only, 2.8.1. Not read again
                                                         * here: a detent the scan ISR counts after the fade's read
                                                         * waits for the fade's next read, it is never the tempo) */
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, s, 200), GP[G_BPM].min, GP[G_BPM].max);
            ui.bpm_t = 40;
        }
        panel_enc(EN_ALGO);                             /* (track and sound wait: no jump afterwards) */
        panel_enc(EN_PRESET);
        if (ui.hold_kind)
            for (k = 0; k < 4u; k++)
                panel_enc(EN_K1 + k);
        pressed &= ~((1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]));   /* (undo, pages, ghost / hard) */
        if (!(pressed & (1u << panel.btn[B_PLAY])))
            return;
        pressed &= 1u << panel.btn[B_PLAY];             /* PLAY still plays */
        enc_hold = (1u << NE) - 1u;                     /* #102: the knobs the layer took are not read again this
                                                         * pass (a detent counted since went to the page too) */
    } else if (ly_quiet()) {                            /* #39: the turns as a layer lets go are dropped */
        for (k = 0; k < 4u; k++)
            panel_enc(EN_K1 + k);
        enc_hold |= 15u << EN_K1;
        if (ly_quiet_sel == 2u) {                       /* (etapa 8) PRESETS e ALGORITHM ainda girando: nem outro som nem outra faixa */
            panel_enc(EN_PRESET);
            panel_enc(EN_ALGO);
            enc_hold |= 1u << EN_PRESET | 1u << EN_ALGO;
        } else if (ly_quiet_sel) {                             /* (2.8.1) FX let go while SELECT still turned the fade: those
                                                         * detents are dropped, not the tempo */
            panel_enc(EN_SELECT);
            enc_hold |= 1u << EN_SELECT;
        }
    }
    if (rec_wait && !ft_on && !ci_on) {                 /* the REC screen, armed: how it records */
        rec_knobs();                                    /* (tempo and sound still work; the track too: */
        enc_hold |= 15u << EN_K1;                       /* (after 2.8.3, sloop-pro #6) KNOB 1..4 are the REC screen's this
                                                         * pass: a detent counted after rec_knobs read it never reaches
                                                         * the page under it too (K3 START also moved TRACKS' LEN) */
    } else if (rec_wait || ft_on) {                     /* the arm follows) */
        for (k = 0; k < 4u; k++)                        /* a take / the count-in: KNOB 1..4 edit nothing */
            panel_enc(EN_K1 + k);
        enc_hold |= 15u << EN_K1;
    }
    if (cam_on) {
        cam_input(pressed, home);
        return;
    }
    if (kp_on) {
        kp_input(pressed);
        return;
    }
#if BOARD_SMK37
    if (ct_shown()) {                                   /* a HOME CONTROLES (smk37_controles.c) */
        ct_input(pressed, home, smk_tocados, smk_extra);
        return;
    }
#endif
    if (criador_aberto()) {                             /* chuvaFM: o criador de músicas (tela_criador.c) */
        tc_input(pressed, home, notes);
        return;
    }
#if FELUCCA_ARRANGER
    if (on_song_page()) {
        song_screen_input(pressed, home);
        return;
    }
    if (on_drum_page()) {
        drum_screen_input(pressed, home, notes);
        return;
    }
#endif
    if (home == BT_TAP) {                               /* HOME acts on release: a hold opens the menu */
        int casa = !ui.home && !vis_on && !rec_wait && !ft_on;
        vis_on = 0;
        if (casa && cur_page()->scope == SC_TRK)
            home_vai(1);                                /* chuvaFM: 1 a principal, 2 escolher o som, 3 o criador (que volta à 1) */
        else if (casa && cur_page()->graph == GR_BROWSE && !song.rec)
            home_vai(2);
        else
            go_home();                                  /* de qualquer outra tela: a principal */
    }
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
    if (on_notes_page()) {                              /* (2.7.2) OCT+ held: the note's sheet; tapped: as before */
        uint32_t ev, ob = 1u << panel.btn[B_OCTDN];
        pressed = octp_filter(pressed, &ev);
        if (ev == 2u && !ui.sheet)
            ui.sheet = (uint8_t)(1u + ui.sheet_last);      /* (2.8.1) reopen on the row last used */
        else if (ev == 1u && ui.sheet)
            note_sheet_do();
        else if (ev == 1u)
            pressed |= 1u << panel.btn[B_OCTUP];
        if (ui.sheet && (pressed & ob)) {
            ui.sheet = 0;
            pressed &= ~ob;
        }
        if (ev)
            ui.force = 1;
    }
    for (id = 0; id < NBOTAO; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            toca_ou_para();
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if (is_drum(TSEL))
                break;                                  /* the drum track: ghost / hard while held (seq.c) */
            if ((fm1_in.buttons & both) == both)
                song.octave = 0;
            else
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
            break;
        }
        case B_ENV:
            open_family(FAM_ENV);
            break;
        case B_LFO:
            open_family(FAM_LFO);
            break;
        default:
            break;
        }
    }
    if (song.seq_mode && cur_page()->scope == SC_STEP && !ui.sheet)
        seq_entry(notes);                                 /* (and the MIDI keyboard's: midi_entry) */

    if (on_notes_page() && (s = panel_enc(EN_PRESET)) != 0) {   /* (2.7.2) NOTES: PRESETS zooms, 8 .. 64 steps */
        ui.zoom = (uint8_t)(clamp((int32_t)(int8_t)ui.zoom + (s > 0 ? 1 : -1), -1, 2));
        ui.force = 1;
    }
    presets_e_algo();
    if (vis_shown() && !rec_wait && !ft_on) {           /* the visualiser: SELECT its style; KNOB 1..4 (the TRACKS
                                                         * screen's, out of sight) do nothing */
        if ((s = panel_enc(EN_SELECT)) != 0)
            vis_select(s);
        for (k = 0; k < 4u; k++)
            panel_enc(EN_K1 + k);
    }
    if ((s = panel_enc(EN_SELECT)) != 0 && (rec_wait || ft_on || !page_walk(s))) {   /* SELECT: the pages of the
                                                     * family shown, else (and on the REC screen) the tempo */
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, s, 200), GP[G_BPM].min, GP[G_BPM].max);
        ui.bpm_t = 40;                              /* the header's BPM lights up; no message over the header */
    }
    for (k = 0; k < 4u; k++) {
        const page_t *pg = cur_page();
        int16_t *hv;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (ui.home || pg->scope == SC_STEP || pg->scope == SC_TRK || page_desc(pg, k, &hv) ||
            (pg->graph == GR_USER && k == 0u) || pg->graph == GR_BROWSE) {     /* (not an empty column, nor "DRUM TRACK") */
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        if (ui.home) {
            int16_t *vp;
            uint32_t f;
            const param_desc_t *d = home_param(k, &vp, &f);
            *vp = (int16_t)clamp(*vp + accel(EN_K1 + k, s, d->names ? 0 : d->max - d->min), d->min, d->max);   /* (a list: no jumps) */
            if (!is_drum(TSEL) && p_lockable(ENGINES[TSEL->eng_req % NENGINES]->macro[k & 3u]))
                ui.lock_par = ENGINES[TSEL->eng_req % NENGINES]->macro[k & 3u];
        } else {
            edit_param(k, s);
        }
    }
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot) */
#if !BOARD_SMK37                                    /* (o do SMK-37: smk37_ui.c) */
#define SETUP_IDLE_MS 30000u
UI_SMALL static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    tl_caixa(10, "CALIBRAR", 1);
    tl_caixa(34, "ENSINE CADA BOTÃO E CADA KNOB", 1);
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        tl_caixa(80, "APERTE", 1);
        tl_caixa(108, B_NAME[i], 3);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        tl_caixa(80, "GIRE PARA A DIREITA", 1);
        tl_caixa(108, E_NAME[i], 3);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    layers_init();
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
    ui_message("AJUSTE CANCELADO");
}
#endif
