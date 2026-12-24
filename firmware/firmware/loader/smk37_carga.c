/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM, SMK-37 PRO: o carregador confere em que aparelho está (incluído por ldr_core.c depois de ldr_chip_key).
 *
 * O FM-1 e o SMK-37 têm o mesmo chip, a mesma chave e o mesmo início de memória: um instalador que não confira o modelo
 * consegue pôr este carregador num FM-1. Os pinos são outros, então o firmware não pode ir. A tabela de regiões do
 * firmware instalado (0x4020..) diz o aparelho: BTIF em 0xC0000 no SMK-37, em 0xE9000 no FM-1
 * (tools/fm1pkg_make.py flash_image; genkigenki/sloop-fm1 2cfc69409d tools/fm1pkg_make.py:31-43).
 *   FM-1 reconhecido: nada do firmware é tocado, só o recibo do FM-1 (0xE4F00) sai, e ele liga com o que tinha.
 *   SMK-37, ou tabela ilegível (uma instalação cortada no meio): segue. */
#define LDR_EAPARELHO (-15)
static uint8_t ldr_fm1;                                        /* abre FL_EXTRA (loader.c) para o recibo do FM-1 */
static int ldr_aparelho_fm1(uint32_t key)
{
    uint8_t e[32];
    uint32_t i;
    for (i = 0; i < 12u; i++) {
        if (ldr_fread(LDR_APP_LO + i * 32u, e, 32))
            return 0;
        ldr_sfc(e, 32, i * 32u, key);
        if (ota_crc16(e + 2, 30, 0) != ota_rd16(e))
            return 0;
        if (ota_memeq(e + 16, (const uint8_t *)"BTIF", 5))
            return ota_rd32(e + 4) == 0xE9000u;
    }
    return 0;
}
static void ldr_fm1_solta(void)                                /* o recibo do FM-1, se for mesmo um recibo */
{
    uint8_t r[80];
    ldr_record_clear();
    if (!ldr_fread(0xE4F00u, r, 80) && ota_rd16(r + 6) == 0x5441u && ota_rd16(r) == ota_crc16(r + 2, 78, 0)) {
        ldr_fm1 = 1;
        ldr_erase(0xE4000u);
        ldr_fm1 = 0;
    }
}
