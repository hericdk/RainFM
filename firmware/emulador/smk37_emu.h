/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: o SMK-37 PRO no emulador (incluído por chuvafm_wasm.c com -DBOARD_SMK37=1). O código da varredura é o de verdade
 * (hal/smk37_input.h); de mentira é só a placa (tests/smk37_placa_sim.h): aqui os dedos mexem nos contatos dela. */
#define SMK37_SIM
#include "smk37_input.h"
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#include "smk37_flash_map.h"
static uint32_t emu_fora;                      /* apagar ou gravar fora da área dos projetos: tem de ser sempre 0 */
static uint8_t fm1_led_dim[FM1_NCOL];
char _etext[1]; uint32_t _data_start[1], _data_end[1], _bss_start[1], _bss_end[1], _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1];
static volatile int32_t emu_adc_v[8];

/* as luzes dos pads: lê de volta o que iria para a fila de WS2812, na ordem do fabricante (m-vave/smk37_open panel.c rgb_map) */
static uint32_t emu_pads_rgb[16], emu_pads_n, emu_pads_ruim;
static void smk_luz_manda(const void *p, uint32_t n)
{
    static const uint8_t MAPA[16] = {0, 15, 14, 13, 12, 11, 10, 9, 1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t *b = p;
    uint32_t i, j, z = 0;
    while (z < n && !b[z])
        z++;
    emu_pads_n++;
    emu_pads_ruim += z < 36u || n - z != 384u;
    for (i = 0; i < 16u && n - z == 384u; i++) {
        uint32_t g = 0;
        for (j = 0; j < 24u; j++) {
            uint32_t c = b[z + MAPA[i] * 24u + j];
            emu_pads_ruim += c != 0xF0u && c != 0xC0u;
            g = g << 1 | (c == 0xF0u);
        }
        emu_pads_rgb[i] = (g >> 8 & 0xFFu) << 16 | g >> 16 << 8 | (g & 0xFFu);
    }
}
static void smk_luz_fim(void) {}
WASM_EXPORT("smk_cor") uint32_t smk_e_cor(uint32_t pad) { return emu_pads_rgb[pad & 15u]; }
WASM_EXPORT("smk_cor_ruim") uint32_t smk_e_cor_ruim(void) { return emu_pads_ruim; }

/* os dedos. Uma tecla fecha o contato de cima e, emu_t2 quadros (1,6 ms) depois, o de baixo: é daí que sai a força */
static uint32_t emu_virt;                      /* ENV e LFO: sem contato na placa */
static uint16_t emu_t2[FM1_NKEY];
static int16_t emu_giro[FM1_NENC];             /* transições que faltam: 4 por clique */
static uint8_t emu_fase[FM1_NENC], emu_espera[FM1_NENC];
static void emu_tecla(uint32_t k, uint32_t on, uint32_t quadros)
{
    if (k >= FM1_NKEY)
        return;
    sim_contato[SMK_TECLA[k][0]] = on != 0u;
    if (!on)
        sim_contato[SMK_TECLA[k][1]] = 0;
    emu_t2[k] = (uint16_t)(on ? quadros + 1u : 0u);
}
static void emu_contatos(void)                   /* antes de cada quadro da matriz */
{
    static const uint8_t F[4] = {0, 2, 3, 1};  /* horário: B antes de A */
    uint32_t k;
    for (k = 0; k < FM1_NKEY; k++)
        if (emu_t2[k] && !--emu_t2[k])
            sim_contato[SMK_TECLA[k][1]] = 1;
    for (k = 0; k < FM1_NENC; k++) {
        if (!emu_giro[k] || ++emu_espera[k] < 3u)
            continue;
        emu_espera[k] = 0;
        emu_fase[k] = (uint8_t)((emu_fase[k] + (emu_giro[k] > 0 ? 1u : 3u)) & 3u);
        emu_giro[k] = (int16_t)(emu_giro[k] + (emu_giro[k] > 0 ? -1 : 1));
        sim_contato[SMK_KNOB[k][0]] = F[emu_fase[k]] & 1u;
        sim_contato[SMK_KNOB[k][1]] = F[emu_fase[k]] >> 1;
    }
}
static void emu_varre(void)                    /* o TIMER5: 10 kHz pelo relógio do som */
{
    static uint64_t feitos;
    uint64_t alvo = emu_samples * 10000u / 44100u;
    for (; feitos < alvo; feitos++) {
        if (!(feitos & 15u))
            emu_contatos();
        fm1_remote_btn |= emu_virt;
        fm1_input_tick();
    }
}
static void emu_repouso(void)                  /* as entradas analógicas com ninguém mexendo */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        sim_ana[0][i] = sim_ana[1][i] = 40;
    sim_ana[2][4] = 540, sim_ana[2][5] = 625, sim_ana[2][6] = 1015, sim_ana[2][7] = 620;
}
WASM_EXPORT("smk_botao") void smk_e_botao(uint32_t i, uint32_t on) 
{
    if (i < FM1_NBTN)
        sim_contato[SMK_BOTAO[i]] = on != 0u;
    else if (i < SMK_NBOT)                     /* ENV e LFO não têm contato: como o MIDI os aperta */
        emu_virt = on ? emu_virt | 1u << i : emu_virt & ~(1u << i);
}
WASM_EXPORT("smk_tecla") void smk_e_tecla(uint32_t k, uint32_t on, uint32_t quadros) { emu_tecla(k, on, quadros); }
WASM_EXPORT("smk_knob") void smk_e_knob(uint32_t k, int32_t n) { if (k < FM1_NENC) emu_giro[k] = (int16_t)(emu_giro[k] + 4 * n); }
WASM_EXPORT("smk_pad") void smk_e_pad(uint32_t p, uint32_t v)
{
    uint32_t a;
    for (a = 0; a < 8u; a++)
        if (SMK_PAD_EM[a] == (p & 7u))
            sim_ana[(p >> 3) & 1u][a] = (uint16_t)(v ? v : 40u);
}
WASM_EXPORT("smk_slider") void smk_e_slider(uint32_t i, uint32_t v) { sim_ana[2][(i + 3u) & 3u] = (uint16_t)v; }   /* 2 3 4 1 */
WASM_EXPORT("smk_ana") void smk_e_ana(uint32_t a, uint32_t v) { sim_ana[2][a & 7u] = (uint16_t)v; }               /* 4, 5 rodas; 6 pedal */
WASM_EXPORT("smk_fora") uint32_t smk_e_fora(void) { return emu_fora; }
