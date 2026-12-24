/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM, SMK-37 PRO: monta a memória como outro firmware da família (o SLOOP PRO) a deixa, para o emulador ligar em cima dela.
 *   smk37_loja_imagem SAIDA objeto=arquivo ...   (números de storage.c; a imagem começa em 0x9D000) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#include "smk37_flash_map.h"
static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *d, uint32_t n) { memcpy(d, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 0x1000); return 0; }
static int st_prog(uint32_t off, const void *s, uint32_t n) { memcpy(nor + off, s, n); return 0; }
#include "../firmware/src/storage.c"
int main(int c, char **v)
{
    static uint8_t b[8192];
    int i;
    FILE *f;
    memset(nor, 0xFF, sizeof nor);
    memcpy(nor + ST_DONO, "SMK37DATASLOOP\0", 16);
    for (i = 2; i < c; i++) {
        char *p = strchr(v[i], '=');
        size_t n;
        f = fopen(p + 1, "rb");
        n = fread(b, 1, sizeof b, f);
        fclose(f);
        if (st_save((uint32_t)atoi(v[i]), b, (uint32_t)n))
            return 1;
    }
    printf("autosave %d, ajustes %d\n", OBJ_AUTOSAVE, OBJ_SETTINGS);
    f = fopen(v[1], "wb");
    fwrite(nor + 0x9D000, 1, 0x100000 - 0x9D000, f);
    fclose(f);
    return 0;
}
