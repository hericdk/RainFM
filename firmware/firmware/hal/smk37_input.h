/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada e simplificada para o chuvaFM */
/* SMK-37 PRO: 37 teclas com força, 18 botões, 8 knobs, 19 luzes de botão, 16 pads, 4 sliders, 2 rodas, pedal e bateria.
 * Faz o papel de fm1_input.h e fm1_adc.h com as mesmas funções, para o resto do firmware não mudar.
 *
 * Fontes: [S] genkigenki/sloop-fm1 2cfc69409d firmware/hal/smk_input.h (GPL-3.0); [M] m-vave/smk37_open 931d8c0b8c
 * app/board/scan.c, usada só para conferir. tests/smk37_entrada_test.c compara as tabelas daqui com as de [M].
 *
 * Tempo: fm1_input_tick() roda a 10 kHz (TIMER5). Cada vez lê as linhas da coluna travada na vez anterior, trava a
 * palavra seguinte, pede a outra e faz uma leitura analógica. Um quadro = 16 vezes = 1,6 ms. Um giro analógico = 24
 * vezes = 2,4 ms. Código da matriz = coluna << 4 | linha. */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"
#ifdef SMK37_SIM                  /* testes e emulador: a placa de mentira; fm1_ticks() é de quem inclui */
#include "smk37_placa_sim.h"
#else
#include "fm1_time.h"
#include "smk37_regs.h"
#endif

#ifndef FM1_INPUT_IDLE
#define FM1_INPUT_IDLE() ((void)0)
#endif

#define FM1_NCOL 16u
#define FM1_NBTN 18u
#define SMK_NBOT 22u              /* os 18 e, sem contato, 20 ENV e 21 LFO (o PARA, o CHORD e a tela os apertam; e o MIDI) */
#define FM1_NKEY 37u
#define FM1_NENC 8u
#define SMK_NPAD 16u
#define SMK_NLUZ 19u
#define SMK_TECLA_F3 5u           /* as teclas 5..31 são as 27 do FM-1 (bits 0..26 de fm1_in.notes) */
enum { SMK_B_KNOBS = 0, SMK_B_SLIDERS = 1, SMK_B_ESQ = 2, SMK_B_DIR = 3, FM1_BTN_OCT_DOWN = 4, FM1_BTN_OCT_UP = 5 };
#define FM1_OCT_BOTH (1u << FM1_BTN_OCT_DOWN | 1u << FM1_BTN_OCT_UP)

/* ---- tabelas --- */
/* a palavra dos 595: bits 31..16 a coluna (uma só em baixo), 15..0 as luzes (baixo = acesa); bits 3..5 também são o
 * endereço do seletor analógico ([S]:55, [M] scan.c norscanio) */
#define SMK_COLUNA(c) (~(((c) & 8u ? 0x00010000u : 0x01000000u) << ((c) & 7u)))
/* tecla k: contato de cima, contato de baixo ([S]:57-64, [M] scan.c keymap) */
static const uint8_t SMK_TECLA[FM1_NKEY][2] = {
    {0x10, 0x52}, {0x20, 0x72}, {0x30, 0x92}, {0x40, 0xb2}, {0x50, 0xd2}, {0x60, 0xf2}, {0x70, 0xe2},
    {0x80, 0xc2}, {0x90, 0xa2}, {0xa0, 0x82}, {0xc0, 0x62}, {0xd0, 0x42}, {0xe0, 0x22}, {0xf0, 0x12},
    {0xb0, 0x32}, {0x11, 0x33}, {0x21, 0x43}, {0x31, 0x53}, {0x41, 0x63}, {0x51, 0x73}, {0x61, 0x83},
    {0x71, 0x93}, {0x81, 0xa3}, {0x91, 0xb3}, {0xa1, 0xc3}, {0xb1, 0xd3}, {0xc1, 0xe3}, {0xd1, 0x23},
    {0xe1, 0x13}, {0xf1, 0x14}, {0x64, 0x24}, {0x74, 0x34}, {0x84, 0x44}, {0x94, 0x54}, {0xa4, 0xd4},
    {0xb4, 0xf4}, {0xc4, 0xe4},
};
/* botões: 0 KNOB BANK, 1 FADER BANK, 2 <, 3 >, 4 OCTAVE-, 5 OCTAVE+, 6 ARP, 7 NOTE REPEAT, 8 SCALE, 9 CHORD, 10 GLOBE,
 * 11 BT, 12 PATCH, 13 PARA, 14 FX, 15 SEQ, 16 SEQ PLAY, 17 SEQ REC ([S]:65-69, [M] scan.c btnmap) */
static const uint8_t SMK_BOTAO[FM1_NBTN] = {0x26, 0x76, 0x96, 0x56, 0x66, 0x36, 0x75, 0x65, 0x25,
                                             0x45, 0x15, 0x86, 0x95, 0x55, 0x85, 0x35, 0x16, 0x46};
/* knobs K1..K8: contatos A e B ([S]:71-72, [M] scan.c encodermap) */
static const uint8_t SMK_KNOB[FM1_NENC][2] = {{0x97, 0xa7}, {0x37, 0x47}, {0x17, 0x27}, {0xb7, 0xc7},
                                               {0x57, 0x67}, {0x77, 0x87}, {0xd7, 0xe7}, {0xf7, 0x07}};
/* luz i = botão i: grupo << 4 | bit; 18 = o vermelho do PLAY. [S]:76-77 anota que conferiu num aparelho: 0x1e acende o
 * vermelho do PLAY e 0x1b o REC; [M] scan.c led_map lista os dois trocados. Errar aqui só acenderia a luz errada */
static const uint8_t SMK_LUZ[SMK_NLUZ] = {0x0c, 0x12, 0x00, 0x10, 0x0d, 0x1d, 0x02, 0x01, 0x09, 0x08,
                                           0x0b, 0x0a, 0x11, 0x19, 0x18, 0x1a, 0x1c, 0x1b, 0x1e};
/* seletor analógico: endereço -> pad em PA8; em PC9, o mesmo + 8. Pads 0-7 a fila de cima, 8-15 a de baixo ([S]:79,
 * [M] scan.c padmap). Em PA10: endereços 0..3 os sliders 2 3 4 1, 4 e 5 as rodas, 6 o pedal, 7 a bateria ([S]:81,
 * [M] scan.c mpmap e adc_complete) */
static const uint8_t SMK_PAD_EM[8] = {1, 2, 3, 0, 4, 7, 5, 6};
static const uint8_t SMK_SLIDER_EM[4] = {1, 2, 3, 0};
static const uint8_t SMK_CANAL[3] = {1, 8, 2};                 /* PA8, PC9, PA10 */

/* som de bateria l (0 = bumbo) <-> pad: o grave embaixo à esquerda */
#define SMK_PAD_DO_SOM(l) ((l) ^ 8u)
static const uint8_t SMK_BRANCA[SMK_NPAD] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};

#define SMK_TRIM_FLASH 0xC1000u   /* a calibração de fábrica ("trimdat"): só lida ([S]:115-117) */
static uint16_t smk_trim_pad[SMK_NPAD][5], smk_trim_tecla[FM1_NKEY][5];

/* ---- estado --- */
static volatile struct {
    uint32_t notes;              /* bit n = tecla n das 27 (0 = F3 .. 26 = G5): teclado | pads como ladrilhos */
    uint32_t knotes, pnotes;     /* as duas origens */
    uint32_t buttons, pressed, released;
    uint32_t notes_pressed;
    uint64_t keys;               /* as 37 teclas */
    uint8_t key_vel[FM1_NKEY];   /* força 1..127 da última vez */
    uint8_t raw[FM1_NCOL];
    uint8_t cnt[SMK_NBOT];
    uint8_t t_est[FM1_NKEY], t_solta[FM1_NKEY];
    uint32_t t_t1[FM1_NKEY];     /* quando o contato de cima fechou */
    uint8_t enc_last[FM1_NENC], enc_hist[FM1_NENC];
    uint8_t enc_para[FM1_NENC];
    int8_t enc_rumo[FM1_NENC];   /* o sentido da última passagem */
    int8_t enc_cnt[FM1_NENC];
    int16_t enc_steps[FM1_NENC];
    uint16_t pad_raw[SMK_NPAD], pad_base[SMK_NPAD], pad_pico[SMK_NPAD], pad_vale[SMK_NPAD], pad_guarda[SMK_NPAD];
    uint8_t pad_est[SMK_NPAD], pad_baixo[SMK_NPAD], pad_trava[SMK_NPAD], pad_calmo[SMK_NPAD], pad_dura[SMK_NPAD];
    uint8_t pad_ruido[SMK_NPAD], pad_falso[SMK_NPAD];          /* o limiar a mais de um pad que dispara sozinho; os disparos suspeitos */
    uint16_t pad_falso_t[SMK_NPAD];
    uint16_t sl_acc[4], sl_ant[4][2];
    uint8_t slider[4];           /* 0..127 */
    uint16_t roda[2], pedal, bateria;                          /* crus, 0..1023 */
    uint32_t adc_ok, adc_falta, frames;
} fm1_in;
static volatile uint32_t fm1_remote_btn;       /* botões segurados por MIDI (ui_input.c remote_poll) */

/* o que os pads fazem agora (a tela diz, smk37_ui.c). Sem nada: o pad vai pela fila smk_fila, com a força, e o som decide
 * (smk37_pads.c). smk_pad_grade, ou um botão de smk_pad_camadas apertado (FX, SEQ, SCALE, GLOBE, BT): os pads são as 16
 * teclas brancas em ordem de leitura. Um botão de smk_pad_escolhe apertado (PARA): o pad p é a tecla smk_pad_apaga[p] - 1
 * (0: vai pela fila). Pads: 0 a 7 a fila de cima, 8 a 15 a de baixo */
static volatile uint32_t smk_pad_camadas, smk_pad_escolhe;
static volatile uint8_t smk_pad_grade, smk_pad_firme = 1;      /* TOQUE: 0 LEVE, 1 NORMAL, 2 FIRME */
static volatile uint8_t smk_pad_apaga[SMK_NPAD];
static volatile uint16_t smk_pad_tocado;       /* toques para a tela, um bit por pad */
static uint8_t smk_pad_de[SMK_NPAD];           /* de quem é o pad apertado: 0 nada, 1 + tecla, 0x80 a fila */

/* fila para o som: as 10 teclas fora das 27 do FM-1 e os pads de bateria. quem << 8 | força (0 = soltou) */
#define SMK_FILA 64u
#define SMK_QUEM_PAD 0x40u                     /* + pad */
static volatile uint16_t smk_fila[SMK_FILA];
static volatile uint8_t smk_fila_w, smk_fila_r;

static uint8_t fm1_led[SMK_NLUZ];              /* 1 = acesa */
static uint32_t smk_luzw[2] = {0xFFFFFFFFu, 0xFFFFFFFFu}, smk_muxw = 0xFFFFFFC7u;
static volatile uint32_t smk_palavra;          /* o DMA lê daqui: escrita de verdade antes do pedido */
static uint8_t smk_col, smk_grp, smk_vez, smk_giro_n, smk_vez_adc = 0xFF;

/* ---- força --- */
static uint32_t smk_curva(const uint16_t *t, uint32_t x)       /* 5 pontos -> 1..1023 */
{
    uint32_t i = 0, v;
    while (i < 5u && x > t[i])
        i++;
    if (!i)
        return 1;
    if (i == 5u)
        return 1023;
    v = (i - 1u) * 256u + ((x - t[i - 1u]) << 8) / (uint32_t)(t[i] - t[i - 1u]);
    return v ? v : 1u;
}
FM1_INLINE uint32_t smk_forca7(uint32_t v10) { return v10 >> 3 ? v10 >> 3 : 1u; }
static void smk_trim_padrao(void)                              /* [M] scan.c keytrim_init, padtrim_init */
{
    static const uint16_t P[5] = {50, 550, 720, 850, 950}, K[5] = {5, 640, 800, 920, 980};
    uint32_t i, j;
    for (j = 0; j < 5u; j++) {
        for (i = 0; i < SMK_NPAD; i++)
            smk_trim_pad[i][j] = P[j];
        for (i = 0; i < FM1_NKEY; i++)
            smk_trim_tecla[i][j] = K[j];
    }
}
/* a calibração de fábrica: +8 16 pads x 5, +0xA8 37 teclas x 5, "trimdat\0" em +0x224. Só vale se a marca e todas as
 * curvas (sempre subindo) conferirem. 1: usada */
static int smk_trim_le(const uint8_t *r)
{
    static const char M[8] = "trimdat";
    uint32_t i, j;
    for (i = 0; i < 8u; i++)
        if (r[0x224u + i] != (uint8_t)M[i])
            return 0;
    for (i = 0; i < SMK_NPAD + FM1_NKEY; i++)
        for (j = 1; j < 5u; j++) {
            const uint8_t *p = r + 8u + i * 10u + 2u * j;
            if ((p[0] | p[1] << 8) <= (p[-2] | p[-1] << 8))
                return 0;
        }
    for (i = 0; i < SMK_NPAD + FM1_NKEY; i++)
        for (j = 0; j < 5u; j++) {
            uint16_t v = (uint16_t)(r[8u + i * 10u + 2u * j] | r[9u + i * 10u + 2u * j] << 8);
            if (i < SMK_NPAD)
                smk_trim_pad[i][j] = v;
            else
                smk_trim_tecla[i - SMK_NPAD][j] = v;
        }
    return 1;
}

/* ---- começo --- */
static void fm1_input_init(void)
{
    uint32_t i;
    smk_trim_padrao();
    smk__pinos();
    for (i = 0; i < FM1_NENC; i++)
        fm1_in.enc_last[i] = 0xFF;
    for (i = 0; i < SMK_NPAD; i++)
        fm1_in.pad_vale[i] = fm1_in.pad_base[i] = 100u;                             /* [M] PADKEY_INIT_DNGATE */
    smk_col = 0;
    smk_palavra = SMK_COLUNA(0u) & smk_muxw;
    smk__envia(&smk_palavra);
}

/* ---- um quadro da matriz --- */
FM1_INLINE uint32_t smk__fechado(uint32_t cod) { return (fm1_in.raw[cod >> 4] >> (cod & 15u)) & 1u; }

static void smk__poe(uint32_t quem, uint32_t forca)
{
    uint8_t w = smk_fila_w, p = (uint8_t)((w + 1u) % SMK_FILA);
    if (p == smk_fila_r)
        return;
    smk_fila[w] = (uint16_t)(quem << 8 | forca);
    smk_fila_w = p;
}
static void smk__nota(uint32_t n, uint32_t on, volatile uint32_t *de)     /* uma das 27, do teclado ou de um pad */
{
    uint32_t bit = 1u << n;
    if (on) {
        *de |= bit;
        fm1_in.notes_pressed |= bit;
    } else {
        *de &= ~bit;
    }
    fm1_in.notes = fm1_in.knotes | fm1_in.pnotes;
}
static void smk__tecla(uint32_t k, uint32_t forca)             /* 0 = soltou */
{
    if (forca) {
        fm1_in.key_vel[k] = (uint8_t)forca;
        fm1_in.keys |= (uint64_t)1u << k;
    } else {
        fm1_in.keys &= ~((uint64_t)1u << k);
    }
    if (k >= SMK_TECLA_F3 && k < SMK_TECLA_F3 + 27u)
        smk__nota(k - SMK_TECLA_F3, forca, &fm1_in.knotes);
    else
        smk__poe(k, forca);
}
/* a nota sai quando o contato de baixo fecha; a força vem do tempo entre os dois, pela curva de fábrica ([S]:324-389).
 * Os dois contatos no mesmo quadro (ou só o de baixo): espera mais um quadro (t_est 2). Se abriu, foi leitura errada e não
 * toca. Sem isto saem notas de 5 ms com força 127 em teclas que ninguém tocou, com um acorde seguro: visto num SMK-37 Pro
 * em 2026-11-22 (aarongrando/jamesos 58784b08da firmware/hal/smk37/smk37_input.h smk__keys, GPL-3.0) */
static void smk__teclas(uint32_t agora)
{
    uint32_t k;
    for (k = 0; k < FM1_NKEY; k++) {
        uint32_t s = smk__fechado(SMK_TECLA[k][0]) | smk__fechado(SMK_TECLA[k][1]) << 1, st = fm1_in.t_est[k];
        if (s == 2u)
            s = 3u;
        if (s == st) {
            fm1_in.t_solta[k] = 0;
            continue;
        }
        if (st == 2u && !s) {                                  /* um quadro só: não era uma tecla */
            fm1_in.t_est[k] = 0;
            continue;
        }
        if (!s) {                                              /* solta: três quadros seguidos (~5 ms) */
            if (++fm1_in.t_solta[k] < 3u)
                continue;
            fm1_in.t_solta[k] = fm1_in.t_est[k] = 0;
            if (st == 3u)
                smk__tecla(k, 0);
            continue;
        }
        fm1_in.t_solta[k] = 0;
        if (!st) {
            fm1_in.t_t1[k] = agora;
            if (s == 3u) {                                     /* confirma no próximo quadro */
                fm1_in.t_est[k] = 2;
                continue;
            }
        }
        if (s == 3u) {                                         /* em 0,1 ms, como o oficial; confirmada: a força máxima */
            uint32_t T = 10u + (st == 2u ? 0u : (agora - fm1_in.t_t1[k]) / (100u * FM1_TICKS_PER_US));
            smk__tecla(k, smk_forca7(smk_curva(smk_trim_tecla[k], T <= 0x3FEu ? 0x3FFu - T : 1u)));
        } else if (st == 3u) {
            continue;                                          /* voltou só ao contato de cima: ainda apertada */
        }
        fm1_in.t_est[k] = (uint8_t)s;
    }
}
static void smk__botoes(void)
{
    uint32_t i;
    for (i = 0; i < SMK_NBOT; i++) {
        uint32_t f = i < FM1_NBTN ? smk__fechado(SMK_BOTAO[i]) : 0u, bit = 1u << i, on = (fm1_in.buttons & bit) != 0u;
        if (fm1_remote_btn & bit)
            f = 1;
        if (f == on) {
            fm1_in.cnt[i] = 0;
            continue;
        }
        if (++fm1_in.cnt[i] < (on ? 4u : 2u))                  /* aperta em ~3 ms, solta em ~6 ms */
            continue;
        fm1_in.cnt[i] = 0;
        fm1_in.buttons ^= bit;
        if (on)
            fm1_in.released |= bit;
        else
            fm1_in.pressed |= bit;
    }
}
/* Uma volta completa dos dois contatos (4 passagens) = um clique ([S]:38; sentido igual a [M] scan.c encoder_delta: B antes
 * de A = horário). [S] e [M] só contam a partir da segunda passagem, e assim o primeiro clique depois de cada troca de
 * sentido se perde; aqui cada passagem conta, e parado 0,3 s a conta volta a zero, arredondando o que faltou ou sobrou.
 * Giro rápido: cada quadro (1,6 ms) vale sozinho, e duas passagens no mesmo quadro contam duas no sentido da última (tremor de
 * contato vai e volta: soma zero). Antes pedia dois quadros iguais e perdia o giro (ruppert/organvave b72372102c
 * firmware/hal/smk_input.h smk__encoders, GPL-3.0, usado num SMK-37) */
static void smk__knobs(void)
{
    static const int8_t D[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};      /* [antes << 2 | agora] */
    uint32_t e, a;
    int32_t c, s;
    for (e = 0; e < FM1_NENC; e++) {
        a = smk__fechado(SMK_KNOB[e][0]) | smk__fechado(SMK_KNOB[e][1]) << 1;
        if (fm1_in.enc_last[e] == 0xFF)                        /* o primeiro quadro */
            fm1_in.enc_hist[e] = (uint8_t)a;
        c = fm1_in.enc_cnt[e], s = 0;
        if (a != fm1_in.enc_hist[e]) {
            if ((a ^ fm1_in.enc_hist[e]) != 3u)
                c += fm1_in.enc_rumo[e] = D[(uint32_t)fm1_in.enc_hist[e] << 2 | a];
            else if (fm1_in.enc_para[e] < 8u)
                c += 2 * fm1_in.enc_rumo[e];                   /* pulou uma passagem */
            else
                fm1_in.enc_rumo[e] = 0;                        /* estava parado: leitura errada */
            fm1_in.enc_hist[e] = (uint8_t)a;
            fm1_in.enc_para[e] = 0;
            s = c / 4;
        } else if (fm1_in.enc_para[e] < 190u && ++fm1_in.enc_para[e] == 190u) {
            s = c >= 2 ? 1 : c <= -2 ? -1 : 0;
            c = 4 * s;
        }
        fm1_in.enc_last[e] = (uint8_t)a;
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + s);
        fm1_in.enc_cnt[e] = (int8_t)(c - 4 * s);
    }
}
static void fm1__frame(void)
{
    uint32_t i, w[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    smk__teclas(fm1_ticks());
    smk__botoes();
    smk__knobs();
    for (i = 0; i < SMK_NLUZ; i++)
        if (fm1_led[i])
            w[SMK_LUZ[i] >> 4] &= ~(1u << (SMK_LUZ[i] & 15u));
    smk_luzw[0] = w[0] | 0x38u;                                /* (bits 3..5 são do seletor) */
    smk_luzw[1] = w[1] | 0x38u;
    smk_grp ^= 1u;
    fm1_in.frames++;
}

/* ---- pads. Cada um é lido de 2,4 em 2,4 ms. O disparo é o do SLOOP PRO (isod89/sloop-pro firmware/hal/smk_input.h
 * smk__pad_run, GPL-3.0), com os tempos daqui: o repouso anda devagar para os dois lados; um toque sobe do vale desde a
 * última soltura; ~40 ms sem outro; e um toque novo tem de passar de uma guarda que segue a força e cai à metade em ~60 ms.
 * A mais, para um pad que dispara sozinho (o problema 13 de lá): cinco disparos fracos e curtos em 2 s sobem o limiar só
 * daquele pad, até desligar --- */
static const uint8_t SMK_PAD_LIMIAR[3] = {20, 32, 56};
#define SMK_PAD_JANELA 3u         /* leituras, do limiar ao pico: a força */
#define SMK_PAD_SOLTA 3u          /* leituras seguidas abaixo da metade do limiar */
#define SMK_PAD_ESPERA 17u        /* leituras sem outro toque, ~40 ms */
#define SMK_PAD_CALMO 6u          /* leituras por passo do repouso */
static void smk__pad_toque(uint32_t p, uint32_t forca)         /* 0 = soltou */
{
    uint32_t k;
    if (!forca) {
        uint32_t d = smk_pad_de[p];
        smk_pad_de[p] = 0;
        if (d & 0x80u)
            smk__poe(SMK_QUEM_PAD + p, 0);
        else if (d)
            smk__nota(d - 1u, 0, &fm1_in.pnotes);
        return;
    }
    smk_pad_tocado |= (uint16_t)(1u << p);
    k = smk_pad_grade || (fm1_in.buttons & smk_pad_camadas) ? 1u + SMK_BRANCA[p]
        : fm1_in.buttons & smk_pad_escolhe ? smk_pad_apaga[p] : 0u;
    if (k) {
        smk_pad_de[p] = (uint8_t)k;
        smk__nota(k - 1u, 1, &fm1_in.pnotes);
        return;
    }
    smk_pad_de[p] = 0x80u;
    smk__poe(SMK_QUEM_PAD + p, forca);
}
static void smk__pad(uint32_t p, uint32_t v)
{
    uint32_t base = fm1_in.pad_base[p], st = fm1_in.pad_est[p], g = fm1_in.pad_guarda[p], h = v > base ? v - base : 0u;
    uint32_t on = SMK_PAD_LIMIAR[smk_pad_firme % 3u] + fm1_in.pad_ruido[p];
    fm1_in.pad_raw[p] = (uint16_t)v;
    if (fm1_in.pad_falso_t[p])
        fm1_in.pad_falso_t[p]--;
    else
        fm1_in.pad_falso[p] = 0;
    if (g)
        g -= g / 36u ? g / 36u : 1u;
    if (!st) {
        int toca = !fm1_in.pad_trava[p] && h > (g + on / 2u > on ? g + on / 2u : on) && v >= fm1_in.pad_vale[p] + on;
        if (fm1_in.pad_trava[p])
            fm1_in.pad_trava[p]--;
        fm1_in.pad_guarda[p] = (uint16_t)(h > g ? h : g);
        if (v < fm1_in.pad_vale[p])
            fm1_in.pad_vale[p] = (uint16_t)v;
        if (toca) {
            fm1_in.pad_est[p] = 1;
            fm1_in.pad_pico[p] = (uint16_t)v;
            fm1_in.pad_dura[p] = 0;
        } else if (base > v + 2u * on) {
            fm1_in.pad_base[p] = (uint16_t)(base - 1u);        /* (ao ligar: 100, e desce logo) */
        } else if (h <= on && g < on && ++fm1_in.pad_calmo[p] >= SMK_PAD_CALMO) {
            fm1_in.pad_calmo[p] = 0;
            fm1_in.pad_base[p] = (uint16_t)(v > base ? base + 1u : v < base ? base - 1u : base);
        }
        return;
    }
    fm1_in.pad_guarda[p] = (uint16_t)(h > g ? h : g);
    if (st < 0x80u) {
        uint32_t pico = fm1_in.pad_pico[p];
        if (v >= pico && st + 1u < SMK_PAD_JANELA) {           /* ainda sobe */
            fm1_in.pad_pico[p] = (uint16_t)v;
            fm1_in.pad_est[p] = (uint8_t)(st + 1u);
            return;
        }
        if (v > pico)
            fm1_in.pad_pico[p] = (uint16_t)(pico = v);
        fm1_in.pad_est[p] = 0x80;
        fm1_in.pad_baixo[p] = 0;
        fm1_in.pad_trava[p] = SMK_PAD_ESPERA;
        smk__pad_toque(p, smk_forca7(smk_curva(smk_trim_pad[p], pico)));
        return;
    }
    if (fm1_in.pad_trava[p])
        fm1_in.pad_trava[p]--;
    if (fm1_in.pad_dura[p] < 255u)
        fm1_in.pad_dura[p]++;
    if (v >= base + on / 2u) {
        fm1_in.pad_baixo[p] = 0;
    } else if (++fm1_in.pad_baixo[p] >= SMK_PAD_SOLTA) {
        fm1_in.pad_est[p] = 0;
        fm1_in.pad_vale[p] = (uint16_t)v;
        smk__pad_toque(p, 0);
        if (fm1_in.pad_dura[p] < 8u && fm1_in.pad_pico[p] < base + 2u * on) {      /* fraco e de menos de 20 ms */
            fm1_in.pad_falso_t[p] = 833u;                      /* 2 s */
            if (++fm1_in.pad_falso[p] >= 5u && fm1_in.pad_ruido[p] < 96u)
                fm1_in.pad_ruido[p] = (uint8_t)(fm1_in.pad_ruido[p] + 16u), fm1_in.pad_falso[p] = 0;
        }
    }
}

/* ---- sliders, rodas, pedal, bateria --- */
static void smk__slider(uint32_t f, uint32_t v)                /* mediana de 3, média, zona morta de 1 ([S]:590-606) */
{
    uint32_t a = fm1_in.sl_ant[f][0], b = fm1_in.sl_ant[f][1], m;
    int32_t acc = fm1_in.sl_acc[f];
    fm1_in.sl_ant[f][1] = (uint16_t)a;
    fm1_in.sl_ant[f][0] = (uint16_t)v;
    m = v > a ? (a > b ? a : v > b ? b : v) : (v > b ? v : a > b ? b : a);
    acc += ((int32_t)m * 16 - acc) / 4;
    fm1_in.sl_acc[f] = (uint16_t)acc;
    m = ((uint32_t)acc + 64u) / 128u;
    m = m > 127u ? 127u : m;
    a = fm1_in.slider[f];
    if (m > a + 1u || m + 1u < a || (m != a && (!m || m == 127u)))
        fm1_in.slider[f] = (uint8_t)m;
}
/* vez v (0..23): endereço v / 3, canal v % 3. A vez 24, a cada 8 giros, lê a bateria de novo: logo depois de um pad ela
 * sai baixa ([S]:225-236) */
#define SMK_VEZ_BAT 24u
FM1_INLINE uint32_t smk__endereco(uint32_t v) { return v >= SMK_VEZ_BAT ? 7u : v / 3u; }
FM1_INLINE uint32_t smk__seguinte(uint32_t v, uint32_t giro)
{
    return v == SMK_VEZ_BAT - 1u && !(giro & 7u) ? SMK_VEZ_BAT : v >= SMK_VEZ_BAT - 1u ? 0u : v + 1u;
}
static void smk__analogico(uint32_t vez, uint32_t v)
{
    uint32_t a = smk__endereco(vez), c = vez % 3u;
    if (vez >= SMK_VEZ_BAT)
        fm1_in.bateria = (uint16_t)v;
    else if (c < 2u)
        smk__pad(SMK_PAD_EM[a] + 8u * c, v);
    else if (a < 4u)
        smk__slider(SMK_SLIDER_EM[a], v);
    else if (a < 6u)
        fm1_in.roda[a - 4u] = (uint16_t)(fm1_in.roda[a - 4u] + ((int32_t)v - fm1_in.roda[a - 4u]) / 4);
    else if (a == 6u)
        fm1_in.pedal = (uint16_t)v;
}

/* ---- uma coluna, do TIMER5 --- */
static void fm1_input_tick(void)
{
    uint32_t col = smk_col, v = smk_vez, nv;
    int32_t r;
    if (smk_vez_adc != 0xFF) {                                 /* a leitura pedida na vez anterior */
        if ((r = smk__adc_pega()) >= 0) {
            fm1_in.adc_ok++;
            smk__analogico(smk_vez_adc, (uint32_t)r);
        } else {
            fm1_in.adc_falta++;
        }
    }
    fm1_in.raw[col] = (uint8_t)smk__linhas();
    if (!col)
        smk__comum(smk_grp);
    smk__trava();
    smk_col = (uint8_t)((col + 1u) & 15u);
    nv = smk__seguinte(v, smk_giro_n);                         /* esta vez usa o endereço travado agora; a seguinte vai */
    smk__adc_pede(v >= SMK_VEZ_BAT ? 2u : SMK_CANAL[v % 3u]);  /* na próxima palavra */
    smk_vez_adc = (uint8_t)v;
    smk_vez = (uint8_t)nv;
    smk_giro_n = (uint8_t)(smk_giro_n + !nv);
    smk_muxw = 0xFFFFFFC7u | smk__endereco(nv) << 3;
    if (!smk_col)
        fm1__frame();
    smk_palavra = SMK_COLUNA((uint32_t)smk_col) & smk_luzw[smk_grp] & smk_muxw;
    smk__envia(&smk_palavra);
}
static void fm1_input_scan(void)                /* um quadro inteiro, sem interrupção (a tela de resgate) */
{
    uint32_t i, t0;
    for (i = 0; i < FM1_NCOL; i++) {
        t0 = fm1_ticks();
        fm1_input_tick();
        while ((uint32_t)(fm1_ticks() - t0) < 100u * FM1_TICKS_PER_US)
            FM1_INPUT_IDLE();
    }
}

/* ---- para o laço principal --- */
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s;
    fm1__lock();
    s = fm1_in.enc_steps[e];
    fm1_in.enc_steps[e] = 0;
    fm1__unlock();
    return s;
}
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p;
    fm1__lock();
    p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    fm1__unlock();
    return p;
}
static uint32_t fm1_input_note_edges(void)
{
    uint32_t p;
    fm1__lock();
    p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    fm1__unlock();
    return p;
}
static uint32_t smk_pads_pega(volatile uint16_t *de)           /* os toques desde a última vez, um bit por som */
{
    uint32_t p;
    fm1__lock();
    p = *de;
    *de = 0;
    fm1__unlock();
    return p;
}
static int32_t smk_fila_pega(void)                             /* -1 = vazia */
{
    int32_t v = -1;
    if (smk_fila_r != smk_fila_w) {
        v = smk_fila[smk_fila_r];
        smk_fila_r = (uint8_t)((smk_fila_r + 1u) % SMK_FILA);
    }
    return v;
}
static void fm1_led_key(uint32_t id, int on)
{
    if (id < SMK_NLUZ)
        fm1_led[id] = (uint8_t)(on != 0);
}
/* as funções de fm1_adc.h: a bateria, e o MASTER do FM-1 como um valor que o K1 anda (0..1023; liga em 724, o volume de
 * partida do Sloop: [S]:706-734) */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t smk_master = 724;
static void fm1_adc_init(void) {}
static int32_t fm1_adc_read(uint32_t ch)
{
    return ch == FM1_ADC_MASTER ? smk_master : ch == FM1_ADC_BATT && fm1_in.bateria ? (int32_t)fm1_in.bateria : -1;
}
