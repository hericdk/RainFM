/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: as telas do ritmo: bateria (grade, kit, som), notas, montar a música, camadas (um botão segurado), menu, espera para
 * confirmar. Cada ri_* desenha a tela inteira e devolve 1, ou 0 se ainda não há desenho (vale a do Sloop).
 * Numa camada a tela diz o que cada tecla faz: as 16 brancas em placas (quatro por linha, com o número da primeira) ou
 * num teclado com um fio de cada tecla até o seu nome. Branco: tem algo ou está ligado; contorno cinza: vazio; azul: agora. */
static void ch_titulo(uint32_t pag, const char *s);             /* ui_chuva.c */
#define GUARDA_AZUL 1                                          /* (0.5) 1: em GLO 1 o guarda-chuva da faixa escolhida fica azul */
static void es_kit(uint32_t kit, int32_t yb);                   /* telas_estudio.c */
static void es_notas(const track_t *t, uint32_t de, uint32_t n, int32_t x0, int32_t pw, int32_t yt, int32_t yb, int32_t ep,
                     int32_t mexe, uint32_t c);                 /* telas_estudio.c */
enum { RI_KIT = NPAGES + 6, RI_SOM, RI_MENU, RI_FX, RI_MIX, RI_CAM, RI_PASSO, RI_UM };   /* os números do rodapé */

#define RI_TELA __attribute__((noinline)) UI_SMALL              /* (dentro de chuva_draw, que não é minsize, dobrariam de tamanho) */

/* ---- nomes */
static const char *const RI_TAMBOR[DRUM_LANES] = {"BUMBO", "BUMBO 2", "CAIXA", "PALMA", "CHIMBAL", "ABERTO", "PEDAL", "ARO",
                                                  "CAIXA 2", "TOM 1", "TOM 2", "PRATO", "PRATO 2", "GANZÁ", "CONGA", "SINO"};
/* os kits novos (kits_novos.h), na ordem dos sons de lá */
static const char *const RI_NOVOS[] = {
    "ZABUMBA|CAIXA|PALMA|TRIANG|TRI AB|BORDA|TAPA|PRATO|AGOGÔ 1|GANZÁ|PANDEIR|BACALH|AGOGÔ 2|TRIANG2|ZABUM 2|BACAL 2",
    "SURDO 2|CAIXA|PALMA|PLATIN|ROCAR|SURDO 1|REPINIQ|PRATO|RECO|GANZÁ|CUÍCA 2|TAMBORI|AGOGÔ 2|CUÍCA 1|SURDO 3|AGOGÔ 1",
    "SURDO|CAIXA|PALMA|PLATIN|PLAT AB|TANTÃ|TANTÃ 2|PRATO|RECO|GANZÁ|REPIQUE|TAMBORI|REP ARO|PANDEIR|TANTÃ 3|TAPA",
    "BUMBO|CAIXA|PALMA|CHIMBAL|ABERTO|TAMB 1|TAMB 2|PRATO|TCHU|GANZÁ|ATABAQ|ESTALO|LATA|TS|TUM|TCHA",
    "BUMBO|CONGA 2|CONGA 3|GÜIRO|GÜIRO 2|TIMBA 1|TIMBA 2|PRATO|CASCARA|MARACAS|CONGA|CLAVE|CAMPANA|BONGÔ 1|TUMBA|BONGÔ 2",
    "BUMBO|CAIXA|PALMA|CHIMBAL|ABERTO|TAMBORA|PALO|PRATO|GÜIRA 2|GÜIRA|CONGA|ARO|CAMPANA|TAMB AB|BUMBO 2|CAIXA 2",
};
_Static_assert(NELEM(RI_NOVOS) == DS_NNOVOS, "nomes para cada kit novo");
static const char *const RI_TOQUE[PUNCH_NFX] = {
    "LOOP 4", "LOOP 8", "LOOP 16", "LOOP 32", "GAGUEJA", "AVESSO", "FREIO", "METADE", "GRAVES", "AGUDOS", "RÁDIO", "8 BITS",
    "LATA", "PICOTA", "ECO", "ONDULA", "-GRAVE", "-MÉDIO", "-AGUDO", "VOLTA", "OCT+", "FLANGER", "LADOS", "CONGELA",
    "LOOP 8T", "MONO", "SOME"};
static const char *const RI_FORCA[5] = {"MÍNIMA", "FRACA", "NORMAL", "FORTE", "ACENTO"};
static const char *const RI_VIRADA[3] = {"SEMPRE", "SÓ NELA", "MENOS NELA"};          /* FC_*: quando o passo toca */
static const char *const RI_ESCALA[] = {"TODAS", "MAIOR", "MENOR", "DÓRICA", "MIXOLÍD", "PENTA", "PENTA ME", "HARMÔN",
                                        "FRÍGIA", "LÍDIA", "LÓCRIA", "MELÓD", "BLUES", "TONS", "DIM 1", "DIM 2"};
_Static_assert(NELEM(RI_ESCALA) == NSCALES, "um nome para cada escala");
static const char *const RI_ACORDE[6] = {"NÃO", "TRÍADE", "SÉTIMA", "NONA", "SUS4", "QUINTA"};
static const char *const RI_GUIA[3] = {"NÃO", "ENCAIXA", "BRANCAS"};

/* o nome do tambor l no kit que toca */
UI_SMALL static const char *ri_tambor(uint32_t l)
{
    static char b[12];
    uint32_t kit = drum_kit(), i = 0;
    int32_t semi;
    const char *s;
    if (kit < DRUM_NOVO)
        return RI_TAMBOR[l & 15u];
    s = RI_NOVOS[(kit - DRUM_NOVO) % NELEM(RI_NOVOS)];
    for (l = ds_lane(LANE_NOTE[l & 15u], &semi); l && *s; s++)
        l -= *s == '|';
    while (*s && *s != '|' && i + 1u < sizeof b)
        b[i++] = *s++;
    b[i] = 0;
    return b;
}
UI_SMALL static const char *ri_ritmo(uint32_t i)                 /* N_SDIV: "1BAR" vira "1 COMP" */
{
    return i == 7u ? "1 COMP" : i == 8u ? "2 COMP" : N_SDIV[i % NDIV_STEP];
}
/* o nome da nota onde cabem duas letras: o sustenido é só o sinal (na roda, ele está entre as duas) */
UI_SMALL static const char *ri_nota(uint32_t n) { return (1354u >> n) & 1u ? "#" : N_NOTE[n]; }
UI_SMALL static void ri_mais(char *b, int32_t v)                  /* "+3", "0", "-2" */
{
    b[0] = '+';
    fmt_int(b + (v > 0), v);
}
UI_SMALL static void ri_junta(char *b, uint32_t n, const char *s)
{
    uint32_t k = str_len(b);
    if (k < n)
        str_cpy(b + k, s, n - k);
}
UI_SMALL static void rod_lista(uint32_t k, const char *nome, const char *v, uint32_t i, uint32_t n)
{
    rod_texto(k, nome, v);
    rod[k].n = (uint8_t)n;
    rod[k].k = (uint8_t)i;
}
UI_SMALL static void rod_sinal(uint32_t k, const char *nome, int32_t v, int32_t min, int32_t max)      /* com o + */
{
    char b[12];
    rod_num(k, nome, v, min, max);
    ri_mais(b, v);
    str_cpy(rod[k].v, b, sizeof rod[k].v);
}
/* o nome em português de um parâmetro da faixa */
UI_SMALL static const char *ri_param(const track_t *t, uint32_t id)
{
    uint32_t p, k;
    const char *n = 0;
    if (id >= P_E0 && id <= P_E7)
        n = is_drum(t) ? "KIT" : motor_nome(t->eng_req % NENGINES, id - P_E0);
    for (p = 0; !n && p < NPAGES; p++)
        for (k = 0; k < 4u && PAGES[p].scope == SC_TRACK; k++)
            if (PAGES[p].id[k] == id)
                n = PT[p][1u + k];
    return n ? n : track_desc(t, id)->label;
}

/* texto num lugar fixo: o lugar, a cor e o lado num número só (a chamada ocupa 8 bytes a menos; são dezenas). ri_g: letra
 * pequena; ri_a: a alta */
#define RI_XY(x, y, c, al) ((uint32_t)(x) | (uint32_t)(y) << 8 | (uint32_t)(c) << 16 | (uint32_t)(al) << 24)
UI_SMALL static void ri_txt(const char *s, uint32_t xy, int32_t ky)
{
    tl_escreve(s, (int32_t)(xy & 255u), (int32_t)(xy >> 8 & 255u), xy >> 16 & 255u, 1, (int32_t)(xy >> 24), ky);
}
static void ri_g(const char *s, uint32_t xy) { ri_txt(s, xy, 1); }
static void ri_a(const char *s, uint32_t xy) { ri_txt(s, xy, 2); }

/* ---- peças */
enum { RI_VAZIO, RI_TEM, RI_AZUL, RI_PRETA };                     /* contorno cinza, branca, azul, tecla preta */
UI_SMALL static void ri_placa(int32_t x, int32_t y, int32_t w, int32_t h, const char *s, uint32_t st)
{
    uint32_t c = st == RI_VAZIO ? T_CZ : st == RI_TEM ? T_P : T_B;
    tl_r(x, y, w, h, st == RI_TEM ? T_B : st == RI_AZUL ? T_A : T_P);
    if (st == RI_VAZIO || st == RI_PRETA)
        tl_moldura(x, y, w, h, st == RI_PRETA ? T_B : T_CZ);
    if (h >= 16)
        tl_alto(s, x + w / 2 + 1, y + h - 15 - (h > 22), c, 1);    /* (em cima sobra para o acento) */
    else
        tl_g(s, x + w / 2 + 1, y + (h - 7) / 2, c, 1, 1);
}
/* a linha de cima das camadas: o que fazer, e um estado */
UI_SMALL static void ri_topo(const char *e, const char *d)
{
    ri_a(e, RI_XY(4, 4, T_B, 0));
    if (ly_lock != LY_PLAY && ui.layer != LY_PLAY) {            /* presa aberta (HOME): qualquer botão solta */
        tl_r(200, 2, 40, 18, T_A);
        ri_a("PRESO", RI_XY(221, 4, T_B, 1));
    } else
        ri_a(d, RI_XY(236, 4, T_B, 2));
}
/* o teclado do aparelho: 16 brancas de 15 pontos. st[tecla 0..26]: RI_VAZIO, RI_TEM, RI_AZUL; +8: um ponto na tecla */
UI_SMALL static void ri_teclado(int32_t y, int32_t h, const uint8_t *st, const char (*nome)[4])
{
    uint32_t k;
    for (k = 0; k < 27u; k++) {
        int32_t w = punch_key(k), x = w * 15;
        uint32_t s = st[k] & 7u, c = s == RI_TEM ? T_P : s == RI_AZUL ? T_B : T_CZ;
        if (w < 0)
            continue;
        if (s == RI_VAZIO)
            tl_moldura(x, y, 14, h, T_CZ);
        else
            tl_r(x, y, 14, h, s == RI_AZUL ? T_A : T_B);
        if (nome && nome[w][0]) {
            if (s == RI_VAZIO && nome[w][1])                      /* dois sinais não cabem dentro do contorno */
                tl_r(x, y + h - 11, 14, 9, T_P);
            tl_g(nome[w], x + 8, y + h - 10, c, 1, 1);
        }
        if (st[k] & 8u)
            tl_r(x + 5, y + h - 16, 4, 4, c);
    }
    for (k = 1; k < 27u; k++) {
        int32_t w = punch_key(k), x, p = h * 9 / 20;
        uint32_t s = st[k] & 7u;
        if (w >= 0)
            continue;
        x = punch_key(k - 1u) * 15 + 10;
        tl_r(x - 1, y, 11, p + 1, T_P);
        if (s == RI_AZUL)
            tl_r(x, y, 9, p, T_A);
        else
            tl_moldura(x, y - 1, 9, p + 1, s == RI_TEM ? T_B : T_CZ);
        if (st[k] & 8u)
            tl_r(x + 3, y + p - 7, 3, 4, T_B);
    }
}
/* um fio da tecla branca w até o nome dela, na linha y */
UI_SMALL static void ri_fio(int32_t w, int32_t y0, int32_t y, const char *s, int32_t al)
{
    int32_t x = w * 15 + 7;
    tl_r(x, y0, 1, y - y0 - 2, T_CZ);
    tl_g(s, al == 2 ? x + 4 : x - 3, y, T_B, 1, al);
}
UI_SMALL static void ri_chave(int32_t w, int32_t y, const char *s)        /* um nome para quatro teclas, a partir de w */
{
    tl_r(w * 15, y, 59, 1, T_B);
    tl_g(s, w * 15 + 30, y + 5, T_B, 1, 1);
}

/* o padrão inteiro da faixa numa tira: bateria, uma linha por tambor; notas pela altura. azul: o que está em agora[] (os
 * tambores no primeiro número, ou as notas). limpo: os pontos de x até aqui já saíram */
UI_SMALL static void ri_mapa(const track_t *t, int32_t y, int32_t h, const uint32_t *agora, int32_t limpo)
{
    uint32_t len = trk_len(t), i, j;
    int32_t lo = 127, hi = 0, g;
    for (i = 0; i < len && !is_drum(t); i++)
        for (j = 0; j < t->step[i].n && j < 4u; j++) {
            lo = t->step[i].note[j] < lo ? t->step[i].note[j] : lo;
            hi = t->step[i].note[j] > hi ? t->step[i].note[j] : hi;
        }
    if (hi - lo < 12)
        lo = (lo + hi) / 2 - 6, hi = lo + 12;
    g = h > 60 ? 3 : 2;
    for (i = 0; i <= len; i += 4u)
        for (j = 0; j < (uint32_t)h; j += 4u)
            tl_p((int32_t)(i * 239u / len), y + (int32_t)j, T_CZ);
    if (song.playing)
        tl_rd((int32_t)(t->seq_idx % len * 240u / len), y, (int32_t)(240u / len) + 1, h, T_CZ, 6);
    for (i = 0; i < len; i++) {
        int32_t x = (int32_t)(i * 240u / len), w;
        if (x < limpo)
            continue;
        if (is_drum(t)) {
            uint32_t m = dstep_mask(&t->dstep[i]);
            w = (int32_t)(240u / len) - 1;
            w = w > 8 ? 8 : w;
            for (j = 0; j < DRUM_LANES; j++)
                if ((m >> j) & 1u)
                    tl_r(x, y + h - g - (int32_t)j * (h - g) / 15, w, g, (agora[0] >> j) & 1u ? T_A : T_B);
        } else if (step_on(&t->step[i])) {
            w = (int32_t)(note_len(t, i) * 240u / len) - 1;
            for (j = 0; j < t->step[i].n && j < 4u; j++) {
                uint32_t n = t->step[i].note[j] & 127u;
                tl_r(x, y + (hi - (int32_t)n) * (h - g) / (hi - lo), w, g, (agora[n >> 5] >> (n & 31u)) & 1u ? T_A : T_B);
            }
        }
    }
}

/* ---- BATERIA */
UI_SMALL static void ri_ajustes(const char *const *nomes, const char *v)   /* OCT+ segurado: a folha de ajustes do passo */
{
    uint32_t r = (ui.sheet - 1u) % 6u;
    rod_zera();
    rod_lista(0, "AJUSTE", nomes[r], r, 6);
    if (r < 3u)
        rod_texto(1, "VALOR", v);
    else if (r == 3u)
        rod_texto(1, "ANDA", "<  >");
    tl_r(0, 153, 240, 19, T_P);
    ri_a(r < 3u ? NO_SMK("KNOB 2: MUDA", "K2: MUDA") : r == 3u ? NO_SMK("KNOB 2: LEVA O PASSO", "K2: LEVA O PASSO") : "OCT+: FAZER", RI_XY(6, 156, T_B, 0));
    ri_a("OCT-: SAIR", RI_XY(236, 156, T_B, 2));
}
static const char *const RI_AJ_BAT[6] = {"REPETE", "EMPURRA", "VIRADA", "LEVAR", "COPIAR", "APAGAR"};
static const char *const RI_AJ_NOTA[6] = {"DESLIZA", "EMPURRA", "VIRADA", "LEVAR", "COPIAR", "APAGAR"};

/* a grade larga (GRADE 2): os 16 tambores em 32 ou 64 colunas, o bumbo embaixo; o que passa do fim é a volta, em pontilhado.
 * Azul: o tambor e o passo escolhidos */
UI_SMALL static void ri_larga(const track_t *t, uint32_t len)
{
    uint32_t n = len > 32u ? 64u : 32u, i, j, m;
    int32_t w = 240 / (int32_t)n, yb = ui.sheet ? 152 : 170, g = ui.sheet ? 8 : 9, y0 = yb - 16 * g;
    for (i = 0; i <= n; i += 4u)                                  /* um tempo: pontilhado; um compasso: mais forte */
        for (j = 0; j < (uint32_t)(yb - y0); j += i % 16u ? 5u : 2u)
            tl_p((int32_t)(i * 240u / n), y0 + (int32_t)j, i % 16u ? T_CZ : T_B);
    tl_rd(0, yb - ((int32_t)pen_lane + 1) * g, 240, g, T_CZ, 6);
    tl_rd((int32_t)(drum_cursor * 240u / n), y0, w + 1, yb - y0, T_CZ, 6);
    if (song.playing)
        for (i = t->seq_idx % len; i < n; i += len)
            tl_rd((int32_t)(i * 240u / n), y0, w + 1, yb - y0, T_CZ, 8);
    for (i = 0; i < n; i++)
        for (j = 0, m = dstep_mask(&t->dstep[i % len]); j < 16u; j++)
            if (m >> j & 1u)
                tl_rd((int32_t)(i * 240u / n) + 1, yb - ((int32_t)j + 1) * g + 1, w - 1, g - 1,
                      j == pen_lane ? T_A : (drum_mute >> j) & 1u ? T_CZ : T_B, i < len ? 16 : 6);
    tl_r((int32_t)(len * 240u / n), y0, 1, yb - y0, T_B);         /* onde ele volta ao começo */
}
UI_SMALL static void ri_grade(uint32_t len)
{
    const track_t *t = TDRUM;
    uint32_t bank = drum_cursor / 16u, grupo = pen_lane & 8u, i, j;
    const dstep_t *cs = &t->dstep[drum_cursor];
    int tem = dstep_has(cs, pen_lane);
    if (drum_page == 3u) {
        ri_larga(t, len);
        goto ajustes;
    }
    if (song.playing && t->seq_idx / 16u == bank) {               /* a faixa que passa tocando */
        int32_t x = 88 + (int32_t)(t->seq_idx % 16u) * 48 / 5;
        for (i = 16; i < 170u; i++)
            for (j = (5u - 2u * i % 5u) % 5u; j < 9u; j += 5u)
                tl_p(x + (int32_t)j, (int32_t)i, T_CZ);
    }
    for (i = 0; i < 8u; i++) {
        uint32_t l = grupo + i;
        int32_t y = 16 + (int32_t)i * 39 / 2;
        int e = l == pen_lane, mudo = (drum_mute >> l) & 1u;
        if (pad_lit[l] || e)
            tl_r(0, y, 83, 17, e && !pad_lit[l] ? T_A : e ? T_A : T_B);
        tl_alto(ri_tambor(l), 4, y + 2, mudo && !e ? T_CZ : pad_lit[l] && !e ? T_P : T_B, 0);
        for (j = 88; i < 7u && j < 240u; j += 3u)
            tl_p((int32_t)j, y + 18, T_CZ);
        for (j = 0; j < 16u && bank * 16u + j < len; j++) {
            uint32_t p = bank * 16u + j, r;
            const dstep_t *s = &t->dstep[p];
            int32_t x = 92 + (int32_t)j * 48 / 5;
            if (dstep_has(s, l)) {
                int32_t q = (int32_t)lvl_rank(dstep_lvl(s, l)) + 1;
                uint32_t c = e ? T_A : mudo ? T_CZ : T_B;
                if (song.playing && p == t->seq_idx)
                    q++;
                if (q == 1)                                       /* a mais fraca: só o contorno */
                    tl_aro(x, y + 8, 2, c);
                else
                    tl_disco(x, y + 8, q, c);
                for (r = 1; r <= dstep_rat(s, l); r++)            /* repete: um risco por golpe a mais */
                    tl_r(x - q, y + 8 - q + (int32_t)r * (2 * q + 1) / (int32_t)(dstep_rat(s, l) + 1u), 2 * q + 1, 1, T_P);
            } else if (j % 4u == 0u)
                tl_p(x, y + 8, e ? T_B : T_CZ);
            if (e && p == drum_cursor)
                tl_aro(x, y + 8, 6, T_B);
        }
    }
    for (i = 0; i < 2u; i++)                                      /* são 16 tambores: os 8 de cima ou os 8 de baixo */
        tl_r(84, grupo == i * 8u ? 18 + (int32_t)i * 78 : 18 + (int32_t)i * 78, 1, 70, grupo == i * 8u ? T_B : T_P);
ajustes:
    rod_lista(0, "TAMBOR", ri_tambor(pen_lane), pen_lane, 16);
    rod_num(1, "PASSO", drum_cursor + 1, 1, (int32_t)len);
    rod_lista(2, "BATE", tem ? "SIM" : "NÃO", tem != 0, 2);
    if (tem)
        rod_lista(3, "FORÇA", RI_FORCA[lvl_rank(dstep_lvl(cs, pen_lane))], lvl_rank(dstep_lvl(cs, pen_lane)), 4);
    else
        rod_texto(3, "FORÇA", "-");
    if (ui.sheet) {
        char b[12];
        uint32_t r = (ui.sheet - 1u) % 6u;
        str_cpy(b, "-", sizeof b);
        if (r == 0u && tem)
            fmt_int(b, (int32_t)dstep_rat(cs, pen_lane) + 1), ri_junta(b, sizeof b, "X");
        else if (r == 1u)
            ri_mais(b, t->micro[drum_cursor]);
        ri_ajustes(RI_AJ_BAT, r == 2u ? RI_VIRADA[step_fill(t, drum_cursor) % 3u] : b);
    }
    if (drum_page == 3u)
        return;
    if (len > 16u && !ui.msg_t) {                                 /* mais de 16 passos: OCT- e OCT+ trocam */
        for (i = 0; i < (len + 15u) / 16u; i++)
            tl_rd(236 - (int32_t)((len + 15u) / 16u - i) * 11, 6, 9, 4, i == bank ? T_B : T_CZ, 16);
    }
}
UI_SMALL static void ri_kit(uint32_t kit)
{
    char n[12];
    es_kit(kit, 156);
    ri_a(DRUM_KIT_NAMES[kit], RI_XY(121, 156, T_B, 1));
    fmt_int(n, (int32_t)lista_do_kit(kit) + 1);                    /* (o lugar na lista, como em HOME 2) */
    ri_junta(n, sizeof n, "/");
    fmt_int(n + str_len(n), KITS_NA_LISTA);
    rod_num(0, "KIT", (int32_t)lista_do_kit(kit), 0, KITS_NA_LISTA - 1);
    str_cpy(rod[0].v, n, sizeof rod[0].v);
    rod_num(1, "VOLUME", song.g[G_DRLVL] * 100 / 127, 0, 100);
    rod_num(2, "SALA", song.g[G_DRREV] * 100 / 127, 0, 100);
    rod_sinal(3, "LADO", TDRUM->p[P_PAN], -64, 63);
}
UI_SMALL static void ri_som(void)                                  /* a pele vista de cima, e o som dela embaixo */
{
    static uint32_t t0, qual;
    int32_t af = (drum_tune[pen_lane] - DRUM_TUNE_MIN) * 256 / (DRUM_TUNE_MAX - DRUM_TUNE_MIN);
    int32_t du = (drum_dec[pen_lane] - DRUM_DEC_MIN) * 256 / (DRUM_DEC_MAX - DRUM_DEC_MIN), vo = song.g[G_DRLVL] * 256 / 127;
    int32_t R = 62 - af * 34 / 256, e = 256, k, x, d = 200 + du * 3, y0 = 78, q, ant = 158;
    if (pad_lit[pen_lane] == 6u || qual != pen_lane)
        t0 = ce.t, qual = pen_lane;
    k = (int32_t)(ce.t - t0);
    e = k < d ? (d - k) * 256 / d : 0;
    e = e * e / 256;
    tl_aro2(120, y0, R, R, 2, T_B, 16);
    for (k = 1; k < 7; k++) {
        q = R * k / 7 + (3 * e * (tl_sen((int32_t)(ce.t * 7u) + k * 160) >> 8) >> 15);
        tl_aro2(120, y0, q, q, 1 + (e * vo >> 15), T_B, 6 + e * 10 / 256);
    }
    tl_disco(120, y0, 5 + (11 * vo >> 8) * (96 + e * 160 / 256) / 256, T_A);
    for (x = 0, q = 256 << 8; x < 240; x++) {                     /* a onda: afinar aperta, duração estica */
        int32_t y = 158 - (int32_t)((tl_sen(x * (14 + af * 26 / 256) * (480 - x) / 480) * (q >> 8) >> 15) * (40 + vo * 3 / 4) >> 12);
        tl_linha(x ? x - 1 : 0, ant, x, y, 1, T_B);
        ant = y;
        q -= q * (14 - du * 11 / 256) / 512;
    }
    ri_g("TOQUE: MUDA", RI_XY(2, 4, T_B, 0));
    rod_lista(0, "TAMBOR", ri_tambor(pen_lane), pen_lane, 16);
    rod_sinal(1, "AFINA", drum_tune[pen_lane], DRUM_TUNE_MIN, DRUM_TUNE_MAX);
    rod_sinal(2, "DURAÇÃO", drum_dec[pen_lane], DRUM_DEC_MIN, DRUM_DEC_MAX);
    rod_num(3, "VOLUME", song.g[G_DRLVL] * 100 / 127, 0, 100);
}
RI_TELA static int ri_bateria(void)                               /* on_drum_page() */
{
    uint32_t len = trk_len(TDRUM), n, k = page_pos(&n);
    if (drum_cursor >= len)
        drum_cursor = (uint8_t)(len - 1u);
    if (drum_grade())                                             /* (3: a grade larga) */
        ri_grade(len);
    else if (drum_page == 1u)
        ri_kit(drum_kit());
    else
        ri_som();
    rodape(ui.page);
    ch_titulo(ui.page, drum_page == 1u ? 0 : PT[ui.page][0]);       /* (no kit o título tampava os desenhos) */
    if (!ui.msg_t)
        paginas(n, k - 1u);
    return 1;
}

/* ---- NOTAS: o rolo de piano */
RI_TELA static int ri_notas(void)                                 /* on_notes_page(): SC_STEP */
{
    const track_t *t = TSEL;
    uint32_t len, nv = NV_ZOOM[clamp(1 + (int8_t)ui.zoom, 0, 3)], v0, i, j, k, np;
    int32_t lo = 127, hi = 0, x0 = 20, w = 218, top = 18, bot = ui.sheet ? 150 : 170, rh, nota = last_note;
    const step_t *cs;
    char b[12];
    int on;
    cursor_fix();
    len = trk_len(t);
    cs = &t->step[ui.cursor % NSTEP];
    on = step_on(cs);
    if (PAGES[ui.page - 1u].scope == SC_STEP)                     /* NOTAS 2: 32 ou 64 colunas; depois do fim, a volta */
        nv = len > 32u ? 64u : 32u;
    else
        nv = nv > len ? len : nv;
    v0 = ui.cursor / nv * nv;
    for (i = 0; i < len; i++)
        for (j = 0; j < t->step[i].n && j < 4u; j++) {
            lo = t->step[i].note[j] < lo ? t->step[i].note[j] : lo;
            hi = t->step[i].note[j] > hi ? t->step[i].note[j] : hi;
        }
    k = on ? ui.note_k % cs->n : 0u;
    if (on)
        nota = cs->note[k];
    if (lo > hi)
        lo = hi = nota;
    if (hi - lo < 11)                                             /* uma oitava ao menos; 18 linhas no máximo */
        lo = clamp((lo + hi) / 2 - 6, 0, 115), hi = lo + 11;
    if (hi - lo > 17)
        lo = clamp(nota - 8, lo, hi - 17), hi = lo + 17;
    lo = clamp(lo - 1, 0, 127), hi = clamp(hi + 1, 0, 127);
    rh = (bot - top) / (hi - lo + 1);
    for (i = (uint32_t)lo; i <= (uint32_t)hi; i++)                /* os dós: o nome e um pontilhado */
        if (i % 12u == 0u) {
            int32_t y = bot - ((int32_t)i - lo) * rh;
            note_name(b, i);
            tl_g(b, 0, y - rh / 2 - 3, T_CZ, 1, 0);
            for (j = 0; j < (uint32_t)w; j += 4u)
                tl_p(x0 + (int32_t)j, y, T_CZ);
        }
    for (i = 0; i <= nv; i += nv > 32u ? 16u : 4u)                /* os tempos; o compasso, mais forte */
        for (j = 0; j < (uint32_t)(bot - top); j += i % 16u ? 3u : 2u)
            tl_p(x0 + (int32_t)(i * (uint32_t)w / nv), top + (int32_t)j, i % 16u ? T_CZ : T_B);
    if (song.playing && t->seq_idx >= v0 && t->seq_idx < v0 + nv)
        tl_rd(x0 + (int32_t)((t->seq_idx - v0) * (uint32_t)w / nv), top, w / (int32_t)nv + 1, bot - top, T_CZ, 6);
    if (nv > len)
        tl_r(x0 + (int32_t)(len * (uint32_t)w / nv), top, 1, bot - top, T_B);
    for (i = 0; i < (nv > len ? nv : len); i++) {
        const step_t *st = &t->step[i % len];
        uint32_t n = note_len(t, i % len);
        int32_t xa, xb;
        if (!step_on(st) || i + n <= v0 || i >= v0 + nv)
            continue;
        xa = x0 + ((int32_t)i - (int32_t)v0) * w / (int32_t)nv + 1;
        xb = x0 + ((int32_t)(i + n) - (int32_t)v0) * w / (int32_t)nv;
        xa = xa < x0 ? x0 : xa;
        xb = xb > x0 + w ? x0 + w : xb;
        for (j = 0; j < st->n && j < 4u; j++) {
            uint32_t f = note_force(st, j), c = i == ui.cursor && j == k ? T_A : T_B;
            int32_t y = bot - ((int32_t)st->note[j] - lo + 1) * rh;
            if (st->note[j] < lo || st->note[j] > hi)
                continue;
            if (i >= len) {
                tl_rd(xa, y, xb - xa, rh - 1, T_B, 6);
                continue;
            }
            tl_r(xa, y, xb - xa, rh, T_P);                          /* força: a trama; acento, um chapéu */
            tl_rd(xa, y, xb - xa, rh - 1, c, f ? f == 1u ? 10 : 16 : 5);
            tl_moldura(xa, y, xb - xa, rh - 1, c);
            if (f == 4u)
                tl_r(xa, y - 3, xb - xa, 2, c);
            if ((st->flags & SF_SLIDE) && !j)
                tl_linha(xb, y + rh / 2, xb + 5, y + rh / 2 - 3, 2, c);
            if (c == T_A) {
                note_name(b, st->note[j]);
                tl_r(xa - 1, y - 11, tl_larg(b, 1) + 2, 9, T_P);
                tl_g(b, xa, y - 10, T_B, 1, 0);
            }
        }
    }
    if (!on)                                                      /* passo vazio: onde a nota entraria */
        tl_moldura(x0 + (int32_t)((ui.cursor - v0) * (uint32_t)w / nv), bot - (clamp(nota, lo, hi) - lo + 1) * rh,
                   w / (int32_t)nv + 1, rh, T_A);
    rod_num(0, "NOTA", ui.cursor + 1, 1, (int32_t)len);
    if (on) {
        note_name(b, cs->note[k]);
        rod_texto(1, "ALTURA", b);
        rod[1].q = cs->note[k] * 256 / 127;
        rod_num(2, "TAMANHO", (int32_t)note_span(t, ui.cursor), 1, (int32_t)len);
        rod_lista(3, "FORÇA", RI_FORCA[note_force(cs, k)], note_force(cs, k), 5);
    } else {
        rod_texto(1, "ALTURA", "-");
        rod_texto(2, "TAMANHO", "-");
        rod_texto(3, "FORÇA", "-");
    }
    if (ui.sheet) {
        ri_mais(b, t->micro[ui.cursor]);
        ri_ajustes(RI_AJ_NOTA, ui.sheet == 1u ? (cs->flags & SF_SLIDE) ? "SIM" : "NÃO" : ui.sheet == 2u ? b :
                                RI_VIRADA[step_fill(t, ui.cursor) % 3u]);
    }
    if (nv < len && !ui.msg_t) {                                  /* o pedaço que se vê */
        fmt_int(b, (int32_t)v0 + 1);
        ri_junta(b, sizeof b, "-");
        fmt_int(b + str_len(b), (int32_t)(v0 + nv > len ? len : v0 + nv));
        ri_g(b, RI_XY(238, 4, T_B, 2));
    }
    rodape(ui.page);
    ch_titulo(ui.page, PT[ui.page][0]);
    i = page_pos(&np);
    if (!ui.msg_t)
        paginas(np, i - 1u);
    return 1;
}

/* ---- MONTAR A MÚSICA: os blocos na ordem; mais vezes, mais largo; cada parte tem a sua altura */
RI_TELA static int ri_musica(void)                                /* on_song_page() */
{
    static const uint8_t ALT[4] = {46, 64, 82, 100};
    uint32_t i, n, soma = 0, x = 0, acum = 0;
    const arr_entry_t *c;
    char b[2] = {0, 0};
    int arma = (song_store_armed || song_load_armed) && fm1_ms - song_store_t <= 3000u;
    song_sane();
    n = arrangement.count;
    c = &arrangement.entry[song_cursor];
    for (i = 0; i < n; i++)
        soma += arrangement.entry[i].bars;
    for (i = 0; i < n; i++) {
        const arr_entry_t *e = &arrangement.entry[i];
        uint32_t livre = 240u - n * 12u;
        int32_t h = ALT[e->scene & 3u], w, xa = (int32_t)x;
        int sel = i == song_cursor, usada = project_used(e->scene);
        acum += e->bars;
        x = (i + 1u) * 12u + acum * livre / soma;
        w = (int32_t)x - xa - 1;
        if (usada || sel)
            tl_rd(xa, 136 - h, w, h, sel ? T_A : T_B, sel ? 16 : 6);
        tl_moldura(xa, 136 - h, w, h, sel ? T_A : usada ? T_B : T_CZ);
        b[0] = (char)('A' + (e->scene & 3u));
        tl_r(xa + w / 2 - (w > 20 ? 7 : 4), 114, w > 20 ? 16 : 9, 18, sel ? T_A : T_P);
        tl_g(b, xa + w / 2 + 1, w > 20 ? 116 : 120, usada || sel ? T_B : T_CZ, w > 20 ? 2 : 1, 1);
        if (arrangement_clock.running && arrangement_clock.index == i) {      /* onde a música está */
            tl_r(xa, 138, w, 3, T_CZ);
            tl_r(xa, 138, w * (int32_t)(arrangement_clock.bar + 1u) / (e->bars ? e->bars : 1), 3, T_B);
        }
    }
    b[0] = (char)('A' + (c->scene & 3u));
    if (arma) {                                                   /* o aviso antes de trocar ou perder algo */
        tl_r(0, 143, 240, 29, T_A);
        ri_a(song_load_armed ? "OCT+ DE NOVO: ABRE A PARTE" : "REC DE NOVO: TROCA A PARTE", RI_XY(112, 150, T_B, 1));
        ri_a(b, RI_XY(214, 150, T_B, 1));
    } else {
        ri_g(arrangement_enabled ? "PLAY TOCA A MÚSICA TODA" : "PLAY REPETE SÓ A PARTE", RI_XY(121, 22, T_B, 1));
        ri_g("REC  GUARDA AQUI", RI_XY(2, 148, T_B, 0));
        ri_g("OCT- TODA OU SÓ UMA", RI_XY(2, 161, T_B, 0));
        ri_g("OCT+ ABRE", RI_XY(238, 161, T_B, 2));
    }
    rod_num(0, "BLOCO", song_cursor + 1, 1, (int32_t)n);
    rod_lista(1, "PARTE", b, c->scene & 3u, 4);
    rod_num(2, "VEZES", c->bars, 1, 64);
    rod_num(3, "BLOCOS", (int32_t)n, 1, ARR_STEPS);
    rodape(ui.page);
    i = page_pos(&n);
    if (!ui.msg_t)
        paginas(n, i - 1u);
    return 1;
}

/* ---- CAMADAS */
UI_SMALL static void ri_fx(void)                                   /* 27 efeitos: 16 nas brancas, 11 nas pretas */
{
    char b[12];
    const char *un;
    uint32_t i;
    if (thr_req) {                                                /* OCT- / OCT+: jogar na sala, no eco */
        ri_topo("JOGANDO NA MÚSICA", "");
        for (i = 0; i < 2u; i++)
            if ((thr_req >> i) & 1u) {
                int32_t j, x;
                for (j = -68; j <= 68; j++)
                    x = tl_meia(68, 68, j), tl_hd(i ? 120 : 120 - x, i ? 121 + x : 121, 96 + j, T_A, 16);
            }
        tl_aro2(120, 96, 70, 70, 2, T_B, 16);
        tl_r(119, 26, 2, 140, T_B);
        tl_g("SALA", 86, 89, T_B, 2, 1);
        tl_g("ECO", 153, 89, T_B, 2, 1);
    } else {
        str_cpy(b, "SOME ", sizeof b);
        fmt_int(b + 5, song.g[G_FXFADE]);
        ri_topo(NO_SMK("SEGURE FX + TECLA", "FX + TECLA OU PAD"), b);                           /* SELECT: quanto o efeito demora para sair */
        for (i = 0; i < 16u; i++)
            ri_placa(2 + (int32_t)(i % 4u) * 60, 36 + (int32_t)(i / 4u) * 32, 57, 19, RI_TOQUE[i],
                     punch_req == (int8_t)i ? RI_AZUL : RI_TEM);
        for (; i < PUNCH_NFX; i++) {
            int32_t w = punch_key(PUNCH_BLACK[i - 16u] - 1u), x = w % 4 < 3 ? 60 * (w % 4 + 1) - 26 : 186;
            ri_placa(x, 24 + w / 4 * 32, 53, 11, RI_TOQUE[i], punch_req == (int8_t)i ? RI_AZUL : RI_PRETA);
        }
        ce_som();
        for (i = 1; i < 106u; i++)
            tl_linha(66 + (int32_t)i, 162 + ce.som[2u * i - 2u] * 7 / 256, 67 + (int32_t)i, 162 + ce.som[2u * i] * 7 / 256, 1,
                     punch_req >= 0 ? T_A : T_B);
        ri_g("OCT- SALA", RI_XY(2, 159, T_B, 0));
        ri_g("OCT+ ECO", RI_XY(238, 159, T_B, 2));
    }
    param_format(&GP[G_FILT], song.g[G_FILT], b, &un);
    rod_texto(0, "FILTRO", b);
    rod[0].q = ce_g(G_FILT);
    rod_num(1, "POEIRA", song.g[G_DUST] * 100 / 127, 0, 100);
    rod_num(2, "RESPIRO", song.g[G_DUCK] * 100 / 127, 0, 100);
    param_format(&TP[P_TFLT], TSEL->p[P_TFLT], b, &un);
    rod_texto(3, "DA FAIXA", b);
    rod[3].q = ce_p(P_TFLT);
    for (i = 0; i < 4u; i += 3u)
        if (str_eq(rod[i].v, "OFF"))
            str_cpy(rod[i].v, "NÃO", sizeof rod[i].v);
}
/* as teclas e os seus sons, de y até 170: tambores em placas, notas num teclado. agora[]: o que está apertado */
UI_SMALL static void ri_sons(const track_t *t, int32_t y, int apaga, uint32_t *agora)
{
    uint32_t i, j, held = fm1_in.notes, len = trk_len(t);
    agora[0] = agora[1] = agora[2] = agora[3] = 0;
    if (is_drum(t)) {
        uint32_t tem = 0, calar = apaga && er_mute;
        int32_t h = (172 - y) / 4;
        for (i = 0; i < len; i++)
            tem |= dstep_mask(&t->dstep[i]);
        for (i = 0; i < 16u; i++) {
            uint32_t on = (held >> key_of_white(i)) & 1u, mudo = (drum_mute >> i) & 1u;
            agora[0] |= on << i;
            if (i % 4u == 0u)
                tl_num((int32_t)i + 1, 0, y + (int32_t)(i / 4u) * h + h / 2 - 5, T_CZ, 1, 0);
            ri_placa(17 + (int32_t)(i % 4u) * 56, y + (int32_t)(i / 4u) * h, 54, h - 3, ri_tambor(i),
                     on ? RI_AZUL : calar ? mudo ? RI_VAZIO : RI_TEM : (tem >> i) & 1u ? RI_TEM : RI_VAZIO);
        }
    } else {
        uint8_t st[27];
        char nome[16][4];
        memset(nome, 0, sizeof nome);
        for (i = 0; i < 27u; i++) {
            uint32_t n = kb_map(t, i), tem = 0;
            int32_t w = punch_key(i);
            st[i] = RI_VAZIO;
            if (n == KB_SILENT)
                continue;
            for (j = 0; j < len; j++)
                if (step_on(&t->step[j])) {
                    uint32_t q;
                    for (q = 0; q < t->step[j].n && q < 4u; q++)
                        tem |= t->step[j].note[q] == n;
                }
            if ((held >> i) & 1u)
                st[i] = RI_AZUL, agora[(n >> 5) & 3u] |= 1u << (n & 31u);
            else if (tem || !apaga)
                st[i] = RI_TEM;
            st[i] |= tem ? 8u : 0u;
            if (w >= 0)
                str_cpy(nome[w], n % 12u ? "" : "DÓ", 4);                  /* (só o DÓ: os sete nomes juntos não se leem em 14 pontos) */
        }
        ri_teclado(y, 152 - y, st, nome);
        ri_g(apaga ? "BRANCA: TEM NOTA AQUI" : "PONTO: JÁ TEM NA FAIXA", RI_XY(2, 160, T_B, 0));
    }
}
UI_SMALL static void ri_apaga(void)
{
    const track_t *t = TSEL;
    uint32_t agora[4], k;
    int calar = is_drum(t) && er_mute;
    char b[8];
    ri_topo(calar ? "TOQUE PARA CALAR" : is_drum(t) ? "TOQUE: APAGA O SOM" : "TOQUE: APAGA A NOTA",
            calar ? "" : song.playing ? "AO TOCAR" : "EM TUDO");
    ri_sons(t, is_drum(t) ? 80 : 100, 1, agora);
    if (calar)
        agora[0] = 0;
    ri_mapa(t, 25, is_drum(t) ? 26 : 46, agora, 0);
    k = is_drum(t) ? 56u : 76u;
    if (calar)
        ri_g("TECLA PRETA: VOLTA A APAGAR", RI_XY(121, 62, T_B, 1));
    else {
        ri_g("FX: LIMPA O EFEITO", RI_XY(2, k, T_B, 0));          /* EDIT segurado + FX (ui_input.c) */
        ri_g("FX 1 S: TODOS DA FAIXA", RI_XY(2, k + 11u, T_B, 0));
        if (undo.valid)
            ri_g(undo.undone ? "OCT+: REFAZ" : "OCT- VOLTAR", RI_XY(238, k + 11u, T_B, 2));
        if (is_drum(t))
            ri_g("PRETA: CALA", RI_XY(238, k, T_B, 2));
    }
    rod_texto(0, "GIRA", "<  >");
    fmt_int(b, t->p[P_SLEN]);
    rod_texto(1, "TAMANHO", b);
    if (!is_drum(t))
        rod_texto(2, "SOBE", "-  +");
    rod_num(3, "NO TEMPO", qz_forca, 0, 100);
}
UI_SMALL static void ri_repete(void)                               /* quantos golpes cabem num tempo */
{
    uint32_t r = (uint32_t)clamp(song.g[G_ROLL], 0, 4), n = ROLL_DEN[r], i, agora[4], vez;
    int32_t y = 26, h = is_drum(TSEL) ? 38 : 62;
    vez = song.playing ? clk_pos / (BEAT_U / n) : ce.t * (uint32_t)song.g[G_BPM] / (60000u / n);
    ri_topo("SEGURE A TECLA: REPETE", "");
    for (i = 0; i < n; i++) {
        int32_t x = (int32_t)(i * 240u / n), w = (int32_t)((i + 1u) * 240u / n) - x - (n > 8u ? 3 : 6);
        int e = i == vez % n;
        tl_r(x + 1, e ? y - 3 : y, w, e ? h + 6 : h, e ? T_A : T_B);
    }
    ri_sons(TSEL, is_drum(TSEL) ? 74 : 100, 0, agora);
    rod_lista(0, "RITMO", N_ROLL[r], r, 5);
}

/* as 16 casas da página de passos, cada uma em cima da sua tecla */
UI_SMALL __attribute__((noinline)) static void ri_casas(const track_t *t, uint32_t pag, int32_t y0, int32_t y1)
{
    uint32_t i, j, len = trk_len(t), bat = is_drum(t);
    int32_t lo = 127, hi = 0, sw = clamp(t->p[P_SSWING] + song.g[G_SWING], 0, 100) * 6 / 100;
    for (i = 0; i < 16u && !bat; i++)
        for (j = 0; j < t->step[(pag * 16u + i) % NSTEP].n && j < 4u; j++) {
            int32_t n = t->step[(pag * 16u + i) % NSTEP].note[j];
            lo = n < lo ? n : lo;
            hi = n > hi ? n : hi;
        }
    if (hi - lo < 12)
        lo = (lo + hi) / 2 - 6, hi = lo + 12;
    for (i = 0; i < 16u; i++) {
        uint32_t id = pag * 16u + i, on, c, rt, f;
        int32_t x = (int32_t)i * 15, w = 14, dx;
        if (id >= len)
            break;
        if (i % 4u == 0u)
            for (j = 0; j < (uint32_t)(y1 - y0); j += 3u)
                tl_p(x, y0 + (int32_t)j, T_CZ);
        if (song.playing && id == t->seq_idx)
            tl_rd(x, y0, 15, y1 - y0, T_CZ, 6);
        on = bat ? dstep_has(&t->dstep[id], pen_lane) : step_on(&t->step[id]);
        c = (ui.step_held >> i) & 1u ? T_A : T_B;
        dx = (i & 1u ? sw : 0) + t->micro[id] / 8;
        tl_r(x + 6, y1 - 1, 2, 2, c);
        if (!on) {
            if (!bat && t->step[id].time == ST_TIE)
                tl_r(x, (y0 + y1) / 2, 15, 1, T_CZ);               /* a nota de trás continua */
            continue;
        }
        rt = bat ? dstep_rat(&t->dstep[id], pen_lane) : t->step[id].rat & 3u;
        f = bat ? lvl_rank(dstep_lvl(&t->dstep[id], pen_lane)) : note_force(&t->step[id], 0);
        for (j = 0; j < (bat ? 1u : t->step[id].n) && j < 4u; j++) {
            uint32_t k;
            int32_t h = bat ? (y1 - y0 - 12) * (int32_t)(f + 1u) / 4 : 6;
            int32_t y = bat ? y1 - 4 - h : y0 + 9 + (hi - t->step[id].note[j]) * (y1 - y0 - 24) / (hi - lo);
            tl_rd(x + 1 + dx, y, w - 1, h, c, bat || f > 1u ? 16 : f ? 10 : 5);
            for (k = 1; k <= rt; k++)                             /* repete: a casa fatiada */
                tl_r(x + dx + (int32_t)(k * (uint32_t)w / (rt + 1u)), y, 1, h, T_P);
        }
        if (step_locked(t, id))                                   /* tem trava ou empurrão */
            tl_r(x + 5, y0 + 1, 4, 4, T_B);
        if (step_fill(t, id) % 3u)                                /* só na virada: V; menos nela: X */
            tl_g(step_fill(t, id) % 3u == FC_FILL ? "V" : "X", x + 5, y0, T_B, 1, 0);
    }
}
UI_SMALL __attribute__((noinline)) static void ri_um_passo(const track_t *t, uint32_t id)    /* um passo segurado: ele entre os quatro do seu tempo */
{
    uint32_t i, par = ui.lock_par % P_COUNT, bat = is_drum(t), f;
    int k = lock_find(t, id, par, 0);
    char b[32], n[12];
    const char *un;
    str_cpy(b, "PASSO ", sizeof b);
    fmt_int(b + 6, (int32_t)id + 1);
    ri_topo(b, "GIRE OS KNOBS");
    for (i = 0; i < 4u; i++) {
        uint32_t q = id / 4u * 4u + i, on, rt, j;
        int32_t x = 2 + (int32_t)i * 60 + t->micro[q % NSTEP] * 12 / MICRO_MAX, h;
        uint32_t c = (ui.step_held >> (q & 15u)) & 1u ? T_A : T_B;
        for (j = 26; j < 126u; j += 2u)
            tl_p((int32_t)i * 60, (int32_t)j, T_B);
        if (q >= trk_len(t))
            continue;
        on = bat ? dstep_has(&t->dstep[q], pen_lane) : step_on(&t->step[q]);
        tl_r((int32_t)i * 60 + 2, 126, 56, 1, c);
        if (!on)
            continue;
        h = bat ? 24 * ((int32_t)lvl_rank(dstep_lvl(&t->dstep[q], pen_lane)) + 1) : 18 + (int32_t)step_vel_shown(&t->step[q]) * 78 / 127;
        rt = bat ? dstep_rat(&t->dstep[q], pen_lane) : t->step[q].rat & 3u;
        tl_r(x, 125 - h, 56, h, c);
        for (j = 1; j <= rt; j++)
            tl_r(x + (int32_t)(j * 56u / (rt + 1u)) - 1, 125 - h, 3, h, T_P);
        if (!bat) {
            note_name(n, t->step[q].note[0]);
            tl_r(x + 14, 106, 28, 18, c);
            tl_alto(n, x + 29, 108, c == T_A ? T_B : T_P, 1);
        }
    }
    str_cpy(n, "-", sizeof n);
    if (k >= 0) {
        param_format(lock_desc(t, par), t->lock[k].val, n, &un);
    }
    ri_g(NO_SMK("PRESETS", "K6"), RI_XY(2, 134, T_B, 0));
    str_cpy(b, "TRAVA ", sizeof b);
    ri_junta(b, sizeof b, ri_param(t, par));
    ri_junta(b, sizeof b, ": ");
    ri_junta(b, sizeof b, n);
    ri_g(b, RI_XY(72, 134, T_B, 0));
    ri_g(NO_SMK("ALGORITHM", "K7"), RI_XY(2, 147, T_B, 0));
    ri_g("ESCOLHE O QUE TRAVA", RI_XY(72, 147, T_B, 0));
    ri_g("OCT- LIMPA", RI_XY(2, 161, T_B, 0));
    f = step_fill(t, id) % 3u;
    str_cpy(b, "OCT+ VIRADA: ", sizeof b);
    ri_junta(b, sizeof b, f == FC_FILL ? "SÓ NELA" : f ? "NUNCA" : "TANTO FAZ");
    ri_g(b, RI_XY(238, 161, T_B, 2));
}
UI_SMALL __attribute__((noinline)) static void ri_passos(void)
{
    const track_t *t = TSEL;
    uint32_t len = trk_len(t), pag = ui.step_page, bat = is_drum(t), i, w, n = (len + 15u) / 16u;
    char b[12];
    rod_zera();
    if (bat)
        rod_lista(0, "TAMBOR", ri_tambor(pen_lane), pen_lane, 16);
    else {
        note_name(b, pen_note[0]);
        rod_texto(0, "NOTA", b);
        rod[0].q = pen_note[0] * 256 / 127;
    }
    if (ui.step_held) {
        uint32_t id, on, rt, f;
        for (w = 0; !((ui.step_held >> w) & 1u); w++)
            ;
        id = (pag * 16u + w) % NSTEP;
        on = bat ? dstep_has(&t->dstep[id], pen_lane) : step_on(&t->step[id]);
        ri_um_passo(t, id);
        if (on && !bat) {
            note_name(b, t->step[id].note[0]);
            rod_texto(0, "NOTA", b);
            rod[0].q = t->step[id].note[0] * 256 / 127;
        }
        rod_texto(1, "FORÇA", "-");
        rod_texto(2, "REPETE", "-");
        if (on) {
            f = lvl_rank(dstep_lvl(&t->dstep[id], pen_lane));
            rt = bat ? dstep_rat(&t->dstep[id], pen_lane) : t->step[id].rat & 3u;
            if (bat)
                rod_lista(1, "FORÇA", RI_FORCA[f], f, 4);
            else
                rod_num(1, "FORÇA", (int32_t)step_vel_shown(&t->step[id]), 1, 127);
            fmt_int(b, (int32_t)rt + 1);
            ri_junta(b, sizeof b, "X");
            rod_lista(2, "REPETE", b, rt, 4);
        }
        rod_sinal(3, "EMPURRA", t->micro[id], MICRO_MIN, MICRO_MAX);
        rodape(RI_UM);
        return;
    }
    {
        uint8_t st[27];
        char nome[16][4];
        memset(nome, 0, sizeof nome);
        b[0] = 0;
        if (n > 1u) {
            str_cpy(b, "PARTE ", sizeof b);
            fmt_int(b + 6, (int32_t)pag + 1);
            ri_junta(b, sizeof b, "/");
            fmt_int(b + str_len(b), (int32_t)n);
        }
        ri_topo("TOQUE: PÕE OU TIRA", b);
        for (i = 0; i < 27u; i++) {
            int32_t k = punch_key(i);
            st[i] = RI_VAZIO;
            if (k >= 0) {
                uint32_t id = pag * 16u + (uint32_t)k;
                if (id < len) {
                    st[i] = step_is_on(t, id) ? RI_TEM : RI_VAZIO;
                    if (st[i] == RI_TEM || k % 4 == 0)
                        fmt_int(nome[k], (int32_t)id + 1);
                }
            } else if (bat) {                                     /* as pretas escolhem o tambor */
                k = drum_black_of(i);
                st[i] = k >= 0 && (DRUM_BLACK[k][0] == pen_lane || DRUM_BLACK[k][1] == pen_lane) ? RI_AZUL : RI_TEM;
            } else if (i < 9u) {                                  /* as quatro primeiras, a parte */
                k = i == 1u ? 0 : i == 3u ? 1 : i == 5u ? 2 : 3;
                st[i] = (uint32_t)k == pag ? RI_AZUL : (uint32_t)k < n ? RI_TEM : RI_VAZIO;
            }
        }
        ri_casas(t, pag, 26, 112);
        ri_teclado(119, 32, st, nome);
        ri_g(bat ? "PRETAS: TAMBOR" : n > 1u ? "PRETAS 1 A 4: PARTE" : NO_SMK("A NOTA: KNOB 1 OU TOQUE ANTES", "A NOTA: K1 OU TOQUE ANTES"), RI_XY(2, 159, T_B, 0));
        if (n > 1u)
            ri_g(bat ? "OCT- OCT+: PARTE" : "OCT- OCT+", RI_XY(238, 159, T_B, 2));
        else if (bat)
            ri_g("SEGURE: AJUSTA", RI_XY(238, 159, T_B, 2));
    }
    rod_lista(1, "RITMO", ri_ritmo((uint32_t)clamp(t->p[P_SDIV], 0, (int32_t)NDIV_STEP - 1)), (uint32_t)t->p[P_SDIV], NDIV_STEP);
    rod_num(2, "SWING", clamp(t->p[P_SSWING], 0, 100), 0, 100);
    rod_num(3, "TAMANHO", t->p[P_SLEN], 1, NSTEP);
    rodape(RI_PASSO);
}
UI_SMALL static void ri_tom(void)                                   /* as 12 notas em roda; a tecla escolhe o tom */
{
    const track_t *t = TSEL;
    uint32_t i, tom = (uint32_t)trk[0].p[P_ROOT] % 12u, esc = (uint32_t)clamp(trk[0].p[P_SCALE], 0, NSCALES - 1), mask = SCALE_MASK[esc];
    uint32_t ac = is_drum(t) ? 0u : (uint32_t)clamp(t->p[P_CHORD], 0, 5), tem = 0, menor = 0;
    char b[12];
    for (i = 0; ac && i < 27u; i++) {                               /* o acorde que cada tecla toca */
        uint8_t c[4];
        uint32_t n = kb_map(t, i), m;
        if (n != KB_SILENT && (m = chord_notes(t, n, c)) != 0u) {
            tem |= 1u << (c[0] % 12u);
            if (ac != 5u && m > 1u && c[1] - c[0] == 3)
                menor |= 1u << (c[0] % 12u);
        }
    }
    ri_a("TOQUE", RI_XY(4, 4, T_B, 0));
    ri_a("O TOM", RI_XY(4, 22, T_B, 0));
    for (i = 0; i < 12u; i++) {
        int32_t a = (int32_t)i * 1024 / 12 - 256, x = 120 + (tl_cos(a) * 64 >> 15), y = 94 + (tl_sen(a) * 64 >> 15);
        uint32_t na = ac ? (tem >> i) & 1u : (mask >> ((i + 12u - tom) % 12u)) & 1u, c = i == tom ? T_B : na ? T_P : T_CZ;
        if (i == tom)
            tl_disco(x, y, 13, T_A);
        else if (na)
            tl_disco(x, y, 12, T_B);
        else
            tl_aro(x, y, 12, T_CZ);
        str_cpy(b, ri_nota(i), sizeof b);
        if ((menor >> i) & 1u) {                                  /* acorde menor: um "m" pequeno */
            int32_t w = tl_larg(b, 1), z = x - (w + 7) / 2;
            tl_g(b, z, y - 3, c, 1, 0);
            z += w + 1;
            tl_r(z, y, 6, 1, c);
            tl_r(z, y, 1, 4, c), tl_r(z + 2, y, 1, 4, c), tl_r(z + 5, y, 1, 4, c), tl_r(z + 4, y, 1, 4, c);
        } else
            tl_g(b, x + 1, y - 3, c, 1, 1);
    }
    tl_g(N_NOTE[tom], 122, 72, T_B, tl_larg(N_NOTE[tom], 4) > 84 ? 3 : 4, 1);
    ri_a(RI_ESCALA[esc], RI_XY(121, 106, T_B, 1));
    if (ly_lock != LY_PLAY)
        ri_a("PRESO", RI_XY(236, 4, T_A, 2));
    else if (ac) {
        ri_a("ACORDE", RI_XY(236, 4, T_B, 2));
        ri_a("NA TECLA", RI_XY(236, 22, T_B, 2));
    }
    rod_lista(1, "ESCALA", RI_ESCALA[esc], esc, NSCALES);
    if (!is_drum(t)) {
        rod_lista(0, "ACORDE", RI_ACORDE[ac], ac, 6);
        rod_lista(2, "GUIA", RI_GUIA[clamp(t->p[P_QUANT], 0, 2)], (uint32_t)clamp(t->p[P_QUANT], 0, 2), 3);
        rod_sinal(3, "SUBIR", t->p[P_TRANS], -24, 24);
    }
}
/* o guarda-chuva da faixa: a altura é o volume; d 8 (pontilhado), está calada. yb: o chão. ab: o quanto está aberto, 0..256: fechando, a cúpula
 * afina e escorre pelo cabo */
UI_SMALL static void ri_guarda(int32_t x, int32_t yb, int32_t cabo, uint32_t c, int32_t d, int32_t ab)
{
    int32_t y = yb - cabo - 24, j, g, w, l = 34 - ab * 10 / 256;
    for (j = 0; j <= l; j++) {
        w = (tl_meia(26, 24, j * 24 / l - 24) * ab + (j + 4) / 7 * (256 - ab)) / 256;
        tl_hd(x - w, x + w, y + j, c, d);
        if (d == 16 && ab > 60)
            for (g = -1; g <= 1; g++)
                tl_p(x + g * w / 2, y + j, c == T_A ? T_B : T_P);
    }
    for (g = 0; g < 4 && ab > 60; g++)
        tl_elipse(x + (g * 13 - 20) * ab / 256, y + l + 1, 6 * ab / 256, 4, T_P, 16);
    tl_rd(x, y - 4, 1, 5, d == 16 && c == T_CZ ? c : T_B, d);
    c = d == 16 && c != T_CZ ? T_B : T_CZ;
    tl_r(x, y + l - 2, 2, yb - y - l, c);
    tl_r(x - 5, yb - 3, 6, 2, c);
    tl_r(x - 6, yb - 6, 2, 4, c);
}
/* 0.5, etapa 5: a chuva em cima do guarda-chuva da coluna x (60 pontos), do alto (yt) ao chão (yb). lv: o VOLUME DA FAIXA NA MESA (0..127, não o
 * som dela): quantos pingos caem; 0, nenhum. y: a base da cúpula. Os cinza passam atrás; os brancos batem na cúpula, respingam, e a água
 * anda pela borda e pinga das duas pontas até o chão. Cada pingo tem hora e coluna próprias, e outra coluna a cada volta */
/* a água de uma gota que bateu em dx há a ms: pela cúpula até a ponta, e dela ao chão */
UI_SMALL __attribute__((noinline)) static void ri_agua(int32_t x, int32_t y, int32_t yb, int32_t dx, int32_t a, uint32_t cor)
{
    int32_t d = dx < 0 ? -1 : 1, h = d * dx + 2 + a * a / 16000;
    if (h < 26) {
        if (a > 60)
            tl_r(x + d * h, y - 2 - tl_meia(24, 26, h), 2, 2, cor);
        return;
    }
    a -= (int32_t)tl_raiz((uint32_t)(24 - d * dx) * 16000u);       /* (desde que passou da ponta) */
    h = y + 2 + a * a / 2600;
    if (h < yb - 3)
        tl_r(x + d * 26, h, 1, 4, cor);
}
UI_SMALL static void ri_chuva(int32_t x, int32_t y, int32_t yt, int32_t yb, int32_t lv)
{
    int32_t k, n = (lv * 36 + 126) / 127, vao = yb - yt + 24;
    for (k = 0; k < n; k++) {
        uint32_t s = tl_sorte((uint32_t)(x * 8 + k)), a = (s & 1023u) + ce.t * (k & 1 ? 110u + (s >> 28) : 230u + (s >> 26)) / 1000u;
        int32_t p = (int32_t)(a % (uint32_t)vao), dx = (int32_t)(tl_sorte(s + a / (uint32_t)vao) % 60u) - 30, l = k & 1 ? 4 : 7, c = yb, w;
        uint32_t cor = k & 7 ? T_CZ : T_B; /* quase todas em cinza; branca, 1 em 8 */
        if (!(k & 1) && tl_abs(dx) < 26)                 /* onde ele bate: a cúpula, ou o chão */
            c = y - tl_meia(24, 26, dx);
        w = yt + p;
        p = yt || tl_abs(x + dx - 120) > 26 ? yt : 14;
        l = w - l < p ? p : w - l;                       /* (no alto do meio ficam os traços das páginas) */
        tl_r(x + dx, l, 1, (w < c ? w : c) - l, cor);
        w -= c;
        if (!(k & 1) && w >= 0 && w < 12) {              /* o respingo: dois pontos que abrem, sobem e caem */
            p = w * (12 - w) / 7;
            tl_p(x + dx - 1 - w / 3, c - 1 - p, cor);
            tl_p(x + dx + 1 + w / 3, c - 1 - p, cor);
        }
    }
    for (k = 0; k < (n + 5) / 6; k++) {                  /* a água que escorre: metade para cada lado */
        ri_agua(x, y, yb, k & 1 ? 2 : -2, (int32_t)((ce.t + (uint32_t)k * 397u) % 1400u), k ? T_CZ : T_B);
    }
}
#include "gotas.c"
/* a mesa: um guarda-chuva por faixa, mais alto com mais volume, e chove em cima dele quanto a mesa manda. Em azul, a faixa escolhida. Volume 0:
 * ele se fecha, macio (gu_u: 0 fechado .. 4096 aberto); calada: baixo e pontilhado. yt: o alto da chuva, yb: o chão, alto: quanto a mesa sobe */
static int16_t gu_u[4];
static uint32_t gu_t;
UI_SMALL __attribute__((noinline)) static void ri_mesa(int32_t yt, int32_t yb, int32_t alto)
{
    int32_t i, dt = (int32_t)(ce.t - gu_t);
    gu_t = ce.t, dt = clamp(dt, 0, 9999);
    for (i = 0; i < 4; i++) {
        int32_t lv = (int32_t)trk_level((uint32_t)i), x = 30 + i * 60, u, v = lv, d = 16, y = yb - 18;
        uint32_t c = T_B;
        if (trk_silent(&trk[i]))
            c = T_CZ, d = 8, v = 0;
        else
            y -= lv * alto / 127;
        if (i == (int32_t)song.sel)
            c = T_A;
        gu_u[i] += (int16_t)(((lv ? 4096 : 0) - gu_u[i]) * dt / (dt + 70));
        u = gu_u[i] < 4000 ? gu_u[i] >> 4 : 256;
        ri_chuva(x, y, yt, yb, v = v * u / 256);
        if (u > 200 && v)
            gt_faixa((uint32_t)i, x, y, yt, yb);
        ri_guarda(x, yb, yb - y, c, d, u);
        rod_num((uint32_t)i, PT_FAIXA[i], lv * 100 / 127, 0, 100);
    }
    tl_r(0, yb, 240, 1, T_B);
}
UI_SMALL static void ce_mesa(void) { ri_mesa(0, 160, 70); }           /* GLO, a primeira página */
UI_SMALL static void ri_mix(void)
{
    static const char NM[16][4] = {"1", "2", "3", "4", "1", "2", "3", "4", "V", "V", "", "", "", "", "", "T"};
    uint8_t st[27];
    uint32_t k;
    char b[12];
    fmt_int(b, song.g[G_BPM]);
    ri_junta(b, sizeof b, " BPM");
    ri_topo(fill_now ? "VIRADA!" : "CALAR E OUVIR SÓ UMA", b);
    ri_mesa(21, 108, 36);
    for (k = 0; k < 27u; k++) {
        int32_t w = punch_key(k);
        st[k] = RI_VAZIO;
        if (w >= 0 && w < 4)
            st[k] = trk[w].p[P_MUTE] ? RI_VAZIO : RI_TEM;
        else if (w >= 4 && w < 8)
            st[k] = (song.solo >> (w - 4)) & 1u ? RI_AZUL : RI_TEM;
        else if (w == 8)
            st[k] = fill_now ? RI_AZUL : RI_TEM;
        else if (w == 9)
            st[k] = fill_arm || fill_bar_on ? RI_AZUL : RI_TEM;
        else if (w == 15)
            st[k] = song.playing && clk_pos < BEAT_U / 4u ? RI_AZUL : RI_TEM;
    }
    ri_teclado(114, 24, st, NM);
    ri_fio(9, 138, 141, "VIRA DEPOIS", 0);
    ri_fio(8, 138, 152, "VIRA AGORA", 0);
    ri_fio(15, 138, 163, "BATA O TEMPO", 2);
    ri_g("CALA", RI_XY(31, 141, T_B, 1));
    ri_g("SÓ ELA", RI_XY(91, 141, T_B, 1));
    tl_r(14, 127, 1, 34, T_CZ);
    ri_g("PRETA 1: MIDI", RI_XY(2, 163, T_B, 0));
}
UI_SMALL __attribute__((noinline)) static void ri_partes(void)                                /* as partes A a D, a fila e a música */
{
    static const char NM[16][4] = {"A", "B", "C", "D", "A", "B", "C", "D", "-", "+", "", "", "", "", "", ""};
    uint8_t st[27];
    uint32_t i, k, pronta = arrangement_ready();
    char b[28], l[2] = {0, 0};
    int grava = srec == 2u, fila = chain_taps >= 2u || chain_n;
    ri_topo(grava ? "GRAVANDO A ORDEM" : "PARTES DA MÚSICA", arrangement_enabled ? "TODA" : "REPETE");
    for (i = 0; i < 4u; i++) {
        int32_t x = (int32_t)i * 60;
        int tem = (pronta >> i) & 1u, toca = live_sec == (int8_t)i && !arrangement_clock.running;
        int vem = live_req == (int8_t)i ||
                  (chain_n && live_req < 0 && (chain_sec[((chain_i + 1u) % chain_n) % CHAIN_MAX] & 3u) == i);
        if (toca)
            tl_r(x + 1, 24, 57, 46, T_A);
        else if (vem && (ce.t / 200u) & 1u)
            tl_moldura(x + 1, 24, 57, 46, T_B), tl_moldura(x + 2, 25, 55, 44, T_B);
        else
            tl_moldura(x + 1, 24, 57, 46, tem ? T_B : T_CZ);
        l[0] = (char)('A' + i);
        tl_g(l, x + 31, 33, tem ? T_B : T_CZ, 4, 1);
        tl_g(toca ? "AQUI" : vem ? "A SEGUIR" : tem ? "GUARDADA" : "VAZIA", x + 30, 75, T_B, 1, 1);
    }
    if (grava) {
        str_cpy(b, "GRAVA: PARTE ", sizeof b);
        l[0] = (char)('A' + (srec_e[(srec_n ? srec_n - 1u : 0u) % ARR_STEPS].scene & 3u));
        ri_junta(b, sizeof b, l);
        ri_junta(b, sizeof b, ", VEZ ");
        fmt_int(b + str_len(b), srec_n ? srec_e[(srec_n - 1u) % ARR_STEPS].bars + 1 : 1);
    } else if (fila) {
        uint32_t m = chain_taps >= 2u ? chain_taps : chain_n;
        str_cpy(b, "FILA:", sizeof b);
        for (i = 0; i < m && i < CHAIN_MAX; i++) {
            l[0] = (char)('A' + ((chain_taps >= 2u ? chain_tap[i] : chain_sec[i]) & 3u));
            ri_junta(b, sizeof b, " ");
            ri_junta(b, sizeof b, l);
        }
    } else
        str_cpy(b, srec ? "ESCOLHA A PRIMEIRA PARTE" : "TOQUE VÁRIAS: FAZ UMA FILA", sizeof b);
    tl_g(b, 121, 92, T_B, 1, 1);
    for (k = 0; k < 27u; k++) {
        int32_t w = punch_key(k);
        st[k] = RI_VAZIO;
        if (w >= 0 && w < 4)
            st[k] = live_sec == w ? RI_AZUL : (pronta >> w) & 1u ? RI_TEM : RI_VAZIO;
        else if (w >= 4 && w < 8)
            st[k] = sec_armed == w - 3 && fm1_ms - sec_armed_ms < 3000u ? RI_AZUL : RI_TEM;
        else if (w == 8 || w == 9)
            st[k] = (w == 8 ? energia < 0 : energia > 0) ? RI_AZUL : RI_TEM;
        else if (w == 12 || w == 15)
            st[k] = RI_TEM;
        else if (w == 13)
            st[k] = srec ? RI_AZUL : RI_TEM;
    }
    ri_teclado(106, 26, st, NM);
    ri_g("TOCA", RI_XY(31, 138, T_B, 1));
    ri_g("GUARDA", RI_XY(91, 138, T_B, 1));
    ri_fio(9, 132, 138, "CRESCE", 0);
    ri_fio(8, 132, 150, "DESCE", 2);
    ri_fio(12, 132, 150, "MODO", 2);
    ri_fio(13, 132, 162, srec ? "PARA DE GRAVAR" : "GRAVA A ORDEM", 2);
    ri_fio(15, 132, 174, "MONTAR A MÚSICA", 2);
    if (sec_armed && sec_armed <= 4u && fm1_ms - sec_armed_ms < 3000u) {    /* já tem algo lá: pede de novo */
        tl_r(0, 184, 240, 56, T_A);
        l[0] = (char)('A' - 1 + sec_armed);
        ri_a("JÁ TEM MÚSICA NESTA PARTE", RI_XY(121, 190, T_B, 1));
        tl_g("DE NOVO:", 12, 216, T_B, 2, 0);
        tl_g("TROCA", 136, 216, T_B, 2, 0);
        tl_g(l, 222, 216, T_B, 2, 1);
        return;
    }
    ri_a(song.playing ? "ENTRA NO PRÓXIMO COMPASSO" : "PARADO: ABRE A PARTE", RI_XY(121, 192, T_B, 1));
    ri_a("ENERGIA", RI_XY(6, 219, T_B, 0));
    for (i = 0; i < 5u; i++)                                      /* de só o fundo até o máximo */
        tl_r(90 + (int32_t)i * 30, 228 - (int32_t)i * 4, 26, 5 + (int32_t)i * 4, (int32_t)i == energia + 2 ? T_A : T_B);
}
static void ri_linha2(const char *e, const char *d, int32_t y);
RI_TELA static int ri_camada(void)                                /* ui.layer != LY_PLAY */
{
    uint32_t pag = RI_CAM;
    switch (ui.layer) {
    case LY_FX: ri_fx(), pag = RI_FX; break;
    case LY_ERASE: ri_apaga(); break;
    case LY_ROLL: ri_repete(); break;
    case LY_STEP: ri_passos(); return 1;
    case LY_SCALE:
        ri_tom();
        break;
    case LY_MIX: ri_mix(), pag = RI_MIX; break;
    case LY_SONG: ri_partes(); return 1;
    default: return 0;
    }
    rodape(pag);
    return 1;
}

/* ---- SOBREPOSIÇÕES (PLAY segurado): em cada faixa, o que já foi gravado, quantas passadas dá para desfazer e se ela toca.
 * KNOB 1 a 4 cala ou ouve, OCT- desfaz, OCT+ refaz (ui_input.c cam_*) */
#define TEM_CAMADAS
static int cam_shown(void);
static uint32_t cam_gravadas(uint32_t k, uint32_t refaz);
RI_TELA static void ri_camadas(void)
{
    uint32_t i, j;
    ri_a("SOBREPOSIÇÕES", RI_XY(4, 2, T_B, 0));
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        int32_t y = 20 + (int32_t)i * 33, mudo = trk_silent(t) != 0;
        uint32_t len = trk_len(t), tem = cam_gravadas(i, 0), volta = cam_gravadas(i, 1);
        tl_r(0, y + 31, 240, 1, T_CZ);
        ri_a(PT_FAIXA[i], RI_XY(4, y + 2, T_B, 0));
        for (j = 0; j < tem + volta; j++)                         /* uma ficha por passada: cheia está lá, vazada foi desfeita */
            if (j < tem)
                tl_r(4 + (int32_t)j * 10, y + 20, 8, 8, undo.trk == i && j + 1u == tem ? T_A : T_B);
            else
                tl_moldura(4 + (int32_t)j * 10, y + 20, 8, 8, T_B);
        if (track_empty(t))
            ri_g("VAZIA", RI_XY(155, y + 12, T_B, 1));
        else
            es_notas(t, 0, len, 76, 164 * 16 / (int32_t)len, y + 2, y + 29, 3, 1, mudo ? T_CZ : T_B);
        rod_lista(i, PT_FAIXA[i], mudo ? "CALADA" : "TOCA", !mudo, 2);
    }
    ri_g("OCT- VOLTAR", RI_XY(4, 160, T_B, 0));
    ri_g("OCT+ REFAZ", RI_XY(236, 160, T_B, 2));
    rodape(NPAGES + 16u);
}

/* ---- ESPERA: segurar REC limpa a faixa: o risco leva as notas embora (o Sloop só usa hold_kind 1) */
RI_TELA static int ri_espera(void)                                 /* ui.hold_kind */
{
    uint32_t el = fm1_ms - ui.hold_t0, nada[4] = {0, 0, 0, 0};
    int32_t q = el >= HOLD_CLEAR_MS ? 240 : (int32_t)(el * 240u / HOLD_CLEAR_MS);
    ri_mapa(&trk[ui.hold_trk % NTRK], 24, 128, nada, q);
    tl_r(q - 2, 18, 4, 140, T_B);
    tl_r(0, 174, 240, 66, T_P);
    ri_a("SEGURE REC", RI_XY(6, 183, T_B, 0));
    ri_a(PT_FAIXA[ui.hold_trk % NTRK], RI_XY(236, 183, T_B, 2));
    tl_g("LIMPAR", 6, 202, T_B, 4, 0);
    tl_r(6, 236, 228, 1, T_B);
    tl_r(6, 235, q * 228 / 240, 3, T_A);
    return 1;
}

/* ---- MENU: um ajuste grande no meio, os da seção no rodapé. {nome no meio, nome no rodapé, o que faz} */
static const char *const RI_MENU_PT[MI_COUNT][3] = {
    [MI_AJUDA] = {"AJUDA", "AJUDA", "O QUE CADA BOTÃO FAZ"},
    [MI_COLOR] = {"DESENHOS", "DESENHOS", "DANÇAM COM O SOM"},
    [MI_ACCEL] = {"ACELERAR", "ACELERA", "GIRO RÁPIDO ANDA MAIS"},
    [MI_BOOT] = {"SOM AO LIGAR", "AO LIGAR", "CHUVA AO LIGAR"},
    [MI_LIGHTS] = {"BOTÕES", "BOTÕES", "LUZ ACESA NOS BOTÕES"},
    [MI_KEYS] = {"TECLAS", "TECLAS", "LUZ ACESA NAS TECLAS"},
    [MI_NOTES] = {"NOTAS", "NOTAS", "ACENDE COM BOTÃO SEGURO"},
    [MI_LOWCUT] = {"CORTA GRAVE", "S/ GRAVE", "PARA O ALTO-FALANTE PEQUENO"},
    [MI_USB] = {"SOM NO USB", "USB", "VOLUME DO SOM PELO CABO"},
#if FELUCCA_CDC
    [MI_SERIAL] = {"SERIAL", "SERIAL", "PARA QUEM PROGRAMA"},
#endif
    [MI_RATE] = {"TAXA USB", "TAXA", "VALE AO LIGAR DE NOVO"},
    [MI_FRESO] = {"ASSOBIO", "ASSOBIO", "O FILTRO DA FAIXA CANTA"},
    [MI_KNOBS] = {"KNOBS DA HOME", "KNOBS", ""},
    [MI_ADV] = {"AVANÇAR", "AVANÇA", "TOCOU, VAI AO PRÓXIMO PASSO"},
    [MI_DPREV] = {"OUVIR", "OUVIR", "OUVE O TAMBOR AO ESCOLHER"},
    [MI_CLOCK] = {"RELÓGIO", "RELÓGIO", "QUEM MARCA O TEMPO"},
    [MI_MCH] = {"CANAIS", "CANAIS", "O CANAL MIDI DE CADA FAIXA"},
    [MI_MREG] = {"REGRAS", "REGRAS", "O QUE ENTRA E O QUE SAI"},
    [MI_MFORA] = {"TOCAR DE FORA", "DE FORA", "EFEITOS E BOTÕES POR MIDI"},
    [MI_CPU1] = {"2 NÚCLEOS", "NÚCLEOS", "MAIS FORÇA PARA O SOM"},
    [MI_PANEL] = {"CALIBRAR", "CALIBRAR", NO_SMK("ACERTA BOTÕES E KNOBS", "ACERTA AS RODAS")},
    [MI_ABOUT] = {"SOBRE", "SOBRE", "VERSÃO, BATERIA E ESPAÇO"},
};
static const char *const RI_SECAO[MS_COUNT] = {"TELA", "LUZES", "SOM", "TOCAR", "MIDI", "SISTEMA"};
/* o valor do ajuste i em português; *q: a posição na lista, *n: quantos (0: ação) */
UI_SMALL static const char *ri_menu_valor(uint32_t i, uint32_t *q, uint32_t *n)
{
    static const char *const LUZ[4] = {"NÃO", "POUCA", "MÉDIA", "FORTE"}, *const TEC[4] = {"NÃO", "OS DÓS", "BRANCAS", "TODAS"};
    uint16_t c;
    const char *v;
    *n = 2;
    *q = 0;
    switch (i) {
    case MI_LIGHTS: *n = LIGHTS_N, *q = lights_lvl % LIGHTS_N; return LUZ[*q & 3u];
    case MI_KEYS: *n = KEYS_N, *q = lights_keys % KEYS_N; return TEC[*q & 3u];
    case MI_USB: *q = usb_full != 0; return usb_full ? "CHEIO" : NO_SMK("DO KNOB", "DO K8");
    case MI_KNOBS: *n = KJ_N, *q = knob_conj; break;
    case MI_RATE: *n = 3, *q = usb_rate % 3u; return *q ? *q == 1u ? "44.1" : "48" : "AUTO";
    case MI_FRESO: *n = 11, *q = flt_reso > 10u ? 10u : flt_reso; break;
    case MI_AJUDA:
    case MI_CLOCK:
    case MI_MCH:
    case MI_MREG:
    case MI_MFORA:
    case MI_COLOR:
    case MI_PANEL:
    case MI_ABOUT: *n = 0; return "ABRIR";
    default: break;
    }
    v = mi_value(i, &c);
    if (str_eq(v, "OFF"))
        return "NÃO";
    if (str_eq(v, "ON")) {
        *q = 1;
        return "SIM";
    }
    return v;
}
UI_SMALL static void ri_linha2(const char *e, const char *d, int32_t y)
{
    tl_alto(e, 4, y, T_B, 0);
    tl_alto(d, 236, y, T_B, 2);
}
UI_SMALL static void ri_sobre(void)                                /* versão, bateria e espaço */
{
    static const char *const BAT[4] = {"ACABANDO", "POUCA", "MEIA", "CHEIA"};
    uint32_t i, n = 0;
    char b[16];
    nome_rain(42, 10, 4, T_A, 16);
    for (i = 0; i < UP_SLOTS; i++)
        n += up_used(i) != 0;
    ri_linha2("VERSÃO", FELUCCA_VERSION + 7, 50);
    ri_linha2("FEITO EM", __DATE__, 68);
    ri_linha2("BATERIA", usb.config && !usb.suspended ? "CARREGANDO" : BAT[clamp(batt_level(), 0, 3)], 86);
    fmt_int(b, (int32_t)n);
    ri_junta(b, sizeof b, " DE ");
    fmt_int(b + str_len(b), UP_SLOTS);
    ri_linha2("MEUS SONS", b, 104);
    for (i = 0, n = 0; i < 4u; i++)
        n += project_used(i) != 0;
    fmt_int(b, (int32_t)n);
    ri_junta(b, sizeof b, " DE 4");
    ri_linha2("PARTES", b, 122);
    ri_linha2("NÚCLEOS", mi_cpu1_have() && !cpu1_off ? "2" : "1", 140);
    tl_r(0, 160, 240, 1, T_CZ);
    ri_linha2("GPL-3.0", "SEM GARANTIA", 172);
    ri_g("OCT-", RI_XY(238, 226, T_B, 2));
}
RI_TELA static int ri_menu(void)                                  /* ui.menu */
{
    uint32_t sel = ui.menu_sel % MI_COUNT, sec = mi_sec(sel), i, q, n, k = 4;
    const char *nome = RI_MENU_PT[sel][0];
    int32_t x = 4;
    if (ui.menu == 2u) {
        ri_sobre();
        return 1;
    }
    for (i = 0; i < MS_COUNT; i++) {                              /* SELECT troca a seção */
        int32_t w = tl_larg(RI_SECAO[i], 1);
        if (i == sec)
            tl_r(x - 3, 2, w + 7, 18, T_A);
        tl_alto(RI_SECAO[i], x, 4, T_B, 0);
        x += w + 8;
    }
    while (k > 2u && tl_larg(nome, (int32_t)k) > 232)
        k--;
    tl_g(nome, 121, 78 - 7 * (int32_t)k / 2, T_B, (int32_t)k, 1);
    if (sel == MI_KNOBS) {                                        /* as quatro funções do conjunto */
        char b[40];
        b[0] = 0;
        for (i = 0; i < 4u; i++) {
            ri_junta(b, sizeof b, KF[kf_do_knob(i)].nome);
            if (i < 3u)
                ri_junta(b, sizeof b, " ");
        }
        tl_alto(b, 121, 116, T_B, 1);
    } else
        ri_a(RI_MENU_PT[sel][2], RI_XY(121, 116, T_B, 1));
    n = MS_FIRST[sec + 1u] - MS_FIRST[sec];
    x = 120 - (int32_t)n * 7;
    for (i = 0; i < n; i++)                                       /* PRESETS anda nos ajustes */
        tl_r(x + (int32_t)i * 14, 102, 10, MS_FIRST[sec] + i == sel ? 4 : 2, MS_FIRST[sec] + i == sel ? T_A : T_B);
    tl_r(0, 176, 240, 1, T_B);
    for (i = mi_row(sel) / 4u * 4u, k = 0; i < n && k < 4u; i++, k++) {   /* os quatro knobs lado a lado (só aqui) */
        uint32_t it = MS_FIRST[sec] + i, t, j;
        const char *v = ri_menu_valor(it, &q, &t);
        x = (int32_t)k * 60;
        if (it == sel)
            tl_r(x, 177, 60, 63, T_A);
        else if (k)
            tl_r(x, 184, 1, 50, T_CZ);
        tl_alto(RI_MENU_PT[it][1], x + 31, 184, T_B, 1);
        tl_alto(v, x + 31, 207, T_B, 1);
        for (j = 0; j < t; j++)                                   /* um ponto por escolha */
            tl_r(x + 30 - (int32_t)t * 5 / 2 + (int32_t)j * 5, j == q ? 227 : 229, 3, j == q ? 6 : 2, T_B);
    }
    ri_menu_valor(sel, &q, &n);
    if (sel == MI_RATE && usb_rate != usb_rate_now())
        ri_g("DESLIGUE E LIGUE", RI_XY(121, 136, T_B, 1));
    else if (sel == MI_CPU1 && !mi_cpu1_have())
        ri_g("NÃO ESTÁ LIGADO AGORA", RI_XY(121, 136, T_B, 1));
    ri_g(n ? "OCT+ TROCA" : "OCT+ ABRE", RI_XY(4, 158, T_B, 0));
    ri_g(NO_SMK("SELECT ANDA", "K5 ANDA"), RI_XY(121, 158, T_B, 1));
    ri_g("OCT- FECHA", RI_XY(236, 158, T_B, 2));
    return 1;
}
