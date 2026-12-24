/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM: o emulador inteiro mais as portas que criador_teste.mjs usa. Compilado por ele.
 * No computador é também um teste de memória (mãos ao acaso no criador e na tela dele), com o AddressSanitizer e o UBSan (sem os deslocamentos
 * de número negativo, que o som do Sloop usa de propósito):
 *   cc -O1 -g -w -fno-builtin -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/src \
 *      -Ifirmware/hal -Iemulador -o build/host/criador_ub tests/criador_teste.c && build/host/criador_ub */
#ifndef __wasm__
#include <stdio.h>
#include <stdlib.h>
#define memset fm1_memset
#define memcpy fm1_memcpy
#define memcmp fm1_memcmp
#define __attribute__(x)
#endif
#include "chuvafm_wasm.c"
WASM_EXPORT("t_comeca") int t_comeca(uint32_t e, uint32_t s) { return cri_comeca(e, s); }
WASM_EXPORT("t_quadro") void t_quadro(void) { cri_quadro(); }
WASM_EXPORT("t_anda") void t_anda(uint32_t n) { while (n--) events_block(CTL); emu_samples += 0; }   /* o relógio e as notas, sem fazer o som (rápido) */
WASM_EXPORT("t_passo") int t_passo(void) { return song.playing && !transport_req ? (int)(clk_beat * 4u + clk_pos / (BEAT_U / 4u)) : -1; }
WASM_EXPORT("t_nota") void t_nota(uint32_t n, uint32_t on) { static uint32_t s; if (on) cri_recebe(n, s++); else s -= s > 0u; }   /* só a harmonia (a nota mesma: t_aperta) */
WASM_EXPORT("t_esquece") void t_esquece(void) { cri_esquece(); }
WASM_EXPORT("t_varia") void t_varia(uint32_t v) { cri_varia_gira((int32_t)v - cri_varia); }
WASM_EXPORT("t_retoma") int t_retoma(void) { return cri_retoma(); }
WASM_EXPORT("t_sua") uint32_t t_sua(void) { return cri_estado.sua; }
WASM_EXPORT("t_minhas") uint32_t t_minhas(void) { return cri_mn; }
WASM_EXPORT("t_trava") void t_trava(uint32_t t) { cri_trava(t); }
WASM_EXPORT("t_troca") void t_troca(uint32_t t, int32_t d) { cri_troca(t, d); }
WASM_EXPORT("t_para") void t_para(void) { cri_para(); }
WASM_EXPORT("t_desfaz") int t_desfaz(void) { return cri_desfaz(); }
WASM_EXPORT("t_transporte") void t_transporte(uint32_t r) { transport_req = r; }
WASM_EXPORT("t_parar") void t_parar(void) { transport_req = 2; }
WASM_EXPORT("t_passos") uint32_t t_passos(uint32_t t) { return (uint32_t)(uintptr_t)trk[t & 3u].step; }
WASM_EXPORT("t_micro") uint32_t t_micro(uint32_t t) { return (uint32_t)(uintptr_t)trk[t & 3u].micro; }
WASM_EXPORT("t_estado") uint32_t t_estado(void) { return (uint32_t)(uintptr_t)&cri_estado; }
WASM_EXPORT("t_le") int32_t t_le(uint32_t q, uint32_t t)
{
    const track_t *f = &trk[t & 3u];
    return q == 0u ? f->eng_req : q == 1u ? f->preset : q == 2u ? cri_estado.trava : q == 3u ? cri_estado.tom : q == 4u ? cri_estado.escala :
           q == 5u ? cri.volta : q == 6u ? cri.nusr[t & 7u] : q == 7u ? cri_estado.raiz : q == 8u ? (int32_t)sizeof cri : q == 9u ? (int32_t)sizeof cri_antes :
           q == 10u ? cri_estado.desfaz : q == 11u ? cri.casas[cri.pos / cri_casa()].masc : q == 12u ? cri.escrita : q == 13u ? f->p[P_SLEN] : q == 14u ? cri_estado.n : q == 16u ? cri.casas[t].masc | cri.casas[t].pcs : q == 17u ? (int32_t)cri_casa() : (int32_t)sizeof cri_estado;
}
WASM_EXPORT("t_zera") void t_zera(void) { cri_para(); transport_req = 2; events_block(CTL); cri_estado.trava = cri_estado.desfaz = 0; project_new(); events_block(CTL); }
WASM_EXPORT("t_passo_muda") void t_passo_muda(uint32_t t, uint32_t i, uint32_t n) { step_add(&trk[t & 3u], i, n, 100, 0, 0); }   /* como uma edição da pessoa */
WASM_EXPORT("t_aperta") void t_aperta(uint32_t k, uint32_t on) { if (on) key_down(k); else key_up(k); }
WASM_EXPORT("t_faixa") void t_faixa(uint32_t t) { song.sel = (uint8_t)t; }
WASM_EXPORT("t_mudos") void t_mudos(uint32_t m) { drum_mute = (uint16_t)m; }            /* tambores calados (um bit por posição) */
WASM_EXPORT("t_onde") uint32_t t_onde(uint32_t t) { return trk[t & 3u].seq_idx; }          /* o passo que a faixa tocou por último */

#ifndef __wasm__
int main(int argc, char **argv)
{
    uint32_t n = argc > 1 ? (uint32_t)atoi(argv[1]) : 60000u, i, x, e = 0, v[6] = {0};
    emu_flash_vazia();
    emu_init();
    emu_start();
    for (i = 0; i < n; i++) {
        x = cri_sorte(7, i);
        t_anda(1u + (x >> 28));
        emu_samples += 4096;
        fm1_ms += 9u;
        home_n = 2, tc.on = 1;                                          /* (a tela sempre aberta: SAVE e as páginas a fecham) */
        if (!(x & 63u))
            cri_comeca(x >> 8, x >> 4 & 1023u), v[0]++;
        else if ((x & 63u) < 4u)
            cri_trava(x >> 8 & 3u);
        else if ((x & 63u) < 6u)
            cri_troca(x >> 8 & 3u, x & 1024u ? 1 : -1);
        else if ((x & 63u) == 6u)
            cri_tom((x >> 8) % 12u);
        else if ((x & 63u) == 7u)
            cri_outra(x >> 8 & 3u);
        else if ((x & 63u) == 8u)
            x & 1024u ? cri_esquece() : (void)cri_tira(x >> 8 & 3u);
        else if ((x & 255u) == 9u)
            cri_para(), v[1]++, x & 1024u ? (void)cri_retoma() : (void)0;
        else if ((x & 255u) == 10u)
            cri_desfaz(), v[2]++;
        else if ((x & 63u) == 11u)
            transport_req = 1u + (x >> 8 & 1u);
        else if ((x & 63u) == 12u)
            cri_varia_gira((int32_t)((x >> 8) % VA_N) - cri_varia);
        else if ((x & 63u) == 13u)
            t_passo_muda((x >> 8) % 3u, x >> 12 & 63u, 30u + (x >> 20 & 63u));
        else if ((x & 63u) == 14u)
            emu_motor((x >> 8) % 3u, (x >> 12) % NENGINES, 0);
        else if ((x & 63u) == 15u)
            TDRUM->p[P_E0] = (int16_t)((x >> 8) % DRUM_KITS);
        else if ((x & 63u) < 22u)
            song.sel = (uint8_t)(x >> 16 & 3u), (x >> 14 & 1u ? key_down : key_up)((x >> 8 & 31u) % 27u);
        else if ((x & 63u) == 22u)
            emu_enc(x >> 8 & 7u, x & 4096u ? 1 : -1);
        else if ((x & 63u) < 25u)
            emu_input(0, 1u << (x >> 8) % 14u), v[3]++;
        else
            emu_input(0, 0);
        emu_frame();
        if (!(i & 15u))
            emu_render(256);
        for (e = 0; cri_estado.ligado && e < 3u; e++) {     /* o que o criador escreve é sempre um passo que o Sloop aceita */
            uint32_t j;
            for (j = 0; j < NSTEP; j++)
                if (trk[e].step[j].n > 4u || trk[e].step[j].time > ST_REST || trk[e].step[j].note[0] > 127u)
                    return printf("passo invalido: volta %u faixa %u passo %u\n", i, e, j), 1;
        }
        v[4] += cri_estado.ligado && cri.n == 56u;
        v[5] += cri_estado.ligado;
    }
    printf("criador: %u quadros ao acaso, %u musicas, %u paradas, %u desfeitos, %u botoes, ligado em %u (7/8 em %u)\n", n, v[0], v[1], v[2], v[3], v[5], v[4]);
    return 0;
}
#endif
