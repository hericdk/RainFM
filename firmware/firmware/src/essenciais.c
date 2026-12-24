/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: o lado dos botões das funções essenciais (incluído por ui_layers.c). O lado do som está em seq.c.
 *   CAMADAS           PLAY segurado 1 s: o que cada faixa tem, calar e ouvir, desfazer e refazer o que foi gravado por cima
 *   PARAR             o segundo toque em PLAY também corta as notas presas, o eco e a sala
 *   ACERTAR NO TEMPO  SEQ, página 3: KNOB 1 a grade, KNOB 2 quanto; ou EDIT segurado + KNOB 4 (a bateria também). EDIT + OCT- volta
 *   DUAS MÃOS         SEL, página 3: liga, som da esquerda, som da direita, e a tecla em que divide (dois sons na mesma faixa)
 *   CRESCER e DESCER  SAVE segurado + tecla 10 / 9 */
#define SEGURA_MS 1000u
static uint8_t cam_on;                                      /* a tela das camadas (ui_input.c cam_input) */
static int aj_shown(void);                                  /* a ajuda (tela_ajuda.c) */
#if FELUCCA_CRIADOR
#define CRI_LIGADO cri_estado.ligado
#else
#define CRI_LIGADO 1
#endif
/* PLAY, uma vez por volta, antes de tudo. Vale ao SOLTAR: segurado 1 s, abre (ou fecha) as camadas, e a música fica como estava, tocando ou
 * parada. O segundo toque para e corta o que soa: notas presas, eco e sala, sem estalo (seq.c cala_block). Com REC armado e na contagem, o
 * aperto vale na hora; na gravação livre ele a fecha, como REC (seq.c ft_block). Tira de *pressed, ou põe de volta, o aperto */
UI_SMALL static void play_confere(uint32_t *pressed)
{
    static uint32_t t0;
    static uint8_t est;                                     /* 0 solto, 1 contando, 2 feito. (Nunca fm1_ms | 2: no aparelho isto roda
                                                             * várias vezes no mesmo ms, e um começo "no futuro" abria na hora) */
    uint32_t pb = 1u << panel.btn[B_PLAY];
    if (ui.menu || aj_shown()) {
        est = fm1_in.buttons & pb ? 2 : 0;
        return;
    }
    if (*pressed & pb && ft_owns_press())                   /* (este aperto fechou a gravação livre: ela já toca) */
        *pressed &= ~pb;
    if (*pressed & pb && !rec_wait && !ci_on)
        est = 1, t0 = fm1_ms, *pressed &= ~pb;
    if (!(fm1_in.buttons & pb)) {
        if (est == 1u) {
            if (song.playing)
                punch_req = -1, cala_req = 1;
            else
                *pressed |= pb;
        }
        est = 0;
    } else if (est == 1u && fm1_ms - t0 >= SEGURA_MS) {
        est = 2;                                            /* (só uma vez, até soltar) */
        cam_on = !cam_on, ui.force = 1;
    }
}

/* ---- acertar no tempo o que já foi gravado. Sempre a partir da cópia do desfazer: QUANTO em 0 traz tudo de volta */
static uint32_t qz_sess;
UI_SMALL static int tempo_vale(void) { return qz_sess && undo.valid && !undo.undone && undo.sess == qz_sess && undo.trk == song.sel; }
UI_SMALL static void tempo_gira(uint32_t k, int32_t s)      /* k 0: a grade, 1: quanto (s em passos do valor) */
{
    track_t *t = TSEL;
    if (song.playing && arrangement_enabled) {
        ui_message("PARE A MÚSICA ANTES");
        return;
    }
    if (!tempo_vale())
        qz_forca = 0;
    if (!k)
        qz_grade = (uint8_t)clamp(qz_grade + s, 0, 4);
    else
        qz_forca = (uint8_t)clamp(qz_forca + s, 0, 100);
    if (!tempo_vale()) {
        if (!qz_forca)
            return;
        qz_sess = (undo_sess += 4u) | 3u;
        undo_mark(t, qz_sess);
    }
    fm1_irq_off();
    k = tempo_acerta(t, qz_grade, qz_forca);
    fm1_irq_on();
    sync_reload = 1;
    if (qz_forca && !k)
        ui_message("JÁ ESTÁ NO TEMPO");
}

/* ---- teclado dividido: a faixa escolhida é a dividida, e as teclas estão livres para tocar */
UI_SMALL static void maos_confere(void)
{
    toc = toc_f[song.sel & 3u];                       /* (0.5, etapa 2b) TOCAR: os valores da faixa escolhida */
    split_vale = (uint8_t)(split_on && !ui.menu && !on_drum_page() && !criador_aberto() && song.sel == mao_trk &&
                           !(song.seq_mode && cur_page()->scope == SC_STEP));
}

/* ---- crescer e descer */
UI_SMALL static void energia_anda(int32_t d)
{
    static const char *const FALA[5] = {"SÓ O FUNDO", "DESCEU", "NORMAL", "CRESCEU", "NO MÁXIMO"};
    energia = (int8_t)clamp(energia + d, -2, 2);
    ui_message(FALA[energia + 2]);
}

