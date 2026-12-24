/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM, etapa 12: o que as peças novas têm em comum. Entra em telas_motor.c, antes de mt_le(). Tudo sai das vozes de verdade: a nota que
 * soa tem o seu traço, a que calou não. Som de uma nota só tem uma voz: a nota nova toma o lugar da outra sem regra nenhuma aqui */
static struct { uint32_t t; uint8_t n, l, ld[NVOICE]; } d12 __attribute__((section(".lowram")));     /* o último golpe: quando, a nota e o lado; o lado de cada voz */
/* o golpe da voz i: a metade do teclado em que a tecla está (com a oitava e a escala de agora); a mesma nota de novo, o outro lado */
MT_FN void d12_golpe(uint32_t i, uint32_t n)
{
    if (ce.t != d12.t || n != d12.n)                            /* (a mesma nota em várias vozes: um golpe só) */
        d12.l = n == d12.n ? !d12.l : n >= kb_pitch(TSEL, 14, song.octave);
    d12.t = ce.t, d12.n = (uint8_t)n;
    d12.ld[i] = d12.l;
}
/* o volume da voz. O FM DE 6 tem envelopes próprios (o da faixa fica no máximo): vale a portadora mais forte */
MT_FN int32_t d12_forca(const track_t *t, uint32_t i, int32_t am)
{
    const fm6_note_t *n;
    uint32_t k, c;
    int32_t g = 0;
    if (t->eng_req != ENGI_FM6 || t->engine != ENGI_FM6 || !(n = fm6_note_of((track_t *)t, (voice_t *)&t->v[i])))
        return am;
    c = fm6_carriers(fm6_eff[pix(t)].alg);
    for (k = 0; k < 6u; k++)
        if (c >> k & 1u && n->op[k].gain_out > g)
            g = n->op[k].gain_out;
    return am * clamp((g >> 16) * 3, 0, 256) >> 8;
}
#if D12_SINO
#define D12_LADO(i) (mt.n[i].ld ? 1 : -1)
#else
#define D12_LADO(i) 1
#endif
#if D12_TRACO
/* o traço: a grossura da linha no ponto u (0..1023 do caminho), 1 sem nota. Cada nota corre o caminho todo: grave devagar, agudo depressa;
 * o comprimento e a grossura são o volume dela agora; o DLY do som põe até 3 ecos atrás. q de nq: o caminho q de um desenho com vários
 * (de fora ou de cima para dentro ou para baixo, do grave ao agudo), 0 de 1: todas */
MT_FN int32_t d12_ras(int32_t u, int32_t q, int32_t nq)
{
    uint32_t i;
    int32_t g = 1;
    for (i = 0; i < mt.nn; i++) {
        int32_t n = mt.n[i].n, am = mt.n[i].am, ec = 0, c = 40 + (am >> 1), d;
        if (am < 6 || clamp((n - 30) * nq / 56, 0, nq - 1) != q)
            continue;
        d = (int32_t)((uint32_t)(n * 85) + mt.n[i].id * (uint32_t)clamp(n * 5 - 110, 90, 400) / 256u - (uint32_t)u) & 1023;
        while (d >= c && ec < mt.p[P_DLY] >> 4 && ec < 3)       /* os ecos: mais curtos e finos */
            d -= c + 50, c = 30, ec++;
        if (d >= 0 && d < c) {
            d = ec ? 2 : 3 + (am > 100 && d < c * 3 / 4) + (mt.n[i].id < 120u);
            g = d > g ? d : g;
        }
    }
    return g;
}
/* o traço por cima de uma curva de 240 alturas, de grossura g */
MT_FN void d12_curva(const uint8_t *y, int32_t g)
{
    int32_t x, k, a = y[0], b;
    for (x = 0; x < 240; x++, a = b) {
        b = y[x];
        k = d12_ras(x * 1024 / 240, 0, 1) * 2 - 2;
        if (k)                                                  /* (três colunas: a subida também engrossa) */
            tl_r(x - 1, (a < b ? a : b) - k / 2, 3, tl_abs(a - b) + g + k, T_B);
    }
}
#endif
#if D12_LINHA
/* um lado de figura, que vai de u a u + du do caminho: reta comum (q 0) ou em pedaços, para o traço passar por dentro dela */
MT_FN void d12_reta(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t q, int32_t u, int32_t du, uint32_t c)
{
    int32_t k, g;
    tl_linha(x0, y0, x1, y1, 1, c);
    for (k = 0; q && k < 16; k++)
        if ((g = d12_ras(u + du * k / 16, 0, 1)) > 1)
            tl_linha(x0 + (x1 - x0) * k / 16, y0 + (y1 - y0) * k / 16, x0 + (x1 - x0) * (k + 1) / 16, y0 + (y1 - y0) * (k + 1) / 16, g, T_B);
}
#endif
#if D12_GRAVA
/* a gravação: uma agulha por nota, onde cada voz está lendo, e a onda grossa logo atrás dela, na força da nota */
MT_FN void d12_agulhas(const smp_zone_t *z, int32_t passo)
{
    uint32_t i;
    int32_t x, k, a, b;
    for (i = 0; z && i < mt.nn && TSEL->engine == 4u; i++) {
        const voice_t *v = &TSEL->v[mt.n[i].v];
        x = (int32_t)(v->ph[0] / (z->n / 240u + 1u)) * 256 / passo;
        if (v->s[6] || x > 239)
            continue;
        for (k = x; k > 0 && k > x - 8 - (mt.n[i].am >> 3); k--) {
            a = mt.y[0][k - 1], b = mt.y[0][k];
            tl_r(k, (a < b ? a : b) - 1, 1, tl_abs(a - b) + 4, T_B);
        }
        a = 10 + (mt.n[i].am >> 2);
        tl_r(x, 92 - a, 1, 2 * a, mt.n[i].on ? T_A : T_CZ);
    }
}
#endif
