/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: as telas dos efeitos, do movimento (envelope, onda lenta), das notas e dos ajustes.
 * Cada uma desenha as linhas 14 a 172 com o que o firmware tem agora. rod[k].q (0..256) e rod[k].k já trazem os quatro
 * knobs da página; onde a tela muda com o knob da vez, ef_foco() diz qual é. Ângulo de roda: 1024 a volta, zero em cima. */

/* ------------------------------------------------------------ ajudantes --- */
UI_SMALL static int32_t ef_par(uint32_t id) { return par_trk(id)->p[id]; }                    /* (chamar custa menos que achar a faixa) */
UI_SMALL static int32_t ef_glo(uint32_t id) { return song.g[id]; }
UI_SMALL static uint32_t ef_t(void) { return ce.t; }
UI_SMALL static int32_t ef_cl(int32_t v, int32_t a, int32_t b) { return clamp(v, a, b); }
UI_SMALL static void ef_tr(int32_t x, int32_t y, int32_t w, int32_t h, int32_t d) { tl_rd(x, y, w, h, T_B, d); }
UI_SMALL static void ef_b(int32_t x, int32_t y, int32_t w, int32_t h) { ef_tr(x, y, w, h, 16); }
UI_SMALL static int32_t ef_foco(void) { return ce.mexe >= 0 ? ce.mexe : rd.ult[ui.page % sizeof rd.ult] & 3; }
UI_SMALL static uint32_t ef_az(int32_t k) { return ce.mexe == k ? T_A : T_B; }           /* azul só enquanto o knob k gira */
UI_SMALL static uint32_t ef_azul(void) { return ce.mexe >= 0 ? T_A : T_B; }
UI_SMALL static int32_t ef_q(uint32_t k) { return ef_cl(rod[k].q, 0, 256); }
UI_SMALL static int32_t ef_qm(uint32_t k, int32_t m) { return ef_q(k) * m >> 8; }
UI_SMALL static int32_t ef_ex(int32_t u) { return (rod_ex(u) * 2 + ef_cl(u, 0, 256)) / 3; }      /* a curva de carga do envelope */

static uint32_t ef_ac, ef_ms;                   /* um relógio que muda de passo sem pular: v = 1024 avos de volta por s */
UI_SMALL static int32_t ef_gira(uint32_t v)
{
    uint32_t d = ef_t() - ef_ms;
    ef_ms = ef_t();
    ef_ac += (d > 100u ? 100u : d) * v;
    return (int32_t)(ef_ac / 1000u);
}
UI_SMALL static uint32_t faixa_soa(uint32_t c)            /* a faixa c está soando agora? */
{
    uint32_t i, m = 0;
    for (i = 0; c == TRK_DRUM && i < DRUM_LANES; i++)
        m |= pad_lit[i];
    for (i = 0; c < NPART && i < NVOICE; i++)
        m |= (uint32_t)(trk[c].v[i].active && trk[c].v[i].gate);
    return m != 0u;
}
UI_SMALL static uint32_t ef_toque(void)         /* ms desde a última batida da faixa: o volume dela saltou, ou (0.5) uma tecla desceu:
                                                 * a segunda nota por cima da primeira não faz o volume saltar */
{
    static uint32_t t0, tec;
    static int32_t ant;
    if (ce.pico > ant + 16 || (fm1_in.notes & ~tec))
        t0 = ef_t();
    ant = ce.pico, tec = fm1_in.notes;
    return ef_t() - t0;
}
UI_SMALL static const voice_t *ef_voz(void)     /* a voz mais nova que soa na faixa (0.5: na dividida, no som do lado escolhido), ou 0 */
{
    const track_t *tk = TSOM;
    const voice_t *b = 0;
    uint32_t i;
    for (i = 0; i < NVOICE && !is_drum(tk); i++) {
        const voice_t *v = &tk->v[i];
        if (v->active && v->stage && v->stage != 4u && (!b || v->age > b->age))
            b = v;
    }
    return b;
}
UI_SMALL static int32_t ef_batida(void)         /* a batida de agora em 1/256; parado, anda no tempo da música */
{
    if (song.playing)
        return (int32_t)((clk_beat & 1023u) * 256u + clk_pos / ((BEAT_U >> 8)));
    return ef_gira((uint32_t)ef_glo(G_BPM) * 256u / 60u);
}

POR_NOTA static void ef_col(int32_t x, int32_t y0, int32_t y1, uint32_t c, int32_t d)    /* coluna de y0 até antes de y1 */
{
    uint8_t *p;
    if ((uint32_t)x >= 240u)
        return;
    y0 = y0 < 0 ? 0 : y0;
    y1 = y1 > 240 ? 240 : y1;
    for (p = tl + y0 * 240 + x; y0 < y1; y0++, p += 240)
        if (TL_BY[y0 & 3][x & 3] < d)
            tl_c(p, c);
}
static int32_t ef_y;                            /* linha que anda: liga este ponto ao anterior (novo: começa aqui) */
POR_NOTA static void ef_fio(int32_t x, int32_t y, uint32_t c, int32_t g, int32_t d, int32_t novo)
{
    int32_t a = y, b = y;
    if (!novo && y > ef_y)
        a = ef_y + 1;
    else if (!novo && y < ef_y)
        b = ef_y - 1;
    ef_y = y;
    ef_col(x, a - ((g - 1) >> 1), b + (g >> 1) + 1, c, d);
}
static int32_t ef_lim(int32_t v) { return ef_cl(v, -32767, 32767); }
/* o que o pedal faz com um ponto da onda: tipo de P_ITYPE, a 0..256 */
UI_SMALL static int32_t ef_suja(int32_t tipo, int32_t v, int32_t a)
{
    int32_t g = (v >> 8) * (384 + a * 7), q;
    switch (tipo) {
    case 1: return softclip(ef_cl(g, -200000, 200000));
    case 2: return ef_cl(g, -27000, 27000);
    case 3: return tl_sen(g / 300);
    case 4: return ef_lim(v * 36 / ((tl_abs(v) >> 10) + 5 + (256 - a) / 24));
    case 5: q = 65534 / (1 + a / 17); return ef_lim((v + ((v < 0 ? -q : q) >> 1)) / q * q);
    default: return v;
    }
}
/* uma senoide de x0 até antes de x1: pas = 1/16 de 1024 avos por ponto */
UI_SMALL static void ef_onda(int32_t x0, int32_t x1, int32_t cy, int32_t am, int32_t pas, int32_t fase, int32_t tipo, int32_t a,
                    uint32_t c, int32_t g, int32_t d)
{
    int32_t x;
    for (x = x0; x < x1; x++)
        ef_fio(x, cy - ((ef_suja(tipo, tl_sen(fase + ((x - x0) * pas >> 4)), a) >> 6) * am >> 9), c, g, d, x == x0);
}
UI_SMALL static void ef_ponto(int32_t x, int32_t y, int32_t r, uint32_t c)       /* ponto com borda preta */
{
    tl_disco(x, y, r + 2, T_P);
    tl_disco(x, y, r, c);
}
/* as rodas têm o centro em (120, 92) */
UI_SMALL static int32_t ef_px(int32_t a, int32_t r) { return 120 + ((tl_sen(a) * r + 16384) >> 15); }
UI_SMALL static int32_t ef_py(int32_t a, int32_t r) { return 92 - ((tl_cos(a) * r + 16384) >> 15); }
/* pedaço de roda de a0 até a1 entre os raios r0 e r1: um risco por ângulo (meio ponto de um ao outro na borda) */
POR_NOTA static void ef_arco(int32_t r0, int32_t r1, int32_t a0, int32_t a1, uint32_t c)
{
    for (; a0 <= a1; a0++) {
        int32_t s = tl_sen(a0), q = tl_cos(a0), r, x = (120 << 15) + 16384 + s * r0, y = (92 << 15) + 16384 - q * r0;
        for (r = r0; r <= r1; r++, x += s, y -= q)
            tl_p(x >> 15, y >> 15, c);
    }
}
UI_SMALL static void ef_raio(int32_t a, int32_t r0, int32_t r1, int32_t g, uint32_t c)
{
    tl_linha(ef_px(a, r0), ef_py(a, r0), ef_px(a, r1), ef_py(a, r1), g, c);
}
/* cenário fixo em poucos bytes: (cor << 4 | trama - 1 | 64, x, y, largura, altura); trama 15 = só a moldura;
 * texto: (cor << 4 | alinhamento | 128, x, y, letras, 0); 0 acaba */
#define EF_R(c, d) (64 | (c) << 4 | ((d) - 1))
#define EF_T(c, al) (128 | (c) << 4 | (al))
UI_SMALL static void ef_pinta(const uint8_t *p)
{
    while (*p) {
        uint32_t o = *p, c = (o >> 4) & 3u;
        if (o & 128u) {
            tl_g((const char *)p + 3, p[1], p[2], c, 1, (int32_t)(o & 3u));
            for (p += 3; *p; p++)
                ;
            p++;
        } else {
            if ((o & 15u) == 14u)
                tl_moldura(p[1], p[2], p[3], p[4], c);
            else
                tl_rd(p[1], p[2], p[3], p[4], c, (int32_t)(o & 15u) + 1);
            p += 5;
        }
    }
}
UI_SMALL static void ef_txt(const char *s, int32_t x, int32_t y, uint32_t c) { tl_g(s, x, y, c, 1, 1); }       /* no meio de x */
UI_SMALL static void ef_pontilha(int32_t x) { ef_tr(x, 20, 1, 149, 8); }

/* ------------------------------------------------------------ movimento --- */
/* o envelope da faixa em w colunas: h[x] = 0..255; T = onde cada fase acaba. Com RITMO, as fases têm o tamanho delas na
 * música, e devolve quantas unidades (96 por batida) cabem nas w colunas; sem RITMO, 0 */
UI_SMALL static int32_t ef_envelope(uint8_t *h, int32_t w, int32_t *T)
{
    int32_t s = ce_p(P_SUS), x, k, z = 0, un = 0;
    T[0] = 52 + (ce_p(P_ATK) * 203 >> 8);
    T[1] = 72 + (ce_p(P_DEC) * 246 >> 8);
    T[2] = 266;
    T[3] = 72 + (ce_p(P_REL) * 307 >> 8);
    k = T[0] + T[1] + T[2] + T[3];
    k = k > 1024 || w < 99 ? k : 1024;
    if (ef_par(P_ESYNC)) {
        T[0] = ESYNC_UNITS[esync_idx(ef_par(P_ATK))];
        T[1] = ESYNC_UNITS[esync_idx(ef_par(P_DEC))];
        T[3] = ESYNC_UNITS[esync_idx(ef_par(P_REL))];
        k = T[0] + T[1] + T[3];
        T[2] = k < 288 ? 384 - k : 96 + k / 8;
        un = k += T[2];
    }
    for (x = 0; x < 4; x++)
        T[x] = (z += T[x]) * w / k;
    for (x = 0; x < w; x++)
        h[x] = (uint8_t)ef_cl(x < T[0]   ? ef_ex(x * 256 / T[0])
                              : x < T[1] ? 256 - ((256 - s) * ef_ex((x - T[0]) * 256 / (T[1] - T[0])) >> 8)
                              : x < T[2] ? s
                              : x < T[3] ? s - (s * ef_ex((x - T[2]) * 256 / (T[3] - T[2])) >> 8) : 0, 0, 255);
    return un;
}
/* em que coluna desse desenho está a voz mais nova (-1: nada soa) */
UI_SMALL static int32_t ef_env_x(const uint8_t *h, const int32_t *T)
{
    static uint32_t t0;
    const voice_t *v = ef_voz();
    int32_t e, x, fim;
    if (!v)
        return -1;
    e = v->env >> 16;
    x = v->stage == 1u ? 0 : T[0];
    fim = v->stage == 1u ? T[0] : T[1];
    if (v->stage == 3u && ce_p(P_SUS) && e <= (ce_p(P_SUS) * 255 >> 8) + 3)    /* (solta antes de chegar ao FICA: acaba de descer por ali) */
        x = T[2], fim = T[3];
    while (x < fim - 1 && (v->stage == 1u ? h[x] < e : h[x] > e))
        x++;
    if (v->stage != 2u || x < fim - 2)
        t0 = ef_t();
    else                                        /* nota segurada: anda cada vez mais devagar até o fim do FICA */
        x = T[1] + ((T[2] - T[1] - 1) * rod_ex((int32_t)(((ef_t() - t0) >> 4))) >> 8);
    return x;
}
/* a nota de agora na curva: por onde ela já passou fica grosso e azul (foi: um bit por coluna), e some 0,7 s depois do fim */
static struct { uint32_t age, fim; int16_t x; uint8_t fase, foi[30]; } ef_nota;
UI_SMALL static void ef_segue(const uint8_t *h, const int32_t *T)
{
    const voice_t *v = ef_voz();
    int32_t x = ef_env_x(h, T), de = ef_nota.x;
    if (!v) {
        if (ef_nota.fase && ef_t() - ef_nota.fim > 700u)
            ef_nota.fase = 0;
        return;
    }
    if (!ef_nota.fase || v->age != ef_nota.age) {
        memset(ef_nota.foi, 0, sizeof ef_nota.foi);
        de = v->stage == 3u ? x : 0;                    /* (o SOBE pode ser mais curto que um quadro) */
    } else if (v->stage == 3u && x - de > 24)
        de = x;                                         /* soltou: pula para o SOME, na altura em que estava */
    ef_nota.age = v->age;
    ef_nota.fase = v->stage;
    ef_nota.fim = ef_t();
    ef_nota.x = (int16_t)x;
    for (; de <= x && de < 240; de++)
        ef_nota.foi[de >> 3] |= (uint8_t)(1u << (de & 7));
}
/* az: a fase pintada de azul; grade: a cor das batidas */
UI_SMALL static void ef_env_tela(int32_t az, uint32_t grade)
{
    uint8_t h[240];
    int32_t T[4], x, y, k, p, un = ef_envelope(h, 240, T), b = 1;
    for (x = 0; x < 240; x++) {
        y = 170 - h[x] * 148 / 255;
        k = x < T[0] ? 0 : x < T[1] ? 1 : x < T[2] ? 2 : 3;
        for (p = 0; p < 8 && y + p * 10 < 170; p++)
            ef_col(x, y + p * 10, p == 7 || y + p * 10 + 10 > 170 ? 170 : y + p * 10 + 10, k == az ? T_A : T_B, k == az ? 16 : 8 - p);
    }
    while (un > b * 96 * 8)
        b *= 2;
    for (k = 0; k * b * 96 < un; k++) {                 /* no ritmo: uma linha e um número por batida */
        x = k * b * 96 * 240 / un;
        tl_rd(x, 18, 1, 152, grade, 16);
        tl_num(k * b + 1, x + 4, 18, grade, 1, 0);
    }
    for (x = 0; x < 240; x++)
        ef_fio(x, 170 - h[x] * 148 / 255, T_B, 3, 16, !x);
    ef_b(0, 170, 240, 1);
    ef_segue(h, T);
    if (!ef_nota.fase)
        return;
    for (x = 0, k = 1; x < 240; x++)
        if (ef_nota.foi[x >> 3] >> (x & 7) & 1)
            ef_fio(x, 168 - h[x] * 148 / 255, T_A, 6, 16, k), k = 0;
        else
            k = 1;
    x = ef_cl(ef_nota.x, 0, 239);
    y = 170 - h[x] * 148 / 255;
    ef_tr(x, 18, 1, 152, 16);
    ef_ponto(ef_cl(x, 7, 232), y, 7, T_B);
    {                                                   /* em que parte da curva ela está */
        const char *n = PT[0][1 + (ef_nota.fase - 1u) % 3u + (ef_nota.fase == 3u)];
        if (ef_nota.fase == 2u && x >= T[1] - 1)
            n = PT[0][3];
        p = x > 150 ? x - 14 - tl_larg(n, 1) : x + 14;
        y = ef_cl(y - 7, 28, 150);
        tl_r(p - 3, y - 2, tl_larg(n, 1) + 6, 18, T_P);
        tl_alto(n, p, y, T_B, 0);
    }
}
UI_SMALL static void ce_env(void) { ef_env_tela(ce.mexe, T_CZ); }
UI_SMALL static void ce_env_dest(void)
{
    uint8_t h[240];
    int32_t T[4], x, f = ef_foco(), q = (ef_q((uint32_t)f) - 128) * 2, p;
    uint32_t c = ef_az(f);
    if (f == 3) {                                               /* RITMO: a curva inteira, solta ou presa às batidas */
        ef_env_tela(-1, ef_az(3));
        if (!ef_par(P_ESYNC))
            tl_alto("EM SEGUNDOS", 236, 17, T_B, 2);
        return;
    }
    ef_envelope(h, 76, T);
    for (x = 0; x < 76; x++)
        ef_col(4 + x, 168 - h[x] * 140 / 255, 168, T_B, 7);
    ef_pontilha(82);
    p = ef_env_x(h, T);
    if (p >= 0)
        ef_ponto(4 + p, 168 - h[p] * 140 / 255, 3, T_A);
    if (f == 1)
        ef_tr(88, 92, 148, 1, 8);
    for (x = 0; x < 148; x++) {
        int32_t e = h[(x >> 1)];
        if (f == 1)                                             /* altura: a nota sobe ou desce e volta */
            ef_fio(88 + x, 92 - q * e / 1000, c, 2, 16, !x);
        else if (f == 2) {                                      /* forma: o pulso abre e fecha */
            int32_t l = 15 + q * e / 5200;
            ef_fio(88 + x, x % 30 < l ? 46 : 138, c, 2, 16, !x);
        } else if (x % 12 == 0) {                               /* brilho: quanto som passa a cada instante */
            e = ef_cl(74 + q * e / 950, 4, 148);
            tl_rd(88 + x, 168 - e, 11, e, c, q && c == T_A ? 12 : 8);
        }
    }
}
/* a onda lenta da faixa: um ponto dela na fase a (1024 a volta); volta: quantas voltas atrás */
static int8_t ef_sh[8];                         /* S&H: os sorteios que já passaram */
static uint32_t ef_sh_r;
static int32_t ef_lenta(int32_t a)
{
    int32_t f = ef_par(P_LWAVE), v;
    if (f == 4)
        v = a < 0 ? ef_sh[((-a - 1) >> 10) & 7] * 256 : (int32_t)(TSOM->lfo_rnd >> 16) - 32768;
    else
        v = f == 1 ? osc_tri((uint32_t)a << 22) : f == 2 ? (a & 1023) * 64 - 32768 : f == 3 ? ((a & 1023) < 512 ? 32767 : -32767) : tl_sen(a);
    return ef_par(P_LPOL) ? ((v + 32768) >> 1) : v;
}
UI_SMALL static void ef_sorteios(void)
{
    const track_t *tk = TSOM;
    uint32_t i;
    if (tk->lfo_rnd != ef_sh_r) {
        for (i = 7; i; i--)
            ef_sh[i] = ef_sh[i - 1u];
        ef_sh[0] = (int8_t)((int32_t)(ef_sh_r >> 24) - 128);
        ef_sh_r = tk->lfo_rnd;
    }
}
UI_SMALL static void ef_rastro(int32_t pas)     /* o ponto está em x 199; à esquerda, por onde ele passou */
{
    int32_t x, a0 = (int32_t)(TSOM->lfo_ph >> 22), en = (ce_p(P_LFADE) * 200 >> 8), y = 92, m = ef_par(P_LPHASE) * 8;
    ef_sorteios();
    for (x = 0; x < 200; x++) {
        int32_t a = a0 - ((199 - x) * pas >> 4), v = ef_lenta(a);
        if (x < en)
            v = (v >> 8) * (30 + 226 * x / en);
        y = 92 - ((v >> 6) * 66 >> 9);
        ef_fio(x, y, T_B, 2, 16, !x);
        if (m && ((a - m) & 1023) < ((pas + 15) >> 4) && x < 184)  /* onde cada nota começa (FREE: não recomeça) */
            ef_ponto(x, y, 4, ef_par(P_LTRIG) ? T_CZ : cur_page()->id[0] == P_LPHASE ? ef_az(0) : T_B);
    }
    ef_ponto(199, y, 11, T_A);
}
UI_SMALL static void ce_lfo(void)               /* as duas páginas: a onda passa pelas linhas do tempo */
{
    static const uint8_t D[11] = {0, 1, 2, 4, 8, 12, 16, 20, 24, 28, 32};
    uint32_t s = (uint32_t)ef_par(P_LSYNC) % 11u;
    int32_t j;
    for (j = 0; j < 5; j++)
        ef_tr(199 - j * 50, 16, 1, 152, ef_par(P_LTRIG) ? 8 : 16);
    ef_tr(0, 92, 240, 1, 8);
    ef_rastro(s ? D[s] * 384 * 16 / 239 : (308 + ce_p(P_LRATE) * 5) * 16 / 239);
}
UI_SMALL static void ef_bola(int32_t cx, int32_t cy, int32_t r, int32_t f, int32_t d)    /* bola que vira quadrado (f 0..256) */
{
    int32_t j, v = 0;
    for (j = -r; j <= r; j++) {
        int32_t w = tl_meia(r, r, j), a;
        w += ((r - w) * f >> 8);
        tl_hd(cx - w, cx + w + 1, cy + j, T_B, d);
        a = tl_abs(w - v) > 1 ? tl_abs(w - v) : 1;
        if (j == -r || j == r)
            a = w;
        tl_hd(cx - w, cx - w + a, cy + j, T_B, 16);
        tl_hd(cx + w + 1 - a, cx + w + 1, cy + j, T_B, 16);
        v = w;
    }
}
UI_SMALL static void ce_lfo_dest(void)
{
    const track_t *tk = TSOM;
    int32_t a0 = (int32_t)(tk->lfo_ph >> 22), k, x;
    int32_t al = ef_par(P_LD_PIT), br = ef_par(P_LD_FLT), fo = ef_par(P_LD_SHP), vo = ef_par(P_LD_AMP);
    ef_sorteios();
    x = (int32_t)ef_toque();                    /* 0.5: a cada nota a bola incha e solta um anel que se abre */
    if (x < 448)
        tl_aro2(120, 88, 50 + x / 20, 50 + x / 20, 1, T_B, 16 - x / 32);
    for (k = al || fo ? 4 : 0; k >= 0; k--) {
        int32_t m = (mulq15(ef_lenta(a0 - k * 57), tk->lfo_fade) >> 7);         /* -256..256 */
        ef_bola(120 + TSEL->bal * m / 400, 88 - al * m / 480, 46 + (ce.pico >> 5) - vo * (256 + m) / 2900, ef_cl((fo * m >> 6), 0, 256), k ? 0 : ef_cl(4 + br * m / 1365, 0, 16));
    }
    for (x = 0; x < 240; x += 4)
        tl_p(x, 160 - ef_lenta(x * 1024 / 240) / 5500, T_B);
    ef_ponto(ef_cl((a0 * 240 >> 10), 4, 235), 160 - ef_lenta(a0) / 5500, 3, T_A);
}

/* ------------------------------------------------------------ efeitos --- */
/* uma sala vista de frente, com o som se abrindo em anéis: t tamanho da sala, q quanto dela, ab o abafador */
UI_SMALL static void ef_sala(int32_t t, int32_t q, int32_t ab, uint32_t c, uint32_t borda)
{
    int32_t w = 36 + (t * 78 >> 8), h = 26 + (t * 44 >> 8), u = w * 55 / 100, v = (h >> 1), k, f = ef_gira(380 - (uint32_t)t) & 1023;
    tl_moldura(120 - w, 94 - h, 2 * w + 1, 2 * h + 1, borda);
    tl_moldura(120 - u, 94 - v, 2 * u + 1, 2 * v + 1, T_CZ);
    for (k = 0; k < w - u; k++)
        if (k & 4) {
            tl_p(120 - w + k, 94 - h + k * (h - v) / (w - u), T_B);
            tl_p(120 + w - k, 94 - h + k * (h - v) / (w - u), T_B);
        }
    ef_tr(121 - w, 95 - h, 2 * w - 1, (2 * h - 1) * ab / 330, 4);
    for (k = 0; k < 5 && q; k++) {
        int32_t r = (k * 1024 + f) * (6 + ((h - 10) * q >> 8)) / 5120;
        tl_aro2(120, 94, r + 4, r + 4, 1, c, 15 - (k * 1024 + f) * 13 / 5120 - (ce.pico > 12 ? 0 : 1));
    }
    tl_disco(120, 94, 3, c);
}
UI_SMALL static void ef_ecos(int32_t q, uint32_t c)     /* a primeira barra é o som; as outras, o que volta */
{
    int32_t k, h = 112 + (ce.pico >> 3);
    for (k = 62; k < 240; k += 58)
        ef_pontilha(k);
    ef_b(4, 168, 233, 1);
    ef_b(4, 168 - h, 6, h);
    for (k = 1; k < 8; k++) {
        h = h * q / (k > 1 ? 310 : 256);
        tl_rd(4 + k * 29, 168 - h, 6, h, c, 12);
    }
}
UI_SMALL static void ef_coro(int32_t vel, int32_t fundo, uint32_t c)    /* a onda e as duas cópias que balançam em volta */
{
    int32_t f = ef_gira(100 + (uint32_t)vel * 5u), o = fundo * (640 + (tl_sen(f) >> 6)) / 1800, a = (int32_t)(ef_t() / 12u);
    ef_onda(4, 236, 92, 50, 160, a - o, 0, 0, c, 1, 16);
    ef_onda(4, 236, 92, 50, 160, a + o, 0, 0, c, 1, 16);
    ef_onda(4, 236, 92, 50, 160, a, 0, 0, T_B, 1, 9);
}
UI_SMALL static void ce_envios(void)
{
    int32_t f = ef_foco(), q = ef_q((uint32_t)f), k, h, a;
    uint32_t c = ef_az(f);
    if (f == 1)
        ef_coro(120, q, c);
    else if (f == 2)
        ef_ecos(q, c);
    else if (!f)                                /* (0.4: SALA no KNOB 1, SUJEIRA no 4) */
        ef_sala(190, q, 0, c, T_B);
    else {                                      /* sujeira: a onda achata e nascem notas por cima */
        a = (int32_t)((ef_t() >> 3));
        ef_onda(4, 152, 94, 46, 442, a, 0, 0, T_B, 1, 5);
        ef_onda(4, 152, 94, 30 + q / 14, 442, a, q ? 1 : 0, q, T_B, 3, 16);
        ef_pontilha(157);
        for (k = 0, h = 100 + (q >> 3) + ce.pico / 20; k < 7; k++, h = (h * (24 + (q * 5 >> 3)) >> 8))
            tl_r(162 + k * 11, 168 - h, 7, h, k ? c : T_B);
    }
}
UI_SMALL static int32_t ef_sig(int32_t z)                /* 256 / (1 + e^-z), z em 1/16 */
{
    static const uint8_t S[9] = {128, 187, 225, 244, 251, 254, 255, 255, 255};
    int32_t a = tl_abs(z), v;
    a = a > 127 ? 127 : a;
    v = S[(a >> 4)] + ((S[(a >> 4) + 1] - S[(a >> 4)]) * (a & 15) >> 4);
    return z < 0 ? 256 - v : v;
}
/* FX 2, o filtro da faixa: uma nuvem de linha fina. f: o FILTRO, -256..256 (abaixo de 0 some o agudo: o lado direito; acima, o grave: o
 * esquerdo), e ela encolhe; r: o ASSOBIO, uma ponta na borda que some; e: o ABRE, cópias menores atrás; s: a ONDA, um halo que balança. O som de agora
 * a faz respirar; o que está girando fica azul */
UI_SMALL static void ef_nuvem(int32_t cx, int32_t cy, int32_t m, uint32_t c, int32_t d)
{
    static const int8_t B[6][3] = {{-60, 8, 20}, {-34, -6, 28}, {-2, -14, 34}, {30, -4, 27}, {56, 8, 19}, {0, 12, 22}};
    int32_t i, p;
    for (p = 0; p < 2; p++)                     /* primeiro os contornos, depois o miolo de cada bolha apaga o que ficou dentro */
        for (i = 0; i < 6; i++) {
            int32_t x = cx + B[i][0] * m / 256, y = cy + B[i][1] * m / 256, r = B[i][2] * m / 256;
            if (p)
                tl_disco(x, y, r - 1, T_P);
            else
                tl_aro2(x, y, r, r, 1, c, d);
        }
}
UI_SMALL static void ef_filtro(int32_t f, int32_t r, int32_t e, int32_t s, int32_t k)   /* k: o knob girando, -1 nenhum */
{
    int32_t a = tl_abs(f), m = 256 - a * 3 / 8 + ce.pico / 6, cy = 96, j, x;
    if (s) {                                    /* ONDA: um halo que balança */
        j = (tl_sen((int32_t)(ef_t() >> 1)) >> 8) * s >> 9;
        tl_aro2(120 + j, cy, 76 + s / 6, 56 + s / 8, 1, k == 3 ? T_A : T_B, 5);
    }
    for (j = 3; j > 0; j--)                     /* o eco: atrás, cada vez menor e mais apagado */
        if (e > j * 64)
            ef_nuvem(120 - j * 34, cy + j * 6, m * (5 - j) / 6, k == 2 ? T_A : T_B, 12 - 3 * j);
    ef_nuvem(120, cy, m, k ? T_B : T_A, 16);
    if (a > 8) {                                /* o lado que o filtro corta some */
        x = f < 0 ? 200 - a * 160 / 256 : 40 + a * 160 / 256;
        tl_rd(f < 0 ? x : 0, 20, f < 0 ? 240 - x : x, 150, T_P, 11);
        if (r)
            tl_linha(x, cy + 30, x, cy - 10 - r * 5, 1, k == 1 ? T_A : T_B), tl_disco(x, cy - 12 - r * 5, 2, k == 1 ? T_A : T_B);
    }
}
UI_SMALL static void ce_filtro(void) { ef_filtro((ef_q(0) - 128) * 2, flt_reso, tl_abs(ef_q(2) - 128) * 2, tl_abs(ef_q(3) - 128) * 2, ce.mexe); }   /* ABRE: as cópias; ONDA: o halo */
UI_SMALL static void ce_fatiador(void)
{
    uint32_t pt = sl_pattern(TSEL), ag = sl[song.sel].idx;
    int32_t md = ef_par(P_SLCR), f = ef_q(3), p, x, j, den = SL_DEN[(uint32_t)ef_par(P_SLRATE) % 6u];
    for (p = 0; p < 16; p++) {
        int32_t on = !md || ((pt >> p) & 1u), h = on ? 92 : (92 * (256 - f) >> 8);
        uint32_t c = p == (int32_t)ag ? T_A : T_B;
        x = p * 15 + 2;
        if (on || md == SL_GATE)
            tl_r(x, 92 - (h >> 1), 11, h > 1 ? h : 1, c);
        else                                    /* STUT: o pedaço que se repete */
            for (j = 0; j < 3; j++)
                tl_r(x + j * 4, 72, 2, 40, c);
        if (p % den == 0)                       /* embaixo, as batidas da música */
            tl_r(x, 156, 11, 2, ef_az(2));
        else
            tl_r(x + 5, 156, 1, 2, T_CZ);
    }
}
UI_SMALL static const char *pedal_nome(const char *l)    /* A, B e C do pedal, conforme o tipo (params.c ins_desc) */
{
    static const char *const N[4][3] = {{"A", "B", "C"}, {"GANHO", "BRILHO", "VOLUME"}, {"BITS", "TAXA", "BRILHO"}, {"VELOC", "FUNDO", "RETORNO"}};
    uint32_t k, t = (uint32_t)ef_par(P_ITYPE);
    for (k = 0; k < 3u; k++)
        if (ins_desc((int32_t)t, k)->label == l)
            return N[!t ? 0 : t < 5u ? 1 : t == 5u ? 2 : 3][k];
    return l;
}
UI_SMALL static void ce_pedal(void)                      /* três ondas, uma na frente da outra, na forma que o pedal dá */
{
    static const uint8_t P[3] = {18, 13, 10}, V[3] = {82, 65, 49};
    int32_t tp = ef_par(P_ITYPE), a = ef_q(1), b = ef_q(2), c = ef_q(3), k, x, g = 0;
    if (tp > 5)
        g = ef_gira(60 + (uint32_t)a * 6u);
    for (k = 0; k < 3; k++) {
        int32_t am = 22 + k * 2, f = k * 163 + (int32_t)((ef_t() * V[k] >> 8)), z = k < 2 ? 5 : 4 + (c >> 6), xa = -1, v = 0;
        if (tp && tp < 5)
            am = (am * (110 + (c * 146 >> 8)) >> 8);
        for (x = 0; x < 240; x++) {
            int32_t xx = tp == 5 ? x - x % (1 + (256 - b) / 24) : x, y;
            if (xx != xa) {                     /* (a taxa do CRUSH: o ponto fica parado por alguns passos) */
                int32_t s = tl_sen(f + xx * P[k]);
                xa = xx;
                if (tp > 5)                     /* os que balançam: a mesma onda um pouco depois, somada e cortada */
                    v = ((s + tl_sen(f + xx * P[k] + (tl_sen(g + xx * 3) * (b + 20) >> 14) + k * c / 3)) >> 1);
                else
                    v = ef_suja(tp, s, a), v = tp && tp < 5 ? s + ((v - s) >> 8) * (90 + (b * 166 >> 8)) : v;
            }
            y = 62 + k * 30 - ((v >> 6) * am >> 9);
            ef_col(x, y - 3, y, T_P, 16);
            ef_col(x, y, y + z, k < 2 ? T_B : ef_azul(), k < 2 ? 4 + k * 4 : 16);
            ef_col(x, y + z, 162, T_P, 16);
            ef_col(x, y + z, 162, T_B, 2 + k);
        }
    }
}
UI_SMALL static void ce_pedal_mix(void)         /* os dois nomes sempre, com quanto de cada um */
{
    int32_t m = ce_p(P_IMIX), a = (int32_t)((ef_t() >> 3)), t = ef_par(P_ITYPE), k;
    uint32_t c = ef_azul();
    char b[8];
    ef_onda(4, 117, 78, (48 * (256 - m) >> 8), 418, a, 0, 0, T_B, 2, 16);
    ef_onda(125, 238, 78, 48 * m >> 8, 418, a + (t > 5 ? tl_sen((int32_t)((ef_t() >> 2))) / 200 : 0), t, ce_p(P_IA), c, 2, 16);
    ef_pontilha(120);
    for (k = 0; k < 2; k++) {
        tl_alto(k ? "MOLHADO" : "SECO", 60 + k * 121, 136, T_B, 1);
        fmt_int(b, ((k ? m : 256 - m) * 100 + 128) >> 8);
        str_cpy(b + str_len(b), "%", 2);
        tl_alto(b, 60 + k * 121, 154, T_B, 1);
    }
}
/* o eco é uma bola que quica: a distância é o TEMPO, a altura que sobra é o REPETE. 0.5: uma bola por nota, na hora (até 4 no ar): nasce
 * com a tecla apertada, ou com o salto do volume da faixa (arpejo, música tocando). Antes era uma só, e só pelo salto do volume: a
 * segunda nota por cima da primeira não fazia o volume saltar, e a bola esperava a primeira acabar */
UI_SMALL static void ce_eco(void)
{
    static const uint8_t N24[9] = {24, 12, 6, 3, 8, 4, 18, 9, 36};
    static uint32_t nasc[4], ant, q;
    uint32_t n = N24[(uint32_t)ef_glo(G_DTIME) % 9u], ms = 2500u * n / (uint32_t)ef_glo(G_BPM), t = ef_toque(), i, j;
    int32_t w = 18 + ((int32_t)n * 5 >> 1), h = 100, x0 = 8 - (w >> 1), x, d = 3 + ef_qm(2, 13);
    if ((fm1_in.notes & ~ant) || (!t && ef_t() - nasc[q & 3u] > 120u))     /* (o salto logo depois da tecla é a mesma nota) */
        nasc[++q & 3u] = ef_t();
    ant = fm1_in.notes;
    ef_b(0, 144, 240, 1);
    for (i = 0; i < 14u && x0 < 240 && h > 1; i++) {
        for (x = 0; x <= w; x++) {
            int32_t y = 143 - h * 4 * x / w * (w - x) / w;
            if (!i && x < (w >> 1))
                continue;
            ef_fio(x0 + x, y, i || ce.mexe != 0 ? T_B : T_A, 1, d, !x || (!i && x == (w >> 1)));
        }
        for (j = 0; j < 4u && ms; j++)
            if ((t = ef_t() - nasc[j]) / ms == i) {
                x = (int32_t)(t % ms * 256u / ms);
                ef_ponto(x0 + (w * (!i && x < 128 ? 128 : x) >> 8), 139 - ((h * 4 * x >> 8) * (256 - x) >> 8), 5, T_A);
            }
        x0 += w;
        h = h * ef_q(i ? 1 : 3) / 270;
    }
}
UI_SMALL static void ce_sala(void)
{
    int32_t f = ef_foco();
    if (f < 2)
        ef_sala(ef_q(0), 256, ef_q(1), f == 1 && ce.mexe == 1 ? T_A : ce.mexe == 0 ? T_A : T_B, ef_az(0));
    else
        ef_coro(ef_q(2), ef_q(3), ef_azul());
}
UI_SMALL static void ce_orbita(void)           /* ÓRBITA (0.4): a tela do planeta do motor GRAIN; a poeira em volta são os grãos */
{
    int32_t *e = mt.e;
    mt_le();
    e[1] = orb_par[0] * 85;                     /* ESTILO: de onde as pedras partem */
    e[3] = orb_par[1] * 2;                      /* PEDRAS: quantas */
    e[2] = 40 + orb_par[2] * 26;                /* VOLTAS: o tamanho delas */
    e[5] = e[7] = orb_par[3] * 2;               /* ÓRBITA: o quanto se espalham, e a luz do planeta */
    e[4] = 128;
    e[6] = mc_live * 32;                        /* os grãos tocando agora: tremem */
    mt.nv = mc_live * 24;
    mt_planeta();
}
UI_SMALL static void ce_mestre(void)            /* um sol: a poeira em volta, o respiro a cada bumbo, o filtro que cobre */
{
    int32_t j, r, d = (32767 - duck.g1) / 1600, f = (ef_q(2) - 128) * 2, k, n = ROLL_DEN[(uint32_t)ef_glo(G_ROLL) % 5u], b = ef_batida();
    uint32_t i, c = ef_az(0);
    for (i = 0; i < 12u + (uint32_t)ef_q(0); i++) {
        uint32_t s = tl_sorte(i + 5u);
        tl_p((int32_t)((s + ef_t() / 90u) % 240u), 16 + (int32_t)((s >> 12) % 152u), i < 12u ? T_B : c);
    }
    r = 34 - d;
    if (ef_q(1))                                /* até onde ele encolhe quando o bumbo bate */
        tl_aro2(120, 92, 36 + ef_q(1) / 13, 36 + ef_q(1) / 13, 1, ef_az(1), 8);
    tl_disco(120, 92, r + 14, T_P);
    tl_elipse(120, 92, r + 14, r + 14, T_B, 2);
    tl_elipse(120, 92, r + 7, r + 7, T_B, 5);
    for (j = -r; j <= r; j++) {
        int32_t w = tl_meia(r, r, j), o = ((256 - tl_abs(f)) * 2 * r >> 8), v = w;
        tl_hd(120 - w, 121 + w, 92 + j, T_B, 16);
        if (v >= 0 && tl_abs(f) > 8) {          /* (a sombra: outro disco, cortado na borda deste) */
            tl_hd(f > 0 ? 120 + o - v > 121 - w ? 120 + o - v : 121 - w : 121 - w, f > 0 ? 120 + w : 121 - o + v < 120 + w ? 121 - o + v : 120 + w, 92 + j, T_P, 16);
        }
    }
    for (k = 0; k < n; k++) {                   /* o rolo: quantas batidas por tempo */
        ef_raio(k * 1024 / n, 64, 70, ((b & 255) * n >> 8) == k ? 3 : 1, ef_az(3));
    }
}
/* o disco. cheio: o brilho; co: os sulcos; v: o balanço; n: quantos estalos; t: o relógio que o gira; te: o dos estalos; br: quanto o braço vai para dentro;
 * az: a parte em azul (1 sulcos, 2 braço, 3 brilho, -1 nada) */
UI_SMALL __attribute__((noinline)) static void ef_disco(int32_t cheio, int32_t co, int32_t v, int32_t n, uint32_t t, uint32_t te, int32_t br, int32_t az)
{
    uint32_t i;
    int32_t j, x;
    /* 0.5, etapa 5: o disco no prato, visto do lado. VOLUME abre o brilho, COR acende os sulcos, MOVIMENTO balança o disco e faz a
     * agulha estalar. O risco do selo dá a volta em 1,8 s (33 rotações) */
    tl_elipse(112, 113, 104, 46, T_B, 16);
    tl_elipse(112, 112, 104, 46, T_P, 16);
    tl_aro2(112, 104, 104, 46, 1, T_B, 16);
    for (j = 34; j < 102; j += 3) {
        tl_aro2(112, 104, j, j * 46 / 104, 1, az == 1 ? T_A : T_B, 2 + (co >> 6));
        for (x = -10 - cheio / 6; x < 10 + cheio / 6; x += 2) {
            int32_t a = 146 + x + (v >> 3) + (tl_sen(j * 9 + (int32_t)t / 4) >> 13), c = j * tl_cos(a) >> 15, s = j * 46 / 104 * tl_sen(a) >> 15;
            tl_p(112 + c, 104 + s, az == 3 ? T_A : T_B);
            tl_p(112 - c, 104 - s, az == 3 ? T_A : T_B);
        }
    }
    tl_elipse(112, 104, 30, 13, T_B, 16);
    j = (int32_t)(t * 146u >> 8);
    tl_linha(112, 104, 112 + (25 * tl_cos(j) >> 15), 104 + (11 * tl_sen(j) >> 15), 2, T_P);
    tl_elipse(216, 50, 11, 6, T_B, 16);                     /* o braço e a agulha */
    tl_r(214, 34, 5, 13, T_B);
    tl_linha(216, 34, 166 - br, 112, 3, az == 2 ? T_A : T_B);
    tl_linha(168 - br, 110, 160 - br, 119, 7, az == 2 ? T_A : T_B);
    for (i = 0; i < (uint32_t)n; i++) {
        uint32_t s = tl_sorte(i + te / 80u * 64u);
        x = 134 - br + (int32_t)((s & 31u) + (s >> 5 & 31u)), j = 116 - (int32_t)((s >> 10 & 31u) * (s >> 15 & 31u) >> 4);
        tl_r(x - 1, j - 1, 5, 5, T_P);
        tl_r(x, j, 3, 3, T_B);
    }
}
/* o fundo como ele é (0.4): FUNDO troca o desenho, VOLUME a força (cheio 0..256), COR o tom, MOVIMENTO a agitação, em todos */
UI_SMALL static void ef_campo(uint32_t k, int32_t cheio, int32_t co, int32_t mx)
{
    uint32_t i, n = 12u + (uint32_t)((cheio * 130 >> 8)), t = ef_t();
    int32_t x, j, v = ((tl_sen((int32_t)(t / 3u)) >> 8) * mx >> 8);
    uint32_t ta = t * (uint32_t)(64 + mx) >> 7;          /* o relógio da agitação: mais rápido com MOVIMENTO */
    if (!k) {
        ef_tr(0, 92, 240, 1, 4);
        return;
    }
    if (k == TX_VINYL) {
        ef_disco(cheio, co, v, cheio ? 1 + mx / 20 : 0, t, ta, 0, -1);
    } else if (k == TX_TAPE || k == TX_WIND || k == TX_WAVES) {
        int32_t f = k == TX_WIND ? 2 : 23, g = 2 + cheio / 26;   /* vento: ondas largas; mar: ainda mais; fita: tremor */
        if (k == TX_WAVES)                      /* o mar sobe e quebra junto com o som */
            g = g * (40 + (tl_sen((int32_t)(ta >> 3)) >> 9) + mx / 4) >> 6;
        for (j = 24; j < 168; j += 16)
            for (x = 0; x < 240; x++) {
                int32_t y = k == TX_WAVES ? j + ((tl_sen(x * 5 - (int32_t)(ta >> 1) + j * 2) >> 8) * g * 3 >> 9) :
                            j + (((tl_sen(x * 5 + (int32_t)(ta >> 2) + j * 7) >> 8) + (tl_sen(x * f - (int32_t)(ta >> 1)) >> 8) * (mx + 40) / (200 + f * 15)) * g >> 7);
                ef_fio(x, y, T_B, 1, k == TX_WAVES ? 16 : 5 + co / 23, !x);   /* (o mar: linha cheia; pontilhada, faz moiré) */
                if (k == TX_WAVES && y < j - g / 2 && (tl_sorte((uint32_t)(x + j * 240) + ta / 90u) & 15u) < 2u + (uint32_t)co / 32u)
                    ef_b(x, y - 3, 1, 1);       /* a espuma nas cristas; COR: mais ou menos espuma */
            }
    } else if (k == TX_RAIN) {
        for (i = 0; i < n + (uint32_t)mx / 2u; i++) {
            uint32_t s = tl_sorte(i + 3u);
            int32_t y = (int32_t)(((s >> 8) + ta * (130u + (s >> 20) % 130u) / 1000u) % 156u), h = ((4 + (int32_t)(s >> 27) % 12) * (150 + co) >> 8);
            ef_b((int32_t)(s % 240u) + (v * 9 >> 7), 16 + y, 1, h < 156 - y ? h : 156 - y);
        }
    } else {                                    /* rádio: um ponto por sorteio */
        int32_t g = 5 - (co * 3 >> 8), y;
        uint32_t s = tl_sorte(ta / 80u), lm = ((uint32_t)cheio * 90u >> 8) + 4u + (uint32_t)mx / 8u;
        for (y = 16; y < 170; y += g) {
            uint32_t l = tl_sen(y * 12 + (int32_t)((t >> 1))) > 12000 - mx * 40 ? lm * 2u : lm;
            for (x = 0; x < 240; x += g) {
                s ^= s << 13, s ^= s >> 17, s ^= s << 5;
                if ((s & 255u) < l)
                    ef_b(x, y, g - 1, g - 1);
            }
        }
    }
}
UI_SMALL static void ce_textura(void) { ef_campo((uint32_t)ef_glo(G_TXSRC), ce_g(G_TXLVL), ce_g(G_TXTONE), ce_g(G_TXMOVE)); }

/* ------------------------------------------------------------ notas --- */
UI_SMALL static void ce_tom(void)               /* as doze notas em roda: a escala acende, o acorde desenha uma forma */
{
    const track_t *t = TSEL;
    uint32_t m = t->p[P_SCALE] ? scale_mask(t) : 0xFFFu, ac = 0, so = 0, i, nc;
    uint8_t c[4];
    int32_t ton = t->p[P_ROOT], n, qt = t->p[P_QUANT];
    nc = chord_notes(t, 60u + (uint32_t)ton, c);
    for (i = 0; i < nc; i++)
        ac |= 1u << (c[i] % 12u);
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate)
            so |= 1u << (t->v[i].note % 12u);
    for (i = 0; nc > 1u && i < nc; i++) {
        int32_t a = c[i] % 12u * 1024 / 12, b = c[(i + 1u) % nc] % 12u * 1024 / 12;
        tl_linha(ef_px(a, 64), ef_py(a, 64), ef_px(b, 64), ef_py(b, 64), 2, T_A);
    }
    for (n = 0; n < 12; n++) {
        int32_t a = n * 1024 / 12, x = ef_px(a, 64), y = ef_py(a, 64);
        uint32_t s = (so >> n) & 1u, z = (ac >> n) & 1u;
        if ((m >> ((uint32_t)(n - ton + 12) % 12u)) & 1u) {
            tl_disco(x, y, 13, T_P);
            tl_disco(x, y, 12, T_B);
            if (!s)
                tl_disco(x, y, 11, z ? T_A : T_P);
            ef_txt((1354 >> n) & 1 ? "#" : N_NOTE[n], x + 1, y - 3, s ? T_P : T_B);
        } else if (qt == 1) {                   /* guia: a tecla de fora cai na nota de baixo */
            ef_arco(64, 65, a - 52, a, ef_az(2));
            tl_disco(x, y, 3, ef_az(2));
        } else if (!qt)
            tl_disco(x, y, 1, T_B);
    }
}
UI_SMALL static void ce_acorde(void)            /* quatro cordas: a altura é SUBIR, a barriga é o DEDILHA */
{
    int32_t i, y, st = ef_par(P_STRUM), g = ef_par(P_VLEAD) ? 3 : 1;
    uint32_t dt = ef_toque();
    for (i = 0; i < 4; i++) {
        int32_t o = st < 0 ? 3 - i : i, x = 47 + i * 48, yb = 92 - (ef_par(P_TRANS) * 5 >> 2) - i * 8, a, b, ant = x;
        a = (int32_t)dt - o * tl_abs(st) * 3;   /* (as notas do acorde vêm uma depois da outra: três vezes mais devagar) */
        b = a >= 0 && a < 700 ? ((tl_sen(a * 10) >> 8) * (700 - a) / 700 * 7 >> 7) : 0;
        b += o * st / 24;
        for (y = 16; y < 170; y++) {
            int32_t xx = x + ((tl_sen((y - 16) * 512 / 154) >> 8) * b >> 7);
            ef_b(xx < ant ? xx : ant, y, tl_abs(xx - ant) + g, 1);
            ant = xx;
        }
        yb = ef_cl(yb, 24, 162);
        ef_ponto(x + (g >> 1) + ((tl_sen((yb - 16) * 512 / 154) >> 8) * b >> 7), yb, 8, (a >= 0 && a < 300 && dt < 2000u) || ce.mexe == 0 ? T_A : T_B);
    }
}
/* em que ordem o arpejo passa pelas notas (seq.c arp_pick, sem mexer em nada): o lugar da nota i de len */
UI_SMALL static uint32_t ef_ordem(uint32_t m, uint32_t i, uint32_t len)
{
    uint32_t cyc = len > 1u ? 2u * len - 2u : 1u, k = i % cyc;
    switch (m) {
    case AM_DN: return len - 1u - i % len;
    case AM_UPDN: return k < len ? k : cyc - k;
    case AM_DNUP: return k < len ? len - 1u - k : k - (len - 1u);
#if ARP_SORTE
    case AM_RND: return arp_on[song.sel % NPART] == len ? arp_ord[song.sel % NPART][i % len] : (i * 5u + 2u) % len;       /* (a ordem desta volta) */
#else
    case AM_RND: return tl_sorte(i + 1u) % len;
#endif
    case AM_WALK: return (i * 5u / 3u + (i & 1u)) % len;
    case AM_CONV:
    case AM_DIVG:
        k = m == AM_DIVG ? len - 1u - i % len : i % len;
        return (k & 1u) ? len - 1u - (k >> 1) : (k >> 1);
    case AM_PINKY: return (k & 1u) ? len - 1u : (k >> 1);
    case AM_THUMB: return len > 1u && (k & 1u) ? 1u + (k >> 1) : 0u;
    default: return i % len;
    }
}
/* as notas na mão (ou dó mi sol, sem nenhuma) e quantas o caminho dá antes de repetir */
UI_SMALL static uint32_t ef_arp(uint32_t *l, uint32_t *n)
{
    const track_t *tk = TSEL;
    uint32_t c = 0, len = tk->nheld ? arp_list(tk, l, &c) : 0, m = (uint32_t)ef_par(P_AMODE), o;
    if (!len) {
        for (o = 0; o < (uint32_t)ef_par(P_AOCT) * 3u; o++)
            l[len++] = 60u + o / 3u * 12u + (o % 3u * 7u >> 1) + (o % 3u == 1u);
        if (m == AM_REPEAT)
            len = 1;
        c = len > 3u ? 3u : len;
    }
    if (m == AM_UP8)
        l[len++] = l[0] + 12u * (uint32_t)ef_par(P_AOCT);
    *n = m == AM_UPDN || m == AM_DNUP || m == AM_PINKY || m == AM_THUMB ? 2u * len - 2u
         : (m == AM_RND && !ARP_SORTE) || m == AM_WALK ? 12u : m == AM_CHORD ? (uint32_t)ef_par(P_AOCT) : len;
    *n = *n < 1u ? 1u : *n > 24u ? 24u : *n;
    return m == AM_CHORD ? c : len;
}
UI_SMALL static void ce_arp(void)               /* a roda do arpejo, no sentido do relógio desde o alto: cada ponto é uma nota, longe do centro é mais aguda;
                                                 * por fora, o nome dela (até 12; com mais, só a que soa) */
{
    const track_t *tk = TSEL;
    static uint32_t fixo = 99u;                 /* o número do centro: o último passo tocado, sem piscar entre as notas */
    uint32_t l[65], n, len = ef_arp(l, &n), i, j, m = (uint32_t)ef_par(P_AMODE), lo = 127, k = tk->arp_note ? tk->arp_idx % n : 99u, q;
    int32_t oc = ef_par(P_AOCT), r = 0, x, y, px = 0, py = 0, g = 2 + (ce_p(P_AGATE) >> 6), d = 4 * DIV_DEN[(uint32_t)ef_par(P_ARATE) % 6u], ex;
    for (i = 0; i < len; i++)
        lo = l[i] < lo ? l[i] : lo;
    for (i = 1; i <= (uint32_t)oc; i++)
        tl_aro(120, 92, 18 + (int32_t)i * 38 / oc, ef_az(2));
    for (i = 0; i < (uint32_t)d; i++)           /* em volta, quantas notas cabem num compasso */
        ef_raio((int32_t)i * 1024 / d, 61, i & 3u ? 61 : 63, 2, ef_az(3));
    ex = 12 * oc;
    for (j = 0; j < 2u * n + 1u; j++) {         /* primeiro os traços, depois os pontos */
        i = j < n + 1u ? j % n : j - n - 1u;
        q = i == k && (m == AM_RND || m == AM_WALK) ? tk->arp_note : l[ef_ordem(m, i, len) % len];
        if (m == AM_CHORD)
            r = 18 + (int32_t)i * 38 / oc + 9;
        else
            r = 20 + ef_cl((int32_t)(q - lo), 0, ex) * 34 / ex;
        x = ef_px((int32_t)(i * 1024u / n), r);
        y = ef_py((int32_t)(i * 1024u / n), r);
        if (j && j <= n)
            tl_linha(px, py, x, y, 1, T_B);
        px = x, py = y;
        if (j > n || n == 1u) {
            if (tk->nheld && m && m != AM_CHORD && (n <= 12u || i == k)) {
                int32_t nx = ef_px((int32_t)(i * 1024u / n), 80), ny = ef_py((int32_t)(i * 1024u / n), 74) - 3;
                if (i == k)
                    tl_r(nx - tl_larg(N_NOTE[q % 12u], 1) / 2 - 3, ny - 3, tl_larg(N_NOTE[q % 12u], 1) + 5, 13, T_A);
                ef_txt(N_NOTE[q % 12u], nx, ny, T_B);
            }
            if (i == k)
                tl_disco(x, y, 10, T_B), tl_disco(x, y, 8, T_A);
            else                                /* (a faixa dividida: as duas mãos juntas, o lado escolhido em azul) */
                tl_disco(x, y, g, split_vale ? ((mao_de((track_t *)tk, q) != tk) == mao_lado ? T_A : T_B) : ef_az(1));
        }
    }
    if (k < 99u)
        fixo = k;
    if (!m)
        ef_txt(ef_par(P_AHOLD) ? "PARADO" : "DESLIGADO", 121, 89, T_B);
    else if (fixo < n)
        tl_num((int32_t)fixo + 1, 121, 85, T_B, 2, 1);
}
/* um passo numa roda de n: onde começa (com o swing) e quanto dura */
UI_SMALL static void ef_passo(int32_t i, int32_t n, int32_t sw, int32_t gate, int32_t r0, int32_t r1, uint32_t c)
{
    int32_t a = (i * 256 + (i & 1 ? (sw >> 1) : 0)) * 4 / n, w = (gate * (i & 1 ? 512 - sw : 512 + sw) >> 7) / n;
    ef_arco(r0, r1, a, a + (w > 2 ? w : 2), c);
}
UI_SMALL static void ce_arp2(void)              /* os 16 passos em roda: o LOAD cala alguns, o GATE dá o tamanho */
{
    const track_t *tk = TSEL;
    uint32_t tr = song.sel % NPART, ld = arp_load[tr], m = ld ? SL_PAT[(ld - 1u) % SL_NPAT] : 0xFFFFu, i, j;
    uint32_t soa = tk->nheld && ef_par(P_AMODE), ag;
    ag = (soa ? song.playing ? tk->arp_abs : arp_conta[tr] : (uint32_t)ef_batida() * DIV_DEN[(uint32_t)ef_par(P_ARATE) % 6u] >> 8) & 15u;
    if (ce.mexe == 3) {                         /* escolhendo o LOAD: os 16 desenhos */
        for (i = 0; i < 16u; i++) {
            int32_t x = (int32_t)(i & 3u) * 60 + 5, y = 18 + (int32_t)(i >> 2) * 38;
            if (i + 1u == ld)
                tl_r(x - 4, y - 2, 58, 36, T_A);
            tl_num((int32_t)i + 1, x, y, T_B, 1, 0);
            for (j = 0; j < 16u; j++)
                ef_b(x + (int32_t)j * 3, (SL_PAT[i] >> j) & 1u ? y + 14 : y + 27, 2, (SL_PAT[i] >> j) & 1u ? 15 : 2);
        }
        return;
    }
    for (i = 0; i < 16u; i++) {
        if ((m >> i) & 1u)
            ef_passo((int32_t)i, 16, ef_q(2), 20 + ef_qm(1, 210), 40, 70, soa && i == ag ? T_A : T_B);
        else
            ef_arco(42, 43, (int32_t)i * 64 + 6, (int32_t)i * 64 + 56, T_B);
        if (i == ag)
            ef_arco(75, 76, (int32_t)i * 64 + 4, (int32_t)i * 64 + 60, soa ? T_B : ef_az(0));
    }
    if (ld)
        tl_num((int32_t)ld, 122, 74, T_B, 3, 1);
    ef_txt(ld ? "LOAD" : "SEM LOAD", 121, ld ? 100 : 89, T_B);
}
UI_SMALL static void ce_padrao(void)            /* a roda do padrão: um compasso ou vários dão a volta */
{
    const track_t *tk = TSEL;
    int32_t n = ef_cl(ef_par(P_SLEN), 1, NSTEP), i, g = 14 + ef_qm(3, 218), sw = ef_q(2), b;
    uint32_t u = div_units((uint32_t)ef_par(P_SDIV));
    for (i = 0; i < n; i++) {
        if (trk_step_on(tk, (uint32_t)i))
            ef_passo(i, n, sw, g, 50, 71, T_B);
        else
            ef_passo(i, n, sw, n > 1 ? 150 : 250, 60, 61, T_B);
    }
    if (song.playing)
        ef_passo((int32_t)(tk->seq_idx % (uint32_t)n), n, sw, 230, 77, 78, T_A);
    b = (int32_t)(u / (BEAT_U / 24u)) * n;      /* por dentro, as batidas que cabem nessa volta */
    for (i = 0; i * 24 < b && b; i++) {
        int32_t a = i * 24 * 1024 / b, r = i & 3 ? 1 : 3;
        if (i & (b > 6720 ? 15 : b > 1680 ? 3 : 0))
            continue;
        tl_disco(ef_px(a, 40), ef_py(a, 40), r, ef_az(1));
    }
}

/* as teclas do FM-1, e em qual delas uma mão acaba e a outra começa (0.5: a divisão é uma tecla, parada com OCT, SUBIR e escala) */
#define mao_tecla() ((int32_t)split_key)
UI_SMALL static int32_t ef_teclas(int32_t y, int32_t h)         /* desenha; devolve onde a divisão cai (-1: fora do teclado) */
{
    int32_t k, p, w, sx = -1, sk = mao_tecla();
    for (p = 0; p < 2; p++)                     /* primeiro as brancas, depois as pretas por cima */
        for (k = w = 0; k < 27; k++) {
            uint32_t pt = 0x52Au >> (k % 12) & 1u, c = (fm1_in.notes >> k) & 1u ? T_A : pt ? T_P : T_B;
            if (k == sk)
                sx = w * 15 - !pt;
            if (p && pt) {
                ef_b(w * 15 - 6, y, 11, h * 6 / 10);
                tl_r(w * 15 - 5, y, 9, h * 6 / 10 - 1, c);
            } else if (!p && !pt)
                tl_rd(w * 15, y, 14, h, c, c == T_B && split_on && k >= sk ? 8 : 16);
            w += !pt;
        }
    return sx;
}
/* a faixa c: o número dela, B a bateria */
UI_SMALL static const char *mao_nome(uint32_t c)
{
    static const char N[4][2] = {"1", "2", "3", "B"};
    return N[c & 3u];
}
/* um teclado pequeno, 49 x 13, da faixa dividida: E e D, o lado que PRESETS muda cheio (azul). f: a cor do fundo, c: a do desenho */
UI_SMALL static void mao_mini(int32_t x, int32_t y, uint32_t f, uint32_t c)
{
    uint32_t p, k, az = f == T_A ? c : T_A;
    int32_t s = 0, sk = mao_tecla();
    for (k = 0; (int32_t)k < sk && k < 27u; k++)
        s += 3 * !(0x52Au >> (k % 12u) & 1u);
    s = sk <= 0 ? -1 : sk >= 27 ? 49 : clamp(s, 6, 42);   /* (a divisão fora do teclado: um lado só, o que toca) */
    for (p = 0; p < 2u; p++, x += s + 1, s = 48 - s) {
        uint32_t cheia = p == mao_lado;
        if (s <= 0)
            continue;
        tl_r(x, y, s, 13, cheia ? az : f);
        tl_moldura(x, y, s, 13, c);
        tl_g(p ? "D" : "E", x + s / 2 + 1, y + 2, cheia && az == c ? f : c, 1, 1);
    }
}
/* SEL, página 3: as duas mãos à esquerda, cada uma com um fio até o seu som; à direita, a lista de sons andando (o de antes e o de depois,
 * cinza). Embaixo o teclado e a tecla em que as mãos se separam. Com som de um lado, uma bola corre no fio dele */
UI_SMALL static void ce_maos(void)
{
    static const char *const MAO[2] = {"ESQUERDA", "DIREITA"};
    int32_t p, d, x, sx, liga = split_on && mao_trk == song.sel, sk = mao_tecla();
    uint32_t lado = sk <= 0 ? 0u : sk >= 27 ? 0x7FFFFFFu : (1u << sk) - 1u;
    for (p = 0; p < 2; p++) {
        uint32_t c = liga ? (ce.mexe == p + 1 || (ce.mexe < 0 && p == mao_lado) ? T_A : T_B) : T_CZ, n = lado_pos((uint32_t)p);
        int32_t y0 = 44 + p * 44, u = (int32_t)(ef_t() & 1023u);
        char b[14];
        tl_g(MAO[p], 2, y0 - 3, c, 1, 0);
        for (d = -1; d < 2; d++) {
            if ((int32_t)n + d < 0 || (d > 0 && !lista_nome_ok(n + 1u)))   /* (nada depois do último) */
                continue;
            lista_nome(n + (uint32_t)d, b);
            b[12] = 0;
            tl_g(b, 122, y0 - 3 + d * 12, d ? T_CZ : liga ? T_B : T_CZ, 1, 0);
        }
        for (x = 70; x < 116; x++)
            ef_fio(x, y0, c, 1, liga ? 16 : 8, x == 70);
        tl_disco(66, y0, 4, c);
        tl_disco(116, y0, 3, c);
        if (liga && fm1_in.notes & (p ? ~lado : lado))
            tl_disco(70 + (46 * u >> 10), y0, 3, T_A);
    }
    if (!liga)
        tl_g(split_on ? "OUTRA FAIXA DIVIDIDA" : NO_SMK("KNOB 1 LIGA", "K1 LIGA"), 120, 16, T_B, 1, 1);
    sx = ef_teclas(124, 46);
    if (liga && sx >= 0)
        tl_r(sx - 1, 119, 2, 53, ef_az(3) == T_A ? T_A : T_B);
}
/* as notas gravadas em 16 passos, cada uma no seu instante; velho: onde estavam antes de acertar */
UI_SMALL static uint32_t ef_batidas(const step_t *st, const int8_t *mi, uint32_t pg, uint32_t velho)
{
    uint32_t j, n = 0, dr = is_drum(TSEL);
    for (j = pg; j < pg + 16u && (int32_t)j < ef_par(P_SLEN); j++) {
        uint32_t m = dr ? dstep_mask((const dstep_t *)(const void *)&st[j]) : 0, l = 0;
        int32_t x, y;
        if (dr ? !m : !step_on(&st[j]))
            continue;
        while (dr && !(m >> l & 1u))
            l++;
        l = dr ? l : st[j].note[0] % 24u * 2u / 3u;
        x = (int32_t)(j - pg) * 15 + mi[j] * 15 / 64 + 2;
        y = 142 - (int32_t)(l & 15u) * 8;
        if (velho)
            tl_moldura(x, y, 11, 24, T_CZ);
        else
            tl_r(x, y, 11, 24, song.playing && j == TSEL->seq_idx ? T_A : ef_az(1));
        n++;
    }
    return n;
}
UI_SMALL static void ce_tempo(void)             /* no tempo: as batidas andam até as linhas da grade */
{
    static const uint8_t G[5] = {24, 12, 6, 16, 8};                             /* em 1/48 de tempo (seq.c tempo_acerta) */
    const track_t *tk = TSEL;
    uint32_t u = div_units((uint32_t)ef_par(P_SDIV)) / (BEAT_U / 48u), pg = song.playing ? tk->seq_idx & 48u : 0, i, x;
    for (i = 0; (x = i * G[qz_grade % 5u] * 15u / u) < 240u; i++)
        if (G[qz_grade % 5u] * 15u / u > 1u)
            tl_rd((int32_t)x, 16, 1, 154, ef_az(0), i * G[qz_grade % 5u] % 48u ? 8 : 16);
    if (tempo_vale())
        ef_batidas(undo.st, undo.micro, pg, 1);
    if (!ef_batidas(tk->step, tk->micro, pg, 0)) {
        tl_r(70, 84, 100, 18, T_P);
        ef_txt("NADA GRAVADO", 121, 90, T_B);
    }
}

/* ------------------------------------------------------------ som --- */
UI_SMALL static void ef_barras(int32_t x0, int32_t n, int32_t corte, uint32_t c)        /* o que passa, do grave ao agudo */
{
    int32_t i, tp = rod[0].k, as = ef_q(2), w = (232 >> 4), h0 = 90;
    for (i = 0; i < n; i++) {
        int32_t z = (i * 2 + 1) * 128 / n - corte, s = ef_sig(z), v = ef_sig((z * 3 >> 1)), h;
        if (n < 16)
            z = (z * 3 >> 2), s = ef_sig(z), v = ef_sig((z * 3 >> 1));
        h = tp == 0 ? 256 - s : tp == 2 ? s : (ef_sig((z >> 1)) * (256 - ef_sig((z >> 1))) >> 6);
        h = (h * h0 >> 8) + (((v * (256 - v) >> 6) * as >> 8) * 62 >> 8);
        h = h * (256 + (ce.som[(i * 37 + 11) % 240] * ce.pico >> 9)) >> 8;        /* (tocando, elas seguem o som) */
        ef_tr(x0 + i * w, 167 - h0, w - 1, h0, 3);
        tl_r(x0 + i * w, 167 - h, w - 1, h, c);
    }
}
UI_SMALL static void ce_filtro_som(void)
{
    int32_t c = 26 + ef_qm(1, 205), s = (ef_q(3) >> 2);
    ce_som();
    if (ef_foco() == 3) {                       /* SEGUE: nota grave e nota aguda, cada uma com o seu corte */
        ef_barras(4, 8, c - s, T_B);
        ef_barras(121, 8, c + s, ef_az(3));
        tl_r(119, 70, 2, 98, T_P);
        ef_txt("GRAVE", 60, 24, T_B);
        ef_txt("AGUDA", 178, 24, T_B);
    } else
        ef_barras(4, 16, c, ef_azul());
}
UI_SMALL static void ce_vozes(void)             /* RATE: escorrega sempre na mesma velocidade; TIME: sempre no mesmo tempo */
{
    int32_t c, j, md = rod[0].k, w0 = 4 + ef_qm(1, 60), pr = rod[3].k, u = (int32_t)(ef_toque() / 6u);
    if (!ef_voz())
        u = 999;
    for (c = 0; c < 2; c++) {
        int32_t x = c ? 126 : 6, al = c ? 92 : 34, w = c || rod[2].k ? w0 : w0 * 2 / 5 + 1;
        for (j = 0; j < 3; j++) {
            int32_t y = 138 - j * (md == V_UNISON ? 4 : 9), so = md == V_POLY || md == V_UNISON || j == (pr == 1 ? 0 : pr == 2 ? 2 : 1);
            if (!so) {                          /* uma voz só: MANDA diz qual nota soa; as outras esperam */
                ef_tr(x, y, 22, 2, 6);
                continue;
            }
            ef_b(x, y, 22, 2);
            tl_linha(x + 22, y, x + 22 + w, y - al, 1, ef_az(1));
            ef_b(x + 22 + w, y - al, 84 - w, 2);
            if (u < 108)                        /* a nota que você tocou corre pela linha */
                tl_disco(x + u, y - al * ef_cl(u - 22, 0, w) / w, 4, T_A);
        }
        ef_txt(c ? "LONGE" : "PERTO", x + 53, 154, T_B);
    }
}
UI_SMALL static void ce_vozes2(void)            /* o som entre a esquerda e a direita; embaixo, as vozes de verdade */
{
    const track_t *tk = TSEL;
    int32_t k, cx = 40 + ef_qm(2, 160), co = ef_qm(1, 22);
    uint32_t i, pr = tk->rr % NVOICE, c = ef_par(P_MUTE) ? T_P : ce.mexe == 1 || ce.mexe == 2 ? T_A : T_B;
    ef_b(119, 16, 1, 132);
    for (k = -3; k <= 3; k++)                   /* 0.5: as linhas da LARGURA ficam no meio; o LADO leva só o círculo cheio */
        if (!k || co)
            tl_aro2(120 + k * co, 82, 30, 30, 1, T_B, 9);
    tl_disco(cx, 82, 30, T_B);
    tl_disco(cx, 82, 29, c);
    if (ef_par(P_ALLOC))                       /* REUSE: a próxima é a primeira livre; ROT: a seguinte na roda */
        for (pr = 0; pr < NVOICE - 1u && tk->v[pr].active; pr++)
            ;
    for (i = 0; i < NVOICE; i++) {
        int32_t x = 57 + (int32_t)i * 17;
        if (tk->v[i].active)
            tl_disco(x, 158, 5, T_B);
        else
            tl_aro(x, 158, 5, T_CZ);
        if (i == pr)
            tl_r(x - 5, 168, 11, 2, ef_az(0));
    }
}

/* ------------------------------------------------------------ ajustes --- */
UI_SMALL static void ce_geral(void)
{
    static const uint8_t F0[] = {EF_R(T_B, 16), 98, 166, 45, 2, 0};
    static const uint8_t F2[] = {EF_R(T_B, 8), 120, 20, 1, 150, EF_T(T_B, 1), 60, 24, 'T', 'O', 'C', 'A', 'N', 'D', 'O', 0,
                                 EF_T(T_B, 1), 182, 24, 'G', 'R', 'A', 'V', 'A', 'N', 'D', 'O', 0, 0};
    static const uint8_t F3[] = {EF_T(T_B, 0), 4, 160, 'G', 'R', 'A', 'V', 'E', 0, EF_T(T_B, 2), 236, 160, 'A', 'G', 'U', 'D', 'O', 0, 0};
    int32_t f = ef_foco(), b = ef_batida(), i, q = f == 3 ? ef_glo(G_TUNE) * 160 / 50 : ((tl_sen(b * 2 + 256) >> 8) * 120 >> 7);
    if (f == 1)                                 /* swing: o segundo de cada par chega atrasado */
        for (i = 0; i < 9; i++) {
            ef_pontilha(4 + i * 29);
            if (i < 8)
                tl_r(7 + i * 29 + (i & 1 ? ef_qm(1, 12) : 0), 28, 5, 134, ((b & 1023) >> 7) == i ? T_A : i & 1 ? ef_az(1) : T_B);
        }
    else if (f == 2) {                          /* o clique: quando ele bate */
        ef_pinta(F2);
        for (i = 0; i < 8; i++) {
            int32_t h = i & 3 ? 54 : 86, on = ef_glo(G_CLOCK) > (i < 4 ? 1 : 0), rec = song.playing && (song.rec || rec_wait);
            tl_rd((i < 4 ? 8 : 10) + i * 29, 168 - h, 5, h, on && (b >> 8 & 3) == (i & 3) && rec == (i >> 2) ? T_A : T_B, on ? 16 : 5);
        }
    } else {                                    /* afinação: um ponteiro; tempo: o metrônomo, junto com a música */
        int32_t x = ef_px(q, 124), y = ef_py(q, 124) + 74;
        if (f == 3) {
            for (i = -10; i <= 10; i++)
                ef_b(ef_px(i * 16, 133), ef_py(i * 16, 133) + 74, i % 5 ? 1 : 2, i % 5 ? 4 : 9);
            ef_pinta(F3);
        } else {
            tl_linha(98, 166, 112, 20, 1, T_B);
            tl_linha(142, 166, 128, 20, 1, T_B);
            ef_pinta(F0);
            for (i = 0; i < 4; i++)
                tl_disco(8 + i * 13 + (i & 2) * 92, 25, 3, (b >> 8 & 3) == i ? T_B : T_CZ);
        }
        tl_linha(120, 165, x, y, 2, f == 3 ? ef_az(3) : T_A);
        tl_disco(f == 3 ? 120 : (x * 2 + 120) / 3, f == 3 ? 166 : (y * 2 + 165) / 3, 5, f == 3 ? T_B : T_A);
    }
}
UI_SMALL static void ef_bolas(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c)        /* três pontos que viajam pelo fio */
{
    int32_t z, w = tl_abs(x1 - x0) + tl_abs(y1 - y0) > 0 ? 1024 : 1;
    for (z = 0; z < 3; z++) {
        int32_t u = (int32_t)(((ef_t() >> 1) + (uint32_t)z * 341u) & 1023u);
        tl_disco(x0 + (x1 - x0) * u / w, y0 + (y1 - y0) * u / w, 3, c);
    }
}
UI_SMALL static void ce_relogio(void)           /* de quem vem o tempo, e se o FM-1 o passa adiante */
{
    static const char *const N[3] = {"INT", "USB", "TRS"};
    int32_t j, x, y;
    for (j = 0; j < 3; j++) {
        y = 46 + j * 42;
        if (j == rod[0].k) {
            tl_r(4, y - 12, 52, 24, T_A);
            tl_linha(58, y, 168, 88, 1, T_B);
            ef_bolas(58, y, 168, 88, T_A);
        } else
            for (x = 58; x < 168; x += 5)
                tl_p(x, y + (88 - y) * (x - 58) / 110, T_B);
        tl_g(N[j], 31, y - 6, T_B, 2, 1);
    }
    tl_r(168, 66, 65, 46, T_P);
    tl_moldura(168, 66, 65, 46, T_B);
    tl_g("FM-1", 201, 82, T_B, 2, 1);
    if (ef_glo(G_CLKOUT)) {
        ef_b(200, 112, 1, 36);
        ef_bolas(200, 112, 200, 146, ef_az(1));
        ef_txt("SAI USB", 201, 156, T_B);
    }
}
UI_SMALL static void ce_bateria_envio(void)    /* FX na faixa de bateria: volume, sala, eco, filtro */
{
    int32_t f = ef_foco(), i, p;
    if (f == 1)
        ef_sala(190, ef_q(1), 0, ef_az(1), T_B);
    else if (f == 2)
        ef_ecos(ef_q(2), ef_az(2));
    else if (f == 3)
        ef_filtro((ef_q(3) - 128) * 2, 0, 0, 0, ce.mexe == 3 ? 0 : -1);
    else                                        /* o volume da bateria ao lado das outras: os passos de verdade */
        for (i = 0; i < 4; i++) {
            const track_t *t = &trk[i];
            int32_t y = 24 + i * 37, h = 28 * (int32_t)trk_level((uint32_t)i) / 127, n = ef_cl(t->p[P_SLEN], 1, NSTEP);
            uint32_t ag = song.playing ? t->seq_idx : 99u, pg = song.playing ? (ag >> 4) * 16u : 0;
            tl_g(mao_nome((uint32_t)i), 2, y + 10, i == 3 ? ef_az(0) : T_B, 2, 0);
            ef_tr(18, y, 218, 1, 8);
            ef_tr(18, y + 30, 218, 1, 8);
            if (i == 3 && ce.pico > 8)
                tl_r(232, y + 30 - ce.pico * h / 256, 4, ce.pico * h / 256, T_A);
            for (p = 0; p < 16; p++)
                if ((int32_t)pg + p < n && trk_step_on(t, pg + (uint32_t)p))
                    tl_r(19 + (p * 27 >> 1), y + 29 - h, 12, h, pg + (uint32_t)p == ag ? T_A : i == 3 ? ef_az(0) : T_B);
        }
}
/* fios da esquerda (n pontos) até os 16 canais à direita; toca: um bit por fio que tem som agora */
UI_SMALL static void ef_canais(const int16_t *ch, int32_t n, uint32_t toca)
{
    int32_t i, x;
    for (i = 1; i <= 16; i++)
        ef_b(226, 10 + i * 9, 4, 4);
    for (i = 0; i < n; i++) {
        int32_t y0 = (n == 4 ? 34 : 44) + i * (n == 4 ? 39 : 48), y1 = 12 + ch[i] * 9, u = (int32_t)(((ef_t() >> 1) + (uint32_t)i * 200u) & 1023u);
        uint32_t c = ef_az(i);
        for (x = 27; ch[i] && x < 226; x++)
            ef_fio(x, y0 + ((y1 - y0) * (32768 - tl_cos((x - 27) * 512 / 199)) >> 16), c, 1, 16, x == 27);
        tl_disco(18, y0, 9, ch[i] ? c : T_CZ);
        if (!ch[i]) {
            tl_disco(18, y0, 8, T_P);
            continue;
        }
        if ((toca >> i) & 1u)
            tl_disco(27 + (199 * u >> 10), y0 + ((y1 - y0) * (32768 - tl_cos((u >> 1))) >> 16), 4, T_B);
        tl_disco(228, y1, 6, c);
    }
}
UI_SMALL static void ce_midi(void)
{
    int16_t c[4] = {ef_glo(G_CH1), ef_glo(G_CH2), ef_glo(G_CH3), ef_glo(G_DRCH)};
    uint32_t i, m = 0;
    for (i = 0; i < 4u; i++)
        m |= faixa_soa(i) << i;
    ef_canais(c, 4, m);
}
UI_SMALL static void ce_midi3(void)             /* efeitos, tambores e botões: em que canal cada um escuta */
{
    static const char *const N[3] = {"EFEITOS", "TAMBORES", "BOTÕES"};
    int16_t c[3] = {ef_glo(G_FXCH), ef_glo(G_DRCH), ef_glo(G_RMCH)};
    int32_t i;
    ef_canais(c, 3, (punch_cur >= 0) | faixa_soa(TRK_DRUM) << 1 | (uint32_t)(remote_lbl != 0u) << 2);
    for (i = 0; i < 3; i++) {
        tl_r(32, 37 + i * 48, 62, 13, T_P);
        tl_g(N[i], 34, 40 + i * 48, T_B, 1, 0);
    }
    for (i = 0; i < 8; i++)                     /* GM: cada tambor na nota dele; 1-16: em fila */
        tl_r(34 + (ef_glo(G_DRMAP) ? i * 7 : (int32_t)(tl_sorte((uint32_t)i) % 8u) * 7), ef_glo(G_DRMAP) ? 106 : 103 + (int32_t)(tl_sorte((uint32_t)i + 9u) % 3u) * 4, 4, 3, ef_az(1));
}
UI_SMALL static void ce_midi_regras(void)
{
    static const uint8_t F[] = {EF_R(T_B, 15), 4, 62, 55, 61, EF_R(T_B, 15), 10, 86, 9, 31, EF_R(T_B, 15), 21, 86, 9, 31, EF_R(T_B, 15), 32, 86, 9, 31,
                                EF_R(T_B, 15), 43, 86, 9, 31, EF_R(T_B, 15), 176, 62, 60, 61, EF_R(T_B, 15), 184, 70, 23, 23,
                                EF_T(T_B, 1), 32, 132, 'T', 'E', 'C', 'L', 'A', 'D', 'O', 0, EF_T(T_B, 1), 207, 132, 'F', 'M', '-', '1', 0,
                                EF_T(T_CZ, 1), 118, 160, 'O', 'U', 'T', 'R', 'O', 'S', ' ', 'C', 'A', 'N', 'A', 'I', 'S', 0, 0};
    int32_t en = ef_glo(G_ROUTE), k, be = ef_qm(3, 11) + 1, x, u;
    char b[12];
    ef_pinta(F);
    ef_txt(ef_glo(G_MIDI) ? "MÚSICA" : "TECLAS", 207, 105, ef_az(2));
    str_cpy(b, en ? "RELÓGIO" : "TUDO", sizeof b);
    if (en > 1)                                 /* um canal só */
        str_cpy(b, "CANAL ", sizeof b), fmt_int(b + 6, en - 1);
    ef_txt(b, 118, 48, ef_az(0));
    for (k = 0; k < 4; k++) {
        u = (int32_t)((ef_t() * 60u / 1000u + (uint32_t)k * 28u) % 112u);
        x = 62 + u;                             /* ENTORTA: quanto a nota sai da linha */
        if (en == 1)
            tl_r(x, 79, 2, 9, ef_az(0));
        else
            tl_r(x, 82 - ((tl_sen(u * 1024 / 112) >> 8) * be >> 7), 8, 5, ce.mexe == 3 || ce.mexe == 0 ? T_A : T_B);
        tl_r(168 - u, 101, ef_glo(G_MIDI) ? 10 : 8, 5, ef_az(2));
        if (u < 52 || !ef_glo(G_CHOTH))         /* os canais de ninguém: entram na faixa escolhida ou param no meio */
            tl_rd(x, 146, 8, 5, ef_az(1), 8);
    }
    if (ef_glo(G_CHOTH))
        tl_r(122, 142, 2, 13, ef_az(1));
}

/* ------------------------------------------------------------ guardar --- */
UI_SMALL static int32_t ef_arma(uint32_t id) { return ui.arm == id && ui.arm_t; }       /* girou uma vez: falta confirmar */
UI_SMALL static void ce_gavetas(void)
{
    static const char *const N[3] = {"ABRIR", "APAGAR", "GUARDAR"};
    uint32_t i, g = ui.uslot % UP_SLOTS, us = (uint32_t)up_used(g);
    char b[16];
    rod_num(0, "GAVETA", (int32_t)g + 1, 1, (int32_t)UP_SLOTS);
    for (i = 0; i < 3u; i++)
        rod_texto(1u + i, N[i], ef_arma(0xE1u + i) ? "DE NOVO" : us || i == 2u ? "GIRE" : "-");
    for (i = 0; i < UP_SLOTS; i++) {
        int32_t x = 22 + (int32_t)(i & 7u) * 28, y = 32 + (int32_t)(i >> 3) * 36, u = up_used(i) ? 7 : 0;
        if (i == g) {
            tl_disco(x, y, 13, T_A);
            tl_disco(x, y, 11, T_P);
            if (ef_arma(0xE2u))
                u = ui.arm_t * 7 / 90;
            if (ef_arma(0xE3u))
                u = 9 - ui.arm_t * 9 / 90;
        } else
            tl_aro(x, y, 10, T_B);
        if (u)
            tl_disco(x, y, u, i == g && ui.arm_t && ui.arm >= 0xE1u ? T_A : T_B);
    }
    if (us)
        up_name(g, b);
    ef_txt(us ? b : "VAZIA", 121, 163, T_B);
}
UI_SMALL static void ce_partes(void)
{
    static uint8_t cheia, vez;                  /* (conferir uma parte custa: uma por quadro) */
    int32_t i, s = ef_cl(ef_glo(G_SLOT) - 1, 0, 3), x, k, a = ef_arma(0xE8u) ? 1 : ef_arma(G_LOAD) ? 2 : ef_arma(G_SAVE) ? 3 : 0;
    char b[2] = {0, 0};
    vez = (uint8_t)((vez + 1u) & 3u);
    cheia = (uint8_t)((cheia & ~(1u << vez)) | (uint32_t)(project_used(vez) != 0) << vez);
    rod_texto(1, "APAGAR", a == 1 ? "DE NOVO" : (cheia >> s) & 1u ? "GIRE" : "-");
    for (i = 0; i < 4; i++) {
        x = 4 + i * 58;
        if (i == s)
            tl_rd(x, 20, 56, 76, T_A, a == 1 ? 8 : 16);
        else
            tl_moldura(x, 20, 56, 76, T_CZ);
        b[0] = (char)('A' + i);
        tl_g(b, x + 29, 38, T_B, 3, 1);
        ef_txt((cheia >> i) & 1u ? "CHEIA" : "VAZIA", x + 28, 80, T_B);
    }
    x = 32 + s * 58;
    k = a ? a : ef_foco();
    if (k > 1) {                                /* ABRIR: a parte desce para a música; GUARDAR: a música sobe para ela */
        int32_t u = (int32_t)((ef_t() / 12u) % 44u);
        ef_tr(x, 100, 1, 52, 8);
        tl_disco(x, k == 2 ? 104 + u : 150 - u, 4, ef_azul());
        ef_txt(k == 2 ? "SAI" : "ENTRA", x, 160, ef_azul());
    } else {
        ef_txt(NO_SMK("SELECT ESCOLHE A PARTE", "K5 ESCOLHE A PARTE"), 121, 118, T_B);
        ef_txt(NO_SMK("SAVE DE NOVO: MONTAR A MÚSICA", "BT DE NOVO: MONTAR A MÚSICA"), 121, 136, T_B);
    }
}
UI_SMALL static void ce_ferramentas(void)       /* o padrão da faixa de verdade; a linha azul mostra o que vai sumir */
{
    const track_t *t = TSEL;
    int32_t i, j, a = ef_arma(G_CLRSEQ) ? 1 : ef_arma(G_INITSND) ? 2 : ef_arma(G_NEWPRJ) ? 3 : 0, f = a ? (90 - ui.arm_t) * 240 / 90 : 0;
    uint32_t pg = song.playing ? (t->seq_idx >> 4) * 16u : 0;
    for (i = 0; i < 16; i++)
        for (j = 0; j < 8; j++) {
            int32_t x = 8 + (i * 29 >> 1), y = 18 + j * 14;
            uint32_t s = (pg + (uint32_t)i) % NSTEP, on = 0, n;
            if ((int32_t)s >= t->p[P_SLEN])
                on = 0;
            else if (is_drum(t))
                on = (dstep_mask(&t->dstep[s]) >> j & 1u) | (dstep_mask(&t->dstep[s]) >> (j + 8) & 1u);
            else
                for (n = 0; step_on(&t->step[s]) && n < t->step[s].n && n < 4u; n++)
                    on |= (int32_t)(t->step[s].note[n] % 24u) / 3 == 7 - j;
            if (on && !(a && a != 2 && x < f))
                ef_b(x, y, 9, 11);
            else if (a == 2 && x < f)           /* ZERAR é só o som: os passos ficam */
                tl_r(x + 4, y + 2, 2, 9, on ? T_B : T_CZ);
            else
                ef_b(x + 4, y + 6, 2, 2);
        }
    if (a)
        tl_r(f, 14, 2, 118, T_A);
    ef_txt("LIMPAR: APAGA AS NOTAS DA FAIXA", 121, 138, T_B);
    if (!is_drum(t))
        ef_txt("ZERAR: O SOM VOLTA AO PADRÃO", 121, 154, T_B);
}
