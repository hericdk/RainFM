/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM, SMK-37 PRO: rodas (smk37_rodas.h) e pedal (smk37_pedal.h), com leituras como as anotadas num aparelho
 * (genkigenki/sloop-fm1 main.c: afinação ~445..640, modulação ~474..629) */
#include <stdio.h>
#include "smk37_rodas.h"
#include "smk37_pedal.h"
static int ruim;
static void ok(const char *o, int v) { printf("  %-78s %s\n", o, v ? "ok" : "FALHOU"); ruim += !v; }
static uint32_t ms;
static int32_t pw(smk_pw_t *w, const smk_wcal_t *c, int32_t v) { ms += 2; return smk_pw_bend(w, c, v, ms, SMK_BEND_ST, SMK_BEND_ST); }
int main(void)
{
    smk_wcal_t z = {0}, c = {0};
    smk_pw_t w = {0};
    smk_mw_t m = {0};
    smk_pedal_t p = {0};
    int32_t i, b, mx = 0, mn = 0, bom = 1;
    for (i = 0; i < 5000; i++) bom &= pw(&w, &z, 540 + i % 7 - 3) == 0;
    ok("parada e tremendo: nenhum desvio", bom);
    for (i = 540; i <= 640; i++) { b = pw(&w, &z, i); bom &= b >= mx; mx = b; }
    for (i = 640; i >= 445; i--) b = pw(&w, &z, i), mn = b < mn ? b : mn;
    ok("sobe sem degraus até +2 semitons, desce até -2, nunca além", bom && mx == 2 * 4096 && mn == -2 * 4096);
    for (i = 0; i < 100; i++) b = pw(&w, &z, 542);
    ok("solta: volta a zero", b == 0);
    for (i = 0; i < 3000000; i += 1000) b = pw(&w, &z, 540 + i / 300000);
    ok("deriva lenta do repouso: o centro acompanha", b == 0);
    ok("calibração com pouco curso: recusada", !smk_wcal_pitch(&c, 540, 542, 530, 560) && !smk_wcal_mod(&c, 620, 622, 600));
    ok("calibração boa: aceita", smk_wcal_pitch(&c, 538, 542, 445, 640) && smk_wcal_mod(&c, 625, 629, 474));
    { smk_pw_t q = {0}; pw(&q, &c, 600); for (i = 0; i < 50; i++) b = pw(&q, &c, 540); ok("ligada com a roda torta: usa o repouso ensinado", b == 0); }
    ok("modulação: 0 embaixo, 127 em cima, sempre subindo", smk_mw_val(&m, &c, 627) == 0 && smk_mw_val(&m, &c, 474) == 127);
    for (i = 627, mx = 0; i >= 474; i--) { b = smk_mw_val(&m, &c, i); bom &= b >= mx && b <= 127; mx = b; }
    ok("... sem degraus para trás", bom);
    for (i = 0, b = 0; i < 2000; i++) b |= smk_pedal_poll(&p, 400u + (uint32_t)(i * 37 % 200), SMK_PEDAL_AUTO, (uint32_t)i);
    ok("nada na tomada, leitura solta no meio: pedal sempre solto", !b);
    for (; i < 2600; i++) b |= smk_pedal_poll(&p, 1015, SMK_PEDAL_AUTO, (uint32_t)i);
    ok("repouso alto: aprendido, solto", !b && p.learnt);
    for (; i < 2700; i++) b = smk_pedal_poll(&p, 20, SMK_PEDAL_AUTO, (uint32_t)i);
    ok("pisado: aperta", b == 1);
    for (; i < 2705; i++) b = smk_pedal_poll(&p, 1015, SMK_PEDAL_AUTO, (uint32_t)i);
    ok("tremida de 5 ms: continua apertado", b == 1);
    for (; i < 2800; i++) b = smk_pedal_poll(&p, 1015, SMK_PEDAL_AUTO, (uint32_t)i);
    ok("solto: solta", b == 0);
    printf("%s\n", ruim ? "RODAS DO SMK-37: FALHOU" : "rodas e pedal: tudo certo");
    return ruim != 0;
}
