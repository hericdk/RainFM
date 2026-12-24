/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: as telas com jeito próprio: a principal, tocar e gravar, a lista de sons, os desenhos que dançam.
 * estudio_draw() escolhe a tela e devolve 1 quando desenhou (a ordem é a de ui_draw). */

/* o guarda-chuva azul: cúpula de largura w com a base em y, quatro gomos, varetas e cabo */
UI_SMALL static void es_guarda(int32_t cx, int32_t y, int32_t w, int32_t h, int32_t cabo)
{
    int32_t j, k, g = w / 4, hs = g * 3 / 10;
    for (j = 0; j <= h; j++) {
        int32_t m = tl_meia(w / 2, h, j), v = tl_meia(w / 4, h, j), b = tl_meia(g / 2, hs, j);
        tl_hd(cx - m, cx + m + 1, y - j, T_A, 16);
        tl_p(cx - v, y - j, T_B);
        tl_p(cx, y - j, T_B);
        tl_p(cx + v, y - j, T_B);
        for (k = -3; b >= 0 && k <= 3; k += 2)          /* o recorte de baixo de cada gomo */
            tl_hd(cx + k * g / 2 - b, cx + k * g / 2 + b + 1, y - j, T_P, 16);
    }
    tl_r(cx, y - h - 4, 1, 5, T_B);
    tl_r(cx, y - 2, 2, cabo, T_B);
    tl_r(cx - 5, y + cabo - 3, 6, 2, T_B);
    tl_r(cx - 6, y + cabo - 6, 2, 4, T_B);
}
UI_SMALL static void es_lista(uint32_t k, const char *nome, const char *v, uint32_t n, uint32_t qual)   /* rodapé: um de n nomes */
{
    rod_texto(k, nome, v);
    rod[k].n = (uint8_t)n;
    rod[k].k = (uint8_t)qual;
}

/* ---------------------------------------------------------------- avisos das telas de HOME --- */
static uint8_t h2_sel;                                  /* (etapa 8) SEL seguro na HOME 2, nas faixas 1 a 3: a tela fica, com GRUPO e MOTOR na legenda (ui_input.c) */
static uint8_t h2_gira;                                 /* (0.5) PRESETS ou ALGORITHM girou: a HOME 2 sobe a legenda dos knobs, como com eles */
UI_SMALL static void es_oitava(int32_t x, int32_t y, int32_t o)          /* OCT+1 (0.5: como os botões, nunca OIT), com a direita em x; no meio, nada */
{
    char b[8] = "OCT+0";
    if (!o)
        return;
    b[3] = o < 0 ? '-' : '+';
    b[4] = (char)('0' + tl_abs(o));
    tl_r(x - 37, y - 2, 39, 11, T_P);
    tl_g(b, x, y, T_B, 1, 2);
}
UI_SMALL static void es_estrela(int32_t x, int32_t y, uint32_t c)        /* o favorito: 7 x 7, o meio em x, y */
{
    static const uint8_t E[7] = {0x08, 0x08, 0x7F, 0x3E, 0x1C, 0x36, 0x22};
    uint32_t i;
    for (i = 0; i < 49u; i++)
        if (E[i / 7u] >> i % 7u & 1u)
            tl_p(x - 3 + (int32_t)(i % 7u), y - 3 + (int32_t)(i / 7u), c);
}
/* 0.5: o nome da nota que a última tecla fez soar, com a oitava (DÓ 4, FÁ# 3): branca com a tecla apertada, cinza depois. al como tl_g */
UI_SMALL static void es_nota(int32_t x, int32_t y, int32_t al)
{
    char b[8];
    if (!tecla_nota || is_drum(TSEL))
        return;
    str_cpy(b, N_NOTE[tecla_nota % 12u], 5);
    str_cpy(b + str_len(b), " ", 2);
    fmt_int(b + str_len(b), tecla_nota / 12 - 1);
    tl_g(b, x, y, fm1_in.notes ? T_B : T_CZ, 1, al);
}
/* a janela lateral (0.5: uma só, em toda tela). ALGORITHM trocou de faixa ou de mão: o nome da faixa; PRESETS trocou o som fora das HOMES:
 * o nome do som (trk_aviso 2). Entra e sai pela esquerda; fora das HOMES (fora = 1), a da mão direita entra pela direita */
#define AV_MS 1500u
UI_SMALL static void es_aviso(int32_t y, int fora)
{
    uint32_t d = ce.t - trk_t;
    char nm[14];
    const char *s = PT_FAIXA[song.sel % NTRK];
    int32_t w, x;
    if (!trk_aviso)
        return;
    if (d >= AV_MS) {
        trk_aviso = 0;
        return;
    }
    if (trk_aviso == 2u) {
        som_nome((uint32_t)(TSOM - trk), nm);
        s = nm;
    }
    w = tl_larg(s, 2) + 16;
    if (split_vale && w < 104)
        w = 104;                                                                  /* (cabe MÃO ESQUERDA) */
    x = rod_ex((int32_t)(d < AV_MS / 2u ? d : AV_MS - d)) * w / 256 - w;          /* (256 ms para entrar, 256 para sair) */
    if (fora && split_vale && mao_lado)
        x = 240 - w - x;
    tl_r(x, y, w, split_vale ? 37 : 24, T_A);
    tl_g(s, x + 8, y + 5, T_B, 2, 0);
    if (split_vale)
        tl_g(mao_lado ? "MÃO DIREITA" : "MÃO ESQUERDA", x + 8, y + 25, T_B, 1, 0);
}
/* a faixa baixa que sobe quando um knob gira: os quatro nomes e valores (rod[]), o da vez em azul. y: o topo dela, 36 de altura */
UI_SMALL static void es_quatro(int32_t y, uint32_t n)   /* n colunas: 4, ou 2 com SEL seguro */
{
    uint32_t k;
    int32_t w = 240 / (int32_t)n;
    tl_r(0, y, 240, 36, T_P);
    tl_r(0, y, 240, 1, T_CZ);
    for (k = 0; k < n; k++) {
        int32_t x = (int32_t)k * w;
        if ((int32_t)k == ce.mexe)
            tl_r(x, y, w, 36, T_A);
        tl_g(rod[k].nome, x + w / 2 + 1, y + 5, T_B, 1, 1);
        tl_alto(rod[k].v, x + w / 2 + 1, y + 17, T_B, 1);
    }
}

/* ---------------------------------------------------------------- as notas de uma faixa, de verdade --- */
/* os passos de..de+n-1 na caixa: x0, pw = largura do passo em 1/16 de ponto, de yt até yb, traço de altura ep. O tempo
 * empurrado (micro) e o swing andam para o lado, como no som */
UI_SMALL static void es_notas(const track_t *t, uint32_t de, uint32_t n, int32_t x0, int32_t pw, int32_t yt, int32_t yb,
                              int32_t ep, int32_t mexe, uint32_t c)
{
    uint32_t i, k, passa, bat = (uint32_t)is_drum(t);
    int32_t lo = 999, hi = -1, sw = clamp(song.g[G_SWING] + t->p[P_SSWING], 0, 100);
    for (passa = 0; passa < 2u; passa++)                /* primeiro a mais grave e a mais aguda; depois desenha */
        for (i = de; i < de + n && i < NSTEP; i++) {
            const step_t *st = &t->step[i];
            uint32_t m = 0, nn, a = i, dura = 1;
            int32_t x, w;
            if (bat)
                m = dstep_mask(&t->dstep[i]);
            else {
                while (i == de && a && t->step[a].time == ST_TIE)       /* a nota vem da página de antes */
                    a--;
                st = &t->step[a];
                if (!step_on(st))
                    continue;
                dura = note_len(t, a);
                dura = a + dura > i ? a + dura - i : 1u;
                dura = dura > de + n - i ? de + n - i : dura;
            }
            nn = bat ? DRUM_LANES : st->n > 4u ? 4u : st->n;
            x = x0 + ((int32_t)(i - de) * pw + (mexe ? ((i & 1u ? sw * pw / 200 : 0) + t->micro[i] * pw / 64) : 0)) / 16;
            w = (int32_t)dura * pw / 16 - 2;
            for (k = 0; k < nn; k++) {
                int32_t v = bat ? (int32_t)k : st->note[k], vao;
                if (bat && !((m >> k) & 1u))
                    continue;
                if (!passa) {
                    lo = v < lo ? v : lo;
                    hi = v > hi ? v : hi;
                    continue;
                }
                vao = hi - lo > (bat ? 5 : 9) ? hi - lo : bat ? 5 : 9;
                tl_r(x, yb - ep - ((v - lo) * 2 + vao - (hi - lo)) * (yb - yt - ep) / (vao * 2), w < 2 ? 2 : w, ep, c);
            }
        }
}

/* ---------------------------------------------------------------- 1 a 4: a principal --- */
UI_SMALL static void es_toca(int32_t x, int32_t y)               /* o estado: triângulo tocando, bola gravando, quadrado parado */
{
    int32_t j;
    if (song.playing && song.rec) {
        if ((ce.t / 250u) & 1u)
            tl_disco(x + 4, y + 4, 4, T_A);
        else
            tl_aro(x + 4, y + 4, 4, T_A);
    } else if (song.playing) {
        for (j = 0; j < 5; j++)
            tl_r(x, y + j, 2 * j + 1, 9 - 2 * j, T_A);
    } else
        tl_r(x, y + 1, 7, 7, T_B);
}
/* (0.5, etapa 2b) o alto-falante pequeno, 10 x 7: soando, com a onda; calada, riscado com um X */
UI_SMALL static void es_falante(int32_t x, int32_t y, int mudo)
{
    static const uint16_t F[2][4] = {{0x008, 0x02C, 0x04F, 0x04F}, {0x008, 0x22C, 0x14F, 0x08F}};
    int32_t i, j;
    for (j = 0; j < 7; j++)
        for (i = 0; i < 10; i++)
            if (F[mudo][j < 4 ? j : 6 - j] >> i & 1u)
                tl_p(x + i, y + j, T_B);
}
UI_SMALL static void es_faixa(uint32_t i, int32_t y, int32_t h, int32_t aperto)
{
    const track_t *t = &trk[i];
    char nm[14], b[12];
    uint32_t e = i == song.sel, len = (uint32_t)clamp(t->p[P_SLEN], 1, 64), pos = t->seq_idx % len, n, de;
    int32_t vol = (int32_t)trk_level(i), calada = trk_silent(t) || !vol, x0 = e ? 8 : 96, pw = e ? 227 : 144, yt, yb;
    uint32_t c = calada && !e ? T_CZ : T_B;
    de = song.playing ? pos / 16u * 16u : 0u;
    n = len - de > 16u ? 16u : len - de;
    som_nome(split_on && mao_lado && i == mao_trk ? TRK_MAO : i, nm);   /* (a faixa dividida: o som do lado azul) */
    nm[12] = 0;
    if (e) {
        uint32_t g = som_grupo(i);
        int32_t k = aperto > 128 ? 2 : 4, yn = y + 19 - 5 * aperto / 256, x = 222;
        tl_r(0, y, 240, h, T_A);
        if (split_on && i == mao_trk) {                 /* (a faixa dividida: no lugar do grupo, o som do outro lado, em cinza) */
            char o[14];
            som_nome(mao_lado ? i : TRK_MAO, o);
            o[11] = 0;
            tl_g(o, 6, y + 7 - 3 * aperto / 256, T_CZ, 1, 0);
        } else
            tl_g(i == TRK_DRUM ? "BATERIA" : g < BK_N ? PT_GRUPO[g] : "MEUS SONS", 6, y + 7 - 3 * aperto / 256, T_B, 1, 0);
        fmt_int(b, vol * 100 / 127);
        if (calada)
            str_cpy(b, "MUDO", sizeof b);
        es_falante(226, y + 7 - 3 * aperto / 256, calada);   /* (à direita do número ou do MUDO) */
        tl_g(b, x, y + 7 - 3 * aperto / 256, T_B, 1, 2);
        x -= tl_larg(b, 1) + 5;
        if (!calada) {                                  /* o volume: régua e número */
            tl_r(x - 40, y + 10 - 3 * aperto / 256, 40, 1, T_B);
            tl_r(x - 40, y + 8 - 3 * aperto / 256, vol * 40 / 127, 5, T_B);
            x -= 46;
        }
        if ((song.solo >> i) & 1u)
            tl_g("SOLO", x, y + 7 - 3 * aperto / 256, T_B, 1, 2);
        if (split_on && i == mao_trk)
            mao_mini(100, y + 4 - 3 * aperto / 256, T_A, T_B);
        while (k > 2 && tl_larg(nm, k) > 230)
            k--;
        tl_g(nm, 6, yn + (aperto > 128 ? 0 : 14 - 7 * k / 2), T_B, k, 0);
        if (fav_has(fav_key()) && i != TRK_DRUM)          /* (0.4: o favorito, a estrela junto do nome) */
            es_estrela(12 + tl_larg(nm, k), yn + 3, T_B);
        yt = y + 53 - 22 * aperto / 256;
        yb = y + h - 4;
    } else {
        tl_alto(nm, 6, y + (h - 20) / 2, c, 0);
        yt = y + 4;
        yb = y + h - 5;
        if (calada) {
            if (h > 30)
                tl_g("MUDO", 6, yb - 5, T_B, 1, 0), es_falante(36, yb - 5, 1);
        } else {
            tl_r(6, yb + 1, 83, 1, T_CZ);
            tl_r(6, yb, vol * 83 / 127, 2, T_B);
        }
        if (i < 3u && i + 1u != song.sel)
            tl_r(0, y + h - 1, 240, 1, T_CZ);
    }
    if (song.playing)                                   /* onde está tocando */
        tl_rd(x0 + (int32_t)(pos - de) * pw / 16 - 1, yt - 1, pw / 16, yb - yt + 2, e ? T_B : T_CZ, e ? 5 : 8);
    if (n < 16u)                                        /* a faixa acaba antes dos 16 */
        tl_rd(x0 + (int32_t)n * pw / 16, yt, 1, yb - yt, e ? T_B : T_CZ, 8);
    es_notas(t, de, n, x0, pw, yt, yb, e ? (aperto > 128 ? 2 : 4) : is_drum(t) ? 2 : 3, 1, c);
}
/* TOCAR fora do neutro: uma tira azul em cima das faixas diz o que a tecla está fazendo a mais */
UI_SMALL __attribute__((noinline)) static void es_toc(int32_t c, int32_t y)      /* 0, 29 na HOME 1; na HOME 2, entre o lugar na lista e o motor, sem a conta dos FX */
{
    char s[40], v[14];
    const char *un;
    uint32_t k, bat = (uint32_t)is_drum(TSEL);
    s[0] = 0;
    for (k = 0; k < TOC_N; k++) {
        int32_t x = toc[k];
        if (x == TOCD[k].def || k == TOC_VOL || (k == TOC_DOBRA ? !bat : bat && (k == TOC_ACORDE || k == TOC_SOBE)) || ((k == TOC_ACORDE || k == TOC_DED) && !toc_acorde(TSEL)))
            continue;
        param_format(&TOCD[k], x, v, &un);
        if (s[0])
            ri_junta(s, sizeof s, "  ");
        ri_junta(s, sizeof s, pt_valor(v));
    }
    if (toc[TOC_VOL] != TOCD[TOC_VOL].def) {
        ri_junta(s, sizeof s, s[0] ? "  VOL " : "VOL ");
        fmt_int(v, toc[TOC_VOL]);
        ri_junta(s, sizeof s, v);
    }
    if (mao_aqui() && maos_modo != 1)                   /* (0.5, etapa 2b) MÃOS: o teclado inteiro com um som só */
        ri_junta(s, sizeof s, maos_modo ? s[0] ? "  MÃO DIREITA" : "MÃO DIREITA" : s[0] ? "  MÃO ESQUERDA" : "MÃO ESQUERDA");
    if (s[0]) {
        tl_r(c, y, tl_larg(s, 1) + 12, 10, T_A);
        tl_g(s, c + 6, y + 2, T_B, 1, 0);
    }
    if (!c && (k = fx_conta()) != 0) {                        /* chuvaFM 0.4: à direita, quantos efeitos a faixa tem ligados */
        fmt_int(s, (int32_t)k);
        str_cpy(s + str_len(s), " FX", 4);
        tl_r(192 - tl_larg(s, 1), 29, tl_larg(s, 1) + 8, 10, T_B);   /* (branca: azul só no que está sendo mexido) */
        tl_g(s, 197, 31, T_P, 1, 2);       /* (antes da roda dos passos) */
    }
}
/* escolher os quatro knobs do PERSONALIZADO (ui_input.c kp_input) */
UI_SMALL static int es_meus_knobs(void)
{
    static const char *const K[4] = {NO_SMK("KNOB1", "K1"), NO_SMK("KNOB2", "K2"), NO_SMK("KNOB3", "K3"), NO_SMK("KNOB4", "K4")};
    uint32_t k, v = ce.mexe >= 0 ? (uint32_t)ce.mexe : rd.ult[NPAGES + 18u] & 3u, f = knob_meu[v] % KF_N;
    for (k = 0; k < 4u; k++)
        rod_num(k, K[k], (int32_t)(knob_meu[k] % KF_N), 0, KF_N - 1), str_cpy(rod[k].v, KF[knob_meu[k] % KF_N].nome, sizeof rod[k].v);
    tl_alto(NO_SMK("OS SEUS KNOBS DA HOME", "OS SEUS KNOBS K1 A K4"), 121, 6, T_B, 1);
    tl_g(KF[f].nome, 121, 62, T_B, str_len(KF[f].nome) > 8u ? 3 : 4, 1);
    tl_alto(KF[f].diz, 121, 102, T_B, 1);
    tl_g("GIRE UM KNOB: MUDA A FUNÇÃO", 121, 136, T_B, 1, 1);
    tl_g(NO_SMK("HOME GUARDA E SAI", "PATCH GUARDA E SAI"), 121, 150, T_B, 1, 1);
    rodape(NPAGES + 18u);
    return 1;
}
UI_SMALL static void eh_mostra(uint32_t k, int32_t v)
{
    char b[14];
    str_cpy(b, !v ? "NORMAL" : v < 0 ? "ABAFA " : v > 200 ? "HP " : "SALA ", sizeof b);
    if (v)
        fmt_int(b + str_len(b), v < 0 ? -v * 100 / 64 : v > 200 ? (v - 200) * 100 / 63 : v * 100 / 127);
    rod_num(k, "EFEITO", v < 0 ? v * 2 : v > 200 ? 0 : v, -127, 127);
    str_cpy(rod[k].v, b, sizeof rod[k].v);
}
/* os quatro knobs das HOMES 1 e 2 em rod[] */
UI_SMALL __attribute__((noinline)) static void es_knobs(void)
{
    uint32_t i;
    int16_t *vp;
    for (i = 0; i < 4u; i++) {                      /* (o conjunto escolhido no menu: ui.c KF) */
        uint32_t f;
        const param_desc_t *d = home_param(i, &vp, &f);
        if (f == KF_VOLUME || f == KF_VBAT)
            rod_num(i, KF[f].nome, *vp * 100 / 127, 0, 100);
        else if (f == KF_MAOS) {                    /* (0.5, etapa 2b) sem divisão aqui, o knob diz onde ligar (só quando é o grande: ao lado não cabe) */
            if (mao_aqui())
                rod_texto(i, KF[f].nome, N_MAOS[maos_modo % 3]), rod[i].n = 3, rod[i].k = (uint8_t)maos_modo;
            else
                rod_texto(i, KF[f].nome, (ce.mexe >= 0 ? (uint32_t)ce.mexe : rd.vez) != i ? "-" : split_on ? "OUTRA FAIXA" : NO_SMK("DIVIDA EM GLO 3", "DIVIDA EM GLOBE 3"));
        }
        else if (f == KF_EFEITO)
            eh_mostra(i, *vp);
        else if (d)
            rod_param(i, KF[f].nome, d, *vp);
        else
            rod_texto(i, KF[f].nome, "-");
    }
}
UI_SMALL static int es_principal(void)
{
    static int32_t ap;                                  /* 0..256: as faixas apertadas, com o rodapé aberto */
    static uint32_t t_ap;                               /* quando um knob girou (0: já fechou) */
    track_t *t = TSEL;
    char b[12];
    uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, 64), pos = t->seq_idx % len, ag = song.playing ? pos & 15u : 0u, pag, n;
    int32_t w, y = 40, sect = song.playing && live_sec >= 0 ? live_sec : (int32_t)song.g[G_SLOT] - 1;
    if (ce.mexe >= 0)
        t_ap = ce.t;
    if (ce.t - t_ap > 1500u)
        t_ap = 0;
    ap += t_ap ? (256 - ap + 2) / 3 : -(ap + 2) / 3;
    /* em cima: tempo, página, parte, estado, os 16 passos em roda */
    tl_num(song.g[G_BPM], 5, 6, ui.bpm_t ? T_A : T_B, 3, 0);
    fmt_int(b, song.g[G_BPM]);
    w = 10 + tl_larg(b, 3);
    tl_g("BPM", w, 6, T_B, 1, 0);
    pag = song.playing ? pos / 16u : 0u;
    b[0] = (char)('1' + pag), b[1] = '/', b[2] = (char)('1' + (len - 1u) / 16u), b[3] = 0;
    tl_g(b, w, 20, T_B, 1, 0);
    if (arrangement_enabled)
        tl_g("MÚSICA", 112, 6, T_B, 1, 0);
    else {
        tl_g("PARTE", 112, 6, T_B, 1, 0);
        b[0] = (char)('A' + (sect & 3)), b[1] = 0;
        tl_g(b, 154, 6, T_B, 1, 0);
    }
    es_toca(113, 19);
    es_oitava(200, 6, song.octave);
    tl_g(!song.playing ? "PARADO" : song.rec ? "GRAVANDO" : "TOCANDO", 127, 20, T_B, 1, 0);
    es_toc(0, 29);
    n = len - pag * 16u > 16u ? 16u : len - pag * 16u;
    for (i = 0; i < n * 10u; i++) {
        int32_t a = (int32_t)(i * 64u / 10u) - 250, r, ja = song.playing && i / 10u <= ag;
        if (i % 10u < 8u)
            for (r = ja ? 26 : 29; r <= (ja ? 34 : 31); r++)
                tl_p(220 + ((tl_cos(a) * r + 32768) >> 16), 18 + ((tl_sen(a) * r + 32768) >> 16), ja ? T_A : T_CZ);
    }
    tl_num((int32_t)ag + 1, 220, 15, T_B, 1, 1);
    for (i = 0; i < NTRK; i++) {
        int32_t h = i == song.sel ? 92 - 38 * ap / 256 : 36 - 10 * ap / 256;
        es_faixa(i, y, h, ap);
        y += h;
    }
    if (t_ap) {                                         /* 2: os quatro knobs, por cima */
        es_knobs();
        tl_r(0, 172, 240, 68, T_P);
        rodape(NPAGES + 14u);
    }
    return 1;
}

/* ---------------------------------------------------------------- 5: gravar --- */
UI_SMALL static void es_linha4(int32_t y, const char *a, const char *b)
{
    tl_alto(a, 132, y, T_B, 0);
    tl_alto(b, 236, y, T_B, 2);
}
#include "rec_tamanho.c"
UI_SMALL static int es_gravar(void)
{
    uint32_t i, len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, 64), vazio = (uint32_t)project_empty(), livre = vazio && !rec_tempo;
    uint32_t pisca = (ce.t / 250u) & 1u;
    char b[16];
    if (ft_on) {                                        /* a gravação livre corre: as notas que entraram, no tempo em que entraram */
        uint32_t T = ft_t, bpm = 0, comp = ft_fit(T, &bpm), J = T < 1400u ? 1400u : T, n = ft_n > FT_MAX ? FT_MAX : ft_n;
        int32_t lo = 127, hi = 0, vao, xt = 6 + (int32_t)(T * 228u / J);
        for (i = 0; i < n; i++) {
            lo = ft_ev[i].note < lo ? ft_ev[i].note : lo;
            hi = ft_ev[i].note > hi ? ft_ev[i].note : hi;
        }
        vao = hi - lo > 9 ? hi - lo : 9;
        for (i = 0; i < n; i++) {
            uint32_t d = ft_ev[i].d == FT_OPEN ? T - ft_ev[i].t : ft_ev[i].d;
            int32_t w = (int32_t)(d * 228u / J);
            tl_r(6 + (int32_t)(ft_ev[i].t * 228u / J), 134 - (ft_ev[i].note - lo) * 104 / vao, w < 4 ? 4 : w, 5,
                 ft_ev[i].d == FT_OPEN ? T_A : T_B);
        }
        tl_rd(6, 150, 228, 1, T_CZ, 8);
        tl_r(xt, 18, 2, 136, T_A);
        tl_alto("GRAVANDO", 6, 164, T_B, 0);
        if (pisca)
            tl_disco(74, 171, 4, T_A);
        else
            tl_aro(74, 171, 4, T_A);
        fmt_int(b, (int32_t)(T * CTL / FS));
        tl_g(b, 6, 197, T_B, 5, 0);
        tl_g("S", 10 + tl_larg(b, 5), 225, T_B, 1, 0);
        es_linha4(164, "VIRA", comp ? rc_comp(b, comp * 16u) : "-");
        if (comp)
            fmt_int(b, (int32_t)bpm);
        es_linha4(183, "BPM", comp ? b : "-");
        es_linha4(202, "REC", "FECHA");
        es_linha4(221, "PLAY", "FECHA");
        return 1;
    }
    if (ci_on) {                                        /* a contagem: 4 3 2 1 */
        tl_num(4 - (int32_t)(ci_beat > 3u ? 3u : ci_beat), 120, 24, T_B, 18, 1);
        for (i = 0; i < 4u; i++)
            tl_r(60 + (int32_t)i * 32, 168, 24, 4, i == ci_beat ? T_A : i < ci_beat ? T_B : T_CZ);
        tl_alto("CONTANDO", 6, 221, T_B, 0);
        es_linha4(221, "REC", "PARA");
        return 1;
    }
    {                                                   /* armado: o que já existe na faixa, e como vai gravar */
        const char *dica = livre ? "TOQUE: O TEMPO SEGUE VOCÊ" : rec_count ? "PLAY: 4 CLIQUES E GRAVA" : "TOQUE UMA NOTA E COMEÇA";
        rc_desenha(len, livre);
        tl_r(0, 153, 240, 12, T_P);
        tl_g(dica, 121, 156, T_B, 1, 1);
        rod_zera();
        rc_knobs(b, len, vazio, livre);
        if (!livre)
            es_lista(2, "INÍCIO", rec_count ? "CONTA" : "NOTA", 2, rec_count != 0);
        es_lista(3, "GRAVA", rec_quant_off ? "SOLTO" : "NO TEMPO", 2, !rec_quant_off);
        rodape(NPAGES + 15u);
    }
    return 1;
}

/* ---------------------------------------------------------------- 9: a lista de sons --- */
/* a flor: o som em roda. Tocando, cada pétala é um ciclo da onda que está saindo, e o volume faz crescer; calada, a forma vem
 * dos oito ajustes do som. O motor dá o número de pétalas */
static int16_t es_ciclo[64];                            /* um ciclo, -256..256 */
static const uint16_t ES_PER[12] = {43187, 40763, 38475, 36316, 34277, 32354, 30538, 28824, 27206, 25679, 24238, 22877};
                                                        /* o tamanho de um ciclo das notas 0 a 11 a 22050 Hz, em 1/16 de amostra */
UI_SMALL __attribute__((noinline)) static void es_onda(void)                /* o ciclo de agora em es_ciclo */
{
    const track_t *t = TSEL;
    const voice_t *v = &t->v[0];
    uint32_t i, j, per, ini = 0;
    int32_t forca = clamp(ce.pico * 3, 0, 256);
    for (i = 1; i < NVOICE; i++)                        /* a voz mais nova diz o tamanho do ciclo */
        if (t->v[i].age >= v->age)
            v = &t->v[i];
    per = ES_PER[v->note % 12u] >> (v->note / 12u);
    per = clamp((int32_t)per, 96, 3600);
    ce_som();
    for (i = 0; i < per / 16u && i < 239u; i++)         /* começa sempre no ponto mais alto: a flor não gira sozinha */
        if (ce.som[i] > ce.som[ini])
            ini = i;
    for (j = 0; j < 64u; j++) {
        int32_t w = 0, s;
        uint32_t q = ini * 16u + j * per / 64u, p = q >> 4;
        while (p > 238u)
            p -= per / 16u ? per / 16u : 1u;
        s = ce.som[p] + (ce.som[p + 1u] - ce.som[p]) * (int32_t)(q & 15u) / 16;
        for (i = 0; i < 8u; i++)                        /* calada: os ajustes E0..E7 pesam oito ondas */
            w += tl_cos((int32_t)(j * 16u * (i + 1u))) * (9 - (int32_t)i) / 640 * (ce_q(track_desc(TSEL, P_E0 + i), t->p[P_E0 + i]) - 64 * (int32_t)(i & 1u)) >> 9;
        s = (s * forca + w * (256 - forca)) >> 8;
        es_ciclo[j] = (int16_t)(es_ciclo[j] + (s - es_ciclo[j]) / 2);
    }
}
/* um anel: raio r, deformado por n ciclos da onda (am pontos), girado de g */
UI_SMALL static void es_anel(int32_t cx, int32_t cy, int32_t r, uint32_t n, int32_t am, int32_t g, uint32_t c, int32_t gr)
{
    uint32_t i;
    int32_t px = 0, py = 0;
    for (i = 0; i <= 128u; i++) {
        uint32_t u = i * n * 32u;                       /* em 1/64 de ponto do ciclo: n ciclos por volta */
        int32_t w0 = es_ciclo[(u >> 6) & 63u], w1 = es_ciclo[((u >> 6) + 1u) & 63u];
        int32_t q = r * 16 + am * (w0 + (w1 - w0) * (int32_t)(u & 63u) / 64) / 16, a = (int32_t)(i * 8u) + g;      /* raio em 1/16 */
        int32_t x = cx + ((tl_cos(a) >> 3) * q >> 16), y = cy + ((tl_sen(a) >> 3) * q >> 16);
        if (i)
            tl_linha(px, py, x, y, gr, c);
        px = x, py = y;
    }
}
/* as teclas, para o desenho nascer delas: a nota mais nova, quanto ela soa, e as frentes de ar que saem do sopro */
static struct {
    uint32_t t;                                         /* a última frente */
    uint32_t id;
    int32_t nota, som;                                  /* som: 0..256, sobe na hora e cai com o som */
    struct { uint32_t t; uint8_t vel; } ar[10];
    uint8_t vez;
} es_tq = {.nota = 36};
UI_SMALL __attribute__((noinline)) static void es_toques(void)
{
    const track_t *t = TSOM;                    /* (0.4: na faixa dividida, o lado azul) */
    const voice_t *v = 0;
    uint32_t i, nova;
    for (i = 0; i < NVOICE; i++) {
        const voice_t *w = &t->v[i];
        if (w->active && (!v || w->age > v->age))
            v = w;
    }
    es_tq.som -= es_tq.som / 6 + (es_tq.som != 0);
    if (!v)
        return;
    es_tq.nota = v->note;
    i = (uint32_t)(v->env_out >> 7) * (90u + v->vel) >> 7;        /* (o envelope e a força: o som baixo também aparece) */
    es_tq.som = (int32_t)i > es_tq.som ? (int32_t)(i > 256u ? 256u : i) : es_tq.som;
    nova = v->age + 1u != es_tq.id;
    es_tq.id = v->age + 1u;
    if (nova || (v->gate && ce.t - es_tq.t > (uint32_t)clamp(560 - v->note * 5, 130, 420))) {
        es_tq.t = ce.t;
        es_tq.ar[es_tq.vez % 10u].t = ce.t;
        es_tq.ar[es_tq.vez++ % 10u].vel = v->vel;
    }
}
/* o desenho dos grupos BAIXO, TECLADO, SOLO e SOPRO (BK_*), com a onda que sai agora; cy: o meio dele. Os outros: es_home2 H2_VIS */
UI_SMALL __attribute__((noinline)) static void es_grupo(uint32_t g, int32_t cy)
{
    const track_t *t = TSOM;
    int32_t i, j, x, y, ya = 0, f = ce.pico;
    es_onda();
    es_toques();
#define ES_W(k) es_ciclo[(uint32_t)(k) & 63u]
    switch (g) {
    case BK_BASS: {                                     /* o alto-falante: cada nota treme o cone, e a onda do som dá uma volta só entre ele e a */
        int32_t n = es_tq.nota, v = es_tq.som, am = v / 36;             /* borda (0.5, etapa 9a): poucas dobras no grave, muitas no agudo */
#if D12_BAIXO
        (void)n, (void)v, (void)am;
        d12_baixo(cy);
#else
        tl_aro2(120, cy, 72, 72, 3, T_B, 16);
        es_anel(120, cy, 46 + mt_s((int32_t)(ce.t * 5u), am), (uint32_t)clamp(2 + (n - 24) / 6, 2, 14), am, 0, T_B, 2);
        tl_disco(120, cy, 10 + v / 32 + (mt.e[mt.k1] * 10 >> 8), T_A);     /* (o cone cresce com o KNOB 1 da VCO) */
#endif
        break;
    }
    case BK_KEYS: {                                     /* o teclado, e a onda sai da tecla */
        uint32_t m = 0, k;
        for (k = 0; k < NVOICE; k++)
            if (t->v[k].active && t->v[k].gate)
                m |= 1u << (t->v[k].note % 24u);
        for (x = 0; x < 240; x++) {
            y = cy - 34 - ES_W(x / 2) * 24 / 256;
            tl_r(x, x && ya < y ? ya : y, 1, (x ? tl_abs(y - ya) : 0) + 2, T_B);
            ya = y;
        }
        for (i = 0, x = 8; i < 24; i++)
            if (!(0x54A54Au >> i & 1u)) {
                j = m >> i & 1u;
                tl_r(x, cy + 4, 15, 66 + j * 4, j ? T_A : T_B);
                x += 16;
            }
        for (i = 0, x = 8; i < 24; i++) {
            if (0x54A54Au >> i & 1u)
                tl_r(x - 6, cy + 4, 11, 40, T_P), tl_r(x - 4, cy + 4, 7, 37, m >> i & 1u ? T_A : T_P);
            else
                x += 16;
        }
        break;
    }
    case BK_LEAD:                                       /* a onda do som, uma linha só (0.5, etapa 9a) */
        for (x = 0; x < 240; x++) {
            y = cy - ES_W(x * 2 / 3) * 44 / 256;
#if D12_ONDA
            mt.y[0][x] = (uint8_t)y;
            tl_r(x, x && ya < y ? ya : y, 1, (x ? tl_abs(y - ya) : 0) + 3, T_A);
#else
            tl_r(x, x && ya < y ? ya : y, 1, (x ? tl_abs(y - ya) : 0) + 5, T_A);
#endif
            ya = y;
        }
#if D12_ONDA
        d12_curva(mt.y[0], 3);
#endif
        break;
    case BK_WIND:                                       /* a campana, e o ar que sai dela */
        for (x = 0; x < 130; x++) {
            y = 5 + x * x / 900 + (x > 100 ? (x - 100) * (x - 100) / 24 : 0);
            tl_rd(x, cy - y, 1, y * 2, T_B, 4 + x / 12);
            tl_r(x, cy - y - 2, 1, 3, T_B), tl_r(x, cy + y, 1, 3, T_B);
        }
        tl_elipse(130, cy, 11, 57, T_P, 16);
        tl_aro2(130, cy, 12, 58, 3, T_B, 16);
        for (i = 0; i < (int32_t)NELEM(es_tq.ar); i++) {          /* cada tecla sopra: frentes que saem da campana e andam até a borda */
            int32_t d = (int32_t)(ce.t - es_tq.ar[i].t) / 9, r = 22 + d * 4 / 9;          /* mais fortes, mais grossas; o agudo, mais juntas */
            if (!es_tq.ar[i].vel || d > 108)
                continue;
            for (j = -r; j <= r; j++)
                tl_r(142 + d - j * j / (60 + d) + ES_W(j) * (2 + f / 24) / 256, cy + j, 1 + es_tq.ar[i].vel / 40, 1,
                     es_tq.ar[i].t == es_tq.t ? T_A : T_B);
        }
        break;
    }
#undef ES_W
}

/* ---------------------------------------------------------------- 7: os desenhos que dançam (dados: ui_vis.c) --- */
UI_SMALL static void vi_globo(int32_t h2)
{
    int32_t k, i, R = h2 ? 45 + (vs.vol * 6 >> 8) : 62 + (vs.vol * 10 >> 8), cy = h2 ? 98 : 120, bi = h2 ? 5 : 9, giro = (int32_t)(ce.t * 114u / 1000u), px = 0, py = 0;
    for (k = 0; k < 19; k++) {
        int32_t la = (k - 9) * 105 / 4, cl = tl_cos(la) >> 5, sl = tl_sen(la) >> 5, e = vis_e[k * 47 / 18];
#if D12_GLOBO
        uint32_t c = T_B;
        e += d12_anel(k) * 3;                            /* o anel da nota incha com ela */
#else
        uint32_t c = k == vs.forte * 18 / 47 ? T_A : T_B;
#endif
        for (i = 0; i <= 64; i++) {
            int32_t lo = i * 16, r = R * 16 + (R * e * bi / 256) * (11 + (21 * tl_abs(tl_sen(lo * 3 + k * 114)) >> 15)) / 32;   /* 1/16 */
            int32_t h = r * cl >> 10, x = h * (tl_cos(lo + giro) >> 5) >> 10, z = h * (tl_sen(lo + giro) >> 5) >> 10, y = r * sl >> 10;
            int32_t sx = 120 + (x >> 4), sy = cy - ((y * 234 - z * 104) >> 12), fundo = z * 234 + y * 104;
            if (fundo > -16384) {
#if D12_GLOBO
                if (i)
                    tl_linha(px, py, sx, sy, d12_ras(lo * 2, k, 19), c);
#else
                if (i)
                    tl_linha(px, py, sx, sy, 1, c);
#endif
            } else if (i % 3 == 0)
                tl_p(sx, sy, T_B);
            px = sx, py = sy;
        }
    }
}
/* ---- as chuvas seguem as NOTAS, nunca o volume (0.5, etapa 3b). Cada nota que começa solta pingos na coluna da altura dela (grave à
 * esquerda, agudo à direita); segurada, continua pingando de leve. Serve à CHUVA POR NOTA, à CHUVA 3D e à cena do LO-FI (criador):
 *   pn_le(todas)            uma vez por quadro: anota as notas novas, do som mostrado (0) ou das três faixas e da mão direita (1)
 *   pn_x(nota)              a coluna da nota
 *   pn_cai(y0, chao, comp)  desenha os pingos das notas, de y0 ao chão, com o risco de comp pontos (LO-FI: da base das nuvens, 107, 7) */
#define PN_QTD 24u
#define PN_CAI 620                                      /* ms do alto até o chão */
#define PN_RESP 220                                     /* ms do respingo */
static struct { uint32_t t; uint8_t nota, leve; } pn[PN_QTD];
static struct { uint32_t id[NSOM][NVOICE], tique, bumbo; uint8_t vez; } pv;
UI_SMALL __attribute__((noinline)) static void pn_le(int todas)
{
    uint32_t s, i, k, leve = ce.t / 280u != pv.tique;
    int32_t nota;
    pv.tique = ce.t / 280u;
    if (vis_kick_hit)
        vis_kick_hit = 0, pv.bumbo = ce.t;
    for (s = 0; s < NSOM; s++)
        for (i = 0; i < NVOICE; i++) {
            const track_t *t = som_de(s);
            const voice_t *v = &t->v[i];
            uint32_t nova = pv.id[s][i] != v->age + 1u;
            if (!v->active || v->stage == 4u || (!todas && t != TSOM))
                continue;
            pv.id[s][i] = v->age + 1u;
            if (!nova && !(leve && v->gate))
                continue;
            nota = v->note;
            if (t == TSOM)                              /* a faixa escolhida: o lugar é o da tecla, com qualquer OCT ou SUBIR; fora do teclado, uma oitava para dentro */
                for (nota -= 12 * song.octave + t->p[P_TRANS]; nota < 53 || nota > 79;)
                    nota += nota < 53 ? 12 : -12;
            for (k = 0; k < PN_QTD && (pn[k].t != ce.t || pn[k].nota != nota); k++) {}       /* (a mesma nota em várias vozes: uma só) */
            if (k < PN_QTD)
                continue;
            k = pv.vez++ % PN_QTD;
            pn[k].t = ce.t, pn[k].nota = (uint8_t)nota, pn[k].leve = (uint8_t)!nova;
        }
}
/* 53 a 79, as 27 teclas do FM-1, vão de 28 a 210, 7 pontos por meio tom: cada nota de um acorde tem o seu lugar (até a etapa 13 eram 4 pontos
 * por meio tom, com os pingos espalhados em 26: o acorde virava uma chuva só). O que passa disso fica nas beiras, na ordem */
static int32_t pn_x(int32_t nota) { return nota < 53 ? clamp(nota - 25, 2, 28) : nota > 79 ? clamp(nota + 131, 210, 230) : (nota - 49) * 7; }
UI_SMALL __attribute__((noinline)) static void pn_cai(int32_t y0, int32_t chao, int32_t comp)
{
    uint32_t k;
    int32_t j;
    for (k = 0; k < PN_QTD; k++)
        for (j = 0; j < (pn[k].leve ? 1 : 5) && pn[k].nota; j++) {
            int32_t f = (int32_t)(ce.t - pn[k].t) - j * 40, x = pn_x(pn[k].nota) + (pn[k].leve ? 3 : j * 5 & 7);
            int32_t y, u, h = pn[k].leve ? comp > 7 ? 9 : 4 : comp;
            uint32_t cor = j || comp < 8 ? T_B : T_A;          /* (no LO-FI, tudo branco) */
            if (f < 0 || f >= PN_CAI + PN_RESP)
                continue;
            u = (f - PN_CAI) * 12 / PN_RESP;
            if (f < PN_CAI) {
                y = y0 + f * (chao - y0) / PN_CAI;
                h = h > y - y0 ? y - y0 : h;
                tl_r(x, y - h, 1, h + 1, cor);
                if (h > 7)                              /* a cabeça da gota comprida */
                    tl_r(x - 1, y - 2, 3, 3, cor);
            } else
                for (y = -1; y < 2; y += 2)
                    tl_r(x + y * (u / 2 + 1), chao - 1 - u * (12 - u) / 6, 1, 1 + (comp > 7), T_B);
        }
}
/* uma gota da CHUVA 3D: y (o pé dela) ou, já no chão, u = 0..256 do respingo, que sobe a pontos */
UI_SMALL __attribute__((noinline)) static void vi_gota(int32_t x, int32_t y, int32_t h, int32_t chao, int32_t u, int32_t a, int32_t g, uint32_t c)
{
    int32_t j;
    if (y < chao)
        tl_r(x, y - h, g, h, c);
    else
        for (j = -2; j <= 2; j++)
            if (j)
                tl_r(x + j * a * u / 512, chao - (a * 4 * (u * (256 - u) >> 8) >> 8) * (j & 1 ? 5 : 4) / 5, 1, g, c);
}
UI_SMALL static void vi_chuva_3d(int32_t h2)
{
    int32_t i, j, n, hz = h2 ? 75 : 92, fu = h2 ? 88 : 138;     /* o horizonte e o fundo do chão */
    int32_t bat = 10 + (h2 || ce.t - pv.bumbo > 350u ? 0 : 34 - (int32_t)(ce.t - pv.bumbo) / 11);       /* o bumbo levanta os respingos */
    for (i = 0; i < 11; i++) {                          /* o chão */
        int32_t z = 256 + i * 141;
        for (n = -9; n <= 9; n++)
            tl_p(120 + (n * 2 + (i & 1)) * 22 * 256 / z, hz + fu * 256 / z, T_B);
    }
    for (i = 0; i < 260 && !h2; i += 4) {               /* a base: chuva fina, sempre a mesma. Na HOME 2 (0.5, etapa 9a), só as notas pingam */
        uint32_t s = tl_sorte((uint32_t)i + 11u);
        int32_t z = 256 + i * 4 + i * i / 260, iz = 65536 / z, chao = hz + (fu * iz >> 8), q = (60 * iz >> 8) + 1;
        int32_t y = (int32_t)(((s >> 9) % 500u + ce.t % 600000u * (uint32_t)(700 * iz >> 8) / 1000u) % (uint32_t)(chao + q));
        vi_gota(120 + ((int32_t)(s & 511u) - 256) * 230 / 256 * (iz + 64) / 256, y, 10 * (iz + 24) >> 8, chao, (y - chao) * 256 / q, bat * iz >> 8, 1, T_B);
    }
    for (i = 0; i < (int32_t)PN_QTD; i++) {             /* as notas: a coluna e a distância pela altura. Grave perto e grande, agudo longe e pequeno; repetida, cai em volta */
        int32_t nota = pn[i].nota, y0, chao, iz, f, x;
        for (j = pn[i].leve ? 1 : 6; j-- > 0 && nota;) {
            uint32_t s = tl_sorte(pn[i].t * 16u + (uint32_t)(nota * 64 + j));
            iz = 292 - (nota - 34) * 4;                 /* (dó 2: 276 .. dó 6: 84) */
            iz = clamp(iz + (((int32_t)(tl_sorte(pn[i].t) & 63u) - 32 + (j ? (int32_t)(s >> 13 & 63u) - 32 : 0)) * iz >> 8), 52, 270);
            chao = hz + (fu * iz >> 8), y0 = h2 ? 30 : (hz * (256 - iz)) >> 9;
            y0 = y0 < 0 ? 0 : y0;
            f = (int32_t)(ce.t - pn[i].t) - (j ? (int32_t)(s & 255u) + 40 : 0);
            x = clamp(120 + (pn_x(nota) - 120) * (iz + 320) / 576 + (j ? ((int32_t)(s >> 8 & 15u) - 7) * iz >> 8 : 0), 8, 230);
            if (f < 0 || f >= PN_CAI + PN_RESP)
                continue;
            if (!j && f >= PN_CAI)                      /* a roda na água, deitada no chão */
                tl_aro2(x, chao, 2 + (f - PN_CAI) * iz / 2200, 1 + (f - PN_CAI) * iz / 6600, 1, T_A, 16);
            vi_gota(x, y0 + f * (chao - y0) / PN_CAI, (pn[i].leve ? 16 : j ? 24 : 40) * iz >> 8, chao, (f - PN_CAI) * 256 / PN_RESP, (bat + 6) * iz >> 8,
                    j || pn[i].leve ? 1 + (iz > 170) : 1 + iz / 80, !j && !pn[i].leve ? T_A : iz < 110 ? T_CZ : T_B);
        }
    }
}
/* os três desenhos. h2: na HOME 2, entre o título e a legenda dos knobs (linhas 32 a 165; na faixa dividida, da 42) */
UI_SMALL __attribute__((noinline)) static void es_danca(uint32_t e, int32_t h2)
{
    if (e == VI_GLOBO) {
        vis_mede();
        vi_globo(h2);
    } else {
        pn_le(!h2);
            vi_chuva_3d(h2);
    }
    if (h2) {                                           /* antes dos textos: o que passar da janela some */
        tl_r(0, 0, 240, split_vale ? 42 : 31, T_P);
        tl_r(0, 166, 240, 74, T_P);
    }
}

/* ---------------------------------------------------------------- os kits: os 16 tambores, como eles são --- */
/* Cada tambor é uma gota: a forma é a família, o tamanho é o grave, a trama é o brilho, o rastro embaixo é quanto dura. Tudo dos
 * números do kit. Kits gravados: a duração da gravação */
enum { ED_PELE, ED_CAIXA, ED_PRATO, ED_GRAO, ED_PALMA, ED_SINO, ED_NADA };
UI_SMALL __attribute__((noinline)) static uint32_t es_tambor_de(uint32_t kit, uint32_t l, int32_t *r, int32_t *br, int32_t *du)
{
    static const uint8_t F[DRUM_LANES] = {0, 0, 1, 4, 2, 2, 2, 5, 1, 0, 0, 2, 2, 3, 0, 5}, R[DRUM_LANES] = {13, 12, 9, 7, 6, 8, 6, 4, 8, 11, 9, 12, 10, 6, 8, 6};
    const dsnd_t *d;
    int32_t semi, z = -1;
    uint32_t k = ds_lane(LANE_NOTE[l], &semi), i;
    if (kit >= DRUM_NOVO) {
        d = &DS_NOVOS[kit - DRUM_NOVO].s[LANE_NOTE[l] == 44u ? 13u : k];        /* (o PEDAL dos kits novos tem som próprio) */
        if (d->src == DN_GRAV) {                        /* peça gravada: a forma é a do tipo dela (KD_*, drums.c) */
            static const uint8_t E[KD_N] = {ED_PELE, ED_CAIXA, ED_PALMA, ED_PRATO, ED_PRATO, ED_PRATO, ED_PELE, ED_PELE, ED_SINO, ED_GRAO, ED_PELE, ED_PELE,
                                            ED_PRATO, ED_SINO, ED_PELE, ED_GRAO, ED_GRAO};
            *du = d->ndec ? clamp(((int32_t)d->ndec - 30) * 36 / 84, 2, 36) : 18;
            *r = clamp((d->pitch == 43u ? 12 : d->pitch == 63u ? 10 : d->pitch == 38u ? 9 : 7) - (int8_t)d->fine / 48, 4, 14);
            *br = clamp(8 + (int8_t)d->fine / 24, 4, 14);
            return E[kit_desenho(kit, l) % KD_N];
        }
    }
    else if (kit >= DRUM_SYN)
        d = &dsu_kit(kit - DRUM_SYN)->s[k];
    else if (kit >= DRUM_SAMPLED && kit < DRUM_USR)
        d = &DS_KIT(kit - DRUM_SAMPLED)->s[k];
    else {                                              /* gravado */
        const smp_zone_t *q;
        if (kit >= DRUM_USR) {
            z = drum_usr_zone(kit == DRUM_PAIR ? 2u : kit - DRUM_USR, LANE_NOTE[l]);
            if (z < 0 && kit == DRUM_PAIR)
                z = drum_usr_zone(3, LANE_NOTE[l]);
        } else if (drum_set() >= 0)
            for (i = 0; i < SMP_SETS[drum_set()].nz; i++)
                if (LANE_NOTE[l] >= SMP_ZONES[SMP_SETS[drum_set()].z0 + i].lo && LANE_NOTE[l] <= SMP_ZONES[SMP_SETS[drum_set()].z0 + i].hi)
                    z = (int32_t)(SMP_SETS[drum_set()].z0 + i);
        if (z < 0)
            return ED_NADA;
        q = z >= DZ_USR ? &usr_zone[((uint32_t)(z - DZ_USR) >> 4) % SMP_USER_SLOTS][(uint32_t)z & 15u] : &SMP_ZONES[z];
        *du = clamp(4 * (int32_t)tl_raiz(q->n / (q->rate / 64u + 1u)), 3, 36);       /* (de 1/43 de segundo) */
        *r = R[l] + (kit == 1u ? 2 : kit == 3u ? -2 : 0);       /* DEEP mais grave, BRIGHT mais agudo */
        *br = kit == 1u ? 5 : kit == 3u ? 16 : kit == 4u ? 4 : kit == 2u ? 12 : 9;
        return F[l];
    }
    i = d->src & 15u;
    z = d->wave ? d->decay + d->hold / 4 : 0;
    k = i ? d->ndec + d->nhold / 4u : 0u;
    *du = clamp((clamp(z, (int32_t)k, 127) - 30) * 36 / 84, 2, 36);
    *r = d->wave && d->tlev > 40 ? clamp(15 - (d->pitch + semi - 30) / 6, 4, 14) : clamp(13 - d->fcut / 16, 4, 10);
    *br = clamp((i ? d->fcut : d->pitch) / 7, 3, 16);
    return d->src & DN_CLAP ? ED_PALMA : d->wave == DW_BELL || (i == DN_METAL && d->wave) ? ED_SINO : i == DN_METAL || i == DN_CYM ? ED_PRATO :
           !d->wave ? ED_GRAO : i && d->nlev > 60 ? ED_CAIXA : ED_PELE;
}
UI_SMALL __attribute__((noinline)) static void es_kit(uint32_t kit, int32_t yb)            /* duas fileiras, de 30 até yb */
{
    uint32_t l, f;
    int32_t j, r = 0, br = 0, du = 0;
    for (l = 0; l < DRUM_LANES; l++) {
        int32_t x = 15 + (int32_t)(l & 7u) * 30, y = l < 8u ? 44 : yb - 54;
        uint32_t c = pad_lit[l] ? T_A : T_B;
        f = es_tambor_de(kit, l, &r, &br, &du);
        if (f == ED_NADA) {
            tl_r(x, y, 2, 2, T_CZ);
            continue;
        }
        for (j = 0; j < du; j++)
            tl_hd(x - 1, x + 2, y + r + 3 + j, c, 16 - j * 11 / du);
        if (f == ED_PRATO) {
            tl_elipse(x, y, r + 2, r / 2, c, br);
            tl_aro2(x, y, r + 2, r / 2, 1, c, 16);
            tl_r(x - 1, y - r / 2 - 3, 3, 3, c);
        } else if (f == ED_GRAO) {
            for (j = 0; j < 9; j++)
                tl_r(x + (j % 3 - 1) * (r - 1) + (j / 3 & 1), y + (j / 3 - 1) * (r - 1), 2 + (br > 11), 2 + (br > 11), c);
        } else if (f == ED_PALMA) {
            for (j = -1; j < 2; j++)
                tl_r(x + j * 6 - 1, y - r + tl_abs(j) * 3, 3, 2 * r - 3, c);
        } else if (f == ED_SINO) {
            for (j = -r; j <= r; j++)
                tl_hd(x - (j + r) / 2 - 1, x + (j + r) / 2 + 2, y + j, c, j > r - 2 || j < 1 - r ? 16 : br);
        } else {
            tl_disco(x, y, r, T_P);
            tl_elipse(x, y, r, r, c, br);
            tl_aro2(x, y, r, r, 2, c, 16);
            for (j = -1; f == ED_CAIXA && j < 2; j++)           /* a esteira */
                tl_r(x - r, y + j * r / 2, 2 * r + 1, 1, j ? c : T_P);
        }
    }
}
#define TEM_HOME2                                       /* (ui.c: HOME 2 existe) */
UI_SMALL __attribute__((noinline)) static int es_home2(void)
{
    uint32_t total, pos = preset_pos(&total), b[FAV_N], nf = fav_list(b), g, k = 0, n = 0, i, j = 0, j2, ng, n2, nu = total - nf - NBANK;
    int32_t x, z = 4, p, sobe;
    static int32_t abre;                                /* 0..256: a faixa dos quatro knobs, subindo */
    static uint32_t t_kn;                               /* quando um knob girou (0: já desceu) */
    char nm[14], s[12];
    const char *tit, *dir = MOTOR_TIT[TSOM->eng_req % NENGINES];  /* (o motor do som mostrado: na faixa dividida, o do lado azul) */
    if (is_drum(TSEL)) {                                /* a bateria: o kit, e o lugar dele na lista */
        uint32_t kit = drum_kit();
        es_kit(kit, 176);
        k = lista_do_kit(kit), n = KITS_NA_LISTA;
        dir = "KIT";
        tit = kit >= DRUM_USR && kit < DRUM_NOVO ? "SEU KIT" : DRUM_KIT_STYLES[kit];
        j = kit_fam(k), ng = 4 - BOARD_SMK37, g = 0;
        goto nome;
    }
    if (pos < nf)                                       /* o grupo e o lugar dentro dele */
        g = BK_N + 1u, k = pos, n = nf;
    else if (pos - nf >= NBANK)
        g = BK_N, k = pos - nf - NBANK, n = nu;
    else {
        g = BANK[pos - nf].kind;
        for (i = 0; i < NBANK; i++)
            if (BANK[i].kind == g) {
                k += i < pos - nf;
                n++;
            }
    }
    if (!mt_home2()) {                                  /* (0.5) o instrumento, como na tela VCO, ou a areia; sem eles, o desenho do grupo */
        static const uint8_t H2_VIS[BK_N] = {[BK_PLUCK] = VI_CHUVA + 1, [BK_FX] = VI_CHUVA + 1, [BK_PAD] = VI_GLOBO + 1, [BK_VOZ] = VI_GLOBO + 1, [BK_STAB] = VI_GLOBO + 1, [BK_USR] = VI_GLOBO + 1};
        i = g == BK_N + 1u ? som_grupo((uint32_t)(TSOM - trk)) : g;
        i = i < BK_N ? i : BK_USR;                      /* (os sons guardados por você: o GLOBO) */
        if (H2_VIS[i])
#if D12_ANEIS
            if (d12_pele())
                d12_aneis(100);
            else
#endif
            es_danca(H2_VIS[i] - 1u, 1);
        else
            es_grupo(i, 100);
    }
    ng = BK_N - BOARD_SMK37 + (nu != 0u) + (nf != 0u);
    x = 120 - (int32_t)(ng - 1u) * 7;
    for (i = 0, n2 = 0; i < BK_N + 2u; i++) {           /* uma bolinha por grupo. O primeiro é o dos FAVORITOS, uma estrela, só se houver */
        uint32_t q = i ? i - 1u : BK_N + 1u;
        if ((q == BK_N && !nu) || (!i && !nf) || (BOARD_SMK37 && q == BK_USR))     /* (sem favoritos: sem estrela) */
            continue;
        if (q == g)
            j = n2;
        if (!i)
            es_estrela(x, 8, q == g ? T_B : T_CZ);   /* (o grupo aberto: branca, como as bolinhas) */
        else
            tl_disco(x + (int32_t)n2 * 14, 8, q == g ? 4 : 1, q == g ? T_B : T_CZ);
        n2++;
    }
    tit = g < BK_N ? PT_GRUPO[g] : "FAVORITOS";
nome:
    tl_r(121 - tl_larg(tit, 1) / 2 - 4, 15, tl_larg(tit, 1) + 8, 15, T_P);
    tl_g(tit, 121, 18, T_B, 1, 1);
    tl_moldura(2, 2, 13, 13, T_CZ);                     /* a faixa, sempre ali e sem chamar atenção; a oitava; as duas mãos */
    tl_g(mao_nome(song.sel), 9, 5, T_B, 1, 1);
    es_oitava(238, 4, song.octave);
    es_nota(3, 22, 0);
    if (split_vale) {                                   /* a faixa dividida: o teclado pequeno e o nome do outro lado */
        mao_mini(189, 16, T_P, T_B);
        som_nome(mao_lado ? song.sel : TRK_MAO, nm);
        nm[12] = 0;
        tl_r(236 - tl_larg(nm, 1), 32, tl_larg(nm, 1) + 4, 10, T_P);   /* (0.5: o desenho do instrumento não passa por trás do nome) */
        tl_g(nm, 238, 33, T_CZ, 1, 2);
    }
    j2 = h2_sel && ui.layer != LY_PLAY;
    if (ce.mexe >= 0 || h2_gira || j2)                        /* (0.5: PRESETS e ALGORITHM também sobem a legenda) */
        t_kn = ce.t;
    h2_gira = 0;
    if (ce.t - t_kn > 1500u)
        t_kn = 0;
    abre += t_kn ? (256 - abre + 2) / 3 : -(abre + 2) / 3;
    sobe = 36 * abre / 256;
    som_nome((uint32_t)(TSOM - trk), nm);
    fmt_int(s, (int32_t)k + 1);
    str_cpy(s + str_len(s), "/", 2);
    fmt_int(s + str_len(s), (int32_t)n);
    if (!sobe) {
        if (!is_drum(TSEL))                             /* a legenda da FALA; some enquanto os knobs estão à vista */
            fala_legenda(161, 2);
        tl_alto(s, 6, 181, T_B, 0);
        tl_alto(dir, 234, 181, T_B, 2);
        if (!is_drum(TSEL)) {
            if (fav_has(fav_key()))
                es_estrela(16 + tl_larg(s, 1), 188, T_B);
            es_toc(70, 183);                            /* (etapa 10c) o ACORDE e o resto do seu toque, como na HOME 1 */
        }
    }
    while (z > (sobe > 12 ? 3 : 4) || (z > 2 && tl_larg(nm, z) > 230))
        z--;
    if (sobe)
        tl_r(0, 224 - 7 * z - sobe, 240, 16 + 7 * z + sobe, T_P);
    tl_g(nm, 6, 229 - 7 * z - sobe, T_B, z, 0);
    if (sobe) {                                         /* os quatro knobs: sobem quando um gira, e descem sozinhos */
        rod_zera();
        if (j2) {
            rod_num(0, NO_SMK("PRESETS: GRUPO", "K6: GRUPO"), (int32_t)j + 1, 1, 9);
            str_cpy(rod[0].v + str_len(rod[0].v), "/", 2);
            fmt_int(rod[0].v + str_len(rod[0].v), (int32_t)ng);
            rod_texto(1, NO_SMK("ALGORITHM: MOTOR", "K7: MOTOR"), dir);
        } else
            es_knobs();                                 /* (os mesmos da HOME 1) */
        es_quatro(240 - sobe, j2 ? 2 : 4);
        es_aviso(40, 0);
        return 1;
    }
    p = n > 1u ? 224 / (int32_t)(n - 1u) : 0;
    p = p > 11 ? 11 : p < 2 ? 2 : p;
    for (i = 0; i < n; i++)
        if (i != k)
            tl_r(7 + (int32_t)i * p, 235, p > 3 ? 2 : 1, 2, T_CZ);
    tl_disco(8 + (int32_t)k * p, 236, 3, T_A);
    es_aviso(40, 0);
    return 1;
}

UI_SMALL static int es_visual(void)
{
    uint32_t e = vis_style, i;
    vis_shown_last = 1;
    es_danca(e, 0);
    if (ce.t - vs.troca < 2000u) {                      /* o nome e as bolinhas, sem fundo, por 2 s */
        static const int8_t BD[5][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {0, 0}};
        for (i = 0; i < 5u; i++) {
            uint32_t j;
            tl_g(VIS_NAME[e], 121 + BD[i][0], 196 + BD[i][1], i == 4u ? T_B : T_P, 2, 1);
            for (j = 0; j < VIS_N; j++)
                tl_disco(121 + (int32_t)j * 10 - (VIS_N - 1) * 5 + BD[i][0], 224 + BD[i][1], j == e ? 4 : 1, i < 4u ? T_P : j == e ? T_A : T_B);
        }
    }
    es_aviso(40, 0);
    return 1;
}


UI_SMALL static int estudio_draw(void)
{
    if (ui.menu)
        return ri_menu();
    if (ui.hold_kind)
        return ri_espera();
    if (ui.layer != LY_PLAY && !h2_sel)
        return ri_camada();
    if ((rec_wait || ft_on) && !on_song_page())
        return es_gravar();
    if (on_song_page())
        return ri_musica();
    if (vis_shown())
        return es_visual();
    if (vis_shown_last)                                 /* outra página abriu: os desenhos fecham */
        vis_shown_last = vis_on = 0;
    if (kp_on)
        return es_meus_knobs();
    if (cur_page()->scope == SC_TRK)
        return es_principal();
    if (on_drum_page())
        return ri_bateria();
    if (cur_page()->scope == SC_STEP && !is_drum(TSEL))
        return ri_notas();
    if (cur_page()->graph == GR_BROWSE)
        return es_home2();
    return 0;
}
