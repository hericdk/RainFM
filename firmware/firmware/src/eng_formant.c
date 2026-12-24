/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* VOICE: formant oscillator, sung vowels from the keyboard. 4 voices.
 * After D. H. Klatt, "Software for a cascade/parallel formant synthesizer",
 * JASA 67 (1980): a glottal source (derivative of a Rosenberg (1971) pulse,
 * no DC) into four two-pole resonators in cascade, F1 -> F2 -> F3 -> F4.
 * Design follows klattsch by Tony Gies (MIT, design reference only, no code
 * copied). Formant data from Klatt (1980) and Hillenbrand et al. (1995).
 *
 *   source  rising half-sine while opening (Tp), falling quarter-sine while
 *           closing (Tn), 0 while closed; the closure step goes through blep()
 *   BUZZ    open quotient 0.9 .. 0.35 and a one-pole spectral tilt
 *   BREATH  noise, louder while the glottis is open, mixed before the
 *           resonators; at the top the voicing fades out (whisper)
 *   F1..F4  y = A x + B y1 + C y2, C = -r^2, B = 2 r cos(2 pi F / FS),
 *           A = 1 - B - C (unity gain at DC), Q30 coefficients per block;
 *           F4 is fixed at 3300 Hz and moves only with SHIFT / key tracking
 *   PRES    out = y + k (y - y[-1]), a first-difference shelf; k follows BUZZ
 *
 * Voice state: ph[0] glottal phase, ph[1..2] F4 y1 / y2, s[0..5] F1..F3
 * y1 / y2, s[6] tilt, s[7] TALK progress (Q24, bits 0..24) and the note's
 * random vowel (bits 25..31). Formant key tracking is fixed at 30 / 127. */
#define FMT_FOLOW 30
#define FMT_TALK_MASK 0x01FFFFFF

/* formants (Hz) of A E I O U: adult male means, Hillenbrand et al., JASA 97
 * (1995) (/a/ hod, /E/ head, /i/ heed, /o/ hoed, /u/ who'd); bandwidths (Hz)
 * in the range of Klatt (1980) and of measured vowel bandwidths */
static const uint16_t VOWEL_F[5][3] = {
    {768, 1333, 2522}, {580, 1799, 2605}, {342, 2322, 3000}, {497, 910, 2459}, {378, 997, 2343},
};
static const uint8_t VOWEL_B[5][3] = {
    {90, 100, 160}, {70, 100, 170}, {50, 120, 200}, {70, 80, 150}, {60, 80, 150},
};
/* 2^(k/12), Q16, k = 0..12 */
static const uint32_t SEMI_Q16[13] = {
    65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072,
};

/* 2^(st16 / 192) in Q16 (st16 in 1/16 semitone), clamped to 1/16 .. 16.
 * Divisions by constants are written as multiplies: -Os keeps them as divides */
POR_NOTA static __attribute__((noinline)) uint32_t fmt_ratio(int32_t st16)
{
    int32_t o, k;
    uint32_t r;
    st16 = clamp(st16, -4 * 192, 4 * 192 - 1) + 4 * 192;   /* 0 .. 8 octaves */
    o = (st16 * 2731) >> 19;                            /* / 192, exact for 0 .. 1535 */
    k = st16 - o * 192;
    r = SEMI_Q16[k >> 4] + (((SEMI_Q16[(k >> 4) + 1] - SEMI_Q16[k >> 4]) * (uint32_t)(k & 15)) >> 4);
    return o >= 4 ? r << (o - 4) : r >> (4 - o);
}

/* the three formants of vowel position pos (0..127 << 8, A E I O U), Hz * 16 */
POR_NOTA static __attribute__((noinline)) void vowel_at(int32_t pos, int32_t *f, int32_t *b)
{
    int32_t x = (clamp(pos, 0, 127 << 8) * 33027) >> 20, i = x >> 8, fr = x & 255, j;   /* * 4 / 127 */
    if (i >= 4) {
        i = 3;
        fr = 256;
    }
    for (j = 0; j < 3; j++) {
        f[j] = (VOWEL_F[i][j] << 4) + (((VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr) >> 4);
        b[j] = (VOWEL_B[i][j] << 4) + (((VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) >> 4);
    }
}

/* ---- a FALA. A tecla diz a vogal, a oitava a consoante: dó A, ré E, mi I, fá O, sol U, lá AI, si AU; a preta tem a vogal da branca à
 * esquerda e a outra consoante da oitava. Por oitava, branca e preta: 0 (só a vogal) M · L N · S T · R (de rato) K · X P, e volta. (1.0, pedido
 * 228) a tecla do NO, o fá# do meio, diz O */
typedef struct { uint8_t f[3], ms, voz, ru, lo; } fala_t;        /* formantes (x 32 Hz) e tempo da consoante, a voz (/ 16) e o chiado nela, de onde F2 parte */
static const fala_t FALA_C[10] = {
    {{0, 0, 0}, 0, 16, 0, 0},         {{8, 30, 68}, 75, 12, 0, 28},     /* -, M */
    {{11, 36, 84}, 65, 11, 0, 40},    {{8, 48, 80}, 75, 12, 0, 54},     /* L, N */
    {{140, 185, 215}, 115, 0, 10, 54}, {{110, 130, 160}, 18, 0, 34, 56},   /* S, T */
    {{0, 0, 0}, 80, 0, 255, 0},       {{44, 60, 84}, 28, 0, 125, 66},    /* R (o sopro nos formantes da vogal), K */
    {{74, 100, 134}, 115, 0, 46, 60},  {{14, 28, 70}, 14, 0, 255, 24},   /* X, P */
};
/* o CANTO (LETRA 72 a 127, 7 jeitos de 8 letras): a nota é da melodia e a sílaba é do lugar no compasso. Tempo forte e fraco têm as suas; os quatro
 * compassos são A A B A, então o refrão volta e a frase rima. Não guarda nada: a mesma letra diz sempre o mesmo */
#ifndef CANTO
#define CANTO 1
#endif
#define FALA_CANTO 72
#if CANTO
#define SI(c, v) ((c) * 8 + (v))
static uint8_t canta_s[NTRK + 1], canta_n;
POR_NOTA static __attribute__((noinline)) uint32_t canta_silaba(uint32_t letra, uint32_t passo)
{
    enum { X_, M, L, N, S, T, R, K, X, P, A = 0, E, I, O, U, AI, AU };
    static const uint8_t JEITO[7][8] = {                /* quatro para o tempo forte, quatro para o fraco */
        {SI(L, A), SI(N, A), SI(L, AI), SI(L, O), SI(L, A), SI(L, I), SI(N, A), SI(L, U)},          /* LA LA */
        {SI(M, E), SI(S, O), SI(L, U), SI(M, AI), SI(X_, U), SI(N, A), SI(R, A), SI(T, I)},         /* CANÇÃO */
        {SI(X_, O), SI(X_, AI), SI(X_, A), SI(N, O), SI(X_, O), SI(X_, U), SI(M, A), SI(X_, E)},    /* SOUL */
        {SI(K, A), SI(M, A), SI(T, AU), SI(P, A), SI(K, I), SI(T, A), SI(N, A), SI(M, U)},          /* TRIBO */
        {SI(T, A), SI(P, A), SI(K, A), SI(X, AU), SI(T, I), SI(K, I), SI(T, U), SI(P, E)},          /* RAP */
        {SI(K, E), SI(T, U), SI(S, I), SI(L, O), SI(M, I), SI(R, A), SI(S, O), SI(T, E)},           /* LATINO */
        {SI(X, U), SI(P, AI), SI(S, U), SI(R, O), SI(S, A), SI(M, I), SI(P, O), SI(L, E)}};         /* INVENTADO */
    uint32_t q = passo & 15u, h = (letra * 0x9E3779B1u) ^ ((passo >> 4 & 3u) == 2u ? 0x5BD1u : 0u) ^ (q >> 1) * 0x6C8E9CF5u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 13;
    return JEITO[(letra - FALA_CANTO) >> 3][(h & 3u) + (q & 3u ? 4u : 0u)];
}
#endif
POR_NOTA static __attribute__((noinline)) uint32_t fala_silaba(const int16_t *p, uint32_t nota)     /* a consoante x 8 + a vogal (0 a 4 A E I O U, 5 AI, 6 AU) */
{
    static const uint8_t VOG[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    uint32_t k = nota % 12u;
#if CANTO
    if (p[P_E1] >= FALA_CANTO)
        return canta_s[(uint32_t)((const char *)p - (const char *)trk) / sizeof(track_t)];
#endif
    if (p[P_E1])
        return (uint32_t)(p[P_E1] - 1) / 7u % 10u * 8u + (uint32_t)(p[P_E1] - 1) % 7u;
    if (nota == 66u)
        return 3u;
    return ((nota / 12u + 1u) % 5u * 2u + ((0x54Au >> k) & 1u)) * 8u + VOG[k];
}
/* quanto da vogal já soa, 0 (na consoante) a 256, ms depois da nota */
POR_NOTA static __attribute__((noinline)) int32_t fala_abre(const int16_t *p, uint32_t s, int32_t ms) { return clamp((ms - FALA_C[s >> 3].ms * p[P_E2] / 64) * 256 / 45, 0, 256); }
/* a posição de vogal (0..127 << 8): o AI e o AU andam */
POR_NOTA static __attribute__((noinline)) int32_t fala_vogal(uint32_t s, int32_t ms) { return (int32_t)(s & 7u) < 5 ? (int32_t)(s & 7u) * 8128 : (int32_t)((s & 7u) - 4u) * clamp(ms - 170, 0, 160) * 16256 / 160; }

/* ---- a FALA no ABC (LETRA 71): cada tecla é uma letra, numa voz só. As letras fazem fila, e a boca anda por ela: o que ainda não soou
 * espera a vez. S e X são os da sílaba (FALA_C); o estalo de P T K e o chiado de F V Z J vão por fora da boca, por dois filtros largos */
#define FALA_ABC 71                                     /* (o número novo: 0 a da tecla e 1 a 70 presa são os de sempre) */
#define FALA_NL 12u
enum { FO_A, FO_E, FO_I, FO_O, FO_U, FO_L, FO_LU, FO_LH, FO_M, FO_N, FO_NH, FO_r, FO_RC, FO_R, FO_F, FO_V, FO_S, FO_Z, FO_X, FO_J, FO_P, FO_B, FO_T, FO_D, FO_K,
       FO_G, FO_H, FO_N_, FO_NADA = 255 };
typedef struct { uint8_t f[3], voz, sopro, chia, cor, larg, ms, boca; } fone_t;     /* formantes (x 8, 16, 16 Hz), voz, sopro pela boca; o chiado por fora: nível,
                                                         * centro (x 40 Hz) e largura (/ 16 do centro); duração; o desenho da boca */
static const fone_t FONE[FO_N_] = {
    {{87, 82, 160}, 255, 0, 0, 0, 0, 110, 0}, {{58, 117, 162}, 255, 0, 0, 0, 0, 110, 0}, {{37, 142, 188}, 255, 0, 0, 0, 0, 110, 0},          /* A E I */
    {{64, 57, 154}, 255, 0, 0, 0, 0, 110, 0}, {{38, 46, 142}, 255, 0, 0, 0, 0, 100, 0},                                                     /* O U */
    {{38, 74, 172}, 140, 0, 0, 0, 0, 88, 2}, {{48, 52, 160}, 170, 0, 0, 0, 0, 70, 2}, {{37, 128, 172}, 150, 0, 0, 0, 0, 80, 2},               /* L, o do fim, LH */
    {{32, 64, 138}, 125, 0, 0, 0, 0, 75, 1}, {{35, 110, 180}, 125, 0, 0, 0, 0, 72, 3}, {{39, 140, 176}, 95, 0, 0, 0, 0, 100, 3},              /* M N NH */
    {{48, 92, 154}, 16, 0, 0, 0, 0, 28, 5}, {{58, 84, 106}, 190, 0, 0, 0, 0, 70, 6}, {{87, 82, 160}, 0, 120, 0, 0, 0, 80, 6},                /* r (caro), o do fim, R (rato) */
    {{44, 66, 150}, 0, 0, 44, 86, 26, 95, 9}, {{36, 66, 140}, 150, 0, 8, 100, 20, 60, 9},                                                  /* F V */
    {{38, 104, 168}, 0, 0, 0, 145, 10, 125, 4}, {{34, 104, 168}, 122, 0, 8, 142, 8, 75, 4},                                                /* S Z */
    {{42, 118, 166}, 0, 0, 0, 62, 36, 125, 8}, {{34, 130, 164}, 100, 0, 45, 62, 10, 75, 8},                                              /* X J */
    {{40, 50, 134}, 0, 150, 255, 22, 12, 11, 9}, {{28, 45, 134}, 70, 0, 90, 22, 12, 6, 9},                                                    /* P B */
    {{40, 112, 168}, 0, 20, 30, 100, 8, 18, 5}, {{28, 106, 166}, 60, 0, 20, 90, 8, 9, 5},                                                  /* T D */
    {{40, 108, 140}, 0, 60, 170, 45, 6, 30, 7}, {{28, 108, 140}, 70, 0, 80, 45, 6, 14, 7},                                                  /* K G */
    {{87, 82, 160}, 0, 130, 0, 0, 0, 70, 0},                                                                                            /* H sozinho */
};
/* a leitura simples de cada letra, A a Z e a tecla que sobra (Ç: S sempre) */
static const uint8_t ABC_FO[27] = {FO_A, FO_B, FO_K, FO_D, FO_E, FO_F, FO_G, FO_H, FO_I, FO_J, FO_K, FO_L, FO_M, FO_N, FO_O, FO_P, FO_K, FO_R, FO_S, FO_T, FO_U, FO_V,
                                   FO_U, FO_X, FO_I, FO_Z, FO_S};
typedef struct {
    uint32_t cor, larg, m, ha, fim;                                /* as teclas apertadas; quando chegou a última letra, e quando a voz calou (ms) */
    int32_t f[3], vz, ru, sp, ch, t, frase, y[4], x;    /* os formantes de agora (Hz x 16); a voz, o S e o X, o sopro e o chiado (0 a 65280); blocos nesta letra e
                                                         * na frase; o filtro do chiado */
    uint8_t l[FALA_NL], n, i, g, fo, ant, so, te, sol, tot, q;    /* a fila, quantas, a que soa, onde começa o grupo, o som dela, a vogal de antes; já acabou;
                                                         * a seguinte já se sabia; blocos desde que as teclas subiram; letras até hoje (a legenda); no chiado */
} abc_t;
static abc_t abc_v[NTRK + 1] __attribute__((section(".lowram")));
POR_NOTA static __attribute__((noinline)) int abc_ligado(const track_t *t) { return t->eng_req == 5u && t->p[P_E0] < 0 && t->p[P_E1] == FALA_ABC; }
POR_NOTA static uint32_t abc_som(const abc_t *w, uint32_t i) { return i < w->n ? ABC_FO[w->l[i]] : FO_NADA; }
/* o som da letra i da fila, com as vizinhas que já se sabem */
POR_NOTA static __attribute__((noinline)) uint32_t fala_fone(const abc_t *w, uint32_t i)
{
    uint32_t c = w->l[i], f = abc_som(w, i), a = abc_som(w, i - 1u), d = abc_som(w, i + 1u), pv = d < 5u, av = a < 5u, ei = d - 1u < 2u, h = d == FO_H;
    if (f == FO_H && (pv || a == FO_K || a == FO_L || a == FO_N))
        return FO_NADA;                                 /* o H some: antes de vogal, ou já somado à letra de antes (CH LH NH) */
    if (c == 'C' - 'A')
        return h ? FO_X : ei ? FO_S : f;
    if (f == FO_G && ei)
        return FO_J;
    if (f == FO_L)
        return h ? FO_LH : av && !pv ? FO_LU : f;
    if (f == FO_N && h)
        return FO_NH;
    if (f == FO_R)
        return a == FO_R || a == FO_N || a == FO_L || a == FO_NADA ? f : pv || !av ? FO_r : FO_RC;
    if (c == 'S' - 'A' && av && (w->fo != FO_S || w->i != i) && (pv || (i + 1u == w->n && (w->fo != FO_Z || w->t < 178))))
        return FO_Z;                                    /* CASA; no fim da palavra começa Z e acaba S */
    if (c == 'U' - 'A' && i && w->l[i - 1u] == 'Q' - 'A' && ei)
        return FO_NADA;                                 /* QUE, QUI */
    return f;
}
/* a boca um bloco adiante: anda na fila e puxa os formantes e os níveis para a letra que soa. No S e no X, devolve os formantes do chiado deles */
POR_NOTA static __attribute__((noinline)) const uint8_t *fala_anda(track_t *t, voice_t *v, abc_t *w)
{
    const fone_t *q;
    int32_t f, ms, d, k, tem, oc, pre, vog, alvo[3], a, j;
    for (;;) {
        while ((f = (int32_t)fala_fone(w, w->i)) == FO_NADA && w->i + 1u < w->n)
            w->i++;
        tem = w->i + 1u < w->n;
        if (f == FO_NADA)
            f = FO_H, w->so = 1;
        if (f != w->fo) {
            if (w->fo < 5u)
                w->ant = w->fo;
            w->fo = (uint8_t)f, w->t = 0, w->so = 0, w->te = (uint8_t)tem;
        }
        q = &FONE[f];
        vog = f < 5, oc = f >= FO_P && f < FO_H;
        pre = f == FO_r && w->i && abc_som(w, w->i - 1u) > 4u ? 40 : 0;     /* PRA: um fio de voz entre as duas, senão o R some */
        d = (vog ? q->ms : q->ms * t->p[P_E2] >> 6) + pre;
        k = !oc ? 0 : !tem ? w->l[w->i] == 2u ? 300 : 120 : w->i ? 55 : f & 1 ? 45 : 2;      /* as que fecham a boca: o tempo fechada, a esperar a vogal (o C, também o H) */
        if (tem && !w->te)                              /* ela chegou com a boca fechada: abre já */
            w->te = 1, w->t = oc ? k * 11 >> 3 : w->t;
        ms = w->t * 743 >> 10;
        if (!tem || ms < k + d)
            break;
        w->i++, w->t = 0;                               /* a seguinte */
        if (vog) {
            w->ant = (uint8_t)f;
            if (fala_fone(w, w->i) == (uint32_t)f)
                w->vz >>= 2;                            /* a mesma vogal outra vez: um corte pequeno */
        }
    }
    if (!vog && !tem && ms >= k + d + (oc ? 25 : 130))
        w->so = 1;                                      /* sozinha: acabou */
    j = tem ? (int32_t)fala_fone(w, w->i + 1u) : FO_NADA;
    alvo[0] = q->f[0] * 128, alvo[1] = q->f[1] * 256, alvo[2] = q->f[2] * 256;
    if (j < 5 && (f == FO_R || f == FO_H || f >= FO_K)) {       /* a língua já está na vogal que vem */
        alvo[1] = FONE[j].f[1] * 256;
        if (f == FO_R)
            alvo[0] = FONE[j].f[0] * 128, alvo[2] = FONE[j].f[2] * 256;
    }
    a = w->t < 1 && !v->env_out ? 1 : vog && w->ant < 5u && w->i && abc_som(w, w->i - 1u) < 5u ? 60 : f == FO_r ? 8 : 20;      /* depressa na consoante, um deslize entre vogais */
    if (a == 1)
        w->vz = w->ru = w->sp = w->ch = 0;
    for (j = 0; j < 3; j++)
        w->f[j] += (alvo[j] - w->f[j]) / a;
    j = w->so || (oc && ms < k) ? 0 : 256;
    w->vz += ((w->so || (oc && ms >= k) ? 0 : ms < pre ? 200 : q->voz) * 256 - w->vz) / 8;
    w->sp += (q->sopro * j - w->sp) / (oc ? 3 : 14);
    w->ch += (q->chia * j - w->ch) / (oc ? 3 : 18);
    k = (f == FO_S || f == FO_X) && j;
    w->ru += ((k ? q->larg : 0) * 256 - w->ru) / 16;
    w->t += w->t < 0x7FFF, w->frase += w->frase < 2062;
    w->fim = fm1_ms;
    w->sol += w->sol && !w->m && w->sol < 200u;
    if (w->sol > 80u && !tem && v->gate && (w->so || (vog && ms > 90)))     /* as teclas subiram há 60 ms (a próxima letra emenda), e a última já foi dita */
        v->gate = 0, v->stage = 3;
    v->pitch16 = v->pitch_cur = (t->p[P_E7] ? t->p[P_E7] + 36 : 47) * 16 + 16 - (int32_t)(w->frase * 25 >> 10) - (v->stage == 3u ? 24 - (v->env >> 20) : 0);
                                                        /* a altura é a do knob; a frase começa um pouco acima e cai, e cai mais ao soltar */
    return k ? FALA_C[f == FO_S ? 4 : 8].f : 0;
}
/* as letras que chegam até 25 ms uma da outra foram apertadas juntas: entram em ordem de sílaba (consoantes, vogais, e a do fim) */
static uint32_t abc_peso(uint32_t c)
{
    static const uint8_t P[14] = {0x14, 0x11, 0x15, 0x31, 0x27, 0x31, 0x22, 0x15, 0x31, 0x12, 0x16, 0x26, 0x37, 0x02};      /* A..Z, Ç: 1 a que abre, 2 L... */
    return (uint32_t)(P[c >> 1] >> ((c & 1u) * 4u)) & 15u;
}
/* mais uma letra. Devolve 1 se a voz precisa começar */
POR_NOTA static uint32_t abc_poe(track_t *t, uint32_t c)
{
    abc_t *w = &abc_v[t - trk];
    const voice_t *v = t->v;
    uint32_t i, junto, de = fm1_ms - w->ha, novo = !v->active || !v->gate;
    if (fm1_ms - w->fim > 900u)
        w->n = w->i = 0;                                /* palavra nova */
    if (w->n >= FALA_NL) {
        memcpy(w->l, w->l + FALA_NL / 2u, FALA_NL / 2u);
        w->n -= FALA_NL / 2u, w->i -= w->i < FALA_NL / 2u ? w->i : FALA_NL / 2u;
        w->g -= w->g < FALA_NL / 2u ? w->g : FALA_NL / 2u;      /* o grupo das juntas anda com a fila (sem isto, n - g dava a volta e travava) */
    }
    junto = w->n && de < 25u;
    w->ha = w->fim = fm1_ms, w->m |= 1u << c, w->sol = 0, w->tot++;
    if (novo)
        w->frase = 0;
    if (!junto)
        w->g = w->n;
    w->l[w->n++] = (uint8_t)c;
    if (junto) {
        uint8_t *l = w->l + w->g, x;
        uint32_t m = w->n - w->g, cs = 0, f = 1, j;
        for (i = 1; i < m; i++)
            for (j = i; j && abc_peso(l[j - 1u]) > abc_peso(l[j]); j--)
                x = l[j], l[j] = l[j - 1u], l[j - 1u] = x;
        while (cs < m && abc_peso(l[cs]) < 4u)
            cs++;
        if (cs && cs < m && ((l[m - 1u] == 'U' - 'A' ? 0x000E280Cu : 0x000A282Au) >> l[0] & 1u) && m - cs == 2u && l[cs] == 0 && (l[m - 1u] == 20u || l[m - 1u] == 8u))
            l[cs] = l[m - 1u], l[m - 1u] = 0;           /* LUA RUA SUA, DIA TIA; mas MAU PAU, PAI VAI */
        if (cs > 1u && cs < m) {                        /* ficam na frente uma consoante, ou duas (PR, FL, CH, NH); as outras vão para o fim: MAR, TRÊS */
            for (j = 1; j < cs && abc_peso(l[j]) < 3u; j++) {}
            if (j < cs && l[j] != 25u && (abc_peso(l[0]) == 1u || l[j] == 7u))
                x = l[j], l[j] = l[1], l[1] = x, f = 2;
            for (; f < cs; cs--) {
                x = l[f];
                for (i = f + 1u; i < m; i++)
                    l[i - 1u] = l[i];
                l[m - 1u] = x;
            }
        }
        if (w->i >= w->g)
            w->i = w->g, w->t = 0, w->fo = FO_NADA;
    } else
    if (w->so || novo) {                                /* a de antes já tinha acabado: volta ao começo da sílaba (P, e depois A: PA) */
        for (i = w->n - 1u; i && abc_som(w, i - 1u) > 4u; i--) {}
        w->i = (uint8_t)i, w->t = 0, w->fo = FO_NADA, w->so = 0;
    }
    return novo;
}

typedef struct { int32_t a, b, c; } fres_t;
static int32_t formant_nz = 0x2545F491;                 /* breath noise, one xorshift for all voices */

/* Klatt resonator coefficients (Q30) for F, BW in Hz * 16 */
POR_NOTA static __attribute__((noinline)) void fres_coef(fres_t *r, uint32_t f16, uint32_t bw16)
{
    int32_t s = sine_i(f16 * 3044u);                    /* sin(pi F / FS), Q15 (2^32 / (2 FS) / 16) */
    int32_t x = (int32_t)(bw16 * 4781u);                /* pi BW / FS, Q30 (<= 0.2) */
    int32_t x2 = (int32_t)(((int64_t)x * x) >> 30), x3 = (int32_t)(((int64_t)x2 * x) >> 30);
    int32_t x4 = (int32_t)(((int64_t)x3 * x) >> 30);
    int32_t e = (1 << 30) - x + (x2 >> 1) - (int32_t)(((int64_t)x3 * 178956971) >> 30)   /* exp(-x): x^3 / 6, */
                + (int32_t)(((int64_t)x4 * 44739243) >> 30);                            /* x^4 / 24 */
    int32_t cs = (1 << 30) - 2 * s * s;                 /* cos(2 pi F / FS) = 1 - 2 sin^2, Q30 */
    r->b = (int32_t)(((int64_t)e * cs) >> 29);          /* 2 r cos */
    r->c = -(int32_t)(((int64_t)e * e) >> 30);          /* -r^2 */
    r->a = (1 << 30) - r->b - r->c;
}

/* (0.5, etapa 10d) o CORO: mais três cantores na mesma nota, por dentro da voz. Cada um tem a afinação, o vibrato e a hora de entrar dele;
 * um no meio, um à esquerda e um à direita. CORO vai em P_FTYPE, que só o ANALÓGICO usava: todo projeto de antes tem 0 ali, uma voz só, como era.
 * Todos passam pela mesma boca; o que difere um lado do outro (LADO) passa só por F1 e F2 */
#define CO_N 3u
static const int8_t CO_ONDA[64] = {                     /* um fôlego da garganta, aberta 62 % da volta (como a onda de formant_render): a dos três */
    0, 8, 16, 24, 32, 39, 46, 51, 57, 61, 64, 67, 68, 68, 68, 66, 64, 60, 56, 50, 44, 38, 30, 23, 15, 7, -3, -17, -31, -45, -58, -71,
    -82, -92, -102, -110, -116, -121, -125, -127, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static struct { uint32_t t, ph[CO_N]; int32_t lp, y[4]; } co_voz[NTRK + 1][NVOICE] __attribute__((section(".lowram")));
POR_NOTA static void formant_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out)
        memset(&co_voz[t - trk][v - t->v], 0, sizeof co_voz[0][0]);
    formant_nz ^= formant_nz << 13;                     /* a random vowel for this note (RAND) */
    formant_nz ^= (int32_t)((uint32_t)formant_nz >> 17);
    formant_nz ^= formant_nz << 5;
    v->s[7] = (int32_t)(((uint32_t)formant_nz >> 25) << 25);   /* TALK starts over, random vowel kept */
#if CANTO
    if (t->p[P_E0] < 0 && t->p[P_E1] >= FALA_CANTO)
        v->s[7] = (int32_t)((uint32_t)(canta_s[t - trk] = (uint8_t)canta_silaba((uint32_t)t->p[P_E1], song.playing ? t->seq_idx : (uint32_t)canta_n++ * 2u)) << 25);
#endif
    if (!v->env && !v->env_out) {                       /* a fresh voice (not a retrigger): from rest */
        uint32_t i;
        v->ph[0] = 0;                                   /* the opening starts at zero: no click */
        v->ph[1] = v->ph[2] = 0;
        for (i = 0; i < 7u; i++)
            v->s[i] = 0;
    }
}

/* (ABC) o chiado de F V Z J e o estalo de P T K B D G: ruído por dois filtros largos, somado por fora da boca */
static __attribute__((noinline)) void abc_chiado(abc_t *w, int32_t *out, uint32_t n, const vmod_t *m)
{
    const fone_t *q = &FONE[w->fo % FO_N_];
    fres_t r1, r2;
    int32_t nst = formant_nz, z, x, a;
    uint32_t i;
    if (q->chia)
        w->cor = q->cor * 640u, w->larg = q->larg;      /* (o que some guarda a cor dele) */
    fres_coef(&r1, w->cor, w->cor * w->larg >> 4);
    fres_coef(&r2, w->cor * 8u / 5u, w->cor * w->larg / 10u);
    for (i = 0; i < n; i++) {
        z = ((int32_t)(noise32(&nst) >> 16) - 32768) * (w->ch >> 4) >> 12, x = z - w->x;
        w->x = z;
        a = (int32_t)(((int64_t)r1.a * x + (int64_t)r1.b * w->y[0] + (int64_t)r1.c * w->y[1]) >> 30);
        x = a - w->y[1];
        w->y[1] = w->y[0], w->y[0] = a;
        a = (int32_t)(((int64_t)r2.a * x + (int64_t)r2.b * w->y[2] + (int64_t)r2.c * w->y[3]) >> 30);
        w->y[3] = w->y[2], w->y[2] = a;
        out[i] += mulq15(mulq15(clamp(a, -30000, 30000), amp_at(m, i)), VOICE_FS) << 1;
    }
}
static void formant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    fres_t r1, r2, r3, r4;
    int32_t fa[3], ba[3], fb[3], bb[3], k, j, buzz, oq, tilt, gv, gn, og, ogk;
    uint32_t inc = m->inc, i, te, tp, rp, rn, ratio, bws, f0;
    uint32_t ph = v->ph[0];
    int32_t y1 = v->s[0], y2 = v->s[1], y3 = v->s[2], y4 = v->s[3], y5 = v->s[4], y6 = v->s[5];
    __typeof__(&co_voz[0][0]) co = &co_voz[t - trk][v - t->v];
    uint32_t nc = 0;
    int32_t cs[CO_N][CTL], g0 = 256;
    int32_t vz = 256, ru = 0, f4 = 3300 * 16, ga = 0, nz0 = 0;
    const int abc = abc_ligado(t);
    int32_t y7 = (int32_t)v->ph[1], y8 = (int32_t)v->ph[2], lp = v->s[6], nst = formant_nz;

    /* vowel: VOWEL -> VOWL2 over TALK after note-on; ENV / LFO -> FLT move both */
    k = 0;
    if (p[P_E2] && p[P_E0] >= 0) {
        uint32_t g = ((uint32_t)v->s[7] & FMT_TALK_MASK) + ENV_LIN[p[P_E2] & 127];
        g = g > (1u << 24) ? 1u << 24 : g;
        v->s[7] = (int32_t)(((uint32_t)v->s[7] & ~(uint32_t)FMT_TALK_MASK) | g);
        k = (int32_t)(g >> 9);                          /* Q15 */
        k = (k * (65536 - k)) >> 15;                    /* ease out: the mouth opens fast, then settles */
    }
    {   /* RAND: both vowels move towards this note's random vowel (0 = off, 127 = fully random) */
        int32_t rv = (int32_t)(((uint32_t)v->s[7] >> 25) << 8), v0 = p[P_E0] << 8, v1 = p[P_E1] << 8;
        v0 += ((rv - v0) * p[P_E7] * 258) >> 15;
        v1 += ((rv - v1) * p[P_E7] * 258) >> 15;
        vowel_at(v0 + m->cutoff, fa, ba);
        vowel_at(v1 + m->cutoff, fb, bb);
    }
    if (abc) {                                          /* a FALA no ABC: a boca anda na fila de letras */
        abc_t *w = &abc_v[t - trk];
        const uint8_t *q = fala_anda(t, v, w);
        if (w->q && !q)                                 /* do S e do X para a boca: os filtros recomeçam, senão estalam */
            y1 = y2 = y3 = y4 = y5 = y6 = y7 = y8 = 0;
        w->q = q != 0;
        k = 0, vz = w->vz >> 8, ru = w->ru >> 4, ga = w->sp >> 1;
        for (j = 0; j < 3; j++)
            fa[j] = q ? q[j] * 512 : w->f[j], ba[j] = q ? 1300 * 16 : (75 + j * 40) * 16;
        f4 = q ? fa[2] : f4;
    } else if (p[P_E0] < 0) {                           /* a FALA: a consoante, e abre para a vogal */
        uint32_t s = CANTO && p[P_E1] >= FALA_CANTO ? (uint32_t)v->s[7] >> 25 : fala_silaba(p, v->note), cs = s >> 3;
        const fala_t *q = &FALA_C[cs];
        int32_t ms = (int32_t)((((uint32_t)v->s[7] & 0xFFFFFu) * 93u) >> 12);
        if (((uint32_t)v->s[7] & 0xFFFFFu) < 0xFFF00u)
            v->s[7] += (int32_t)n;
        k = fala_abre(p, s, ms);
        vowel_at(fala_vogal(s, ms) + m->cutoff, fb, bb);
        for (j = 0; j < 3; j++) {
            fa[j] = q->f[0] ? (k ? j == 0 ? 300 : j == 1 ? q->lo * 32 : 2600 : q->f[j] * 32) * 16 : fb[j];
            ba[j] = q->ru && !k ? (q->ms > 99 ? 1300 : 700) * 16 : bb[j];
        }
        vz = q->voz * 16 + ((256 - q->voz * 16) * k >> 8);
        if (!k && q->ru) {
            ru = q->ms > 99 ? q->ru * clamp(ms < 40 ? 80 + ms * 5 : (q->ms * p[P_E2] / 64 - ms) * 9, 132, 256) >> 8 : q->ru;     /* S e X entram e saem macio */
            f4 = q->f[0] ? fa[2] : f4;
        }
        k <<= 7;
        if (p[P_E7])
            inc = (uint32_t)(((uint64_t)inc * fmt_ratio((p[P_E7] + 36) * 16 - v->pitch_cur)) >> 16);
    }
    /* SHIFT (semitones) and FOLOW (key tracking around C4, fixed), one ratio for all four */
    ratio = fmt_ratio(p[P_E3] * 16 + ((FMT_FOLOW * (v->pitch_cur - 60 * 16) * 516) >> 16));   /* FOLOW / 127 */
    bws = fmt_ratio((64 - p[P_E6]) * 4);                /* Q: bandwidth x2.5 .. x0.4 */
    f0 = (uint32_t)(((uint64_t)inc * 705600u) >> 32);   /* F0 in Hz * 16 */
    for (j = 0; j < 3; j++) {
        int32_t f = fa[j] + (((fb[j] - fa[j]) * k) >> 15), b = ba[j] + (((bb[j] - ba[j]) * k) >> 15);
        f = (int32_t)(((int64_t)f * ratio) >> 16);
        b = (int32_t)(((((int64_t)b * ratio) >> 16) * bws) >> 16);
        if (j == 0 && (uint32_t)f < f0 + (f0 >> 4) && f > 0) {   /* sung high: F1 follows F0 (sopranos do), */
            b = (int32_t)(((int64_t)b * (int32_t)(f0 + (f0 >> 4))) / f);   /* same Q: no boom on the fundamental */
            f = (int32_t)(f0 + (f0 >> 4));
        }
        fa[j] = clamp(f, 60 * 16, 7000 * 16);
        ba[j] = clamp(b, 20 * 16, 1500 * 16);
    }
    fres_coef(&r1, (uint32_t)fa[0], (uint32_t)ba[0]);
    fres_coef(&r2, (uint32_t)fa[1], (uint32_t)ba[1]);
    fres_coef(&r3, (uint32_t)fa[2], (uint32_t)ba[2]);
    fres_coef(&r4, (uint32_t)clamp((int32_t)(((uint32_t)f4 * (uint64_t)ratio) >> 16), 60 * 16, 7000 * 16),
              (uint32_t)clamp((int32_t)((((250u * 16u * (uint64_t)ratio) >> 16) * bws) >> 16), 20 * 16, 1500 * 16));

    /* source: BUZZ (+ SHP modulation, + velocity) -> open quotient and tilt */
    buzz = clamp((p[P_E4] << 8) + m->shape - (64 << 8) + (v->vel - 96) * 40, 0, 127 << 8);
    oq = 58982 - ((buzz * 284) >> 8);                   /* Q16: 0.90 .. 0.35 */
    tilt = 2500 + ((buzz * 109) >> 8);                  /* one-pole coefficient Q14: dark .. open */
    te = (uint32_t)oq << 16;                            /* closure (end of the open phase) */
    tp = (te >> 8) * 166u;                              /* opening: 65 % of it, closing 35 % */
    rp = (1u << 30) / ((tp >> 16) | 1u);
    rn = (1u << 30) / (((te - tp) >> 16) | 1u);
    gv = 32767 - p[P_E5] * p[P_E5] * 2;                 /* BREATH: voicing fades at the top */
    gv = gv * vz >> 8;
    gn = abc ? (ru * ru >> 8) + (abc_v[t - trk].q ? 0 : p[P_E5] * vz) : ru ? ru * ru : p[P_E5] * 258;                  /* noise: Q15, up to 1.0; na FALA, o chiado da consoante */
    og = 13000 - ((p[P_E6] - 64) * 50);                 /* output: narrower bands ring louder */
    og = (int32_t)(((int64_t)og * fmt_ratio((60 * 16 - v->pitch_cur) / 4)) >> 16);   /* 1.5 dB / oct: low notes are sparse pulses */
    ogk = (og >> 2) * (4 + (buzz >> 10));               /* presence k = 1 .. 4.9 */

    if (t->p[P_FTYPE]) {
        static const int8_t AF[CO_N] = {-26, 21, 34};           /* a afinação de cada um, no máximo: 11, 9 e 14 centésimos (1/4096) */
        int32_t c = t->p[P_FTYPE], *ld = rn_lado[(uint32_t)(dono(t) - trk) % NPART], sg = 0;
        memset(cs, 0, sizeof cs);
        for (; nc < CO_N && c > (int32_t)nc * 32; nc++) {       /* entram um a um, com o knob e com a nota */
            uint32_t q = co->ph[nc], ci = inc + (uint32_t)((int32_t)(inc >> 12) * (AF[nc] * c / 127 + (sine_i((co->t * (28u + nc * 5u) << 20) + (nc << 30)) * c >> 17)));
            int32_t g = clamp((c - (int32_t)nc * 32) * 8, 0, 256) * clamp((int32_t)(co->t << 3) - (int32_t)nc * 48, 0, 256) >> 8;
            sg += g;
            for (i = 0; i < n; i++, q += ci) {
                int32_t a = CO_ONDA[q >> 26], u = ((a << 8) + (((CO_ONDA[((q >> 26) + 1u) & 63u] - a) * (int32_t)(q >> 18 & 255u)))) * g >> 8;
                cs[nc][i] = u;
            }
            co->ph[nc] = q;
        }
        co->t += co->t < 0xFFFFFu;
        g0 = 256 - (sg * 43 >> 8);                              /* (o volume fica: a soma de quatro soltos cresce com a raiz) */
        rn_tem[(uint32_t)(dono(t) - trk) % NPART] = 1;
        for (i = 0; i < n; i++) {                               /* o lado, por F1 e F2 */
            int32_t x, a, s;
            co->lp += ((((cs[1][i] - cs[2][i]) * g0 >> 8) - co->lp) * tilt) >> 14;
            x = (co->lp * gv) >> 15;
            for (s = 0, x <<= 6, a = 0; s < 4; s += 2) {
                const fres_t *r = s ? &r2 : &r1;
                a = co->y[s];
                x = (int32_t)(((int64_t)r->a * x + (int64_t)r->b * a + (int64_t)r->c * co->y[s + 1] + (1 << 29)) >> 30);
                co->y[s + 1] = a, co->y[s] = x;
            }
            s = clamp((int32_t)(((int64_t)x * og + (int64_t)(x - a) * ogk) >> 21), -30000, 30000);
            ld[i] += voice_amp(s, m, i) << 1;
        }
    }
    for (i = 0; i < n; i++) {
        int32_t e, x, a, s;
        if (ph < tp)                                    /* opening: + sin(pi u) * Tn / Tp */
            e = (sine_i(((ph >> 16) * rp) << 1) * 17644) >> 15;
        else if (ph < te)                               /* closing: - sin(pi / 2 u) */
            e = -sine_i(((ph - tp) >> 16) * rn);
        else
            e = 0;
        e += blep(ph - te, inc) >> 1;                   /* the closure step, band-limited */
        if (nc)
            e = (e + cs[0][i] + cs[1][i] + cs[2][i]) * g0 >> 8;
        lp += ((e - lp) * tilt) >> 14;
        x = (lp * gv) >> 15;
        if (gn | ga) {
            int32_t z = (int32_t)(noise32(&nst) >> 16) - 32768, nz = z * gn >> 15;
            x += ph < te ? nz : nz >> 1;                /* aspiration follows the glottal opening */
            x += (z - nz0) * ga >> 15;                  /* (o sopro do ABC, R, H e depois do estalo: sem os graves) */
            nz0 = z;
        }
        /* F1 -> F2 -> F3 -> F4, Q30, rounded; the signal x 64 inside: the rounding
         * dead band of F1 (+-0.5 / A, ~340 at 270 Hz) stays below 6 LSB */
        a = (int32_t)(((int64_t)r1.a * (x << 6) + (int64_t)r1.b * y1 + (int64_t)r1.c * y2 + (1 << 29)) >> 30);
        y2 = y1;
        y1 = a;
        a = (int32_t)(((int64_t)r2.a * a + (int64_t)r2.b * y3 + (int64_t)r2.c * y4 + (1 << 29)) >> 30);
        y4 = y3;
        y3 = a;
        a = (int32_t)(((int64_t)r3.a * a + (int64_t)r3.b * y5 + (int64_t)r3.c * y6 + (1 << 29)) >> 30);
        y6 = y5;
        y5 = a;
        a = (int32_t)(((int64_t)r4.a * a + (int64_t)r4.b * y7 + (int64_t)r4.c * y8 + (1 << 29)) >> 30);
        y8 = y7;
        y7 = clamp(a, -(1 << 28), 1 << 28);             /* int32 state stays far from overflow */
        s = clamp((int32_t)(((int64_t)y7 * og + (int64_t)(y7 - y8) * ogk) >> 21), -200000, 200000);
        a = s < 0 ? -s : s;
        if (a > 24000) {                                /* soft knee: only peaks saturate */
            a = 24000 + (softclip((a - 24000) * 2) >> 1);
            s = s < 0 ? -a : a;
        }
        ph += inc;
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    if (abc && abc_v[t - trk].ch > 64)
        abc_chiado(&abc_v[t - trk], out, n, m);
    v->ph[0] = ph;
    v->ph[1] = (uint32_t)y7;
    v->ph[2] = (uint32_t)y8;
    formant_nz = nst;
    v->s[0] = y1;
    v->s[1] = y2;
    v->s[2] = y3;
    v->s[3] = y4;
    v->s[4] = y5;
    v->s[5] = y6;
    v->s[6] = lp;
}

static const preset_t FORMANT_PRESETS[] = {
    /* VOWEL VOWL2 TALK SHIFT | BUZZ BREATH Q RAND ; vowels A E I O U over 0..127 */
    {"CHOIR AAH", {0, 0, 0, 0, 40, 22, 60, 0}, {85, 90, 115, 95}, 0, 0, FX(0, 60, 10, 70)},
    {"SOUL OOH", {110, 0, 0, 0, 30, 30, 55, 0}, {70, 90, 115, 90}, 0, 0, FX(0, 60, 10, 70)},
    {"TALKBOX", {32, 95, 60, 0, 100, 4, 75, 0}, {4, 70, 110, 40}, 0, 1, FX(10, 15, 20, 25),
     XP(P_GLIDE + 1, 60, P_LD_PIT + 1, 2, P_LRATE + 1, 89)},
    {"WOW BASS", {95, 0, 68, 0, 100, 0, 80, 0}, {0, 70, 70, 30}, 0, 1, FX(10, 0, 0, 6), XP(P_TRANS + 1, -12)},
    /* SLOOP 2.5: a reedy harmonica, a hand tremolo that comes in on long notes */
    {"HARMONICA", {64, 0, 0, 0, 127, 20, 70, 0}, {4, 70, 115, 25}, 0, 1, FX(10, 10, 10, 22),
     XP(P_LD_AMP + 1, 18, P_LRATE + 1, 80, P_LFADE + 1, 60)},
    {"ROBOT", {40, 40, 0, 0, 127, 0, 110, 0}, {0, 60, 110, 20}, 0, 1, FX(10, 0, 20, 15), XP(P_GLIDE + 1, 20)},
    {"VOX PAD", {20, 100, 110, 0, 50, 30, 60, 10}, {80, 90, 118, 90}, 0, 0, FX(0, 60, 15, 70)},
    /* RainFM 0.5: o coro das mulheres (a boca menor, mais ar, cada voz com um A um pouco diferente), o dos homens, e o sussurro */
    {"CORO ELAS", {10, 0, 0, 5, 26, 34, 58, 12}, {78, 90, 118, 96}, 0, 0, FX(0, 95, 10, 78), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 86, P_LFADE + 1, 60, P_FTYPE + 1, 100)},
    {"CORO GRAVE", {90, 104, 100, -5, 72, 12, 72, 6}, {70, 90, 120, 92}, 0, 0, FX(0, 80, 6, 80), XP(P_TRANS + 1, -12, P_FTYPE + 1, 100)},
    {"SUSSURRO", {8, 60, 90, 2, 60, 118, 84, 40}, {40, 90, 110, 80}, 0, 0, FX(0, 30, 24, 70)},
    /* a FALA (e[0] -1): e[1] a LETRA presa, 0 a de cada tecla; e[7] a altura fixa, 0 a da tecla */
    {"LA LA", {-1, 15, 64, 2, 60, 12, 66, 0}, {4, 80, 112, 60}, 0, 0, FX(0, 50, 14, 60)},
    {"FALA", {-1, 0, 64, 0, 74, 8, 70, 0}, {0, 80, 118, 36}, 0, 0, FX(0, 16, 6, 24)},
#if CANTO
    {"CANTAR", {-1, 72, 52, 1, 66, 10, 72, 0}, {2, 80, 116, 44}, 0, 1, FX(0, 20, 16, 40), XP(P_GLIDE + 1, 24, P_LD_PIT + 1, 3, P_LRATE + 1, 86, P_LFADE + 1, 66)},
#endif
};

/* o que o knob percorre: VOGAL não chega à FALA; nela, LETRA e ALTURA (36 semitons + o valor) */
static const param_desc_t VOZ_D[3] = {{"VOWL", F_INT, 0, 127, 0, 0, 0}, {"LETRA", F_INT, 0, CANTO ? 127 : FALA_ABC, 0, 0, 0}, {"ALTURA", F_NOTE, 0, 48, 0, 0, 0}};
static const param_desc_t *formant_desc(const track_t *t, uint32_t k)
{
    return t->p[P_E0] >= 0 ? k ? 0 : &VOZ_D[0] : k == 1u ? &VOZ_D[1] : k == 7u ? &VOZ_D[2] : 0;
}
static const engine_t ENG_FORMANT = {
    "VOICE", {"VOWL", "TONE"},
    {
        {"VOWL", F_INT, -1, 127, 0, 0, 0},
        {"VOWL2", F_INT, 0, 127, 64, 0, 0},
        {"TALK", F_TIME, 0, 127, 0, 0, 0},
        {"SHIFT", F_SEMI, -12, 12, 0, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 64, 0, 0},
        {"BRTH", F_PCT, 0, 127, 10, 0, 0},
        {"Q", F_PCT, 0, 127, 64, 0, 0},
        {"RAND", F_PCT, 0, 127, 0, 0, 0},
    },
    FORMANT_PRESETS, sizeof(FORMANT_PRESETS) / sizeof(FORMANT_PRESETS[0]), 0, formant_note_on, formant_render,
    0xF81F, {P_E0, P_E4, P_E5, P_E2}, 4, .desc = formant_desc,
};
