/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reescrita para o RainFM */
/* SMK-37 PRO, a parte da tela (laço principal, incluída por felucca.c antes de ui_input.c): as luzes dos botões e dos
 * pads, os botões que o FM-1 não tem, K5 a K8, os faders, as rodas e o que os pads pedem à tela. */

static uint32_t keys_sounding(const track_t *t);     /* ui_input.c */
static void layer_unlock(void);
static int on_notes_page(void);
static void enc_drop(void);
static void tracks_edit(uint32_t slot, int32_t steps);
static int32_t accel(uint32_t role, int32_t s, int32_t range);
static void open_family(uint32_t fam);
static uint8_t smk_banco_k, smk_banco_f;             /* KNOB BANK, FADER BANK */
static int32_t smk_vibra;                            /* o vibrato posto por um knob ou fader (a roda soma) */
static int16_t smk_roda_x[2];                        /* onde as rodas estão: -8192..8192 e 0..127 */
#include "smk37_controles.c"

/* ---- luzes. Na UI, nl tem um bit por luz de botão (0..18) --- */
static void led_pos_init(void) {}
static void led_put(uint8_t *nl, uint32_t id, int on)
{
    if (id < SMK_NLUZ && on)
        nl[id >> 3] |= (uint8_t)(1u << (id & 7u));
}
/* a cor c na força f (0..256) */
UI_SMALL static uint32_t smk_luz(uint32_t c, uint32_t f)
{
    return ((c >> 16) * f >> 8) << 16 | ((c >> 8 & 255u) * f >> 8) << 8 | (c & 255u) * f >> 8;
}
/* a função do pad está valendo agora? (acende mais) */
UI_SMALL static int smk_pad_vale(const smk_pad_t *c)
{
    uint32_t f = c->a;
    if (c->tipo == PT_SOM)
        return !is_drum(TSEL) && TSOM->eng_req == c->a && TSOM->preset == c->b;
    if (c->tipo == PT_TAMBOR)
        return pad_lit[c->a & 15u] != 0u;
    if (c->tipo != PT_FUNCAO)
        return 0;
    if (f < PUNCH_NFX)
        return punch_req == (int8_t)f;
    if (f >= SF_MUDO && f < SF_MUDO + 4u)
        return trk[f - SF_MUDO].p[P_MUTE] != 0;
    if (f >= SF_SOLO && f < SF_SOLO + 4u)
        return song.solo >> (f - SF_SOLO) & 1u;
    if (f >= SF_FAIXA && f < SF_FAIXA + 4u)
        return song.sel == f - SF_FAIXA;
    if (f >= SF_PARTE && f < SF_PARTE + 4u)
        return live_sec == (int32_t)(f - SF_PARTE);
    return f == SF_PLAY ? song.playing : f == SF_REC ? song.rec || rec_wait : f == SF_VIRADA2 ? fill_arm != 0 : 0;
}
#define SMK_VOLTA_MS 2000u                           /* sem tocar num pad por tanto tempo, a luz volta a seguir a música */
UI_SMALL static void smk_leds(const uint8_t *nl, uint32_t keys, uint32_t guia)
{
    static const uint8_t BASE[3] = {8, 20, 48}, FORTE[3] = {96, 170, 255};
    static uint8_t nivel[4];
    static uint32_t nivel_t;
    uint32_t c, i, b = smk_ctl.brilho % 3u, anda = fm1_ms - nivel_t >= 16u;
    uint32_t grade = (uint32_t)(kb_grid || (ui.layer != LY_PLAY && ui.layer != LY_ERASE && ui.layer != LY_ROLL));
    int apaga = layer_now() == LY_ERASE, musica = song.playing && fm1_ms - smk_pad_ms >= SMK_VOLTA_MS && !grade && !apaga && !ct_shown() && !ui.menu;
    for (c = 0; c < SMK_NLUZ; c++)
        fm1_led[c] = (nl[c >> 3] >> (c & 7u)) & 1u;
    fm1_led[SMK_B_KNOBS] = smk_banco_k;
    fm1_led[SMK_B_SLIDERS] = smk_banco_f;
    fm1_led[SMK_L_REPETE] = layer_now() == LY_ROLL || toc[TOC_REPETE] != 0;
    fm1_led[SMK_L_ACORDE] = toc[TOC_ACORDE] != 0;
    if (ct_shown() && ct.sel == CT_GERAL)
        fm1_led[panel.btn[B_EDIT]] = 1;
    smk_pad_firme = smk_ctl.igual ? 1u : smk_ctl.toque;
    smk_pad_escolhe = ly_bit[LY_ERASE];
    smk_pad_camadas = ly_bit[LY_FX] | ly_bit[LY_STEP] | ly_bit[LY_SCALE] | ly_bit[LY_MIX] | ly_bit[LY_SONG];
    smk_pad_grade = (uint8_t)(kb_grid || (ly_lock != LY_PLAY && ly_lock != LY_ERASE && ly_lock != LY_ROLL));
    for (i = 0; i < 16u; i++) {                      /* PARA seguro: o pad apaga o som dele, a nota dele, ou os toques gravados dele */
        const smk_pad_t *q = &smk_ctl.pad[smk_pad_banco][i];
        smk_pad_apaga[i] = (uint8_t)(q->tipo == PT_NOTA ? 0u : is_drum(TSEL) ? 1u + key_of_white(q->tipo == PT_TAMBOR ? q->a : i ^ 8u) : 1u + key_of_white(i));
        if (ly_lock == LY_ERASE)
            smk_pad_apaga[i] = 0;
    }
    if (anda)
        nivel_t = fm1_ms;
    for (c = 0; c < 4u; c++) {                       /* quanto cada faixa toca, caindo */
        uint32_t v = 0;
        if (c == TRK_DRUM)
            v = keys_sounding(TDRUM) ? 255u : 0u;
        else
            for (i = 0; i < NVOICE; i++)
                v = trk[c].v[i].active && trk[c].v[i].gate ? 200u : v;
        if (trk_silent(&trk[c]))
            v = 0;
        nivel[c] = (uint8_t)(v > nivel[c] ? v : anda ? nivel[c] - nivel[c] / 6u - (nivel[c] != 0u) : nivel[c]);
    }
    for (i = 0; i < 16u; i++) {
        const smk_pad_t *q = &smk_ctl.pad[smk_pad_banco][i];
        uint32_t cor = smk_cor_de(q), t = 1u << key_of_white(i), f;
        if (grade) {                                 /* uma camada: o pad é o ladrilho dela, como a tela mostra */
            smk_pad_cor(i, keys & t ? smk_luz(SMK_COR[1].rgb, FORTE[b]) : guia & t ? smk_luz(0x0040FFu, FORTE[b] / 3u) : smk_luz(SMK_COR[1].rgb, BASE[b] / 2u + 2u));
            continue;
        }
        if ((smk_pad_aceso >> i) & 1u) {             /* tocado: a cor dele inteira, com branco */
            uint32_t v = smk_luz(cor, FORTE[b]), w = smk_luz(SMK_COR[1].rgb, FORTE[b] / 4u);
            f = v + w;                               /* (cada parte: até 255 + 63, contida abaixo) */
            f = ((v >> 16) + (w >> 16) > 255u ? 255u : (v >> 16) + (w >> 16)) << 16 |
                ((v >> 8 & 255u) + (w >> 8 & 255u) > 255u ? 255u : (v >> 8 & 255u) + (w >> 8 & 255u)) << 8 |
                ((v & 255u) + (w & 255u) > 255u ? 255u : (v & 255u) + (w & 255u));
            smk_pad_cor(i, f);
            continue;
        }
        if (musica && smk_ctl.luz == SMK_LUZ_TEMPO) {          /* o compasso: um pad por semicolcheia, os quatro tempos marcados */
            uint32_t p = ((clk_beat & 3u) * 4u + clk_pos / (BEAT_U / 4u)) & 15u;
            f = p == i ? FORTE[b] : !(i & 3u) ? BASE[b] * 2u : BASE[b] / 2u;
            smk_pad_cor(i, smk_luz(p == i && !(i & 3u) ? 0x0040FFu : SMK_COR[1].rgb, f));
            continue;
        }
        if (musica && smk_ctl.luz == SMK_LUZ_FAIXAS) {         /* quatro pads por faixa: enchem com o que ela toca */
            uint32_t k = (i & 7u) >> 1, d = (i & 1u) + (i < 8u ? 2u : 0u);
            f = nivel[k] > d * 56u ? FORTE[b] * nivel[k] / 255u : BASE[b] / 3u + 1u;
            smk_pad_cor(i, smk_luz(k == song.sel ? 0x0040FFu : SMK_COR[1].rgb, f));
            continue;
        }
        f = smk_pad_vale(q) ? FORTE[b] * 2u / 3u : BASE[b];
        if (ct_shown() && ct.sel == i)               /* na HOME CONTROLES, o escolhido respira */
            f = BASE[b] + (uint32_t)(tl_sen((int32_t)(fm1_ms / 2u)) + 32768) * (FORTE[b] - BASE[b]) / 65536u;
        if (apaga)
            f = f / 2u + 2u;
        smk_pad_cor(i, smk_luz(cor, f));
    }
}

/* ---- o que os pads pediram ao laço principal: troca de som e funções --- */
UI_SMALL static void smk_faz(uint32_t f)
{
    if (f >= SF_MUDO && f < SF_MUDO + 4u) {
        trk[f - SF_MUDO].p[P_MUTE] = (int16_t)!trk[f - SF_MUDO].p[P_MUTE];
        ui_say(trk[f - SF_MUDO].p[P_MUTE] ? "MUDA: " : "TOCA: ", PT_FAIXA[f - SF_MUDO]);
    } else if (f >= SF_SOLO && f < SF_SOLO + 4u)
        song.solo ^= (uint8_t)(1u << (f - SF_SOLO));
    else if (f >= SF_PARTE && f < SF_PARTE + 4u)
        layer_key(LY_SONG, key_of_white(f - SF_PARTE), 1);
    else if (f >= SF_FAIXA && f < SF_FAIXA + 4u) {
        if (!ft_on)
            track_select(f - SF_FAIXA);
    } else
        switch (f) {
        case SF_VIRADA2: layer_key(LY_MIX, key_of_white(9), 1); break;
        case SF_BATE: tap_tempo(); break;
        case SF_PLAY: toca_ou_para(); break;
        case SF_REC: rec_toggle(); break;
        case SF_SOMMAIS: presets_gira(1); break;
        case SF_SOMMENOS: presets_gira(-1); break;
        case SF_OITMAIS: sd_gira(SD_OITAVA, 1); break;
        case SF_OITMENOS: sd_gira(SD_OITAVA, -1); break;
        case SF_DESFAZ: ui_message(undo_swap(0) ? "DESFEITO" : "NADA PARA DESFAZER"); break;
        case SF_REFAZ: ui_message(undo_swap(1) ? "REFEITO" : "NADA PARA REFAZER"); break;
        case SF_CRESCE: energia_anda(1); break;
        case SF_DESCE: energia_anda(-1); break;
        default: break;
        }
    ui.force = 1;
}
UI_SMALL static void smk_pedidos(void)
{
    char b[13];
    while (smk_uq_r != smk_uq_w) {
        uint32_t e = smk_uq[smk_uq_r % SMK_UQ];
        smk_uq_r++;
        if (e == SMK_UQ_CHEIO)
            ui_message("PADS: GRAVAÇÃO CHEIA");
        else if (e == SMK_UQ_VAZIO)
            ui_message("PAD SEM SOM GUARDADO");
        else if (e == SMK_UQ_COMECE)
            ui_message("COMECE POR UM TAMBOR");
        else if (e == SMK_UQ_BATERIA) {              /* (o resto de track_select, que o contexto do som não pode fazer) */
            ui.entry_open = 0, ui.cursor = 0, ui.bank = 0;
            sync_reload = 1, ui.force = 1;
            ui_message("GRAVANDO A BATERIA");
        }
        else if (e >> 24 == PT_FUNCAO)
            smk_faz(e & 255u);
        else if (is_drum(TSEL))
            ui_message("ESCOLHA UMA FAIXA 1 A 3");
        else {
            uint32_t total, n[FAV_N];
            preset_pos(&total);
            preset_go(fav_list(n) + smk_banco_de(e >> 8 & 255u, e & 255u));
            smk_som_nome(e >> 8 & 255u, e & 255u, b);
            ui_message(b);
        }
    }
}

/* ---- no começo de ui_input: os botões que o FM-1 não tem e K5 a K8. smk_usado soma-se às bordas das teclas em layers_input:
 * a camada segura foi usada, então soltar o botão não é um toque --- */
static uint32_t smk_usado, smk_tocados;
static uint8_t smk_roda_usa;                         /* a roda da esquerda está com um efeito ligado (smk_rodas) */
static uint8_t smk_seguiu, smk_banco_b;             /* KNOB / FADER BANK seguros: já trocaram o banco dos pads; quais estão apertados */
static int16_t smk_extra[4];                         /* os cliques de K5 a K8 desta volta (a HOME CONTROLES os lê) */
UI_SMALL static int smk_so_navega(void)              /* aqui K5, K6 e K7 são sempre SELECT, PRESETS e ALGORITHM */
{
    return ui.menu || aj_shown() || layer_now() != LY_PLAY || ly_lock != LY_PLAY || ui.hold_kind || ui.home_t0 || cam_on || kp_on || rec_wait || ft_on ||
           criador_aberto() || on_song_page() || on_drum_page() || on_notes_page() || vis_shown();
}
UI_SMALL static void smk_home_anda(int32_t d)        /* < e > nas HOMES */
{
    int32_t n = clamp((int32_t)(criador_aberto() ? 2u : home_n == 3u ? 3u : cur_page()->graph == GR_BROWSE ? 1u : 0u) + d, 0, 3);
    if (criador_aberto() && d)
        tc_fecha();
    if (n == 3)
        ct_abre();
    else if (n)
        home_vai((uint32_t)n);
    else
        go_home();
}
UI_SMALL static void smk_acorde(uint32_t p)          /* CHORD: um toque troca o acorde de TOCAR; seguro, um acorde enquanto dura */
{
    static uint32_t t0;
    static uint8_t est, era;                         /* 1 apertado, 2 já vale o seguro */
    static const char *const N[6] = {"ACORDE: NÃO", "ACORDE: TRÍADE", "ACORDE: SÉTIMA", "ACORDE: NONA", "ACORDE: SUS4", "ACORDE: QUINTA"};
    uint32_t seguro = fm1_in.buttons >> SMK_L_ACORDE & 1u;
    if (p) {
        est = 1, t0 = fm1_ms, era = (uint8_t)toc[TOC_ACORDE];
        if (is_drum(TSEL)) {
            est = 0;
            ui_message("A BATERIA NÃO TEM ACORDE");
        }
    }
    if (est == 1u && seguro && fm1_ms - t0 >= 250u) {
        est = 2;
        if (!era)
            toc[TOC_ACORDE] = 1;
    }
    if (est && !seguro) {
        if (est == 2u)
            toc[TOC_ACORDE] = era;
        else {
            toc[TOC_ACORDE] = (int16_t)((era + 1) % 6);
            ui_message(N[toc[TOC_ACORDE] % 6]);
            if (toc[TOC_ACORDE] && (TSEL->p[P_VOICE] != V_POLY || TSEL->p[P_CHORD]))
                ui_message(TSEL->p[P_CHORD] ? "A FAIXA JÁ TEM ACORDE" : "SOM DE UMA NOTA SÓ");
        }
        est = 0;
    }
}
static uint8_t smk_rep;                              /* quem segura a camada de ARP: 1 NOTE REPEAT, 2 ele como LFO, 3 ele, que acabou de desligar */
static uint32_t smk_rep_t;
UI_SMALL static int smk_toque_camada(uint32_t layer) /* layer_tap: 1 se o toque é daqui */
{
    if (layer == LY_ROLL && smk_rep) {               /* NOTE REPEAT: um toque curto liga, na velocidade de K1; segurar não deixa nada ligado */
        if (smk_rep == 1u && fm1_ms - smk_rep_t < SHOW_MS) {
            toc[TOC_REPETE] = (int16_t)(song.g[G_ROLL] < 2 ? song.g[G_ROLL] + 2 : 4);
            ui_say("REPETE: ", N_ROLL[toc[TOC_REPETE] - 2]);
        }
        return 1;
    }
    if (layer == LY_ERASE && ct_shown()) {           /* PARA na HOME CONTROLES: os ajustes dela */
        ct_geral();
        return 1;
    }
    if (layer == LY_ERASE && !criador_aberto()) {    /* PARA: EDIT, ENV, LFO e de volta */
        uint32_t f = ui.home ? FAM_TRK : cur_page()->fam;
        open_family(f == FAM_EDIT ? FAM_ENV : f == FAM_ENV ? FAM_LFO : FAM_EDIT);
        return 1;
    }
    if (layer == LY_MIX && !ui.home && cur_page()->fam == FAM_GLO) {               /* GLOBE na última página: o menu */
        uint8_t idx[16];
        int32_t cur;
        uint32_t n = page_lista(FAM_GLO, idx, &cur);
        if (cur >= 0 && (uint32_t)cur + 1u >= n) {
            ui.menu = 1, ui.menu_sel = 0, ui.confirm = 0, ui.force = 1;
            song.seq_mode = 0;
            return 1;
        }
    }
    return 0;
}
UI_SMALL static void smk_entrada(uint32_t *pressed)
{
    uint32_t p = *pressed, k, para = fm1_in.buttons & ly_bit[LY_ERASE];
    int32_t s, d;
    smk_usado = smk_roda_usa ? 1u << 31 : 0u;                  /* (FX seguro e a roda usada: soltar FX não é um toque) */
    smk_tocados = smk_pads_pega(&smk_pad_tocado);
    if (p || smk_tocados)
        ui_input_ms = fm1_ms;
    if (smk_tocados && layer_now() != LY_PLAY)
        smk_usado = 1u << 31;
    smk_ctl_tela = (uint8_t)(ct_shown() && ui.layer == LY_PLAY && layer_now() == LY_PLAY && smk_pad_seguros);
    if (p & (1u << SMK_B_ESQ | 1u << SMK_B_DIR)) {
        d = (p >> SMK_B_DIR) & 1u ? 1 : -1;
        if (fm1_in.buttons & (1u << SMK_B_KNOBS | 1u << SMK_B_SLIDERS)) {          /* KNOB BANK ou FADER BANK seguro: o banco dos pads */
            char b[2] = {'A', 0};
            smk_pad_banco = (uint8_t)clamp((int32_t)smk_pad_banco + d, 0, (int32_t)SMK_NBANCO - 1);
            b[0] = (char)('A' + smk_pad_banco);
            ui_say("PADS: BANCO ", b);
            smk_seguiu = 1;
        } else if (aj_shown() || ui.menu) {
            smk_nav[EN_SELECT] = (int16_t)(smk_nav[EN_SELECT] + d);
        } else if (fm1_in.buttons & ly_bit[LY_STEP]) {         /* SEQ seguro: a página de passos */
            ui.step_page = (uint8_t)clamp((int32_t)ui.step_page + d, 0, (int32_t)((trk_len(TSEL) + 15u) / 16u) - 1);
            smk_usado = 1u << 31;
        } else if (layer_now() == LY_PLAY) {
            if (vis_shown())
                vis_select(d);
            else if (cam_on || kp_on || rec_wait || ft_on)
                ;
            else if (on_drum_page() || on_song_page())
                smk_nav[EN_SELECT] = (int16_t)(smk_nav[EN_SELECT] + d);
            else if (!ui.home && cur_page()->fam == FAM_TRK)
                smk_home_anda(d);
            else
                page_walk(d);
        }
        ui.force = 1;
    }
    /* KNOB BANK e FADER BANK: ao soltar, se não serviram para trocar o banco dos pads */
    if (p & (1u << SMK_B_KNOBS | 1u << SMK_B_SLIDERS))
        smk_seguiu = 0, smk_banco_b |= (uint8_t)(p & 3u);
    if (smk_banco_b && !(fm1_in.buttons & 3u)) {
        if (!smk_seguiu && !aj_shown()) {
            uint32_t ve = ct_shown();                          /* (na HOME CONTROLES, o banco aparece no título e já se edita) */
            if (smk_banco_b & 1u)
                smk_banco_k ^= 1u, ve ? ct_banco(CT_KNOB) : ui_message(smk_banco_k ? "K5 A K8: BANCO 2" : "K5 A K8: BANCO 1");
            if (smk_banco_b & 2u)
                smk_banco_f ^= 1u, ve ? ct_banco(CT_FADER) : ui_message(smk_banco_f ? "FADERS: BANCO 2" : "FADERS: BANCO 1");
            ui.force = 1;
        }
        smk_banco_b = 0;
    }
    /* CHORD e NOTE REPEAT: com PARA seguro, na ajuda, no menu e na criação são ENV e LFO (o FM-1 tem os dois botões) */
    if (p & 1u << panel.btn[B_ARP])
        smk_rep = 0;
    if (p & 1u << SMK_L_REPETE)
        smk_rep = 1, smk_rep_t = fm1_ms;
    if (aj_shown()) {                                          /* a AJUDA: cada um abre o capítulo dele */
        smk_aj = p >> SMK_L_ACORDE & 1u ? AJ_BTACORDE + 1u : p >> SMK_L_REPETE & 1u ? AJ_BTREPETE + 1u : p & 3u ? AJ_BANCOS + 1u : smk_tocados ? AJ_PADS + 1u : smk_aj;
        *pressed &= ~(1u << SMK_L_REPETE);
    }
    k = para || criador_aberto() || on_song_page();
    if (k && smk_rep == 1u && p & 1u << SMK_L_REPETE)
        smk_rep = 2;
    if (smk_rep == 1u && p & 1u << SMK_L_REPETE && !aj_shown() && toc[TOC_REPETE])       /* ligada: apertar desliga já */
        smk_rep = 3, toc[TOC_REPETE] = 0, ui_message("REPETE: NÃO");
    if (k && p & 1u << SMK_L_ACORDE)
        *pressed |= 1u << panel.btn[B_ENV];
    if (k && p & 1u << SMK_L_REPETE)
        *pressed = (*pressed & ~(1u << SMK_L_REPETE)) | 1u << panel.btn[B_LFO];
    smk_acorde(!k && !ui.menu && !aj_shown() && (p >> SMK_L_ACORDE & 1u));
    for (k = 0; k < 4u; k++) {                                 /* K5 a K8 */
        static const uint8_t EN[3] = {EN_SELECT, EN_PRESET, EN_ALGO};
        s = smk_extra[k] = (int16_t)fm1_enc_take(4u + k);
        if (!s)
            continue;
        ui_input_ms = fm1_ms;
        if (ct_shown() && ui.layer == LY_PLAY && layer_now() == LY_PLAY)
            continue;
        if (!smk_so_navega())
            sd_gira(smk_ctl.knob[smk_banco_k][k], s);
        else if (k < 3u)
            smk_nav[EN[k]] = (int16_t)(smk_nav[EN[k]] + s);
        else {
            sd_gira(SD_MASTER, s);
            if (aj_shown())
                smk_aj = AJ_MASTER + 1u;
        }
    }
    smk_pedidos();
    *pressed &= ~(15u | 1u << SMK_L_ACORDE);                   /* os quatro daqui, e CHORD */
}

/* ---- faders. Um fader só pega quando passa pelo valor que a coisa tem; se outra coisa muda o valor (um som novo, um projeto,
 * um knob), ele solta e espera passar de novo --- */
static struct { uint8_t pega, antes, d; int16_t pos; void *de; } smk_sl[4] SMK_BAIXA;
/* a posição q (0..127) em d. 1: feito */
UI_SMALL static void smk_poe(uint32_t d, int32_t q, int16_t *v, const param_desc_t *pd)
{
    if (d == SD_MASTER)
        smk_master = q * 1023 / 127;
    else if (d == SD_VIBRA)
        smk_vibra = q;
    else if (v)
        *v = (int16_t)(pd->min + (q * (pd->max - pd->min) + 63) / 127);
}
UI_SMALL static int32_t smk_onde(uint32_t d, const int16_t *v, const param_desc_t *pd)                 /* o valor de d como posição, -1 nenhum */
{
    return d == SD_MASTER ? smk_master * 127 / 1023 : d == SD_VIBRA ? smk_vibra : v && pd->max > pd->min ? (*v - pd->min) * 127 / (pd->max - pd->min) : -1;
}
UI_SMALL static void smk_faders(void)
{
    static uint8_t pronto;
    uint32_t i;
    int mudo = ct_shown() && ui.layer == LY_PLAY;              /* (na HOME CONTROLES mover só escolhe) */
    if (fm1_in.frames < 300u)                                  /* (as primeiras leituras assentam: ~0,5 s) */
        return;
    for (i = 0; i < 4u; i++) {
        uint32_t d = smk_ctl.fader[smk_banco_f][i];
        const param_desc_t *pd = 0;
        int32_t v = fm1_in.slider[i], a = smk_sl[i].antes, q, passo;
        int16_t *vp = sd_valor(d, &pd);
        smk_sl[i].antes = (uint8_t)v;
        if (!pronto)
            continue;
        q = smk_onde(d, vp, pd);
        if (smk_sl[i].d != d || smk_sl[i].de != (void *)vp || q != smk_sl[i].pos)
            smk_sl[i].pega = 0, smk_sl[i].d = (uint8_t)d, smk_sl[i].de = vp;
        if (v == a || q < 0 || mudo)
            continue;
        ui_input_ms = fm1_ms;
        if (aj_shown()) {
            if (tl_abs(v - a) > 2)                             /* (a mão, não o ruído) */
                smk_aj = AJ_FADERS + 1u;
            continue;
        }
        passo = d == SD_MASTER || !pd || pd->max - pd->min >= 127 ? 0 : 64 / (pd->max - pd->min);
        if (!smk_sl[i].pega && (tl_abs(v - q) <= passo || (a <= q ? v >= q : v <= q)))
            smk_sl[i].pega = 1;
        if (smk_sl[i].pega) {
            smk_poe(d, v, vp, pd);
            smk_sl[i].pos = (int16_t)smk_onde(d, vp, pd);
            sd_diz(d);
            ui.force = 1;
        } else {
            char b[6];
            fmt_int(b, q * 100 / 127);
            ui_say(v < q ? "SUBA ATÉ " : "DESÇA ATÉ ", b);
        }
    }
    pronto = 1;
}

/* ---- rodas (smk37_rodas.h; voice.c soma perf_bend e perf_modw na faixa escolhida). De fábrica: afinação e vibrato. Com outra
 * função: a da esquerda soma ao valor e volta a ele no meio; a da direita leva o valor de onde está até o máximo --- */
/* o recado de uma roda, igual ao de K5 a K8, com uma barra: a AFINAÇÃO sai do meio. novo 0: só o número muda, o tempo dele segue correndo */
UI_SMALL __attribute__((noinline)) static void smk_roda_diz(uint32_t i, int novo)
{
    char b[14];
    int32_t q;
    uint8_t t = ui.msg_t;
    if (!smk_roda_texto(i, b, &q))
        return;
    sd_recado(smk_ctl.roda[i], b);
    if (!novo)
        ui.msg_t = t;
    smk_aviso = (uint8_t)(i + 1u);
    smk_barra[0] = 0, smk_barra[1] = (uint8_t)(clamp(q, 0, 256) * 240 / 256);
    if (smk_ctl.roda[i] == SD_ENTORTA)
        q = q * 118 / 256, smk_barra[0] = (uint8_t)(119 + (q < 0 ? q : 0)), smk_barra[1] = (uint8_t)(tl_abs(q) + 2);
}
static void smk_rodas(void)
{
    static smk_pw_t pw;
    static smk_mw_t mw;
    static uint8_t ger, fx;                                    /* fx: a roda da esquerda é dos efeitos até voltar ao meio */
    static int8_t lado;                                        /* 1 em cima, -1 embaixo: o efeito que ela ligou */
    static int16_t era[2], visto[2], dito[2];                  /* visto: onde o recado abriu por último; dito: o que ele mostra */
    static struct { int16_t *v; int16_t base, pos; uint8_t d; } r[2];
    int32_t x[2], bend = 0, vib = 0;
    uint32_t i;
    int nova;
    if (fm1_in.frames < 300u)
        return;
    nova = ger != (uint8_t)(wcal_gen + 1u);
    if (nova) {
        ger = (uint8_t)(wcal_gen + 1u);
        memset(&pw, 0, sizeof pw);
        memset(&mw, 0, sizeof mw);
    }
    x[0] = smk_pw_bend(&pw, &wcal, fm1_in.roda[0], fm1_ms, SMK_BEND_ST, SMK_BEND_ST);                  /* -8192..8192 (1/4096 de semitom) */
    x[1] = smk_mw_val(&mw, &wcal, fm1_in.roda[1]);                                                    /* 0..127 */
    smk_roda_x[0] = (int16_t)x[0], smk_roda_x[1] = (int16_t)x[1];
    for (i = 0; i < 2u; i++)                                   /* a AJUDA: só ao mexer. A da direita fica onde a deixaram, e não pode prender a página */
        if (tl_abs(x[i] - era[i]) > (i ? 24 : 1500)) {
            era[i] = (int16_t)x[i];
            if (aj_shown())
                smk_aj = AJ_RODAS + 1u;
        }
    {   /* FX seguro (ou preso) e a roda da esquerda saindo do meio: um efeito para cima, outro para baixo, até ela voltar ou FX soltar. Enquanto
         * isso, e até o meio, ela não entorta a nota. Uma tecla ou um pad que já tenha um efeito manda: a roda não o troca nem o corta */
        int on = layer_now() == LY_FX;
        int32_t q = tl_abs(x[0]), l = !on || !fx || q < 1200 ? 0 : q > 2800 ? (x[0] > 0 ? 1 : -1) : lado;
        if (!x[0])
            fx = (uint8_t)on;
        if (l != lado) {
            fm1_irq_off();
            if (lado && punch.keybit == SMK_KB_RODA)
                punch.keybit = 0, punch_req = -1;
            if (l && punch_req < 0)
                punch.keybit = SMK_KB_RODA, punch_req = (int8_t)smk_roda_fx(l < 0);
            fm1_irq_on();
            lado = (int8_t)l;
            if (l && punch.keybit == SMK_KB_RODA)              /* o nome do efeito, enquanto ele dura */
                ui_message(RI_TOQUE[smk_roda_fx(l < 0)]), smk_aviso = 3, smk_barra[1] = 0;
        }
        if (smk_aviso == 3u) {
            ui.msg_t = lado && punch.keybit == SMK_KB_RODA ? 40 : 0;
            smk_aviso = ui.msg_t ? 3 : 0;
        }
        smk_roda_usa = l != 0;
        x[0] = fx ? 0 : x[0];
    }
    for (i = 0; i < 2u; i++) {
        uint32_t d = smk_ctl.roda[i];
        int32_t q = i ? x[1] * 256 / 127 : x[0] * 256 / (int32_t)(SMK_BEND_ST * 4096u), m;             /* -256..256 */
        const param_desc_t *pd = 0;
        int16_t *vp = d == SD_ENTORTA || d == SD_VIBRA || d == SD_MASTER ? 0 : sd_valor(d, &pd);
        if (r[i].v && (r[i].d != d || r[i].v != vp || *r[i].v != r[i].pos)) {                         /* trocou de dono, ou alguém mexeu no valor */
            if (*r[i].v == r[i].pos)
                *r[i].v = r[i].base;
            r[i].v = 0;
        }
        if (d == SD_ENTORTA)
            bend += i ? x[1] * (int32_t)(SMK_BEND_ST * 4096u) / 127 : x[0];
        else if (d == SD_VIBRA)
            vib += i ? x[1] : tl_abs(q) * 127 / 256;
        else if (vp) {
            if (!q) {                                                                                 /* no repouso: o valor de antes */
                if (r[i].v)
                    *vp = r[i].base, r[i].v = 0;
                continue;
            }
            if (!r[i].v)
                r[i].v = vp, r[i].base = r[i].pos = *vp, r[i].d = (uint8_t)d;
            m = r[i].base + (q > 0 ? (pd->max - r[i].base) * q : (r[i].base - pd->min) * q) / 256;
            *vp = r[i].pos = (int16_t)clamp(m, pd->min, pd->max);
        }
    }
    perf_bend = bend;
    perf_modw = clamp(vib + smk_vibra, 0, 127);
    for (i = 0; i < 2u; i++) {                                 /* o recado: só a mão o abre. Parada fora do zero, ou tremendo, a roda não o segura */
        int abre = tl_abs(x[i] - visto[i]) > (i ? 8 : 800);
        if (abre || nova)
            visto[i] = (int16_t)x[i];
        if (nova || !(abre || (ui.msg_t && smk_aviso == i + 1u && x[i] != dito[i])) || (ui.msg_t && (!smk_aviso || smk_aviso == 3u)) || ct_shown() ||
            smk_so_navega())
            continue;                                          /* (o recado de outro acaba primeiro) */
        dito[i] = (int16_t)x[i];
        smk_roda_diz(i, abre);
    }
}

/* ---- AJUSTE DOS CONTROLES (OCTAVE- + OCTAVE+ ao ligar, ou pelo menu): cada botão, cada knob, as rodas. 30 s sem nada:
 * fica como estava --- */
#define SMK_AJUSTE_MS 30000u
#ifndef SMK_ESPERA                                             /* (o emulador anda o tempo e as rodas aqui) */
#define SMK_ESPERA() fm1_wdt_feed()
#endif
static void smk_wcal_guarda(void);                             /* smk37_loja.c */
UI_SMALL static int smk_roda_passo(uint32_t r, const char *roda, const char *onde, int32_t *lo, int32_t *hi)
{
    uint32_t t0 = fm1_ms, t1 = 0, ok = 1u << panel.btn[B_OCTUP], rep = 0;
    tl_caixa(66, roda, 1);
    tl_caixa(98, onde, 2);
    tl_caixa(150, "E APERTE OCT+", 1);
    *lo = 1023, *hi = 0;
    fm1_input_edges(0);
    for (;;) {                                                 /* repouso: só as leituras depois do botão (o ruído) */
        int32_t v = fm1_in.roda[r];
        SMK_ESPERA();
        *lo = v < *lo ? v : *lo;
        *hi = v > *hi ? v : *hi;
        if (rep && fm1_ms - t1 >= 300u)
            return 1;
        if (!rep && (fm1_input_edges(0) & ok)) {
            rep = 1, t1 = fm1_ms;
            if (onde[0] != 'S')
                return 1;
            *lo = 1023, *hi = 0;
        }
        if (fm1_ms - t0 > SMK_AJUSTE_MS)
            return 0;
    }
}
UI_SMALL static void smk_rodas_ajuste(void)
{
    int32_t a, b, c, d, e, f;
    smk_wcal_t n = wcal;
    if (!smk_roda_passo(0, "RODA DE AFINAR", "SOLTE", &a, &b) || !smk_roda_passo(0, "RODA DE AFINAR", "TODA PARA BAIXO", &c, &d) ||
        !smk_roda_passo(0, "RODA DE AFINAR", "TODA PARA CIMA", &e, &f) || !smk_wcal_pitch(&n, a, b, c, f)) {
        ui_message("RODAS COMO ANTES");
        return;
    }
    if (!smk_roda_passo(1, "RODA DE MODULAR", "SOLTE EMBAIXO", &a, &b) ||
        !smk_roda_passo(1, "RODA DE MODULAR", "TODA PARA CIMA", &e, &f) || !smk_wcal_mod(&n, a, b, e))
        ui_message("SÓ A DE AFINAR");
    wcal = n;
    wcal_gen++;
    smk_wcal_guarda();
}
UI_SMALL static void panel_setup(void)
{
    const panel_t old = panel;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    tl_caixa(10, "CALIBRAR", 1);
    tl_caixa(34, "ACERTA AS RODAS", 1);
    panel = PANEL_DEFAULT;                                     /* (os botões e knobs do SMK-37 não mudam de lugar) */
    (void)old;
    layers_init();
    smk_rodas_ajuste();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}

/* uma vez por quadro, no laço principal */
static void smk_passo(void)
{
    smk_faders();
    smk_rodas();
    smk_pads_acende();
}
