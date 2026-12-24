/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* SMK-37 PRO: os fios da tela e das luzes dos pads, os dois no SPI1. Mesmas funções de fm1_lcd_hw.h.
 *   tela    SPI1 grupo A (IOMAP_CON1 bit 4 = 0): PB6 relógio, PB7 dado, PC8 CS, PB5 D/C. Luz de fundo sempre acesa.
 *   pads    SPI1 grupo B (bit 4 = 1): PC10, 16 luzes tipo WS2812. PC9 é entrada analógica: nunca vira relógio aqui.
 * Fontes: genkigenki/sloop-fm1 2cfc69409d firmware/hal/fm1_lcd_hw.h:40-50 e 74-88; conferido em m-vave/smk37_open
 * 931d8c0b8c app/board/fm1_lcd_hw.h:14-24 (pinos) e app/board/panel.c:83-89 (luzes: BAUD 8, CON1 bit 4). */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"

#define FM1_LCD_PB_OUT (*(volatile uint32_t *)0x50040u)
#define FM1_LCD_PB_DIR (*(volatile uint32_t *)0x50048u)
#define FM1_LCD_PC_OUT (*(volatile uint32_t *)0x50080u)
#define FM1_LCD_PC_DIR (*(volatile uint32_t *)0x50088u)
#define FM1_LCD_IOMAP_CON1 (*(volatile uint32_t *)0x51020u)
#define FM1_LCD_SPI_CON (*(volatile uint32_t *)0x11D00u)
#define FM1_LCD_SPI_BAUD (*(volatile uint32_t *)0x11D04u)
#define FM1_LCD_SPI_BUF (*(volatile uint32_t *)0x11D08u)
#define FM1_LCD_SPI_ADR (*(volatile uint32_t *)0x11D0Cu)
#define FM1_LCD_SPI_CNT (*(volatile uint32_t *)0x11D10u)
#define SMK_LCD_GRUPO_B 0x10u
#define SMK_LCD_CS (1u << 8)               /* PC8 */
#define SMK_LCD_DC (1u << 5)               /* PB5 */
#define SMK_LCD_CLK (1u << 6)              /* PB6 */
#define SMK_LCD_DO (1u << 7)               /* PB7 */
#define SMK_LUZ_DO (1u << 10)              /* PC10 */
#define SMK_LUZ_BAUD 8u                    /* lsb / 9: um byte do SPI por bit da luz */

static uint32_t fm1_lcd_timeouts;
static uint8_t smk_lcd_baud = 4u;

FM1_INLINE void fm1_lcd_backlight_on(void) {}        /* sempre acesa; PA2 aqui é linha da matriz */

FM1_INLINE void fm1_lcd_hw_init(void)
{
    FM1_LCD_IOMAP_CON1 &= ~SMK_LCD_GRUPO_B;
    FM1_LCD_PC_OUT |= SMK_LCD_CS;
    FM1_LCD_PC_DIR &= ~SMK_LCD_CS;
    FM1_LCD_PB_OUT &= ~(SMK_LCD_DC | SMK_LCD_CLK | SMK_LCD_DO);
    FM1_LCD_PB_DIR &= ~(SMK_LCD_DC | SMK_LCD_CLK | SMK_LCD_DO);
    FM1_LCD_PC_OUT &= ~SMK_LUZ_DO;                   /* a linha das luzes descansa em baixo */
    FM1_LCD_PC_DIR &= ~SMK_LUZ_DO;
    FM1_LCD_SPI_CON = 0x4021u;
    FM1_LCD_SPI_BAUD = 4u;
    smk_lcd_baud = 4u;
}

FM1_INLINE void fm1_lcd_baud(uint32_t b)
{
    FM1_LCD_SPI_BAUD = b;
    smk_lcd_baud = (uint8_t)b;
}

static void fm1_lcd_wait(void)
{
    uint32_t n;
    for (n = 0; n < 4000000u && !(FM1_LCD_SPI_CON & 0x8000u); n++)
        ;
    if (n == 4000000u)
        fm1_lcd_timeouts++;
    FM1_LCD_SPI_CON |= 0x4000u;
}

FM1_INLINE void fm1_lcd_deselect(void) { FM1_LCD_PC_OUT |= SMK_LCD_CS; }

FM1_INLINE void fm1_lcd_send_cmd(uint8_t c)
{
    FM1_LCD_PB_OUT &= ~SMK_LCD_DC;
    FM1_LCD_PC_OUT &= ~SMK_LCD_CS;
    FM1_LCD_SPI_CON |= 0x4000u;
    FM1_LCD_SPI_BUF = c;
}

FM1_INLINE void fm1_lcd_send_data(const void *p, uint32_t n)
{
    FM1_LCD_PB_OUT |= SMK_LCD_DC;
    FM1_LCD_PC_OUT &= ~SMK_LCD_CS;
    FM1_LCD_SPI_CON |= 0x4000u;
    FM1_LCD_SPI_ADR = (uint32_t)(uintptr_t)p;
    FM1_LCD_SPI_CNT = n;
}

/* as luzes dos pads, com a tela parada e o CS dela alto; depois fm1_lcd_wait() e smk_luz_fim() */
FM1_INLINE void smk_luz_manda(const void *p, uint32_t n)
{
    FM1_LCD_PC_OUT |= SMK_LCD_CS;
    FM1_LCD_SPI_BAUD = SMK_LUZ_BAUD;
    FM1_LCD_IOMAP_CON1 |= SMK_LCD_GRUPO_B;
    FM1_LCD_SPI_CON |= 0x4000u;
    FM1_LCD_SPI_ADR = (uint32_t)(uintptr_t)p;
    FM1_LCD_SPI_CNT = n;
}
FM1_INLINE void smk_luz_fim(void)
{
    FM1_LCD_IOMAP_CON1 &= ~SMK_LCD_GRUPO_B;
    FM1_LCD_SPI_BAUD = smk_lcd_baud;
}
