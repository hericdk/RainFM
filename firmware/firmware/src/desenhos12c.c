/* RainFM, etapa 12, D e E: os baixos, a pele dos tambores e o globo. Entra em telas_motor.c, antes de mt_inst() */
/* onde a voz está no teclado de agora, 0..208 (8 por semitom; com a escorregada) */
MT_FN int32_t d12_col(uint32_t v)
{
    uint32_t k = kb_pitch(TSEL, 0, song.octave);
    return clamp((TSEL->v[v].pitch_cur - (int32_t)(k > 127u ? 53u : k) * 16) >> 1, 0, 208);
}
#if D12_BAIXO
/* o brilho que se ouve agora, 0..256: quanto a onda anda por quanto ela vale (o filtro do som, o FILTRO e a DIST entram sozinhos) */
MT_FN int32_t d12_brilho(void)
{
    static int32_t br __attribute__((section(".lowram")));
    int32_t i, a = 0, b = 64;
    for (i = 1; i < 240; i++)
        a += tl_abs(ce.som[i] - ce.som[i - 1]), b += tl_abs(ce.som[i]);
    a = clamp(a * 1000 / b - 20, 0, 256);
    br += (a - br) / 4;
    return br;
}
/* cy: o meio do desenho. Girando um knob da VCO, as linhas do fundo para a frente ficam azuis até o valor dele */
MT_FN void d12_baixo(int32_t cy)
{
    int32_t i, k, br = d12_brilho(), az = cy == 94 && ce.mexe >= 0 ? mt.e[(px_lado(cur_page(), cur_page()->id[ce.mexe]) - P_E0) & 7u] * 11 >> 8 : -1;
    /* o LENÇOL: cada nota é um peso. Afunda na coluna dela, tanto quanto soa; grave faz um buraco largo, agudo um fino; o filtro aberto
     * arrepia a malha. Várias notas: vários buracos. As linhas 0..11 são a malha; depois delas, os pesos, no fundo do buraco */
    int32_t px = 0, py = 0, r, lin[25], nx[NVOICE], na[NVOICE], nl[NVOICE];
    for (k = 0; k < (int32_t)mt.nn; k++) {
        int32_t n = d12_col(mt.n[k].v);
        nx[k] = 24 + n * 12 / 13;
        nl[k] = 380 - n * 5 / 4;
        na[k] = mt.n[k].am + (mt.n[k].am * mt_cai(mt.n[k].id, 9) >> 9);     /* a batida afunda mais, e volta */
    }
    for (r = 0; r < 12 + (int32_t)mt.nn; r++) {
        int32_t peso = r - 12, l = peso < 0 ? r : 6, z = 256 + l * 26, y0 = cy - 50 + l * l * 5 / 12 + l * 3;
        for (i = 0; i < (peso < 0 ? 25 : 1); i++) {
            int32_t x = peso < 0 ? 120 + (i - 12) * 11 * z / 256 : nx[peso], y = 0;
            for (k = 0; k < (int32_t)mt.nn; k++) {
                int32_t dx = x - nx[k], dz = (l - 6) * 13, d = (dx * dx + dz * dz) / 4, am = na[k] * nl[k] / (nl[k] + d);
                y += am * 52 + mt_s(d - (int32_t)mt.n[k].id * 3, br >> 3) * am;                  /* (o arrepio) */
            }
            y = y0 + (y >> 8);
            y = y > cy + 66 ? cy + 66 : y;
            if (peso >= 0) {
                k = 14 - d12_col(mt.n[peso].v) / 26;
                if (mt.n[peso].am > 8)
                    mt_d(x, y - k + 3, k, T_A);
                break;
            }
            if (i)
                tl_linha(px, py, x, y, 1, r <= az ? T_A : T_B);
            if (r)
                tl_linha(lin[i] >> 8, lin[i] & 255, x, y, 1, T_CZ);
            px = x, py = y, lin[i] = x * 256 + (y & 255);
        }
    }
}
#endif
#if D12_ANEIS
/* os tambores que na HOME 2 dividiam a CHUVA 3D: a pele vista de cima. Cada batida solta anéis do lugar da tecla: grave largos, agudo juntos,
 * fortes grossos; e morrem com o som. São os últimos 48 passos de 20 ms de cada voz */
static int d12_pele(void)
{
    uint32_t e = TSEL->eng_req, p = TSEL->preset;
    return (e == ENGI_PHYS && (p == 6u || p == 22u)) || (e == 4u && p == 7u) || (e == 1u && p == 13u);      /* MEMB TOMS, WOOD BLOCK, GM KIT, STEEL DRUM */
}
MT_FN void d12_aneis(int32_t cy)
{
    static struct { uint32_t t; uint8_t am[NVOICE][48], x[NVOICE]; uint32_t ini[NVOICE]; } h __attribute__((section(".lowram")));
    uint32_t ps = ce.t / 20u, an = ps - h.t, a, j;
    int32_t i, k;
    h.t = ps;
    tl_aro2(120, cy, 70, 70, 3, T_B, 16);
    for (k = 0; k < 12; k++)                                    /* os parafusos do aro */
        mt_d(120 + mt_s(k * 1024 / 12, 66), cy - mt_c(k * 1024 / 12, 66), 1, T_B);
    for (i = 0; i < NVOICE; i++) {
        int32_t am = 0, x, per;
        for (j = 0; j < mt.nn; j++)
            if (mt.n[j].v == (uint32_t)i) {
                am = clamp(mt.n[j].am * mt_cai(mt.n[j].id, 4) >> 8, 0, 255);
                h.x[i] = (uint8_t)d12_col((uint32_t)i);
                h.ini[i] = ps - mt.n[j].id / 20u;               /* (o primeiro anel nasce na batida) */
            }
        a = an > 48u ? 48u : an;
        for (k = 48; a && k-- > (int32_t)a;)
            h.am[i][k] = h.am[i][k - (int32_t)a];
        while (a--)
            h.am[i][a] = (uint8_t)am;
        x = (h.x[i] - 104) * 3 / 8, per = 14 - h.x[i] / 20;     /* onde bateu: grave à esquerda */
        for (k = 47; k >= 0; k--) {
            int32_t r = 5 + k * 3 / 2;
            am = h.am[i][k];
            if (am > 5 && (int32_t)((ps - (uint32_t)k - h.ini[i] + 1024u) % (uint32_t)per) < 1 + am * per / 512 && r + tl_abs(x) < 64)
                tl_aro2(120 + x, cy, r, r, 2, T_B, 4 + (am >> 4));
        }
        if (h.am[i][0] > 5)
            mt_d(120 + x, cy, 3 + (h.am[i][0] >> 5), T_A);
    }
}
#endif
#if D12_GLOBO
MT_FN int32_t d12_anel(int32_t q)                               /* quanto o anel q do globo incha: 0..85 */
{
    uint32_t i;
    int32_t a = 0;
    for (i = 0; i < mt.nn; i++)
        if (tl_abs(clamp((mt.n[i].n - 30) * 19 / 56, 0, 18) - q) < 2)
            a = mt.n[i].am > a ? mt.n[i].am : a;
    return a / 3;
}
#endif
