/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM 0.5, etapas 6 e 7: o som ao ligar (firmware/src/som_ligar.c) é só chuva: vem de longe (baixa, abafada, no meio), cresce e abre em
 * 3,7 s, fica perto 0,6 s e some em 0,7 s, sem nota e sem estalo, na mesma curva do desenho (chuva_perto). Com -DSL_QUAL=2..5, cada uma das quatro chuvas novas. Aqui corre o código de verdade: mix_block e master_le de main.c (run_tests.sh
 * a recorta para build/gen/master_le.h), na ordem de main.c: 30 ms de saída muda, a chuva, a abertura (AB_FIM ms) lendo o MASTER a cada quadro,
 * depois o laço principal a cada 15 ms. Medido na saída (16 bits), dos dois lados. Sai com o número de falhas.
 *   som_ligar_teste [saida.s16]   guarda também o som inteiro (estéreo, 44100, 16 bits) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifndef UI_SMALL
#define UI_SMALL
#endif
static int32_t knob_real = 820;                     /* a leitura do botão MASTER */
#define FM1_ADC_MASTER 4
static int32_t fm1_adc_read(uint32_t c) { (void)c; return knob_real; }
#include "master_le.h"

#define NMAX (FS * 8u)
static int32_t cap[2][NMAX];
static uint32_t ncap, voz;
static int fails;
static void check(int ok, const char *what) { printf("som ao ligar: %-126s %s\n", what, ok ? "ok" : "FALHA"); fails += !ok; }
static void toca(uint32_t ms)
{
    static int32_t o[2 * CTL];
    static uint32_t resto;
    uint32_t i, k;
    for (resto += ms * FS / 1000u; resto >= CTL && ncap + CTL <= NMAX; resto -= CTL) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            cap[0][ncap] = o[2 * i], cap[1][ncap++] = o[2 * i + 1];
        for (k = 0; k <= NPART; k++)
            for (i = 0; i < NVOICE; i++)
                voz += trk[k].v[i].active != 0;
    }
}
#define MS(x) ((uint32_t)(x) * (FS / 100u) / 10u)
static int32_t pico(uint32_t a, uint32_t b) { int32_t p = 0; for (; a < b; a++) for (int c = 0; c < 2; c++) p = abs(cap[c][a]) > p ? abs(cap[c][a]) : p; return p; }
static int32_t salto(uint32_t a, uint32_t b) { int32_t p = 0; for (a = a ? a : 1u; a < b; a++) for (int c = 0; c < 2; c++) p = abs(cap[c][a] - cap[c][a - 1]) > p ? abs(cap[c][a] - cap[c][a - 1]) : p; return p; }
static double rms(uint32_t a, uint32_t b) { double s = 0; uint32_t n = 2 * (b - a); for (; a < b; a++) s += (double)cap[0][a] * cap[0][a] + (double)cap[1][a] * cap[1][a]; return sqrt(s / (n ? n : 1u)); }
static double brilho(uint32_t a, uint32_t b)         /* o centro do espectro, em Hz: rms da diferença sobre rms do som */
{
    double d = 0, s = 0;
    for (a = a ? a : 1u; a < b; a++) for (int c = 0; c < 2; c++) { double x = cap[c][a] - cap[c][a - 1]; d += x * x, s += (double)cap[c][a] * cap[c][a]; }
    return s ? sqrt(d / s) * FS / 6.28318530718 : 0;
}
static double largura(uint32_t a, uint32_t b)        /* lados sobre meio */
{
    double l = 0, m = 0;
    for (; a < b; a++) { double x = cap[0][a] - cap[1][a], y = cap[0][a] + cap[1][a]; l += x * x, m += y * y; }
    return m ? sqrt(l / m) : 0;
}
#define AB_FIM (uint32_t)SL_FIM
static int32_t fora_da_curva;                       /* o maior desvio entre a distancia que o som usa e a que o desenho usa no mesmo instante */
static int com_tecla;
static uint32_t liga(int32_t pula, int32_t knob, int textura, int play)     /* devolve quando a chuva acabou, ms */
{
    static int16_t p0[NTRK + 1][P_COUNT], g0[G_COUNT];
    uint32_t t, k, fim = 0, home = 0, igual = 1;
    host_tracks_init();
    host_preset(&trk[0], 0, 0);
    for (k = 0; k <= NTRK; k++) {
        memset(trk[k].v, 0, sizeof trk[k].v);
        if (com_tecla)
            trk[k].p[P_LEVEL] = 0, trk[k].p[P_REV] = trk[k].p[P_DLY] = trk[k].p[P_CHOR] = 0;   /* (a nota soa por cima: aqui se mede só a chuva) */
    }
    song.playing = 0, song.master_q12 = 0, master_cur = -1, knob_real = knob, fm1_in.buttons = fm1_in.notes = 0;
    memset(&ligar, 0, sizeof ligar), memset(&tx, 0, sizeof tx), tx_rnd = 0x2545F491;
    memset(&lim_dac, 0, sizeof lim_dac), lim_dac.env = LIM_T, lim_dac.g = 32768;
    dc_l = dc_r = dce_l = dce_r = 0;
    song.g[G_TXSRC] = (int16_t)textura, song.g[G_TXLVL] = 100;
    for (k = 0; k <= NTRK; k++) memcpy(p0[k], trk[k].p, sizeof p0[k]);
    memcpy(g0, song.g, sizeof g0);
    for (k = 0, knob_real = 0; k < 200u; k++)
        master_le();                                /* (o filtro do botão parte do zero, como ao ligar) */
    memset(&ligar, 0, sizeof ligar), knob_real = knob, song.master_q12 = 0;
    ncap = voz = 0;
    toca(30);                                       /* (main.c espera 30 ms com o som já correndo) */
    som_liga_comeca();
    for (t = 0; t < 6600u;) {
        uint32_t passo = home ? 15u : 30u;
        if (pula >= 0 && t >= (uint32_t)pula)
            *(com_tecla ? &fm1_in.notes : &fm1_in.buttons) = 1;
        if (play && t >= 1000u)
            song.playing = 1;
        if (!home && (t >= AB_FIM || fm1_in.notes || fm1_in.buttons || song.playing))
            home = t + 1u;                          /* o laço principal: o aparelho está pronto */
        master_le();
        toca(passo), t += passo;
        if (ligar.on == 1u && abs(ligar.e - chuva_perto((int32_t)t)) > fora_da_curva)
            fora_da_curva = abs(ligar.e - chuva_perto((int32_t)t));
        if (!ligar.on && !fim)
            fim = t;
    }
    song.playing = 0;
    for (k = 0; k <= NTRK; k++) igual &= !memcmp(p0[k], trk[k].p, sizeof p0[k]);
    igual &= !memcmp(g0, song.g, sizeof g0);
    if (!igual || (voz && !com_tecla)) check(0, "faixas e ajustes como estavam, nenhuma voz soando");
    if (home > (pula >= 0 ? (uint32_t)pula + 32u : AB_FIM + 31u)) check(0, "a tela principal vem no fim da chuva, ou logo que se toca");
    return fim;
}
int main(int argc, char **argv)
{
    char b[260];
    uint32_t fim = liga(-1, 820, 0, 0), i, sobe = 1, maior = 0, z = MS(30);
    double v[52], h[52], w[52], top = 0;
    printf("   ms   volume dB   brilho Hz   largura   maior salto\n");
    for (i = 0; i < 51u; i++) {
        uint32_t a = z + MS(i * 100u), e = a + MS(100);
        v[i] = 20 * log10(rms(a, e) / 32768 + 1e-9), h[i] = brilho(a, e), w[i] = largura(a, e);
        printf("%5u   %9.1f   %9.0f   %7.2f   %11d\n", i * 100u, v[i] < -120 ? -120 : v[i], v[i] < -100 ? 0 : h[i], w[i], salto(a, e));
        if (rms(a, e) > top) top = rms(a, e), maior = i;
    }
    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");
        for (i = 0; i < MS(5300); i++) { int16_t s[2] = {(int16_t)cap[0][i], (int16_t)cap[1][i]}; fwrite(s, 4, 1, f); }
        fclose(f);
    }
    { double ant = -200, r; uint32_t k; for (k = 0; k < 9u; k++, ant = r) r = 20 * log10(rms(z + MS(k * 400u), z + MS(k * 400u + 400u)) / 32768 + 1e-9), sobe &= r > ant + (k < 7u ? 1.0 : 0.0); }
    snprintf(b, sizeof b, "vem de longe: comeca %.0f dB abaixo do ponto mais alto (0,2 a 0,4 s), cresce em cada trecho de 0,4 s ate 3,6 s, auge em %.1f s", v[maior] - (v[2] + v[3]) / 2, maior / 10.0 + .1);
    check(v[maior] - (v[2] + v[3]) / 2 > 24 && sobe && maior >= (SL_CHUVA[SL_QUAL].seca ? 32 : 34) && maior <= 43, b);
    snprintf(b, sizeof b, "abre: o brilho vai de %.0f Hz (0,6 a 0,8 s) a %.0f Hz (perto) e a largura de %.2f a %.2f", (h[6] + h[7]) / 2, (h[38] + h[39] + h[40]) / 3, w[6], w[maior]);
    check((h[38] + h[39] + h[40]) / 3 > 1.4 * (h[6] + h[7]) / 2 && w[maior] > 3 * w[6], b);
    { int32_t t, a = 0, q = 0, m = 0, x; for (t = 0; t <= SL_FIM; t++, a = x) { x = chuva_perto(t); q = abs(x - a) > q ? abs(x - a) : q; m += t <= SL_SOBE ? x < a : t > SL_SOBE + SL_FICA ? x > a : x != 4096; }
      snprintf(b, sizeof b, "a curva: do zero ao zero, sem voltar atras e sem degrau (maior passo em 1 ms: %d de 4096); som e desenho nela, desvio maximo %d", q, fora_da_curva);
      check(!m && q <= 12 && !chuva_perto(0) && !chuva_perto(SL_FIM) && fora_da_curva <= 12, b); }
    { double pior = 0, r; uint32_t a, k; for (a = z + MS(1500); a < z + MS(4300); a += MS(2)) { double e = 0, d; for (k = 0; k < MS(2); k++) for (int c = 0; c < 2; c++) d = cap[c][a + k] - cap[c][a + k - 1], e += d * d;
          double g = 0; for (k = 0; k < MS(100); k++) for (int c = 0; c < 2; c++) d = cap[c][a - MS(49) + k] - cap[c][a - MS(49) + k - 1], g += d * d;
          r = 10 * log10(e / MS(2) / (g / MS(100)) + 1e-9), pior = r > pior ? r : pior; }
      snprintf(b, sizeof b, "nenhuma gota isolada que pareca estalo: os 2 ms mais fortes estao %.1f dB acima dos 100 ms em volta (ate 11)", pior);
      check(pior <= 11, b); }
    snprintf(b, sizeof b, "dura %u ms no total e some em %u ms", fim, fim - (uint32_t)(SL_SOBE + SL_FICA));
    check(fim >= AB_FIM - 60u && fim <= AB_FIM + 60u, b);
    snprintf(b, sizeof b, "mais baixa que a A instalada antes (-40,4 dB no ponto mais alto, na mesma medida): %.1f dB; o pico usa %d degraus da saida de 16 bits", v[maior], pico(z, z + MS(5000)));
    check(v[maior] < -42.4 && v[maior] > -47 && pico(z, z + MS(5000)) >= 700, b);
    snprintf(b, sizeof b, "nasce do zero: antes dela pico %d; primeiros 100 ms, maior salto %d, pico %d (de 32768)", pico(0, z), salto(0, z + MS(100)), pico(z, z + MS(100)));
    check(!pico(0, z) && salto(0, z + MS(100)) <= 8, b);
    snprintf(b, sizeof b, "termina no zero: ultimos 30 ms, maior salto %d; 1 s depois, pico %d", salto(z + MS(fim - 30u), z + MS(fim) + MS(5)), pico(z + MS(fim), z + MS(fim + 1000u)));
    check(salto(z + MS(fim - 30u), z + MS(fim) + MS(5)) <= 8 && !pico(z + MS(fim), z + MS(fim + 1000u)), b);
    for (i = 0; i < 16u; i++) {                      /* pulando com um botão, e com uma tecla */
        static const uint16_t P[16] = {0, 60, 300, 900, 1500, 2700, 3900, 4650, 0, 60, 300, 900, 1500, 2700, 3900, 4650};
        com_tecla = i > 7u;
        fim = liga(P[i], 820, 0, 0);
        snprintf(b, sizeof b, "pulando com %s aos %4u ms: some em %3u ms; ultimos 10 ms, maior salto %d (na descida %d, na chuva antes %d); depois, pico %d", i > 7u ? "uma tecla" : "um botao", P[i], fim - P[i],
                 salto(z + MS(fim - 10u), z + MS(fim) + MS(5)), salto(z + MS(P[i]), z + MS(fim)), salto(z, z + MS(P[i])), pico(z + MS(fim), z + MS(fim + 1000u)));
        check(fim - P[i] <= 120u && salto(z + MS(P[i]), z + MS(fim)) <= 1500 && salto(z + MS(fim - 10u), z + MS(fim) + MS(5)) <= 24 && !pico(z + MS(fim), z + MS(fim + 1000u)), b);
    }
    com_tecla = 0;
    fim = liga(-1, 820, 0, 1);
    snprintf(b, sizeof b, "a musica comeca (PLAY de fora) no meio da chuva, em 1000 ms: ela some em %u ms, sem tecla", fim - 1000u);
    check(fim - 1000u <= 120u, b);
    fim = liga(-1, 0, 0, 0);
    snprintf(b, sizeof b, "MASTER no zero: silencio (pico %d)", pico(0, ncap));
    check(!pico(0, ncap), b);
    { double r[3]; static const int16_t K[3] = {200, 400, 1023}; for (i = 0; i < 3u; i++) liga(-1, K[i], 0, 0), r[i] = rms(z + MS(3700), z + MS(4200));
      snprintf(b, sizeof b, "o MASTER manda para baixo e nunca alto: em 20%%, 40%% e 100%% o ponto mais alto tem %.0f, %.0f e %.0f", r[0], r[1], r[2]);
      check(r[0] < r[1] * .5 && fabs(r[2] - r[1]) < r[1] * .3, b); }
    fim = liga(-1, 820, TX_VINYL, 0);                /* projeto guardado com a TEXTURA ligada: saía antes da abertura */
    snprintf(b, sizeof b, "projeto com a TEXTURA VINIL: muda antes da chuva (pico %d) e so entra depois dela, do zero (5 ms depois, pico %d; 500 ms depois, %d)", pico(0, z), pico(z + MS(fim), z + MS(fim + 5u)), pico(z + MS(fim + 400u), z + MS(fim + 600u)));
    check(!pico(0, z) && pico(z + MS(fim), z + MS(fim + 5u)) <= 60 && pico(z + MS(fim + 400u), z + MS(fim + 600u)) > 100, b);
    liga(-1, 820, 0, 0);
    { uint32_t k; memset(&ligar, 0, sizeof ligar), memset(&lim_dac, 0, sizeof lim_dac), lim_dac.env = LIM_T, lim_dac.g = 32768, song.g[G_TXSRC] = 0, ncap = 0;
      for (k = 0; k < 400u; k++) master_le(), toca(10);
      check(!pico(0, ncap), "SOM AO LIGAR em NAO (main.c nao chama som_liga_comeca): 4 s de silencio total"); }
    printf("som ao ligar: %d falhas\n", fails);
    return fails;
}
