/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* a conferência descrita em smk37_ota.h (incluído por ota.c antes de ota_stage) */
static int smk_ota_aparelho(const uint8_t *hdr, uint32_t fl_off, uint32_t fl_len, uint32_t oficial)
{
    static uint8_t pk[0xC0], aq[0xC0];
    uint32_t i, n = ota_rd16(hdr + 8);                         /* (as entradas já decifradas por ota_ufw) */
    if (fl_len != 0x9D000u)
        return OTA_E_TAMANHO;
    if (!oficial)
        return 0;
    if (ota_read(fl_off + 0x4060u, pk, sizeof pk) || ota_fread(0x4060u, aq, sizeof aq))
        return -4;
    if (!ota_memeq(pk, aq, sizeof pk))
        return -16;
    for (i = 0; i < n && i < 11u; i++) {
        const uint8_t *e = hdr + 0x40 + i * 0x50u;
        if (ota_rd16(e) == 50u && (ota_rd32(e + 0x1C) != 0xF4000u || ota_rd32(e + 0x20) != 0xA000u))
            return OTA_E_RECURSO;
    }
    return 0;
}
