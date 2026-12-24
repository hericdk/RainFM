/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: a folha das telas. 240 x 240, um byte por ponto (o número da cor), na mesma memória de cv_px (gfx.c): quem
 * desenha por aqui redesenha a tela toda a cada quadro e tl_manda() só envia as faixas de 8 linhas que mudaram.
 * Na folha fina (tl_fina: ui_chuva.c) vão só as colunas que mudaram: a metade de cima de cada byte guarda, ao contrário, a cor
 * do quadro anterior. Quem escreve direto em tl[] só faz aquele ponto ir de novo; quem lê usa tl_v, e quem copia linhas, tl_copia.
 * Cores: preto, branco, azul e um cinza; T_F0..T_F6 são os tons da entrada do rodapé (do quase preto ao quase branco).
 * Só inteiros. Ângulos: 1024 a volta, zero para a direita, crescendo para baixo. Trama d: 0 nada .. 16 cheio. */
enum { T_P, T_B, T_A, T_CZ, T_F0, T_F1, T_F2, T_F3, T_F4, T_F5, T_F6, T_N };
#define TL_FAIXAS 30u                           /* faixas de 8 linhas */
#define tl ((uint8_t *)cv_px)
_Static_assert(sizeof cv_px >= 240u * 240u, "a folha cabe em cv_px");
#include "tela_fonte.h"
static const uint16_t TL_COR[T_N] = {0, 0xFFFF, RGB(0, 64, 255), RGB(118, 118, 118), RGB(32, 32, 32), RGB(64, 64, 64),
                                     RGB(96, 96, 96), RGB(128, 128, 128), RGB(160, 160, 160), RGB(192, 192, 192), RGB(224, 224, 224)};
static const uint8_t TL_BY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
#define TL_TRECHOS 10u                          /* trechos de 24 colunas em cada faixa */
static uint32_t tl_h[TL_FAIXAS][TL_TRECHOS];    /* o que cada trecho tem na tela (0: não se sabe) */
static uint16_t tl_buf[2][240u * 8u];
static uint8_t tl_vez;
static uint8_t tl_fina, tl_tem;                 /* este quadro é fino; a folha tem o que está na tela */
#define TL_VAO 4u                               /* na folha fina: até 4 colunas iguais no meio vão junto (abrir outra janela custa mais que elas) */

static int32_t tl_sen(int32_t a) { return SINE[(uint32_t)a & 1023u]; }         /* Q15 */
static int32_t tl_cos(int32_t a) { return SINE[(uint32_t)(a + 256) & 1023u]; }
static int32_t tl_abs(int32_t a) { return a < 0 ? -a : a; }
static uint32_t tl_raiz(uint32_t v)             /* raiz quadrada inteira */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
    }
    return r;
}
static uint32_t tl_sorte(uint32_t i)            /* um número sorteado para cada i (sempre o mesmo) */
{
    i *= 2654435761u;
    i = (i ^ (i >> 15)) * 2246822519u;
    return i ^ (i >> 13);
}

static __attribute__((noinline)) void tl_limpa(void)
{
    uint32_t *p = (uint32_t *)(void *)tl, *fim = p + 14400u;
    lcd_sync();
    if (!tl_fina)
        memset(tl, T_P, 240u * 240u);
    else
        for (; p < fim; p++)
            *p = (~*p & 0x0F0F0F0Fu) << 4;
}
static void tl_tudo(void) { tl_tem = 0; memset(tl_h, 0, sizeof tl_h); }         /* a próxima folha vai inteira */

static inline void tl_c(uint8_t *p, uint32_t c) { *p = (uint8_t)((*p & 0xF0u) | (c & 15u)); }
static inline uint32_t tl_v(const uint8_t *p) { return *p & 15u; }              /* a cor de um ponto */
static __attribute__((noinline)) void tl_copia(uint32_t y, uint32_t d, uint32_t n)       /* a linha y recebe a y - d, e assim n linhas para cima; d 0: apaga */
{
    for (; n; n--, y--) {
        uint32_t *p = (uint32_t *)(void *)(tl + y * 240u), i;
        for (i = 0; i < 60u; i++, p++)
            *p = (*p & 0xF0F0F0F0u) | (d ? p[-(int32_t)(d * 60u)] & 0x0F0F0F0Fu : 0u);
    }
}
static void tl_apaga(uint32_t a, uint32_t b) { tl_copia(a - 1u, 0, a); tl_copia(239, 0, 240u - b); }       /* fica só o que está de a até antes de b */
static void tl_p(int32_t x, int32_t y, uint32_t c)
{
    if ((uint32_t)x < 240u && (uint32_t)y < 240u)
        tl_c(tl + (uint32_t)y * 240u + (uint32_t)x, c);
}
/* linha deitada com trama, de x0 até antes de x1 */
static void tl_hd(int32_t x0, int32_t x1, int32_t y, uint32_t c, int32_t d)
{
    uint8_t *p;
    if ((uint32_t)y >= 240u)
        return;
    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 > 240 ? 240 : x1;
    p = tl + (uint32_t)y * 240u;
    if (d >= 16 && !tl_fina) {
        for (; x0 < x1; x0++)
            p[x0] = (uint8_t)c;
    } else if (d >= 16) {
        for (; x0 < x1; x0++)
            tl_c(p + x0, c);
    } else if (d > 0) {
        const uint8_t *b = TL_BY[y & 3];
        for (; x0 < x1; x0++)
            if (b[x0 & 3] < d)
                tl_c(p + x0, c);
    }
}
static void tl_rd(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c, int32_t d)    /* retângulo com trama */
{
    for (; h > 0; h--, y++)
        tl_hd(x, x + w, y, c, d);
}
static void tl_r(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) { tl_rd(x, y, w, h, c, 16); }
UI_SMALL __attribute__((noinline)) static void tl_moldura(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    tl_r(x, y, w, 1, c);
    tl_r(x, y + h - 1, w, 1, c);
    tl_r(x, y, 1, h, c);
    tl_r(x + w - 1, y, 1, h, c);
}
static void tl_linha(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g, uint32_t c)     /* grossura g */
{
    int32_t dx = tl_abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -tl_abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 2000;
    while (n--) {
        int32_t e2 = 2 * e;
        if (g <= 1)
            tl_p(x0, y0, c);
        else
            tl_r(x0 - (g - 1) / 2, y0 - (g - 1) / 2, g, g, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            e += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            e += dx;
            y0 += sy;
        }
    }
}
/* elipse: cheia com trama d (tl_elipse) ou só o contorno, de grossura g (tl_aro2) */
static int32_t tl_meia(int32_t rx, int32_t ry, int32_t j)                       /* meia largura na linha j */
{
    if (ry <= 0 || tl_abs(j) > ry)
        return -1;
    j = rx * (int32_t)tl_raiz((uint32_t)((ry * ry + ry - j * j) * 256)) / (ry * 16);    /* (+ ry: sem bico nas pontas) */
    return j > rx ? rx : j;
}
static void tl_elipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t c, int32_t d)
{
    int32_t j;
    for (j = -ry; j <= ry; j++) {
        int32_t w = tl_meia(rx, ry, j);
        tl_hd(cx - w, cx + w + 1, cy + j, c, d);
    }
}
static void tl_disco(int32_t cx, int32_t cy, int32_t r, uint32_t c) { tl_elipse(cx, cy, r, r, c, 16); }
UI_SMALL __attribute__((noinline)) static void tl_aro2(int32_t cx, int32_t cy, int32_t rx, int32_t ry, int32_t g, uint32_t c, int32_t d)
{
    int32_t j;
    for (j = -ry; j <= ry; j++) {
        int32_t w = tl_meia(rx, ry, j), v = tl_meia(rx - g, ry - g, j), n;
        if (v < 0) {                                    /* (a tampa: o arco fecha com a linha de cima) */
            tl_hd(cx - w, cx + w + 1, cy + j, c, d);
            continue;
        }
        n = w - v > 0 ? w - v : 1;
        tl_hd(cx - w, cx - w + n, cy + j, c, d);
        tl_hd(cx + w + 1 - n, cx + w + 1, cy + j, c, d);
    }
}
static void tl_aro(int32_t cx, int32_t cy, int32_t r, uint32_t c) { tl_aro2(cx, cy, r, r, 1, c, 16); }

/* ---- texto. k = tamanho (1 = 6 x 7 pontos, passo 7); al: 0 esquerda, 1 no meio, 2 direita. Aceita UTF-8 e Latin-1,
 * minúscula vira maiúscula. alto = a letra pequena com o dobro da altura (o rodapé) */
UI_SMALL __attribute__((noinline)) static const char *tl_letra(const char *s, uint32_t *gi, uint32_t *ac)
{
    uint32_t c = (uint8_t)*s++;
    if (c == 0xC3u && ((uint8_t)*s & 0xC0u) == 0x80u)
        c = 0xC0u | ((uint8_t)*s++ & 0x3Fu);
    *ac = 0;
    if (c >= 0xE0u && c <= 0xFDu && c != 0xF7u)
        c -= 32u;
    if (c >= 'a' && c <= 'z')
        c -= 32u;
    if (c == 0xC7u)
        *gi = 63;
    else if (c >= 0xC0u && c <= 0xDDu) {
        *ac = TL_QUAL[c - 0xC0u];
        *gi = (uint32_t)TL_BASE[c - 0xC0u] - 33u;
    } else
        *gi = c == ' ' ? 99u : c < 4u ? 64u + c : c >= 33u && c < 96u ? c - 33u : 64u;       /* (\1 \2 \3: o a, o i e o n de RainFM) */
    return s;
}
UI_SMALL __attribute__((noinline)) static int32_t tl_larg(const char *s, int32_t k)
{
    int32_t n = 0;
    uint32_t g, a;
    while (*s) {
        s = tl_letra(s, &g, &a);
        n++;
    }
    return n ? (n * 7 - 1) * k : 0;
}
UI_SMALL __attribute__((noinline)) static void tl_escreve(const char *s, int32_t x, int32_t y, uint32_t c, int32_t k, int32_t al, int32_t ky)
{
    int32_t w = tl_larg(s, k);
    x -= al == 2 ? w : al == 1 ? w / 2 : 0;
    while (*s) {
        uint32_t g, a, i, j;
        int32_t l = *s == '#' ? k : 2 * k;                                  /* (o sustenido, gordo, vira um borrão) */
        s = tl_letra(s, &g, &a);
        if (g < 68u) {
            for (i = 0; i < 5u; i++)
                for (j = 0; j < 7u; j++)
                    if ((TL_FONTE[g][i] >> j) & 1u)
                        tl_r(x + (int32_t)i * k, y + (int32_t)j * ky, l, ky, c);
            for (i = 0; a && i < 5u; i++)
                for (j = 0; j < 2u; j++)
                    if ((TL_ACENTO[a][j] >> (4u - i)) & 1u)
                        tl_r(x + (int32_t)i * k, y + ((int32_t)j - 3) * k, 2 * k, k, c);
        }
        x += (g == 66u ? 3 : 7) * k;                                        /* (o i de RainFM é estreito) */
    }
}
static void tl_g(const char *s, int32_t x, int32_t y, uint32_t c, int32_t k, int32_t al) { tl_escreve(s, x, y, c, k, al, k); }
static void tl_alto(const char *s, int32_t x, int32_t y, uint32_t c, int32_t al) { tl_escreve(s, x, y, c, 1, al, 2); }
UI_SMALL __attribute__((noinline)) static void tl_num(int32_t v, int32_t x, int32_t y, uint32_t c, int32_t k, int32_t al)
{
    char b[12];
    fmt_int(b, v);
    tl_g(b, x, y, c, k, al);
}

/* o nome do aparelho, com as minúsculas que a letra das telas não tem (e um M mais largo, que grande não vira um bloco): "RainFM", 39 pontos de k
 * por 7. fm: a cor de FM; d: a trama */
UI_SMALL __attribute__((noinline)) static void nome_rain(int32_t x, int32_t y, int32_t k, uint32_t fm, int32_t d)
{
    static const uint8_t M[7] = {127, 2, 4, 8, 4, 2, 127}, QUAL[5] = {'R' - 33, 65, 66, 67, 'F' - 33};
    int32_t n, i, j;
    for (n = 0; n < 6; x += n++ == 2 ? 3 * k : 7 * k)
        for (i = 0; i < (n < 5 ? 5 : 7); i++)
            for (j = 0; j < 7; j++)
                if ((n < 5 ? TL_FONTE[QUAL[n]][i] : M[i]) >> j & 1)
                    tl_rd(x + i * k, y + j * k, 2 * k, k, n < 4 && fm != T_P ? T_B : fm, d);
}

/* ---- a folha para a tela: em cada faixa de 8 linhas, só do primeiro ao último trecho de 24 colunas que mudou; na folha fina, cada grupo de
 * colunas que mudou */
static __attribute__((noinline)) void tl_envia(uint32_t f, uint32_t x0, uint32_t w)       /* a faixa f, w colunas a partir de x0 */
{
    uint16_t *b = tl_buf[tl_vez];
    uint32_t y, i = 0;
    tl_vez ^= 1u;                                       /* (o outro ainda pode estar a caminho da tela) */
    for (y = 0; y < 8u; y++) {
        const uint8_t *q = tl + (f * 8u + y) * 240u + x0, *fim = q + w;
        for (; q < fim; q++) {
            uint32_t c = *q & 15u;
            b[i++] = swap16(TL_COR[c < T_N ? c : T_P]);
        }
    }
    lcd_blit(x0, f * 8u, w, 8, b);
}
static __attribute__((noinline)) void tl_manda(void)
{
    uint32_t f, g, i, y;
    for (f = 0; f < TL_FAIXAS; f++) {
        const uint32_t *q = (const uint32_t *)(const void *)(tl + f * 1920u);
        uint32_t de = TL_TRECHOS, ate = 0;
        if (tl_fina) {
            uint32_t col[60];
            const uint8_t *c = (const uint8_t *)col;
            memset(col, 0, sizeof col);
            for (y = 0; y < 8u; y++)
                for (i = 0; i < 60u; i++, q++)
                    col[i] |= (*q ^ ~*q >> 4) & 0x0F0F0F0Fu;
            for (i = 0; i < 240u;) {
                if (!c[i]) {
                    i++;
                    continue;
                }
                for (de = i, ate = i + 1u; i < 240u && i < ate + TL_VAO; i++)
                    if (c[i])
                        ate = i + 1u;
                tl_envia(f, de, ate - de);
            }
            if (ate)
                memset(tl_h[f], 0, sizeof tl_h[f]);     /* (ao sair daqui, esta faixa vai inteira) */
            continue;
        }
        for (g = 0; g < TL_TRECHOS; g++) {
            uint32_t h = 2166136261u;
            for (y = 0; y < 8u; y++)
                for (i = 0; i < 6u; i++)
                    h = (h ^ q[y * 60u + g * 6u + i]) * 16777619u, h ^= h >> 15;
            h |= 1u;
            if (h == tl_h[f][g])
                continue;
            tl_h[f][g] = h;
            de = de == TL_TRECHOS ? g : de;
            ate = g + 1u;
        }
        if (ate)
            tl_envia(f, de * 24u, (ate - de) * 24u);
    }
    tl_tem = 1;
}

/* uma linha de aviso fora das telas (resgate, travou, calibrar): só a faixa dela vai para a tela. k 1: letra pequena e alta, no meio */
static __attribute__((noinline)) void tl_caixa(int32_t y, const char *s, int32_t k)
{
    uint32_t i, j;
    tl_fina = 0;
    tl_limpa();
    if (k > 1)
        tl_g(s, 121, 1, T_B, k, 1);
    else
        tl_alto(s, 121, 1, T_B, 1);
    for (j = 0; j < 3u; j++) {
        for (i = 0; i < 240u * 8u; i++)
            tl_buf[0][i] = tl[j * 1920u + i] ? 0xFFFFu : 0u;
        lcd_blit(0, (uint32_t)y + j * 8u, 240, 8, tl_buf[0]);
        lcd_sync();
    }
    tl_tudo();
}
