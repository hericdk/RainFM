/* SPDX-License-Identifier: GPL-3.0-only
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); reduzida para o chuvaFM */
/* O pedal do SMK-37 PRO como chave de sustentação, de genkigenki/sloop-fm1 2cfc69409d firmware/hal/smk_pedal.h. Sem
 * hardware aqui. AUTO aprende a leitura em repouso: só depois de 0,2 s parada perto de uma das pontas. Uma leitura no
 * meio (nada ligado, entrada solta) nunca vale, e até aprender o pedal está solto. O endereço (seletor 6 em PA10) e o
 * repouso alto do oficial conferem com m-vave/smk37_open app/board/scan.c pedal_10ms; o pedal nunca foi medido por nós. */
#pragma once
#include <stdint.h>

enum { SMK_PEDAL_AUTO, SMK_PEDAL_OPEN, SMK_PEDAL_CLOSED, SMK_PEDAL_N };
#define SMK_PEDAL_ON 600          /* from the rest: down */
#define SMK_PEDAL_OFF 400         /* .. up again (a middle reading, 512, never changes the state in OPEN / CLOSED) */
#define SMK_PEDAL_DEB_MS 10u      /* a change holds this long */
#define SMK_PEDAL_STEADY_MS 200u  /* AUTO: the rest holds this long */
#define SMK_PEDAL_STEADY_D 24     /* .. within this */
#define SMK_PEDAL_END 200         /* .. this near 0 or 1023 */

typedef struct {
    int16_t rest, cand;           /* AUTO: the learnt rest; the candidate */
    uint32_t t;                   /* the candidate's start, then a pending change's */
    uint8_t learnt, down, pend, seen;
} smk_pedal_t;

static void smk_pedal_relearn(smk_pedal_t *p) { p->learnt = p->seen = 0; }

/* raw 0..1023, mode SMK_PEDAL_*, ms a millisecond clock: 1 while the pedal is down */
static int smk_pedal_poll(smk_pedal_t *p, uint32_t raw, uint32_t mode, uint32_t ms)
{
    int32_t r = raw > 1023u ? 1023 : (int32_t)raw, d;
    int want;
    if (mode == SMK_PEDAL_OPEN) {
        d = 1023 - r;
    } else if (mode == SMK_PEDAL_CLOSED) {
        d = r;
    } else if (!p->learnt) {
        d = r - p->cand;
        if (!p->seen)
            p->cand = (int16_t)r, d = 0;
        p->cand = (int16_t)(p->cand + d / 8);      /* (the candidate follows the mean: noise does not throw it) */
        if (!p->seen || d < -SMK_PEDAL_STEADY_D || d > SMK_PEDAL_STEADY_D)
            p->t = ms, p->seen = 1;
        else if (ms - p->t >= SMK_PEDAL_STEADY_MS && (p->cand < SMK_PEDAL_END || p->cand > 1023 - SMK_PEDAL_END))
            p->rest = p->cand, p->learnt = 1;
        p->down = p->pend = 0;
        return 0;
    } else {
        d = r - p->rest;
        if (d < 0)
            d = -d;
        if (!p->down && d < SMK_PEDAL_STEADY_D)
            p->rest = (int16_t)(p->rest + (r - p->rest) / 4);   /* (drift) */
    }
    want = d > (p->down ? SMK_PEDAL_OFF : SMK_PEDAL_ON);
    if (want == p->down)
        p->pend = 0;
    else if (!p->pend)
        p->pend = 1, p->t = ms;
    else if (ms - p->t >= SMK_PEDAL_DEB_MS)
        p->down = (uint8_t)want, p->pend = 0;
    return p->down;
}
