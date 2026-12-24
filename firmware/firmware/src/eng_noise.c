/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* NOISE: from analog-style noise to shift-register noise, through a resonant filter.
 *
 * MODE picks the source:
 *   ANLG  xorshift white noise, plus random impulses (DENS: their density, 0 = none)
 *   DUST  the impulses only: crackle, drops (through a resonant filter)
 *   LFSR  a long shift register (LEN: 23 down to 7 bits) clocked CLK semitones above the key
 *   META  one cycle of a short register sequence per period of the key (LEN: which one): a metallic tone
 * COLR tilts the source from white (0) through pink (64, -3 dB/oct) to brown (127, -6 dB/oct).
 * FREQ / RES: a trapezoidal SVF that morphs from low-pass (RES 0) to a narrow band-pass (RES 127);
 * TRK key-tracks FREQ (127 = one semitone a semitone, around C4). DRFT: a slow random wander of FREQ
 * (and the clock), the level following it. CRSH (ANLG, DUST): sample-and-hold and fewer bits.
 * The track's FLT moves FREQ, SHP moves COLR, PIT the key (so FREQ with TRK, and the clock).
 *
 * State: s[0] s[1] the filter, s[2] the random generator (seeded by the note and the unison detune: a
 * note from silence sounds the same each time), s[3] the drift target and its countdown, s[4..6] the pink
 * poles, s[7] the brown pole; ph[0] the clock phase (LFSR, META) or the hold count (CRSH), ph[1] the
 * register, the held sample or META's DC blocker, ph[2] the drift. */
static const char *const N_NOISE_MODE[] = {"ANLG", "DUST", "LFSR", "META", "RAIN", "TEMPESTADE"};
enum { NZ_ANLG, NZ_DUST, NZ_LFSR, NZ_META, NZ_RAIN, NZ_TEMP };
/* (RainFM 0.5, etapa 10a) RAIN: gotas separadas, no lugar dos cliques de uma amostra (o chiado). Cada nota tem a sua chuva: até três GOTAS
 * soando, cada uma com a hora, o tamanho, o tom e o lado sorteados (a grande é mais grave e dura mais): um TIQUE de ruído e uma senoide que sobe
 * um pouco e some. Por baixo, o CORPO (ruído pela COR e pelo filtro), bem baixo. ALTURA, SEGUE e PASSEIO movem o filtro e o tom das gotas juntos:
 * tecla grave, gota grossa e rara; aguda, fina e muita. KNOBS: PINGOS (quantas), ABAFA (corpo e tique), ALTURA, PERTO (gotas contra o corpo).
 * O lado vai em rn_lado, que fx.c mix_part_run soma à esquerda e tira da direita.
 * TEMPESTADE (no lugar da GOTEIRA, o mesmo número): a mesma chuva, cheia e com grave, sem áudio guardado. O CORPO leva pingos soltos (o fundo
 * deixa de ser um ruído parado) e tem lado; a RAJADA (PASSEIO, três vezes mais forte) mexe junto no volume, no brilho e em quantas gotas caem;
 * o TROVÃO é longe e raro: uma vez por faixa, de 16 em 16 s ou mais, cada um com outra força e outro desenho */
#ifndef RN_TROVAO
#define RN_TROVAO 1
#endif
#define RN_G 3u                                         /* gotas ao mesmo tempo, por voz */
static const struct {
    int8_t corte, cor;                                  /* o filtro do corpo, contra ALTURA, e a cor dele, contra ABAFA */
    uint8_t corpo;                                      /* o volume do corpo */
    uint8_t gotas;                                      /* GOTAS por segundo (com PINGOS em 105, no dó central) */
    int16_t tom, varia;                                 /* o tom da maior contra ALTURA e quanto sobe até a menor, em 1/16 de semitom */
    uint8_t voltas, sobe;                               /* em quantas voltas some (x 1/8), e quanto o tom sobe (menor, mais) */
    uint8_t tique, gota;                                /* o volume do tique e o da senoide */
} RN_CHUVA[] = {
    {0, 30, 27, 9, 0, 260, 66, 15, 118, 124},    /* RAIN, no telhado */
    {-10, 0, 92, 20, -160, 300, 60, 15, 60, 38},    /* TEMPESTADE */
};
static struct { int32_t falta, z; struct { uint32_t fase, passo; int32_t v, m, n, lado; } g[RN_G]; } rn_voz[NTRK + 1][NVOICE];
#if RN_TROVAO
static struct { uint32_t quando; voice_t *v; int32_t f, alvo, a, b, e; } rn_tr[NTRK + 1] __attribute__((section(".lowram")));   /* o trovão da faixa: a hora do próximo, a voz que o leva, a força */
#endif
static uint32_t nz_modo(const track_t *t)               /* os projetos de antes guardam o RAIN como DUST, no preset 1 */
{
    return t->p[P_E0] == NZ_DUST && t->preset == 1u ? NZ_RAIN : (uint32_t)t->p[P_E0];
}
static const char *const N_NOISE_LONG[] = {"L23", "L20", "L17", "L15", "L13", "L11", "L9", "L7", 0};
static const char *const N_NOISE_META[] = {"127", "127B", "93", "63", "63B", "31", "15", "7", 0};
static const param_desc_t NOISE_LONG = {"LEN", F_INT, 0, 127, 0, N_NOISE_LONG, 0};   /* = edit[5] but the names */
static const param_desc_t NOISE_META = {"LEN", F_INT, 0, 127, 0, N_NOISE_META, 0};
static const param_desc_t NOISE_CLK = {"CLK", F_INT, 0, 127, 0, 0, "st"};           /* = edit[7]: above the key */

/* Galois taps of the long registers (maximal length: 2^n - 1 clocks) */
static const uint32_t NOISE_TAPS[8] = {0x420000u, 0x90000u, 1u << 16 | 1u << 13, 0x6000u, 0x100Du, 0x500u, 0x110u, 0x60u};

/* META: one period of a register's output bit (bit i of the words, from the state 1), its length,
 * and the levels of a 1 and a 0 (no DC, the larger at 16384). 7-bit taps 0x60 and 0x78, the 15-bit
 * register with its feedback from bits 0 and 6 (period 93), 6-bit 0x30 and 0x2D, 5-bit, 4-bit, 3-bit */
static const struct { uint32_t w[4]; uint8_t len; int16_t hi, lo; } NOISE_SEQ[8] = {
    {{0xD13C50C1u, 0x91C2F95Cu, 0xA58DED6Cu, 0x01FD533Bu}, 127, 16128, -16384},
    {{0xDBD165F1u, 0x9E46A1FDu, 0x84C15692u, 0x019B1CEBu}, 127, 16128, -16384},
    {{0x41008001u, 0x00492402u, 0x00824824u, 0x00000000u}, 93, 16384, -3404},
    {{0x27179461u, 0x03F566EDu, 0x00000000u, 0x00000000u}, 63, 15872, -16384},
    {{0x75A6C487u, 0x02FCA8CFu, 0x00000000u, 0x00000000u}, 63, 15872, -16384},
    {{0x05763E69u, 0x00000000u, 0x00000000u, 0x00000000u}, 31, 15360, -16384},
    {{0x00000F59u, 0x00000000u, 0x00000000u, 0x00000000u}, 15, 14336, -16384},
    {{0x0000001Du, 0x00000000u, 0x00000000u, 0x00000000u}, 7, 12288, -16384},
};

static const param_desc_t *noise_desc(const track_t *t, uint32_t k)
{
    int32_t mode = t->p[P_E0];
    if (mode > NZ_META)
        return 0;
    if (k == 5u && mode >= NZ_LFSR)
        return mode == NZ_LFSR ? &NOISE_LONG : &NOISE_META;
    if (k == 7u && mode >= NZ_LFSR)
        return &NOISE_CLK;
    return 0;
}

/* phase increment of pitch p (1/16 semitone) past the table's top, up to one step a sample */
static uint32_t noise_inc(int32_t p)
{
    uint32_t sh = 0, inc;
    while (p > 2047) {
        p -= 192;
        sh++;
    }
    inc = pitch_inc((uint32_t)clamp(p, 0, 2047));
    return sh && inc >= 0x80000000u >> (sh - 1u) ? 0xFFFFFFFFu : inc << sh;
}
/* (after 2.8.3) the same, unbounded (Q32: 2^32 = one clock a sample). LFSR: a clock past the sample rate steps the
 * register more than once a sample (the sequence read further on, as the register would be at that time): its pitch
 * goes on rising with the keys. It used to stop at one step a sample, so every note above it played the same pitch
 * (NZ ARCADE: TONE +84 semitones, the whole upper half of the keyboard; clipper-fm1 #10) */
static uint64_t noise_inc64(int32_t p)
{
    uint32_t sh = 0;
    while (p > 2047) {
        p -= 192;
        sh++;
    }
    return (uint64_t)pitch_inc((uint32_t)clamp(p, 0, 2047)) << (sh < 20u ? sh : 20u);
}
#define NZ_STEPS_MAX 64u                              /* register steps a sample at most (64 x 44.1 kHz) */

static uint32_t isqrt32(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

POR_NOTA static void noise_note_on(track_t *t, voice_t *v)
{
    uint32_t seed = (v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;   /* UNISON: each its own */
    if (nz_modo(t) >= NZ_RAIN) {                      /* cada nota, a sua chuva: outra sorte a cada toque, e a primeira gota em até 60 ms */
        __typeof__(&rn_voz[0][0]) R = &rn_voz[t - trk][v - t->v];
        static uint32_t vez;
        seed ^= ++vez * 0x85EBCA6Bu;
        memset(R, 0, sizeof *R);
        R->falta = 1 + (int32_t)(seed * 0x9E3779B9u >> 26) * 5 / 4;
#if RN_TROVAO
        if ((int32_t)(rn_tr[t - trk].quando - fm1_ms) < 3000)      /* nunca em cima da nota: de 3 a 11 s depois */
            rn_tr[t - trk].quando = fm1_ms + 3000u + (seed >> 19);
#endif
    }
    v->s[0] = v->s[1] = 0;
    v->s[2] = (int32_t)(seed ? seed : 1u);
    v->s[3] = 0;                                      /* a new drift target at once */
    v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->ph[2] = 0;
}

static void noise_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t mode = nz_modo(t), chuva = mode >= NZ_RAIN, real = mode == NZ_TEMP, sel = ((uint32_t)p[P_E5] >> 4) & 7u, i;
    int32_t res = p[P_E3], drft = real ? clamp(p[P_E6] * 3, 0, 127) : p[P_E6], crsh = mode < NZ_LFSR || chuva ? p[P_E7] : 0;
    __typeof__(&RN_CHUVA[0]) C = &RN_CHUVA[real];
    __typeof__(&rn_voz[0][0]) R = &rn_voz[t - trk][v - t->v];
    int32_t ic1 = v->s[0], ic2 = v->s[1], rng = v->s[2], b0 = v->s[4], b1 = v->s[5], b2 = v->s[6], br = v->s[7];
    uint32_t ph = v->ph[0], reg = v->ph[1];         /* state in locals: out[] may alias v->s[] */
    int32_t drift = (int32_t)v->ph[2], d16 = 0, gain = 32767, gq, colr, cut, k, a1, a2, a3, g, bpg, mix, cf, thr = 0, tom = 0;
    uint32_t inc = 0, taps = NOISE_TAPS[sel];
    int32_t some[RN_G], *lado = 0;
#if RN_TROVAO
    __typeof__(&rn_tr[0]) T = 0;
#endif
    uint64_t inc64 = 0;                               /* (after 2.8.3) LFSR: its clock, Q32, past the sample rate too */
    /* drift: a new random target every 0.7..3 s, followed with a 0.7 s lag */
    if (drft) {
        int32_t tg = v->s[3] >> 16, cnt = v->s[3] & 0xFFFF;
        if (--cnt <= 0) {
            uint32_t r = noise32(&rng);
            tg = (int32_t)(r >> 16) - 32768;
            cnt = 1024 + (int32_t)(r & 3071u);
        }
        v->s[3] = (int32_t)((uint32_t)tg << 16 | (uint32_t)cnt);
        drift += ((tg << 4) - drift) >> 10;           /* Q19 */
        d16 = ((drift >> 11) * drft * drft) >> 14;    /* up to about +-16 semitones */
        gain = 32767 - ((((32767 - (drift >> 4)) >> 1) * drft) >> 8);   /* down to -6 dB as it falls */
    }
    /* COLR (+ SHP), 0..127 << 8: white -> pink -> brown */
    colr = clamp((p[P_E1] << 8) + m->shape - (64 << 8) + (chuva ? C->cor * 256 : 0), 0, 127 << 8);
    cf = colr <= (64 << 8) ? colr << 1 : ((colr - (64 << 8)) * 520) >> 8;   /* the crossfade, Q15 */
    /* FREQ (+ FLT), key-tracked by TRK around C4, the drift: SVF cutoff units (256 an index, 0.86 st) */
    cut = (p[P_E2] << 8) + m->cutoff + (((m->pitch16 - 60 * 16) * p[P_E4] * 151) >> 10) + ((d16 * 4785) >> 8);
    if (chuva) {
        tom = (cut * 55 >> 10) + C->tom + (30 - p[P_E1]) * 3;   /* ABAFA: gota mais grave e mais curta */
        cut += C->corte * 256;
        if (real)                                     /* ABAFA fecha o filtro: o corpo sai do ruído branco, sem a conta da cor (e br, que é dela, guarda o lado) */
            colr = 0, cut -= p[P_E1] * 64;
        res = 0;
    }
    cut = clamp(cut, 0, 127 << 8);
    g = SVF_G[cut >> 8];
    if (cut < (127 << 8))
        g += ((SVF_G[(cut >> 8) + 1] - g) * (cut & 255)) >> 8;
    k = 8192 - res * 7800 / 127;                      /* damping, Q12: 2.0 .. 0.1 */
    a1 = (int32_t)((4096u << 13) / (uint32_t)(4096 + ((g * (g + k)) >> 12)));
    a2 = (a1 * g) >> 12;
    a3 = (a2 * g) >> 12;
    bpg = (int32_t)isqrt32((uint32_t)k << 12);        /* band-pass x 1.5 sqrt(damping): its level holds with the Q */
    mix = res * 258;                                  /* low-pass -> band-pass, Q15 */
    {   /* level: make up most of what the filter takes from white noise (less for pink and brown), +12 dB for
         * the sparse DUST, the drift's level; Q12, mk in 1/256 octave: 2^(mk / 256), at most x 16 */
        int32_t wf = 32767 - ((colr * 230) >> 8), mk = (((((127 << 8) - cut) >> 8) * 7) * wf) >> 15;
        mk += 214 + (mode == NZ_DUST ? 512 : 0);
        if (mk > 1279)
            mk = 1279;
        gq = (4096 + ((mk & 255) << 4)) << (mk >> 8);
        gq = (gq * (gain >> 3)) >> 12;
        if (gq > 65535)
            gq = 65535;
    }
    if (mode <= NZ_DUST && p[P_E5]) {      /* impulses: 1 .. 2000 a second */
        uint32_t e = (uint32_t)p[P_E5] * 22u, r = 1u << (e >> 8);   /* 2^(DENS * 11 / 127), Q8 fraction */
        r += (r * (e & 255u)) >> 8;
        thr = (int32_t)((r * 97391u) >> 16);          /* per 2^16 of a sample: rate * 65536 / FS, Q16 */
    }
    if (mode == NZ_LFSR) {
        uint32_t mask = taps;                         /* the register's own bits (MODE / LEN changes) */
        inc64 = noise_inc64(m->pitch16 + p[P_E7] * 16 + d16);
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        mask |= mask >> 8;
        mask |= mask >> 16;
        if (!(reg & mask))                            /* a new note: the register from the note's seed */
            reg = (uint32_t)rng | 1u;
        reg &= mask;
    } else if (mode == NZ_META) {
        inc = p[P_E7] || d16 ? noise_inc(m->pitch16 + p[P_E7] * 16 + d16) : m->inc;
    }
    if (chuva) {
        uint32_t e = (uint32_t)p[P_E5] * 16u, r = 256u << (e >> 8), k = (uint32_t)(dono(t) - trk) % NPART;
        lado = rn_lado[k], rn_tem[k] = 1;
        gq = (gq * C->corpo >> 8) * (208 - p[P_E3]) >> 7;
        uint32_t raj = real ? 300u + (uint32_t)(drift >> 12) : 256u;        /* a rajada: volume, gotas e pingos soltos do corpo sobem juntos */
        gq = gq * (int32_t)raj >> 8;
        thr = (int32_t)raj * p[P_E5] >> 8;
#if RN_TROVAO
        T = &rn_tr[t - trk];
        if (real) {
            uint32_t z = noise32(&rng);
            if ((int32_t)(fm1_ms - T->quando) >= 0)       /* outro trovão, com esta voz: a força e a espera sorteadas */
                T->v = v, T->f = (int32_t)(1u << 19 | z >> 13), T->quando = fm1_ms + 16000u + (z & 32767u);
            if (T->v == v) {                              /* some em 3 s, e rola: outra força a cada 0,1 s, mais ou menos */
                T->f -= T->f >> 12;
                if (!(z & 127u))
                    T->alvo = (T->f >> 12) * (int32_t)(z >> 24);
            }
        }
#endif
        if (--R->falta <= 0) {                        /* uma gota nova, no lugar da mais fraca */
            uint32_t z = noise32(&rng), a = z >> 24, c = z >> 16 & 255u, d = z >> 8 & 255u, j = 0;
            int32_t f = (64 + (int32_t)(a * a >> 8)) * ((p[P_E3] * p[P_E3] >> 6) + 1);
            r = (r + (r * (e & 255u) >> 8)) * C->gotas * raj >> 16;
            R->falta = 12 + (int32_t)(((real ? 24u + (c * c * c >> 14) : 40u + (c * c * 3u >> 8)) * 480u / r) * 960u / (uint32_t)(m->pitch16 | 1));   /* irregular: de colada a três vezes a média */
            for (i = 1; i < RN_G; i++)
                if (R->g[i].v < R->g[j].v)
                    j = i;
            R->g[j].fase = 0, R->g[j].m = 0;
            R->g[j].passo = pitch_inc((uint32_t)clamp(tom + (C->varia * (int32_t)(510u - a - a + d) >> 9), real * 640, 2047));
            R->g[j].v = f * C->gota >> 1;
            R->g[j].n = (f * C->tique >> 8) * (140 - p[P_E1]) >> 6;
            R->g[j].lado = (int32_t)(z & 255u) - 128;
        }
        for (i = 0; i < RN_G; i++)
            some[i] = (int32_t)((R->g[i].passo >> 13) * (uint32_t)(34 + p[P_E1]) / (C->voltas * 64u)) + 1;
    }
    for (i = 0; i < n; i++) {
        int32_t w, x, v1, v2, v3, y;
        switch (mode) {
        case NZ_RAIN: {
            uint32_t r = noise32(&rng);
            w = (int32_t)(r >> 17) - 16384;
            break;
        }
        case NZ_TEMP:
        case NZ_DUST:
        case NZ_ANLG: {
            uint32_t r = noise32(&rng);
            w = mode != NZ_DUST ? (int32_t)(r >> 17) - 16384 : 0;
            if ((int32_t)(r & 0xFFFFu) < thr) {       /* an impulse, random size and sign */
                int32_t a = 8192 + (int32_t)((r >> 18) & 0x7FFFu);
                if (real)
                    a *= 3;
                w += (r & 0x20000u) ? a : -a;
            }
            break;
        }
        case NZ_LFSR: {
            uint64_t a = (uint64_t)ph + inc64;
            uint32_t ns = (uint32_t)(a >> 32) < NZ_STEPS_MAX ? (uint32_t)(a >> 32) : NZ_STEPS_MAX;
            ph = (uint32_t)a;
            while (ns--)                               /* (after 2.8.3: as many steps as clocks in this sample) */
                reg = (reg >> 1) ^ (-(reg & 1u) & taps);
            w = (reg & 1u) ? 12000 : -12000;
            break;
        }
        default: {
            uint32_t j = ((ph >> 16) * NOISE_SEQ[sel].len) >> 16;
            ph += inc;
            w = (NOISE_SEQ[sel].w[j >> 5] >> (j & 31u)) & 1u ? NOISE_SEQ[sel].hi : NOISE_SEQ[sel].lo;
            break;
        }
        }
        x = w;
        if (colr) {                                   /* pink: three leaky poles (Kellet), brown: a leaky integrator */
            int32_t pk;
            b0 = clamp(((b0 * 32690) >> 15) + ((w * 3245) >> 15), -65535, 65535);   /* (after 2.8.3: bounded: a held */
            b1 = clamp(((b1 * 31555) >> 15) + ((w * 9716) >> 15), -65535, 65535);   /* LFSR level grew them past 2^31 / 32690) */
            b2 = ((b2 * 18678) >> 15) + ((w * 17247) >> 14);
            pk = (b0 + b1 + b2 + ((w * 6055) >> 15)) >> 2;
            if (colr <= (64 << 8)) {
                x = w + mulq15(pk - w, cf);
            } else {
                br = clamp(((br * 32580) >> 15) + ((w * 3480) >> 15), -65535, 65535);
                x = pk + mulq15(br - pk, cf);
            }
        }
        /* the SVF (dsp.c tsvf_lp, with the band-pass), rounded: at low cutoffs the floor of the shifts
         * walked the integrators off zero (DC) */
        v3 = x - ic2;
        v1 = (a1 * ic1 + a2 * v3 + 4096) >> 13;
        v2 = ic2 + ((a2 * ic1 + a3 * v3 + 4096) >> 13);
        ic1 = clamp(2 * v1 - ic1, -150000, 150000);
        ic2 = clamp(2 * v2 - ic2, -150000, 150000);
        v1 = (v1 * bpg * 3) >> 13;
        y = v2 + (((v1 - v2) * (mix >> 3)) >> 12);
        y = ((y >> 4) * gq) >> 8;
        if (chuva) {
            uint32_t j;
            int32_t l = 0;
            R->z += (w - R->z) >> 2;
            if (real) {
                br += ((rng & 0x7FFF) - 16384 - br) >> 4;     /* o lado do corpo */
                l = br * (gq >> 4) >> 9;
#if RN_TROVAO
                if (T->v == v) {
                    T->a += (w * 16 - T->a) >> 5, T->b += (T->a - T->b) >> 5, T->e += (T->alvo - T->e) >> 13;
                    y += (T->b >> 4) * (T->e >> 6) * 5 >> 7;
                }
#endif
            }
            for (j = 0; j < RN_G; j++) {
                __typeof__(&R->g[0]) G = &R->g[j];
                int32_t o;
                if (!((G->v | G->m) >> 10))
                    continue;                         /* já sumiu */
                G->m += (G->v - G->m) >> (4u + real);
                G->v -= (G->v >> 4) * some[j] >> 12;
                G->n -= G->n >> 6;
                G->fase += G->passo += G->passo >> C->sobe;
                o = (SINE[G->fase >> 22] * (G->m >> 6) >> 14) + (R->z * G->n >> 14);
                y += o;
                l += o * G->lado >> 7;
            }
            lado[i] += voice_amp(l, m, i);
        }
        y = soft_knee(y, 24000);
        if (mode == NZ_META) {                        /* the knee bends a lopsided tone: a DC blocker, ~14 Hz */
            reg += (uint32_t)(((y << 8) - (int32_t)reg) >> 9);
            y -= (int32_t)reg >> 8;
        }
        if (crsh) {                                   /* hold 1..16 samples, 16 .. 4 bits */
            if ((int32_t)--ph <= 0 || ph > 16u) {
                ph = 1u + (uint32_t)crsh / 8u;
                reg = (uint32_t)(y >> (crsh / 11) << (crsh / 11));
            }
            y = (int32_t)reg;
        }
        out[i] += voice_amp(y, m, i);
    }
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = rng;
    v->s[4] = b0;
    v->s[5] = b1;
    v->s[6] = b2;
    v->s[7] = br;
    v->ph[0] = ph;
    v->ph[1] = reg;
    v->ph[2] = (uint32_t)drift;
}

/* {MODE, COLR, FREQ, RES, TRK, DENS, DRFT, CRSH / CLK} */
static const preset_t NOISE_PRESETS[] = {
    {"VENTO", {NZ_ANLG, 64, 70, 100, 127, 0, 70, 0}, {90, 90, 110, 90}, 0, 0, FX(0, 30, 20, 80)},
    {"RAIN", {NZ_RAIN, 30, 88, 80, 64, 105, 40, 0}, {10, 90, 127, 70}, 0, 0, FX(0, 0, 20, 25)},
    /* a 7-bit register (127 steps) clocked 84 semitones (7 octaves) above the key: one period per key period,
     * a pitched chip-style buzz */
    {"NZ ARCADE", {NZ_LFSR, 0, 127, 0, 127, 112, 0, 84}, {0, 80, 0, 50}, 0, 0, FX(0, 0, 10, 20)},
    {"NZ METAL", {NZ_META, 0, 100, 40, 100, 32, 0, 0}, {0, 75, 40, 60}, 10, 0, FX(0, 20, 30, 45)},
    /* SLOOP 2.5 */
    {"OCEAN", {NZ_ANLG, 100, 50, 20, 0, 0, 110, 0}, {100, 90, 127, 100}, 0, 0, FX(0, 20, 0, 70)},
    {"VINYL", {NZ_DUST, 0, 110, 10, 0, 70, 20, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 10)},
    {"HISS", {NZ_ANLG, 0, 115, 0, 0, 0, 0, 0}, {20, 64, 127, 40}, 0, 0, FX(0, 0, 0, 20)},
    {"RISER", {NZ_ANLG, 30, 60, 110, 127, 0, 0, 0}, {100, 90, 127, 60}, 0, 0, FX(0, 20, 30, 60)},
    {"NZ SNARE", {NZ_ANLG, 20, 90, 30, 64, 0, 0, 0}, {0, 60, 0, 44}, 0, 0, FX(0, 0, 0, 25)},
    {"BITCRUSH", {NZ_ANLG, 40, 90, 40, 64, 0, 0, 100}, {0, 70, 110, 40}, 0, 0, FX(0, 0, 20, 30)},
    {"RADIO", {NZ_LFSR, 20, 70, 90, 64, 0, 60, 48}, {10, 70, 120, 50}, 0, 0, FX(0, 10, 30, 40)},
    {"TEMPESTADE", {NZ_TEMP, 30, 88, 80, 64, 105, 40, 0}, {40, 90, 127, 88}, 0, 0, FX(0, 0, 0, 40)},
};

/* (after Clipper 1.2) UNISON (voice.c unison_spread): the phase moved by r (Q32) and the noise from its own
 * seed (the note's: every voice the same noise at DTUNE 0) */
static void noise_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->s[2] = (int32_t)((uint32_t)v->s[2] ^ r);
    if (!v->s[2])
        v->s[2] = 1;
}

static const engine_t ENG_NOISE = {
    .name = "NOISE",
    .page_title = {"SRC", "MOVE"},
    .edit = {
        {"MODE", F_ENUM, 0, 5, 0, N_NOISE_MODE, 0},
        {"COLR", F_PCT, 0, 127, 64, 0, 0},
        {"FREQ", F_CUTOFF, 0, 127, 80, 0, 0},
        {"RES", F_PCT, 0, 127, 30, 0, 0},
        {"TRK", F_PCT, 0, 127, 64, 0, 0},
        {"DENS", F_PCT, 0, 127, 0, 0, 0},           /* LFSR, META: the register (noise_desc) */
        {"DRFT", F_PCT, 0, 127, 0, 0, 0},
        {"CRSH", F_PCT, 0, 127, 0, 0, 0},           /* LFSR, META: the clock above the key */
    },
    .presets = NOISE_PRESETS,
    .npresets = NELEM(NOISE_PRESETS),
    .note_on = noise_note_on,
    .render = noise_render,
    .fil_page = 0,
    .color = 0xC618,
    .macro = {P_E2, P_E3, P_E1, P_REL},
    .desc = noise_desc,
};
