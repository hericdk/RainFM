/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: a tela do REC armado (telas_estudio.c es_gravar). O tamanho da gravação em blocos de um COMPASSO (16 passos de 1/16).
 *   rc_desenha(len, livre)   as linhas 14 a 152
 *   rc_knobs(b, len, ...)    KNOB 1 e 2 em rod[]
 * O bloco novo entra pela direita (régua) ou cresce de cima para baixo (pilha), e sai pelo mesmo lugar. O que ficou de fora do tamanho
 * continua na faixa: aparece em cinza, e volta quando ele cresce */
#define RC_B 256                                        /* um bloco inteiro dentro */
UI_SMALL static const char *rc_comp(char *b, uint32_t passos)    /* "2 COMPASSOS", "12 PASSOS"; ao lado, onde não cabe, 2 COMP e 12 PAS */
{
    uint32_t cabe = ft_on || (ce.mexe >= 0 ? (uint32_t)ce.mexe : rd.vez) == 0u;
    fmt_int(b, (int32_t)(passos % 16u ? passos : passos / 16u));
    str_cpy(b + str_len(b), passos % 16u ? " PASSOS" : passos == 16u ? " COMPASSO" : " COMPASSOS", cabe ? 12 : passos % 16u ? 5 : 6);
    return b;
}
UI_SMALL __attribute__((noinline)) static void rc_cinza(int32_t x0, int32_t y0, int32_t y1)     /* o branco vira cinza, de x0 à direita */
{
    int32_t x;
    for (; y0 < y1; y0++)
        for (x = x0; x < 240; x++)
            if (tl_v(tl + y0 * 240 + x) == T_B)
                tl_p(x, y0, T_CZ);
}
UI_SMALL static void rc_desenha(uint32_t len, uint32_t livre)
{
    static int32_t dentro = RC_B;                       /* quantos blocos estão dentro, em 1/256: anda até o tamanho */
    static uint32_t t0;
    int32_t alvo = livre ? 0 : (int32_t)((len + 15u) / 16u) * RC_B, k, x, f, fora = 0;
    uint32_t i, c, bat = (uint32_t)is_drum(TSEL);
    char b[28];
    dentro = ce.t - t0 > 400u ? alvo : dentro + (alvo - dentro) / 4 + (alvo > dentro) - (alvo < dentro);      /* (a tela abriu agora: já no lugar) */
    t0 = ce.t;
    for (i = len; i < NSTEP; i++)
        fora += bat ? (TSEL->dstep[i].on[0] | TSEL->dstep[i].on[1]) != 0 : TSEL->step[i].time == ST_NOTE && TSEL->step[i].n;
    /* a régua: 56 pontos por compasso, sempre a mesma medida */
    es_notas(TSEL, 0, NSTEP, 8, 56, 60, 122, 5, rec_quant_off, T_B);
    rc_cinza(livre ? 0 : 7 + (int32_t)len * 7 / 2, 50, 134);
    for (k = 0; k < 4; k++) {
        int32_t w = clamp((int32_t)len - k * 16, 0, 16) * 7 / 2;
        x = 7 + k * 56;
        f = clamp(dentro - k * RC_B, 0, RC_B);
        if (f < RC_B)                                   /* onde ainda não há bloco: o lugar dele, pontilhado */
            for (i = 0; i < 55u; i += 5u)
                tl_r(x + (int32_t)i, 50, 1, 1, T_CZ), tl_r(x + (int32_t)i, 133, 1, 1, T_CZ);
        if (!f)
            continue;
        x += (240 - x) * (RC_B - f) / RC_B;
        w = w ? w : 56;
        c = !ce.mexe && (k + 1) * RC_B >= alvo ? T_A : T_B;           /* azul: o que o KNOB 1 está pondo ou tirando */
        tl_r(x, 42, w - 2, 5, c);
        if (f == RC_B)
            tl_r(x + w - 2, 50, 2, 84, T_P);            /* (uma nota no fim não encosta no compasso seguinte) */
        tl_moldura(x, 50, w - 2, 84, c);
        tl_num(k + 1, x + 1, 31, c, 1, 0);
        for (i = 1; i < 16u; i++)                       /* os passos; mais altos, os tempos */
            if ((int32_t)i * 7 / 2 < w - 3)
                tl_r(x + (int32_t)i * 7 / 2, i & 3u ? 131 : 127, 1, i & 3u ? 2 : 6, c);
    }
    if (!livre && rec_count)
        for (k = 0; k < 4; k++)                         /* INÍCIO: CONTA */
            tl_num(4 - k, 180 + k * 16, 16, k == (int32_t)(ce.t / 500u % 4u) ? T_A : T_CZ, 1, 0);
    if (livre || track_empty(TSEL))
        tl_disco(livre ? 120 : 34, 92, (livre ? 20 : 12) + (tl_sen((int32_t)(ce.t / 2u)) * 2 >> 15), T_A);
    if (fora && !livre) {
        fmt_int(b, fora);
        str_cpy(b + str_len(b), fora == 1 ? " NOTA GUARDADA FORA" : " NOTAS GUARDADAS FORA", 24);
        tl_g(b, 121, 140, T_CZ, 1, 1);
    }
}
UI_SMALL static void rc_knobs(char *b, uint32_t len, uint32_t vazio, uint32_t livre)
{
    if (livre)
        es_lista(0, "TAMANHO", "LIVRE", 5, 0);
    else {
        rc_comp(b, len);
        if (len % 16u)
            rod_num(0, "TAMANHO", (int32_t)len, 1, NSTEP), str_cpy(rod[0].v, b, sizeof rod[0].v);
        else
            es_lista(0, "TAMANHO", b, 4u + vazio, len / 16u - !vazio);
        rod_param(1, "CLIQUE", &GP[G_CLOCK], song.g[G_CLOCK]);
    }
}
