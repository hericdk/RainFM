/* SPDX-License-Identifier: GPL-3.0-only */
/* RainFM: o KNOB 1 das HOMES 1 e 2, EFEITO (ui.c, home_param e tracks_edit): FILTRO e SALA num knob. Só escreve nesses dois, os de sempre: o
 * projeto não muda de formato, e parado não muda nada.
 * No meio, o som como ele é. À esquerda o FILTRO fecha (ABAFA); à direita a SALA cresce. O que já estava ajustado em FX aparece e só sai na
 * frente dele: com HP, a esquerda tira o HP aos poucos ("HP 40") e para no meio antes de abafar; a direita não mexe nele. Abafado, a direita
 * abre o FILTRO e só depois soma SALA.
 *   eh_le(&v)   o ajuste e o valor, para a tela: < 0 ABAFA, 1 a 127 SALA, 200 + o HP
 *   eh_gira(s)  s cliques */
static const param_desc_t EF_FAV = {"FAV", F_ONOFF, 0, 1, 0, 0, 0};
static const param_desc_t EFD = {"FX", F_INT, -64, 263, 0, 0, 0};
static uint8_t eh_ult;                                  /* com HP e SALA ao mesmo tempo, mostra o que se mexeu por último: 1, a SALA */
UI_SMALL __attribute__((noinline)) static int16_t *eh_sala(int32_t *base)      /* e quanto o som traz de fábrica (na bateria, o padrão) */
{
    int16_t v[P_COUNT];
    if (is_drum(TSEL)) {
        *base = GP[G_DRREV].def;
        return &song.g[G_DRREV];
    }
    fxc_limpo(TSEL, v);
    *base = v[P_REV];
    return &TSEL->p[P_REV];
}
UI_SMALL static const param_desc_t *eh_le(int16_t *v)
{
    int32_t b, r = *eh_sala(&b), f = TSEL->p[P_TFLT];
    *v = (int16_t)(f < 0 ? f : f && (r == b || !eh_ult) ? 200 + f : r != b ? r : 0);
    return &EFD;
}
UI_SMALL static void eh_gira(int32_t s)
{
    int32_t b;
    int16_t *r = eh_sala(&b), *f = &TSEL->p[P_TFLT];
    s *= 3;
    eh_ult = (uint8_t)(s > 0 ? *f >= 0 : *f >= 0 && *r > b);
    if (eh_ult)
        *r = (int16_t)clamp(*r + s, s > 0 ? 0 : b, 127);
    else
        *f = (int16_t)clamp(*f + s, *f > 0 ? 0 : -64, *f > 0 ? *f : 0);
}
