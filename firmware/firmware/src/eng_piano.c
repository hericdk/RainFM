/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, estudo (não é firmware pronto). Usa as peças do SLOOP 2.8.5 / Felucca (dsp.c; px_* de phys_dsp.c, MIT). */
/* PIANO: corda e martelo por modos, sem gravação. Cada parcial da corda é um seno que decai sozinho:
 *   afinação   f_n = n f0 sqrt(1 + B n^2): a corda dura de aço (B por oitava, valores usuais de piano de cauda)
 *   martelo    bate a ~1/8 da corda: sin(pi n beta); mole ou rápido muda o peso dos agudos (HAMR e a força)
 *   decaimento dois estágios (som imediato e o que fica), mais rápido nos agudos; as cordas do trio batem de leve
 *   tampo      três modos graves curtos e um sopro de ruído na batida (KNOK); corta os graves que o tampo não solta (BODY)
 * 16 parciais soltos; do 17 ao 48 em dois grupos (uma tabela cada, montada na memória dos motores quando o motor entra).
 * Custo por amostra e voz: 1 multiplicação por parcial vivo, 2 nos dois primeiros e nos grupos. Parcial que sumiu sai da conta. */
#ifndef AC_DIV
#define AC_DIV                                    /* o FM-1 divide 64 por 32 bits: sempre por aqui (64 por 64 não existe nele) */
static __attribute__((noinline)) uint64_t ac_div(uint64_t a, uint32_t b) { return a / b; }
static int32_t ac_sdiv(int64_t a, uint32_t b) { return a < 0 ? -(int32_t)ac_div((uint64_t)-a, b) : (int32_t)ac_div((uint64_t)a, b); }
#endif
#define PN_SOLO 16u
#define PN_N 21u                                  /* + 2 grupos + 3 do tampo */
#define PN_POLY 6u
#define PN_LT 512u
typedef struct { uint32_t ph, r; int32_t a, b, cur; uint16_t ka, kb; } pn_osc_t;       /* r: razão Q20 (tampo: incremento) */
typedef struct { pn_osc_t o[PN_N]; uint32_t t; int32_t nz, nl, nst; } pn_voz_t;
typedef struct { pn_voz_t v[PN_POLY]; int16_t g[2][PN_LT]; uint32_t feito; } pn_part_t;
static pn_part_t *pn_of(const track_t *t) { return (pn_part_t *)eng_arena_of(t, ENGI_PIANO); }

/* por oitava, de dó1 a dó8: B (Q24), o decaimento do fundamental (dB/s) e a queda dos agudos (oitavas por Hz, Q16; tirada da
 * comparação com o piano gravado do SLOOP, que é CC0: só os níveis dos parciais, nenhum som) */
static const uint32_t PN_B[8] = {4200, 2700, 3000, 6700, 20000, 64000, 200000, 420000};
static const uint8_t PN_D[8] = {5, 6, 8, 11, 18, 34, 64, 110};
static const uint8_t PN_A[8] = {240, 185, 135, 98, 66, 50, 46, 46};
static uint32_t pn_tab(uint32_t a, uint32_t b, uint32_t fr) { return a + (uint32_t)(((int32_t)(b - a) * (int32_t)fr) / 192); }

/* as duas tabelas de grupo: parciais 17..28 e 29..48, um por bloco */
POR_NOTA static void pn_block(track_t *t)
{
    pn_part_t *P = pn_of(t);
    uint32_t h, g, i, ph = 0, st;
    if (!P || P->feito >= 32u)
        return;
    h = 17u + P->feito++;
    g = h > 28u;
    st = h << 23;
    for (i = 0, ph = h * h * 0x2F1A3C57u; i < PN_LT; i++, ph += st)                     /* fases espalhadas */
        P->g[g][i] = (int16_t)(P->g[g][i] + (SINE[ph >> 22] * (g ? 5200 - (int32_t)(h - 29u) * 170 : 7200 - (int32_t)(h - 17u) * 330) >> 15));
}

POR_NOTA static void pn_note_on(track_t *t, voice_t *v)
{
    pn_part_t *P = pn_of(t);
    const int16_t *p = t->p;
    uint32_t i = (uint32_t)(v - t->v), k, pos, oc, fr, B, d0, s1, dec, novo = !v->env && !v->env_out;
    int32_t slope, hz0, tot = 0, beta;
    pn_voz_t *V;
    if (!P || i >= PN_POLY)
        return;
    V = &P->v[i];
    pos = (uint32_t)clamp(v->pitch16 - 24 * 16, 0, 7 * 192 - 1);
    oc = pos / 192u;
    fr = pos % 192u;
    B = (uint32_t)(((uint64_t)pn_tab(PN_B[oc], PN_B[oc + 1u], fr) * px_exp2((p[P_E3] - 64) * 2048)) >> 16);
    d0 = pn_tab(PN_D[oc] * 256u, PN_D[oc + 1u] * 256u, fr);                              /* dB/s Q8 */
    dec = px_exp2((64 - p[P_E2]) * 2048);
    hz0 = (int32_t)(((uint64_t)pitch_inc((uint32_t)clamp(v->pitch16, 0, 2047)) * 44100u) >> 32);
    slope = (int32_t)((pn_tab(PN_A[oc], PN_A[oc + 1u], fr) * (int64_t)px_exp2((64 - p[P_E0]) * 1500 + (92 - v->vel) * 1300)) >> 16);
    beta = 6000 + p[P_E1] * 170;                                                         /* Q16 do comprimento da corda: ~1/8 em 64 */
    s1 = px_isqrt64(((uint64_t)(1u << 24) + B) << 24);
    for (k = 0; k < PN_SOLO + 2u; k++) {
        pn_osc_t *o = &V->o[k];
        uint32_t n = k < PN_SOLO ? k + 1u : k == PN_SOLO ? 22u : 37u, sn = px_isqrt64(((uint64_t)(1u << 24) + (uint64_t)B * n * n) << 24);
        uint32_t rat = (uint32_t)ac_div((uint64_t)sn << 20, s1);                            /* o estiramento, Q20 */
        int64_t hz;
        int32_t L, A;
        uint32_t D;
        o->r = k < PN_SOLO ? n * rat : rat;
        hz = ((int64_t)hz0 * n * rat) >> 20;
        o->a = o->b = 0;
        if (novo)
            o->ph = 0, o->cur = 0;
        if (hz > 12000 || (k >= PN_SOLO && (hz * 5) / 4 > 12000))
            continue;
        L = (int32_t)(-(hz - hz0) * slope >> 2) * 4;
        if (L < -11 * 65536)
            continue;
        A = (int32_t)(((uint64_t)px_exp2(L) * px_isqrt64(ac_div((uint64_t)1 << 32, n))) >> 16);  /* e 1 / raiz(n): Q16 */
        if (k < PN_SOLO) {                                                                /* o ponto da batida */
            int32_t c = px_sin((uint32_t)(n * (uint32_t)beta) << 14) >> 14;
            c += c < 0 ? -5200 : 5200;                                                    /* o martelo tem largura: nenhum parcial some de todo */
            A = px_m(A, c, 16);
        }
        {                                                                                 /* o tampo solta pouco abaixo de ~80 Hz */
            int32_t fc = 40 + (127 - p[P_E6]);
            A = ac_sdiv((int64_t)A * hz * hz, (uint32_t)(hz * hz + fc * fc));
        }
        tot += A < 0 ? -A : A;
        D = (uint32_t)((((uint64_t)d0 + (uint64_t)hz * 3u / 2u) * dec) >> 16);              /* + 0,006 dB/s por Hz */
        o->a = A;
        D = D > 60000u ? 60000u : D;
        o->ka = (uint16_t)(1u + ((D * 5600u) >> 17));                                     /* 2 D: 5,475 Q16 por dB/s e bloco */
        o->kb = (uint16_t)(1u + ((D * 5600u) >> 19));                                     /* D / 2 */
    }
    tot = 9000 + tot;                                                                     /* volume parecido em todo o teclado */
    for (k = 0; k < PN_SOLO + 2u; k++) {
        int32_t A = ac_sdiv((int64_t)V->o[k].a << 24, (uint32_t)tot);
        V->o[k].a = A * 9 / 16;
        V->o[k].b = A * 3 / 16;
    }
    for (k = 0; k < 3u; k++) {                                                            /* os modos do tampo, na batida */
        static const uint16_t HZ[3] = {88, 171, 318};
        pn_osc_t *o = &V->o[PN_SOLO + 2u + k];
        o->r = HZ[k] * 97391u;
        o->a = p[P_E5] * (14000 - (int32_t)k * 2600);
        o->b = 0;
        o->ka = (uint16_t)(1500u + 700u * k);
        o->kb = 0;
        if (novo)
            o->ph = 0, o->cur = 0;
    }
    V->t = 0;
    V->nz = p[P_E5] * 26;
    if (!V->nst)
        V->nst = 0x1234567 + (int32_t)i * 7919;
}

/* quatro parciais juntos; o volume de cada um anda de 8 em 8 amostras */
typedef struct { uint32_t ph[4], inc[4], n; int32_t c[4], d[4]; } pn_fila_t;
static __attribute__((noinline)) void pn_quatro(pn_fila_t *F, int32_t *s, uint32_t n)
{
    uint32_t a = F->ph[0], b = F->ph[1], c = F->ph[2], d = F->ph[3], ia = F->inc[0], ib = F->inc[1], ic = F->inc[2], id = F->inc[3], i, j;
    for (i = 0; i < n; i += 8u) {
        int32_t A = F->c[0] >> 10, B = F->c[1] >> 10, C = F->c[2] >> 10, D = F->c[3] >> 10;
        for (j = 0; j < 8u; j++, a += ia, b += ib, c += ic, d += id)
            s[i + j] += (SINE[a >> 22] * A + SINE[b >> 22] * B + SINE[c >> 22] * C + SINE[d >> 22] * D) >> 3;
        F->c[0] += F->d[0], F->c[1] += F->d[1], F->c[2] += F->d[2], F->c[3] += F->d[3];
    }
    F->n = 0;
}

static void pn_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    pn_part_t *P = pn_of(t);
    uint32_t i, k, vi = (uint32_t)(v - t->v);
    int32_t s[CTL], beat = t->p[P_E4];
    pn_fila_t F;
    pn_voz_t *V;
    if (!P || vi >= PN_POLY)
        return;
    V = &P->v[vi];
    if (n > CTL)
        n = CTL;
    F.n = 0;
    for (i = 0; i < n; i++)
        s[i] = 0;
    for (k = 0; k < PN_N; k++) {                                                          /* os simples vão de quatro em quatro (menos idas à memória) */
        pn_osc_t *o = &V->o[k];
        uint32_t ph = o->ph, inc;
        int32_t alvo = o->a + o->b, c = o->cur, d;
        if (alvo < 0 ? alvo > -700 : alvo < 700) {                                        /* sumiu (-87 dB): fora da conta */
            if (!c)
                continue;
            alvo = 0, o->a = o->b = 0;
        } else if (beat && k < PN_SOLO) {                                                 /* as cordas do trio batem: só no som que fica */
            uint32_t bp = V->t * (uint32_t)(beat * 22) * (k + 2u) + k * 0x9E3779B9u;
            alvo += px_m(o->b, SINE[bp >> 22] * 22, 20);
        }
        inc = k < PN_SOLO + 2u ? (uint32_t)(((uint64_t)m->inc * o->r) >> 20) : o->r;
        d = (alvo - c) / (int32_t)CTL;
        if (k < 2u) {
            for (i = 0; i < n; i++, ph += inc, c += d)
                s[i] += (sine_i(ph) * (c >> 9)) >> 4;
        } else if (k < PN_SOLO || k >= PN_SOLO + 2u) {
            uint32_t q = F.n++;
            F.ph[q] = ph, F.inc[q] = inc, F.c[q] = c, F.d[q] = d * 8;
            c += d * (int32_t)n;
            if (F.n == 4u)
                pn_quatro(&F, s, n);
            ph += inc * n;
        } else {
            const int16_t *g = P->g[k - PN_SOLO];
            for (i = 0; i < n; i++, ph += inc, c += d) {
                uint32_t j = ph >> 23;
                int32_t a = g[j];
                a += ((g[(j + 1u) & (PN_LT - 1u)] - a) * (int32_t)((ph >> 8) & 0x7FFFu)) >> 15;
                s[i] += (a * (c >> 9)) >> 4;
            }
        }
        o->ph = ph;
        o->cur = alvo ? c : 0;
        o->a -= px_m(o->a, o->ka, 16);
        o->b -= px_m(o->b, o->kb, 16);
    }
    if (F.n) {
        while (F.n < 4u)
            F.ph[F.n] = F.inc[F.n] = 0, F.c[F.n] = F.d[F.n] = 0, F.n++;
        pn_quatro(&F, s, n);
    }
    V->t++;
    if (V->nz > 8) {                                                                      /* o feltro e a tecla: ~30 ms de ruído abafado */
        int32_t z = V->nz, l = V->nl;
        for (i = 0; i < n; i++) {
            l += (((int32_t)noise32(&V->nst) >> 16) - l) >> 3;
            s[i] += l * z >> 2;
        }
        V->nl = l;
        V->nz -= (z >> 5) + 1;
    }
    for (i = 0; i < n; i++)
        out[i] += voice_amp(soft_knee(s[i] >> 10, 26000), m, i) << 1;
}

static const preset_t PIANO_PRESETS[] = {
    /* nome, {HAMR, STRK, DECY, INHR, BEAT, KNOK, BODY, -}, {A D S R} */
    {"PIANO", {64, 64, 64, 64, 50, 50, 84, 0}, {0, 100, 127, 56}, 0, 0, FX(0, 0, 0, 24)},
    {"FELT PNO", {22, 64, 58, 64, 60, 90, 100, 0}, {2, 100, 127, 54}, 0, 0, FX(0, 0, 0, 36)},
    {"HONKYTONK", {88, 48, 60, 64, 127, 40, 70, 0}, {0, 100, 127, 46}, 0, 0, FX(0, 40, 0, 18)},
    {"TUMBAO", {90, 44, 50, 64, 64, 80, 64, 0}, {0, 100, 127, 46}, 0, 0, FX(0, 0, 0, 16)},   /* o montuno de salsa: martelo duro, nota curta */
};
static const engine_t ENG_PIANO = {
    .name = "PIANO", .page_title = {"STRG", "BODY"},
    .edit = {{"HAMR", F_PCT, 0, 127, 64, 0, 0}, {"STRK", F_PCT, 0, 127, 64, 0, 0}, {"DECY", F_PCT, 0, 127, 64, 0, 0}, {"INHR", F_PCT, 0, 127, 64, 0, 0},
             {"BEAT", F_PCT, 0, 127, 50, 0, 0}, {"KNOK", F_PCT, 0, 127, 50, 0, 0}, {"BODY", F_PCT, 0, 127, 84, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = PIANO_PRESETS, .npresets = NELEM(PIANO_PRESETS), .note_on = pn_note_on, .render = pn_render, .block = pn_block,
    .fil_page = -1, .color = 0xEF5D, .macro = {P_E0, P_E2, P_E4, P_E5}, .poly = PN_POLY,
};
