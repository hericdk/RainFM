/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro), tests/smk_flash_test.c; refeito para o chuvaFM */
/* chuvaFM, SMK-37 PRO: o mapa da memória. Cada setor de 4 KiB e cada página passam pelas travas do firmware e do carregador;
 * a loja inteira (storage.c de verdade) roda numa memória de mentira que reclama de qualquer escrita fora do lugar. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#if !BOARD_SMK37
#error "compile com -DBOARD_SMK37=1"
#endif
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#include "smk37_flash_map.h"
#include "fm1_flash_id.h"

static uint8_t nor[0x100000];
static uint32_t fora, apagou[256], corta = 0xFFFFFFFFu;
static int st_read(uint32_t off, void *d, uint32_t n) { memcpy(d, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    if (!FL_STORE_OK(off, 0x1000u) || !FL_GUARD(off, 0x1000u)) return fora++, -8;
    if (!corta) return -1;
    corta--;
    apagou[off >> 12]++;
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int st_prog(uint32_t off, const void *s, uint32_t n)
{
    uint32_t i;
    if (!FL_STORE_OK(off, n) || !FL_GUARD(off, n) || ((off & 255u) + n) > 256u) return fora++, -8;
    if (!corta) return -1;
    corta--;
    for (i = 0; i < n; i++) nor[off + i] &= ((const uint8_t *)s)[i];
    return 0;
}
#include "../firmware/src/storage.c"

static int ruim;
static void ok(const char *o, int v) { printf("  %-78s %s\n", o, v ? "ok" : "FALHOU"); ruim += !v; }
static int proibido(uint32_t s) { return s < 0x4000u || s >= 0xC0000u; }

int main(void)
{
    uint32_t s, o, c, k, vaza = 0, vaza_l = 0, n_app = 0, n_ldr = 0, distintos = 1, usado[256] = {0};
    static uint8_t orig[sizeof nor], a[3000], b[3000];
    for (s = 0; s < 0x100000u; s += 0x100u) {
        uint32_t setor = !(s & 0xFFFu);
        if (proibido(s)) {
            vaza += FL_GUARD(s, 1u) || FL_GUARD(s, 256u) || (setor && FL_GUARD(s, 0x1000u)) || FL_STORE_OK(s, 1u);
            vaza_l += FL_LDR_RANGE_OK(s, 1u) || (setor && FL_LDR_RANGE_OK(s, 0x1000u)) || !FL_PROTEGIDO(s, 1u);
        }
        n_app += setor && FL_GUARD(s, 0x1000u);
        n_ldr += setor && FL_LDR_RANGE_OK(s, 0x1000u);
    }
    ok("início, Bluetooth, calibração, mapa de fábrica, recursos e chave: o firmware não alcança", !vaza);
    ok("... nem o carregador", !vaza_l);
    ok("o firmware alcança só 0x9D000-0xBFFFF (35 setores)", n_app == 35u && FL_GUARD(0x9D000u, 0x1000u) && FL_GUARD(0xBF000u, 0x1000u));
    ok("o carregador, só 0x4000-0xBFFFF", n_ldr == 0xBCu);
    ok("faixas que atravessam um limite ou dão a volta nos 32 bits: recusadas",
       !FL_GUARD(0xBF000u, 0x2000u) && !FL_GUARD(0x9C000u, 0x2000u) && !FL_GUARD(0xBB000u, 0xFFFFF000u) && !FL_GUARD(0xFFFFF000u, 0x2000u) &&
       !FL_LDR_RANGE_OK(0x3000u, 0x2000u) && !FL_LDR_RANGE_OK(0xBF000u, 0x2000u) && !FL_GUARD(0xFFFFF000u, 0x1000u));
    ok("chips de memória aceitos: 0xEB6014, 0x856014, 0xB36014; outros não", FL_JEDEC_OK(0xEB6014u) && FL_JEDEC_OK(0x856014u) &&
       FL_JEDEC_OK(0xB36014u) && !FL_JEDEC_OK(0xEF4014u) && !FL_JEDEC_OK(0u) && !FL_JEDEC_OK(0xFFFFFFu) && !FL_JEDEC_OK(0xEB6015u));
    for (o = 0; o < ST_NOBJ; o++)
        for (c = 0; c < 2u; c++)
            distintos &= !usado[st_sector(o, c) >> 12]++ && FL_STORE_OK(st_sector(o, c), 0x1000u);
    ok("os 11 objetos guardados, duas cópias cada, em 22 setores distintos da área dos projetos", distintos && ST_NOBJ == 11);
    ok("nos lugares do Snoop37 2.8.5: projetos 0x9D000, ajustes 0xAD000, dono 0xAF000, rodas 0xB1000",
       st_sector(OBJ_PROJECT0, 0) == 0x9D000u && st_sector(OBJ_SETTINGS, 0) == 0xAD000u && ST_DONO == 0xAF000u && st_sector(OBJ_WCAL, 0) == 0xB1000u);

    /* a loja numa memória inteira, com um padrão em tudo que não é nosso */
    for (s = 0; s < sizeof nor; s++) nor[s] = (uint8_t)(s * 31u + (s >> 11));
    memset(nor + 0x9D000, 0xFF, 0x23000);
    memcpy(orig, nor, sizeof nor);
    ok("primeira vez (área vazia): marca o dono, não apaga mais nada", st_dono_confere() == 1 && apagou[0xAF] == 1 && !apagou[0x9D] && !apagou[0xAD]);
    ok("segunda vez: nada", st_dono_confere() == 0 && apagou[0xAF] == 1);
    for (k = 0; k < 400u; k++) {
        uint32_t n = 1u + (k * 377u) % sizeof a, i;
        o = k % ST_NOBJ;
        for (i = 0; i < n; i++) a[i] = (uint8_t)(k + i * 7u);
        distintos &= st_save3(o, a, n, 0, 0, 0, 0) == 0;
        memset(b, 0, sizeof b);
        distintos &= st_load(o, b, sizeof b) == (int)n && !memcmp(a, b, n);
    }
    ok("400 gravações e leituras, todos os objetos", (int)distintos);
    ok("nada fora de 0x9D000-0xBFFFF mudou, nem foi tentado", !fora && !memcmp(nor, orig, 0x9D000) && !memcmp(nor + 0xC0000, orig + 0xC0000, 0x40000));
    for (k = 0, distintos = 1; k < 14u; k++) {     /* a luz acaba em cada passo de uma gravação: fica a anterior */
        uint32_t i;
        for (i = 0; i < 2600u; i++) a[i] = (uint8_t)(i * 3u);
        corta = 0xFFFFFFFFu;
        distintos &= st_save3(OBJ_PROJECT0, a, 2600, 0, 0, 0, 0) == 0;
        for (i = 0; i < 2600u; i++) b[i] = (uint8_t)(i * 5u + 1u);
        corta = k;
        i = (uint32_t)st_save3(OBJ_PROJECT0, b, 2600, 0, 0, 0, 0);
        corta = 0xFFFFFFFFu;
        distintos &= st_load(OBJ_PROJECT0, b, sizeof b) == 2600 && (i == 0u || !memcmp(a, b, 2600));
    }
    ok("energia cortada em cada passo de uma gravação: o projeto anterior continua lá", (int)distintos);
    memcpy(nor + 0xAF000, "SMK37DATAMELODEE", 16);
    memset(apagou, 0, sizeof apagou);
    ok("a loja de outro firmware: limpa só os nossos setores e marca; 0xB0000 e 0xB9000-0xBFFFF ficam", st_dono_confere() == 2 && apagou[0x9D] == 1 &&
       apagou[0xAE] == 1 && apagou[0xB1] == 1 && apagou[0xB2] == 1 && !apagou[0xB0] && apagou[0xB7] == 1 && apagou[0xB8] == 1 && !apagou[0xB9] && !apagou[0xBA] && !apagou[0xBB] && !apagou[0xBF] && st_load(OBJ_PROJECT0, b, 8) < 0);
    ok("... e depois é nossa", st_dono_confere() == 0 && !memcmp(nor + 0xAF000, "SMK37DATASLOOP\0", 16));
    printf("%s\n", ruim ? "MEMORIA DO SMK-37: FALHOU" : "memória do SMK-37: tudo certo");
    return ruim != 0;
}
