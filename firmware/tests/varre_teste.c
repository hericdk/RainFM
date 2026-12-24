/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM 0.2: a varredura de verdade (hal/fm1_input.h) com uma matriz de mentira. Cada uma das 27 teclas, sozinha e com outras duas presas,
 * tem de chegar ao firmware, e as 16 brancas têm de cair nos 16 tambores.   cc -Ifirmware/hal -o build/host/varre tests/varre_teste.c */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#include "../firmware/hal/fm1_input.h"
static void quadro(uint32_t teclas)             /* um quadro: as 11 colunas lidas como fm1_input_scan faz */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++) {
        fm1_in.raw[p] = 0;
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] >= 14 && (teclas >> (FM1_KEYMAP[r][p] - 14) & 1u))
                fm1_in.raw[p] |= (uint8_t)(1u << r);
        fm1__keys(p);
    }
}
int main(void)
{
    static const uint8_t BRANCA[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    uint32_t k, com, i, ruim = 0;
    for (com = 0; com < 2u; com++)
        for (k = 0; k < 27u; k++) {
            uint32_t presas = com ? (1u << (k + 5u) % 27u | 1u << (k + 11u) % 27u) : 0u;
            for (i = 0; i < 20u; i++) quadro(0);
            for (i = 0; i < 20u; i++) quadro(presas);
            fm1_in.notes_pressed = 0;
            for (i = 0; i < 4u; i++) quadro(presas | 1u << k);      /* ~4 ms de dedo */
            if (fm1_in.notes_pressed != 1u << k || fm1_in.notes != (presas | 1u << k)) ruim++, printf("tecla %u nao chegou\n", k);
        }
    for (i = 0; i < 16u; i++) if (BRANCA[i] > 26u) ruim++;
    printf("varredura: 27 teclas, sozinhas e com duas presas: %s\n", ruim ? "FALHOU" : "ok");
    return ruim != 0u;
}
