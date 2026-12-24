/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: o som ao ligar (0.5; refeito nas etapas 6 e 7): só chuva, que vem de longe. Uma medida só, a distância (chuva_perto: 0 longe ..
 * 4096 perto), manda no volume (quase o quadrado dela), no brilho (o passa-baixas do fim, que abre), na largura (de um ponto no meio até os
 * dois lados), nas gotas que já se ouvem e no desenho da abertura (splash.c: a mesma função). Ela sobe em SL_SOBE ms, fica perto SL_FICA ms e
 * some em SL_SOME ms, no zero exato. Um botão, uma tecla ou a música tocando: some em 0,07 s.
 * A chuva é feita de três camadas: o CORPO (ruído com dois passa-baixas, sem grave nem agudo: a massa de água), os PINGOS miúdos (centenas
 * por segundo, um sopro macio cada) e as GOTAS (até 8 soando, cada uma num tom e num lado sorteados). Nas chuvas novas (voltas > 0) o tamanho
 * da gota manda em tudo: a grande é grave, dura mais e começa mais macia; a miúda é aguda e curta. Todas somem em poucas voltas da onda, então
 * nenhuma vira nota. De longe só chegam as miúdas; as grandes, só de perto. SL_QUAL diz qual chuva toca: trocar é mudar esse número.
 * Corre dentro do som, por fora da mesa: soma-se à saída com volume próprio (nunca alto; com o MASTER baixo, mais baixo ainda) e não
 * mexe em faixa, ajuste nem projeto. Enquanto ela soa, a TEXTURA do projeto espera (fx.c texture_mix). MENU > TELA > SOM AO LIGAR desliga.
 * Medido em tests/som_ligar_teste.c. Incluído por fx.c; quem liga é main.c. */
#define SL_SOBE 3700                                    /* ms */
#define SL_FICA 600
#define SL_SOME 700
#define SL_FIM (SL_SOBE + SL_FICA + SL_SOME)
#if defined CHUVA_EMU && !defined SL_QUAL               /* (o emulador escolhe, para o vídeo de todas) */
static uint32_t sl_qual = 2;
#define SL_QUAL sl_qual
#elif !defined SL_QUAL
#define SL_QUAL 2                                       /* 0 A longe, fina · 1 D folhas · 2 E folhas finas · 3 F folhas largas · 4 G folhas e telhado · 5 H folhas pingando */
#endif
#ifndef UI_SMALL
#define UI_SMALL
#endif
static const struct {
    uint8_t corte, corpo;                               /* CORPO: o brilho (0..255: até ~7 kHz) e o volume */
    uint8_t quantos, sopro, pingo;                      /* PINGOS: quantos (x 4 por segundo, por lado), o brilho e o volume */
    uint8_t gotas, tom, varia, dura, gota;              /* GOTAS: por segundo (x 5), o tom mais grave (x 20 Hz), quanto ele varia (x 20 Hz), quão curta (1500 / isso = ms), o volume */
    uint8_t brilho;                                     /* o passa-baixas do fim, de perto (x 128, Q15) */
    uint16_t nivel;                                     /* o volume de perto */
    uint8_t longe;                                      /* quanto já se ouve de longe: volume e brilho do começo */
    uint8_t voltas;                                     /* 0: as gotas da etapa 6; senão, em quantas voltas da onda a gota some (x 1/8) */
    uint8_t seca;                                       /* depois do auge, quanto o corpo e os pingos saem antes das gotas (0..255) */
} SL_CHUVA[6] = {
    {34, 60, 110, 90, 80, 60, 50, 70, 170, 34, 90, 118, 44, 0, 0},
    {70, 26, 255, 100, 210, 44, 80, 90, 250, 60, 90, 140, 44, 0, 0},
    {66, 26, 230, 100, 150, 44, 16, 170, 0, 240, 94, 44, 128, 10, 0},
    {40, 28, 70, 70, 170, 50, 11, 80, 0, 210, 66, 58, 128, 8, 0},
    {14, 100, 160, 90, 130, 110, 9, 30, 0, 110, 54, 31, 128, 9, 0},
    {64, 16, 90, 130, 210, 32, 16, 160, 0, 220, 104, 29, 128, 10, 180},
};
#define SL_GOTAS 8u
static struct {
    volatile uint8_t on, pula;                          /* on: 1 no tempo dela, 3 indo embora depressa */
    uint8_t vez;
    int32_t t, e, g, a[2], b[2], h[2], p[2], q[2], s[2], z[2], u[2];
    struct { uint32_t fase, passo; int32_t v, m, lado, cai, sobe; } gota[SL_GOTAS];
} ligar;
UI_SMALL static void som_liga_comeca(void) { ligar.on = 1; }
/* A CURVA, do som e do desenho: quão perto a chuva está no instante t (ms). Sobe sem degrau, assenta no auge e some macia */
static __attribute__((noinline)) int32_t chuva_perto(int32_t t)
{
    int32_t s = t * 4096 / SL_SOBE;
    if (t < SL_SOBE)
        return t < 0 ? 0 : s + ((s * s >> 5) * (4096 - s) >> 19);         /* (s + s² - s³) */
    s = (SL_FIM - t) * 4096 / SL_SOME;
    return s > 4095 ? 4096 : s < 0 ? 0 : (s * s >> 5) * (6144 - s) >> 18;           /* (3s² - 2s³) */
}
/* n amostras somadas a l, r, já depois do MASTER (m: o dele, Q12) */
static __attribute__((noinline)) void som_liga_bloco(int32_t *l, int32_t *r, uint32_t n, int32_t m)
{
    int32_t e, g0 = ligar.g, k, x[2], y, seco = 256;
    uint32_t i, j, z;
    if ((ligar.pula || song.playing) && ligar.on < 3u)
        ligar.on = 3;
    if (ligar.on == 3u)
        ligar.e = ligar.e > 42 ? ligar.e - 42 : 0;      /* (4096 em 70 ms) */
    else
        ligar.e = chuva_perto(++ligar.t * 320 / 441);   /* (um bloco: 32 amostras) */
    e = ligar.e;
    if (SL_CHUVA[SL_QUAL].seca && (y = ligar.t * 320 / 441 - SL_SOBE) > 0)
        seco = 256 - (y < SL_FICA ? y * SL_CHUVA[SL_QUAL].seca / SL_FICA : SL_CHUVA[SL_QUAL].seca);
    m = m > 620 ? 620 : m;
    ligar.g = ((e * (e + SL_CHUVA[SL_QUAL].longe * 32) >> 6) * m >> 8) * SL_CHUVA[SL_QUAL].nivel >> 14;   /* (Q16) */
    k = SL_CHUVA[SL_QUAL].longe * 16 + 2300 + (e * e >> 14) * SL_CHUVA[SL_QUAL].brilho / 8;
    z = noise32(&tx_rnd);
    if ((z & 0x3FFFu) < SL_CHUVA[SL_QUAL].gotas * 60u && (!SL_CHUVA[SL_QUAL].voltas || (int32_t)(z >> 14 & 255u) + (e >> 4) >= 256)) {
        y = (int32_t)(z >> 24);                         /* uma gota nova: quase todas fracas, poucas fortes; de longe, só as miúdas */
        i = ligar.vez++ % SL_GOTAS;
        ligar.gota[i].passo = (SL_CHUVA[SL_QUAL].tom * 256u + SL_CHUVA[SL_QUAL].varia * (z >> 14 & 255u)) * 7609u;
        ligar.gota[i].v = (y * y * y >> 16) * SL_CHUVA[SL_QUAL].gota + 500;
        ligar.gota[i].lado = (int32_t)(noise32(&tx_rnd) >> 24);
        ligar.gota[i].cai = SL_CHUVA[SL_QUAL].voltas ? (int32_t)(ligar.gota[i].passo >> 13) / SL_CHUVA[SL_QUAL].voltas : SL_CHUVA[SL_QUAL].dura;
        ligar.gota[i].sobe = SL_CHUVA[SL_QUAL].voltas && ligar.gota[i].cai < 1024 ? ligar.gota[i].cai * 2 : 2048;
    }
    for (i = 0; i < n; i++) {
        int32_t g = g0 + ((ligar.g - g0) * (int32_t)i >> CTL_LOG2);
        x[0] = x[1] = 0;
        for (j = 0; j < SL_GOTAS; j++) {
            ligar.gota[j].m += (ligar.gota[j].v - ligar.gota[j].m) * ligar.gota[j].sobe >> 16;   /* (o começo macio: 1 ms, mais nas graves) */
            ligar.gota[j].v -= (ligar.gota[j].v * ligar.gota[j].cai + 65535) >> 16;
            ligar.gota[j].fase += ligar.gota[j].passo += ligar.gota[j].passo >> 15;
            y = (SINE[ligar.gota[j].fase >> 22] * (ligar.gota[j].m >> 1) >> 15) * e >> 12;
            x[0] += y * (256 - ligar.gota[j].lado) >> 8;
            x[1] += y * ligar.gota[j].lado >> 8;
        }
        for (j = 0; j < 2u; j++) {
            int32_t w;
            z = noise32(&tx_rnd);
            w = (int32_t)(z >> 16) - 32768;
            ligar.a[j] += (w - ligar.a[j]) * SL_CHUVA[SL_QUAL].corte >> 8;
            ligar.b[j] += (ligar.a[j] - ligar.b[j]) * SL_CHUVA[SL_QUAL].corte >> 8;
            ligar.h[j] += (ligar.b[j] - ligar.h[j]) >> 5;                        /* (o grave, que sai: ~220 Hz) */
            if ((z & 0xFFFFu) < SL_CHUVA[SL_QUAL].quantos * 6u)
                w = w >> 8, ligar.p[j] = w * w * 2;
            ligar.q[j] += (ligar.p[j] - ligar.q[j]) >> 4;
            ligar.p[j] -= ligar.p[j] >> 7;
            ligar.s[j] += (w - ligar.s[j]) * SL_CHUVA[SL_QUAL].sopro >> 8;
            x[j] += (((ligar.b[j] - ligar.h[j]) * SL_CHUVA[SL_QUAL].corpo >> 6) + (((ligar.s[j] - ligar.a[j]) * (ligar.q[j] >> 4) >> 10) * SL_CHUVA[SL_QUAL].pingo >> 6)) * seco >> 8;
        }
        y = (x[0] - x[1]) / 2 * (e >> 4) >> 8;
        k = k > 32767 ? 32767 : k;
        for (j = 0; j < 2u; j++) {
            ligar.z[j] += ((x[0] + x[1]) / 2 + (j ? -y : y) - ligar.z[j]) * (k >> 3) >> 12;
            ligar.u[j] += (ligar.z[j] - ligar.u[j]) * (k >> 3) >> 12;
            (j ? r : l)[i] += (ligar.u[j] * g + (int32_t)(noise32(&tx_rnd) >> 16)) >> 16;   /* (o arredondamento sorteado: baixinha, ela não vira degrau) */
        }
    }
    if (!ligar.e && !g0 && (ligar.on == 3u || ligar.t > 99)) {                    /* (no zero: acabou, e a TEXTURA do projeto parte do repouso) */
        ligar.on = 0;
        texture_reset(TX_OFF);
    }
}
