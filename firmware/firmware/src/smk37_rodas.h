/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reduzida para o chuvaFM */
/* As rodas do SMK-37 PRO, de genkigenki/sloop-fm1 2cfc69409d firmware/src/smk_wheel.h (mesmo formato de calibração na
 * memória). Afinação: leitura crua -> 1/4096 de semitom; a primeira leitura em repouso é o centro, e o centro segue
 * devagar a deriva. Modulação: 0..127, para cima = mais. Sem calibrar, as duas se ajustam sozinhas ao que alcançam;
 * AJUSTE (OCTAVE- + OCTAVE+ ao ligar) ensina o curso. Nada de hardware aqui. */
#pragma once
#include <stdint.h>

#define SMK_PW_DEAD 12            /* raw counts around the centre: no bend (not taught) */
#define SMK_PW_SPAN0 80           /* the range assumed until the wheel goes further (not taught) */
#define SMK_PW_DRIFT_MS 250u      /* the centre follows a resting wheel by one count per this */
#define SMK_MW_LO 485             /* the mod wheel's range assumed until it goes further (not taught) */
#define SMK_MW_HI 615
#define SMK_MW_DEAD 12

/* HARDWARE CALIBRATION's wheels (ui_input.c wheel_setup), kept in the settings (project.c, storage.c OBJ_WCAL);
 * older data, none, or a part out of range: that wheel calibrates itself as before */
#define SMK_WCAL_MAGIC 0x5743u    /* "WC" */
#define SMK_WCAL_EDGE 3           /* the taught ends move in by this: the full travel reaches the full range */
#define SMK_WCAL_MIN 30           /* the least travel (beyond the dead band) that counts as taught */
typedef struct {
    uint16_t magic, pdead;        /* pdead: the pitch wheel's dead band (counts) */
    int16_t plo, pc, phi;         /* pitch: full down, rest, full up (raw) */
    int16_t mrest, mtop;          /* mod: the bottom (its rest) and full up (raw: up reads lower) */
    uint16_t mdead;               /* mod: the dead band above the bottom */
} smk_wcal_t;
_Static_assert(sizeof(smk_wcal_t) == 16u, "the wheels' calibration: 16 bytes in flash");
static smk_wcal_t wcal __attribute__((unused));
static volatile uint8_t wcal_gen; /* changed by a calibration: smk_wheels starts over with it */

static int smk_wcal_pitch_ok(const smk_wcal_t *c)
{
    return c->magic == SMK_WCAL_MAGIC && c->pdead >= 2u && c->pdead <= 40u && c->plo >= 0 && c->phi <= 1023 &&
           c->pc - c->plo >= (int32_t)c->pdead + SMK_WCAL_MIN && c->phi - c->pc >= (int32_t)c->pdead + SMK_WCAL_MIN;
}
static int smk_wcal_mod_ok(const smk_wcal_t *c)
{
    return c->magic == SMK_WCAL_MAGIC && c->mdead >= 2u && c->mdead <= 40u && c->mtop >= 0 && c->mrest <= 1023 &&
           c->mrest - c->mtop >= (int32_t)c->mdead + SMK_WCAL_MIN;
}
static int32_t smk_wcal_dead(int32_t noise)          /* a dead band for the noise seen at rest */
{
    int32_t d = 2 * noise + 6;
    return d < 8 ? 8 : d > 24 ? 24 : d;
}
/* the pitch wheel taught: the readings at rest (lowest, highest), the lowest at full down, the highest at full up;
 * 1: taken, 0: too little travel (c unchanged) */
static int smk_wcal_pitch(smk_wcal_t *c, int32_t rlo, int32_t rhi, int32_t down, int32_t up)
{
    smk_wcal_t n = *c;
    n.magic = SMK_WCAL_MAGIC;
    n.pdead = (uint16_t)smk_wcal_dead(rhi - rlo);
    n.pc = (int16_t)((rlo + rhi) / 2);
    n.plo = (int16_t)(down + SMK_WCAL_EDGE);
    n.phi = (int16_t)(up - SMK_WCAL_EDGE);
    if (!smk_wcal_pitch_ok(&n))
        return 0;
    *c = n;
    return 1;
}
/* the mod wheel taught: the readings at the bottom (lowest, highest), the lowest at full up */
static int smk_wcal_mod(smk_wcal_t *c, int32_t rlo, int32_t rhi, int32_t up)
{
    smk_wcal_t n = *c;
    n.magic = SMK_WCAL_MAGIC;
    n.mdead = (uint16_t)smk_wcal_dead(rhi - rlo);
    n.mrest = (int16_t)((rlo + rhi) / 2);
    n.mtop = (int16_t)(up + SMK_WCAL_EDGE);
    if (!smk_wcal_mod_ok(&n))
        return 0;
    *c = n;
    return 1;
}

#define SMK_BEND_ST 2u           /* quanto a roda de afinação entorta, em semitons, para cada lado */

typedef struct {
    int32_t pc, plo, phi, dead;   /* centre, lowest and highest reading, dead band (pc 0: not started yet) */
    uint32_t drift_ms;            /* when the centre last moved (or the wheel left the dead band) */
} smk_pw_t;

/* the bend for reading p, up to +st_up / -st_dn semitones (1/4096 semitone) */
static int32_t smk_pw_bend(smk_pw_t *w, const smk_wcal_t *c, int32_t p, uint32_t now_ms, uint32_t st_up, uint32_t st_dn)
{
    int32_t d, b, up, dn, full;
    if (!w->pc) {
        if (smk_wcal_pitch_ok(c)) {               /* taught: re-centred if it rests now, else the taught rest */
            d = p - c->pc;
            w->dead = c->pdead;
            w->pc = d > -w->dead && d < w->dead ? p : c->pc;
            w->plo = c->plo;
            w->phi = c->phi;
        } else {
            w->dead = SMK_PW_DEAD;
            w->pc = p;
            w->plo = p - SMK_PW_SPAN0;
            w->phi = p + SMK_PW_SPAN0;
        }
        if (!w->pc)
            w->pc = 1;
        w->drift_ms = now_ms;
    }
    if (p < w->plo)
        w->plo = p;
    if (p > w->phi)
        w->phi = p;
    d = p - w->pc;
    if (d > -w->dead && d < w->dead) {
        if (now_ms - w->drift_ms >= SMK_PW_DRIFT_MS) {   /* resting: the centre follows a slow drift */
            w->pc += d > 0 ? 1 : d < 0 ? -1 : 0;
            w->drift_ms = now_ms;
        }
        return 0;
    }
    w->drift_ms = now_ms;                                /* (bent: the drift waits until it rests again) */
    up = w->phi - w->pc - w->dead;
    dn = w->pc - w->plo - w->dead;
    full = (int32_t)(d > 0 ? (st_up > 12u ? 12u : st_up) : (st_dn > 12u ? 12u : st_dn)) * 4096;   /* (0: no bend) */
    b = d > 0 ? (d - w->dead) * full / (up > 1 ? up : 1) : (d + w->dead) * full / (dn > 1 ? dn : 1);
    return b < -full ? -full : b > full ? full : b;
}

typedef struct {
    int32_t lo, hi, dead;         /* full up, the bottom (raw), dead band (hi 0: not started yet) */
} smk_mw_t;

/* the mod wheel for reading m: 0..127 */
static int32_t smk_mw_val(smk_mw_t *w, const smk_wcal_t *c, int32_t m)
{
    int32_t v, span;
    if (!w->hi) {
        if (smk_wcal_mod_ok(c)) {
            w->lo = c->mtop;
            w->hi = c->mrest;
            w->dead = c->mdead;
        } else {
            w->lo = m < SMK_MW_LO ? m : SMK_MW_LO;
            w->hi = m > SMK_MW_HI ? m : SMK_MW_HI;
            w->dead = SMK_MW_DEAD;
        }
    }
    if (m < w->lo)
        w->lo = m;
    if (m > w->hi)
        w->hi = m;
    span = w->hi - w->lo - w->dead;
    v = w->hi - m <= w->dead ? 0 : (w->hi - m - w->dead) * 127 / (span > 1 ? span : 1);
    return v < 0 ? 0 : v > 127 ? 127 : v;
}
