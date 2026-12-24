/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, estudo (não é firmware pronto). Usa as peças do SLOOP 2.8.5 / Felucca (dsp.c; px_* de phys_dsp.c, MIT). */
/* METAIS: trompete, trombone, sax e clarinete, sozinhos ou em naipe. A força de cada harmônico foi medida em notas gravadas
 * (metais_espectro.h: VCSL e VSCO 2 CE, CC0); o áudio delas não está aqui, só 24 números por nota.
 *   onda    para cada uma de três regiões do teclado, duas tabelas: tocado fraco (escuro) e forte (claro); soprar mais
 *           passa de uma para a outra, que é o que faz um metal soar como metal
 *   SECAO   um músico, dois, dois e um uma oitava abaixo, ou um com a oitava. Cada um com a sua afinação, atraso e balanço (HUMA)
 *   ATAQ    o começo: a nota nasce um pouco abaixo e sobe, com um estalo de ar e um brilho a mais
 *   QUEDA   ao soltar a tecla a nota escorrega para baixo (a "caída" dos metais de salsa)
 * As tabelas são montadas três harmônicos por bloco (~35 ms), quando o som é escolhido. */
#include "metais_espectro.h"
#ifndef AC_DIV
#define AC_DIV                                    /* o FM-1 divide 64 por 32 bits: sempre por aqui (64 por 64 não existe nele) */
static __attribute__((noinline)) uint64_t ac_div(uint64_t a, uint32_t b) { return a / b; }
static int32_t ac_sdiv(int64_t a, uint32_t b) { return a < 0 ? -(int32_t)ac_div((uint64_t)-a, b) : (int32_t)ac_div((uint64_t)a, b); }
#endif
#define MT_POLY 5u
#define MT_LT 512u
#define MT_GENTE 3u
typedef struct { uint32_t ph[MT_GENTE], vb[MT_GENTE], espera[MT_GENTE]; int32_t desce, cai, golpe, sobe, br, nst, nl, cusp, lp; int16_t det[MT_GENTE]; } mt_voz_t;
typedef struct { mt_voz_t v[MT_POLY]; int16_t w[3][2][MT_LT]; uint16_t feito; uint8_t inst; } mt_part_t;
static mt_part_t *mt_of(const track_t *t) { return (mt_part_t *)eng_arena_of(t, ENGI_METAIS); }
static const char *const N_MT_INST[] = {"TROMP", "TROMB", "SAX", "CLARI"};
static const char *const N_MT_SEC[] = {"SOLO", "DUO", "TRIO", "OCT-"};
/* espectro usado; até que nota (Hz) vai cada região; quanto o fraco e o forte mudam o medido (dB x n / 16, e cai/16 dB a mais por
 * harmônico no forte); ar; quão devagar os harmônicos aparecem no começo da nota (nas gravações o clarinete leva ~100 ms, o trompete ~30) */
static const struct { uint8_t esp; uint16_t hz[2]; uint8_t fraco, forte, cai, ar, lento; } MT_INST[4] = {
    {0, {453, 720}, 18, 8, 11, 7, 4}, {0, {230, 372}, 18, 9, 11, 9, 4}, {1, {292, 465}, 20, 14, 0, 16, 5}, {2, {370, 660}, 20, 14, 0, 10, 6}};
static const int8_t MT_SEC[4][MT_GENTE][2] = {   /* {oitava, nível Q7; 0 = não toca} */
    {{0, 120}, {0, 0}, {0, 0}}, {{0, 88}, {0, 80}, {0, 0}}, {{0, 76}, {0, 70}, {-1, 78}}, {{0, 88}, {-1, 80}, {0, 0}}};

static int32_t mt_db(int32_t d)                       /* d dB abaixo -> Q15 */
{
    static const uint16_t M[6] = {32767, 29205, 26029, 23198, 20675, 18427};
    return d >= 60 ? 0 : M[d % 6] >> (d / 6);
}
POR_NOTA static void mt_block(track_t *t)
{
    mt_part_t *P = mt_of(t);
    uint32_t in = (uint32_t)t->p[P_E0] & 3u, z, b, h, i, q;
    const uint8_t *E;
    if (!P)
        return;
    if (P->inst != in + 1u)
        P->inst = (uint8_t)(in + 1u), P->feito = 0;
    for (q = 0; q < 3u && P->feito < 144u; q++, P->feito++) {
        uint64_t s = 1;
        int32_t a, f, c;
        uint32_t ph, st;
        h = P->feito % 24u, b = (P->feito / 24u) & 1u, z = P->feito / 48u;
        E = MT_ESP[MT_INST[in].esp][z];
        f = b ? MT_INST[in].forte : MT_INST[in].fraco;
        c = b ? MT_INST[in].cai : 0;
        if (!h)
            for (i = 0; i < MT_LT; i++)
                P->w[z][b][i] = 0;
        if (z == 2u && h >= 18u)                      /* no agudo, menos harmônicos: não serrilha */
            continue;
        for (i = 0; i < 24u; i++) {                   /* todas as tabelas com a mesma energia */
            a = mt_db((E[i] * f + (int32_t)i * c) >> 4) >> 3;
            s += (uint32_t)(a * a);
        }
        a = ac_sdiv((int64_t)mt_db((E[h] * f + (int32_t)h * c) >> 4) * 1450, px_isqrt64(s));
        if (!a)
            continue;
        ph = (h + 1u) * (h + 1u) * 0x03A00000u, st = (h + 1u) << 23;
        for (i = 0; i < MT_LT; i++, ph += st)
            P->w[z][b][i] = (int16_t)clamp(P->w[z][b][i] + ((SINE[ph >> 22] * a) >> 15), -32767, 32767);
    }
}
POR_NOTA static void mt_note_on(track_t *t, voice_t *v)
{
    mt_part_t *P = mt_of(t);
    const int16_t *p = t->p;
    uint32_t i = (uint32_t)(v - t->v), k, novo = !v->env && !v->env_out;
    mt_voz_t *V;
    if (!P || i >= MT_POLY)
        return;
    V = &P->v[i];
    if (!V->nst)
        V->nst = 0x2545F49 + (int32_t)i * 7919;
    for (k = 0; k < MT_GENTE; k++) {
        uint32_t r = (uint32_t)noise32(&V->nst);
        if (novo)
            V->ph[k] = r, V->vb[k] = r * 5u;
        V->espera[k] = k && novo ? ((r >> 16) * (uint32_t)p[P_E6]) >> 13 : 0u;                /* até ~11 ms de atraso */
        V->det[k] = (int16_t)((k == 1u ? 1 : k == 2u ? -1 : 0) * (6 + (p[P_E6] >> 3)) - (int32_t)((r >> 8) & 3u));   /* 1/4096: ~0,4 cent por passo */
    }
    if (novo)
        V->br = V->nl = V->lp = 0;
    V->sobe = novo ? 0 : 20000;
    V->cai = 0;
    V->desce = (novo ? p[P_E3] : p[P_E3] >> 2) * (int32_t)(3u + (v->vel >> 5)) * 256;                                        /* até ~100 cents abaixo */
    V->golpe = p[P_E3] * (60 + v->vel);
    V->cusp = p[P_E3] * 110;
}
static void mt_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    mt_part_t *P = mt_of(t);
    const int16_t *p = t->p;
    uint32_t i, k, vi = (uint32_t)(v - t->v), inc = m->inc, sec = (uint32_t)p[P_E1] & 3u;
    int32_t s[CTL], b, db, alvo;
    mt_voz_t *V;
    if (!P || vi >= MT_POLY)
        return;
    V = &P->v[vi];
    if (n > CTL)
        n = CTL;
    if (!v->gate && p[P_E5])
        V->cai += p[P_E5] * 14;
    inc -= (inc >> 12) * (uint32_t)(V->desce >> 8);
    if (V->cai) {
        uint32_t c = (uint32_t)(V->cai >> 8);
        inc -= (inc >> 12) * (c > 2600u ? 2600u : c);
    }
    V->desce -= (V->desce >> 5) + (V->desce > 0);
    V->golpe -= (V->golpe >> 7) + (V->golpe > 0);
    V->sobe += (32767 - V->sobe) >> MT_INST[(uint32_t)p[P_E0] & 3u].lento;                  /* 12, 23 ou 46 ms: o ar enche */
    alvo = (p[P_E2] - 64) * 300 + v->vel * 130 + (m->cutoff >> 1) + V->golpe;
    alvo = (clamp(alvo, 0, 32767) * (V->sobe >> 2)) >> 13;
    b = V->br, db = (alvo - b) / (int32_t)CTL;
    for (i = 0; i < n; i++)
        s[i] = 0;
    for (k = 0; k < MT_GENTE; k++) {
        int32_t lv = MT_SEC[sec][k][1], bb = b;
        uint32_t ik, ph = V->ph[k], hz, z;
        const int16_t *a0, *a1;
        if (!lv)
            continue;
        if (V->espera[k]) {                                                                /* este músico ainda não entrou */
            V->espera[k] = V->espera[k] > n ? V->espera[k] - n : 0u;
            continue;
        }
        ik = MT_SEC[sec][k][0] < 0 ? inc >> 1 : inc;
        V->vb[k] += 4100000u * n / 32u + k * 290000u + vi * 110000u;                      /* 1,3 a 1,6 Hz: ninguém segura a nota parada */
        ik += (uint32_t)((int32_t)(ik >> 12) * (V->det[k] + ((sine_i(V->vb[k]) * p[P_E6]) >> 18)));
        hz = (uint32_t)(((uint64_t)pitch_inc(v->note * 16u) * 44100u) >> (MT_SEC[sec][k][0] < 0 ? 33 : 32));   /* pela nota, não pela afinação do momento: a região não troca no meio */
        z = hz < MT_INST[(uint32_t)p[P_E0] & 3u].hz[0] ? 0u : hz < MT_INST[(uint32_t)p[P_E0] & 3u].hz[1] ? 1u : 2u;
        a0 = P->w[z][0], a1 = P->w[z][1];
        for (i = 0; i < n; i++, ph += ik, bb += db) {
            uint32_t j = ph >> 23, j1 = (j + 1u) & (MT_LT - 1u);
            int32_t f = (int32_t)((ph >> 8) & 0x7FFFu), x = a0[j] + (((a0[j1] - a0[j]) * f) >> 15), y = a1[j] + (((a1[j1] - a1[j]) * f) >> 15);
            s[i] += ((x + (((y - x) * bb) >> 15)) * lv) >> 7;
        }
        V->ph[k] = ph;
    }
    V->br = b + db * (int32_t)CTL;
    {
        int32_t lp = V->lp, k1 = V->sobe > 31000 ? 32767 : 1500 + ((((V->sobe * V->sobe) >> 15) * 31000) >> 15);       /* primeiro a fundamental, depois o brilho */
        for (i = 0; i < n; i++)
            s[i] = lp += ((s[i] - lp) * (k1 >> 1)) >> 14;
        V->lp = lp;
        int32_t ar = p[P_E4] * MT_INST[(uint32_t)p[P_E0] & 3u].ar + V->cusp, nl = V->nl;
        V->cusp -= (V->cusp >> 4) + (V->cusp > 0);
        for (i = 0; i < n; i++) {
            int32_t x = s[i], r = (int32_t)noise32(&V->nst) >> 17;
            nl += (r - nl) >> 1;
            x += ((r - nl) * (ar >> 1) + ((nl * ar) >> 15) * (x < 0 ? -x : x)) >> 14;      /* ar por fora e grudado na onda */
            out[i] += voice_amp(soft_knee(x, 21000), m, i) << 1;
        }
        V->nl = nl;
    }
}
static const preset_t METAIS_PRESETS[] = {
    /* nome, {INST, SECAO, BRIL, ATAQ, AR, QUEDA, HUMA, -}, {A D S R} */
    {"METAIS SALSA", {0, 2, 92, 74, 20, 0, 60, 0}, {32, 92, 108, 48}, 0, 0, FX(0, 0, 0, 22)},
    {"METAIS CAI", {0, 2, 96, 80, 20, 96, 60, 0}, {32, 92, 112, 78}, 0, 0, FX(0, 0, 0, 22)},
    {"TROMPETE", {0, 0, 60, 50, 50, 0, 40, 0}, {46, 100, 118, 56}, 0, 0, FX(0, 0, 0, 24), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 97, P_LFADE + 1, 70)},
    {"TROMBONE", {1, 0, 70, 56, 40, 0, 40, 0}, {47, 100, 118, 58}, 0, 0, FX(0, 0, 0, 24), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 95, P_LFADE + 1, 74)},
    {"NAIPE SAX", {2, 2, 76, 46, 40, 0, 64, 0}, {40, 96, 114, 50}, 0, 0, FX(0, 0, 0, 20)},
    {"SAX SOLO", {2, 0, 72, 44, 56, 0, 40, 0}, {55, 100, 118, 58}, 0, 0, FX(0, 0, 0, 24), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 96, P_LFADE + 1, 66)},
    {"CLARIN CHORO", {3, 0, 66, 12, 40, 0, 30, 0}, {56, 100, 122, 58}, 0, 0, FX(0, 0, 0, 24)},
};
static const engine_t ENG_METAIS = {
    .name = "METAIS", .page_title = {"SOPR", "GENTE"},
    .edit = {{"INST", F_ENUM, 0, 3, 0, N_MT_INST, 0}, {"SECAO", F_ENUM, 0, 3, 0, N_MT_SEC, 0}, {"BRIL", F_PCT, 0, 127, 70, 0, 0}, {"ATAQ", F_PCT, 0, 127, 50, 0, 0},
             {"AR", F_PCT, 0, 127, 24, 0, 0}, {"QUEDA", F_PCT, 0, 127, 0, 0, 0}, {"HUMA", F_PCT, 0, 127, 40, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = METAIS_PRESETS, .npresets = NELEM(METAIS_PRESETS), .note_on = mt_note_on, .render = mt_render, .block = mt_block,
    .fil_page = -1, .color = 0xFE60, .macro = {P_E1, P_E2, P_E3, P_E5}, .poly = MT_POLY,
};
