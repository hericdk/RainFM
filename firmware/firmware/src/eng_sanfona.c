/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, estudo (não é firmware pronto). Usa as peças do SLOOP 2.8.5 / Felucca (dsp.c; px_* de phys_dsp.c, MIT). */
/* SANFONA: palhetas livres com fole.
 *   palheta  a lâmina abre e fecha a fresta uma vez por ciclo: pulsos de ar ricos em harmônicos. A onda é montada harmônico por
 *            harmônico em três tabelas (40, 16 e 6 harmônicos, para não serrilhar no agudo), na memória dos motores
 *   REG      o registro: quais palhetas soam (grave uma oitava abaixo, média, médias desafinadas, aguda uma oitava acima)
 *   MUSET    a desafinação das médias, em batidas por segundo quase iguais no teclado todo, como afina o afinador
 *   FOLE     o ar chega devagar e cede um pouco quando há mais notas; a palheta grave demora mais para falar;
 *            mais ar = mais brilho e a nota desce um fio
 *   CAIXA    a madeira: um passa-baixas e duas ressonâncias largas. AR: o sopro. TECL: o estalo do botão */
#define SF_POLY 8u
#define SF_LT 512u
typedef struct { uint32_t ph[3]; int32_t a[3], cur[3]; int32_t lp, b[2][2], nst, nl, tec; } sf_voz_t;
typedef struct { sf_voz_t v[SF_POLY]; int16_t w[3][SF_LT]; uint32_t feito; int32_t fole, sop; } sf_part_t;
static sf_part_t *sf_of(const track_t *t) { return (sf_part_t *)eng_arena_of(t, ENGI_SANFONA); }
static const char *const N_SF_REG[] = {"MUSET", "CHEIO", "MEDIA", "GRAVE", "AGUDA", "DUPLA", "BAIXO"};
/* por registro: três palhetas {oitava, desafinação -1 / 0 / 1, nível Q7 (0: calada)} */
static const int8_t SF_REG[7][3][3] = {
    {{0, 0, 100}, {0, 1, 84}, {0, -1, 72}}, {{0, 0, 96}, {-1, 0, 88}, {1, 0, 46}}, {{0, 0, 127}, {0, 0, 0}, {0, 0, 0}},
    {{-1, 0, 120}, {0, 0, 50}, {0, 0, 0}}, {{1, 0, 90}, {0, 0, 60}, {0, 0, 0}}, {{0, 0, 104}, {0, 1, 92}, {0, 0, 0}}, {{-1, 0, 118}, {0, 0, 92}, {1, 0, 44}}};
/* o nível de cada harmônico da palheta (Q15): pulso estreito, sem(pi h d) / (pi h d) com d ~ 0,17, mais um chão */
static int32_t sf_harm(uint32_t h)
{
    uint32_t x = (h * 5570u) << 16;                                                        /* h d / 2 em voltas, Q32 (d 0,17) */
    int32_t s = px_sin(x) >> 15, a = (int32_t)((s * 1873LL) / (int32_t)(h * 1000u));
    a = a < 0 ? -a : a;
    return a + 6000 / (int32_t)h;
}

POR_NOTA static void sf_block(track_t *t)                                                           /* um harmônico por bloco: ~45 ms no total; e o fole */
{
    sf_part_t *P = sf_of(t);
    uint32_t i, k, h, n = 0;
    int32_t alvo;
    if (!P)
        return;
    if (P->feito < 62u) {
        k = P->feito < 40u ? 0u : P->feito < 56u ? 1u : 2u;
        h = P->feito - (k == 0u ? 0u : k == 1u ? 40u : 56u) + 1u;
        {
            int32_t a = sf_harm(h) / 2;
            uint32_t ph = h * h * 0x1B873593u, st = h << 23;                               /* fases espalhadas: pico baixo */
            for (i = 0; i < SF_LT; i++, ph += st)
                P->w[k][i] = (int16_t)clamp(P->w[k][i] + ((SINE[ph >> 22] * a) >> 15), -32767, 32767);
        }
        P->feito++;
    }
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate;
    alvo = n ? 32767 - (int32_t)n * 900 : 27000;                                          /* (0.5: mais ataque. O fole descansa mais cheio e sobe no dobro) */
    P->fole += ((alvo - P->fole) * (180 - t->p[P_E2])) >> (n ? 12 : 15);
}

POR_NOTA static void sf_note_on(track_t *t, voice_t *v)
{
    sf_part_t *P = sf_of(t);
    uint32_t i = (uint32_t)(v - t->v), k;
    sf_voz_t *V;
    if (!P || i >= SF_POLY)
        return;
    V = &P->v[i];
    if (!v->env && !v->env_out)
        for (k = 0; k < 3u; k++)
            V->ph[k] = (uint32_t)v->age * 0x61C88647u * (k + 1u), V->a[k] = V->cur[k] = 0;
    V->tec = t->p[P_E6] * 80;
    if (!V->nst)
        V->nst = 0x4D595DF + (int32_t)i * 7919;
}

static void sf_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    sf_part_t *P = sf_of(t);
    const int16_t *p = t->p;
    uint32_t i, k, vi = (uint32_t)(v - t->v), hz;
    int32_t s[CTL], ar, cut, body = p[P_E5];
    sf_voz_t *V;
    if (!P || vi >= SF_POLY)
        return;
    V = &P->v[vi];
    if (n > CTL)
        n = CTL;
    hz = (uint32_t)(((uint64_t)m->inc * 44100u) >> 32) + 1u;
    ar = P->fole;
    for (i = 0; i < n; i++)
        s[i] = 0;
    for (k = 0; k < 3u; k++) {
        const int8_t *R = SF_REG[(uint32_t)p[P_E0] % 7u][k];
        uint32_t inc = m->inc, ph = V->ph[k], f;
        int32_t d, c = V->cur[k];
        const int16_t *w;
        if (!R[2] && !c)
            continue;
        inc = R[0] < 0 ? inc >> 1 : R[0] > 0 ? inc << 1 : inc;
        f = R[0] < 0 ? hz >> 1 : R[0] > 0 ? hz << 1 : hz;
        if (R[1])                                                                          /* MUSET: 0 .. 8 Hz, um pouco mais no agudo */
            inc += (uint32_t)(R[1] * p[P_E1] * (int32_t)(4200u + f * 4u));
        inc += (inc >> 12) * (uint32_t)((32000 - ar) >> 11);                               /* com pouco ar a palheta sobe uns cents */
        if (f > 3000u)                                                                     /* como na sanfona: a aguda acaba antes */
            continue;
        V->a[k] += (((R[2] * (ar >> 7)) - V->a[k]) * (int32_t)(f > 1200u ? 80u : 12u + 2u * (f / 35u))) >> 7;   /* a palheta começa a falar (0.5: no dobro) */
        d = (V->a[k] - c) / (int32_t)CTL;
        w = P->w[f < 370u ? 0 : f < 900u ? 1 : 2];
        for (i = 0; i < n; i++, ph += inc, c += d) {
            uint32_t j = ph >> 23;
            int32_t a = w[j];
            a += ((w[(j + 1u) & (SF_LT - 1u)] - a) * (int32_t)((ph >> 8) & 0x7FFFu)) >> 15;
            s[i] += (a * c) >> 15;
        }
        V->ph[k] = ph;
        V->cur[k] = c;
    }
    cut = clamp(5000 + p[P_E3] * 190 + (ar >> 3) + m->cutoff, 1500, 31000);                /* a madeira fecha o agudo */
    {
        static const int32_t C[2][3] = {{526962058, 260646605, 346096}, {508881082, 252534890, 2300000}};   /* ~ 620 Hz e 1500 Hz, largas */
        int32_t lp = V->lp, nl = V->nl, sopro = p[P_E4] * (ar >> 9), z;
        for (i = 0; i < n; i++) {
            int32_t x = s[i];
            if (sopro || V->tec) {
                nl += (((int32_t)noise32(&V->nst) >> 18) - nl) >> 2;
                x += (nl * (sopro + V->tec)) >> 14;
            }
            lp += ((x - lp) * cut) >> 15;
            s[i] = lp;
        }
        V->lp = lp, V->nl = nl;
        V->tec -= (V->tec >> 3) + (V->tec > 0);
        if (body)
            for (k = 0; k < 2u; k++) {
                int32_t a = V->b[k][0], b = V->b[k][1], g = (C[k][2] >> 6) * body;
                for (i = 0; i < n; i++) {
                    z = px_m(C[k][0], a, 28) - px_m(C[k][1], b, 28) + px_m(s[i], g, 20);
                    b = a, a = z;
                    s[i] += z >> 8;
                }
                V->b[k][0] = a, V->b[k][1] = b;
            }
    }
    for (i = 0; i < n; i++)
        out[i] += voice_amp(soft_knee(s[i], 24000), m, i) << 1;
}

static const preset_t SANFONA_PRESETS[] = {
    /* nome, {REG, MUSET, FOLE, CAIXA(tom), AR, CORPO, TECL, -}, {A D S R} */
    {"SANFONA", {0, 46, 60, 70, 24, 60, 50, 0}, {8, 100, 127, 50}, 0, 0, FX(0, 0, 0, 22)},
    {"SANF CHEIA", {1, 30, 60, 76, 24, 60, 50, 0}, {8, 100, 127, 50}, 0, 0, FX(0, 0, 0, 22)},
    {"BANDONEON", {1, 0, 80, 50, 24, 90, 60, 0}, {10, 100, 127, 50}, 0, 0, FX(0, 0, 0, 22)},
    {"ESCALETA", {2, 0, 40, 84, 40, 30, 30, 0}, {6, 100, 127, 48}, 0, 0, FX(0, 0, 0, 18)},
    {"SANF BAIXO", {6, 0, 20, 78, 16, 80, 110, 0}, {0, 84, 104, 42}, 0, 0, FX(0, 0, 0, 10)},   /* a mão esquerda: três palhetas em oitavas, botão que estala */
    {"ACORD CUMBIA", {0, 74, 44, 92, 30, 44, 70, 0}, {4, 100, 127, 46}, 0, 0, FX(0, 0, 0, 16)},   /* a diatônica de vallenato: mais batida, mais aberta */
};
static const engine_t ENG_SANFONA = {
    .name = "SANFON", .page_title = {"PALH", "FOLE"},
    .edit = {{"REG", F_ENUM, 0, 6, 0, N_SF_REG, 0}, {"MUST", F_PCT, 0, 127, 46, 0, 0}, {"FOLE", F_PCT, 0, 127, 60, 0, 0}, {"TONE", F_PCT, 0, 127, 70, 0, 0},
             {"AR", F_PCT, 0, 127, 24, 0, 0}, {"BODY", F_PCT, 0, 127, 60, 0, 0}, {"TECL", F_PCT, 0, 127, 50, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = SANFONA_PRESETS, .npresets = NELEM(SANFONA_PRESETS), .note_on = sf_note_on, .render = sf_render, .block = sf_block,
    .fil_page = -1, .color = 0xF9A6, .macro = {P_E0, P_E1, P_E2, P_E3}, .poly = SF_POLY,
};
