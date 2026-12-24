/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, estudo (não é firmware pronto). Usa as peças do SLOOP 2.8.5 / Felucca (dsp.c; px_* de phys_dsp.c, MIT). */
/* SOPRO: flauta, pífano, sax, clarinete. Um tubo que se sustenta sozinho: a onda vai e volta no tubo (linha de atraso de
 * meia volta, com o sinal trocado), perde agudo na ponta (passa-baixas), e na boca o sopro a empurra de novo por uma curva
 * que satura (o sopro no bisel ou a palheta). Assim a nota nasce, cresce e treme por conta própria.
 *   SOPR  a força do ar: mais ar, curva mais funda, mais harmônicos. AR: o chiado, dentro e fora do tubo
 *   BOCA  os harmônicos pares, que a meia volta não dá: o quadrado da onda (flauta) e a onda vezes ela mesma pouco menos
 *         de um quarto de volta antes (sax, a família do tubo em cone). Sem isso soa oco: é o clarinete
 *   TUBO  o quanto a ponta do tubo perde de agudo
 *   CUSP  a cuspida: nos primeiros ~40 ms o ar entra todo de uma vez, chia fora e dentro do tubo, sopra um harmônico acima e só
 *         depois a nota assenta, subindo uns cents. Sem isso a flauta parece um apito de computador
 * O atraso desconta o que os dois filtros da volta atrasam, com a medida de cada instrumento (klp, khp). Sax e clarinete:
 * mais duas ressonâncias (a campana). */
#ifndef AC_DIV
#define AC_DIV                                    /* o FM-1 divide 64 por 32 bits: sempre por aqui (64 por 64 não existe nele) */
static __attribute__((noinline)) uint64_t ac_div(uint64_t a, uint32_t b) { return a / b; }
static int32_t ac_sdiv(int64_t a, uint32_t b) { return a < 0 ? -(int32_t)ac_div((uint64_t)-a, b) : (int32_t)ac_div((uint64_t)a, b); }
#endif
#define SO_LINE 512u
#define SO_POLY 4u
typedef struct {
    int16_t line[SO_LINE];
    uint32_t inc;
    int32_t x1, y1, lp, dc, dc2, nst, nl, b[2][2], g;
    int16_t eta, n;
    uint16_t w, lpk;
    uint8_t mod, e3;
    int32_t cusp, np;
} so_voz_t;
typedef struct { so_voz_t v[SO_POLY]; } so_part_t;
static so_part_t *so_of(const track_t *t) { return (so_part_t *)eng_arena_of(t, ENGI_SOPRO); }
static const char *const N_SO_INST[] = {"FLAUT", "PIFAN", "SAX", "CLARI"};
typedef struct {
    uint16_t g0, g1;                              /* ganho na boca, Q12: sem sopro e o que o sopro soma */
    uint16_t lp;                                  /* passa-baixas da ponta: passos por amostra, Q16, em TUBO 64 */
    uint16_t sai;                                 /* volume, Q12 */
    uint8_t macio;                                /* quanto a saída vem de depois do passa-baixas, Q6 */
    uint8_t par, cone;                            /* os dois harmônicos pares, Q6, em BOCA 64 */
    uint8_t ar, chia;                             /* chiado dentro e fora */
    uint8_t campana;                              /* nível das ressonâncias, Q7 */
    uint8_t klp, khp;                             /* quanto do atraso dos filtros descontar, Q6 */
} so_inst_t;
static const so_inst_t SO_INST[4] = {
    {6700, 500, 19000, 4400, 64, 120, 0, 6, 18, 0, 62, 19}, {7200, 1700, 32000, 4000, 56, 76, 0, 10, 18, 0, 57, 19},
    {9000, 8000, 34000, 2900, 20, 70, 44, 5, 9, 100, 48, 10}, {7400, 4600, 26000, 3400, 24, 3, 0, 4, 6, 30, 52, 19}};

POR_NOTA static void so_coef(so_voz_t *V, const int16_t *p, uint32_t inc)
{
    const so_inst_t *I = &SO_INST[V->mod & 3u];
    uint32_t per = (uint32_t)ac_div((uint64_t)1 << 48, inc), hz16 = (uint32_t)(((uint64_t)inc * 44100u) >> 28), pq, d, k;
    int32_t sn, cs, av, at;
    k = (uint32_t)(I->lp + (p[P_E3] - 64) * 260);
    k = k * 3u / 4u + (uint32_t)(((uint64_t)k * hz16) >> 15);                /* o tubo curto (agudo) brilha até mais alto */
    k = k > 60000u ? 60000u : k < 6000u ? 6000u : k;
    V->inc = inc;
    V->e3 = (uint8_t)p[P_E3];
    V->lpk = (uint16_t)k;
    pq = 65536u - k;
    sn = px_m(px_sin(inc) >> 14, (int32_t)pq, 16);
    cs = 65536 - px_m(px_sin(inc + 0x40000000u) >> 14, (int32_t)pq, 16);
    at = (int32_t)((px_atan2t(sn << 13, cs << 13) * per) >> 32);                           /* o atraso do passa-baixas */
    av = (int32_t)(ac_div((uint64_t)per * 18252u, hz16) >> 10);                                 /* o adianto do corta-contínua (7,02 Hz) */
    d = (per >> 1) - (uint32_t)((at >> 6) * I->klp) + (uint32_t)((av >> 6) * I->khp) - 19661u;
    if ((d >> 16) > SO_LINE - 3u)
        d = (SO_LINE - 3u) << 16;
    V->n = (int16_t)(d >> 16);
    d = (d & 0xFFFFu) + 19661u;
    V->eta = (int16_t)ac_sdiv((65536 - (int32_t)d) * 32767LL, 65536u + d);
}

POR_NOTA static void so_note_on(track_t *t, voice_t *v)
{
    so_part_t *P = so_of(t);
    uint32_t i = (uint32_t)(v - t->v), j, inc = pitch_inc((uint32_t)clamp(v->pitch16, 0, 2047));
    so_voz_t *V;
    if (!P || i >= SO_POLY)
        return;
    V = &P->v[i];
    V->mod = (uint8_t)(t->p[P_E0] & 3);
    so_coef(V, t->p, inc);
    if (!v->env && !v->env_out) {                                                          /* a primeira volta já nasce na nota certa */
        V->x1 = V->y1 = V->lp = V->dc = V->dc2 = 0;
        V->g = 6800;                                                                       /* perto do ponto em que o tubo já se sustenta */
        V->b[0][0] = V->b[0][1] = V->b[1][0] = V->b[1][1] = 0;
        for (j = 0; j < SO_LINE; j++)
            V->line[j] = (int16_t)(SINE[((uint32_t)(j - V->w) * inc) >> 22] >> (2u + ((uint32_t)t->p[P_E5] >> 5)));   /* com CUSP, nasce mais baixinha */
    }
    V->cusp = t->p[P_E5] * (70 + v->vel) * (v->env || v->env_out ? 1 : 2);                     /* ligada à anterior: só meia */
    if (!V->nst)
        V->nst = 0x5BD1E99 + (int32_t)i * 7919;
}

static void so_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    so_part_t *P = so_of(t);
    const int16_t *p = t->p;
    uint32_t i, vi = (uint32_t)(v - t->v), q, dl, tap;
    int32_t y[CTL], x1, y1, lp, dc, d2, nl, g, dg, par, cone, ar, fora, alvo;
    const so_inst_t *I;
    so_voz_t *V;
    if (!P || vi >= SO_POLY)
        return;
    V = &P->v[vi];
    I = &SO_INST[V->mod & 3u];
    if (n > CTL)
        n = CTL;
    V->cusp -= (V->cusp >> 5) + (V->cusp > 0);                                                /* ~23 ms */
    if (V->inc != m->inc || V->e3 != (uint8_t)p[P_E3])
        so_coef(V, p, m->inc);
    alvo = I->g0 + ((I->g1 * (p[P_E1] + (v->vel >> 1))) >> 6) + (m->cutoff >> 3);
    g = V->g;
    dg = (alvo - g) / (int32_t)CTL;
    if (!dg)
        dg = alvo > g ? 1 : 0;
    dg = dg > 12 ? 12 : dg;                                                               /* o ar enche em ~10 ms */
    par = (I->par * p[P_E4]) >> 6;
    cone = (I->cone * p[P_E4]) >> 6;
    q = (uint32_t)V->cusp;
    ar = I->ar * p[P_E2] + (int32_t)(q >> 4);
    fora = I->chia * p[P_E2] + (int32_t)(q >> 1);
    par += (int32_t)(q >> 8);
    x1 = V->x1, y1 = V->y1, lp = V->lp, dc = V->dc, d2 = V->dc2, nl = V->nl, q = V->w, dl = (uint32_t)V->n, tap = dl * 3u / 8u;
    for (i = 0; i < n; i++, q++) {
        int32_t x = V->line[(q - dl) & (SO_LINE - 1u)], a, z, nz = (int32_t)noise32(&V->nst) >> 17;
        a = x1 + (((x - y1) * V->eta) >> 15);
        x1 = x, y1 = a;
        lp += ((a - lp) * (V->lpk >> 1)) >> 15;
        nl += (nz - nl) >> 2;
        z = softclip(((-lp * (g >> 2)) >> 10) + ((nl * ar) >> 13));                        /* a boca */
        dc += z - (dc >> 10);
        z -= dc >> 10;
        z = clamp((z * 5) >> 3, -32000, 32000);
        V->line[q & (SO_LINE - 1u)] = (int16_t)z;
        z += ((-lp - z) * I->macio) >> 6;
        a = (((z * z) >> 15) * par + ((z * V->line[(q - tap) & (SO_LINE - 1u)]) >> 15) * cone) >> 5;   /* os pares */
        d2 += a - (d2 >> 7);
        V->np += (nz - V->np) >> 1;                                                        /* o chiado de fora: sem o grave e sem o extremo agudo */
        y[i] = z + a - (d2 >> 7) + (((V->np - nl) * fora) >> 13);
        g += dg;
    }
    V->x1 = x1, V->y1 = y1, V->lp = lp, V->dc = dc, V->dc2 = d2, V->nl = nl, V->w = (uint16_t)(q & (SO_LINE - 1u)), V->g = g;
    if (I->campana) {
        static const int32_t C[2][3] = {{528093635, 261390381, 565239}, {512059419, 254923372, 2807432}};   /* ~560 e 1450 Hz */
        for (q = 0; q < 2u; q++) {
            int32_t a = V->b[q][0], b = V->b[q][1], z, gg = (C[q][2] >> 7) * I->campana;
            for (i = 0; i < n; i++) {
                z = px_m(C[q][0], a, 28) - px_m(C[q][1], b, 28) + px_m(y[i], gg, 20);
                b = a, a = z;
                y[i] += z >> 8;
            }
            V->b[q][0] = a, V->b[q][1] = b;
        }
    }
    for (i = 0; i < n; i++)
        out[i] += voice_amp(soft_knee((y[i] * I->sai) >> 12, 24000), m, i) << 1;
}

static const preset_t SOPRO_PRESETS[] = {
    /* nome, {INST, SOPR, AR, TUBO, BOCA, -, -, -}, {A D S R}; o vibrato é o LFO da faixa, que entra devagar */
    {"FLAUTA", {0, 44, 100, 64, 96, 70, 0, 0}, {40, 90, 118, 58}, 0, 0, FX(0, 0, 0, 30), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 98, P_LFADE + 1, 60)},
    {"PIFANO", {1, 70, 70, 64, 64, 100, 0, 0}, {32, 90, 120, 54}, 0, 0, FX(0, 0, 0, 24), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 98, P_LFADE + 1, 50)},
    /* (0.2) SAX e CLARINETE: valores procurados contra a gravação livre de cada um (ajusta.mjs): de 10,9 para 8,6 dB e de 13,3 para 8,7 de diferença */
    {"SAX", {2, 8, 60, 8, 18, 8, 0, 0}, {58, 90, 118, 56}, 0, 0, FX(0, 0, 0, 26), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 98, P_LFADE + 1, 66)},
    {"CLARINETE", {3, 16, 120, 8, 120, 10, 0, 0}, {58, 90, 120, 58}, 0, 0, FX(0, 0, 0, 26)},
    {"QUENA", {0, 84, 110, 84, 90, 110, 0, 0}, {40, 90, 120, 60}, 0, 0, FX(0, 0, 0, 34), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 100, P_LFADE + 1, 56)},
};
static const engine_t ENG_SOPRO = {
    .name = "SOPRO", .page_title = {"TUBO", "BOCA"},
    .edit = {{"INST", F_ENUM, 0, 3, 0, N_SO_INST, 0}, {"SOPR", F_PCT, 0, 127, 64, 0, 0}, {"AR", F_PCT, 0, 127, 64, 0, 0}, {"TUBO", F_PCT, 0, 127, 64, 0, 0},
             {"BOCA", F_PCT, 0, 127, 64, 0, 0}, {"CUSP", F_PCT, 0, 127, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = SOPRO_PRESETS, .npresets = NELEM(SOPRO_PRESETS), .note_on = so_note_on, .render = so_render,
    .fil_page = -1, .color = 0x07FF, .macro = {P_E1, P_E2, P_E3, P_E4}, .poly = SO_POLY,
};
