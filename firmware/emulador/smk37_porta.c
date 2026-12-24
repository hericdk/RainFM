/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: o que os testes do SMK-37 PRO leem do firmware (incluído por chuvafm_wasm.c, depois de chuvafm_porta.c):
 * 0..15 o TOM de cada som da bateria, 16..31 a DURAÇÃO, 32 a roda de afinar (1/4096 de semitom), 33 a de modular, 34 o estilo do criador;
 * 40 o escolhido na HOME CONTROLES, 41 o banco de pads, 42 e 43 os bancos dos knobs e faders, 44 a HOME CONTROLES na tela, 45 falta guardar,
 * 46 o som de pad no lugar da mão direita, 47 os pads acesos, 48 o efeito de toque, 49 os lançamentos, 50 o que FÁBRICA fará,
 * 51 toques de pad gravados, 52 vozes do som de pad, 53 qual HOME, 54 a página, 55 a família dela, 56 a trava de camada, 57 a página da AJUDA, 58 a AJUDA aberta,
 * 59 o tempo do recado, 60 de quem ele é (1 e 2 as rodas, 3 FX + PITCH), 61 e 62 a barra dele */
WASM_EXPORT("smk_le") int32_t smk_e_le(uint32_t i)
{
    uint32_t k, n = 0;
    switch (i) {
    case 32: return perf_bend;
    case 33: return perf_modw;
    case 34: return tc.estilo;
    case 40: return ct.sel;
    case 41: return smk_pad_banco;
    case 42: return smk_banco_k;
    case 43: return smk_banco_f;
    case 44: return ct_shown();
    case 45: return ct.mudou;
    case 46: return smk_nota_de;
    case 47: return (int32_t)smk_pad_aceso;
    case 48: return punch_req;
    case 49: return smk_thr;
    case 50: return ct.fab;
    case 51:
        for (k = 0; k < NLOCK; k++)
            n += SMK_EV_E(&TDRUM->lock[k]);
        return (int32_t)n;
    case 52:
        for (k = 0; k < NVOICE; k++)
            n += TMAO->v[k].active != 0;
        return (int32_t)n;
    case 53: return criador_aberto() ? 2 : home_n;
    case 54: return ui.page;
    case 55: return ui.home ? -1 : cur_page()->fam;
    case 56: return ly_lock;
    case 57: return aj.p;
    case 58: return aj_shown();
    case 59: return ui.msg_t;
    case 60: return smk_aviso;
    case 61: case 62: return smk_barra[i - 61u];
    default: return i < 16u ? drum_tune[i] : i < 32u ? drum_dec[i - 16u] : 0;
    }
}
WASM_EXPORT("smk_abre_ajuda") void smk_e_abre_ajuda(void) { aj_abre(); }
WASM_EXPORT("smk_ctl_ptr") uint32_t smk_e_ctl(void) { return (uint32_t)(uintptr_t)&smk_ctl; }
WASM_EXPORT("smk_ctl_tam") uint32_t smk_e_ctl_tam(void) { return sizeof smk_ctl; }
WASM_EXPORT("smk_ctl_grava") void smk_e_ctl_grava(void) { smk_ctl_guarda(); }
WASM_EXPORT("smk_ctl_rele") void smk_e_ctl_rele(void) { smk_ctl_le(); }
/* o que o editor faz ao devolver uma cópia (editor.c ed_bk_commit): o item id, n bytes já em smk_raw_ptr */
WASM_EXPORT("smk_raw_ptr") uint32_t smk_e_raw(void) { return (uint32_t)(uintptr_t)&proj_tmp; }
WASM_EXPORT("smk_devolve") uint32_t smk_e_devolve(uint32_t id, uint32_t n)
{
    const uint8_t *raw = (const uint8_t *)&proj_tmp;
    return id == 12u ? smk_ctl_devolve(raw, n) : id == 1u ? settings_restore(raw, n) : id <= 5u ? project_restore(id ? id - 2u : 4u, raw, n) : 1u;
}
/* CALIBRAR: a cada volta do laço passa 1 ms. Sem roteiro (smk_calib nunca chamado) ninguém mexe e ele desiste em 30 s. Com roteiro, a roda vai
 * ao passo da vez, com um ruído de +-2, e 400 ms depois OCT+ é apertado; a tela de cada passo fica guardada para o teste */
static int16_t smk_cal[5];
static uint8_t smk_cal_tem, smk_cal_n;
static uint32_t smk_cal_t;
static uint16_t smk_cal_foto[5][240 * 240];
WASM_EXPORT("smk_calib") void smk_e_calib(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e)
{
    smk_cal[0] = (int16_t)a, smk_cal[1] = (int16_t)b, smk_cal[2] = (int16_t)c, smk_cal[3] = (int16_t)d, smk_cal[4] = (int16_t)e;
    smk_cal_tem = 1, smk_cal_n = 0, smk_cal_t = 0;
}
WASM_EXPORT("smk_calib_foto") uint32_t smk_e_calib_foto(uint32_t i) { return (uint32_t)(uintptr_t)smk_cal_foto[i % 5u]; }
WASM_EXPORT("smk_calib_le") int32_t smk_e_calib_le(uint32_t i) { const int32_t v[7] = {wcal.magic, wcal.plo, wcal.pc, wcal.phi, wcal.mrest, wcal.mtop, smk_cal_n}; return v[i % 7u]; }
static void smk_e_espera(void)
{
    fm1_ms++;
    if (!smk_cal_tem || smk_cal_n >= 5u)
        return;
    fm1_in.roda[smk_cal_n / 3u] = (uint16_t)(smk_cal[smk_cal_n] + (int32_t)(fm1_ms % 5u) - 2);
    if (++smk_cal_t == 400u) {
        memcpy(smk_cal_foto[smk_cal_n], emu_fb, sizeof smk_cal_foto[0]);
        fm1_in.pressed |= 1u << panel.btn[B_OCTUP];
    }
    if (smk_cal_t == 720u)                     /* (o passo do repouso lê mais 300 ms) */
        smk_cal_n++, smk_cal_t = 0;
}
