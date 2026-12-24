/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* SMK-37 PRO: a partida da tela e as cores dos 16 pads (incluído por lcd.c). */

/* ST7789V 240x240: a tabela do oficial, com SWRESET na frente (genkigenki/sloop-fm1 2cfc69409d firmware/src/lcd.c;
 * conferida com m-vave/smk37_open app/board/lcd.inc display_setup) */
static const uint8_t LCD_SEQ[] = {
    0x01, 0, 0x00, 1, 150,                       /* SWRESET */
    0x11, 0, 0x00, 1, 120,                       /* SLPOUT */
    0x36, 1, 0x00, 0x3A, 1, 0x55,                /* orientação, RGB565 */
    0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33, 0xB7, 1, 0x35, 0xBB, 1, 0x32,
    0xC2, 1, 0x01, 0xC3, 1, 0x15, 0xC4, 1, 0x20, 0xC6, 1, 0x0F, 0xD0, 2, 0xA4, 0xA1,
    0xE0, 14, 0xD0, 0x08, 0x0E, 0x09, 0x09, 0x05, 0x31, 0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34,
    0xE1, 14, 0xD0, 0x08, 0x0E, 0x09, 0x09, 0x05, 0x31, 0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34,
    0x21, 0, 0x13, 0,                            /* INVON (IPS), NORON */
};

/* As luzes dos pads: um byte do SPI por bit (0xF0 = 1, 0xC0 = 0), verde, vermelho, azul, o bit alto primeiro. Antes, 250
 * bytes de zero (~300 us): com os 36 do oficial, luzes mais novas tomam o ruído da troca de pino por um bit e a cor
 * escorrega para o pad vizinho (anotado em [S] lcd.c). Um envio leva ~0,8 ms e só acontece quando uma cor muda.
 * Pad -> posição na fila: [S] lcd.c PADLED_SLOT = [M] app/board/panel.c rgb_map. */
#define SMK_LUZ_ZERA 250u
static const uint8_t SMK_LUZ_POS[16] = {0, 15, 14, 13, 12, 11, 10, 9, 1, 2, 3, 4, 5, 6, 7, 8};
static uint8_t smk_luz_buf[SMK_LUZ_ZERA + 16u * 24u];
static uint32_t smk_luz_rgb[16];
static uint8_t smk_luz_mudou = 1;

static void smk_pad_cor(uint32_t pad, uint32_t rgb)            /* 0xRRGGBB */
{
    if (smk_luz_rgb[pad & 15u] != rgb)
        smk_luz_rgb[pad & 15u] = rgb, smk_luz_mudou = 1;
}
static void smk_pads_monta(void)
{
    uint32_t p, i;
    for (p = 0; p < 16u; p++) {
        uint32_t c = smk_luz_rgb[p], grb = (c & 0xFF00u) << 8 | (c >> 8 & 0xFF00u) | (c & 0xFFu);
        uint8_t *o = smk_luz_buf + SMK_LUZ_ZERA + SMK_LUZ_POS[p] * 24u;
        for (i = 0; i < 24u; i++)
            o[i] = (grb >> (23u - i)) & 1u ? 0xF0u : 0xC0u;
    }
}
static void smk_pads_acende(void)                              /* no laço principal, entre dois envios para a tela */
{
    uint32_t antes = fm1_lcd_timeouts;
    if (!smk_luz_mudou)
        return;
    smk_pads_monta();
    lcd_sync();
    smk_luz_manda(smk_luz_buf, sizeof smk_luz_buf);
    fm1_lcd_wait();
    smk_luz_fim();
    smk_luz_mudou = antes != fm1_lcd_timeouts;
}
