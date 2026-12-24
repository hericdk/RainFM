/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: os 8 knobs (incluído por panel.c). K1 a K4 são os quatro do rodapé (KNOB 1 a 4). K5 a K8 fazem o que a HOME
 * CONTROLES escolheu, em dois bancos (KNOB BANK): smk_extras (smk37_ui.c) os lê primeiro e junta aqui os cliques de SELECT,
 * PRESETS e ALGORITHM. Nas camadas, no menu e nas telas de edição K5, K6 e K7 são sempre esses três: nunca falta navegação. */
enum { SMK_L_REPETE = 7, SMK_L_ACORDE = 9 };     /* os botões NOTE REPEAT e CHORD */
static int16_t smk_nav[EN_K1];                   /* cliques à espera: EN_SELECT, EN_ALGO, EN_PRESET */
static int32_t smk_giro(uint32_t papel)          /* panel_enc: os cliques de um papel (EN_*) */
{
    int32_t s;
    if (papel >= EN_K1)
        return fm1_enc_take(panel.enc[papel] % FM1_NENC) * panel.dir[papel];
    s = smk_nav[papel];
    smk_nav[papel] = 0;
    return s;
}
