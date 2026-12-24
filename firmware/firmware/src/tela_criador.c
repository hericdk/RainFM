/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: a tela do criador de músicas (o motor: criador.c). HOME na principal abre, HOME nela volta (a música fica nas faixas).
 * Abre com o estilo pronto nas faixas, parado: PLAY toca. Se já há música da pessoa, não mexe nela: PLAY pergunta antes.
 * Em cima a vizinhança (NORDESTE, SAMBA...) e o nome do estilo e o número dele na lista; no meio a cena do estilo, no andamento da música (parada a música, ela para); embaixo as quatro faixas, com o nome
 * do som (a escolhida em azul, um cadeado nas travadas) e os quatro compassos da volta: em branco a música, em azul o que a pessoa tocou.
 * A tecla soa na hora e fica, em azul, só na faixa escolhida (criador.c cri_m). Travada ou parada a música: só soa.
 *   SELECT estilo · PLAY começa / para · REC outra música · ALGORITHM faixa · PRESETS som dela · SEL (toque) trava · teclas: notas
 *   KNOB 1 número da música · 2 tom · 3 quanto ela muda sozinha · 4 andamento · EDIT + OCT- tira as suas notas da faixa; de novo, volta o que havia antes */
#ifndef FELUCCA_CRIADOR                         /* sem o motor (felucca.c): a tela não existe, e HOME abre os desenhos que dançam */
static int tc_shown(void) { return 0; }
static void tc_abre(void) { vis_open(); }
static void tc_draw(void) {}
static void tc_input(uint32_t pressed, uint32_t home, uint32_t notas) { (void)pressed, (void)home, (void)notas; }
static int tc_toque(uint32_t camada) { (void)camada; return 0; }
static int tc_desfaz(void) { return 0; }
static int32_t tc_oit(void) { return song.octave; }
/* (0.5, etapa 9b) as peças da cena que telas_desenhos.c usa: sem ela, o céu fica vazio */
UI_SMALL static void tb_nuvem(int32_t x0, int32_t y0, int32_t esc, uint32_t cena, int32_t menos, int az) { (void)x0, (void)y0, (void)esc, (void)cena, (void)menos, (void)az; }
UI_SMALL static void tb_predios(int32_t s, uint32_t luz, int32_t chao) { (void)s, (void)luz, (void)chao; }
UI_SMALL static void tb_ceu(int32_t x, int32_t y, int32_t h) { (void)x, (void)y, (void)h; }
#define LUA_X 202                               /* (desenhos14m.c: o reflexo no mar) */
static int32_t lua_sobe;
UI_SMALL static void tb_lua(int32_t luz, int estrelas) { (void)luz, (void)estrelas; }
UI_SMALL static void tb_sol(int32_t halo) { (void)halo; }
#else
#include "desenhos12.h"
#define TC_Y0 31                                /* a janela da chuva */
#define TC_Y1 127
#define TC_YF 128                               /* as faixas: 11 pontos cada */
#define TC_VE 1800u                             /* ms que a nota tocada fica na tela, no mínimo */
#define TC_ESPERA 500u                          /* ms parado depois de girar estilo ou número, tocando: aí a música troca */
static struct {
    uint8_t on, pend, tem, so_pronta;                /* so_pronta: a música está nas faixas e ninguém deu PLAY ainda */
    uint8_t estilo, nota, faixa, passo, vivo;   /* a última tecla: nota (ou tambor), faixa, onde a música estava; vivo: soou na hora */
    uint16_t num;
    uint32_t gira_t, pede_t, nota_t;
    uint32_t r, ult, bt[4];                     /* o relógio da cena, 1024 por tempo; o quadro anterior; a última pancada de cada grupo de tambores */
    uint32_t soma, resto;                       /* compassos inteiros entre a cena e a música; a sobra do relógio com a música parada */
    uint16_t falta;                             /* quanto a cena ainda tem de correr para chegar à música, depois do PLAY */
    uint16_t some, cresce;                      /* 0 a 4096: quanto a legenda já desceu, e quanto a faixa escolhida cresceu */
    uint8_t pos;                                /* a faixa que ganhou nota (1 a 3), 0 nenhuma */
} tc = {.num = 1};
#define TC UI_SMALL __attribute__((noinline)) static

TC int tc_shown(void) { return tc.on && !ui.home && !vis_on && !rec_wait && !ft_on && cur_page()->scope == SC_TRK; }
TC uint32_t tc_sorteia(void) { return (tl_sorte(fm1_ticks() ^ fm1_ms) >> 4) % 999u + 1u; }
TC void tc_comeca(uint32_t quieto)
{
    tc.pend = 0;
    tc.pede_t = 0;
    cri_quieto = tc.so_pronta = (uint8_t)quieto;
    if (!cri_comeca(tc.estilo, tc.num))
        ui_message("PARE A MÚSICA ANTES");
}
TC void tc_abre(void)
{
    vis_on = 0;
    tc.on = 1;
    tc.pede_t = tc.tem = 0;
    tc.num = (uint16_t)tc_sorteia();
    cri_abre();
    if (!cri_estado.havia && !song.playing)
        tc_comeca(1);
    ui.force = 1;
}
#if BOARD_SMK37
static void ct_abre(void);
#endif
TC void tc_fecha(void)
{
    tc.on = 0;
    if (cri_estado.ligado && tc.so_pronta && cri_intacta())
        cri_desfaz();                                                           /* (só olhou: tudo como estava) */
    else if (cri_estado.ligado)
        ui_message("FICOU NAS FAIXAS");
    cri_para();
#if BOARD_SMK37
    ct_abre();                                                                  /* (no SMK-37 PATCH anda 1, 2, 3, CONTROLES, 1) */
    return;
#endif
    go_home();                                                                  /* (0.4: HOME anda 1, 2, 3, 1; o remix ficou para depois) */
}
TC int tc_muda(void)                                                             /* OCT muda a música da faixa (senão, as suas teclas) */
{
    return cri_estado.ligado && song.sel < NPART && !(cri_estado.trava >> song.sel & 1u);
}
TC int32_t tc_oit(void) { return tc_muda() ? cri_estado.oit[song.sel] : song.octave; }

/* ---- as chuvas. t: 0..4095, um compasso; p: a pancada do tempo, 255 caindo a 0. Desenham na janela; o resto é coberto depois */
TC int32_t tc_sn(int32_t a) { return tl_sen(a * 4) >> 8; }                      /* 256 a volta, -127..127 */
TC void tc_gotas(uint32_t n, int32_t k, int32_t len, int32_t inc, int32_t bal, int32_t chao, int32_t t)
{
    uint32_t i;
    int32_t h = chao - TC_Y0 + 30, j;
    for (i = 0; i < n; i++) {
        uint32_t s = tl_sorte(i + 1u);
        int32_t y = (int32_t)((s & 1023u) * (uint32_t)h >> 10) + h * (k + (int32_t)(s >> 20 & 1u)) * t / 4096, x;
        y %= h;
        x = (int32_t)(s >> 10 & 255u) + y * inc / 16 + (bal ? bal * tc_sn(t / 16 + y / 2) / 127 : 0);
        x = (x + 240) % 240;
        y += TC_Y0;
        if (y < chao) {
            for (j = 0; j < len && y - j >= TC_Y0; j++)
                tl_p(x - j * inc / 16, y - j, T_B);
        } else if (chao < TC_Y1 && y - chao < 12) {                             /* o respingo */
            j = (y - chao) * (12 - y + chao) / 5;
            tl_p(x - (y - chao) / 2 - 2, chao - j, T_B);
            tl_p(x + (y - chao) / 2 + 2, chao - j, T_B);
        }
    }
}
TC void tc_palma(int32_t x, int32_t y, int32_t h, int32_t v)
{
    int32_t j, k, r;
    for (j = 0; j < h; j++)
        tl_r(x + v * j * j / (h * h), y - j, 2, 1, T_B);
    for (k = 0; k < 7; k++) {
        int32_t a = 128 + k * 21 + v;
        for (r = 0; r < 28; r++)
            tl_r(x + v + r * tc_sn(a + 64) / 127, y - h + r * tc_sn(a) / 160 + r * r / 36, 2, r & 2 ? 3 : 2, T_B);
    }
}
/* ---- a cena do trem: 0 ANIME (dia) · 1 DRUM+BASS, LIQUID, JUNGLE (noite, lua) · 2 LO-FI (noite calma, a chuva das notas) · 3 CITY POP (sol em faixas, prédios).
 * TB_X: preto que é de alguma coisa (número acima de T_N, tl_manda() já manda como preto): poste e fio viram pretos na frente da nuvem,
 * do sol e do trem branco. Tudo anda pelo relógio da música; só o voo dos pássaros é em ms */
#define TB_X (T_N + 1)
#define TB_CHAO 107
#define TB_BASE 68                               /* a base das nuvens de chuva (cena 2): dali nascem os pingos (0.5, etapa 10a) */
#define TB_VOO 2600u                             /* ms de um voo */
static const uint8_t TB_NUVEM[][3] = {           /* os gomos, de trás para a frente: x, y, raio */
    {70, 45, 12}, {84, 52, 11}, {58, 54, 11}, {72, 58, 14}, {92, 63, 12}, {46, 68, 12}, {104, 73, 10}, {80, 71, 14}, {60, 74, 13},
    {13, 85, 7}, {118, 80, 10}, {27, 80, 10}, {132, 86, 6}, {100, 84, 11}, {44, 85, 11}, {84, 87, 12}, {64, 88, 10}};
static const uint16_t TB_AVE[][8] = {                                          /* 16 x 8 pontos: 16 bytes cada */
    {0x0E00, 0x3F00, 0x0F00, 0x0FE0, 0x07F0, 0x03F8, 0x01BC, 0x008C},   /* pousada */
    {0x8001, 0xC003, 0x700E, 0x3C3C, 0x1FF8, 0x07E0, 0x03C0, 0x0180},   /* asas em V */
    {0x0000, 0x1C38, 0x7E7E, 0xC7E3, 0x83C1, 0x0180, 0x0000, 0x0000},   /* planando */
    {0x0000, 0x0180, 0x07E0, 0x1FF8, 0x3DBC, 0x700E, 0x6006, 0x4002},   /* asas embaixo */
};
/* os postes e os pássaros. topo: o alto do poste 0 e do 1; vao: quanto vai do 0 ao 1 (o resto dos 240 volta ao 0); n pássaros, cada um no seu
 * lugar do fio, contado do poste 0. O criador usa sempre TB_CENA; a abertura sorteia a dela (splash.c), com o fundo: 1 serra, 2 cidade */
typedef struct { uint8_t topo[2], vao, n, lugar[6], fundo; } tb_cena_t;
static const tb_cena_t TB_CENA = {{44, 55}, 120, 4, {28, 47, 66, 92}, 0};
static tb_cena_t ab_cena;
static uint32_t tb_t;                            /* quando o bando saiu (0: pousado) */

TC void tb_r(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)            /* retângulo que vira preto na frente do que é branco */
{
    int32_t i;
    for (; h-- > 0; y++)
        for (i = x; i < x + w; i++)
            if ((uint32_t)i < 240u) {
                uint8_t *q = tl + y * 240 + i;
                uint32_t v = tl_v(q);
                tl_c(q, v == T_B || v == T_A || v == TB_X ? TB_X : c);
            }
}
TC void tb_nuvem(int32_t x0, int32_t y0, int32_t esc, uint32_t cena, int32_t menos, int az)                                      /* gomos com a luz em cima à esquerda; à noite, em cinza */
{
    uint32_t i, k;
    for (i = 0; i < sizeof TB_NUVEM / 3u; i++) {
        const uint8_t *g = TB_NUVEM[i];
        for (k = 0; k < 5u; k++) {
            int32_t r = g[2] * esc >> 8, v = k ? r * (int32_t)(k - 1u) / 9 : 0, x = x0 + (g[0] * esc >> 8) - v, y = y0 + (g[1] * esc >> 8) - v, j;
            for (j = v - r; j <= r - v && y + j < y0 + (90 * esc >> 8); j++) {
                int32_t w = tl_meia(r - v, r - v, j);
                tl_hd(x - w, x + w + 1, y + j, k ? az ? T_A : cena ? T_CZ : T_B : cena ? T_P : TB_X,
                      k ? (cena ? (int32_t)k * (4 - (int32_t)cena) : (int32_t)k * 4 - (g[0] > 88 ? 2 : 0) + (k > 3u) * 2) - menos : 16);
            }
        }
    }
}
/* o carro, em retângulos: x, y, largura, altura, cor (0 corpo, 1 vidro, 2 preto, 3 azul, 4 cinza) */
static const uint8_t TB_CARRO[][5] = {
    {17, 2, 9, 15, 2}, {18, 3, 7, 13, 0}, {53, 2, 9, 15, 2}, {54, 3, 7, 13, 0}, {31, 17, 17, 3, 4},
    {5, 4, 8, 5, 1}, {19, 4, 5, 5, 1}, {30, 4, 8, 5, 1}, {41, 4, 8, 5, 1}, {55, 4, 5, 5, 1}, {66, 4, 8, 5, 1}};
TC void tb_trem(int32_t x, uint32_t dia)
{
    int32_t v, i, j, y = TB_CHAO - 22;
    const uint8_t cor[5] = {dia ? T_B : T_CZ, dia ? TB_X : T_F6, dia ? TB_X : T_P, T_A, T_F3};
    for (v = 0; v < 3; v++, x += 80) {
        for (j = 0; j < 17; j++) {                                              /* a silhueta: nada fora dela é tocado */
            int32_t a = j < 10 ? 11 - j : j < 12 || j > 15, e = v ? 0 : a, d = v < 2 ? 80 : 78 - a;
            tl_hd(x + e, x + d, y + j, j ? cor[0] : T_F3, 16);
            if (v != 1)
                tl_p(v ? x + d - 1 : x + e, y + j, T_F3);                       /* a beira do bico, para não sumir na nuvem branca */
            if (v < 2 && j)
                tl_r(x + 78, y + j, 2, 1, cor[2]);                               /* a junta */
        }
        for (i = 0; i < (int32_t)sizeof TB_CARRO / 5; i++) {
            const uint8_t *g = TB_CARRO[i];
            if (!(v ? v == 2 && i == 10 : i == 5))                              /* a janela da ponta é o para-brisa */
                tl_r(x + g[0], y + g[1], g[2], g[3], cor[g[4]]);
        }
        for (i = 0; i < 4; i++)                                                 /* as rodas */
            tl_disco(x + 13 + (i & 1) * 8 + (i >> 1) * 43, y + 19, 2, T_B);
        tl_r(x + (v ? 0 : 1), y + 12, v == 1 ? 78 : 77, 2, T_A);                /* a faixa */
        if (v != 1)
            for (i = 0; i < 14; i++)                                            /* para-brisa e farol, espelhados na cauda */
                for (j = 3; j < 14; j++)
                    if (j < 9 ? i > 12 - j : j > 9 && (uint32_t)(i - 1) < 5u)
                        tl_p(v ? x + 77 - i : x + i, y + j, j < 9 ? cor[1] : (uint32_t)(j - 11) < 2u && (uint32_t)(i - 2) < 3u ? T_B : TB_X);
    }
}
TC int32_t tb_fio(const tb_cena_t *q, int32_t dx, int32_t k)                    /* a altura do fio k a dx do poste 0 */
{
    int32_t i = dx >= q->vao, a = q->topo[i], b = q->topo[1 - i], l = i ? 240 - q->vao : q->vao;
    dx -= i * q->vao;
    return a + 4 + k * 4 + (b - a) * dx / l + (9 + 2 * k) * dx * (l - dx) / 3600;
}
TC int32_t tb_serra(int32_t x, int32_t m) { return tl_abs(tc_sn(x * 3)) * m / 40 + tl_abs(tc_sn(x * 5 + 60)) * m / 50; }    /* os morros do sol em faixas, m vezes mais altos */
/* os prédios: um por casa de 20 pontos, andando devagar. Baixos. Janelas acesas sorteadas; as azuis acendem no acorde */
TC void tb_predios(int32_t s, uint32_t luz, int32_t chao)
{
    int32_t x, i, j;
    for (x = -(s % 20); x < 240; x += 20) {
        uint32_t h = tl_sorte((uint32_t)(x + s) / 20u % 64u + 3u);
        int32_t y = chao - 13 - (int32_t)(h & 255u) * 20 / 384, w = 14 + (int32_t)(h >> 8 & 7u);
        tl_r(x, y, w, chao - y, T_CZ);
        tl_r(x + 1, y + 1, w - 2, chao - y, T_P);
        tl_rd(x + 1, y + 1, w - 2, chao - y, T_CZ, h & 2048u ? 5 : 0);
        for (j = y + 4; j < chao - 2; j += 5)
            for (i = 3; i < w - 3; i += 4) {
                h = tl_sorte(h);
                if (h & 64u)
                    tl_r(x + i, j, 2, 2, h & 896u ? h & 1024u ? T_F6 : T_CZ : luz ? T_A : T_F6);
            }
    }
}
#if D12_LUA
/* a lua e o sol: um lugar e um tamanho só, em toda tela. Só a fase muda. luz 0..256: nova, crescente, meia, cheia */
#define LUA_X 202
#define LUA_Y 57
#define LUA_R 14
static int32_t lua_sobe;                                                        /* quanto a tela desce o desenho depois de pronto (HOME 2) */
TC void tb_lua(int32_t luz, int estrelas)
{
    int32_t i, w, y = LUA_Y - lua_sobe;
    for (i = 0; estrelas && i < 24; i++) {
        uint32_t s = tl_sorte((uint32_t)i + 9u);
        tl_p((int32_t)(s & 255u), 34 + (int32_t)(s >> 9 & 63u), T_CZ);
    }
    for (i = -LUA_R; i <= LUA_R; i++) {
        w = tl_meia(LUA_R, LUA_R, i);
        tl_hd(LUA_X - w, LUA_X + w + 1, y + i, T_P, 16);
        tl_hd(LUA_X - w, LUA_X + w + 1, y + i, T_CZ, 3);                        /* a parte no escuro */
        tl_hd(LUA_X + w - 2 * w * (luz > 240 ? 256 : 20 + luz * 7 / 8) / 256, LUA_X + w + 1, y + i, T_B, 16);
    }
}
TC void tb_sol(int32_t halo)                                                    /* o halo cresce com o efeito */
{
    tl_elipse(LUA_X, LUA_Y - lua_sobe, LUA_R + (halo >> 4), LUA_R + (halo >> 4), T_CZ, 6);
    tl_disco(LUA_X, LUA_Y - lua_sobe, LUA_R, T_B);
}
#else
TC void tb_ceu(int32_t x, int32_t y, int32_t h)                                  /* a lua em x, y e as estrelas, por h linhas */
{
    uint32_t i;
    tl_disco(x, y, 11, T_B);
    tl_disco(x - 5, y - 2, 10, T_P);
    for (i = 0; i < 24u; i++) {
        uint32_t s = tl_sorte(i + 9u);
        tl_p((int32_t)(s & 255u), y - 10 + (int32_t)(s >> 9 & 31u) * h / 32, T_CZ);
    }
}
#endif
/* s: quanto o campo andou; trem: onde ele está (0 a 7200, da direita à esquerda; fora disso não há trem). Quem chama dá o relógio */
TC void tc_trem(uint32_t cena, int32_t s, int32_t trem, int32_t t, int32_t prato)
{
    uint32_t alto = 1, toca = song.playing != 0;         /* 240 por passo */
    const step_t *f = trk[2].step, *solo = &f[trk[2].seq_idx & 63u];
    int32_t i, k, x, y, dx, c;
    const tb_cena_t *q = cena > 3 ? &ab_cena : &TB_CENA;
    for (i = 0; i < 64; i++)                                                    /* a nota mais aguda do solo */
        if (f[i].time == ST_NOTE && f[i].note[0] > alto)
            alto = f[i].note[0];
    if (tb_t ? ce.t - tb_t > TB_VOO + 400u : prato > 200 || (toca && trk[2].att < 16384 && solo->time == ST_NOTE && solo->note[0] + 4u >= alto))
        tb_t = tb_t ? 0 : ce.t | 1u;                                            /* o agudo do solo e o prato assustam o bando */
    if (cena == 1)
#if D12_LUA
        tb_lua(100, 1);
#else
        tb_ceu(212, 44, 32);
#endif
    if (cena == 2) {                                  /* céu fechado: a chuva fina e, por cima dela, as nuvens lado a lado, sem vão */
        tc_gotas(8, 2, 5, 2, 0, TB_CHAO, t);
        tl_r(0, 0, 240, TB_BASE, T_P);
        for (i = 0; i < 4; i++)
            tb_nuvem(i * 84 - 6 - s / 64 % 84, TB_BASE - 60, 171, 2, 0, 0);
    } else if (cena < 2)
        tb_nuvem(240 - (s / 64 + 186) % 400, 0, 256, cena, 0, 0);
    if (cena == 3)                                                              /* o sol: trama e cortes que engrossam para baixo */
        for (i = -38; i <= 38; i++) {
            x = tl_meia(38, 38, i);
            tl_hd(128 - x, 129 + x, 66 + i, TB_X, 16);
            if (i < -6 || (i + 7) % 7 >= 1 + (i + 7) / 8)
                tl_hd(128 - x, 129 + x, 66 + i, T_B, 16 - (i + 38) / 9);
        }
    for (x = 0; q->fundo & 1 && x < 240; x++) {
        y = 3 + tb_serra((x + s / 6) / 2, 5);
        tl_p(x, TB_CHAO - y, T_CZ), tl_rd(x, TB_CHAO - y, 1, y, T_CZ, 3);
    }
    if (cena == 3 || q->fundo & 2)
        tb_predios(s >> 2, toca && trk[1].att < 16384 && trk[1].step[trk[1].seq_idx & 63u].time == ST_NOTE, TB_CHAO);
    if (trem >= 0 && trem < 7200) {
        x = 244 - trem * 494 / 7200;
        if (cena)
            for (i = 0; i < 60; i++)                                            /* o farol abre na frente */
                tl_rd(x - 1 - i, TB_CHAO - 10 - i / 9, 1, 3 + i / 5, T_B, 9 - i / 8);
        tb_trem(x, !cena);
    }
    tl_hd(0, 240, TB_CHAO, T_B, 16);
    for (k = 0; k < 2; k++) {                                                   /* o campo: duas linhas, a de perto corre mais */
        int32_t per = 24 << k, o = s * (5 + k * 2) >> 2;
        for (x = -(o % per); x < 240; x += per)
            tl_hd(x, x + (6 << k), TB_CHAO + 4 + k * 6, k ? T_B : T_CZ, 16);
    }
    for (i = 0; i < 2; i++) {
        int32_t topo = q->topo[i], x0 = (30 + i * q->vao + 240 * 300 - s % 240) % 240;
        for (x = x0; x > -240; x -= 240) {
            tb_r(x - 1, topo, 3, TB_CHAO - topo, T_B);
            tb_r(x - 7, topo + 3, 15, 1, T_B);
            tb_r(x - 6, topo + 22, 5, 8, T_B);
            for (k = 0; k < 4; k++)
                tb_r(x + 2, topo + 4 + k * 4, 3, 1, T_B);
        }
        for (k = 0; !i && k < q->n; k++) {                                         /* os pássaros */
            int32_t d, m, n = 0;
            c = (int32_t)(ce.t - tb_t) - k * 50;
            dx = q->lugar[k];
            x = (x0 + dx) % 240;
            y = tb_fio(q, dx, 0) - 8;
            if (tb_t && c >= 0 && c < TB_VOO) {                                 /* uma volta no ar: sai do fio, sobe e volta */
                x -= tl_sen(c * 1024 / TB_VOO) * 42 >> 15;
                y -= tl_sen(c * 512 / TB_VOO) * (y - 32 - k * 3) >> 15;
                n = (c / 90 + k) & 3;
                n = n == 3 ? 2 : n + 1;
            }
            for (m = 4; m >= 0; m--)                                            /* contorno preto e depois o branco: a forma nunca se perde */
                for (d = 0; d < 128; d++)
                    if (TB_AVE[n][d >> 4] >> (d & 15) & 1u) {
                        c = x + (k & 1 ? 7 - (d & 15) : (d & 15) - 8) + (m == 1) - (m == 2);
                        tl_p(cena > 3 ? (c + 480) % 240 : c, y + (d >> 4) + (m == 3) - (m == 4), m ? TB_X : T_B);      /* (na abertura, quem sai por um lado entra pelo outro) */
                    }
        }
        for (dx = 2; dx < (i ? 239 - q->vao : q->vao - 1); dx++)
            for (k = 0; k < 4; k++)
                for (x = x0; x > -240; x -= 240)
                    tb_r(x + dx, tb_fio(q, i * q->vao + dx, k), 1, 1, k ? T_CZ : T_B);
    }
    if (cena == 2) {                                                            /* cada nota pinga na altura dela (telas_estudio.c) */
        pn_le(1);
        pn_cai(TB_BASE, TB_CHAO, 7);
    }
}

/* as pancadas da bateria, de verdade: a que a música toca e a dos dedos; com a faixa no mudo, nenhuma (voice.c, drums.c). 255 na hora, caindo a 0 num tempo */
TC void tc_batidas(int32_t *b)
{
    static const uint16_t M[4] = {0x0003, 0xC18C, 0x3E70, 1u << 11};            /* bumbos · caixas, palma, aro, conga, sino · chimbais, pratos, tons, ganzá · prato */
    uint32_t i, m, e;
    fm1_irq_off();
    m = vis_tam;
    vis_tam = 0;
    fm1_irq_on();
    for (i = 0; i < 4u; i++) {
        if (m & M[i])
            tc.bt[i] = ce.t;
        e = (ce.t - tc.bt[i]) * (uint32_t)song.g[G_BPM] / 59u;                  /* (1024 por tempo) */
        e = tc.bt[i] && ce.t - tc.bt[i] < 2000u && e < 1024u ? 255u - e / 4u : 0u;
        b[i] = (int32_t)(e * e / 255u);
    }
}
TC void tc_chuva(uint32_t e, int32_t t, int32_t p)
{
    int32_t i, j, x, y, a, g = t >> 8, b[4];
    tc_batidas(b);
    for (i = 0; i < 3 && !song.playing; i++)                                    /* parada: um pulso no tempo, a metade do que é tocando */
        if (b[i] < p >> (i & 1))
            b[i] = p >> (i & 1);
    if (e < 4u) {
        uint32_t q = (tc.r - tc.r / 16u) >> (e == 2u);                          /* 240 por passo; LO-FI: tudo na metade da pressa */
        tc_trem(e, (int32_t)(q * 3u / 80u), (int32_t)(q % (e ? 7680u : 15360u)) - (e ? 0 : 7680), t, b[3]);
        return;
    }
    switch (e) {
    case 4:                                                                     /* túnel de luz: os quadros andam um lugar por tempo */
        tl_linha(0, 28, 240, 126, 1, T_F1);
        tl_linha(0, 126, 240, 28, 1, T_F1);
        a = 1023 - (t & 1023);
        x = (168 << 6) - a * a / 1024 * 58 / 16;                                /* o de fora: 110 a 168, depressa na batida */
        for (i = 0; i < 7; i++, x = x * 167 / 256) {
            j = i + (t >> 10);
            y = (x * 45 / 110) >> 6;
            a = x >> 6;
            tl_moldura(120 - a, 77 - y, 2 * a, 2 * y, (j & 3) == 3 ? T_A : j & 1 ? T_CZ : T_B);
        }
        a = 3 + b[0] / 32;                                                      /* a luz do fundo cresce no bumbo */
        tl_elipse(120, 77, a * 2, a, T_B, 8);
        tl_elipse(120, 77, a, a / 2, T_B, 16);
        for (i = 0; i < 24; i++)
            if (i < 10 || i > 13) {
                a = 2 + b[i % 3] * (7 + (int32_t)(tl_sorte((uint32_t)i) >> 9 & 7u)) / 255;
                tl_r(i * 10 + 2, TC_Y1 - a, 6, a, T_P);
                tl_rd(i * 10 + 2, TC_Y1 - a, 6, a, T_B, 8);
            }
        tc_gotas(24, 2, 6, 0, 0, 200, t);
        break;
    case 5:                                                                     /* sol em faixas */
        tc_gotas(16, 1, 5, 2, 0, 98, t);
        a = 37 + b[0] / 85;
        tl_disco(120, 77, a, T_P);
        for (j = -a; j < 23; j++)
            if ((j + 66 - (t * 3 >> 9)) % 6 >= (j + 16) / 8)                     /* os cortes engrossam para baixo e sobem devagar */
                tl_hd(120 - tl_meia(a, a, j), 121 + tl_meia(a, a, j), 77 + j, T_B, j < -8 ? 16 : 14 - (j + 8) / 3);
        for (x = 0; x < 240; x++)
            if (tl_abs(x - 120) > 34)
                tl_p(x, 96 - tb_serra(x, 1), T_CZ);
        tl_r(0, 100, 240, 1, b[1] > 90 ? T_B : T_A);                            /* o horizonte acende na caixa */
        for (i = 0; i < 5; i++) {
            j = i * 820 + (t & 511) * 820 / 512;
            tl_r(0, 100 + j * j / 4096 * 27 / 4096, 240, 1, T_A);
        }
        for (i = -9; i < 10; i++)
            tl_linha(120 + i * 14, 100, 120 + i * 40, TC_Y1, 1, T_A);
        break;
    default:                                                                    /* praia: a de hoje, com a lua crescente */
#if D12_LUA
        tb_lua(60, 0);
#else
        tl_disco(122, 58, 15, T_B);
        tl_disco(116, 54, 14, T_P);
#endif
        tc_gotas(70, 2, 12, 0, 12, 110, t);
        for (x = 0; x < 240; x += 2) {
            y = 110 + tc_sn(x + t / 32) / 28;
            tl_rd(x, y, 2, TC_Y1 - y, T_B, 4);
            tl_r(x, y, 2, 1, T_B);
        }
        tc_palma(52, 112, 56, 9 + tc_sn(t / 8) / 14);
        tc_palma(D12_LUA ? 146 : 196, 114, 42, -10 + tc_sn(t / 8 + 30) / 16);
        break;
    case 7:                                                                     /* fogueira e bandeirinhas */
        tc_gotas(34, 2, 8, 2, 0, 124, t);
        for (i = 0; i < 11; i++) {
            x = i * 24 + 2;
            y = 36 + tc_sn(x / 2) / 12;
            a = tc_sn(t / 8 + i * 30) / 40;
            tl_linha(x - 12, 36 + tc_sn(x / 2 - 6) / 12, x + 12, 36 + tc_sn(x / 2 + 6) / 12, 1, T_B);
            for (j = 0; j < 18; j++) {
                int32_t m = x + a * j / 18, v = j < 12 ? 0 : j - 11;
                tl_hd(m - 7, m - v + 1, y + j, i % 5 == 2 ? T_A : T_B, 16);
                tl_hd(m + v, m + 8, y + j, i % 5 == 2 ? T_A : T_B, 16);
            }
        }
        for (i = -22; i <= 22; i++) {
            a = (24 - tl_abs(i)) * (46 + tc_sn(t / 4 + i * 22) / 6 + tc_sn(t / 2 - i * 13) / 8) / 24;
            for (j = 0; j < a; j++)
                tl_hd(120 + i, 121 + i, 117 - j, T_B, 16 - j * 14 / (a + 1));
        }
        tl_linha(94, 118, 146, 124, 3, T_B);
        tl_linha(94, 124, 146, 118, 3, T_B);
        break;
    case 8:                                                                     /* paredão: 4 graves no bumbo; em cima, caixa nas pontas e chimbal no meio */
        tc_gotas(50, 4, 11, 0, 0, 200, t);
        for (i = 0; i < 8; i++) {
            a = b[i > 3 ? 0 : i % 3 ? 2 : 1];
            j = (a + 40) / 110 * ((ce.t >> 5 ^ (uint32_t)i) & 1u ? 1 : -1);             /* o tremor: até 2 pontos, some com a pancada */
            x = 45 + (i & 3) * 50;
            y = i > 3 ? 103 : 56;
            tl_disco(x, y, 22, T_P);
            tl_aro2(x + j, y, 21 + a / 125, 21 + a / 125, 1 + a / 90, T_B, 16);
            tl_aro2(x - j, y, 20 - a / 24, 20 - a / 24, 2, T_B, a / 20);        /* a onda que sai do cone até o aro */
            tl_disco(x, y, 9 + a / 40, i > 3 ? T_A : T_B);
            tl_disco(x, y, 3 + a / 80, T_P);
        }
        i = b[0] / 100 * (ce.t >> 5 & 1u ? 1 : -1);
        tl_moldura(18 + i, 34, 204, 93, T_B);
        break;
    case 9:                                                                     /* guarda-chuvas e confete */
        for (i = 0; i < 70; i++) {
            uint32_t s = tl_sorte((uint32_t)i + 80u);
            y = TC_Y0 - 8 + (int32_t)((s & 127u) + (uint32_t)(110 * (1 + (int32_t)(s >> 18 & 1u)) * t / 4096)) % 110;
            x = (int32_t)(s >> 9 & 0x3FFFFu) % 240 + tc_sn(t / 8 + i * 20) / 16;
            tl_r(x, y, 2, i % 3 ? 2 : 6, i % 11 ? T_B : T_A);
        }
        for (i = 0; i < 3; i++) {
            a = tc_sn(t / 8 + i * 85);
            x = 48 + i * 72 + a / 9;
            y = 96 + tl_abs(a) / 12 - p / 32;
            for (j = 0; j < 28; j++) {
                int32_t m = tl_meia(32, 28, j);
                tl_hd(x - m, x + m + 1, y - j, i == 1 ? T_A : T_B, 16);
                tl_p(x, y - j, T_P);
                tl_p(x - m / 2, y - j, T_P);
                tl_p(x + m / 2, y - j, T_P);
            }
            for (j = -24; j < 32; j += 16)
                tl_disco(x + j, y + 3, 5, T_P);
            tl_r(x, y, 1, 24, T_B);
            tl_r(x - 5, y + 23, 6, 1, T_B);
        }
        break;
    case 10:                                                                    /* tempestade: o raio cai no meio do compasso e clareia tudo */
        tc_gotas(120, 5, 18, 9, 0, 200, t);
        for (i = 0; i < 9; i++)
            tl_elipse(8 + i * 28 + tc_sn(t / 16 + i * 40) / 30, 34 + (i * 13 & 7), 24, 15, T_B, 7);
        if ((g & 6) == 4) {
            x = g > 8 ? 168 : 76;
            for (i = 0; i < 6; i++) {
                a = x + (int32_t)(tl_sorte((uint32_t)(g >> 3) * 8u + (uint32_t)i) >> 9 & 31u) - 16;
                tl_linha(x, 44 + i * 14, a, 58 + i * 14, 3, T_B);
                tl_linha(x + 3, 44 + i * 14, a + 3, 58 + i * 14, 1, T_A);
                x = a;
            }
            if (g % 8 == 4 && (t & 255) < 110)
                for (i = TC_Y0 * 240; i < TC_Y1 * 240; i++)
                    tl_c(tl + i, tl_v(tl + i) == T_A ? T_A : !tl_v(tl + i));
        }
        break;
    }
}

/* ---- as faixas */
TC void tc_fino(const char *s, int32_t x, int32_t y, uint32_t c)             /* a mesma letra, com o traço fino: 12 letras em 72 pontos */
{
    while (*s) {
        uint32_t g, a, i;
        s = tl_letra(s, &g, &a);
        for (i = 0; g < 65u && i < 35u; i++)
            if (TL_FONTE[g][i / 7u] >> i % 7u & 1u)
                tl_p(x + (int32_t)(i / 7u), y + (int32_t)(i % 7u), c);
        x += 6;
    }
}
TC int tc_dela(uint32_t t, uint32_t i, uint32_t nota)                           /* esta nota do passo i está aí porque a pessoa tocou? */
{
#if CRI_SEGUE
    uint32_t c = i / cri_casa() & 7u, j;
    if (cri_estado.trava >> t & 1u)
        return 0;
    for (j = 0; j < cri.nusr[c]; j++)
        if (CP(nota) == CP(cri_perto(cri.casas[c].masc, cri.usr[c][j])))
            return 1;
    return 0;
#else
    uint32_t j;
    for (j = 0; j < cri_mn; j++)
        if (cri_m[j].lugar == (i | t << 6) && cri_m[j].nota + (t < NPART ? 12 * cri_estado.oit[t] : 0) == (int32_t)nota)
            return 1;
    return 0;
#endif
}
/* some: 0 as faixas de sempre, 4096 elas ocupam o lugar da legenda; a que ganhou nota cresce */
TC void tc_faixas(int32_t base)
{
    uint32_t t, i, k, lig = cri_estado.ligado, volta = lig ? cri_estado.n : trk_len(&trk[0]) % 14u ? 64u : 56u,
             pos = song.playing ? lig ? cri_estado.passo : trk[0].seq_idx % volta : 0u, pisca = ce.t >> 7 & 3u;
#define TC_X(i) (84 + (int32_t)((i) * 156u / volta))
#define TC_Y(z) (y + h - 3 - (hi > lo ? (clamp(z, lo, hi) - lo) * (h - 4 - gordo) / (hi - lo) : (h - 4) / 2))
    int32_t y = TC_YF, h, gr = (tc.some * tc.cresce >> 12) * 13 / 4096, g = (base - TC_YF) / 4, gordo = (base - TC_YF - 44) / 34, v = 0;       /* gordo: a nota engrossa até 2 pontos */
    tl_r(0, TC_Y1, 240, base - TC_Y1 + 1, T_P);
    for (i = 1; i < 4u; i++)
        tl_r(TC_X(i * volta / 4u) - 1, TC_YF, 1, base - TC_YF - 1, T_F1);                     /* os quatro compassos */
    for (t = 0; t < NTRK; t++, y += h) {
        const track_t *f = &trk[t];
        int32_t lo = 127, hi = 0, z, n;
        char b[14];
        h = t == song.sel ? g + gr : (3 * g - gr + v++) / 3;                    /* (o que ela cresce sai das outras três) */
        n = y + (h - 11) / 2;                                                   /* o nome, no meio da altura */
        if (t == song.sel)
            tl_r(0, n, 76, 10, T_A);
        som_nome(t, b);
        tc_fino(b, 3, n + 2, T_B);
        if (lig && cri_estado.trava >> t & 1u) {                                /* o cadeado */
            tl_r(76, n, 9, 10, T_P);
            tl_moldura(78, n + 1, 5, 5, T_B);
            tl_r(77, n + 4, 7, 5, T_B);
        }
        for (i = 0; t < TRK_DRUM && i < NSTEP; i++)                             /* a altura: da mais grave à mais aguda da faixa */
            for (k = 0; f->step[i].time == ST_NOTE && k < f->step[i].n && k < 4u; k++) {
                z = f->step[i].note[k];
                lo = z < lo ? z : lo;
                hi = z > hi ? z : hi;
            }
        for (i = 0; i < volta && i < trk_len(f); i++) {
            int32_t x = TC_X(i);
            uint32_t w = 1, toca;
            if (t == TRK_DRUM) {
                for (k = 0; k < DRUM_LANES; k++)
                    if (dstep_mask(&f->dstep[i]) >> k & 1u)
                        tl_r(x, y + 1 + (int32_t)(k * 5u & 7u) * (h - 4) / 7, 2, 2 + gordo / 2, lig && tc_dela(t, i, k) ? T_A : T_B);
                continue;
            }
            if (f->step[i].time != ST_NOTE)
                continue;
            while (i + w < volta && f->step[i + w].time == ST_TIE)
                w++;
            toca = song.playing && pos >= i && pos < i + w;                     /* a que soa engorda */
            for (k = 0; k < f->step[i].n && k < 4u; k++) {
                uint32_t dela = lig && tc_dela(t, i, f->step[i].note[k]);
                z = TC_X(i + w) - x - 1;
                tl_r(x, TC_Y(f->step[i].note[k]) - (int32_t)(toca || dela) - gordo, z < 2 ? 2 : z, 2 + gordo + (int32_t)(toca | dela), dela ? T_A : T_B);
            }
        }
#if CRI_SEGUE
        for (i = 0; lig && t == song.sel && t < TRK_DRUM && !(cri_estado.trava >> t & 1u) && i < cri.nfila; i++) {
            const cri_ficha_nota_t *q = &cri.fila[i];                           /* a faixa tocada cala, ou faz outra nota, ali? A própria nota, no começo do acorde */
            uint32_t casa = cri_casa(), ini = q->casa * casa, prox = q->volta > cri.escrita, j, tem = 0;
            if (q->entrou && (i + 1u < cri.nfila || fm1_ms - tc.nota_t >= TC_VE))
                continue;
            for (j = 0; prox && j < cri_estado.nespera; j++)
                tem |= cri_estado.espera[j].faixa == t && cri_estado.espera[j].volta && cri_estado.espera[j].passo / casa == q->casa;
            for (j = ini; !prox && j < ini + casa; j++)
                for (k = 0; f->step[j].time == ST_NOTE && k < f->step[j].n; k++)
                    tem |= (uint32_t)tc_dela(t, j, f->step[j].note[k]);
            if (!tem && (pisca || !prox))
                tl_r(TC_X(ini), TC_Y(q->nota) - 1, 6, 3, T_A);
        }
        for (k = 0; k < cri_estado.nespera && pisca; k++) {
            const cri_espera_t *e = &cri_estado.espera[k];
            if (e->faixa == t && e->volta) {
                z = TC_X(e->passo + e->dura) - TC_X(e->passo) - 1;
                tl_r(TC_X(e->passo), TC_Y(e->nota) - 1, z < 3 ? 3 : z, 3, T_A);
            }
        }
#endif
        if (tc.tem && tc.vivo && tc.faixa == t && fm1_ms - tc.nota_t < TC_VE)         /* soou na hora: onde a música estava */
            tl_r(TC_X(tc.passo) - 2, t == TRK_DRUM ? y + (int32_t)(tc.nota * 5u & 7u) * (h - 4) / 7 : TC_Y(tc.nota) - 1, 6, 4, T_A);
    }
    if (song.playing)
        tl_r(TC_X(pos) - 1, TC_YF - 1, 1, base - TC_YF + 1, T_CZ);
}
#if CRI_SEGUE
TC void tc_tira(void)                                                           /* a última tecla: que nota é e quando entra */
{
    const cri_ficha_nota_t *q = &cri.fila[cri.nfila ? cri.nfila - 1u : 0u];
    uint32_t nova = fm1_ms - tc.nota_t < TC_VE, espera = cri_estado.ligado && cri.nfila && !q->entrou && !tc.vivo;
    char b[40];
    if (!tc.tem || !(nova || espera) || tc.vivo)                               /* (0.4: tocando ao vivo, a nota azul basta) */
        return;
    str_cpy(b, N_NOTE[tc.nota % 12u], sizeof b);
    str_cpy(b + str_len(b), " ENTRA NO COMPASSO ", 24);                     /* (o número diz também quando é só na próxima repetição) */
    fmt_int(b + str_len(b), (int32_t)(q->casa * cri_casa() / CB + 1u));
    tl_r(0, 109, 240, 18, T_A);
    tl_alto(b, 121, 111, T_B, 1);
}
#endif
TC const char *tc_cat(uint32_t e)                                                /* a vizinhança do estilo */
{
    const char *s = CRI_CAT;
    while ((uint8_t)*s <= e)
        s += str_len(s) + 1u;
    return s + 1;
}
TC uint16_t tc_suave(int32_t v, int32_t alvo, int32_t dt) { return (uint16_t)(v + (alvo - v) * dt / (dt + 75)); }       /* depressa no começo, macio no fim */
TC void tc_draw(void)
{
    uint32_t toca = song.playing != 0, beat, pos;
    int32_t t, base, dt = (int32_t)(ce.t - tc.ult);
    char b[12];
    const char *s = tc_cat(tc.estilo);
    tc.ult = ce.t;
    dt = dt > 60 ? 60 : dt;
    if (toca) {
        fm1_irq_off();
        beat = clk_beat;
        pos = clk_pos;
        fm1_irq_on();
        beat = beat * 1024u + pos / (BEAT_U / 1024u);
        if ((int32_t)(beat + tc.soma - tc.r) < 0) {                             /* PLAY: a música volta ao começo, e a cena segue de onde está. Corre até o próximo compasso */
            tc.soma = (tc.r - beat + 4095u) & ~4095u;
            tc.falta = (uint16_t)(beat + tc.soma - tc.r);
        }
        tc.falta = (uint16_t)(tc.falta * 375u / (375u + (uint32_t)dt));         /* depressa no começo, macio no fim, e nunca volta para trás */
        tc.r = beat + tc.soma - tc.falta;
    } else {                                                                    /* parada, a cena anda sozinha, no andamento */
        tc.resto += (uint32_t)(dt * song.g[G_BPM]) * 64u;
        tc.r += tc.resto / 3750u;
        tc.resto %= 3750u;
    }
    t = (int32_t)(tc.r & 4095u);
    if (tc.pos != song.sel + 1u || !toca)
        tc.pos = 0;
    tc.some = tc_suave(tc.some, toca && cri_estado.ligado && ce.mexe < 0 ? 4096 : 0, dt);      /* a legenda: volta enquanto um knob gira */
    tc.cresce = tc_suave(tc.cresce, tc.pos ? 4096 : 0, dt);
    tc_chuva(CRI_CHUVA[tc.estilo], t, (255 - (t & 1023) / 4) >> !toca);
    tl_r(0, 0, 240, TC_Y0 + 3, T_P);
    tl_r(5, 0, tl_larg(s, 1) + 6, 11, T_A);
    tl_g(s, 8, 2 + (*s == 'E'), T_B, 1, 0);                                     /* (ELETRÔNICOS: um ponto abaixo, por causa do acento) */
    tl_g(cri_nome(tc.estilo), 5, 12, T_B, tl_larg(cri_nome(tc.estilo), 3) < 194 ? 3 : 2, 0);   /* (ao lado do número: nome comprido, letra menor) */
    fmt_int(b, tc.estilo + 1);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), CRI_N);
    tl_alto(b, 238, 15, T_CZ, 2);
    es_oitava(238, 36, tc_oit());
    if (tc.pede_t) {                                                            /* vai trocar a música da pessoa: pergunta */
        tl_r(0, 44, 240, 46, T_P);
        tl_moldura(0, 44, 240, 46, T_A);
        tl_alto("APERTE PLAY DE NOVO", 121, 52, T_B, 1);
        if (cri_estado.havia)
            tl_alto("ISSO LIMPARÁ SUAS FAIXAS", 121, 69, T_B, 1);
    }
#if CRI_SEGUE
    else
        tc_tira();
#endif
    rod_zera();
    rod_num(0, "SORTEIO", tc.num, 1, 999);
    if (cri_estado.ligado) {
        str_cpy(b, N_NOTE[cri_estado.tom % 12u], sizeof b);
        str_cpy(b + str_len(b), cri_menor(cri_estado.escala) ? " MEN" : " MAI", 5);
        rod_texto(1, "TOM", b);
        rod[1].n = 12;
        rod[1].k = cri_estado.tom;
        rod_num(3, "VELOC", song.g[G_BPM], GP[G_BPM].min, GP[G_BPM].max);
    } else {
        rod_texto(1, "TOM", "--");
        rod_texto(3, "VELOC", "--");
    }
    rod_num(2, "VARIA", cri_varia * 10, 0, 100);
    rodape(NPAGES + 20u);
    base = TC_YF + 46 + (tc.some * 66 + 2048) / 4096;                           /* a legenda desce, e as faixas ocupam o lugar */
    if (base > 174)
        tl_copia(239, (uint32_t)base - 174u, 240u - (uint32_t)base);
    tc_faixas(base);
}

/* ---- as mãos */
TC void tc_troca(void)                                                          /* outro estilo ou número: tocando, entra quando a mão para */
{
    tc.pend = 1;
    tc.pede_t = 0;
    tc.gira_t = fm1_ms;
}
/* um toque num botão de camada (ui_input.c layer_tap): SEL trava a faixa; os outros abrem as suas páginas, e o criador segue tocando */
TC int tc_toque(uint32_t camada)
{
    if (!tc_shown() || camada != LY_SCALE)
        return 0;
    if (!cri_estado.ligado)
        ui_message("PLAY PRIMEIRO");
    else {
        cri_trava(song.sel);
        ui_message(cri_estado.trava >> song.sel & 1u ? "FAIXA TRAVADA" : "FAIXA SOLTA");
    }
    return 1;
}
TC int tc_desfaz(void)                                                          /* EDIT + OCT- */
{
    if (!tc_shown())
        return 0;
#if !CRI_SEGUE
    if (cri_tira(song.sel)) {                                                   /* primeiro, as notas dela na faixa escolhida; de novo, a música de antes */
        return 2;
    }
#endif
    if (!cri_desfaz())
        return 0;
    cri_estado.havia = 1;
    tc.pend = 0;
    return 1;
}
TC void tc_input(uint32_t pressed, uint32_t home, uint32_t notas)
{
    uint32_t k;
    int32_t s;
    for (k = 0; k < 27u; k++)                                                   /* (quem as leva para a música é seq.c: cri_tecla; aqui, só a tela) */
        if (notas >> k & 1u && kb_n[k] && (kb_kind[k] == KS_NOTE || kb_kind[k] == KS_DRUM)) {
            tc.nota = kb_nt[k][0];
            tc.faixa = song.sel;
            tc.passo = song.playing && cri_estado.ligado ? cri_estado.passo : 0u;
#if CRI_SEGUE
            tc.vivo = song.sel >= NPART || !cri_estado.ligado || !song.playing || (cri_estado.trava | song.rec) >> song.sel & 1u;
#else
            tc.vivo = 1;
#endif
            tc.nota_t = fm1_ms;
            tc.tem = 1;
            if (!tc.vivo || cri_quer(TSEL))                                                       /* entra na música: a faixa cresce um pouco */
                tc.pos = (uint8_t)(song.sel + 1u);
        }
    if (home == 1u) {                                                           /* BT_TAP (ui_input.c) */
        tc_fecha();
        return;
    }
    if (tc.pede_t && (int32_t)(fm1_ms - tc.pede_t) > 5000)           /* (com sinal: pede_t pode estar 1 ms à frente) */
        tc.pede_t = 0;
    for (k = 0; k < NB; k++) {
        if (!(pressed >> panel.btn[k] & 1u))
            continue;
        if (k == B_REC) {                                                       /* outra música do mesmo estilo */
            tc.num = (uint16_t)tc_sorteia();
            tc.pend = 1;
        }
        if (k == B_PLAY || (k == B_REC && cri_estado.ligado && song.playing)) {
            if (cri_estado.ligado && !tc.pend && !(tc.so_pronta && !tc.pede_t && !song.playing)) {
                transport_req = song.playing ? 2 : 1;
                tc.so_pronta = 0, tc.pede_t = 0;
            } else if (k == B_PLAY && cri_estado.ligado && song.playing) {
                transport_req = 2;                                              /* (girou e já apertou PLAY: para) */
            } else if (!tc.pede_t && (!cri_estado.ligado || tc.so_pronta)) {   /* 0.4: o primeiro PLAY sempre pergunta; com música */
                if (!cri_estado.ligado)                                         /* da pessoa, avisa que limpa as faixas */
                    cri_abre();
                tc.pede_t = fm1_ms | 1u;
            } else {
                tc_comeca(0);
            }
        } else if (k == B_OCTDN || k == B_OCTUP) {
            if (tc_muda())
                cri_oitava_da(song.sel, k == B_OCTUP ? 1 : -1);
            else
                song.octave = (int8_t)clamp(song.octave + (k == B_OCTUP ? 1 : -1), -3, 3);
        } else if (k == B_ENV || k == B_LFO) {
            open_family(k == B_ENV ? FAM_ENV : FAM_LFO);
        }
    }
    if ((s = panel_enc(EN_SELECT)) != 0) {
        k = (uint32_t)clamp(tc.estilo + (s > 0 ? 1 : -1), 0, (int32_t)CRI_N - 1);
        if (k != tc.estilo) {
            tc.estilo = (uint8_t)k;
            tc_troca();
        }
    }
    if ((s = panel_enc(EN_ALGO)) != 0)
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    if ((s = panel_enc(EN_PRESET)) != 0)
        presets_gira(s);                                                        /* (0.4: a lista de sempre, com os favoritos no começo) */
    for (k = 0; k < 4u; k++) {
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        if (!k) {
            tc.num = (uint16_t)clamp(tc.num + accel(EN_K1, s, 998), 1, 999);
            tc_troca();
        } else if (k == 2u) {
            cri_varia = (uint8_t)clamp(cri_varia + s, 0, 10);
        } else if (!cri_estado.ligado) {
            ui_message("PLAY PRIMEIRO");
        } else if (k == 1u) {
            cri_tom((uint32_t)clamp(cri_estado.tom + s, 0, 11));
        } else {
            s = accel(EN_K4, s, 200);
            if (s > 1 || s < -1)                                                /* 40 a 240: no giro normal anda de 4 em 4, no rápido de 6 em 6 */
                s *= 2;
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + s, GP[G_BPM].min, GP[G_BPM].max);
        }
    }
    if (tc.pend && cri_estado.ligado && !transport_req && fm1_ms - tc.gira_t >= TC_ESPERA)
        tc_comeca(!song.playing);
}
#endif /* FELUCCA_CRIADOR */
