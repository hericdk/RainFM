/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* SMK-37 PRO: a atualização (incluído por ota.c). O pacote passa pelo pedaço 0xBB000..0xBFFFF, os últimos 5 setores da
 * área do oficial, abaixo do Bluetooth e da calibração; o recibo fica em 0xBFF00, onde o início do chip procura.
 * Fonte: genkigenki/sloop-fm1 2cfc69409d firmware/src/ota.c. */
#define OTA_AREA 0x000BB000u
#define OTA_AREA_LEN 0x5000u
#define OTA_RES (OTA_AREA + OTA_AREA_LEN - 0x100u)
#ifndef SMK_MODELO
#define SMK_MODELO "SMK-37 Pro"
#endif
#define OTA_PARM_ID "ota-" SMK_MODELO "_016"                   /* a identidade do recibo do oficial V016 */
_Static_assert(OTA_AREA >= 0x9D000u && OTA_AREA + OTA_AREA_LEN <= 0xC0000u, "SMK-37: atualizacao fora da area dela");

/* De que aparelho é o pacote? Antes de apagar qualquer coisa. O oficial do FM-1 tem o mesmo início (0x0-0x3FFF) e o mesmo
 * carregador do SMK-37: sem esta conferência ele passaria, e o carregador dele apagaria a calibração de fábrica.
 *   -15  flash.bin não tem 0x9D000 bytes (o do FM-1 tem 0x93000)
 *   -16  a tabela de regiões do pacote (0x4060-0x411F, cifrada igual nos dois) não é a deste aparelho
 *   -17  traz recursos de fábrica para outro lugar que não 0xF4000 / 0xA000
 * -16 e -17 só para o carregador oficial, que regrava tudo; o nosso só escreve a área do firmware. Na tela: NÃO DEU */
#define OTA_E_TAMANHO (-15)
#define OTA_E_RECURSO (-17)
static int smk_ota_aparelho(const uint8_t *hdr, uint32_t fl_off, uint32_t fl_len, uint32_t oficial);
