/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reduzida para o chuvaFM */
/* SMK-37 PRO: a calibração das rodas na memória (incluído por project.c, depois de storage.c) */
static void smk_wcal_guarda(void)
{
    if (flash_ok)
        st_save(OBJ_WCAL, &wcal, sizeof wcal);
}
static void smk_wcal_le(void)
{
    smk_wcal_t c;
    if (st_load(OBJ_WCAL, &c, sizeof c) == (int)sizeof c && c.magic == SMK_WCAL_MAGIC)
        wcal = c;                                 /* (cada parte é conferida de novo onde é usada) */
}
/* ---- o que cada controle faz (a HOME CONTROLES). Vale para o aparelho. Vai para a memória fora daquela tela, com tudo parado
 * (apagar a flash cala o som), só se algo mudou; duas cópias alternadas com CRC (storage.c). O que volta é conferido */
static int smk_ctl_falta(void) { return ct.mudou && !ct_shown(); }
static void smk_ctl_guarda(void)
{
    static uint8_t falhas;                        /* (três gravações que falham seguidas: desiste até a próxima mudança) */
    if (!ct.mudou)
        return;
    if (!flash_ok || st_save(OBJ_SCTL, &smk_ctl, sizeof smk_ctl) == 0 || ++falhas >= 3u)
        ct.mudou = falhas = 0;
}
static void smk_ctl_le(void)
{
    if (!flash_ok || st_load(OBJ_SCTL, &smk_ctl, sizeof smk_ctl) != (int)sizeof smk_ctl || !smk_ctl_confere(&smk_ctl))
        smk_fabrica();
}
/* a cópia pelo editor (editor.c, item 12): conferido como na leitura, trocado inteiro e gravado. 0 certo, 2 não serve, 4 memória */
UI_SMALL static uint32_t smk_ctl_devolve(const uint8_t *raw, uint32_t n)
{
    static smk_ctl_t c SMK_BAIXA;
    if (n != sizeof c)
        return 2;
    memcpy(&c, raw, sizeof c);
    if (!smk_ctl_confere(&c))
        return 2;
    fm1_irq_off();
    smk_ctl = c;
    fm1_irq_on();
    if (!flash_ok || st_save(OBJ_SCTL, &smk_ctl, sizeof smk_ctl))
        return 4;
    ct.mudou = 0;
    return 0;
}
