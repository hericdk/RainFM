/* o vento, da direita para a esquerda. PASSEIO: a força (mais linhas e mais depressa, nuvens também). ASSOBIO: linhas mais onduladas. ALTURA: tudo
 * sobe. COR: linhas e nuvens mais claras. AMASSA: linhas em degraus. SEGUE: as linhas da tecla vão para a altura da nota. PINGOS: respingos no ar.
 * Cada linha corre por um caminho parado: só as pontas mudam na tela */
MT_FN void d14_linha(int32_t d, int32_t l, int32_t y, uint32_t c)
{
    int32_t x, xx, q = 1 + (mt.e[0] >> 5), am = 2 + (mt.e[3] * 7 >> 8), f = y * 77;
    for (x = d < 0 ? 0 : d; x < d + l && x < 240; x++)
        if (((x - d < 6 || d + l - x < 10) & x) == 0) {
            xx = x - x % q;
            tl_p(x, y + mt_s(xx * 15 + f, am) + mt_s(xx * 6 + f, am >> 1), c);
        }
}
MT_FN void d14_vento(void)
{
    const int32_t *e = mt.e;
    int32_t i, j, l, x, n = 7 + (e[6] * 3 >> 8), v = 1 + (e[6] * 3 >> 7), alto = (e[2] - 128) >> 4;
    uint32_t anda = d14_anda(8 + (e[6] * 20 >> 8) + (mt.nn ? 5 : 0));
    for (i = 0; i < n; i++) {
        l = 50 + i * 5 % 13 * 4;
        x = 244 - (int32_t)((anda * (uint32_t)(5 + i * 3 % 5) / 2048u + (uint32_t)i * 235u) % 380u);
        d14_linha(x - (x + 400) % v, l, 40 + (i * 5 % 11) * 11 - alto, e[1] > i * 5 % 11 * 24 ? T_B : T_CZ);
    }
    for (i = 0; i < 3; i++) {                                   /* as nuvens que o vento leva */
        static const uint8_t N[3][3] = {{150, 66, 3}, {104, 112, 2}, {84, 36, 1}};       /* tamanho, altura do meio, passo */
        l = N[i][0];
        x = 240 - (int32_t)((anda * N[i][2] / 8192u + (uint32_t)i * 125u + 110u) % 340u);
        tb_nuvem(x, N[i][1] - (45 * l >> 8) - alto + 4, l, 1, 6 - (e[1] >> 5), 0);
    }
    l = mt.nn < 3u ? 3 : mt.nn < 4u ? 2 : 1;
    for (i = 0; i < (int32_t)mt.nn; i++)                        /* cada tecla traz as dela: azuis soando, brancas depois, e mais curtas até sumir */
        for (j = 0; j < l; j++) {
            int32_t am = mt.n[i].am, y = 96 + ((clamp(150 - (mt.n[i].n - 36) * 2, 34, 156) - 96) * (e[4] + 40) / 296) + (j ? j * 22 - 33 : 0);
            x = 240 - (int32_t)(mt.n[i].id * (uint32_t)(150 + j * 34) / 6144u * 6u + (uint32_t)j * 30u) % 380;
            d14_linha(x, 36 + (am * 90 >> 8), clamp(y, 34, 158), mt.n[i].on ? T_A : T_B);
        }
    for (i = 0; i < e[5] >> 5; i++) {                           /* PINGOS */
        uint32_t s = tl_sorte((uint32_t)i + 40u);
        tl_r(240 - (int32_t)((anda / 1024u * (12u + (s >> 20 & 7u)) + s % 250u) % 250u), 36 + (int32_t)(s >> 9) % 120, 2, 1, T_B);
    }
}
