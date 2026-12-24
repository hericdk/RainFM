/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reescrita para o RainFM */
/* SMK-37 PRO, a parte que toca (no contexto do som, incluída por seq.c antes de key_down). As 27 teclas do meio seguem por
 * keyboard_block como no FM-1; as 10 das pontas entram por aqui nas mesmas key_down e key_up, com os números 27 a 36.
 * O que os pads fazem está em smk37_pads.c. */
#include "smk37_pedal.h"
#include "smk37_pads.c"

/* ---- as teclas das pontas: 0..4 (dó a mi, embaixo) e 32..36 (sol# a dó, em cima). Nas camadas em que a tecla é um ladrilho
 * elas não fazem nada; em SCALE escolhem o tom, como a mesma nota do meio --- */
static uint8_t smk_ponta_ui;                                   /* (soltar em SCALE não solta nota) */
static void smk_tecla_ponta(uint32_t f, uint32_t v)
{
    uint32_t k = f < SMK_TECLA_F3 ? f + 32u : f - SMK_TECLA_F3, layer, bit;
    if (k < 27u || k >= KBN)
        return;
    bit = 1u << (k - 27u);
    if (!v) {
        smk_pontas &= ~bit;
        key_up(k);
        return;
    }
    layer = layer_now();
    kb_kind[k] = KS_NONE;
    if (kb_livre || smk_ctl_tela)
        return;
    if (layer == LY_SCALE) {
        lk_push(LY_SCALE, k < 32u ? k - 12u : k - 25u, 1);
        smk_ponta_ui = 1;
        return;
    }
    if (layer == LY_FX || layer == LY_STEP || layer == LY_MIX || layer == LY_SONG || kb_grid)
        return;
    smk_pontas |= bit;
    key_down(k);
    if (kb_kind[k] == KS_NOTE && kb_n[k])                      /* (SEQ, passo a passo: como uma nota do teclado) */
        step_in_push((uint32_t)kb_nt[k][0] | 0x80u | (uint32_t)kb_trk[k] << 8);
}

/* ---- pedal de sustentação: segura as notas da faixa escolhida, como o CC 64 por MIDI, e manda o CC 64 --- */
static void sus_set(track_t *t, int on);
static smk_pedal_t smk_ped;
static uint8_t smk_ped_on, smk_ped_trk, smk_ped_mc;
static void smk_pedal_block(void)
{
    int d;
    if (fm1_in.frames < 300u)
        return;
    d = smk_pedal_poll(&smk_ped, fm1_in.pedal, SMK_PEDAL_AUTO, fm1_ms);
    if (smk_ped_on)
        sus_on[smk_ped_trk % NTRK] = 1;                        /* (um pedal MIDI solto não solta o pé) */
    if (d == smk_ped_on)
        return;
    smk_ped_on = (uint8_t)d;
    if (d) {
        smk_ped_trk = (uint8_t)(song.sel % NTRK);
        smk_ped_mc = (uint8_t)trk_midi_ch(smk_ped_trk);
    }
    sus_set(&trk[smk_ped_trk % NTRK], d);
    if (smk_ped_mc < 16u)
        midi_out_event(0x0Bu | (0xB0u | smk_ped_mc) << 8 | 64u << 16 | (d ? 127u : 0u) << 24);
}

static void smk_toque_block(void)
{
    int32_t e;
    while ((e = smk_fila_pega()) >= 0) {
        uint32_t k = (uint32_t)e >> 8, v = (uint32_t)e & 0xFFu;
        if (k >= SMK_QUEM_PAD)
            smk_pad_toca(k - SMK_QUEM_PAD, v);
        else
            smk_tecla_ponta(k, v);
    }
    smk_pads_block();
    smk_pedal_block();
}
