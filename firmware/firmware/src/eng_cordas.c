/* SPDX-License-Identifier: GPL-3.0-only
 * chuvaFM, estudo (não é firmware pronto). Usa as peças do SLOOP 2.8.5 / Felucca (dsp.c; px_* de phys_dsp.c, MIT). */
/* CORDAS: violão, viola caipira, cavaquinho, tres cubano, requinto de bachata, baby bass de salsa. Duas cordas por nota (o par da viola; nos outros, as duas direções em que a
 * mesma corda vibra, que decaem em tempos diferentes) e a caixa do instrumento.
 *   corda  linha de atraso com a volta afinada (passa-tudo de 1a ordem) e duas perdas: a do fundamental e a dos agudos
 *   dedo   a corda sai puxada num ponto (PICK): a onda é um degrau com essa largura, arredondado pela polpa ou pela unha (NAIL)
 *   caixa  quatro modos do corpo por instrumento + o som direto da corda (BODY)
 *   palheta  o estalo da palheta (ou do dedo) bate direto na caixa, por ~4 ms (NAIL): é o "tac" do cavaco e da viola
 * O baby bass roda na metade da taxa: cabe o mi1 (41 Hz) e custa a metade.
 * A VIOLA foi (0.2 a 0.4) a corda de STEEL GTR do motor PHYS, com coro. Na 0.5 voltou para cá: par de cordas de verdade, em oitava abaixo do si 2,
 * com unha e caixa pequena. O número do som e do INST não muda; um projeto antigo com VIOLA abre com os knobs que tinha (o corpo baixo).
 * Nota grave (abaixo de ~fá2) usa as duas linhas como uma só corda comprida. 4 vozes por faixa, na memória dos motores. */
#ifndef AC_DIV
#define AC_DIV                                    /* o FM-1 divide 64 por 32 bits: sempre por aqui (64 por 64 não existe nele) */
static __attribute__((noinline)) uint64_t ac_div(uint64_t a, uint32_t b) { return a / b; }
static int32_t ac_sdiv(int64_t a, uint32_t b) { return a < 0 ? -(int32_t)ac_div((uint64_t)-a, b) : (int32_t)ac_div((uint64_t)a, b); }
#endif
#define CD_LINE 512u
#define CD_POLY 4u
typedef struct { int32_t x1, y1, lp; int16_t err, n; } cd_str_t;
typedef struct {
    int16_t line[2][CD_LINE];
    cd_str_t s[2];
    uint32_t inc;                                 /* a afinação para a qual os coeficientes foram feitos */
    int32_t b[4][2];                              /* a caixa */
    int16_t eta[2];
    uint16_t lpk[2], loss[2];
    uint16_t w;
    uint8_t uma, inst;
    int32_t tac, nst, ant;
} cd_voz_t;
typedef struct { cd_voz_t v[CD_POLY]; } cd_part_t;
static cd_part_t *cd_of(const track_t *t) { return (cd_part_t *)eng_arena_of(t, ENGI_CORDAS); }

/* 0.5: oito tipos. O KNOB 1 da tela VCO só oferece NYLON, STEEL e BABY (params.c CD_FAMILIA); os outros são dos presets (viola, cavaco,
 * tres, requinto, baby bass) e os números guardados não mudam. BABY (7) é novo: caixa pequena e corda curta, perto do ukulele. O 6, que
 * se chamava BABY, é o baixo de salsa (BAIXO). A VIOLA voltou a ser deste motor (era a corda do PHYS): cinco pares de verdade, os graves
 * em oitava, com unha */
static const char *const N_CD_INST[] = {"NYLON", "STEEL", "VIOLA", "CAVAQ", "TRES", "REQUI", "BAIXO", "MINI"};
#define CD_NINST 8u
#define CD_BABY 6u                                /* (o baixo: roda na metade da taxa) */
typedef struct {
    uint8_t d0, dh;                               /* perda do fundamental e dos agudos, dB/s (dh: em ~2 kHz) */
    uint8_t mix2, d2;                             /* nível da segunda corda (Q7) e quanto ela perde a mais (Q4) */
    int8_t det;                                   /* desafinação da segunda corda, 1/4096 por passo */
    uint8_t dedo;                                 /* arredonda o degrau do dedo */
    uint8_t reto;                                 /* som direto da corda (Q7) */
    uint8_t oitava;                               /* abaixo desta nota o par é oitavado (viola) */
    uint8_t vol;
    uint8_t tac;                                  /* o estalo da palheta na caixa */
} cd_inst_t;
static const cd_inst_t CD_INST[CD_NINST] = {
    {10, 50, 60, 26, 2, 56, 46, 0, 16, 4}, {5, 5, 64, 24, 4, 0, 140, 0, 4, 80}, {7, 4, 118, 17, 9, 2, 100, 59, 4, 255}, {17, 24, 90, 24, 5, 8, 66, 0, 13, 90},
    {9, 20, 112, 18, 10, 10, 66, 62, 12, 70}, {6, 13, 76, 22, 9, 8, 92, 0, 13, 40}, {15, 70, 0, 16, 0, 54, 88, 0, 16, 60}, {26, 14, 50, 26, 2, 6, 100, 0, 6, 50}};
#include "cordas_caixa.h"                         /* CD_CAIXA[instrumento][modo] = {2 r cos w, r^2, ganho de pico} (Q28): caixa.py */

POR_NOTA static void cd_coef(cd_voz_t *V, const int16_t *p, uint32_t inc)
{
    const cd_inst_t *I = &CD_INST[V->inst];
    uint32_t meia = V->inst == CD_BABY, j, hz16;
    V->inc = inc;
    inc <<= meia;
    hz16 = (uint32_t)(((uint64_t)inc * 44100u) >> 28);                                    /* Hz Q4 (em dobro, se na metade da taxa) */
    uint32_t sus = px_exp2((64 - p[P_E3]) * 2048), bri = px_exp2((64 - p[P_E2]) * 2400);
    for (j = 0; j < 2u; j++) {
        uint32_t in2 = j ? inc + (uint32_t)((int32_t)(inc >> 12) * I->det * (p[P_E4] + 16) / 80) : inc, per, q, pq, tau, d;
        int32_t sn, cs;
        if (j && I->oitava && (inc >> 10) < (pitch_inc(I->oitava * 16u) >> 10))
            in2 <<= 1;
        per = (uint32_t)ac_div((uint64_t)1 << 48, in2);                                      /* período, Q16 */
        q = (uint32_t)ac_div((uint64_t)I->dh * bri * 45u, hz16);                              /* p / (1 - p)^2, Q16 */
        q >>= meia;
        q = q > (6u << 16) ? 6u << 16 : q + 1500u;
        pq = (uint32_t)ac_div(((uint64_t)(2u * q + 65536u) - px_isqrt64((uint64_t)(4u * q + 65536u) << 16)) << 16, 2u * q);   /* p, Q16 */
        V->lpk[j] = (uint16_t)(65535u - pq);
        d = (uint32_t)((ac_div((uint64_t)I->d0 * sus * (j ? I->d2 : 16u), hz16) * (59u << meia)) >> 5);   /* 1 - g, Q20: 0,1151 x dB/s / Hz */
        V->loss[j] = (uint16_t)(d > 65535u ? 65535u : d);
        sn = px_m(px_sin(in2) >> 14, (int32_t)pq, 16);                                    /* atraso do filtro: atan2(p sen w, 1 - p cos w) / w */
        cs = 65536 - px_m(px_sin(in2 + 0x40000000u) >> 14, (int32_t)pq, 16);
        tau = (uint32_t)(((uint64_t)px_atan2t(sn << 13, cs << 13) * per) >> 32);
        d = per - tau - 19661u;                                                           /* a parte inteira deixa 0,3 .. 1,3 ao passa-tudo */
        if ((d >> 16) > 2u * CD_LINE - 4u)
            d = (2u * CD_LINE - 4u) << 16;
        V->s[j].n = (int16_t)(d >> 16);
        d = (d & 0xFFFFu) + 19661u;
        V->eta[j] = (int16_t)ac_sdiv((65536 - (int32_t)d) * 32767LL, 65536u + d);
    }
}

POR_NOTA static void cd_note_on(track_t *t, voice_t *v)
{
    cd_part_t *P = cd_of(t);
    const int16_t *p = t->p;
    uint32_t i = (uint32_t)(v - t->v), j, k, novo = !v->env && !v->env_out, qi = (uint32_t)p[P_E0] % CD_NINST, bb = qi == CD_BABY;
    cd_voz_t *V;
    int32_t st = 0x3C6EF35 + (int32_t)v->age * 7919;
    if (!P || i >= CD_POLY)
        return;
    V = &P->v[i];
    novo |= V->inst != qi;
    V->inst = (uint8_t)qi;
    if (novo || V->uma != (((1u << 31) / (pitch_inc((uint32_t)clamp(v->pitch16, 0, 2047)) >> 1) >> bb) > CD_LINE - 8u)) {
        uint32_t *z = (uint32_t *)V;
        for (j = 0; j < sizeof *V / 4u; j++)
            z[j] = 0;
        V->inst = (uint8_t)qi;
    }
    V->tac = CD_INST[qi].tac * (p[P_E5] + 24) * (40 + v->vel) >> 3;
    V->nst = st | 1;
    cd_coef(V, p, pitch_inc((uint32_t)clamp(v->pitch16, 0, 2047)));
    V->uma = V->s[0].n >= (int16_t)(CD_LINE - 4u);
    for (j = 0; j < (V->uma ? 1u : 2u); j++) {                                            /* a corda puxada, solta de uma vez */
        const cd_inst_t *I = &CD_INST[V->inst];
        uint32_t n = (uint32_t)V->s[j].n, pk = n * (uint32_t)(12 + p[P_E1]) / 280u + 1u, msk = V->uma ? 2u * CD_LINE - 1u : CD_LINE - 1u;
        int16_t *L = V->line[j];
        int32_t a = 0, b = 0, hi = (int32_t)(30000u - 30000u * pk / n), lo = hi - 30000;
        int32_t f = 34 - ((I->dedo * (190 - p[P_E5])) >> 8) + (v->vel >> 4) + (int32_t)(6000u / n);   /* polpa: lento; unha ou força: rápido */
        f = clamp(f, 5, 60);
        int32_t nz = 0;
        for (k = 0; k < n; k++) {
            uint32_t at = (V->w + CD_LINE * 2u - n + k) & msk;
            int32_t x = k < pk ? hi : lo;
            if (k < 90u) {
                nz = qi == 2u && (k & 1u) ? -nz : (int32_t)noise32(&st) >> 18;            /* (0.5, viola: aos pares, um para cada lado: a raspada não deixa a corda fora do centro) */
                x += nz * (int32_t)(90u - k) * (p[P_E5] + 20) >> 13;                       /* a unha raspa */
            }
            a += ((x - a) * f) >> 6;
            b += ((a - b) * f) >> 6;
            L[at] = (int16_t)clamp((L[at] >> 2) + b, -32000, 32000);
        }
    }
}

static void cd_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    cd_part_t *P = cd_of(t);
    uint32_t i, j, vi = (uint32_t)(v - t->v), w;
    int32_t s[CTL], body = t->p[P_E6];
    const cd_inst_t *I;
    cd_voz_t *V;
    if (!P || vi >= CD_POLY)
        return;
    if (n > CTL)
        n = CTL;
    V = &P->v[vi];
    I = &CD_INST[V->inst];
    if (V->inst == CD_BABY)
        n >>= 1;
    if (V->inc != m->inc)
        cd_coef(V, t->p, m->inc);
    w = V->w;
    for (j = 0; j < (V->uma ? 1u : 2u); j++) {
        cd_str_t *S = &V->s[j];
        int16_t *L = V->line[j];
        uint32_t msk = V->uma ? 2u * CD_LINE - 1u : CD_LINE - 1u, q = w, dl = (uint32_t)S->n;
        int32_t x1 = S->x1, y1 = S->y1, lp = S->lp, er = S->err, eta = V->eta[j], k1 = V->lpk[j], ls = V->loss[j], g = j ? I->mix2 : 127;
        if (dl > msk - 2u)
            dl = msk - 2u;
        for (i = 0; i < n; i++, q++) {
            int32_t x = L[(q - dl) & msk] << 8, y = x1 + px_m(x - y1, eta, 15), z;
            x1 = x;
            y1 = y;
            lp += px_m(y - lp, k1, 16);
            z = lp - px_m(lp, ls, 20) + er;
            L[q & msk] = (int16_t)(z >> 8);
            er = z & 255;                                                                 /* o resto volta na próxima: a nota morre inteira */
            s[i] = (j ? s[i] : 0) + (((z >> 4) * g) >> 7);                                /* Q4 */
        }
        S->x1 = x1, S->y1 = y1, S->lp = lp, S->err = (int16_t)er;
    }
    V->w = (uint16_t)((w + n) & (2u * CD_LINE - 1u));
    if (V->inst == CD_BABY) {                                                              /* de volta à taxa inteira: uma reta entre as amostras */
        int32_t u, prox;
        for (i = n; i-- > 0u;)
            prox = s[i], s[2u * i + 1u] = prox, s[2u * i] = (prox + (i ? s[i - 1u] : V->ant)) >> 1;
        u = s[2u * n - 1u], V->ant = u;
        n <<= 1;
    }
    {
        int32_t y[CTL];
        for (i = 0; i < n; i++)
            y[i] = (s[i] * I->reto) >> 7;
        if (V->tac > 64) {                                                                /* a palheta bate: um pouco direto, o resto pela caixa */
            int32_t k = V->tac;
            for (i = 0; i < n; i++, k -= k >> 7) {
                int32_t z = ((int32_t)noise32(&V->nst) >> 16) * (k >> 5) >> 9;
                s[i] += z;
                y[i] += z >> 4;
            }
            V->tac = k;
        }
        for (j = 0; j < 4u; j++) {                                                        /* os modos da caixa */
            const int32_t *c = CD_CAIXA[V->inst][j];
            int32_t a = V->b[j][0], b = V->b[j][1], g = (int32_t)(((int64_t)c[2] * body) >> 6);
            for (i = 0; i < n; i++) {
                int32_t z = px_m(c[0], a, 28) - px_m(c[1], b, 28) + px_m(s[i], g, 20);    /* 8 bits a mais */
                b = a;
                a = z;
                y[i] += z >> 8;
            }
            V->b[j][0] = a, V->b[j][1] = b;
        }
        for (i = 0; i < n; i++)
            out[i] += voice_amp(soft_knee((y[i] * I->vol) >> 7, 24000), m, i) << 1;
    }
}

static const preset_t CORDAS_PRESETS[] = {
    /* nome, {INST, PICK, BRIT, SUST, PAIR, NAIL, BODY, -}, {A D S R} */
    {"VIOLAO", {0, 50, 64, 64, 64, 50, 64, 0}, {0, 100, 127, 54}, 0, 0, FX(0, 0, 0, 24)},
    {"VIOLAO ACO", {1, 40, 64, 64, 64, 80, 60, 0}, {0, 100, 127, 54}, 0, 0, FX(0, 0, 0, 24)},
    {"VIOLA", {2, 16, 127, 84, 76, 24, 16, 0}, {0, 100, 127, 56}, 0, 0, FX(0, 20, 12, 30)},   /* 0.5: os pares deste motor */
    {"CAVACO", {3, 30, 72, 64, 64, 110, 74, 0}, {0, 100, 127, 48}, 0, 0, FX(0, 0, 0, 18)},
    {"TRES CUB", {4, 26, 74, 64, 64, 104, 64, 0}, {0, 100, 127, 50}, 0, 0, FX(0, 0, 0, 20)},
    {"REQUINTO", {5, 30, 80, 72, 80, 90, 50, 0}, {0, 100, 127, 52}, 0, 0, FX(0, 30, 10, 26)},
    {"BABY BASS", {6, 56, 64, 64, 0, 40, 70, 0}, {0, 100, 127, 46}, 0, 1, FX(0, 0, 0, 6)},
    {"VIOLAO 7C", {0, 34, 78, 70, 64, 84, 60, 0}, {0, 100, 127, 48}, 0, 0, FX(0, 0, 0, 18)},
    {"VIOLAO RIT", {0, 44, 58, 34, 64, 60, 76, 0}, {0, 100, 127, 42}, 0, 0, FX(0, 0, 0, 16)},
};
static const engine_t ENG_CORDAS = {
    .name = "CORDAS", .page_title = {"CORD", "CORP"},
    .edit = {{"INST", F_ENUM, 0, CD_NINST - 1, 0, N_CD_INST, 0}, {"PICK", F_PCT, 0, 127, 50, 0, 0}, {"BRIT", F_PCT, 0, 127, 64, 0, 0}, {"SUST", F_PCT, 0, 127, 64, 0, 0},
             {"PAIR", F_PCT, 0, 127, 64, 0, 0}, {"NAIL", F_PCT, 0, 127, 50, 0, 0}, {"BODY", F_PCT, 0, 127, 64, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}},
    .presets = CORDAS_PRESETS, .npresets = NELEM(CORDAS_PRESETS), .note_on = cd_note_on, .render = cd_render,
    .fil_page = -1, .color = 0xFD20, .macro = {P_E1, P_E2, P_E3, P_E6}, .poly = CD_POLY,
};
