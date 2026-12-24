/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* SMK-37 PRO: os registros e pinos da varredura (matriz, luzes dos botões, entradas analógicas). Só isto toca o chip; a
 * lógica está em smk37_input.h, e tests/smk37_placa_sim.h faz o papel deste arquivo nos testes e no emulador.
 *
 * Fontes: [S] genkigenki/sloop-fm1 2cfc69409d firmware/hal/smk_input.h; [M] m-vave/smk37_open 931d8c0b8c app/board/.
 *   PA3 relógio, PA4 dado dos 4 x 74HC595 (SPI2 grupo C, IOMAP_CON1 bits 16-17 = 2)   [S]:356-358  [M] scan.c scan_init
 *   PA1 trava dos 595 (subida), PA0 /OE, baixo = ligado                                [S]:350      [M] scan.c scan_init
 *   linhas 0..7 = PA2, PA5, PA6, PA7, PA9, PH6, PH8, PH9, com pull-up, baixo = fechado [S]:200-206  [M] scan.c scan_isr
 *   comuns das luzes: registro 0x16A0C, bits 17 e 18, baixo = grupo ligado             [S]:191-198  [M] scan.c led_scan
 *   ADC: PA8 canal 1 (pads 0-7), PC9 canal 8 (pads 8-15), PA10 canal 2 (resto)         [S]:95       [M] smk37_hw.h AD_CH_* */
#pragma once
#include <stdint.h>
#include "fm1_gpio.h"
#include "fm1_cc.h"

#define SMK_SPI2_CON (*(volatile uint32_t *)0x11E00u)
#define SMK_SPI2_BAUD (*(volatile uint32_t *)0x11E04u)
#define SMK_SPI2_ADR (*(volatile uint32_t *)0x11E0Cu)
#define SMK_SPI2_CNT (*(volatile uint32_t *)0x11E10u)
#define SMK_IOMAP_CON1 (*(volatile uint32_t *)0x51020u)
#define SMK_USBIO_CON (*(volatile uint32_t *)0x16A0Cu)
#define SMK_ADC_CON (*(volatile uint32_t *)0x13100u)
#define SMK_ADC_RES (*(volatile uint32_t *)0x13104u)
#define SMK_WLA_CON0 (*(volatile uint32_t *)0x11900u)

static void smk__pino_entra(uint32_t port, uint32_t m)        /* entrada com pull-up */
{
    FM1_PR(port, FM1_DIE) |= m;
    FM1_PR(port, FM1_DIR) |= m;
    FM1_PR(port, FM1_PD) &= ~m;
    FM1_PR(port, FM1_PU) |= m;
}
static void smk__pino_sai(uint32_t port, uint32_t m)          /* saída, começando em baixo */
{
    FM1_PR(port, FM1_DIE) |= m;
    FM1_PR(port, FM1_PU) &= ~m;
    FM1_PR(port, FM1_PD) &= ~m;
    FM1_PR(port, FM1_OUT) &= ~m;
    FM1_PR(port, FM1_DIR) &= ~m;
}
static void smk__pino_analogico(uint32_t port, uint32_t m)
{
    FM1_PR(port, FM1_DIE) &= ~m;
    FM1_PR(port, FM1_DIR) |= m;
    FM1_PR(port, FM1_PD) &= ~m;
    FM1_PR(port, FM1_PU) &= ~m;
}
FM1_INLINE void smk__comum(uint32_t g)           /* 0 ou 1: esse grupo de luzes ligado; 2: nenhum */
{
    uint32_t v = SMK_USBIO_CON | 0x1000Fu | 1u << 17 | 1u << 18;
    if (g < 2u)
        v &= ~(1u << (17u + g));
    SMK_USBIO_CON = v;
}
static void smk__pinos(void)
{
    smk__pino_sai(FM1_PA, 1u << 0 | 1u << 1);                  /* /OE e trava */
    smk__pino_sai(FM1_PA, 1u << 3 | 1u << 4);                  /* SPI2 */
    smk__pino_entra(FM1_PA, 1u << 2 | 1u << 5 | 1u << 6 | 1u << 7 | 1u << 9);
    smk__pino_entra(FM1_PH, 1u << 6 | 1u << 8 | 1u << 9);
    smk__pino_analogico(FM1_PA, 1u << 8 | 1u << 10);
    smk__pino_analogico(FM1_PC, 1u << 9);
    smk__comum(2);
    SMK_IOMAP_CON1 = (SMK_IOMAP_CON1 & ~0x30000u) | 0x20000u;
    SMK_SPI2_CON = 0x4020u;                                    /* mestre, só envia, sem interrupção */
    SMK_SPI2_BAUD = 5u;
    SMK_SPI2_CON |= 1u;
}
FM1_INLINE uint32_t smk__linhas(void)                         /* bit = linha, 1 = fechado */
{
    uint32_t a = FM1_PR(FM1_PA, FM1_IN), h = FM1_PR(FM1_PH, FM1_IN), r;
    r = ((a >> 2) & 1u) | ((a >> 4) & 0x0Eu) | ((a >> 5) & 0x10u) | ((h >> 1) & 0x20u) | ((h >> 2) & 0xC0u);
    return ~r & 0xFFu;
}
FM1_INLINE void smk__envia(const volatile uint32_t *w)              /* 32 bits para os 595, por DMA: w fica parado até o fim */
{
    SMK_SPI2_CON |= 0x4000u;
    SMK_SPI2_ADR = (uint32_t)(uintptr_t)w;
    SMK_SPI2_CNT = 4u;
}
FM1_INLINE void smk__trava(void)                              /* só aqui as saídas dos 595 mudam */
{
    FM1_PR(FM1_PA, FM1_OUT) |= 1u << 1;
    FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 1);
}
FM1_INLINE void smk__adc_pede(uint32_t canal)                 /* pronto em ~40 us ([S]:602-612, [M] usr_adc_start) */
{
    SMK_ADC_CON = 0;
    if (SMK_WLA_CON0 & (1u << 14))
        SMK_WLA_CON0 &= ~(1u << 14);
    SMK_ADC_CON = 0x400Du | (canal & 0xFu) << 8;
    SMK_ADC_CON |= 0x10u;
    SMK_ADC_CON |= 0x40u;
}
FM1_INLINE int32_t smk__adc_pega(void)                        /* 0..1023, ou -1 se não ficou pronto */
{
    int32_t v = SMK_ADC_CON & 0x80u ? (int32_t)(SMK_ADC_RES & 0x3FFu) : -1;
    SMK_ADC_CON = 0x40u;
    SMK_ADC_CON = 0;
    return v;
}
FM1_INLINE void fm1__lock(void) { __asm__ volatile("cli" ::: "memory"); }
FM1_INLINE void fm1__unlock(void) { __asm__ volatile("csync\n\tsti" ::: "memory"); }
