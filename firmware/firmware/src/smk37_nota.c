/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: a mistura do som dos pads NOTA (incluído por fx.c antes de mix_units), sempre no núcleo 0. As vozes, a SUJEIRA, o
 * filtro da faixa, o volume, o lado e os envios de CORO, ECO e SALA; sem o PEDAL e o FATIADOR, que guardam estado por faixa. */
static djf_t smk_flt;
static uint8_t smk_nota_cauda;
static int smk_nota_soa(void) { return !split_on && (smk_nota_de || smk_nota_cauda); }
static void smk_nota_mix(uint32_t n, mixacc_t *mx, int32_t *b)
{
    static int16_t pn[P_COUNT];
    track_t *t = TMAO;
    uint32_t i, soa, f;
    int32_t lvl, pan, gl, gr, c, d, r, xmax, ga, gb;
    tsvf_t fc;
    if (!smk_nota_soa())
        return;
    f = t->pold && t->xf_on && t->xf;
    if (f) {
        memcpy(pn, t->p, sizeof pn);
        memcpy(t->p, t->p_old, sizeof t->p);
    }
    soa = track_render(t, b, n);
    if (soa)
        smk_nota_cauda = 16;
    else if (smk_nota_cauda)
        smk_nota_cauda--;
    if (soa || (smk_nota_cauda && t->p[P_DIST])) {
        lvl = LEVEL_Q12[t->p[P_LEVEL] ? clamp(t->p[P_LEVEL] + t->p[P_ED_FX], 1, 127) : 0], pan = clamp(t->p[P_PAN], -64, 63);
        gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        c = t->p[P_CHOR] * 258, d = send_thr(t->p[P_DLY] * 258, thr_dly), r = send_thr(t->p[P_REV] * 258, thr_rev);
        xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
        ga = duck.g0, gb = duck.g1;
        track_dist(t, b, n);
        if (djf_block(&smk_flt, t->p[P_TFLT], &fc, tflt_reso()))
            tflt_run(&smk_flt, &fc, b, n, 0);
        for (i = 0; i < n; i++) {
            int32_t bi = b[i], x = MULQ12R(bi, lvl, 2), xs, g = ga + (((gb - ga) * (int32_t)i) >> CTL_LOG2);
            if (g < 32767) {
                g >>= 3;
                x = MULQ12R(x, g, 4);
            }
            xs = clamp(x, -xmax, xmax);
            if (c)
                mx->sc[i] += mulq15(xs, c);
            if (d)
                mx->sd[i] += mulq15(xs, d);
            if (r)
                mx->sr[i] += mulq15(xs, r);
            mx->l[i] += (x * (gl >> 4) + 128) >> 8;
            mx->r[i] += (x * (gr >> 4) + 128) >> 8;
        }
    }
    if (f)
        memcpy(t->p, pn, sizeof pn);
}
