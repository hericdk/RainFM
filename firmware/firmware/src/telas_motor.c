/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: as telas dos motores e dos instrumentos (EDIT, páginas 1 e 2).
 * ce_motor() escolhe: se o som é de um instrumento (motor novo, ou um dos sons de fábrica de MT_SOM), a tela dele vence;
 * senão, a do motor. Todo desenho lê mt.e[] (os oito knobs, 0..256) e mt.n[] (as notas que soam agora na faixa). */
/* os oito knobs de cada motor em português (E0..E7), na ordem de ENGINES */
static const char *const MOTOR_PT[][8] = {
    {"FORMA", "DESAFINA", "MISTURA", "CHIADO", "BRILHO", "ASSOBIO", "SUJEIRA", "SEGUE"},
    {"LIGAÇÃO", "TIMBRE2", "TIMBRE3", "TIMBRE4", "BRILHO", "QUEDA", "RETORNO", 0},
    {"FORMA", "FORMA2", "TORCE", "NOTEMPO", "DESAFINA", "JUNTA", "GRAVE", 0},
    {"CHIP", "FORMA", "LARGURA", "AMASSA", "QUEDA", "VIBRATO", "ACORDE", "BRILHO"},
    {"SOM", "AFINA", "BITS", "REPETE", "BRILHO", 0, "SUJEIRA", 0},
    {"VOGAL", "VOGAL2", "TEMPO", "BOCA", "CORDA", "AR", "NITIDEZ", "SORTEIO"},
    {"FORMAS", "NOTA2", "NOTA3", "DESAFINA", "FILTRO", "BRILHO", "ASSOBIO", "LARGURA"},
    {"REGISTRO", "GRAVES", "CORPO", "AGUDOS", "BATIDA", "CLIQUE", "SUJEIRA", "CAIXA"},
    {"SOM", "ONDE", "TAMANHO", "QUANTOS", "ALTURA", "ESPALHA", "SORTEIO", "BRILHO"},
    {"LIGAÇÃO", "RETORNO", "BRILHO", "TIMBRE", "VELOC", "FORÇA", "ESPALHA", 0},
    {"OBJETO", "MATERIAL", "BRILHO", "ABAFA", "ONDE", "BATIDA", "ARCO", "BAQUETA"},
    {"TIPO", "COR", "ALTURA", "ASSOBIO", "SEGUE", "PINGOS", "PASSEIO", "AMASSA"},
    {"MARTELO", "ONDE", "DURAÇÃO", "DUREZA", "TREME", "BATIDA", "CORPO", 0},
    {"TIPO", "ONDE", "BRILHO", "DURAÇÃO", "DUPLA", "UNHA", "CAIXA", 0},
    {"VOZES", "MUSETE", "FOLE", "BRILHO", "AR", "CAIXA", "TECLA", 0},
    {"TIPO", "SOPRO", "AR", "TUBO", "BOCA", "CUSPIDA", 0, 0},
    {"TIPO", "GENTE", "BRILHO", "ATAQUE", "AR", "QUEDA", "HUMANO", 0},
};
static const char *const MOTOR_TIT[] = {"ANALÓGICO", "DIGITAL", "FASE", "CHIP", "GRAVAÇÕES", "VOZ", "TRIO", "ÓRGÃO", "GRÃOS",
                                        "FM DE 6", "FÍSICO", "RUÍDO", "PIANO", "CORDAS", "SANFONA", "SOPRO", "METAIS"};
UI_SMALL static const char *motor_nome(uint32_t e, uint32_t k)
{
    int32_t m = TSEL->p[P_E0];
    if (k >= 8u)                                                 /* (0.5) na VCO das gravações: o envelope no lugar do que não mudava nada */
        return k == P_FTYPE - P_E0 ? "CORO" : k == P_LD_PIT - P_E0 ? "VIBRATO" : k == P_ATK - P_E0 ? "ATAQUE" : "DURAÇÃO";
    if (e == ENGI_VOZ && m < 0 && (k == 1u || k == 2u || k == 7u))
        return k == 1u ? "LETRA" : k == 2u ? "CONSOANTE" : "ALTURA";
    if (e == 4u && k == 4u && !m)
        return "DUREZA";
    if (e == 3u && k == 2u && TSEL->p[P_E1] == 4)               /* os que mudam de função com o modo (as desc() dos motores) */
        return "TABELA";
    if (e == 3u && k == 3u && m == 4)
        return "DEGRAUS";
    if (e == ENGI_PHYS && m == 2 && (k == 1u || k == 6u))
        return k == 1u ? "HARMONIA" : "ENTORTA";
    if (e == ENGI_PHYS && m == 3 && (k == 1u || k == 4u || k == 6u))
        return k == 1u ? "ACORDE" : k == 4u ? "RESSOA" : "ZUMBIDO";
    if (e == ENGI_NOISE && nz_modo(TSEL) >= NZ_RAIN && (k == 1u || k == 3u))       /* (etapa 10a) */
        return k == 1u ? "ABAFA" : "PERTO";
    if (e == ENGI_NOISE && m >= 2 && m < 4 && (k == 5u || k == 7u))
        return k == 5u ? "VOLTA" : "RELÓGIO";
    return e < NELEM(MOTOR_PT) && k < 8u ? MOTOR_PT[e][k] : 0;
}
UI_SMALL static const char *motor_titulo(uint32_t e) { return e < NELEM(MOTOR_TIT) ? MOTOR_TIT[e] : ENGINES[e]->name; }

/* chamadas, não coladas: o arquivo fica menor */
#define MT_FN UI_SMALL static __attribute__((noinline))
/* ---------------------------------------------------------------- o que todos usam */
static struct {
    int32_t e[8];                /* os oito knobs, 0..256 */
    int32_t pg;                  /* a página: 0 ou 4 (o primeiro knob dela) */
    uint32_t k1;                 /* o ajuste que o KNOB 1 da VCO mexe, 0..7 (params.c knob1_de) */
    uint32_t nn;                 /* notas que soam (seguradas primeiro não: na ordem das vozes) */
    struct { uint8_t n, on; int16_t am; uint32_t id; uint8_t ld, v; } n[NVOICE];       /* nota, segurada, volume 0..256, idade em ms; o lado do golpe; a voz */
    int32_t de, ate;             /* as notas que o teclado desenhado mostra */
    int32_t alta, baixa;         /* a nota segurada mais aguda e a mais grave, -1 nenhuma */
    uint32_t id;                 /* a idade da nota mais nova; sem nota, um relógio que dá voltas */
    int32_t nv;                  /* o volume da faixa agora, 0..256 */
    uint32_t t, anda;            /* o quadro anterior; um relógio que só anda com som (o fole, o arco) */
    uint32_t va[NVOICE], vt[NVOICE];
    const int16_t *p;            /* os parâmetros da faixa */
    uint8_t y[2][240];           /* alturas de uma ou duas curvas */
    union {                      /* rascunho de um quadro */
        int32_t s[274];
        int16_t c[2][125];
        uint8_t l[240];
    } r;
} mt;

MT_FN void mt_b(int32_t x, int32_t y, int32_t w, int32_t h) { tl_r(x, y, w, h, T_B); }
MT_FN void mt_l(int32_t x, int32_t y, int32_t x1, int32_t y1) { tl_linha(x, y, x1, y1, 1, T_B); }
MT_FN void mt_d(int32_t x, int32_t y, int32_t r, uint32_t c) { tl_disco(x, y, r, c); }
#define MT_T(k) mt_mt(k)
MT_FN int32_t mt_s(int32_t a, int32_t r) { return (tl_sen(a) * r) >> 15; }
MT_FN int32_t mt_c(int32_t a, int32_t r) { return mt_s(a + 256, r); }
MT_FN int32_t mt_s8(int32_t a) { return tl_sen(a) >> 7; }                       /* o seno em 1/256 */
MT_FN int32_t mt_mt(uint32_t k) { return (int32_t)((mt.t * k) >> 10); }          /* k/1024 por ms, sem salto */
MT_FN int32_t mt_cai(uint32_t ms, uint32_t k)  /* 256 x 2^(-ms k / 1024): k = 1,48 x a taxa por segundo */
{
    uint32_t x = ms > 60000u ? 99999u : ms * k >> 2, i = x >> 8;
    int32_t v = i > 8u ? 0 : 256 >> i;
    return v - (v * (int32_t)(x & 255u) >> 9);
}
MT_FN uint32_t mt_az(uint32_t k) { return ce.mexe >= 0 && px_lado(cur_page(), cur_page()->id[ce.mexe]) == P_E0 + k ? T_A : T_B; }
MT_FN uint32_t mt_mx(void) { return ce.mexe >= 0 ? T_A : T_B; }
MT_FN int32_t mt_g(uint32_t i)                 /* um sorteio em sino: desvio 128 */
{
    uint32_t r = tl_sorte(i);
    return (int32_t)((r & 255u) + (r >> 8 & 255u) + (r >> 16 & 255u)) - 382;
}
MT_FN int32_t mt_onda(int32_t f, int32_t p)    /* -256..256: dente, quadrada, triângulo, seno, pulso */
{
    p &= 1023;
    return f == 0 ? (p >> 1) - 256 : f == 1 ? (p < 512 ? 256 : -256) : f == 2 ? (p < 512 ? p - 256 : 768 - p) :
           f == 3 ? tl_sen(p) >> 7 : p < 660 + (tl_sen(MT_T(334)) >> 8) ? 256 : -256;
}
MT_FN void mt_curva(const uint8_t *y, int32_t g, uint32_t c)   /* uma linha por 240 alturas */
{
    int32_t x, a = y[0], b;
    for (x = 0; x < 240; x++, a = b) {
        b = y[x];
        tl_r(x, a < b ? a : b, g, tl_abs(a - b) + g, c);
    }
}
MT_FN void mt_risco(const int16_t *p, uint32_t n, int32_t g, uint32_t c)       /* pontos x, y, x, y */
{
    for (; n > 1u; n--, p += 2)
        tl_linha(p[0], p[1], p[2], p[3], g, c);
}
#include "desenhos12a.c"
MT_FN void mt_linha_baixo(int32_t cy, int32_t am)              /* a onda que sai da faixa, presa nas pontas */
{
    int32_t x;
    for (x = 0; x < 240; x++)
        mt.y[0][x] = (uint8_t)(cy - (((ce.som[x] * mt_s(x * 512 / 239, 256)) >> 8) * am >> 8));
    mt_curva(mt.y[0], 1, T_B);
#if D12_LINHA
    d12_curva(mt.y[0], 1);                                      /* (a onda embaixo dos metais) */
#endif
}
MT_FN void mt_arred(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t r, uint32_t c)     /* retângulo de cantos redondos */
{
    int32_t y;
    for (y = y0; y <= y1; y++) {
        int32_t d = y < y0 + r ? y0 + r - y : y > y1 - r ? y - y1 + r : 0, i = d ? r - tl_meia(r, r, d) : 0;
        tl_hd(x0 + i, x1 - i + 1, y, c, 16);
    }
}
static const uint8_t MT_BR[7] = {0, 2, 4, 5, 7, 9, 11};
/* a branca k de um teclado que começa no dó lo (p = 1: a preta logo depois dela): 1 segurada, 0 solta, -1 não há preta ali.
 * Só contam as notas de mt.de a mt.ate; as que passam de lo..hi voltam por oitavas */
MT_FN int32_t mt_tecla(int32_t k, int32_t p, int32_t lo, int32_t hi)
{
    uint32_t i;
    int32_t nota = lo + 12 * (k / 7) + MT_BR[k % 7] + p;
    if (p && (k % 7 == 2 || k % 7 == 6))
        return -1;
    for (i = 0; i < mt.nn; i++) {
        int32_t n = mt.n[i].n;
        if (!mt.n[i].on || n < mt.de || n > mt.ate)
            continue;
        while (n > hi)
            n -= 12;
        while (n < lo)
            n += 12;
        if (n == nota)
            return 1;
    }
    return 0;
}
/* três oitavas de piano: brancas de 10 em 10 pontos, pretas por cima */
MT_FN void mt_teclado(int32_t y, int32_t n0)
{
    int32_t k, p, on;
    for (p = 0; p < 2; p++)
        for (k = 0; k < 21 - p; k++) {
            on = mt_tecla(k, p, n0, n0 + 35);
            if (on < 0)
                continue;
            tl_r(p ? 21 + k * 10 : 15 + k * 10, y, 9 - 2 * p, 25 - 9 * p, p ? T_P : on ? T_A : T_B);
            if (p && on)
                tl_r(22 + k * 10, y, 5, 14, T_A);
        }
}

/* a FALA: a nota nova n entra na legenda (ui_chuva.c fala_legenda). Até 45 ms depois da outra: junto, "+" */
MT_FN void fala_nota(const int16_t *p, uint32_t n)
{
    uint32_t i, j = fa.vez % FA_N, junto = n < 128u && fa.s[j].t0 && ce.t - fa.s[j].t0 < 45u, novo = 1, vazia = 1;
    int32_t ini = fa.fim, a;
    char b[4];
    if (junto && n == fa.s[j].nota)
        return;
    for (i = 0; i < FA_N; i++)                                  /* o que está na tela: novo, se nada dela é de antes; ini, onde começa o que ainda não some */
        if (fa.s[i].t0 && ce.t - fa.s[i].t < FA_CHEIA + FA_SOME) {
            ini = ce.t - fa.s[i].t < FA_CHEIA && fa.s[i].x < ini ? fa.s[i].x : ini;
            vazia = 0, novo &= ce.t - fa.s[i].t0 < 45u;
        }
    if (vazia)
        ini = fa.fim = fa.alvo = 0;
    j = ++fa.vez % FA_N;
    fa.s[j].s = (uint8_t)(n > 127u ? 80u : fala_silaba(p, n) | junto << 7), fa.s[j].nota = (uint8_t)n;
    fa.s[j].t0 = fa.s[j].t = ce.t;
    fa.s[j].x = fa.fim;
    fa.fim += 7 * (int32_t)(junto + (uint32_t)(fala_texto(fa.s[j].s & 127u, b) - b));
    a = fa.fim - ini > 76 ? 38 - fa.fim : -(ini + fa.fim) / 2;  /* no meio; não cabendo, a mais nova encosta na direita */
    fa.alvo = a < fa.alvo ? a : fa.alvo;
    if (novo)
        fa.x = fa.alvo * 256;
}
MT_FN void mt_le(void)
{
    static uint8_t abc_n;
    const track_t *t = tc_voz ? &trk[2] : TSEL;
    const int abc = abc_ligado(t);
    uint32_t i, k, dt = ce.t - mt.t;
    mt.t = ce.t;
    mt.p = t->p;
    for (i = 0; i < 8u; i++)
        mt.e[i] = clamp(ce_q(&ENGINES[t->eng_req % NENGINES]->edit[i], t->p[P_E0 + i]), 0, 256);
    mt.pg = cur_page()->id[0] == P_E4 ? 4 : 0;
    mt.k1 = (knob1_de(t) - P_E0) & 7u;
    mt.nn = 0;
    mt.alta = mt.baixa = -1;
    mt.de = 0, mt.ate = 127;
    mt.id = 0xFFFFFFFFu;
    i = t->eng_req == ENGI_VOZ && t->p[P_E0] < 0 ? (uint32_t)(t - trk) * 128u + (uint32_t)t->p[P_E1] + 1u : 0u;
    if (i != fa.q)                                              /* outra faixa, outro som, LETRA: palavra nova */
        memset(&fa, 0, sizeof fa), fa.q = i, abc_n = abc_v[t - trk].tot;
    while (abc && abc_n != abc_v[t - trk].tot)                 /* o ABC: cada letra que chegou */
        abc_n++, fala_nota(t->p, 128u);
    for (i = 0; abc && t->v[0].active && i < FA_N && i < abc_v[t - trk].n; i++) {      /* a palavra fica inteira enquanto se escreve; as juntas mudam de ordem */
        uint32_t j = (fa.vez + FA_N * 2u - i) % FA_N;
        fa.s[j].s = 80u + abc_v[t - trk].l[abc_v[t - trk].n - 1u - i], fa.s[j].t = ce.t;
    }
    for (i = 0; i < NVOICE; i++) {
        const voice_t *v = &t->v[i];
        uint32_t id, on = v->gate && v->stage <= 2u;
        int32_t am = clamp(v->env_out >> 7, 0, 256), n = v->note;
        if (!v->active) {
            mt.va[i] = 0;
            continue;
        }
        if (mt.va[i] != v->age + 1u)
        {
            mt.va[i] = v->age + 1u, mt.vt[i] = ce.t;
            d12_golpe(i, (uint32_t)n);
            if (fa.q && !abc)
                fala_nota(t->p, (uint32_t)n);
        }
        am = d12_forca(t, i, am);
        id = ce.t - mt.vt[i];
        mt.id = id < mt.id ? id : mt.id;
        for (k = 0; on && k < FA_N; k++)                        /* a sílaba fica inteira enquanto a tecla fica */
            if (fa.s[(fa.vez + FA_N * 2u - k) % FA_N].nota == n) {
                fa.s[(fa.vez + FA_N * 2u - k) % FA_N].t = ce.t;
                break;
            }
        if (on) {
            mt.alta = n > mt.alta ? n : mt.alta;
            mt.baixa = mt.baixa < 0 || n < mt.baixa ? n : mt.baixa;
        }
        for (k = 0; k < mt.nn && mt.n[k].n != n; k++) {}        /* (a mesma nota em várias vozes: uma só) */
        if (k == mt.nn)
            mt.n[mt.nn].n = (uint8_t)n, mt.n[k].on = 0, mt.n[k].am = 0, mt.n[k].id = id, mt.nn++;
        if (id <= mt.n[k].id)
            mt.n[k].ld = d12.ld[i], mt.n[k].v = (uint8_t)i;
        mt.n[k].on |= (uint8_t)on;
        mt.n[k].am = (int16_t)(am > mt.n[k].am ? am : mt.n[k].am);
        mt.n[k].id = id < mt.n[k].id ? id : mt.n[k].id;
    }
    dt = dt < 100u ? dt : 100u;
    fa.x += (fa.alvo * 256 - fa.x) * (int32_t)dt / (int32_t)(dt + 40u);
    mt.nv = clamp((ce.pico * 3 >> 1) + (mt.alta >= 0 ? 70 : 0), 0, 256);
    if (mt.nn)
        mt.anda += dt;
    else
        mt.id = ce.t % 1250u;
}

/* ---------------------------------------------------------------- 37 · ANALOG: a onda e a sombra da segunda, desafinada (uma linha só) */
MT_FN void mt_analog(void)
{
    const int32_t *e = mt.e;
    int32_t f = mt.p[P_E0], k, x, t = MT_T(334), dv = 256 + e[6] * 3, am = 56 + (mt.nv * 14 >> 8);
    for (k = 0; k < 2; k++) {
        int32_t s = 0, a = k ? (am * (90 + (e[2] * 166 >> 8)) >> 8) : am;
        for (x = -17; x < 256; x++) {
            int32_t p = (x * 8777) >> 10;
            p = k ? p + ((p * e[1]) >> 11) + 81 - t + ((int32_t)(mt.t >> 3) * e[1] >> 8) : p - t;
            mt.r.s[x + 17] = s;
            s += mt_onda(f, p);
        }
        mt.r.s[273] = s;
        for (x = 0; x < 240; x++) {                             /* o brilho arredonda; SEGUE: os agudos (à direita) ficam mais claros */
            int32_t r = clamp(((256 - e[4]) >> 4) + (120 - x) * e[7] / 3072, 0, 16), v;
            v = (mt.r.s[x + 18 + r] - mt.r.s[x + 17 - r]) / (2 * r + 1);
            if (!k)
                v = clamp((v * dv >> 8), -256, 256) + ((mt_s8((x * 8777 >> 10) * 9 - t * 9) >> 2) * e[5] >> 8);
            mt.y[k][x] = (uint8_t)clamp(92 - (v * a >> 8), 16, 170);
        }
    }
    for (x = 0; x < 240; x++) {
        int32_t a = mt.y[0][x], b = mt.y[1][x];
        tl_rd(x, a < b ? a : b, 1, tl_abs(a - b), T_B, e[2] * 9 >> 8);
    }
    mt_curva(mt.y[0], 2 - D12_LINHA, mt_mx());
#if D12_LINHA
    d12_curva(mt.y[0], 1);
#endif
    for (x = (e[3] * 3 >> 1); x > 0; x--) {
        uint32_t r = tl_sorte((uint32_t)x + (mt.t / 66u) * 977u);
        tl_p((int32_t)(r % 240u), 14 + (int32_t)((r >> 8) % 158u), T_B);
    }
}

/* ---------------------------------------------------------------- 38 · DIGITAL: a figura que as razões desenham */
MT_FN void mt_digital(void)
{
    static const uint8_t RAZ[15] = {1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 28, 32};     /* em meios */
    const int16_t *p = mt.p;
    const int32_t *e = mt.e;
    int32_t r[3], i, v = MT_T(100), al = p[P_E0], I, q, x0 = 0, y0 = 0, k0 = (int32_t)((mt.t * 600u >> 12) % 640u);
    for (i = 0; i < 3; i++)
        r[i] = RAZ[clamp(p[P_E1 + i], 0, 14)];
    q = 256 - (((e[5] * 154 >> 8)) * (256 - mt_cai(mt.id, 3)) >> 8);
    I = ((82 + (e[4] * 326 >> 8)) * q >> 8);
    for (i = 0; i <= 640; i++) {
        int32_t a = i * 1024 / 640, x, y;
        x = 120 + mt_s(a + mt_s((r[0] * a >> 1) + v, I), 104);
        y = 92 - mt_s(a * (1 + al % 3) + 256 + al / 3 * 85 + mt_s((r[1] * a >> 1) - v, I * 6 / 10) + mt_s((r[2] * a >> 1), 14 + (e[6] * 150 >> 8)), 74);
        if (i)
#if D12_LINHA
            tl_linha(x0, y0, x, y, d12_ras(a, 0, 1), T_B);
#else
            tl_linha(x0, y0, x, y, (uint32_t)(i - k0) < 64u ? 2 : 1, (uint32_t)(i - k0) < 64u ? T_A : T_B);
#endif
        x0 = x, y0 = y;
    }
}

/* ---------------------------------------------------------------- 39 · PHASE: um raio por pedaço da volta; torcer junta os raios */
MT_FN int32_t mt_pd(int32_t f, int32_t w)      /* a altura do raio, 0..256 */
{
    static const uint8_t M[8] = {1, 1, 1, 2, 2, 3, 3, 4};
    int32_t h = 128 - (tl_cos(w * M[f & 7]) >> 8);
    return f == 1 ? clamp(h * 2 - 128, 0, 256) : f == 2 || f == 4 ? h * h >> 8 : f == 5 ? ((w * 3 & 1023) >> 2) : h;
}
MT_FN void mt_fase(void)
{
    const int32_t *e = mt.e;
    int32_t i, f = mt.p[P_E0], f2 = mt.p[P_E1], giro = MT_T(33), bl = (int32_t)(mt.t / 25u % 72u), to, k;
    to = (e[2] * (256 - (e[3] * (256 - mt_cai(mt.id, 4)) >> 8)) >> 8);
    k = 512 - (to * 471 >> 8);
    for (i = 0; i < 72; i++) {
        int32_t p = i * 1024 / 72, w, h, a = p + giro, r1;
        w = p < k ? p * 512 / k : 512 + (p - k) * 512 / (1024 - k);
        h = mt_pd(f, w);
        if (i & 1) {                                            /* a segunda onda: nos raios ímpares, desafinada */
            int32_t h2 = mt_pd(f2 ? f2 - 1 : f, w + e[4]);
            h = mt.p[P_E5] ? h * h2 >> 8 : h2;
        }
        r1 = 30 + (h * (44 + (mt.nv >> 6)) * (256 - ((mt_s8(a)) * e[6] >> 9)) >> 16);
#if D12_LINHA
        w = d12_ras(p, 0, 1);
        w = w > 3 ? 3 : w;
        r1 += w > 1 ? w * 2 : 0;
        tl_linha(120 + mt_s(a, 26), 92 - mt_c(a, 26), 120 + mt_s(a, r1), 92 - mt_c(a, r1), w, T_B);
#else
        tl_linha(120 + mt_s(a, 26), 92 - mt_c(a, 26), 120 + mt_s(a, r1), 92 - mt_c(a, r1), 1, i == bl ? T_A : T_B);
#endif
    }
}

/* ---------------------------------------------------------------- 40 · LOFI: a onda em tijolos */
MT_FN void mt_lofi(void)
{
    static const int8_t GR[5] = {0, 2, -1, 6, 3};
    static const uint8_t ARP[4][3] = {{64, 64, 64}, {64, 128, 64}, {64, 80, 96}, {64, 76, 96}};
    const int32_t *e = mt.e;
    int32_t f = mt.p[P_E1], c = clamp(5 + (e[3] * 13 >> 8) + GR[clamp(mt.p[P_E0], 0, 4)], 4, 24), x, p = -MT_T(334), vb = mt_s(MT_T(2340), (e[5] >> 1));
    for (x = 0; x < 240; x += c) {
        const uint8_t *ar = ARP[mt.p[P_E6] & 3];
        int32_t q = p + vb, y, h;
        y = f == 0 ? ((q & 1023) < 102 + (e[2] * 820 >> 8) ? 256 : -256) : f == 1 ? mt_onda(2, q) : f == 2 ? mt_onda(0, q) :
            f == 3 ? (int32_t)(tl_sorte((uint32_t)(x / c) + mt.t / 70u * 99u) & 511u) - 256 :
            ((int32_t)(WRAM[clamp((e[2] >> 4), 0, 15)][(q & 1023) >> 7] >> (q & 64 ? 0 : 4) & 15) * 34 - 255);
        y = (y * (54 + (mt.nv * 12 >> 8)) >> 8) / c * c;
        h = tl_abs(y);
#if D12_LINHA
        tl_rd(x, y > 0 ? 92 - y : 92, c - 1, h, T_B, 3 + (e[7] * 6 >> 8) + (d12_ras(x * 1024 / 240, 0, 1) - 1) * 4);
#else
        tl_rd(x, y > 0 ? 92 - y : 92, c - 1, h, T_B, 3 + (e[7] * 6 >> 8));
#endif
        mt_b(x, 92 - y - (c >> 1), c - 1, c - 1);
        p += (c * 8 * ar[x / 80] >> 6) * (320 - e[4] * x / 240) / 300;            /* QUEDA: a onda se alarga para a direita */
    }
}

/* ---------------------------------------------------------------- 41 · SAMPLE: a gravação escolhida, lida de verdade (o volume dela no tempo) */
#define MT_SP 60u
static struct { uint32_t pos, quem; int32_t pr, ix; uint8_t h[MT_SP]; } mt_sm;
static uint32_t mt_sm_zi = 0xFFFFFFFFu;
MT_FN void mt_gravacao(void)
{
    const int32_t *e = mt.e;
    const smp_zone_t *z;
    uint32_t si = (uint32_t)mt.p[P_E0] % SMP_NALL, zi, i, pos = 0;
    int32_t x, dv = 256 + e[6] * 2, st = 1 + (e[2] * 20 >> 8), p = 0, passo, li, fi, co = -1;
    zi = si >= SMP_NGRAO ? SMP_SETS[si - SMP_USER_SLOTS].z0 + (SMP_SETS[si - SMP_USER_SLOTS].nz >> 1) :
         si >= SMP_NSETS ? 0x8000u | (si - SMP_NSETS) << 5 : SMP_SETS[si].nz ? SMP_SETS[si].z0 + (SMP_SETS[si].nz >> 1) : 0x7FFFu;   /* (0.5: o conjunto vazio não desenha nada) */
    for (i = 0; i < NVOICE; i++)
        if (TSEL->v[i].active && !TSEL->v[i].s[6] && TSEL->engine == 4u)
            zi = (uint32_t)TSEL->v[i].s[4], pos = TSEL->v[i].ph[0];
    z = (zi >= 0x8000u && (zi & 31u) >= usr_nz[(zi >> 5) & 3u]) || (zi < 0x8000u && zi >= NELEM(SMP_ZONES)) ? 0 : smp_zone(zi);
    if (zi != mt_sm_zi || (z && z->off != mt_sm.quem)) {        /* outra gravação: começa a ler */
        memset(&mt_sm, 0, sizeof mt_sm);
        mt_sm_zi = zi, mt_sm.quem = z ? z->off : 0;
    }
    for (i = 0; z && i < 3000u && mt_sm.pos < z->n; i++, mt_sm.pos++) {         /* uns 3000 pontos por quadro */
        uint32_t b = SMP_DATA[z->off + (mt_sm.pos >> 1)], c = mt_sm.pos & 1u ? b >> 4 : b & 15u, k = mt_sm.pos / (z->n / MT_SP + 1u);
        int32_t s = IMA_STEP[clamp(mt_sm.ix, 0, 88)], d = s >> 3;
        d += (c & 4u ? s : 0) + (c & 2u ? s >> 1 : 0) + (c & 1u ? s >> 2 : 0);
        mt_sm.pr = clamp(mt_sm.pr + (c & 8u ? -d : d), -32768, 32767);
        mt_sm.ix = clamp(mt_sm.ix + IMA_IDX[c & 7u], 0, 88);
        d = tl_abs(mt_sm.pr) >> 7;
        mt_sm.h[k] = (uint8_t)(d > 255 ? 255 : d > mt_sm.h[k] ? d : mt_sm.h[k]);
    }
    passo = ((int32_t)(pow2_q16(mt.p[P_E1] * 16) >> 8) * 3 >> 1);               /* AFINA: 384 = como foi gravada, em dois terços da tela */
    li = z && z->looped ? (int32_t)(z->ls / (z->n / 240u + 1u)) : 0;
    fi = z && z->looped ? (int32_t)(z->le / (z->n / 240u + 1u)) : 239;
    fi = fi < 60 ? 60 : fi;
    for (x = 0; x < 240; x++) {
        int32_t q = p >> 8, a, v;
        if (mt.p[P_E3] && q > fi)                            /* REPETE: volta ao pedaço que gira; sem ele, acaba */
            p -= (fi + 1 - (li > fi - 48 ? fi - 48 : li)) << 8, q = p >> 8;
        if (z && co < 0 && pos && q >= (int32_t)(pos / (z->n / 240u + 1u)))
            co = x;
        a = q > 239 ? 0 : mt_sm.h[(q >> 2)] + ((mt_sm.h[(q >> 2) + (q < 236)] - mt_sm.h[(q >> 2)]) * (q & 3) >> 2);
        a = (clamp((a * dv >> 8), 0, 255) * (70 + (e[4] * 186 >> 8)) >> 8);
        v = ((mt_s((p * 100 >> 8), a) * 72 >> 8)) / st * st;
        mt.y[0][x] = (uint8_t)(92 - v);
        tl_rd(x, v > 0 ? 92 - v : 92, 1, tl_abs(v), T_B, 2 + (e[4] * 4 >> 8));
        p += passo;
    }
    mt_curva(mt.y[0], 1, T_B);
#if D12_GRAVA
    d12_agulhas(z, passo);
#else
    if (co >= 0)
        tl_r(co, 20, 1, 144, T_A);
#endif
}

/* ---------------------------------------------------------------- 43 · TRIO: três figuras, uma por oscilador */
MT_FN void mt_trio(void)
{
    static const uint8_t RA[3] = {34, 52, 72}, SOME[4] = {4, 5, 1, 2};          /* a figura que o filtro deixa com um risco só: bit 2 = a de fora */
    const int32_t *e = mt.e;
    int32_t w = mt.p[P_E0], la = 3 + (w & 3), j, k, i, iv;
    for (j = 0; j < 3; j++) {
        uint32_t c = T_B, n = SOME[mt.p[P_E4] & 3] >> j & 1 ? 1u : 2u + (uint32_t)e[5] / 80u;     /* BRILHO: mais riscos */
        iv = j ? e[j] : 128;
        for (k = (int32_t)n; k-- > 0;) {
            int32_t a = (int32_t)((mt.t * 82u >> 10) * (uint32_t)(256 + (iv - 128) * 4) >> 8), r = ((RA[j] * (220 + (iv * 77 >> 8)) >> 8) * (236 + mt.nv / 12) >> 8), x0 = 0, y0 = 0;
            a = (j == 1 ? -a : a) + k * (8 + (e[3] * 36 >> 8)) + (w >> 2) * j * 24;
            for (i = 0; i <= 2 * la; i++) {                     /* cantos e meios: ASSOBIO afunda os lados, LARGURA puxa para um lado */
                int32_t m = i & 1, b = a + i * 512 / la + (m ? ((e[7] - 128) * 100 / la >> 6) : 0), q = r, x, y;
                if (m)
                    q = ((int32_t)((r * (tl_cos(512 / la) >> 7) >> 8)) * (256 - (e[6] * 150 >> 8)) >> 8);
                x = 120 + mt_s(b, q);
                y = 92 - mt_c(b, q);
                if (i)
#if D12_LINHA
                    d12_reta(x0, y0, x, y, k ? 0 : j + 1, (i - 1) * 512 / la, 512 / la, k == 0 && (j ? mt_az((uint32_t)j) : mt_az(0)) == T_A ? T_A : c);
#else
                    tl_linha(x0, y0, x, y, 1, k == 0 && (j ? mt_az((uint32_t)j) : mt_az(0)) == T_A ? T_A : c);
#endif
                x0 = x, y0 = y;
            }
        }
    }
}

/* ---------------------------------------------------------------- ÓRBITA (o efeito): o planeta à noite e as pedras em volta (os grãos) */
MT_FN void mt_pedras(int32_t frente)
{
    const int32_t *e = mt.e;
    int32_t i, n = 70 + (e[3] * 240 >> 8), R = 88 + ((e[4] - 128) * 34 >> 8), po = e[1] * 4, es = 26 + (e[5] * 128 >> 8), tm = 5 + (e[2] * 22 >> 8);
    uint32_t s = (uint32_t)mt.p[P_E0] * 4096u + 7u;
    for (i = 0; i < 1024; i += 8)
        if ((tl_sen(i) >= 0) == frente)
            tl_p(120 + mt_c(i, R), 94 + mt_s(i, R) * 34 / 100 - mt_c(i, R) * 16 / 100, T_CZ);
    for (i = 0; i < n; i++) {
        uint32_t k = s + (uint32_t)i * 5u, g = tl_sorte(k) & 255u;
        int32_t a = po + (mt_g(k + 1u) * es * 4 >> 7) + MT_T(82), r, rr, x, y, f;
        if ((tl_sen(a) >= 0) != frente)
            continue;
        rr = R + (mt_g(k + 2u) * (5 + (e[6] * 22 >> 8)) >> 7);
        f = 200 + (mt_s8(MT_T(652) + i * 163) >> 2);           /* 136..264: cada uma pulsa */
        r = (tm * (77 + (int32_t)(g * g * 205u >> 16)) * f >> 8) * (205 + (mt_s8(a) >> 2) + (mt.nv >> 2)) / 1280;      /* em 1/256 de ponto */
        x = 120 + mt_c(a, rr);
        y = 94 + mt_s(a, rr) * 34 / 100 - mt_c(a, rr) * 16 / 100 + (mt_g(k + 3u) * (2 + (e[6] * 9 >> 8)) >> 7);
        if (r < 400)                                            /* as pequenas: quadradinhos de 1 a 3 */
            tl_r(x, y, 1 + (r > 190) + (r > 300), 1 + (r > 190) + (r > 300), i % 13 ? T_B : T_A);
        else
            mt_d(x, y, (r + 110) >> 8, i % 13 ? T_B : T_A);
    }
}
MT_FN void mt_planeta(void)
{
    int32_t x, y, c, k, br = mt.e[7];
    mt_pedras(0);
    mt_d(120, 94, 39, T_P);
    for (y = -36; y <= 36; y++) {
        int32_t w = tl_meia(36, 36, y), z = 0;
        const uint8_t *b = TL_BY[(94 + y) & 3];
        for (x = -w; x <= w; x++) {
            int32_t l;
            if ((x + w) % 3 == 0)
                z = (int32_t)tl_raiz((uint32_t)(1296 - x * x - y * y) * 16u);                   /* 0..144 */
            l = (-x * 330 - y * 192) / 36 - z * (243 - (br * 192 >> 8)) / 144;
            if (l > 0 && b[(120 + x) & 3] < (l >> 4))
                tl_p(120 + x, 94 + y, T_B);
        }
    }
    tl_aro(120, 94, 36, T_CZ);
    for (c = 0; c < 17; c++)                                    /* as cidades acesas no lado escuro; com som, piscam mais */
        for (k = 0; k < 7; k++) {
            uint32_t s = 900u + (uint32_t)mt.p[P_E0] * 64u + (uint32_t)c;
            int32_t lo = (int32_t)(tl_sorte(s) & 1023u) + (mt_g(s * 16u + (uint32_t)k) * 26 >> 7) + MT_T(41);
            int32_t la = (((int32_t)(tl_sorte(s + 50u) & 255u) - 128) * 326 >> 8) + (mt_g(s * 16u + 9u + (uint32_t)k) * 20 >> 7);
            int32_t cl = tl_cos(la) >> 5, vx = cl * (tl_sen(lo) >> 5) >> 10, vy = tl_sen(la) >> 5;
            if (cl * (tl_cos(lo) >> 5) >> 10 > 150 && -vx * 220 - vy * 128 < (72 + ((256 - br) * 77 >> 8)) * 1024)
                tl_p(120 + (vx * 36 >> 10), 94 + (vy * 36 >> 10), (k + (int32_t)(mt.t / (mt.nn ? 90u : 330u))) % 9 ? T_B : T_A);
        }
    mt_pedras(1);
}

/* ---------------------------------------------------------------- 46 · FM6: seis voltas, uma por operador; os oito knobs mudam a forma */
UI_SMALL static void mt_fm6(void)
{
    const int32_t *e = mt.e;
    int32_t k = 3 + (mt.p[P_E0] + mt.p[P_E7]) % 7, re = e[1] - 128, rz = 2 + (e[3] * 8 >> 8), c, i;
    int32_t tt = (int32_t)(mt.t * (uint32_t)(49 + e[4] * 2) >> 10), f = 141 + (e[5] * 230 >> 8) + mt.nv / 5, rr = (e[3] - 128) * 10, es;
    es = 45 + (e[5] * 20 >> 8) + ((4 * 256 + 26 * e[2]) * f >> 16) + (f * tl_abs(re) >> 13) + (tl_abs(rr) >> 8);
    es = es > 77 ? 77 * 256 / es : 256;                         /* cabe sempre na tela */
    for (c = 0; c < 6; c++) {
        int32_t q = (c + 1) * 256 / 6, r0 = 10 + (c * (7 * 256 + 4 * e[5]) >> 8), am = (((4 * 256 + 26 * e[2]) * f >> 8) * q >> 8);
        int32_t d = mt_s(c * 342 + tt, (e[6] * 9 >> 8)), x0 = 0, y0 = 0;                         /* am em 1/256 de ponto */
        for (i = 0; i <= 240; i++) {
            int32_t a = i * 1024 / 240, r, x, y;
            r = r0 * 256 + ((tl_sen(k * a + tt + (re * mt_s(rz * a, 1141) >> 8) + c * (24 + (e[6] * 212 >> 8))) >> 5) * am >> 10);
            r += (tl_sen((k * 2 + 1) * a - tt) >> 5) * ((f * 8 * tl_abs(re) >> 8)) >> 10;
            r += (tl_sen((k + rz) * a + tt) >> 5) * rr >> 10;
            r = r * es >> 8;
            x = 120 + d + ((tl_cos(a) >> 5) * (r * 115 / 100) >> 18);
            y = 94 + ((tl_sen(a) >> 5) * r >> 18);
            y = y < 15 ? 15 : y > 172 ? 172 : y;
            if (i)
#if D12_LINHA
                tl_linha(x0, y0, x, y, d12_ras(a, 5 - c, 6), c == 5 ? mt_mx() : T_B);
#else
                tl_linha(x0, y0, x, y, 1, c == 5 ? mt_mx() : T_B);
#endif
            x0 = x, y0 = y;
        }
    }
}

/* ---------------------------------------------------------------- 47 · PHYS: areia na placa que vibra; embaixo, a linha que treme (branca)
 * 0.5, etapa 3b: a nota (e no acorde a grave e a aguda) desloca os dois números da figura, e a placa vai de uma figura à outra andando,
 * com a areia solta no caminho; com 3 notas ou mais a diferença vira soma. Solta a tecla, fica a última figura. Os dois números nunca
 * ficam a menos de uma onda (256) um do outro: iguais, a conta dá zero e a placa ficava branca */
static struct { int32_t n, m, k, dn, dm, ak; uint32_t t; } mt_pl = {.ak = 256, .k = 256};
MT_FN int32_t mt_anda(int32_t v, int32_t alvo) { return v + (alvo - v) * 30 / 256 + (alvo > v) - (alvo < v); }       /* um oitavo do caminho, e chega */
MT_FN void mt_fisico(void)
{
    static const uint8_t PAR[15] = {0x23, 0x24, 0x34, 0x25, 0x35, 0x45, 0x26, 0x36, 0x46, 0x56, 0x27, 0x37, 0x47, 0x57, 0x67};
    const int32_t *e = mt.e;
    int32_t n = 256 + e[4] * 4 + mt.p[P_E0] * 180, m = 512 + e[1] * 5 + (e[6] * 3 >> 1), x, y, w, g, esp, hz, vv, solta;
    uint32_t i, r = tl_sorte(mt.t);
    if (mt.alta >= 0) {
        for (i = 0, x = 0; i < mt.nn; i++)
            x += mt.n[i].on;
        mt_pl.dn = ((PAR[mt.baixa * 7 % 15] >> 4) - 3) * 112;   /* até 3 ondas a mais, 2 a menos */
        mt_pl.dm = ((PAR[mt.alta * 7 % 15] & 15) - 5) * 112;
        mt_pl.ak = x > 2 ? -256 : 256;
    }
    n += mt_pl.dn, m += mt_pl.dm;
    if (n > m)                                                  /* (trocar um pelo outro dá a mesma figura) */
        x = n, n = m, m = x;
    m = m < n + 256 ? n + 256 : m;
    solta = tl_abs(n - mt_pl.n) + tl_abs(m - mt_pl.m) + (tl_abs(mt_pl.ak - mt_pl.k) >> 1);      /* longe do alvo, solta; chegou, assentada */
    solta = solta > 200 ? 200 : solta < 7 ? 0 : solta;
    for (i = (mt.t - mt_pl.t) / 17u, i = i > 40u ? 40u : i, mt_pl.t = i > 39u ? mt.t : mt_pl.t + i * 17u; i--;)      /* uns 0,5 s, com a tela rápida ou lenta */
        mt_pl.n = mt_anda(mt_pl.n, n), mt_pl.m = mt_anda(mt_pl.m, m), mt_pl.k = mt_anda(mt_pl.k, mt_pl.ak);
    n = mt_pl.n, m = mt_pl.m < n + 256 ? n + 256 : mt_pl.m;
    w = mt.nn ? (mt_cai(mt.id, 1u + ((uint32_t)e[3] * 5u >> 8)) * (141 + (e[5] * 179 >> 8)) >> 8) : 0;
    w = w < 50 ? 50 : w;                                        /* (parada: assentada, sem ir e vir) */
    for (x = 0; x < 125; x++) {                                 /* os cossenos por linha e coluna; o arco faz a placa tremer */
        int32_t u = (x - 62) * 512 / 62 + (mt_s((mt.alta >= 0 ? MT_T(3260) : 0) + x * 23, 61) * e[6] >> 8);
        mt.r.c[0][x] = (int16_t)(tl_cos(n * u >> 8) >> 7);
        mt.r.c[1][x] = (int16_t)(tl_cos(m * u >> 8) >> 7);
    }
    esp = 64 + ((256 - e[2]) >> 1) + (e[7] >> 2) + (solta * 40 >> 8);
    g = 307 + (w * 614 >> 8);
    for (y = 1; y < 124; y++) {
        int32_t cn = mt.r.c[0][y] * mt_pl.k >> 8, cm = mt.r.c[1][y];
        const uint8_t *b = TL_BY[(16 + y) & 3];
        uint8_t *p = tl + (16 + y) * 240 + 58;
        for (x = 1; x < 124; x++) {
            int32_t f = tl_abs(mt.r.c[0][x] * cm - mt.r.c[1][x] * cn) >> 8, d = (esp - (f * g >> 8)) * 10 >> 6, l = b[(58 + x) & 3];
            if (solta && (int32_t)((r = r * 1664525u + 1013904223u) >> 24) < solta)     /* parte dos pontos sai da trama: a areia pula */
                l = (int32_t)(r >> 16 & 15u);
            if (l < d)
                tl_c(p + x, T_B);
        }
    }
    tl_moldura(57, 15, 126, 127, T_B);
    hz = 2 + (e[4] * 5 >> 8);
    vv = mt.nn ? mt.nv : 0;
    for (x = 0; x < 240; x++) {                                 /* com som: a onda de verdade; parada: um tremor leve */
        int32_t u = x * 512 / 239, s = mt_s8(u), v;
        v = (mt_s(MT_T(4238), 150) * s >> 8) + (mt_s(u * hz, 77 + (e[2] >> 1)) * (mt_s8(MT_T(6680))) >> 8) + (mt_onda(0, x * 40 + MT_T(4880)) * e[6] >> 10);
        v = ((v * s >> 8) * ((w >> 2) + 40) >> 8) + ((ce.som[x] * s >> 8) * vv >> 8);
        mt.y[0][x] = (uint8_t)clamp(158 - (v * 13 >> 8), 144, 171);
    }
    mt_curva(mt.y[0], 1, T_B);
#if D12_LINHA
    d12_curva(mt.y[0], 1);                                      /* (a onda embaixo da placa) */
#endif
}

/* ================================================================ os instrumentos */
/* o órgão (44 e os sons de órgão): as nove barras do motor, dois teclados, a pedaleira e a caixa que gira */
MT_FN void mt_orgao(int32_t fm)                /* fm: o som DRAWBARS, do FM6 (as barras dele são fixas) */
{
    static const uint8_t COR[9] = {2, 2, 0, 0, 1, 0, 1, 1, 0}, NFM[9] = {6, 3, 8, 7, 4, 5, 0, 0, 0}, KN[9] = {1, 1, 1, 3, 3, 4, 4, 5, 5};    /* 0 branca, 1 preta, 2 trama */
    const int16_t *p = mt.p;
    const int32_t *e = mt.e;
    int32_t k, ba = fm ? 0 : p[P_E4], pk = ba ? 3 + (ba - 1) % 2 : -1, pe = ba && mt.nn ? mt_cai(mt.id, ba >= 5 ? 2 : 10) : 0, gr = fm ? 1 : p[P_E7];
    int32_t sel = !fm && !mt.pg ? ce.mexe : -1, a, s;
    mt_b(13, 17, 146, 2);                                      /* (abaixo do FAIXA) */
    for (k = 0; k < 9; k++) {
        int32_t v = fm ? NFM[k] : ba && k == 8 ? 0 : drw_level(p, (uint32_t)k), h, x = 14 + 16 * k, f;
        if (fm)
            v = clamp(NFM[(k + (p[P_E0] & 31)) % 9] + (e[2] - 128) * (k + 1) / 200 + ((e[KN[k]] - 128) >> 5), 0, 8);     /* (LIGAÇÃO: as barras andam) */
        h = 4 + 4 * v;
        f = sel == 0 || sel == (k < 2 ? 1 : k < 4 ? 2 : 3) || (k == pk && pe > 38);
        mt_b(x + 5, 18, 3, h - 2);
        tl_r(x, 16 + h, 13, 9, f ? T_A : T_B);
        if (!f && COR[k])
            tl_rd(x + 1, 17 + h, 11, 7, T_P, COR[k] == 1 ? 16 : 8);
    }
    if (!fm && ENGINES[7]->presets[TSEL->preset % ENGINES[7]->npresets].e[0] == 12) {      /* o CHAPEL: tubos no lugar da caixa, em qualquer registro */
        for (k = 0; k < 9; k++) {
            int32_t h = 24 + 5 * (4 - tl_abs(k - 4)), x = 169 + 7 * k, on = 0;
            for (s = 0; s < (int32_t)mt.nn; s++)
                on |= mt.n[s].on && mt.n[s].n % 9 == k;
            if (on) {
                tl_r(x, 64 - h, 6, h, T_A);
                mt_b(x + 2, 62 - h - (int32_t)(mt.t / 70u % 9u), 2, 1);
            } else
                tl_moldura(x, 64 - h, 6, h, T_B);
            tl_r(x + 1, 54, 4, 2, on ? T_P : T_B);
        }
    } else {
        tl_moldura(168, 16, 64, 48, T_B);
        mt_b(168, 44, 64, 1);
        tl_rd(169, 45, 62, 18, T_B, (e[6] * 9 >> 8));
        a = MT_T(839), s = MT_T(734);
        if (TSEL->engine == 7u) {                               /* o ângulo é o do motor */
            const drw_part_t *d = drw_of(TSEL);
            a = (int32_t)(d->t.rph[0] >> 22), s = (int32_t)(d->t.rph[1] >> 22);
        }
        tl_linha(200 - mt_c(a, 17), 30 - mt_s(a, 5), 200 + mt_c(a, 23), 30 + mt_s(a, 7), 2, T_B);
        mt_d(200, 30, 3, T_B);
        mt_d(200 - mt_c(a, 17), 30 - mt_s(a, 5), 2, T_B);
        k = 4 + mt_s(a, 2);
        mt_d(200 + mt_c(a, 23), 30 + mt_s(a, 7), k + 1, T_P);
        mt_d(200 + mt_c(a, 23), 30 + mt_s(a, 7), k, gr && mt_az(7) == T_A ? T_A : T_B);
        for (k = 0; k < 6; k++) {
            int32_t q = s + k * 171, w = 1 + mt_s(q, 7);
            if (tl_sen(q) > 0)
                mt_b(200 + mt_c(q, 26) - (w >> 1), 48, w, 12);
        }
    }
    mt.de = 60;                                                 /* dó central para cima, 43 a 59, menos que 43 */
    mt_teclado(72, 60);
    mt.de = 43, mt.ate = 59;
    mt_teclado(100, 36);
    mt.de = 0, mt.ate = 42;
    for (k = 0; k < 2; k++)
        tl_moldura(8 + k * 219, 72, 5, 53, T_B);
    mt_b(13, 131, 214, 1);
    for (a = 0; a < 2; a++)
        for (k = 0; k < 15 - a; k++) {                          /* os pedais: menos que 43 */
            int32_t on = mt_tecla(k, a, 24, 59);
            if (on < 0)
                continue;
            if (!a)
                tl_r(17 + k * 14, 134 + on * 2, 6, 34, on ? T_A : T_B);
            else if (on)
                tl_r(24 + k * 14, 134, 5, 16, T_A);
            else
                tl_moldura(24 + k * 14, 134, 5, 16, T_B);
        }
    if (e[5] > 12 && !fm) {                                     /* CLIQUE: as marcas sobre o teclado; na batida da nota, azuis */
        s = 1 + (e[5] * 4 >> 8);
        for (k = 0; k < s; k++)
            tl_r(112 + k * 4, 68, 2, 2, (mt.nn && mt.id < 90u) || mt_az(5) == T_A ? T_A : T_B);
    }
}

/* piano de cauda visto de cima: a corda da nota treme e o martelo bate */
MT_FN void mt_piano(void)
{
    static const uint8_t TOPO[26] = {0, 0, 0, 0, 0, 1, 1, 2, 3, 5, 8, 12, 18, 25, 35, 45, 55, 63, 69, 74, 77, 79, 81, 82, 83, 83};  /* de 8 em 8, do x 18 */
#define MT_TP(x) (24 + TOPO[((x) - 18) >> 3] + ((TOPO[(((x) - 18) >> 3) + 1] - TOPO[((x) - 18) >> 3]) * (((x) - 18) & 7) >> 3))
    const int32_t *e = mt.e;
    int32_t x, k, g = 1 + (e[6] * 3 >> 8), hy = 118 - (e[1] * 40 >> 8), am[36];
    uint8_t id[36];
    for (k = 0; k < 36; k++)
        am[k] = -1;
    for (k = 0; k < (int32_t)mt.nn; k++) {
        int32_t n = mt.n[k].n, a = (mt_cai(mt.n[k].id, 1u + (uint32_t)(256 - e[2]) / 40u) * mt.n[k].am >> 8);
        while (n > 83)
            n -= 12;
        while (n < 48)
            n += 12;
        am[n - 48] = a * 2 + mt.n[k].on;
        id[n - 48] = (uint8_t)(mt.n[k].id > 255u ? 255u : mt.n[k].id);
    }
    tl_linha(18, 140, 18, 28, g, T_B);                          /* a caixa: CORPO engrossa o aro, BATIDA a frente */
    tl_linha(18, 28, 34, 19, g, T_B);
    tl_linha(34, 19, 60, 16, g, T_B);
    for (x = 60; x < 206; x += 6)
        tl_linha(x, MT_TP(x) - 8, x + 6, MT_TP(x + 6) - 8, g, T_B);
    tl_linha(206, MT_TP(206) - 8, 220, 106, g, T_B);
    tl_linha(220, 106, 222, 140, g, T_B);
    mt_b(18, 140 - (e[5] * 5 >> 8), 205, 1 + (e[5] * 5 >> 8));
    for (k = 0; k < 36; k++) {
        int32_t y, yt, a = (am[k] >> 1), y1 = 132, l = am[k] > 0 && (am[k] & 1), v = mt_s8(MT_T(11400) + k * 163), hh;
        x = 26 + k * 188 / 35;
        yt = MT_TP(x) + 3;
        if (am[k] < 2) {
            if (!(k & 1))
                for (y = yt; y < y1; y += 5 - (e[0] * 3 >> 8))
                    tl_p(x, y, T_B);
            continue;
        }
        for (y = yt; y < y1; y++) {                             /* DUREZA dobra a onda; TREME alarga */
            int32_t u = (y - yt) * 512 / (y1 - yt), d = (((mt_s(u, 1792 + e[4] * 3) + mt_s(u * 3, e[3] * 5)) * a >> 8) * v >> 16);
            tl_r(x + d, y, l ? 2 : 1, 1, l ? T_A : T_B);
        }
        hh = hy + 10 - (id[k] < 110 ? 10 - id[k] / 11 : 0);
        mt_d(x, hh, 3 + (3 * (256 - e[0]) >> 8), T_B);       /* martelo mole é grande, duro é pequeno */
    }
    if (!mt.nn)                                                 /* parado: onde o martelo vai bater */
        mt_d(26 + 12 * 188 / 35, hy + 10, 3 + (3 * (256 - e[0]) >> 8), mt.pg ? T_B : ce.mexe == 0 || ce.mexe == 1 ? T_A : T_B);
    mt_teclado(145, 48);
}

/* violão e família: a boca de perto, a corda puxada treme por cima */
MT_FN void mt_cordas(int32_t inst)
{
    static const uint8_t AF[7][7] = {{6, 40, 45, 50, 55, 59, 64}, {6, 40, 45, 50, 55, 59, 64}, {5, 45, 50, 54, 57, 62, 0}, {4, 62, 67, 71, 74, 0, 0},
                                     {3, 55, 60, 64, 0, 0, 0}, {6, 45, 50, 55, 60, 64, 69}, {4, 28, 33, 38, 43, 0, 0}};
    const uint8_t *af = AF[inst > 6 ? 0 : inst];                /* (7, MINI: o violão de boca pequena) */
    const int32_t *e = mt.e;
    int32_t ns = af[0], R = (inst > 6 ? 32 : 44) + (e[6] * 12 >> 8) + mt.nv / 85, c, k, x, qn[6], fora = TSEL->eng_req != ENGI_CORDAS;
    int32_t px = 170 - (e[!fora] * 110 >> 8), pr = fora ? 0 : e[4] * 4 >> 8;       /* (nos outros motores, o KNOB 1 anda com o dedo) */
    uint32_t az = fora ? mt_az(mt.k1) : mt_az(1) == T_A ? T_A : mt_az(5);
    if (inst == 2 || inst == 4)
        pr += 2;                                                /* as cordas em pares */
    for (k = 0; k < 6; k++)
        qn[k] = -1;
    tl_elipse(104, 92, R - 1, R - 1, T_B, 1 + (e[2] * 5 >> 8) + (mt.nv >> 7));
    tl_aro2(104, 92, R, R, 2, T_B, 16);
    tl_aro(104, 92, R + 5, T_B);
    tl_aro(104, 92, R + 8, T_B);
    tl_aro(104, 92, R + 20, T_B);
    for (k = 0; k < 22; k++)
        mt_b(102 + mt_c(k * 1024 / 22 + 23, R + 14), 90 + mt_s(k * 1024 / 22 + 23, R + 14), 6, 6);
    mt_b(206, 22, 12, 142);
    tl_r(209, 26, 2, 134, T_P);
    for (k = 0; k < (int32_t)mt.nn; k++) {                      /* cada nota na corda mais aguda que a alcança e ainda está livre */
        int32_t n = mt.n[k].n;
        while (n < af[1])
            n += 12;
        for (c = ns - 1; c > 0 && (af[1 + c] > n || qn[c] >= 0); c--) {}
        if (qn[c] >= 0)
            for (c = 0; c < ns - 1 && qn[c] >= 0; c++) {}
        qn[c] = k;
    }
    for (c = 0; c < ns; c++) {                                  /* em cima a mais aguda */
        int32_t y = 38 + c * 108 / (ns - 1), g = c * 2 >= ns && inst != 1 ? 2 : 1, i = qn[ns - 1 - c], am = 0, v;
        if (i >= 0)
            am = (mt_cai(mt.n[i].id, 1u + ((uint32_t)(256 - e[3]) >> 5)) * mt.n[i].am >> 8) * 8;  /* 8 pontos x 256 */
        if (i >= 0 && mt.n[i].on && am < 300)
            am = 300;
        if (am < 200) {
            mt_b(0, y, 208, g);
            if (pr > 1)
                mt_b(0, y + g + pr - 1, 208, 1);
        } else {
            v = mt_s8(MT_T(9780) + c * 163);
            for (x = 0; x < 208; x++) {                         /* o bico fica onde o dedo puxou */
                int32_t s = x < px ? mt_s8(x * 256 / px) : mt_s8((208 - x) * 256 / (208 - px)), d = ((s * am >> 8) * v >> 16);
                tl_r(x, y + d, 1, g + 1, T_A);
            }
        }
        mt_d(212, y, 2, T_P);
    }
    k = 1 + ((256 - e[5]) * 4 >> 8);                             /* o dedo: redondo (polpa) ou fino (unha) */
    mt_d(px, 166, k + 3, T_P);
    mt_d(px, 166, k + 1, az);
    tl_linha(px, 166, px, 158, 1 + (k >> 1), az);
}

/* a sanfona: o fole abre e fecha enquanto há som; teclas de um lado, baixos do outro */
MT_FN void mt_sanfona(void)
{
    static const uint8_t PALH[7] = {2, 7, 2, 1, 4, 6, 1};       /* as palhetas de cada registro: bit 0 grave, 1 média, 2 aguda */
    const int32_t *e = mt.e;
    int32_t f = (int32_t)(mt.anda * 284u >> 10), ab = 128 + (mt_s8(f) >> 1), g = mt_s(f, 7), L, x0, x1, k, j, d;
    uint32_t pl = PALH[clamp(mt.p[P_E0], 0, 6)];
    L = 40 + ((36 * ab >> 8) * (90 + (e[2] * 166 >> 8)) >> 8) + (e[2] * 8 >> 8) - 4 + (mt.nv >> 6);
    x0 = 120 - L, x1 = 120 + L;
#define MT_FG(x) (((g * (mt_s8(((x) - x0) * 512 / (2 * L)))) >> 8))
    for (k = 0; k < 12; k++) {
        int32_t xa = x0 + 2 * L * k / 12, xm = x0 + L * (2 * k + 1) / 12, xb = x0 + 2 * L * (k + 1) / 12, ca = MT_FG(xa), cm = MT_FG(xm), cb = MT_FG(xb);
        mt_l(xa, 30 + ca, xm, 24 + cm);
        mt_l(xm, 24 + cm, xb, 30 + cb);
        mt_l(xa, 156 + ca, xm, 162 + cm);
        mt_l(xm, 162 + cm, xb, 156 + cb);
        tl_rd(xa, 30 + ca, xm - xa, 126, T_B, ((256 - e[3]) * 8 >> 8));          /* escura ou clara */
        tl_r(xa, 30 + ca, 1, 126, mt.nn && k % 3 == 1 ? T_A : T_B);
        mt_b(xm, 24 + cm, 1, 138);
    }
    for (k = (e[4] * 26 >> 8) * (mt.nn ? 2 : 1); k > 0; k--) {   /* o ar que escapa */
        uint32_t r = tl_sorte((uint32_t)k + 300u);
        int32_t u = (int32_t)(((mt.t >> 2) + (r >> 20)) % 256u);
        mt_b(x0 + (int32_t)(r % (uint32_t)(2 * L)), 22 - (u >> 5), 2, 1);
        mt_b(x0 + (int32_t)((r >> 9) % (uint32_t)(2 * L)), 163 + (u >> 5), 2, 1);
    }
    d = 1 + (e[5] * 4 >> 8);                                     /* CAIXA: a madeira */
    for (k = 0; k < 2; k++) {
        mt_b(k ? x1 : x0 - 40, 20, 40, 146);
        tl_r((k ? x1 : x0 - 40) + d, 20 + d, 40 - 2 * d, 146 - 2 * d, T_P);
    }
    for (j = 0; j < 2; j++)
        for (k = 0; k < 12 - j; k++) {
            int32_t on = mt_tecla(k, j, 60, 79), y = 26 + k * 11, w = 16 + (e[6] * 4 >> 8);
            if (on < 0)
                continue;
            if (!j)
                tl_r(x0 - 34 - on, y, w, 10, on ? T_A : T_B);
            else
                tl_r(x0 - 34, y + 7, (w >> 1) + 1, 7, T_P), tl_r(x0 - 34, y + 8, (w >> 1), 5, on ? T_A : T_P);
        }
    for (k = 0; k < 3; k++) {                                   /* o registro: uma bolinha por palheta que soa; MUSETE abre duas */
        int32_t y = 72 + k * 20, on = pl >> k & 1, m = k == 1 && on ? (e[1] * 5 >> 8) : 0;
        tl_aro(x0 - 9, y, 4, T_B);
        if (on) {
            mt_d(x0 - 9, y - m, 2, mt_az(0) == T_A || (k == 1 && mt_az(1) == T_A) ? T_A : T_B);
            if (m)
                mt_d(x0 - 9, y + m, 2, mt_az(1));
        }
    }
    for (k = 0; k < 12; k++)
        for (j = 0; j < 3; j++)
            mt_d(x1 + 11 + j * 9, 30 + k * 11 + j, 3, mt.baixa >= 0 && k * 3 + j == mt.baixa * 7 % 36 ? T_A : T_B);
}

/* flauta, pífano, sax, clarinete: o ar entra, a onda fica presa no tubo, os furos escolhem a nota */
MT_FN int32_t mt_tubo_h(int32_t in, int32_t h, int32_t x, int32_t x1)          /* meia altura do tubo em x */
{
    return in == 2 ? h * 5 / 10 + h * (x - 44) / 180 + (x > x1 - 14 ? (x - x1 + 14) / 3 : 0) : in == 3 ? h * 7 / 10 + (x > x1 - 34 ? (x - x1 + 34) * (x - x1 + 34) / 95 : 0) : h;
}
MT_FN void mt_sopro(int32_t in, int32_t y, int32_t esc, int32_t n)
{
    const int32_t *e = mt.e;
    int32_t x0 = 44, x1 = in == 1 ? 196 : 226, h = ((12 + (e[3] * 7 >> 8)) * esc >> 8), ab, fim, k, x, g = 1 + e[6] / 160, am, vz, rf = ((5 + e[7] / 80 + (in == 1 ? 0 : 1)) * esc >> 8);
    ab = n < 0 ? 0 : clamp((n - 52) * 6 / 34, 0, 6);
    for (x = x0; x < x1; x++) {
        k = mt_tubo_h(in, h, x, x1);
        mt_b(x, y - k, 1, 1 + g);
        mt_b(x, y + k - g, 1, 1 + g);
    }
    k = mt_tubo_h(in, h, x1, x1);
    mt_b(x1, y - k, 2, 2 * k + 1);
    k = mt_tubo_h(in, h, x0, x1);
    am = 2 + ((e[4] * 9 >> 8) * esc >> 8);                        /* a boca */
    tl_linha(x0, y - k, x0 - 9, y - am, 2, mt_az(4));
    tl_linha(x0, y + k, x0 - 9, y + am, 2, mt_az(4));
    fim = x1 - 8 - ab * (x1 - 106) / 6;
    k = 1 + (n < 0 ? 0 : clamp((n - 55) / 10, 0, 3));
    am = ((1 + (mt.nv * (6 + (e[1] * 8 >> 8)) >> 8) * (n >= 0)) * esc >> 8);
    vz = mt_s8(MT_T(6520));
    for (x = x0 + 2; x < x1 - 1; x++) {
        int32_t w = x < fim ? mt_s((x - x0) * 512 * k / (fim - x0), am * 256) * vz >> 16 : 0;
        tl_r(x, y + w, 1, 2, n >= 0 && x < fim ? T_A : T_B);
    }
    for (k = 0; k < 6; k++) {                                   /* seis furos: os da ponta abrem primeiro */
        int32_t xx = 86 + k * (x1 - 106) / 6 + 8, yy = y - mt_tubo_h(in, h, xx, x1) - rf - 5;
        if (k < 6 - ab)
            mt_d(xx, yy, rf, T_B);
        else
            tl_aro2(xx, yy, rf, rf, 1 + (k == 6 - ab), k == 6 - ab ? T_A : T_B, 16);
    }
    k = ((6 + (e[2] * 44 >> 8)) * (n >= 0 ? 128 + (mt.nv >> 1) : 50) >> 8) + (n >= 0 && mt.id < 130u ? e[5] / 6 : 0);        /* o ar; CUSPIDA sopra mais no começo */
    for (; k > 0; k--) {
        uint32_t r = tl_sorte((uint32_t)k + 700u);
        int32_t u = (int32_t)(((mt.t * (4u + (r >> 4 & 3u)) >> 4) + (r >> 22)) % 256u);
        mt_b((u * 34 >> 8), y + (((int32_t)(r & 63u) - 32) * (300 - u) / 400 * esc >> 8), 2 + (e[5] * 5 >> 8), 1);
    }
    if (n >= 0 && mt.nv > 10)
        for (k = 0; k < 3; k++) {
            int32_t u = (int32_t)(((mt.t * 1126u >> 10) + (uint32_t)k * 341u) % 1024u), r = 4 + ((u * 34 >> 10) * esc >> 8);
            if (ab)
                tl_aro2(86 + (6 - ab) * (x1 - 106) / 6 + 8, y - mt_tubo_h(in, h, 130, x1) - rf - 5, r, r, 1, T_B, (1024 - u) * mt.nv * 14 / 262144);
            else
                tl_aro2(x1 + 4, y, r, r, 1, T_B, (1024 - u) * mt.nv * 14 / 262144);
        }
}

/* cordas de arco: o dedo encurta a corda em cima, o arco passa embaixo */
MT_FN void mt_arco(void)
{
    static const uint8_t CORPO[21] = {26, 50, 66, 74, 78, 79, 78, 75, 69, 61, 54, 51, 51, 54, 61, 71, 80, 86, 90, 92, 93};
    static const uint8_t ABRE[4] = {36, 43, 50, 57};
    static const int8_t EFE[20] = {-6, -12, -5, -17, -1, -19, 3, -16, 3, -8, -2, 8, -2, 15, 1, 18, 5, 16, 6, 11};
    const int32_t *e = mt.e;
    int32_t l, k, x, y, to[4] = {-1, -1, -1, -1}, n, c, inc, px, yy = 119 + ((e[0] - 128) * 28 >> 8), so = 0, q = 0, cr = 2 + (e[6] * 3 >> 8), lc = ((e[1] - 128) * 12 >> 8);
#define MT_X(c, y) (120 + (2 * (c) - 3) * (8 * 132 + 5 * ((y) - 14)) / 264)
    for (l = -1; l < 2; l += 2) {
        int16_t f[20];
        for (k = 0; k < 20; k++) {
            int32_t a = CORPO[k] + lc, b = CORPO[k + 1] + lc;
            tl_linha(120 + l * a, 54 + 6 * k, 120 + l * b, 60 + 6 * k, 2, T_B);
            if (k > 1)
                tl_linha(120 + l * (a - 6), 54 + 6 * k, 120 + l * (b - 6), 60 + 6 * k, 1 + (e[2] >> 7), T_B);
            f[k] = (int16_t)(k & 1 ? 151 + EFE[k] : 120 + l * (39 + EFE[k]));
        }
        mt_risco(f, 10, 2, T_B);
        mt_d(120 + l * 33, 140, 2, T_B);
        mt_d(120 + l * 45, 163, 2, T_B);
        mt_b(120 + l * 39 - 4, 151, 9, 1);
    }
    for (y = 14; y < 105; y++) {                                /* o espelho */
        x = 17 + (y - 14) * 8 / 90;
        tl_r(120 - x, y, 2 * x + 1, 1, y == 104 ? T_B : T_P);
        tl_p(120 - x, y, T_B);
        tl_p(120 + x, y, T_B);
    }
    for (k = 0; k < (int32_t)mt.nn; k++) {
        if (!mt.n[k].on)
            continue;
        n = mt.n[k].n;
        while (n > 81)
            n -= 12;
        while (n < 36)
            n += 12;
        for (c = 3; c > 0 && (ABRE[c] > n || to[c] >= 0); c--) {}
        to[c] = n;
    }
    mt_b(93, 146, 54, 3);
    mt_b(95, 149, 4, 6);
    mt_b(141, 149, 4, 6);
    for (c = 0; c < 4; c++) {
        int32_t g = c < 2 ? 2 : 1, yd, v = mt_s8(MT_T(8965) + c * 163), am = 256 + mt.nv * (2 + (e[3] * 3 >> 8));
        if (to[c] < 0) {
            tl_linha(MT_X(c, 14), 14, MT_X(c, 172), 172, g, T_B);
            continue;
        }
        so++, q += c;
        yd = 146 - (int32_t)(132u * (pow2_q16((ABRE[c] - to[c]) * 16) >> 4) >> 12);
        tl_linha(MT_X(c, 14), 14, MT_X(c, yd), yd, g, T_B);
        tl_linha(MT_X(c, 146), 146, MT_X(c, 172), 172, g, T_B);
        for (y = yd; y <= 146; y++) {
            int32_t d = mt_s((y - yd) * 512 / (147 - yd), am) * v >> 16;
            tl_r(MT_X(c, y) + d, y, 2, 1, T_A);
        }
        if (to[c] > ABRE[c]) {
            mt_d(MT_X(c, yd), yd, 5, T_P);
            mt_d(MT_X(c, yd), yd, 3, T_A);
        }
    }
    inc = so ? (2 * q - 3 * so) * -9 / so : 0;                  /* em 1/256: inclina para a corda que toca */
    px = 120 + mt_s((int32_t)(mt.anda * 434u >> 10), 34);
    for (x = px - 78; x <= px + 78; x++) {
        y = yy + ((x - 120) * inc >> 8);
        tl_r(x, y - 9, 1, 16, T_P);
        k = x - px + 76;
        if (k < 0 || k > 152)
            continue;
        mt_b(x, y - (k < 10 ? k * 6 / 10 : 6), 1, 2);      /* a vara */
        if (k < 140)
            tl_r(x, y + 1, 1, cr, mt_az(6));                    /* a crina */
        if (k > 136 && k < 150) {
            mt_b(x, y - 5, 1, 10);
            if (k > 140 && k < 145)
                tl_r(x, y - 2, 1, 4, T_P);
        }
    }
    if (so)
        for (k = (4 + (mt.nv * 14 >> 8)) * (1 + (e[5] >> 7)); k > 0; k--) {       /* o pó onde o arco encosta */
            uint32_t r = tl_sorte((uint32_t)k + mt.t / 66u * 53u);
            c = (int32_t)(r >> 20 & 3u);
            if (to[c] >= 0)
                tl_p(MT_X(c, yy) + (int32_t)(r % 19u) - 9, yy + 6 + (int32_t)((r >> 5) % 10u), T_B);
        }
}

/* metais. e = escala da altura, 256 = 1 */
MT_FN int32_t mt_desce(int32_t n)              /* semitons abaixo da nota solta: os pistões do trompete, a vara do trombone */
{
    static const uint8_t AB[12] = {46, 53, 58, 62, 65, 70, 74, 77, 82, 86, 89, 94};
    uint32_t i;
    while (n < 40)
        n += 12;
    while (n > 94)
        n -= 12;
    for (i = 0; AB[i] < n; i++) {}
    return AB[i] - n > 6 ? 6 : AB[i] - n;
}
MT_FN void mt_cano(int32_t x0, int32_t x1, int32_t y) { mt_b(x0, y - 3, x1 - x0, 7), tl_r(x0, y - 2, x1 - x0, 5, T_P); }
MT_FN void mt_campana(int32_t y, int32_t e)    /* a boca, de x 146 a 190, e as ondas que saem dela */
{
    static const uint8_t CAMP[12] = {2, 2, 3, 3, 4, 5, 6, 8, 10, 13, 17, 22};
    int32_t k, j, h0 = 3, nv = ce.mexe >= 0 && mt.nv < 130 ? 130 : mt.nv, n = 2 + (mt.e[2] * 3 >> 8), dy;
    for (k = 0; k < 44; k++) {
        int32_t h = ((CAMP[(k >> 2)] * 4 + (CAMP[(k >> 2) + 1] - CAMP[(k >> 2)]) * (k & 3)) * e >> 10);
        h = h < 3 ? 3 : h;
        tl_r(146 + k, y - h, 1, 2 * h + 1, T_P);
        mt_b(146 + k, y - h, 1, h - h0 + 1);
        mt_b(146 + k, y + h0, 1, h - h0 + 1);
        h0 = h;
    }
    mt_b(190, y - h0, 2, 2 * h0 + 1);
    if (nv < 10)
        return;
    for (j = 0; j < n; j++) {
        int32_t u = (int32_t)(((mt.t * 1536u >> 10) + (uint32_t)(j * 1024 / n)) % 1024u), r = 6 + (u * 42 >> 10), d = 1 + (1024 - u) * nv / 9700, g;
        g = 1 + (mt.id < 60u + (uint32_t)mt.e[3] ? 1 : 0) + mt.e[3] / 160;     /* ATAQUE: o começo sai mais grosso */
        for (dy = -r * 69 / 100; dy <= r * 69 / 100; dy++)
            tl_hd(191 + tl_meia(r, r, dy), 191 + tl_meia(r, r, dy) + g, y + dy + mt.e[5] * u / 40960, T_B, d);  /* QUEDA: as ondas caem */
    }
}
MT_FN void mt_trompete(int32_t y, int32_t n, int32_t e)
{
    static const uint8_t DEDOS[7] = {0, 2, 1, 3, 6, 5, 7};
    int32_t h = (28 * e >> 8), p = n >= 0 ? DEDOS[mt_desce(n)] : 0, k, a, m = (e * 8 >> 8);
    mt_arred(56, y - 3, 140, y + h + 3, ((h + 6) >> 1), T_B);
    mt_arred(57, y - 2, 139, y + h + 2, ((h + 4) >> 1), T_P);
    mt_arred(60, y + 1, 136, y + h - 1, ((h - 2) >> 1), T_B);
    mt_arred(61, y + 2, 135, y + h - 2, ((h - 4) >> 1), T_P);
    mt_cano(22, 150, y);
    mt_b(16, y - 5, 6, 11);
    mt_campana(y, e < 256 ? e * 11 / 10 : e);
    for (k = 0; k < 3; k++) {
        int32_t on = p >> k & 1, x = 80 + 16 * k;
        a = ((on ? 5 : 13) * (154 + (e * 102 >> 8)) >> 8);
        tl_r(x - 1, y - m - 1, 13, h + 2 * m + 2, T_P);
        tl_moldura(x, y - m, 11, h + 2 * m, T_B);
        if (on)
            tl_r(x + 1, y - m + 1, 9, h + 2 * m - 2, T_A);
        mt_b(x + 5, y - m - a, 2, a);
        tl_r(x + 1, y - m - a - 2, 10, 3, on ? T_A : T_B);
    }
}
MT_FN void mt_trombone(int32_t y, int32_t n, int32_t e)
{
    int32_t h = (24 * e >> 8), xv = 128 + 15 * (n >= 0 ? mt_desce(n) : 0), yv = y + h, g = (16 * e >> 8), k;
    uint32_t az = n >= 0 ? T_A : T_B;
    mt_arred(16, y - 3, 100, yv + 3, ((h + 6) >> 1), T_B);
    mt_arred(17, y - 2, 99, yv + 2, ((h + 4) >> 1), T_P);
    mt_arred(21, y + 3, 99, yv - 3, ((h - 6) >> 1), T_B);
    mt_arred(22, y + 4, 99, yv - 4, ((h - 8) >> 1), T_P);
    tl_r(44, y - 3, 60, h + 7, T_P);
    mt_cano(38, 150, y);
    mt_campana(y, e < 256 ? e * 11 / 10 : e);
    mt_cano(38, 112, yv);
    mt_cano(62, 112, yv + g);
    mt_b(56, yv + g - 5, 6, 11);
    mt_b(74, yv, 3, g);
    for (k = 0; k < 4; k++)                                     /* a vara */
        mt_b(112, yv - 4 + (k & 1) * 7 + (k >> 1) * g, xv - 112, 2);
    for (k = -4; k <= g + 4; k++) {                             /* a curva da ponta */
        int32_t w = tl_meia(10, (g >> 1) + 4, k - (g >> 1));
        tl_r(xv + w - 2, yv + k, k < -1 || k > g + 1 ? 4 : 3, 1, az);
    }
    tl_r(110, yv - 5, 4, g + 11, az);
}
MT_FN int32_t mt_na(int32_t k)                 /* a k-ésima nota segurada, da mais aguda para a mais grave; -1 */
{
    int32_t lim = 128, m = -1;
    for (; k >= 0; k--) {
        uint32_t i;
        int32_t v = -1;
        for (i = 0; i < mt.nn; i++)
            if (mt.n[i].on && mt.n[i].n < lim && mt.n[i].n > v)
                v = mt.n[i].n;
        if (v < 0)
            break;
        lim = m = v;
    }
    return m;
}
MT_FN void mt_metais(int32_t in, int32_t sec)  /* sec: SOLO, DUO, TRIO, OITAV (a segunda, uma oitava abaixo) */
{
    static const uint8_t Y[3][3] = {{60, 0, 0}, {44, 120, 0}, {33, 85, 137}}, YS[3][3] = {{92, 0, 0}, {58, 130, 0}, {40, 92, 144}};
    static const uint16_t ES[3] = {358, 200, 128};
    int32_t q = sec == 2 ? 3 : sec ? 2 : 1, k, hu = (mt.e[6] * 4 >> 8);
    if (in >= 2) {                                              /* o naipe de sax e os solos de sax e clarinete: a tela de sopro */
        static const uint8_t M[8] = {0, 2, 4, 1, 4, 3, 7, 6};
        int32_t v[8];
        memcpy(v, mt.e, sizeof v);
        for (k = 0; k < 8; k++)
            mt.e[k] = v[M[k]];
        mt.e[3] = 90 + (v[5] >> 1);
        for (k = 0; k < q; k++)
            mt_sopro(in, YS[q - 1][k] + mt_s(MT_T(200) + k * 340, hu), q == 1 ? 256 : q == 2 ? 180 : 120, mt_na(k));
        return;
    }
    for (k = 0; k < q; k++) {
        int32_t n = mt_na(k), y = Y[q - 1][k] + mt_s(MT_T(200) + k * 340, hu), j;
        if (in == 1 || (k == q - 1 && sec >= 2))
            mt_trombone(q == 1 ? y - 10 : y, n, ES[q - 1]);
        else
            mt_trompete(y, n, ES[q - 1]);
        for (j = (mt.e[4] * 14 >> 8); j > 0; j--) {              /* o ar na boquilha */
            uint32_t r = tl_sorte((uint32_t)(j + k * 20) + 500u);
            mt_b((int32_t)((mt.t / 12u + (r >> 20)) % 14u), y - (q == 1 ? 10 * in : 0) + (int32_t)(r % 15u) - 7, 2, 1);
        }
    }
    if (q == 1)
        mt_linha_baixo(156, mt.nn ? 4 + (mt.nv * 10 >> 8) : 1);
}

/* ---------------------------------------------------------------- qual som usa qual tela */
static void dn_som(uint32_t d, int home);
static void es_grupo(uint32_t g, int32_t cy);                  /* telas_estudio.c */
/* (0.5) o motor das gravações: a tela é a da gravação escolhida (o KNOB 1 anda dentro da família e o desenho acompanha). Nos metais, + 4:
 * um só (o trompete gravado); sem ele, o naipe. Na ordem dos conjuntos; 0: a onda da gravação */
static const uint8_t MT_GRAV[16] = {MI_PIANO * 8, 0, 0, MI_METAIS * 8, MI_ARCO * 8, MI_SOPRO * 8, 0, 0, 0, 0, 0, 0,
                                    MI_SOPRO * 8 + 2, MI_SOPRO * 8 + 3, MI_METAIS * 8 + 4, MI_ARCO * 8};
MT_FN uint32_t mt_qual(int32_t *q)
{
    const track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, i, b = som_banco((uint32_t)(t - trk));
    *q = t->p[P_E0];
    if (eng == 8u || (eng == 5u && (user_of(t) < UP_SLOTS || t->preset != 4u)))           /* (a HARMONICA não é voz) */
        return eng != 8u ? MI_VOZ : MI_NUVEM;
    if (b < NBANK && BANK[b].kind == BK_BASS)                       /* os baixos: a tela do motor (escolha dele, 17/12) */
        return eng < ENGI_PIANO ? MI_NADA : MI_BAIXO;
    if (eng >= ENGI_PIANO)
        return MI_PIANO + eng - ENGI_PIANO;
    if (eng == 4u) {
        i = MT_GRAV[*q & 15];
        *q = (int32_t)(i & 7u);
        return i >> 3;
    }
    if (b >= NBANK || (eng == ENGI_FM6 && ENGINES[eng]->presets[t->preset].e[7] != t->p[P_E7]))     /* outro SOM do FM DE 6 (página 2): já é outro instrumento */
        return MI_NADA;
    *q = BANK[b].tela & 7;
    return BANK[b].tela >> 3;
}
/* (0.5, etapa 3b) a areia na HOME 2: o motor FÍSICO com OBJETO de placa ou de pele (MODAL, MEMB) que soa mais de meio segundo (ABAFA alto; a
 * pele soa mais). São os 11 sons aprovados: BELL TREE, CHIMES, BIG BELL, VIBRA BAR, STEEL PAN, BOWED MTL, GLASS BOWL, TIMPANI, TABLA, HAND DRUM, CONGA */
static int mt_areia(void)
{
    const int16_t *p = TSEL->p;
    return TSEL->eng_req == ENGI_PHYS && !(p[P_E0] & 1) && p[P_E0 + 3] + 8 * p[P_E0] >= 64;
}
#include "desenhos12c.c"
/* o desenho do som da faixa. home: só quando ele é de um instrumento (ou o órgão); devolve 0 sem desenhar, senão a tela + 1 */
MT_FN uint32_t mt_inst(int home)
{
    static void (*const MOTOR[12])(void) = {mt_analog, mt_digital, mt_fase, mt_lofi, mt_gravacao, 0, mt_trio, 0, 0, mt_fm6, mt_fisico, 0};
    uint32_t e = TSEL->eng_req % NENGINES, tela;
    int32_t q;
    ce_som();
    mt_le();
#if D12_BAIXO
    if (som_grupo((uint32_t)(TSOM - trk)) == BK_BASS) {         /* todo baixo: o LENÇOL. Na HOME 2 quem desenha é es_grupo() */
        if (!home)
            d12_baixo(94);
        return home ? 0 : MI_BAIXO + 1u;
    }
#endif
    tela = mt_qual(&q);
    if (tela != MI_NADA && tela < MI_SINO && e < ENGI_PIANO)                    /* o instrumento tocado por outro motor: o KNOB 1 da VCO no lugar do E0 dele */
        mt.e[0] = mt.e[mt.k1], mt.e[4] = tela == MI_SOPRO ? mt.e[0] : mt.e[4];
    if (tela >= MI_DN) {
        dn_som(tela - MI_DN + (tela == MI_SINO ? (uint32_t)q : 0u), home);
        return 0xFFu;
    }
    if (home && tela == MI_NADA && mt_areia()) {
        mt_fisico();
        return MI_BAIXO + 2u;
    }
    if (home && (tela == MI_BAIXO || (tela == MI_NADA && e != 7u)))
        return 0;
    switch (tela) {
    case MI_PIANO: mt_piano(); break;
    case MI_CORDAS: mt_cordas(q); break;
    case MI_SANFONA: mt_sanfona(); break;
    case MI_SOPRO: mt_sopro(q, 92, 256, mt.alta); break;
    case MI_METAIS: mt_metais(q & 3, e == ENGI_METAIS ? mt.p[P_E1] : q & 4 ? 0 : 2); break;
    case MI_ORGAO: mt_orgao(1); break;
    case MI_ARCO: mt_arco(); break;
    case MI_BAIXO: es_grupo(BK_BASS, 94); break;       /* (os dois baixos dos motores novos) */
    default:
        if (e == 7u)
            mt_orgao(0);
        else if (e == ENGI_NOISE)
            dn_som(MI_CHIADO - MI_DN, 0);
        else if (e == 5u)
            es_grupo(BK_WIND, 92);
        else if (e < 12u)
            MOTOR[e]();
        else
            ce_colunas();
    }
    return tela == MI_METAIS && (e != ENGI_METAIS || mt.p[P_E1]) && !(q & 4) ? MI_BAIXO + 1u : tela + 1u;
}
UI_SMALL static void ce_motor(void) { mt_inst(0); }
#ifdef CHUVA_EMU
static uint8_t emu_sem_desenho;                         /* (só no emulador: a HOME 2 sem o desenho, para o teste achar o que é texto) */
#endif
/* 0.5: a HOME 2 mostra o mesmo desenho da tela VCO quando o som é de um instrumento. Sem acender em azul com os knobs (ali eles são FILTRO,
 * SALA, FAVORITO e VOLUME), descido o que cada tela pede e cortado nas linhas 32 a 176 (o til de GRAVAÇÕES e de ÓRGÃO começa na 178; o
 * violoncelo, que é aberto embaixo, na 172): o título, a nota, o lugar na lista e o nome do som ficam com o lugar deles. A areia vai da moldura de
 * cima à de baixo, sem a onda. 0: nem instrumento nem areia (a HOME 2 põe o desenho do grupo) */
MT_FN uint32_t mt_home2(void)
{
    static const uint8_t DESCE[MI_BAIXO + 2] = {15, 15, 10, 11, 26, 8, 15, 8, 15, 25};   /* por tela (MI_*): o órgão é a 0; as últimas, os metais em naipe e a areia */
    int32_t mx = ce.mexe;
    uint32_t r, d, fim;
#ifdef CHUVA_EMU
    if (emu_sem_desenho)
        return 1;
#endif
    ce.mexe = -1;
    r = mt_inst(1);
    ce.mexe = mx;
    if (!r || r == 0xFFu)
        return r;
    d = DESCE[r - 1u];
    fim = r == MI_ARCO + 1u ? 173u : 177u;
    if (r == MI_BAIXO + 2u)
        d += split_vale ? 3u : 0u, fim = 142u + d;              /* (dividida: abaixo do nome do outro lado) */
    if (d)
        tl_copia(178u, d, 165u - d);                            /* de baixo para cima: desce d linhas */
    tl_apaga((d > 18u ? 14u + d : 32u), fim);                   /* (e o que ficou no lugar antigo, acima do desenho descido) */
    return 1;
}
