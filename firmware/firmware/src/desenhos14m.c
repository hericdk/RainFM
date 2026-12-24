/* o mar. ALTURA: ondas mais altas. COR: mais espuma. ASSOBIO: cristas mais agudas. AMASSA: o mar em degraus. SEGUE: o azul sai do meio e vai para
 * a coluna da tecla. PINGOS: respingos. PASSEIO: mais depressa. SALA: a fase da lua e o reflexo. Nenhuma crista passa da linha do horizonte (87):
 * a altura de cada onda é sempre menor que a distância dela até lá, então nada precisa ser apagado perto da lua */
MT_FN void d14_mar(void)
{
    const int32_t *e = mt.e;
    int32_t k, x, y, h, j, a = 5 + (e[2] * 12 >> 8), bx = 120, am = 0, q = 1 + (e[0] >> 5);
    uint32_t anda = d14_anda(10 + (e[6] * 10 >> 8) + (mt.nn ? 4 : 0));
    for (k = 0; k < (int32_t)mt.nn; k++)
        if (mt.n[k].am > am)
            am = mt.n[k].am & ~15, bx = 120 + ((clamp((mt.n[k].n - 34) * 4, 2, 230) - 120) * e[4] >> 8);
    tb_lua(mt.p[P_REV] * 2, 1);
    tl_r(0, 87, 240, 1, T_CZ);
#if D14_MAR == 1                                                /* mar aberto: nove ondas nascem no horizonte e crescem até a frente */
    for (k = 0; k < 9; k++) {
        uint32_t z = (anda & 32767u) + (uint32_t)k * 32768u, id = (uint32_t)k - (anda >> 15);
        int32_t u = (int32_t)(z / 1152u) & ~1, y0 = 88 + (u * 24 >> 8) + (u * u * 60 >> 16), f = 1024 * 16 / (24 + (u * 110 >> 8)), n;
        for (x = 0; x < 240; x += 2) {                          /* de duas em duas colunas: metade da conta */
            int32_t xx = x - x % q, p = ((xx - 120) * f >> 4) + (int32_t)(id * 1571u), s = 128 + (tl_sen(p) >> 8), v = 256 - tl_abs(tl_sen((p >> 1) + 384) >> 7), g, az;
            s += ((v * v >> 8) - s) * e[3] >> 8;                /* redonda; com ASSOBIO, aguda e com o vale largo */
            s = s * (170 + (tl_sen(p * 3 / 11 + (int32_t)id * 300) * 86 >> 15)) >> 8;                    /* nem todas da mesma altura */
            g = clamp(70 - tl_abs(x - bx), 0, 40) * am / 40;    /* a nota levanta a água embaixo dela */
            h = s * u * (a * 256 + g * 7) >> 24;
            az = g > 40 && s > 60;
            y = y0 - h;
            for (n = x; n < x + 2; n++) {
                if (h > 1)
                    ef_col(n, y, y0 + 2, T_P, 16);
                if (h > 3)
                    ef_col(n, y + 2, y0 + 1, az ? T_A : T_CZ, 2 + (s >> 6));        /* a face da onda */
                ef_fio(n, y, az ? T_A : s > 110 ? T_B : T_CZ, 1, s > 110 ? 16 : s > 36 ? 7 : 2, !n);       /* a crista inteira; no vale, só a água pontilhada */
                if (s > 150 && u > 60 && (tl_sorte((uint32_t)n + id * 240u) & 255u) < 20u + (uint32_t)e[1] * 3u / 4u)                       /* a espuma */
                    ef_col(n, y + 1, y + 2 + (int32_t)(tl_sorte((uint32_t)n * 7u + id) % (1u + (uint32_t)u / 50u)), T_B, 16);
            }
        }
    }
#else                                                           /* em camadas: quatro ondas que passam de lado, a da frente maior e mais depressa */
    for (k = 0; k < 4; k++) {
        static const uint8_t Y[4] = {106, 122, 143, 168}, L[4] = {17, 12, 9, 6};    /* a base; quanto do seno por ponto */
        int32_t d = (int32_t)(anda * (uint32_t)(3 + k * 2) >> 11), alt = a * (9 + k * 4) >> 4, sobe;
        for (x = 0; x < 240; x++) {
            int32_t xx = x - x % q, p = (xx + d) * L[k] + k * 330, r = p & 1023, s, g, az;
            s = r < 700 ? r * 256 / 700 : (1024 - r) * 256 / 324;                   /* sobe devagar e cai depressa: a onda que vai quebrar */
            s = s + ((s * s >> 8) - s) * (128 + (e[3] >> 1)) / 256;
            g = clamp(70 - tl_abs(x - bx), 0, 40) * am / 40;
            sobe = 170 + (tl_sen(p * 5 / 13) * 86 >> 15);
            h = s * sobe / 256 * (alt * 256 + g * (2 + k * 2)) >> 16;
            az = g > 40 && s > 60;
            y = Y[k] - h;
            ef_col(x, y, k < 3 ? Y[k + 1] : 170, T_P, 16);
            ef_col(x, y + 2, Y[k] + 1, az ? T_A : T_CZ, 4 + (s >> 5));
            ef_fio(x, y, az ? T_A : s > 50 ? T_B : T_CZ, 1 + (k > 1 && s > 128), s > 50 ? 16 : 7, !x);
            if (s > 140 && (tl_sorte((uint32_t)(x + d) * 5u + (uint32_t)k) & 255u) < 20u + (uint32_t)e[1] * 3u / 4u)
                ef_col(x, y + 1, y + 3 + (int32_t)(tl_sorte((uint32_t)(x + d)) % (uint32_t)(2 + k * 2)), T_B, 16);
        }
    }
#endif
    for (j = 90; j < 168; j += 3) {                             /* o reflexo: a coluna da lua, em traços que tremem */
        uint32_t s = tl_sorte((uint32_t)j * 31u + (mt.t + (uint32_t)j * 37u) / 330u);
        k = 2 + (j - 88) / 7;
        if ((s & 255u) < 60u + (uint32_t)mt.p[P_REV])
            tl_r(LUA_X - k + (int32_t)(s >> 8 & 7u) - 3, j, k + (int32_t)(s >> 12 & 7u), 1, T_B);
    }
    for (k = 0; k < e[5] >> 5; k++) {                           /* PINGOS */
        uint32_t s = tl_sorte((uint32_t)k * 77u + (mt.t + (uint32_t)k * 53u) / 200u);
        tl_r((int32_t)(s % 238u), 92 + (int32_t)(s >> 9) % 74, 2, 2, T_B);
    }
}
