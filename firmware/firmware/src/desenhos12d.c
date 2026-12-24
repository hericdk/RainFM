/* RainFM, etapa 12, G: a cena das nuvens (os 8 sons de GRÃOS). Entra em telas_desenhos.c no lugar de dn_nuvens().
 * Todo ajuste enche nuvem por nuvem: em 0 nenhuma, no meio metade delas, e a da vez pela parte que falta */
MT_FN int32_t d12_vez(int32_t v, int32_t i, int32_t n) { return clamp(v * n - i * 256, 0, 256); }        /* v 0..256: a parte da nuvem i, de n */
#if D12_VENTO
/* etapa 14: o vento atrás das nuvens, sempre da direita para a esquerda. CORO: de 3 a 7 linhas, cada vez mais onduladas. SALA: mais compridas.
 * Com nota, passa mais depressa. As de cima nascem à esquerda da lua (e do sol com o halo inteiro); as pontas são pontilhadas */
MT_FN void d12_vento(int32_t coro, int32_t sala)
{
    static const uint8_t Y[7] = {84, 132, 50, 110, 146, 68, 121};
    int32_t i, j, x, l, d;
    for (i = 0; i < 7; i++) {
        l = (44 + i * 5 % 13 + (sala * 76 >> 8)) * (i < 3 ? 256 : d12_vez(coro, i - 3, 4)) >> 8;
        d = 250 - (int32_t)(((mt.t * 2u + mt.anda) * (uint32_t)(34 + i * 5 % 7 * 3) / 2048u + (uint32_t)i * 157u) % 390u);        /* a ponta da frente */
        for (j = 0; j < l; j++) {
            x = d + j;
            if (x < (Y[i] < 92 ? 168 : 240) && (((j < 8 || l - j < 14 || (Y[i] < 92 && x > 156)) & x) == 0))
                tl_p(x, Y[i] + mt_s(j * 19 + (int32_t)(mt.t / 7u) + i * 300, 2 + (coro * 5 >> 8)), i & 1 ? T_CZ : T_B);
        }
    }
}
#endif
MT_FN void dn_nuvens(void)
{
    static uint32_t vt[NVOICE] __attribute__((section(".lowram")));
    static uint8_t dono[NVOICE] __attribute__((section(".lowram")));                                /* a nuvem de cada voz: a mais perto da coluna da tecla que ninguém pegou */
    static const uint8_t NOITE[8] = {1, 0, 0, 1, 1, 1, 0, 0};
    const int32_t *e = mt.e;
    uint32_t p = TSEL->preset & 7u, noite = NOITE[p], s;
    int32_t n = 7, i, k, j, x, y, l, a, g, esc, qt = e[3] * 6 + 256, fx[5];
    static const uint8_t P[5] = {P_DLY, P_CHOR, P_DIST, P_TFLT, P_REV};
    int32_t cx[7];
    for (i = 0; i < 5; i++)
        fx[i] = mt.p[P[i]] * 256 / 127;
    fx[3] = tl_abs(mt.p[P_TFLT]) * 4;
    if (p == 6u || noite)
        tb_lua(fx[4], 1);
    else
        tb_sol(fx[4]);
#if D12_VENTO
    d12_vento(fx[1], fx[4]);
#endif
    n = clamp((qt + 255) >> 8, 1, 7);                           /* QUANTAS: de 1 a 7; a última nasce pequena */
    for (i = 0; i < n; i++)
        cx[i] = 120 + (((i & 1 ? 1 : -1) * ((i + 1) >> 1) * 32) * (150 + d12_vez(e[5], i, n) * 100 / 256) >> 8);        /* ESPALHA abre uma de cada vez */
    for (k = 0; k < (int32_t)mt.nn; k++) {
        uint32_t v = mt.n[k].v, usa = 0;
        if (vt[v] == mt.vt[v] && dono[v] < n)
            continue;
        for (j = 0; j < (int32_t)mt.nn; j++)
            if (j != k && vt[mt.n[j].v] == mt.vt[mt.n[j].v])
                usa |= 1u << dono[mt.n[j].v];
        for (i = 0, g = 999; i < n; i++) {
            x = tl_abs(cx[i] - 24 - d12_col(v) * 12 / 13) + (usa >> i & 1u) * 300 + (qt - i * 256 < 128) * 200;   /* (a que mal nasceu fica por último) */
            if (x < g)
                g = x, dono[v] = (uint8_t)i;
        }
        vt[v] = mt.vt[v];
    }
    for (int32_t vez = 2 * n; vez-- > 0;) {                     /* primeiro as paradas; por cima, as tocadas */
        int32_t toca = 0, luz, nasce;
        i = vez % n;
        nasce = clamp(qt - i * 256, 0, 256);
        for (k = 0; k < (int32_t)mt.nn; k++)
            if (dono[mt.n[k].v] == i)
                toca = mt.n[k].am + (mt.n[k].am * mt_cai(mt.n[k].id, 9) >> 9) + 8;
        if ((toca > 0) == (vez >= n))
            continue;
        s = tl_sorte((uint32_t)i + p * 16u + (uint32_t)(e[0] >> 4) * 8u + 3u);       /* FONTE: outro arranjo */
        esc = 60 + (d12_vez(e[2], i, n) * (80 - n * 3) >> 8);   /* TAMANHO */
        esc = (esc + (esc * toca >> 9)) * (64 + nasce * 3 / 4) >> 8;                       /* a nota incha a dela */
        x = cx[i] + (d12_vez(e[1], i, n) - 128) * 3 / 10 + mt_s((int32_t)(mt.t / 60u + mt.anda / 12u) + i * 200, 6);      /* ONDE: da esquerda para a direita */
        y = 64 + (i * 5 % 7) * 10 - ((d12_vez(e[4], i, n) - 128) >> 3) + ((((int32_t)(s >> 8 & 63u) - 32) * d12_vez(e[6], i, n)) >> 8);     /* ALTURA sobe; ACASO desarruma */
        k = clamp(cx[i] + (d12_vez(e[1], i, n) - 128) * 3 / 10 - 112, 0, 40);        /* a nuvem desvia da lua, nunca o contrário */
        a = 94 + (i * 5 % 7) * 3;
        y += y < a ? (a - y) * k / 40 : 0;
        luz = toca ? 256 : d12_vez(e[7], i, n);                              /* BRILHO acende */
        a = 26 * esc >> 8;
        l = 72 * esc >> 8;
        if ((k = d12_vez(fx[0], i, n)) > 0)                     /* DLY: até três sombras atrás, cada vez mais fracas */
            for (j = 3; j > 0; j--)
                if (k > (j - 1) * 85)
                    tl_elipse(x + l * (4 + j * 2) / 8 + 5 * j, y + 2, a * (5 - j) / 5 + 3, a * (5 - j) / 6 + 2, T_CZ, 13 - j * 3);
        g = toca ? 2 : 0;
        tb_nuvem(x - l, y - (66 * esc >> 8), esc, D12_COR || noite, 6 - (luz >> 5) - g, D12_COR == 1 ? !toca : D12_COR ? toca > 0 : 0);
#if D12_COR == 1
        if (toca)
            tb_nuvem(x - l, y - (66 * esc >> 8), esc, 0, 0, 0);
#endif
        y += 24 * esc >> 8;                                     /* a base da nuvem */
#if !D12_VENTO
        if ((k = d12_vez(fx[1], i, n)) > 0)                     /* CORO: até três fios que ondulam embaixo */
            for (g = 0; g < 1 + (k >> 7); g++)
                for (j = -l * k / 320; j < l * k / 320; j += 2)
                    tl_r(x + j, y + 4 + g * 4 + mt_s(j * 26 + (int32_t)mt.anda + g * 340, 2), 1, 1, T_B);
#endif
        if ((k = d12_vez(fx[2], i, n)) > 0)                     /* DIST: o raio desce */
            for (j = 0, g = x - 6; j < k * 26 >> 8; j++)
                g += j == 9 || j == 18 ? -5 : j & 1, tl_r(g, y + j, 3, 1, T_B);
        if ((k = d12_vez(fx[3], i, n)) > 0)                     /* FILTRO: a neblina corta a nuvem em faixas, de baixo para cima */
            for (j = 0; j < (k * 44 >> 8) * esc >> 7; j += 5)
                for (g = clamp(x - l, 0, 240); g < clamp(x + l, 0, 240); g++)
                    if (tl_v(tl + (y - 1 - j) * 240 + g) != T_B)       /* (a lua e o sol ficam inteiros) */
                        tl_r(g, y - 1 - j, 1, 2, T_P);
    }
#if D12_COR == 2
    for (k = 240 * (lua_sobe ? 24 : 20); k < 240 * 170; k++)                      /* o céu claro: preto vira branco e branco vira preto */
        tl[k] = tl[k] == T_P || tl[k] == TB_X ? T_B : tl[k] == T_B ? T_P : tl[k];
#endif
}
