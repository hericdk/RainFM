/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: a abertura (0.5, etapa 6): o nome na noite e, embaixo dele, a cena do trem do criador (tela_criador.c tc_trem) com a nuvem escura, os
 * pássaros no fio, o trem e a chuva. Som e desenho são um movimento só: chuva_perto(t), de som_ligar.c, diz a cada instante quantas gotas se
 * veem, quanto o campo e o trem andam (a soma dela: vêm devagar e correm no auge), quando o bando voa e como tudo some no fim.
 * Quem chama é main.c, com o som, os botões e o USB já correndo: cada quadro leva o tempo que levar e nada espera por ele. */
#define AB_FIM SL_FIM
#define AB_TREM 9000                                    /* quanto se anda até a ponta do trem entrar */
#define AB_NUVEM 98                                     /* a base das nuvens: dali nascem as gotas */
#define AB_DESCE 92                                     /* a cena do criador, tantas linhas mais embaixo */
/* o que cada ligada sorteia, sempre tirado de ab_semente (0.5, etapa 11): de 1 a 4 nuvens (tamanho, lugar e passo), os postes, os pássaros e o
 * fundo. Nada fica guardado: o quadro t é só conta de t e da semente. De onde ela vem no aparelho: main.c ab_sorteia; no emulador, de quem chama */
static uint32_t ab_semente;
UI_SMALL __attribute__((noinline)) static int32_t ab_r(uint32_t i, int32_t de, int32_t ate) { return de + (int32_t)((tl_sorte(ab_semente + i * 977u) >> 4) % (uint32_t)(ate - de + 1)); }
#ifdef FELUCCA_CRIADOR
UI_SMALL __attribute__((noinline)) static void ab_monta(void)                    /* os postes, os pássaros e o fundo */
{
    int32_t i, x = ab_r(1, 0, 239);
    ab_cena.topo[0] = (uint8_t)ab_r(2, 42, 58), ab_cena.topo[1] = (uint8_t)ab_r(3, 42, 58);
    ab_cena.vao = (uint8_t)ab_r(4, 92, 148);
    ab_cena.fundo = (uint8_t)ab_r(5, 0, 3);
    ab_cena.n = (uint8_t)ab_r(6, 2, 6);
    for (i = 0; i < ab_cena.n; i++) {
        for (x += ab_r(7u + (uint32_t)i, 14, 32); x % 240 < 13 || x % 240 > 227 || tl_abs(x % 240 - ab_cena.vao) < 13; x += 13) {}     /* (longe dos postes) */
        ab_cena.lugar[i] = (uint8_t)(x % 240);
    }
}
#endif
UI_SMALL static int abertura(int32_t t)                 /* o quadro do instante t (ms); 0 quando acabou */
{
    int32_t e = chuva_perto(t), f = t < SL_SOBE ? 16 : e * 17 >> 12, u, y, i, anda = 0;
    if (t >= AB_FIM)
        return 0;
    ce.t = (uint32_t)t + 1u;
    tl_limpa();
#ifdef FELUCCA_CRIADOR
    struct { int32_t esc, x, base, v; } nv[4];
    int32_t n = ab_r(0, 1, 4), k, soma = 0;
    ab_monta();
    for (k = 0; k < n; k++) {                           /* cada nuvem na sua parte da tela quando a chuva chega; poucas, grandes. A maior anda mais depressa */
        int32_t w = 240 / n;
        nv[k].esc = ab_r(20u + (uint32_t)k, 70 + w, 120 + 320 / n);
        nv[k].v = 9 + nv[k].esc / 30;                   /* pontos por segundo */
        nv[k].x = w * k + w / 2 + ab_r(30u + (uint32_t)k, -w / 6, w / 6) - nv[k].esc * 72 / 256 + nv[k].v * 3;
        nv[k].base = AB_NUVEM + ab_r(40u + (uint32_t)k, -8, 11);
        soma += nv[k].esc;
    }
    for (i = 0; i < t; i += 4)                          /* o caminho andado; no fim o trem segue no passo dele, sem frear */
        anda += chuva_perto(i < SL_SOBE ? i : SL_SOBE) >> 6;
    tc_trem(4, 260 + ab_r(19, 0, 239) + anda / 300, (anda - AB_TREM) * 10 / 73, t * 4096 / 2600 & 4095, e > 3500 ? 255 : 0);       /* (4: só o trem, os fios e o bando) */
    for (y = 127; y >= 28; y--)                         /* a cena desce */
        memcpy(tl + (y + AB_DESCE) * 240, tl + y * 240, 240);
    memset(tl, T_P, (28u + AB_DESCE) * 240u);
    for (i = 0; i < e >> 5; i++) {                      /* tantas gotas quanto se ouve; cada uma nasce na base de uma nuvem, onde ela está na hora */
        uint32_t h = tl_sorte((uint32_t)i + 50u);
        int32_t c, l = 5 + (e >> 9), x = (int32_t)(h >> 16) % soma, p = 170 + (int32_t)(h >> 25);
        for (k = 0; x >= nv[k].esc; k++)
            x -= nv[k].esc;
        c = TB_CHAO + AB_DESCE - nv[k].base;
        y = (t + (int32_t)(h & 2047u)) % ((c + 12) * 1000 / p);             /* há quantos ms ela saiu da nuvem */
        x = nv[k].x + (x * 126 >> 8) + 8 - nv[k].v * (t - y) / 1000;
        y = y * p / 1000;
        for (u = 0; y < c && u < l && u <= y; u++)
            tl_p(x + (y - u) / 8, nv[k].base + y - u, T_B);
        for (u = -1; y >= c && u < 2; u += 2)           /* o respingo */
            tl_p(x + c / 8 + u * (2 + (y - c) / 2), (TB_CHAO + AB_DESCE) - 1 - (y - c) * (c + 12 - y) / 9, T_B);
    }
    for (k = 0; k < n; k++)                             /* as nuvens, atrás do nome, para a esquerda */
        tb_nuvem(nv[k].x - nv[k].v * t / 1000, nv[k].base - (nv[k].esc * 90 >> 8), nv[k].esc, 2, 0, 0);
#endif
    u = clamp(256 - (t - 250) * 256 / 900, 0, 256);
    u = u * u >> 8, u = u * u >> 8;                     /* o nome chega depressa e assenta */
    if (t > 250)
    {
        static const int8_t BD[5][2] = {{-3, -2}, {3, -2}, {-3, 2}, {3, 2}, {0, 0}};
        for (i = 0; i < 5; i++)                         /* o preto em volta, e o nome por cima: as nuvens nunca encostam nele */
            nome_rain(23 + BD[i][0], 40 + BD[i][1] + u * 12 / 256, 5, i < 4 ? T_P : T_B, 16 - u / 16);
    }
    f = f < t / 20 ? f : t / 20;
    if (f < 16)
        tl_rd(0, 0, 240, 240, T_P, 16 - f);             /* a cena chega, e no fim tudo some com a chuva */
    tl_manda();
    return 1;
}
