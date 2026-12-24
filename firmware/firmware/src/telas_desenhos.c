/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: os desenhos da nona leva (HARPA, NUVENS, RAIN, VINYL, OCEAN, WIND, RADIO, RISER e o rosto do VOZ), para a tela VCO e a HOME 2.
 * Entra em ui_chuva.c logo depois de tela_criador.c (usa pn_*, tb_nuvem, tb_ceu, tb_predios, ef_campo, ef_disco). Quem chama: mt_inst()
 * (telas_motor.c). Nada de estado novo: tudo sai de mt, ce e pn; o rascunho do quadro é mt.r e mt.y. Todos desenham para a VCO (linhas 17 a
 * 169); na HOME 2 dn_som() desce o desenho e corta em 32 a 165. Azul só na parte que o knob girado mexe. */
#ifndef DN_MAGRO
#define DN_MAGRO 0                                              /* 1: sem o sopro, o tracejado, o SORTEIO e a barra do TEMPO e a língua pontilhada no rosto, sem ZUMBIDO na harpa, 
                                                                 * sem a nuvem do WIND e o mostrador do RADIO, e a RAIN com os pingos da CHUVA POR NOTA */
#endif
#ifndef DN_SEM_RUIDO
#define DN_SEM_RUIDO 1                                          /* 1: a TV fora do ar (mt_ruido) sai; HISS, NZ e BITCRUSH usam o chiado do RADIO */
#endif
MT_FN uint32_t dn_az(int32_t k, uint32_t c) { return mt_az((uint32_t)k) == T_A ? T_A : c; }      /* ajuste k (0..7) do motor. Nos motores GRÃOS, RUÍDO e FÍSICO, e[0] já é o do KNOB 1 (mt.k1) */

/* ---------------------------------------------------------------- a harpa: três oitavas de cordas brancas (as pretas, na corda vizinha) */
MT_FN void dn_harpa(void)
{
    static const uint8_t PESC[10] = {27, 31, 39, 47, 53, 56, 55, 51, 49, 54};       /* o pescoço, de 14 em 14 pontos, do x 62 */
    const int32_t *e = mt.e;
    uint32_t az = dn_az(3, dn_az(6, T_B));                      /* ABAFA e ZUMBIDO são das cordas */
    int32_t x, i, j, k, y, y1;
    tl_r(59, 27, 5, 131, T_B);                        /* a coluna, a coroa e o pé */
    mt_d(61, 32, 5, T_B);
    tl_r(57, 40 + (e[0] >> 5), 9, 2, mt_az(mt.k1));
    for (x = 64; x < 188; x++) {                                /* por coluna: o pescoço, a corda (de 5 em 5) e a caixa em trama */
        int32_t am = 0;
        i = (x - 62) / 14;
        y = PESC[i] + (PESC[i + (i < 9)] - PESC[i]) * ((x - 62) % 14) / 14;
        y1 = 150 - (x - 62) * 88 / 126;                         /* o tampo */
        j = y1 + 25 - (x - 62) / 9;
        j = j > 157 ? 157 : j;
        tl_rd(x, y1, 1, j - y1, dn_az(2, T_B), 3 + (e[2] * 9 >> 8));
        mt_b(x, y1 - 1, 1, 2);
        mt_b(x, j, 1, 2);
        k = x - 72;
        if (k >= 0 && k % 5 == 0) {
            for (i = 0; i < (int32_t)mt.nn; i++) {              /* de dó 3 a dó 6; o resto volta por oitavas */
                int32_t n = mt.n[i].n, a = mt_cai(mt.n[i].id, 1u + (uint32_t)(256 - e[3]) / 40u) * mt.n[i].am >> 8;
                while (n < 48)
                    n += 12;
                while (n > 84)
                    n -= 12;
                n -= 48;
                a = mt.n[i].on && a < 110 ? 110 : a;
                if (n / 12 * 7 + (n % 12 * 7 + 5) / 12 == k / 5 && a > am)
                    am = a;
            }
            for (j = y; j < y1; j++) {                          /* a barriga; ZUMBIDO entorta */
                int32_t u = (j - y) * 512 / (y1 - y), d = ((mt_s(u, 256) + (DN_MAGRO ? 0 : mt_s(u * 3, e[6] >> 1))) * am >> 8) * (5 + (e[5] >> 6)) * (384 + mt_s(MT_T(9000), 128)) >> 17;
                if (am)
                    tl_r(x - d, j, 2 * d + 1, 1, T_P), tl_p(x - d, j, az);
                tl_r(x + d, j, 1 + !!d, 1, am ? az : T_CZ);
            }
        }
        tl_r(x, y, 1, 7, dn_az(1, T_B));
    }
    mt_b(187, 54, 2, 24);                                       /* o ombro */
    mt_b(53, 157, 40, 4);
}

/* ---------------------------------------------------------------- GRÃOS: um céu de nuvens */
#if D12_NUVEM
#include "desenhos12d.c"
#else
MT_FN void dn_nuvens(void)
{
    static const uint8_t CEU[8] = {5, 2, 0, 3, 5, 1, 4, 2};      /* por som: bit 0 noite; bits 1 e 2: 0 nada, 1 sol, 2 lua e estrelas */
    const int32_t *e = mt.e;
    uint32_t p = TSEL->preset & 7u, c = CEU[p], s;
    int32_t n = 2 + (e[3] * 5 >> 8), i, k, x, esc, g;
    if (c & 2u)
#if D12_LUA
        tb_sol(0);
#else
        mt_d(182, 50, 17, T_B);
#endif
    if (c & 4u)
#if D12_LUA
        tb_lua(mt.p[P_REV] * 2, 1);
#else
        tb_ceu(200, 44, 72);
#endif
    for (i = 0; i < n; i++) {                                   /* as de trás menores e mais altas */
        s = tl_sorte((uint32_t)i + p * 16u + 3u);
        esc = clamp(64 + (e[2] >> 1), 0, 224 - n * 12) * (9 + (i * 9 / n)) >> 4;   /* (com muitas, um teto: o quadro custa como o LO-FI) */
        x = 120 + ((int32_t)(((uint32_t)i * 158u + (s & 31u)) & 255u) - 128) * (90 + e[5]) / 256 + ((e[1] - 128) >> 2);
        x += mt_s((int32_t)(mt.t / 60u + mt.anda / 12u) + i * 200, 20 + i * 4);                 /* passam devagar; com nota, mais depressa */
        for (k = 0, g = 0; k < (int32_t)mt.nn; k++)             /* a nota incha as nuvens perto da coluna dela */
            g += clamp(90 - tl_abs(x - pn_x(mt.n[k].n)), 25, 90) * mt.n[k].am >> 8;
        esc += esc * clamp(g, 0, 110) >> 8;
        tb_nuvem(x - (72 * esc >> 8), 48 + i * 92 / n + (((int32_t)(s >> 8 & 63u) - 32) * (64 + e[6]) >> 8) - ((e[4] - 128) >> 3) - (66 * esc >> 8), esc, c & 1u,
                 (256 - e[7]) >> 6, ce.mexe >= 0 && i == n - 1);
    }
}
#endif

/* ---------------------------------------------------------------- RAIN: a cidade de noite; cada nota chove na coluna dela */
MT_FN void dn_rain(void)
{
    uint32_t az = mt_az(mt.k1);
    const int32_t *e = mt.e;                                    /* PINGOS, ABAFA, ALTURA, PERTO */
    int32_t i, j, y, alto = 76 - (e[2] >> 3), l = 9 + (e[3] >> 4);
#if D12_LUA
    tb_lua(mt.p[P_REV] * 2, 1);
#else
    tb_ceu(222, 44, 100);
#endif
    tb_predios(0, 0, 156);
    mt_b(0, 156, 240, 1);
    pn_le(0);
    if (DN_MAGRO)
        pn_cai(alto + 6, 156, 7);
    for (i = 0; !DN_MAGRO && i < (int32_t)PN_QTD * 16; i++) {
        uint32_t s = tl_sorte(pn[i >> 4].t + (uint32_t)i), c = az;
        int32_t f = (int32_t)(ce.t - pn[i >> 4].t) - (int32_t)(s & 255u), x = (pn_x(pn[i >> 4].nota) * 15 / 16 - 16 & ~1) + (int32_t)((s >> 8 & 31u) * 5u >> 5) * 2;     /* (cada nota, 9 pontos; só colunas pares: duas gotas nunca se encostam) */
        if (!pn[i >> 4].nota || (i & 15) > (pn[i >> 4].leve ? 2 : e[0] >> 4) || f < 0 || f >= PN_CAI + PN_RESP)
            continue;
        j = f - PN_CAI;
        if (j >= 0) {                                           /* a roda na rua: PERTO alarga */
            j = 1 + j * (5 + (e[3] >> 4)) / PN_RESP;
            tl_aro2(x, 161, j, (j + 2) / 3, 1, dn_az(3, T_B), 16);
            continue;
        }
        j = f * f / 620 * (144 - alto) / PN_CAI;                /* o que já caiu: o risco cresce ao sair da nuvem */
        y = alto + 12 + ((uint32_t)(x - (D12_LUA ? 28 : 44)) < 88u) * 7;         /* a base da nuvem desta coluna: a do meio é mais baixa */
        tl_r(x, y + clamp(j - l, 0, 256), 1, j < l ? j : l, c);         /* (etapa 11) sempre 1 ponto de largura, como na GLO 1; PERTO: mais comprida */
    }
    for (i = 0; i < 3; i++)                                     /* a nuvem, por cima dos pingos: eles nascem embaixo dela. ALTURA sobe, ABAFA escurece */
        tb_nuvem(i * (D12_LUA ? 72 : 80) - (D12_LUA ? 42 : 34), alto - 40 + (i & 1) * 7, 150, 1, e[1] >> 6, dn_az(1, dn_az(2, 0)) != 0);
}

/* ---------------------------------------------------------------- VINYL: o disco da TEXTURA, que gira com a nota */
MT_FN void dn_vinyl(void)
{
    const int32_t *e = mt.e;
    uint32_t i;
    ef_disco(40 + e[3], e[1], e[6] >> 1, mt.nn ? (e[0] >> 6) + (e[5] >> 5) : 0, mt.anda, mt.anda, mt.nn ? 6 + (e[2] * 26 >> 8) : -60, mt.pg ? -1 : ce.mexe);
    for (i = 0; i < mt.nn; i++) {                               /* o sulco da nota: grave por fora, agudo por dentro */
        int32_t r = clamp(134 - mt.n[i].n, 38, 98);
        tl_aro2(112, 104, r, r * 46 / 104, 1 + (mt.n[i].am >> 7), T_B, 16);
    }
}

#include "desenhos14.c"
#if D14_MAR
#include "desenhos14m.c"
#endif
#if D14_VENTO
#include "desenhos14v.c"
#endif
/* ---------------------------------------------------------------- OCEAN, WIND, RADIO: os desenhos da TEXTURA, na força da nota */
MT_FN void dn_campo(uint32_t k)
{
    const int32_t *e = mt.e;
    int32_t x;
#if D14_MAR
    if (k == TX_WAVES) {
        d14_mar();
        return;
    }
#endif
#if D14_VENTO
    if (k == TX_WIND) {
        d14_vento();
        return;
    }
#endif
    ef_campo(k, 16 + (mt.nv * 3 >> 2) + (mt.nn ? e[3] >> 2 : 0), e[1], (e[0] + e[2] + e[6]) / 3);
    if (!DN_MAGRO && ce.mexe >= 0)                              /* um knob girando: uma faixa azul que sobe */
        for (x = 0; x < 240 * 36; x++) {
            uint8_t *p = tl + (134 - mt.t / 12u % 118u) * 240u + x;
            tl_c(p, tl_v(p) ? T_A : T_P);
        }
    if (k == TX_WAVES) {                                        /* o céu: só as ondas de baixo ficam */
        tl_r(0, 0, 240, 86, T_P);
#if D12_LUA
        tb_lua(mt.p[P_REV] * 2, 1);
#else
        tb_ceu(186, 50, 44);
#endif
        tl_r(0, 86, 240, 1, T_CZ);
    } else if (k == TX_WIND && !DN_MAGRO)                       /* a nuvem que o vento empurra */
        tb_nuvem(26 + mt_s((int32_t)(mt.t / 9u), 6 + (mt.nv >> 4)), 24, 220 + (mt.nv >> 3), 0, 0, 0);
    else if (k == TX_RADIO && !DN_MAGRO) {             /* o mostrador: a agulha é a ALTURA */
        tl_r(20, 74, 200, 36, T_P);
        tl_moldura(20, 74, 200, 36, T_B);
        for (x = 0; x < 19; x++)
            mt_b(30 + x * 10, 80, 1, x % 3 ? 6 : 11);
        tl_r(29 + (e[2] * 180 >> 8) + (mt.nn ? mt_s(MT_T(3000), 2) : 0), 78, 3, 28, dn_az(2, mt.nn ? T_B : T_CZ));
    }
}

/* ---------------------------------------------------------------- RISER: a rampa que enche com o ataque da nota */
MT_FN void dn_riser(void)
{
    const int32_t *e = mt.e;
    int32_t i, h, am = 0;
    for (i = 0; i < (int32_t)mt.nn; i++)
        am = mt.n[i].am > am ? mt.n[i].am : am;
    for (i = 0; i < 24; i++) {
        h = i * 11;
        h = 4 + ((h * (256 - e[3]) + (h * h >> 8) * e[3]) >> 8) * (68 + (e[2] >> 2)) / 256;     /* ASSOBIO curva a rampa */
        tl_rd(2 + i * 10, 163 - h, 4 + (e[0] >> 6), h, T_B, i * 11 < am ? 16 : 1 + (e[1] * 5 >> 8));
        tl_r(2 + i * 10, 163 - h, 4 + (e[0] >> 6), 2, mt_mx());
    }
}

/* ---------------------------------------------------------------- o VOZ: a cabeça em corte. Contas em 1/16 de ponto do desenho aprovado */
#define DN_S mt.r.s[0]                                          /* rascunho do quadro: a escala, o lápis */
#define DN_PX mt.r.s[1]
#define DN_PY mt.r.s[2]
#define DN_B mt.r.s[3]                                          /* a linha em que o pescoço acaba */
#define DN_X mt.r.s[4]                                          /* a coluna dele */
#define DN_COR ((uint8_t *)&mt.r.s[8])                          /* 240 colunas: 1, a língua azul */
#define DN_V mt.r.s[5]                                          /* 1: virada para a esquerda, no lado direito da tela */
MT_FN void dn_vai(int32_t x, int32_t y)
{
    DN_PX = (DN_X * 4096 + (x - 104 * 16) * DN_S + 2048) >> 12;
    DN_PY = (DN_B * 4096 + (y - 171 * 16) * DN_S + 2048) >> 12;
    if (DN_V)
        DN_PX = 239 - DN_PX;
}
MT_FN void dn_ate(int32_t x, int32_t y, uint32_t c)             /* preto: só anda */
{
    int32_t a = DN_PX, b = DN_PY;
    dn_vai(x, y);
    if (c)
        tl_linha(a, b, DN_PX, DN_PY, 1, c);
}
MT_FN void dn_vogal(int32_t v, int32_t *g)                      /* v 0..256 -> queixo, lombo x, y, costas, lábio (1/16) */
{
    static const int8_t V[5][5] = {{14, 41, 100, 20, 0}, {8, 57, 88, 26, -1}, {3, 62, 82, 29, -2}, {9, 40, 93, 22, 5}, {4, 38, 87, 24, 8}};
    int32_t k;
    const int8_t *p;
    v = clamp(v, 0, 255);
    p = V[v >> 6];
    for (k = 0; k < 5; k++)
        g[k] = p[k] * 16 + ((p[k + 5] - p[k]) * (v & 63) >> 2) + (k & 1 ? 1600 : 0);
}
#include "lingua_notas.c"
/* a língua: 8 pontos da vogal, ligados por curva (Catmull-Rom). passo 0: até onde vai cada coluna, e a trama; 1: o contorno de cima; 9: pontilhado */
MT_FN void dn_lingua(const int32_t *g, uint32_t c, int32_t passo)
{
    static const uint8_t F[5][4] = {{127, 121, 0, 0}, {148, 121, 1, 7}, {172, 114, 2, 14}, {178, 101, 2, 16}, {179, 90, 2, 16}};    /* x, y, quanto do queixo */
    int32_t p[11][2], i, k, d, v[2];
    for (i = 0; i < 5; i++)
        p[i][0] = F[i][0] * 16 - (g[0] * F[i][2] * 38 >> 8), p[i][1] = F[i][1] * 16 + (g[0] * F[i][3] >> 4) - (i > 1 ? g[5] * (i + 1) / 5 : 0);
    p[5][0] = (p[4][0] + g[1]) / 2 + 48, p[5][1] = (p[4][1] + g[2]) / 2 - 64;
    p[6][0] = g[1], p[6][1] = g[2];
    p[7][0] = g[3], p[7][1] = g[2] / 2 + 960;
    if (passo < 9)                                              /* (a pontilhada é só a VOGAL2) */
        ln_ergue(p);
    memcpy(p[8], p[0], sizeof p[0] * 3u);
    memset(mt.y[0], 255, 240);
    memset(mt.y[1], 0, 240);
    for (i = passo ? 128 : 0; i < (passo ? 448 : 512); i += passo ? passo : 1) {
        for (d = 0, k = i & 63; d < 2; d++) {
            const int32_t *q = &p[i >> 6][d];
            int32_t a = q[0], b = q[2], e = q[4], f = q[6];
            v[d] = b + ((((3 * b - a - 3 * e + f) * k + (2 * a - 5 * b + 4 * e - f) * 64) * k + (e - a) * 4096) * k) / 524288;
        }
        dn_vai(v[0], v[1]);
        if (passo)
            tl_p(DN_PX, DN_PY, passo < 9 && LN_AZUL(i) ? T_A : c);
        else {
            if (DN_PY <= mt.y[0][DN_PX])                        /* a coluna é da cor do contorno de cima */
                mt.y[0][DN_PX] = (uint8_t)DN_PY, DN_COR[DN_PX] = LN_AZUL(i);
            mt.y[1][DN_PX] = (uint8_t)(DN_PY > mt.y[1][DN_PX] ? DN_PY : mt.y[1][DN_PX]);
        }
    }
    for (i = 0; i < 240; i++)
        tl_rd(i, mt.y[0][i], 1, mt.y[1][i] - mt.y[0][i], DN_COR[i] ? T_A : T_CZ, 8);
}
/* os traços: x, y + 42 (o alto da cabeça só aparece quando ela diminui); x 0 troca o jeito: bits 0-1 cor (cabeça, boca, cinza, dente), 2-3 lábio
 * (meios), 4-5 queixo (meios), 6 sem levantar o lápis. Os primeiros DN_CAB são a cabeça por fora: a dos cantores do CORO é só ela */
#define DN_CAB 120u
static const uint8_t DN_T[] = {
    0, 0, 45, 42, 40, 54, 36, 72, 36, 92, 40, 110, 47, 126, 56, 138, 63, 149, 63, 166, 59, 188, 55, 213,
    0, 0, 45, 42, 47, 30, 55, 18, 70, 7, 92, 1, 116, 0, 140, 5, 160, 15, 175, 29, 183, 42, 186, 54, 189, 66, 185, 76, 190, 86, 198, 97, 204, 104, 202, 108, 194, 110, 190, 111, 190, 116,
    0, 73, 194, 121, 193, 125,
    0, 69, 188, 128,
    0, 37, 188, 130,
    0, 105, 193, 133, 192, 137,
    0, 97, 188, 142, 190, 150, 187, 157, 180, 161,
    0, 80, 161, 165,
    0, 64, 149, 169, 150, 176, 153, 183, 149, 192, 147, 213,
    0, 0, 173, 82, 181, 82, 180, 84,
    0, 2, 197, 105, 190, 93, 178, 86, 158, 83, 136, 85, 122, 91, 115, 102, 113, 122, 113, 213,
    0, 2, 188, 112, 136, 112, 128, 118, 123, 127, 121, 134, 123, 136, 126, 132, 130, 125, 136, 120, 148, 117, 165, 116, 178, 118, 184, 122, 188, 120, 188, 112,
    0, 2, 124, 149, 128, 157, 133, 165, 138, 174, 142, 184, 142, 192, 140, 196, 140, 213,
    0, 2, 113, 168, 118, 176, 118, 192, 120, 196, 120, 213,
    0, 2, 141, 199, 144, 199,
    0, 2, 141, 204, 144, 204,
    0, 2, 141, 209, 144, 209,
    0, 3, 186, 122, 186, 128, 187, 128, 187, 122,
    0, 35, 183, 130, 183, 137, 184, 137, 184, 130};
/* o CORO, os outros cantores: perfis inteiros atrás, em arco, aos pares, virados para o centro. É o contorno DN_T em escala */
typedef struct { uint8_t x, sobe, s, d; } co_par_t;             /* da borda à nuca (pontos); quanto está acima do rosto da frente e o tamanho, em 1/256 dele; trama */
#define CO_PASSO 44                                             /* seis rostos: entram dois a dois */
static const co_par_t CO_P[] = {{2, 0, 127, 7}, {14, 84, 104, 4}, {34, 155, 84, 2}};
static int16_t co_boca[6] __attribute__((section(".lowram")));                                      /* quanto a boca de cada um está aberta agora, em 1/16 do desenho: anda macio */
#define CO_I (i * DN_S >> 8)                                    /* as cordas vocais, do tamanho do rosto */
MT_FN void dn_traca(const int32_t *g, uint32_t c, uint32_t n)   /* c: as quatro cores, uma em cada 8 bits */
{
    uint32_t k, m = 0, i = 0;
    for (k = 0; k < n; k += 2) {
        const uint8_t *t = DN_T + k;
        if (!t[0]) {
            i = t[1] & 64, m = t[1];
            continue;
        }
        dn_ate(t[0] * 16 + (g[4] * (int32_t)(m >> 2 & 3) >> 1) - (m & 32 ? g[0] * 77 >> 8 : 0), (t[1] - 42) * 16 + (g[0] * (int32_t)(m >> 4 & 3) >> 1), i ? c >> (m & 3) * 8 & 255 : T_P);
        i = 1;
    }
}
/* a cabeça por dentro, até a linha fim: preta (com um fio preto em volta) e a trama d. Cada linha vai do ponto mais à esquerda ao mais à direita
 * do contorno; entre os lábios e abaixo do pescoço, onde ele falta, vale a linha de cima */
MT_FN void co_enche(const int32_t *g, uint32_t c, int32_t d, int32_t fim)
{
    int32_t y, a, b, a0 = 0, b0 = 0;
    dn_traca(g, T_N * 0x101u, DN_CAB);
    for (y = DN_B - (DN_S * 27 >> 5) - 1, y = y < 2 ? 2 : y; y < fim; y++) {     /* (do alto da cabeça) */
        uint8_t *p = tl + y * 240;
        for (a = 0; a < 239 && tl_v(p + a) != T_N; a++) {}
        for (b = 239; b > a && tl_v(p + b) != T_N; b--) {}
        if (b - a < 4) {
            if (!b0)
                continue;
            a = a0, b = b0;
        } else if (!b0)
            tl_hd(a, b, y - 1, T_P, 16);
        a0 = a, b0 = b;
        tl_hd(a - 2, b + 3, y, T_P, 16);
        tl_hd(a, b, y, c, d);
    }
}
static void co_todos(const int32_t *g0, int32_t nv)
{
    int32_t c = mt.p[P_FTYPE], s0, i, q, x, g[6] = {0}, base = DN_B;
    uint32_t cor = dn_az(P_FTYPE - P_E0, T_CZ);
    s0 = DN_S * (256 - (c < 40 ? c : 40) * 97 / 40) >> 8;       /* o da frente diminui, até 62 %, enquanto o primeiro par entra */
    g[4] = g0[4];                                               /* o bico do O e do U */
    for (i = NELEM(CO_P) * 2 - 1; i >= 0; i--) {
        const co_par_t *p = &CO_P[i >> 1];
        q = clamp((c - (i >> 1) * CO_PASSO) * 12, 0, 256);
        if (!q)
            continue;
        /* a boca: a da vogal (A aberta, I e U quase fechada) e do volume; cada um chega um pouco depois */
        x = (int32_t)mt.id < 30 + i * 25 ? co_boca[i] : g0[0] * clamp(nv * 3, 0, 256) >> 8;
        co_boca[i] = (int16_t)(co_boca[i] + (x - co_boca[i]) / 4 + (x > co_boca[i]) - (x < co_boca[i]));
        g[0] = co_boca[i];
        DN_V = i & 1;
        DN_S = s0 * p->s >> 8;
        DN_X = p->x - (p->x * (256 - q) >> 9) + (68 * DN_S >> 8);
        DN_B = base - (p->sobe * s0 >> 8) + ((256 - q) * (i > 1 ? 45 : 80) >> 8);      /* sobem de trás do par da frente, sem aparecer antes */
        q = DN_B + (DN_S >> 3);                                 /* (o pescoço desce até sumir atrás do par da frente) */
        co_enche(g, cor, p->d, q < base ? q : base);
        dn_traca(g, cor * 0x101u, DN_CAB);
        /* a boca: uma cunha preta, do canto até os lábios; fechada, é só a linha */
        for (x = 0; x <= g[0]; x += 16) {
            dn_vai(174 * 16, 89 * 16 + g[0] / 3);
            dn_ate(194 * 16, 87 * 16 + x, 256);                 /* (256: preto que risca) */
        }
    }
    tl_r(0, base, 240, 176 - base, T_P);
    DN_V = 0;
    DN_X = 104;
    DN_S = s0;
    DN_B = base;
    co_enche(g0, 0, 0, base);
}
MT_FN void dn_rosto(void)
{
    const int32_t *e = mt.e;
    int32_t g[6] = {0}, h[6] = {0}, i, x, y, u = 0, pont = 0, nv = mt.nn ? mt.nv : 0, nota = mt.nn ? mt.n[0].n : 60, a, d;
    uint32_t c[3], k = (uint32_t)mt.p[P_E2] * 5u / 3u;
    DN_S = 256 - mt.p[P_E3] * 3 / 2;                            /* BOCA */
    DN_X = 104, DN_V = 0;
    DN_B = 171;
    if (mt.p[P_E0] < 0)                                         /* a FALA: um pouco menor e mais alto, para a legenda caber embaixo */
        DN_S = DN_S * 13 >> 4, DN_B = 143;
    if (tc_voz)                                                 /* no criador: a janela da chuva */
        DN_S = mt.p[P_FTYPE] ? 144 : 90, DN_B = 107;
    /* a vogal de agora: de VOGAL a VOGAL2 no TEMPO, desde o começo da nota; SORTEIO puxa */
    if (nv && k)
        u = clamp((int32_t)((mt.id > 15000u ? 15000u : mt.id) * 4096u / ((16u + (k & 15u)) << (k >> 4))), 0, 256);
    mt.e[0] = ce_p(P_E0);                                       /* (VOGAL mesmo: mt_inst pôs ali o ajuste do KNOB 1, que nas vozes é o CORO) */
    dn_vogal(e[1], h);
    if (mt.p[P_E0] < 0)
        k = 0;
    else
        pont = !DN_MAGRO && (k || dn_az(1, 0));
    dn_vogal(e[0] + ((e[1] - e[0]) * u >> 8) + (nv && !DN_MAGRO ? ((int32_t)(tl_sorte(mt.t - mt.id) & 255u) - 128) * e[7] >> 9 : 0), g);
    if (mt.p[P_E0] < 0) {                                       /* a FALA: a boca faz a consoante e abre para a vogal */
        static const uint8_t F[10][5] = {{14, 41, 100, 20, 0}, {0, 41, 95, 20, 0}, {5, 60, 90, 26, 14}, {4, 60, 90, 26, 13}, {2, 62, 88, 28, 11}, {3, 60, 90, 26, 14},
                                         {12, 38, 92, 16, 0}, {6, 42, 77, 22, 0}, {3, 66, 82, 30, 5}, {0, 41, 95, 20, 0}};      /* queixo, lombo x, y, costas, ponta */
        uint32_t s;
        for (i = 0; i < (int32_t)mt.nn && mt.n[i].id != mt.id; i++) {}
        nota = nv ? mt.n[i % (int32_t)(mt.nn ? mt.nn : 1u)].n : 60;
        s = fala_silaba(mt.p, (uint32_t)nota);
        a = nv ? (int32_t)mt.id : 9999;
        d = fala_abre(mt.p, s, a - 30);                         /* (uns 30 ms a mais: um quadro para se ver) */
        x = fala_vogal(s, nv ? a : 0) >> 7;
        if (abc_ligado(TSEL)) {                                 /* o ABC: o que a fila está dizendo */
            const abc_t *w = &abc_v[TSEL - trk];
            s = FONE[w->fo % FO_N_].boca, d = s ? 0 : 256, s <<= 3;
            y = w->ant * 64, x = w->fo > 4u ? y : y + (w->fo * 64 - y) * clamp(w->t / 40, 0, 8) / 8;
        }
        dn_vogal(x, g);
        for (i = 0; i < 6; i++)
            if (i != 4)
                x = F[s >> 3][i > 4 ? 4 : i] * 16 + (i & 1 && i < 4 ? 1600 : 0), g[i] = x + (g[i] - x) * d / 256;
    }
    g[2] += mt_s(MT_T(4392), nv >> 4);
    if (!DN_MAGRO && k && cur_page()->scope == SC_ENGINE)       /* TEMPO: o caminho de uma vogal à outra */
        tl_rd(204, 22, 32, 1, T_B, 8), tl_r(204, 22, u >> 3, 2, dn_az(2, T_B));
    c[0] = dn_az(3, T_B), c[1] = dn_az(0, c[0]), c[2] = dn_az(3, T_CZ);
    if (mt.p[P_FTYPE])
        co_todos(g, nv);
    if (pont)
        dn_lingua(h, dn_az(1, T_B), 9);
    dn_traca(g, c[0] | c[1] << 8 | c[2] << 16 | T_B << 24, sizeof DN_T);
    ln_segue();
    dn_lingua(g, 0, 0);
    dn_lingua(g, dn_az(7, dn_az(0, T_B)), 1);
    /* as cordas vocais, atravessando a laringe: no agudo, mais barrigas e mais depressa; AR não deixa fechar */
    dn_vai(120 * 16, 146 * 16);
    a = nv * (101 + e[4]) / 357;
    d = mt_c(MT_T(clamp(nota * 210 - 4900, 2100, 11500)), 256);
    for (i = 0; i < 20; i++) {
        x = (mt_s(i * 27, 5 * a) * (128 + tl_abs(d) / 2) >> 8) + (i % 19 ? e[5] * 5 / 2 : 0);
        y = DN_PY * 256 + 128 + (mt_s(clamp((nota - 22) / 12, 1, 4) * i * 27, 2 * a) * d >> 8);
        k = dn_az(4, dn_az(5, T_B));
        tl_r(DN_PX + CO_I, ((y - x) >> 8) - 2, 1, 2, k), tl_r(DN_PX + CO_I, (y + x) >> 8, 1, 2, k);
    }
    if (nv < 13)
        return;
    /* o som: uma onda das cordas até fora da boca; grave comprida, agudo curta; NITIDEZ: de tracejada a cheia. AR: o sopro em volta dela */
    a = 16384 / clamp(659 - nota * 27 / 4, 112, 416);           /* 1024 avos por ponto */
    for (i = 0; i < 90; i++) {
        d = tl_sen(i * a - MT_T(9437)) >> 7;
        if (i < 44) {                                           /* na garganta: sobe, treme para os lados */
            y = 143 - i;
            x = (y > 128 ? 126 * 16 + (y - 128) * 4 : 118 * 16 + (y - 100) * 9 / 2) + (d * (19 + nv / 12) >> 8);
            y *= 16;
        } else {                                                /* fora da boca: anda e cresce */
            x = (146 + i) * 16 + g[4];
            y = 87 * 16 + g[0] / 2 + ((d * clamp(i * 5 - 180, 0, 48 + nv * 3 / 4) >> 8) * (90 + nv * 5 / 8) >> 8);
        }
        dn_ate(x, y, i % 44 && (DN_MAGRO || !(i / 3 % (e[6] < 60 ? 3 : e[6] < 100 ? 2 : 1))) ? dn_az(6, i < 74 ? T_B : T_CZ) : T_P);
#if D12_LINHA
        if ((d = d12_ras(i * 11, 0, 1)) > 1)                    /* (o traço sai das cordas vocais e vai para fora da boca) */
            tl_r(DN_PX - d / 2, DN_PY - d / 2, d, d, T_B);
#endif
        k = tl_sorte((uint32_t)i + mt.t / 60u * 97u);
        if (!DN_MAGRO && (int32_t)(k & 511u) < e[5])
            tl_r(DN_PX + (int32_t)(k >> 9 & 15u) - 8, DN_PY + (int32_t)(k >> 13 & 15u) - 8, 2, 1, dn_az(5, T_B));
    }
}

/* ---------------------------------------------------------------- SINO: o de igreja, que balança com a nota e abre ondas; e a fileira de sininhos,
 * um por tecla da oitava (as brancas na frente, as pretas atrás). Sem estado: o balanço é a soma do das notas que soam */
#define DN_BAL(i) (mt_s((int32_t)(mt.n[i].id * 1024u / (uint32_t)clamp(1500 - mt.n[i].n * 9, 500, 1250)), mt_cai(mt.n[i].id, 3)) * mt.n[i].am * D12_LADO(i) >> 8)
MT_FN void dn_sino(int32_t cx, int32_t cy, int32_t h, int32_t s, int32_t luz, uint32_t borda, uint32_t badalo)       /* cy: onde pende; s: o seno do ângulo (1/256) */
{
    static const uint8_t W[18] = {12, 26, 33, 36, 37, 38, 38, 39, 40, 41, 43, 45, 48, 52, 57, 62, 66, 66};  /* meia largura por altura, em h / 128 */
    int32_t c = 256 - (s * s >> 9), m = (h * 5 >> 3) + 2, x, y, r = (h >> 4) + 2, b = h + (h >> 5);
#if D12_SINO
    mt_d(cx + (s * b >> 8) + clamp(s * b >> 8, -(h * 3 >> 3), h * 3 >> 3), cy + (c * b >> 8), r, badalo);      /* a bolinha, atrás do sino: só o que passa da boca aparece */
#else
    tl_linha(cx, cy + h / 2, cx + (s * b >> 7) , cy + b, 1 + (h > 60), badalo);                    /* o badalo passa do sino: vai e volta mais longe */
    mt_d(cx + (s * b >> 7), cy + b, r, badalo);
#endif
    for (y = -2; y < h + (h >> 3); y++)
        for (x = -m; x <= m; x++) {
            int32_t v = (y * c + x * s) >> 8, u = (x * c - y * s) >> 8, k = v * 16 / h, w, a = tl_abs(u);
            if (v < 0 || v > h)
                continue;
            w = (W[k] * 16 + (W[k + 1] - W[k]) * (v * 256 / h & 15)) * h >> 11;
            if (a > w)
                continue;
            if (a > w - 2 || v < 2 || v > h - 2)
                tl_p(cx + x, cy + y, borda);
            else
                tl_p(cx + x, cy + y, v * 32 / h == 8 || v * 32 / h == 26 || TL_BY[(cy + y) & 3][(cx + x) & 3] >= luz + 6 - tl_abs(u + w / 3) * 16 / w ? T_P : T_B);
        }
}
#if D12_SINO
#include "desenhos12b.c"
#endif
static void dn_sinos(uint32_t q)
{
    int32_t v[4], i, j, k, s = 0, r, h;
    const int32_t *e = mt.e;
    int32_t mx = ce.mexe;
    for (i = 0; i < 4; i++)                                     /* os quatro knobs da página, na ordem em que aparecem */
        v[i] = e[(px_lado(cur_page(), P_E0 + (uint32_t)(mt.pg + i)) - P_E0) & 7u];
#define DN_K(i) (mx == (i) ? T_A : T_B)
    if (q) {
        for (k = 0; k < 12; k++) {
            uint32_t on = 0;
            for (i = 0, s = 0; i < (int32_t)mt.nn; i++)
                if (mt.n[i].n % 12u == (uint32_t)k)
                    s += DN_BAL(i), on = mt.n[i].on;
            j = (0x54A >> k) & 1;                               /* preta? */
            for (i = 0, r = 0; i < k; i++)
                r += !((0x54A >> i) & 1);
            h = (j ? 27 : 36) - k / 3 + (v[0] >> 6);
            i = j ? r * 33 + 3 : r * 33 + 20;
            tl_r(i, 23, 1, j ? 12 + k : 69 - k, on ? T_A : T_CZ);         /* a corda, até a viga */
            dn_sino(i, (j ? 35 : 91) + (j ? k : -k), h, clamp(s / 2, -100, 100), 5 + (v[2] >> 5), on ? T_A : DN_K(0), on ? T_A : DN_K(3));
        }
        tl_r(8, 20, 224, 3, DN_K(1));
        return;
    }
    for (i = 0; i < (int32_t)mt.nn; i++)
        s += DN_BAL(i) / 2;
    s = clamp(s, -80, 80);
    h = 78 + (v[0] >> 4);
#if D12_SINO
    d12_ondas_sino(v[1], mx == 1);
#else
    es_toques();
    for (i = 0; i < (int32_t)NELEM(es_tq.ar) * 2; i++) {        /* cada toque: duas ondas de cada lado, que andam até a borda */
        int32_t d = (int32_t)(ce.t - es_tq.ar[i >> 1].t) / 9 - (i & 1) * (14 + (v[1] >> 4));
        if (!es_tq.ar[i >> 1].vel || d < 0 || d > 70)
            continue;
        r = 52 + d;
        for (j = -r * 5 / 8; j <= r * 5 / 8; j++)
            for (k = -1; k < 2; k += 2)
                tl_hd(120 + k * tl_meia(r, r, j) - 1, 121 + k * tl_meia(r, r, j) + (d < 30), 100 + j, i >> 1 == (int32_t)((es_tq.vez + 9u) % 10u) || mx == 1 ? T_A : T_B, 16 - d / 6);
    }
#endif
    tl_r(70, 19, 100, 5, T_B);                                  /* a viga e o eixo */
    tl_r(116, 24, 9, 6, T_B);
    dn_sino(120, 30, h, s, 5 + (v[2] >> 5), DN_K(0), mt.alta >= 0 ? T_A : DN_K(3));
}

/* ---------------------------------------------------------------- quem chama: d = o desenho (MI_* - MI_DN; 11: os sininhos) */
MT_FN void dn_som(uint32_t d, int home)
{
    static void (*const F[6])(void) = {dn_rosto, dn_nuvens, dn_harpa, dn_rain, dn_vinyl, dn_riser};
    static const uint8_t DESCE[12] = {14, 8, 5, 0, 6, 0, 0, 0, 0, 0, 13, 13};
    uint32_t a = 17, b = 170;
#if D12_LUA
    lua_sobe = home ? DESCE[d] : 0;
#endif
    if (d < 6u)
        F[d]();
    else if (d > 9u)
        dn_sinos(d - 10u);
    else
        dn_campo(d == 6u ? TX_WAVES : d == 7u ? TX_WIND : d == 8u ? TX_RADIO : TX_N);
    if (home) {
        a = split_vale ? 42 : 32, b = 166;
        if (DESCE[d])
            tl_copia(b, DESCE[d], b - 30u);
    }
    tl_apaga(a, b);                                             /* só na janela */
}
