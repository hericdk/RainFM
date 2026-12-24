/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: a língua do VOZ com 2 notas ou mais (telas_desenhos.c dn_rosto). A regra: cada nota levanta um pedaço da língua, no lugar da tecla.
 * As da esquerda do teclado, o fundo; as do meio, o meio; as da direita, a ponta. Com uma nota só, a língua é a da vogal, como sempre.
 * O pedaço que uma nota levanta fica azul (telas_desenhos.c dn_lingua). A nota solta que ainda soa (LN_CAUDA) conta, e desce com o volume dela.
 *   ln_segue()   uma vez por quadro: anda macio até onde as notas mandam
 *   ln_ergue(p)  os pontos 4 a 7 da língua (ponta, frente, meio, fundo), em 1/16, puxados até perto do céu da boca; nunca passam dele */
static int16_t ln[5] __attribute__((section(".lowram")));                                           /* 0..256: fundo, meio, frente, ponta; o último: há 2 notas ou mais */
#define LN_CAUDA 96                                             /* o volume, de 256, até onde a cauda de uma nota solta conta; 256: só as seguradas */
static uint8_t ln_az[40] __attribute__((section(".lowram")));                                       /* o azul em cada 8 pontos da curva da língua, do 128 ao 447 (dn_lingua); acima de 128, aceso */
#define LN_AZUL(i) ((uint32_t)((i) - 128) < 320u && ln_az[((i) - 128) >> 3] > 128u)
MT_FN void ln_segue(void)
{
    int32_t a[5] = {0, 0, 0, 0, 256}, i, u, n = 0, v[40] = {0};
    uint32_t k;
    for (k = 0; k < mt.nn; k++) {
        int32_t am = mt.n[k].on ? 256 : mt.n[k].am;
        if (am <= LN_CAUDA)
            continue;
        n++;
        u = clamp((mt.n[k].n - 12 * song.octave - 54) * 32, 0, 768);          /* do fá# ao fá# de cima, 24 meios tons; OCT não muda o lugar */
        for (i = 0; i < 4; i++) {
            int32_t d = (256 - tl_abs(u - i * 256)) * am >> 8;
            a[i] = d > a[i] ? d : a[i];
        }
        for (i = -3; i < 4; i++)                                /* a nota u está no ponto 384 - u / 4 */
            v[32 - u / 32 + i] = 255 - tl_abs(i) * 30;
    }
    for (i = 0; i < 5; i++) {
        u = n > 1 ? a[i] : 0;
        ln[i] = (int16_t)(ln[i] + (u - ln[i]) / 5 + (u > ln[i]) - (u < ln[i]));
    }
    for (i = 0; i < 40; i++) {                                  /* acende do meio para as pontas, e apaga ao contrário */
        u = n > 1 ? v[i] : 0;
        ln_az[i] = (uint8_t)(ln_az[i] + (u - ln_az[i]) / 4 + (u > ln_az[i]) - (u < ln_az[i]));
    }
}
MT_FN void ln_ergue(int32_t (*p)[2])
{
    static const uint8_t TETO[4][3] = {{124, 99, 5}, {146, 80, 9}, {164, 79, 10}, {179, 81, 5}};    /* até onde sobe (x, y), e quanto desce o que nenhuma nota levanta */
    int32_t i, j, v;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 2; j++) {
            v = p[7 - i][j] + (j ? TETO[i][2] * ln[4] >> 4 : 0);
            p[7 - i][j] = v + ((TETO[i][j] * 16 - v) * ln[i] >> 8);
        }
}
