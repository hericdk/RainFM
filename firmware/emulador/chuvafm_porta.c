/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: as portas entre o firmware e a página (incluído por chuvafm_wasm.c, depois de todas as fontes). */

static float emu_audio_f[2u * 512u];
static int32_t emu_mix[2u * CTL];
static uint32_t emu_ms_acc;
static int32_t emu_knob = 820 * 16;
static uint32_t emu_estouro;                     /* amostras no limite: o som saiu cortado */
static uint8_t emu_running, emu_parado;         /* emu_parado: entrou no modo de atualização (só desligando) */

/* os padrões de fábrica, como main.c felucca_init() */
static void emu_felucca_init(void)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    fm6_init();
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        if (i < NPART) {
            set_engine_of(t, TRK_DEF[i][0]);
            apply_preset_to(t, TRK_DEF[i][1]);
            t->engine = t->eng_req;
        }
        track_defaults_steps(t);
    }
    track_defaults(TMAO);                     /* (como main.c: o som da direita nasce com o da faixa 3; faltava aqui) */
    set_engine_of(TMAO, TRK_DEF[2][0]);
    apply_preset_to(TMAO, TRK_DEF[2][1]);
    TMAO->engine = TMAO->eng_req;
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    song.sel = 0;
    song.master_q12 = 2048;
    autosave_resume();
    song.g[G_SYNC] = (int16_t)lights_sync;
    song.g[G_MIDI] = (int16_t)lights_mout;
    song.g[G_ROUTE] = (int16_t)lights_min;
    song.g[G_CH1] = midi_set[0], song.g[G_CH2] = midi_set[1], song.g[G_CH3] = midi_set[2];
    song.g[G_DRCH] = midi_set[3], song.g[G_CHOTH] = midi_set[4], song.g[G_BEND] = midi_set[5];
    song.g[G_FXCH] = midi_set[6];
    song.g[G_DRMAP] = midi_set[7];
    song.g[G_CLKOUT] = midi_set[9];
    song.g[G_RMCH] = midi_set[8];
    song.g[G_FXFADE] = fxfade;
    layers_init();
    go_home();
    ui.force = 1;
}

WASM_EXPORT("emu_flash_vazia") void emu_flash_vazia(void) { memset(emu_flash, 0xFF, sizeof emu_flash); }   /* antes de emu_init, sem imagem guardada */

WASM_EXPORT("emu_init") void emu_init(void)
{
    persist_boot();
    settings_init();
    lcd_init();
    fm1_input_init();
    fm1_adc_init();
#if BOARD_SMK37
    emu_repouso();
#endif
    panel_init();
    emu_felucca_init();
    abertura(2600);                              /* (a página mostra um quadro da abertura até emu_start) */
    tb_t = 0;
}

WASM_EXPORT("emu_start") void emu_start(void)   /* depois do logo */
{
    emu_running = 1;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}

static uint8_t emu_abre;                        /* a abertura está correndo, no laço de main.c */
static uint32_t emu_abre_t;
WASM_EXPORT("emu_liga") void emu_liga(void)     /* a abertura e o som ao ligar, como main.c: depois de emu_init, sem emu_start (testes e vídeo) */
{
    song.master_q12 = 0, emu_knob = 0;
    if (!boot_mudo)
        som_liga_comeca();
    emu_abre = 1, emu_abre_t = fm1_ms;
}
WASM_EXPORT("emu_px") uint32_t emu_px_le(void) { return emu_px; }
WASM_EXPORT("emu_inteira") void emu_inteira(void) { tl_tudo(); ui_draw(); }     /* o mesmo quadro, mandado inteiro */
WASM_EXPORT("emu_jan") uint32_t emu_jan_le(void) { return emu_jan; }
WASM_EXPORT("emu_abre") uint32_t emu_abre_le(void) { return emu_abre; }        /* 1: a abertura está na tela */
WASM_EXPORT("emu_quadro") void emu_quadro(int32_t t) { if (t < 0) ui_draw(); else abertura(t); }      /* só o desenho, para medir o custo */
WASM_EXPORT("emu_semente") void emu_semente(uint32_t s) { ab_semente = s; }  /* a abertura sorteada com esta semente (no aparelho: main.c ab_sorteia) */
WASM_EXPORT("emu_abc") const char *emu_abc(uint32_t t)                 /* a FALA no ABC: as letras que a faixa t tem na fila (ç: a 27ª) */
{
    static char b[FALA_NL + 1u];
    const abc_t *w = &abc_v[t % (NTRK + 1u)];
    uint32_t i;
    for (i = 0; i < w->n && i < FALA_NL; i++)
        b[i] = w->l[i] < 26u ? (char)('A' + w->l[i]) : 'c';
    b[i] = 0;
    return b;
}
WASM_EXPORT("emu_chuva") void emu_chuva(uint32_t q) { sl_qual = q % 6u; }       /* qual das seis chuvas */

/* o que os dedos seguram, mais os botões segurados por MIDI (hal/fm1_input.h lê fm1_remote_btn como contato fechado) */
static uint32_t emu_dedos;
#if !BOARD_SMK37
static void emu_botoes(void)
{
    uint32_t b = (emu_dedos | fm1_remote_btn) & 0x3FFFu, pb = fm1_in.buttons;
    fm1_in.buttons = b;
    fm1_in.pressed |= b & ~pb;
    fm1_in.released |= pb & ~b;
}
#endif

WASM_EXPORT("emu_frame") void emu_frame(void)   /* uma volta do laço de main.c */
{
    if (emu_parado)
        return;
#if !BOARD_SMK37
    emu_botoes();
#endif
    if (fm1_in.buttons || fm1_in.notes)
        ligar.pula = 1;                         /* (main.c master_le) */
    {
        int32_t b = fm1_adc_read(FM1_ADC_BATT);
        song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
    }
    {
        uint32_t k10;
        emu_knob += (fm1_adc_read(FM1_ADC_MASTER) * 16 - emu_knob) / 8;
        k10 = (uint32_t)(emu_knob / 16);
        song.master_q12 = (k10 * k10) >> 8;
    }
    if (emu_running) {   /* OCT- + OCT+ por 5 s, parado: o modo de atualização, com a contagem de main.c */
        static uint32_t t0, shown;
        uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
        if ((fm1_in.buttons & both) != both || song.playing) {
            if (shown)
                ui_say("UPDATE MODE ", "CANCELLED");
            shown = 0;
            t0 = fm1_ms;
        } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
            uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
            if (left != shown) {
                char d[4] = {(char)('0' + left), '.', '.', 0};
                ui_say("UPDATE MODE IN ", d);
                shown = left;
            }
        } else if (fm1_ms - t0 > 5000u) {
            persist_flush_now();
            lcd_fill(0, 0, 240, 240, C_BLACK);
            draw_text_box(0, 110, 240, &FONT_S, "UBOOT", RGB(80, 120, 255), 1);
            emu_parado = 1;
            return;
        }
    }
    if (emu_abre) {                             /* a abertura: o mesmo laço de main.c */
        if (!song.playing && !fm1_in.buttons && !fm1_in.notes && !fm1_in.pressed && !fm1_in.notes_pressed && abertura((int32_t)(fm1_ms - emu_abre_t)))
            return;
        emu_abre = 0, ligar.pula = 1, tb_t = 0;
        emu_start();
    }
    ui_input();
    ui_leds();
    cri_quadro();
#if BOARD_SMK37
    smk_passo();
#endif
    if (emu_running)
        ui_draw();
    {   /* como main.c: ui_input() roda muitas vezes no mesmo ms até fechar 15 ms (defeitos de relógio só aparecem assim) */
        uint32_t n;
        for (n = 0; emu_running && n < 12u; n++)
            ui_input();
    }
    autosave_tick();
    sections_flush();
}

WASM_EXPORT("emu_render") void emu_render(uint32_t n)
{
    uint32_t k, i;
    if (n > 512u)
        n = 512u;
    for (k = 0; k + CTL <= n; k += CTL) {
        if (emu_parado)
            memset(emu_mix, 0, sizeof emu_mix);
        else
            mix_block(emu_mix, CTL);
        for (i = 0; i < CTL; i++) {
            if (i & 1u) {                       /* como audio.c audio_block: o que os desenhos da tela leem */
                scope_bufr[scope_w & (SCOPE_N - 1u)] = vis_tap[2u * i + 1u];
                scope_buf[scope_w++ & (SCOPE_N - 1u)] = vis_tap[2u * i];
            }
            emu_estouro += emu_mix[2u * i] >= 32767 || emu_mix[2u * i] <= -32768;
            emu_audio_f[2u * (k + i)] = (float)emu_mix[2u * i] * (1.0f / 32768.0f);
            emu_audio_f[2u * (k + i) + 1u] = (float)emu_mix[2u * i + 1u] * (1.0f / 32768.0f);
        }
    }
    emu_samples += n;
#if BOARD_SMK37
    emu_varre();
#endif
    emu_ms_acc += n * 1000u;
    while (emu_ms_acc >= FS) {
        emu_ms_acc -= FS;
        fm1_ms++;
    }
}

WASM_EXPORT("emu_input") void emu_input(uint32_t notes, uint32_t buttons)
{
#if BOARD_SMK37
    static uint32_t era;                               /* (os botões do FM-1 pelo nome: o painel sabe onde cada um está) */
    static const uint8_t ROT[14] = {B_OCTDN, B_OCTUP, B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC};
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (((notes ^ era) >> k) & 1u)
            emu_tecla(SMK_TECLA_F3 + k, (notes >> k) & 1u, 3u);
    era = notes;
    for (k = 0; k < 14u; k++)
        if (((buttons ^ emu_dedos) >> k) & 1u)
            smk_e_botao(panel.btn[ROT[k]], (buttons >> k) & 1u);
    emu_dedos = buttons;
#else
    uint32_t pn = fm1_in.notes;
    fm1_in.notes = notes & 0x7FFFFFFu;
    fm1_in.notes_pressed |= notes & ~pn;
    emu_dedos = buttons;
    emu_botoes();
#endif
}

WASM_EXPORT("emu_enc") void emu_enc(uint32_t e, int32_t steps)
{
#if BOARD_SMK37
    static const uint8_t K[7] = {4, 6, 0, 1, 2, 3, 5};   /* SELECT K5, ALGORITHM K7, KNOB 1..4 K1..K4, PRESETS K6 */
    if (e < 7u)
        smk_e_knob(K[e], steps);
#else
    if (e < FM1_NENC)
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + steps);
#endif
}
WASM_EXPORT("emu_adc_set") void emu_adc_set(uint32_t ch, int32_t v) 
{
    emu_adc_v[ch & 7u] = v;
#if BOARD_SMK37
    if (ch == FM1_ADC_MASTER)
        smk_master = v;
#endif
}
WASM_EXPORT("emu_midi") void emu_midi(uint32_t pkt) { midi_in_q[mi_w++ % MQ] = pkt; }   /* um pacote USB-MIDI, como se viesse do cabo */

WASM_EXPORT("emu_fb_ptr") uint32_t emu_fb_ptr(void) { return (uint32_t)(uintptr_t)emu_fb; }
WASM_EXPORT("emu_fb_gen") uint32_t emu_fb_gen_get(void) { return emu_fb_gen; }
WASM_EXPORT("emu_audio_ptr") uint32_t emu_audio_ptr(void) { return (uint32_t)(uintptr_t)emu_audio_f; }
WASM_EXPORT("emu_led_ptr") uint32_t emu_led_ptr(void) { return (uint32_t)(uintptr_t)fm1_led; }
WASM_EXPORT("emu_led_dim_ptr") uint32_t emu_led_dim_ptr(void) { return (uint32_t)(uintptr_t)fm1_led_dim; }
WASM_EXPORT("emu_luz_fundo") uint32_t emu_luz_fundo(void)      /* menu LUZES: quantos LEDs têm a luz de fundo, e a força dela (ns) nos bits de cima */
{
#if BOARD_SMK37
    return 0;                                                  /* (as teclas não têm luz) */
#else
    uint32_t c, n = 0;
    for (c = 0; c < FM1_NCOL; c++)
        n += (uint32_t)__builtin_popcount(fm1_led_bg[c]);
    return n | (uint32_t)fm1_led_bg_ns << 8;
#endif
}
WASM_EXPORT("emu_flash_ptr") uint32_t emu_flash_ptr(void) { return (uint32_t)(uintptr_t)emu_flash; }
WASM_EXPORT("emu_flash_size") uint32_t emu_flash_size(void) { return EMU_FLASH_SIZE; }
WASM_EXPORT("emu_flash_gen") uint32_t emu_flash_gen_get(void) { return emu_flash_gen; }
WASM_EXPORT("emu_guarda") void emu_guarda(void) { persist_flush_now(); }       /* o que ainda está só na RAM vai para a flash */

/* ---------------------------------------------------------- leitura --- */
/* os nomes dos parâmetros, para o JS não copiar números que mudam de versão em versão */
typedef struct { const char *nome; uint16_t id; } emu_nome_t;
#define N_(x) {#x, x}
static const emu_nome_t EMU_NOMES[] = {
    N_(P_LEVEL), N_(P_ATK), N_(P_DEC), N_(P_SUS), N_(P_REL), N_(P_ED_FLT), N_(P_ED_PIT), N_(P_ED_SHP), N_(P_ED_FX),
    N_(P_LRATE), N_(P_LWAVE), N_(P_LPHASE), N_(P_LFADE), N_(P_LD_PIT), N_(P_LD_FLT), N_(P_LD_SHP), N_(P_LD_AMP),
    N_(P_AMODE), N_(P_ARATE), N_(P_AOCT), N_(P_AGATE), N_(P_ASWING), N_(P_APROB), N_(P_AHOLD), N_(P_AORDER),
    N_(P_ROOT), N_(P_SCALE), N_(P_QUANT), N_(P_TRANS), N_(P_SLEN), N_(P_SDIV), N_(P_SSWING), N_(P_SGATE),
    N_(P_DIST), N_(P_CHOR), N_(P_DLY), N_(P_REV), N_(P_VOICE), N_(P_GLIDE), N_(P_PAN), N_(P_MUTE), N_(P_GLMODE),
    N_(P_PRIO), N_(P_ALLOC), N_(P_DETUNE), N_(P_SLCR), N_(P_SLPAT), N_(P_SLRATE), N_(P_SLDEPTH), N_(P_CHORD),
    N_(P_TFLT), N_(P_STRUM), N_(P_VLEAD), N_(P_ITYPE), N_(P_IA), N_(P_IB), N_(P_IC), N_(P_IMIX), N_(P_FTYPE),
    N_(P_ESYNC), N_(P_LSYNC), N_(P_LTRIG), N_(P_LPOL), N_(P_E0), N_(P_E1), N_(P_E2), N_(P_E3), N_(P_E4), N_(P_E5),
    N_(P_E6), N_(P_E7),
    N_(G_BPM), N_(G_SWING), N_(G_CLOCK), N_(G_TUNE), N_(G_DTIME), N_(G_DFDBK), N_(G_DCOLOR), N_(G_DMIX), N_(G_RSIZE),
    N_(G_RDAMP), N_(G_CRATE), N_(G_CDEPTH), N_(G_MIDI), N_(G_SYNC), N_(G_ROUTE), N_(G_SLOT), N_(G_LOAD), N_(G_SAVE),
    N_(G_CLRSEQ), N_(G_INITSND), N_(G_DRCH), N_(G_DRLVL), N_(G_DRREV), N_(G_DUST), N_(G_DUCK), N_(G_FILT), N_(G_ROLL),
    N_(G_NEWPRJ), N_(G_DRDLY), N_(G_CH1), N_(G_CH2), N_(G_CH3), N_(G_CHOTH), N_(G_TXSRC), N_(G_TXLVL), N_(G_TXTONE),
    N_(G_TXMOVE), N_(G_TXRATE), N_(G_TXWHEN), N_(G_TXDUCK), N_(G_BEND), N_(G_FXCH), N_(G_DRMAP), N_(G_RMCH),
    N_(G_CLKOUT), N_(G_FXFADE),
};
#undef N_
WASM_EXPORT("emu_nome") const char *emu_nome(uint32_t k) { return k < NELEM(EMU_NOMES) ? EMU_NOMES[k].nome : 0; }
WASM_EXPORT("emu_nome_id") uint32_t emu_nome_id(uint32_t k) { return k < NELEM(EMU_NOMES) ? EMU_NOMES[k].id : 0xFFFFu; }

WASM_EXPORT("emu_tp") int32_t emu_tp(uint32_t t, uint32_t id) { return trk[t % (NTRK + 1u)].p[id % P_COUNT]; }   /* (4: o som da mão direita) */
WASM_EXPORT("emu_gp") int32_t emu_gp(uint32_t id) { return song.g[id % G_COUNT]; }
WASM_EXPORT("emu_lim") int32_t emu_lim(uint32_t t, uint32_t id, uint32_t q)   /* t 255: global; q 0 mínimo, 1 máximo, 2 padrão */
{
    const param_desc_t *d = t == 255u ? &GP[id % G_COUNT] : track_desc(&trk[t % NTRK], id % P_COUNT);
    return q == 0u ? d->min : q == 1u ? d->max : d->def;
}
WASM_EXPORT("emu_titulo") const char *emu_titulo(void) { return cur_page()->title; }   /* a página aberta */
WASM_EXPORT("emu_aviso") const char *emu_aviso(void) { return ui.msg_t ? ui.msg : ""; }
WASM_EXPORT("emu_som") const char *emu_som(uint32_t t)                                  /* o som da faixa */
{
    const track_t *k = &trk[t % NTRK];
    if (is_drum(k))
        return DRUM_KIT_NAMES[drum_kit()];
    return ENGINES[k->eng_req % NENGINES]->npresets ? ENGINES[k->eng_req % NENGINES]->presets[k->preset].name : "";
}
WASM_EXPORT("emu_motor_nome") const char *emu_motor_nome(uint32_t e) { return N_ENGNAME[e % NENGINES]; }
enum { LE_TOCA, LE_REC, LE_FAIXA, LE_OITAVA, LE_SOLO, LE_CAMADA, LE_TRAVA, LE_MENU, LE_INICIO, LE_PEDAL, LE_PEDAL_QUER,
       LE_ARREMESSO, LE_ARMADO, LE_LIVRE, LE_PRONTAS, LE_MUSICA, LE_TOCANDO_PARTE, LE_FILL, LE_FILL_BAR, LE_TAMBOR_MUDO,
       LE_BATIDA, LE_POS, LE_VIS, LE_VIS_ESTILO, LE_APRENDE, LE_TAMBOR, LE_DESFAZER, LE_CPU, LE_PRESET_POS, LE_VOZES,
       LE_FAVORITOS, LE_MEUS_SONS, LE_FILA, LE_PARADO, LE_MS, LE_FICHA, LE_CONTAGEM, LE_MASTER, LE_MENU_SEL,
       LE_SREC, LE_DRUM_PAG, LE_GOLPES, LE_FORCA, LE_NOTA, LE_CANETA, LE_AJUSTES, LE_LUZES, LE_ESTOURO, LE_FAMILIA, LE_PAG_POS, LE_PAG_N, LE_CURSOR, LE_NOTA_FORCA,
       LE_NOTA_DURA, LE_TAMBOR_PASSO, LE_HOME_N, LE_CAMADAS, LE_ZOOM, LE_CONJUNTO, LE_TOC0, LE_TOC1, LE_TOC2, LE_TOC3, LE_TOC4, LE_MEU0, LE_MEU1, LE_MEU2, LE_MEU3, LE_ENERGIA, LE_PERSONAL, LE_TECLA, LE_MAOS, LE_VOL, LE_OITCRI, LE_VOZPOR, LE_GRUPO, LE_AVISO, LE_DEDILHA, LE_ACORDE, LE_BAL, LE_NOTA_TECLA, LE_MAOS_MODO, LE_LIMITE, LE_INSTRUMENTO, LE_AREIA, LE_SOME, LE_CRESCE, LE_CEDO, LE_ESTILO, LE_VERSAO, LE_DESENHO, LE_PONTOS };
WASM_EXPORT("emu_le") int32_t emu_le(uint32_t i)
{
    uint32_t a, b, n = 0;
    switch (i) {
    case LE_TOCA: return song.playing;
    case LE_REC: return song.rec;
    case LE_FAIXA: return song.sel;
    case LE_OITAVA: return song.octave;
    case LE_SOLO: return song.solo;
    case LE_CAMADA: return ui.layer;
    case LE_TRAVA: return ly_lock;
    case LE_MENU: return ui.menu;
    case LE_INICIO: return ui.home || cur_page()->scope == SC_TRK;
    case LE_PEDAL: return punch_cur;
    case LE_PEDAL_QUER: return punch_req;
    case LE_ARREMESSO: return thr_req;
    case LE_ARMADO: return rec_wait;
    case LE_LIVRE: return ft_on;
    case LE_PRONTAS: return (int32_t)arrangement_ready();
    case LE_MUSICA: return arrangement_enabled;
    case LE_TOCANDO_PARTE: return live_sec;
    case LE_FILL: return fill_now;
    case LE_FILL_BAR: return fill_arm || fill_bar_on;
    case LE_TAMBOR_MUDO: return drum_mute;
    case LE_BATIDA: return (int32_t)clk_beat;
    case LE_POS: return (int32_t)(clk_pos / (BEAT_U / 960u));
    case LE_VIS: return vis_on;
    case LE_VIS_ESTILO: return vis_style;
    case LE_APRENDE: return 0;                        /* (0.5: o MIDI LEARN saiu) */
    case LE_TAMBOR: return drum_lane;
    case LE_DESFAZER: return undo.valid | undo.undone << 1;
    case LE_CPU: return 0;
    case LE_PRESET_POS: return (int32_t)preset_pos(&a);
    case LE_VOZES:
        for (a = 0; a < NPART; a++)
            for (b = 0; b < NVOICE; b++)
                n += trk[a].v[b].active && trk[a].v[b].gate;
        return (int32_t)n;
    case LE_FAVORITOS: { uint32_t f[FAV_N]; return (int32_t)fav_list(f); }
    case LE_MEUS_SONS: return (int32_t)up_count();
    case LE_FILA: return chain_n;
    case LE_PARADO: return emu_parado;
    case LE_MS: return (int32_t)fm1_ms;
    case LE_FICHA: return ui.sheet;
    case LE_CONTAGEM: return ci_on;
    case LE_MASTER: return (int32_t)song.master_q12;
    case LE_MENU_SEL: return ui.menu_sel;
    case LE_SREC: return srec;
    case LE_DRUM_PAG: return drum_page;
    case LE_GOLPES: return (int32_t)drums.age;          /* quantos tambores já bateram */
    case LE_FORCA:                                      /* a força do último tambor */
        for (a = 0, b = 0; a < NDRUM; a++)
            if (drums.v[a].age >= drums.v[b].age)
                b = a;
        return drums.v[b].vel;
    case LE_NOTA: {                                     /* a nota mais nova da faixa escolhida */
        const track_t *t = TSEL;
        for (a = 0, b = 0; a < NVOICE; a++)
            if (t->v[a].age >= t->v[b].age)
                b = a;
        return t->v[b].note;
    }
    case LE_CANETA: return pen_lane;
    case LE_AJUSTES: return (int32_t)(settings.lowcut | settings.palette << 1 | settings.zoom << 5);
    case LE_LUZES: return (int32_t)lights_word();
    case LE_ESTOURO: return (int32_t)emu_estouro;
    case LE_FAMILIA: return cur_page()->fam;            /* FAM_*: de que botão é a página aberta */
    case LE_PAG_POS: return (int32_t)page_pos(&a);      /* em que página do botão estou (1, 2, ...) */
    case LE_PAG_N: page_pos(&a); return (int32_t)a;     /* quantas ele tem agora */
    case LE_CURSOR: return ui.cursor;
    case LE_NOTA_FORCA: return step_on(&TSEL->step[ui.cursor]) ? (int32_t)note_force(&TSEL->step[ui.cursor], ui.note_k) : -1;
    case LE_NOTA_DURA: return is_drum(TSEL) ? 0 : (int32_t)note_span(TSEL, ui.cursor);
    case LE_TAMBOR_PASSO: return drum_cursor;
    case LE_HOME_N: return cur_page()->graph == GR_BROWSE ? 1 : criador_aberto() ? 2 : cur_page()->scope == SC_TRK ? 0 : -1;   /* a tela de HOME */
    case LE_CAMADAS: return cam_shown();
    case LE_ZOOM: return (int8_t)ui.zoom;
    case LE_CONJUNTO: return knob_conj;
    case LE_TOC0: case LE_TOC1: case LE_TOC2: case LE_TOC3: case LE_TOC4: return toc[i - LE_TOC0];
    case LE_MEU0: case LE_MEU1: case LE_MEU2: case LE_MEU3: return knob_meu[i - LE_MEU0];
    case LE_ENERGIA: return energia;
    case LE_PERSONAL: return kp_on;
    case LE_TECLA:                                      /* a primeira tecla apertada: a nota, e quantas (x 256) */
        for (a = 0; a < 27u && !((fm1_in.notes >> a) & 1u); a++)
            ;
        return a < 27u ? kb_nt[a][0] | kb_n[a] << 8 : 0;
    case LE_MAOS: return split_on | mao_trk << 1 | mao_lado << 4 | split_key << 8 | (int32_t)TMAO->eng_req << 16 | (int32_t)TMAO->preset << 24;   /* teclado dividido */
    case LE_VOL: return toc[TOC_VOL];
    case LE_OITCRI: return tc_oit();
    case LE_VOZPOR:                                     /* vozes que soam em cada faixa, um dígito por faixa (1, 10, 100; 1000 o som da direita) */
        for (a = 0, n = 0; a < NSOM; a++)
            for (b = 0; b < NVOICE; b++)
                n += (som_de(a)->v[b].active && som_de(a)->v[b].gate) * (a == 0u ? 1u : a == 1u ? 10u : a == 2u ? 100u : 1000u);
        return (int32_t)n;
    case LE_GRUPO: return (int32_t)som_grupo(song.sel);
    case LE_AVISO: return trk_aviso;
    case LE_DEDILHA: return toc[TOC_DED];
    case LE_ACORDE:                                     /* as notas (até 4, um byte cada) da primeira tecla apertada */
        for (a = 0; a < 27u && !((fm1_in.notes >> a) & 1u); a++)
            ;
        for (b = 0; a < 27u && b < kb_n[a] && b < 4u; b++)
            n |= (uint32_t)kb_nt[a][b] << (8u * b);
        return (int32_t)n;
    case LE_BAL: return TSOM->bal;                      /* o BALANÇO do som escolhido (LFO 3) */
    case LE_NOTA_TECLA: return tecla_nota;
    case LE_MAOS_MODO: return maos_modo;            /* (0.5, etapa 2b) MÃOS: 0 esquerda, 1 as duas, 2 direita */
    case LE_INSTRUMENTO: { int32_t q; uint32_t t = mt_qual(&q); return is_drum(TSEL) ? 0 : t != MI_BAIXO && (t != MI_NADA || TSOM->eng_req == 7u); }   /* (0.5, etapa 3) o som escolhido tem desenho de instrumento (HOME 2 e VCO) */
    case LE_LIMITE: return lim_dac.g ? lim_dac.g : 32768;               /* (0.5, etapa 3) o ganho do limitador da saída agora: 32768 = não está agindo */
    case LE_AREIA: { int32_t q; return !is_drum(TSEL) && mt_qual(&q) == MI_NADA && mt_areia(); }   /* (0.5, etapa 3b) a HOME 2 mostra a areia neste som */
    case LE_SOME: return tc.some;                   /* (0.5, etapa 4) HOME 3: quanto a legenda já desceu e quanto a faixa escolhida cresceu, 0 a 4096 */
    case LE_CRESCE: return tc.cresce;
    case LE_CEDO: return cri.cedo;
    case LE_ESTILO: return cri_estado.ligado ? cri_estado.estilo : -1;
    case LE_VERSAO: return cri_estado.ligado ? (int32_t)(cri.f - CRI_F) : -1;      /* a ficha tocando: a do ANIME calmo vem depois da lista */
    case LE_DESENHO: { int32_t q; uint32_t e = TSOM->eng_req, t = mt_qual(&q); return is_drum(TSEL) ? -1 : (int32_t)(t ? t * 8u + (e >= ENGI_PIANO ? 0u : (uint32_t)q) : 100u + e); }   /* (0.5, etapa 9a) a família do desenho da VCO */
    case LE_PONTOS: return rod[0].n;                /* e quantos pontinhos o KNOB 1 mostra; 0: a régua */
    default: return 0;
    }
}
/* um passo da faixa t. Faixa comum: q 0 nota 1, 1 quantas notas, 2 tempo (0 nota, 1 ligada, 2 pausa), 3 marcas, 4 repetições,
 * 5 empurrão, 6 condição, 7 forças. Bateria: q 0 os tambores (bits), 4 repetições do tambor 0 a 3, 5, 6, 7 iguais. q 8: a força (1 a 127); 10 a 13: as quatro notas */
WASM_EXPORT("emu_passo") int32_t emu_passo(uint32_t t, uint32_t i, uint32_t q)
{
    const track_t *k = &trk[t % NTRK];
    i %= NSTEP;
    if (q == 5u)
        return k->micro[i];
    if (q == 6u)
        return (int32_t)step_fill(k, i);
    if (is_drum(k))
        return q == 0u ? (int32_t)dstep_mask(&k->dstep[i]) : q == 4u ? k->dstep[i].rat[0] : q == 7u ? k->dstep[i].lvl[0] : 0;
    return q == 0u ? k->step[i].note[0] : q == 1u ? k->step[i].n : q == 2u ? k->step[i].time : q == 3u ? k->step[i].flags :
           q == 4u ? k->step[i].rat : q == 7u ? k->step[i].lvl : q == 8u ? k->step[i].vel : q >= 10u && q < 14u ? k->step[i].note[q - 10u] : 0;
}
WASM_EXPORT("emu_travas") int32_t emu_travas(uint32_t t)   /* quantas travas de parâmetro a faixa tem */
{
    uint32_t i, n = 0;
    for (i = 0; i < NLOCK; i++)
        n += trk[t % NTRK].lock[i].step != LOCK_FREE;
    return (int32_t)n;
}
WASM_EXPORT("emu_tambor") int32_t emu_tambor(uint32_t l, uint32_t q) { return q ? drum_dec[l % DRUM_LANES] : drum_tune[l % DRUM_LANES]; }

/* --------------------------------------------------- preparo (roteiros) --- */
WASM_EXPORT("emu_tp_set") void emu_tp_set(uint32_t t, uint32_t id, int32_t v)
{
    const param_desc_t *d = track_desc(&trk[t % NTRK], id % P_COUNT);
    trk[t % NTRK].p[id % P_COUNT] = (int16_t)clamp(v, d->min, d->max);
}
WASM_EXPORT("emu_gp_set") void emu_gp_set(uint32_t id, int32_t v) { song.g[id % G_COUNT] = (int16_t)clamp(v, GP[id % G_COUNT].min, GP[id % G_COUNT].max); }
WASM_EXPORT("emu_motor") void emu_motor(uint32_t t, uint32_t e, uint32_t preset)
{
    if (t >= NPART)
        return;
    set_engine_of(&trk[t], e);
    if (preset)
        apply_preset_to(&trk[t], preset);
}
WASM_EXPORT("emu_nsons") uint32_t emu_nsons(uint32_t e) { return ENGINES[e % NENGINES]->npresets; }
WASM_EXPORT("emu_limpa") void emu_limpa(uint32_t t) { track_defaults_steps(&trk[t % NTRK]); }
WASM_EXPORT("emu_nota_set") void emu_nota_set(uint32_t t, uint32_t i, uint32_t notas, uint32_t dura)   /* até 4 notas (um byte cada), dura passos */
{
    track_t *k = &trk[t % NTRK];
    step_t *s = &k->step[i % NSTEP];
    uint32_t j;
    if (is_drum(k))
        return;
    memset(s, 0, sizeof *s);
    for (; notas && s->n < 4u; notas >>= 8)
        s->note[s->n++] = (uint8_t)(notas & 127u);
    s->time = ST_NOTE;
    s->vel = 100;
    for (j = 1; j < dura && i + j < NSTEP; j++) {
        memset(&k->step[i + j], 0, sizeof *s);
        k->step[i + j].time = ST_TIE;
    }
    k->seq_active = 1;
}
WASM_EXPORT("emu_tambor_set") void emu_tambor_set(uint32_t i, uint32_t l, uint32_t forca) { dstep_set(&TDRUM->dstep[i % NSTEP], l, forca, 0); TDRUM->seq_active = 1; }
WASM_EXPORT("emu_micro_set") void emu_micro_set(uint32_t t, uint32_t i, int32_t v) { trk[t % NTRK].micro[i % NSTEP] = (int8_t)clamp(v, MICRO_MIN, MICRO_MAX); }
WASM_EXPORT("emu_acel") void emu_acel(uint32_t ligada) { knob_accel_off = (uint8_t)!ligada; }                    /* o ajuste do menu KNOB ACCEL */
WASM_EXPORT("emu_adianta") void emu_adianta(uint32_t ms) { fm1_ms += ms; emu_samples += (uint64_t)ms * FS / 1000u; }   /* como se o aparelho estivesse ligado há mais tempo */
WASM_EXPORT("emu_regra_set") void emu_regra_set(uint32_t t, uint32_t i, uint32_t v) { step_fill_set(&trk[t % NTRK], i % NSTEP, v); }   /* 1: só na virada, 2: nunca na virada */
WASM_EXPORT("emu_rod") const char *emu_rod(uint32_t k) { return k < 4u ? rod[k].nome : rod[k & 3u].v; }   /* (0.5, etapa 3) o rodapé como está na tela: o nome do knob k; k + 4: o valor */
WASM_EXPORT("emu_sem_desenho") void emu_sem_des(uint32_t v) { emu_sem_desenho = (uint8_t)v; ui.force = 1; }   /* (0.5, etapa 3) HOME 2 sem o desenho: o teste separa o texto do desenho */
WASM_EXPORT("emu_mostra") void emu_mostra(uint32_t k) { ui.hot_col = (uint8_t)(k & 3u); ui.hot_t = 40; }   /* a tela destaca o knob, como quando ele gira */
/* a página i de PAGES: quantos knobs fora do ponto de partida (as marcas azuis do topo), e qual: bits 8 a 11 */
WASM_EXPORT("emu_mexida") int emu_mexida(uint32_t i)
{
    pk_t b;
    pk_knob_t o;
    uint32_t k, m = 0;
    b.de = 0;
    for (k = 0; i < NPAGES && k < 4u; k++)
        m |= (uint32_t)(pk_knob(&PAGES[i], k, &b, &o) && o.v != o.base) << (8u + k);
    return i < NPAGES ? (int)(m | pag_mexida(i, &b, 0)) : -1;
}
/* (0.5, etapa 15) o relógio da cena do criador, 1024 por tempo. v >= 0: põe a cena nele e no compasso da música, como se nunca tivesse andado parada */
WASM_EXPORT("emu_cena") uint32_t emu_cena(int32_t v)
{
    if (v >= 0) {
        tc.r = (uint32_t)v;
        tc.soma = tc.resto = tc.falta = 0;
    }
    return tc.r;
}
