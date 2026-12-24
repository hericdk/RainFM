/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: a placa do SMK-37 PRO de mentira, para os testes e o emulador (faz o papel de hal/smk37_regs.h, -DSMK37_SIM).
 * Escrita a partir de m-vave/smk37_open 931d8c0b8c app/board/scan.c (norscanio, usr_adc_pre_start, scan_isr), e não de
 * smk37_input.h: se as duas leituras da placa discordassem, os testes falhariam.
 *   sim_contato[coluna << 4 | linha] = 1: contato fechado.   sim_ana[0 PA8, 1 PC9, 2 PA10][endereço] = 0..1023
 *   sim_luz[grupo][bit]: a luz, como o olho vê.
 * A coluna dos códigos do fabricante é a da conta da varredura, não a do fio: scan_isr lê as linhas ANTES de travar a
 * palavra nova, então o que entra em scan_inbuf[c] foi selecionado por norscanio[c - 1]. A placa daqui repete isso, e por
 * isso só funciona com um firmware que varra na mesma ordem. */
#pragma once
#include <stdint.h>
static uint8_t sim_contato[256], sim_luz[2][16];
static uint16_t sim_ana[3][8];
static uint32_t sim_desloca, sim_saida = 0xFFFFFFFFu, sim_comum_g = 2, sim_pinos_n;
static int32_t sim_adc = -1;
static int sim_adc_lento;                      /* 1: o ADC nunca fica pronto (deve ser só perdido, sem travar) */
static const uint32_t SIM_COLUNA[16] = {1u << 24, 1u << 25, 1u << 26, 1u << 27, 1u << 28, 1u << 29, 1u << 30, 1u << 31,
                                        1u << 16, 1u << 17, 1u << 18, 1u << 19, 1u << 20, 1u << 21, 1u << 22, 1u << 23};
static void smk__pinos(void) { sim_pinos_n++; }
static void smk__comum(uint32_t g) { sim_comum_g = g; }
static void smk__envia(const volatile uint32_t *w) { sim_desloca = *w; }
static void smk__trava(void)
{
    uint32_t b;
    sim_saida = sim_desloca;
    if (sim_comum_g < 2u)
        for (b = 0; b < 16u; b++)
            sim_luz[sim_comum_g][b] = !((sim_saida >> b) & 1u);
}
static uint32_t smk__linhas(void)
{
    uint32_t c, l, r = 0;
    for (c = 0; c < 16u; c++)
        if (!(sim_saida & SIM_COLUNA[(c + 15u) & 15u]))
            for (l = 0; l < 8u; l++)
                r |= (uint32_t)(sim_contato[c << 4 | l] != 0u) << l;
    return r;
}
static void smk__adc_pede(uint32_t canal)
{
    uint32_t a = (sim_saida >> 3) & 7u;
    sim_adc = sim_adc_lento ? -1 : canal == 1u ? sim_ana[0][a] : canal == 8u ? sim_ana[1][a] : canal == 2u ? sim_ana[2][a] : -1;
}
static int32_t smk__adc_pega(void) { return sim_adc; }
static void fm1__lock(void) {}
static void fm1__unlock(void) {}
