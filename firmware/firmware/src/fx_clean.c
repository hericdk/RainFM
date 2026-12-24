/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM (dos nossos firmwares anteriores): limpar efeitos, as notas ficam. EDIT segurado + toque em FX: só os efeitos da
 * página aberta (fora das páginas de FX: os da faixa escolhida); FX segurado 1 s: todos os da faixa escolhida.
 * EDIT + OCT- logo depois traz de volta, antes do desfazer dos passos. Limpo = como o som da faixa os traz (o de
 * fábrica, o do usuário; a bateria e a música toda: o padrão). Som novo, projeto aberto ou passo editado largam a volta. */
#define FXC_N 14u
static const uint8_t FXC_ID[FXC_N] = {P_DIST, P_CHOR, P_DLY, P_REV, P_TFLT, P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH,
                                      P_ITYPE, P_IA, P_IB, P_IC, P_IMIX};
#define PGL_N 12u                                            /* (0.5) os knobs de uma família: SEL tem 12 */
static struct { int16_t v[FXC_N], g[2]; uint16_t quais; uint8_t trk; int16_t pv[PGL_N]; uint8_t pid[PGL_N], pn; track_t *pt[PGL_N]; } fx_undo;
#define FXC_HOLD_MS 1000u
static void up_own(uint32_t k, int16_t *v);                 /* upreset.c: os valores do som do usuário k */
static uint32_t up_bal(uint32_t k);                         /* e o BALANÇO dele */

/* o recado de toda limpeza (EDIT + FX, SEL, ENV ou LFO): 1,6 s, legível com EDIT ainda segurado; quando limpou, a segunda linha diz como voltar */
UI_SMALL static void fxc_diz(uint32_t mudou, int tudo)
{
    ui_message(!mudou ? "JÁ ESTAVA LIMPO" : tudo ? "EFEITOS DA FAIXA LIMPOS" : "EFEITO LIMPO");
    ui.msg_t = 100;
    ui_dica = mudou ? NO_SMK("EDIT + OCT- TRAZ DE VOLTA", "PARA + OCT- TRAZ DE VOLTA") : 0;
    ui.force = 1;
}
UI_SMALL static uint32_t fxc_troca(track_t *t, int16_t *n, uint32_t quais)       /* troca os efeitos por n; n fica com os de antes */
{
    uint32_t k, ch = 0;
    fm1_irq_off();
    locks_restore(t);                                       /* (uma trava de passo valendo: a base dela antes, senão volta) */
    for (k = 0; k < FXC_N; k++)
        if ((quais >> k) & 1u) {
            int16_t x = t->p[FXC_ID[k]];
            ch |= (uint32_t)(x ^ n[k]);
            t->p[FXC_ID[k]] = n[k];
            n[k] = x;
        }
    fm1_irq_on();
    return ch;
}
UI_SMALL static uint32_t fxc_geral(const uint8_t *id, int16_t *n, uint32_t quantos)
{
    uint32_t k, ch = 0;
    for (k = 0; k < quantos; k++)
        {
            int16_t x = song.g[id[k]];
            ch |= (uint32_t)(x ^ n[k]);
            song.g[id[k]] = n[k];
            n[k] = x;
        }
    return ch;
}
static const uint8_t FXC_BAT[2] = {G_DRREV, G_DRDLY};
#ifndef FX_FICA
#define FX_FICA 1                                            /* (0.5) 1: efeito que a pessoa ligou ou mexeu fica ao trocar de som */
#endif
#if FX_FICA
static uint16_t fx_meu[NPART] __attribute__((section(".lowram")));                              /* um bit por FXC_ID: o valor é da pessoa, mesmo igual ao do som */
UI_SMALL static void fxc_limpo(const track_t *t, int16_t *v);
#if defined(FELUCCA_CRIADOR) || defined(COM_CRIADOR)      /* COM_CRIADOR: tests/copia_teste.py inclui criador.c depois */
static int cri_cuida(const track_t *t);                     /* criador.c: os efeitos desta faixa quem leva de um som ao outro é ele */
#else
static int cri_cuida(const track_t *t) { (void)t; return 0; }      /* sem o criador (testes) */
#endif
/* Trocar de som (PRESETS, a lista): o que a pessoa mexeu nos efeitos fica; o que veio com o som troca com ele. Mexido = diferente do som
 * guardado, a conta de EDIT + FX. O PEDAL (os cinco) e o FATIADOR (os quatro) vão inteiros. fxm_leva(t, v, 1) antes da troca, 0 depois */
UI_SMALL static void fxm_leva(track_t *t, int16_t *v, int antes)
{
    uint32_t i = trk_index(t), k, q;
    int16_t l[P_COUNT];
    if (t == TMAO || i >= NPART)
        return;                                             /* (a faixa dividida: os efeitos são os da esquerda) */
    fm1_irq_off();
    if (antes) {
        locks_restore(t);
        fxc_limpo(t, l);
        for (k = 0, q = fx_meu[i]; k < FXC_N; k++) {
            v[k] = t->p[FXC_ID[k]];
            q |= (uint32_t)(v[k] != l[FXC_ID[k]]) << k;
        }
        q |= q & 0x1E0u ? 0x1E0u : 0u;
        q |= q & 0x3E00u ? 0x3E00u : 0u;
        fx_meu[i] = (uint16_t)(cri_cuida(t) ? q & 0x1E0u : q);
    } else
        for (k = 0; k < FXC_N; k++)
            if (fx_meu[i] >> k & 1u)
                t->p[FXC_ID[k]] = v[k];
    fm1_irq_on();
}
#endif
/* t limpo: cada parâmetro como o som guardado o traz (o de fábrica, o do usuário; a bateria: o padrão). 0.5: o som inteiro (o motor, o
 * envelope, as vozes), não só os efeitos: EDIT + SEL, ENV ou LFO e o som da direita guardado no projeto usam isto. O que não é do som
 * (escala, acorde, lado, volume) fica no padrão */
UI_SMALL static void fxc_limpo(const track_t *t, int16_t *v)
{
    uint32_t k;
    for (k = 0; k < P_COUNT; k++)
        v[k] = TP[k].def;
    if (!is_drum(t)) {
        static const uint8_t PADRAO[4] = {0, 24, 28, 36};           /* (como apply_preset_to) */
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        k = user_of(t);
        if (k < UP_SLOTS) {
            up_own(k, v);
            v[P_TFLT] = TP[P_TFLT].def;
        } else if (e->npresets) {
            const preset_t *pr = &e->presets[t->preset % e->npresets];
            for (k = 0; k < 4u; k++) {
                v[P_DIST + k] = (int16_t)(pr->fx[k] ? pr->fx[k] - 1 : PADRAO[k]);
                v[P_ATK + k] = pr->env[k];
            }
            for (k = 0; k < 8u; k++)
                v[P_E0 + k] = pr->e[k];
            v[P_ED_FLT] = pr->fenv;                         /* (0.4: o ABRE do VCF, como apply_preset_to) */
            v[P_ED_FX] = preset_trim(t->eng_req % NENGINES, t->preset % e->npresets);
            v[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;
            preset_extras(v, pr);
        }
    }
}
/* ---- os knobs de uma página e o ponto de partida de cada um. Um lugar só para as marcas azuis, a conta "N FX" e a limpeza */
typedef struct { const track_t *de; int16_t v[P_COUNT]; } pk_t;             /* o som guardado de uma faixa, para não refazer a conta a cada knob */
typedef struct { track_t *t; uint8_t id, geral; int32_t v, base; } pk_knob_t;
/* o knob k da página pg: 0 = não há. base: do som guardado, o que é dele (fxc_limpo, e o arpejo de fábrica); do resto, o padrão */
UI_SMALL static int pk_knob(const page_t *pg, uint32_t k, pk_t *b, pk_knob_t *o)
{
    int16_t *vp = 0;
    const param_desc_t *d = pg->scope == SC_DRUM || pg->fam == FAM_SAVE || pg->fam == FAM_TRK ? 0 : page_desc(pg, k, &vp);
    uint32_t id = px_lado(pg, pg->id[k]), i;
    track_t *t = par_trk(id);
    if (!d || !vp)
        return 0;
    o->t = t;
    o->id = (uint8_t)id;
    o->geral = pg->scope == SC_GLOBAL;
    o->v = *vp;
    o->base = d->def;
    if (o->geral)
        return 1;
    if (t != b->de) {
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        fxc_limpo(b->de = t, b->v);
        for (i = 0; !is_drum(t) && !t->user && e->npresets && i < 4u; i++)
            if (e->presets[t->preset % e->npresets].arp[i])
                b->v[P_AMODE + i] = (int16_t)(e->presets[t->preset % e->npresets].arp[i] - 1);
    }
    if (id < P_COUNT)
        o->base = b->v[id];
    else if (id == PX_BAL)
        o->v = t->bal, o->base = (int32_t)up_bal(user_of(t));
    else if (id == PX_AMODO)
        o->base = b->v[P_AHOLD] ? 2 : b->v[P_AMODE] != 0;
    else if (id == PX_ADIR && b->v[P_AMODE])                                /* (o arpejo que veio com o som) */
        o->v = t->p[P_AMODE] | t->p[P_AORDER] << 8, o->base = b->v[P_AMODE] | b->v[P_AORDER] << 8;
    else if (id >= PX_V1 && id < PX_V4)
        o->base = TP[P_LEVEL].def;
    else if (id == PX_2ESQ || id == PX_2DIR)                                /* (qual som é: escolher outro não é mexer nele) */
        o->base = o->v;
    return 1;
}
UI_SMALL static void pgl_poe(track_t *t, uint32_t id, int32_t v)            /* geral: t 0 */
{
    if (id >= PX_O1)
        orb_par[id - PX_O1] = (int16_t)v;
    else if (id >= PX_ECO)
        *(id == PX_SALA ? &song.g[G_DRREV] : id == PX_ECO ? &song.g[G_DRDLY] : &song.g[G_DRLVL]) = (int16_t)v;      /* (SOM DA BATERIA) */
    else if (id >= PX_AMODO)
        px_poe(t, id, v);
    else
        *(t ? &t->p[id] : &song.g[id]) = (int16_t)v;
}
/* quantos knobs da página i estão fora do ponto de partida: a marca dela no topo fica azul. Conta todo knob mudado, mesmo o de um efeito
 * em zero, que ainda não se ouve. A HOME 1 ("2 FX") soma as páginas de FX da faixa, sem os knobs que não são só dela ou não são efeito */
UI_SMALL static uint32_t pag_mexida(uint32_t i, pk_t *b, int conta)
{
    pk_knob_t o;
    uint32_t k, n = 0;
    for (k = 0; k < 4u; k++)
        if (pk_knob(&PAGES[i], k, b, &o) && !(conta && (o.id == PX_RESO || o.id == PX_V4)))
            n += o.v != o.base;
    return n;
}
UI_SMALL static uint32_t fx_conta(void)
{
    uint32_t i, n = 0;
    pk_t b;
    b.de = 0;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_FX && PAGES[i].scope == SC_TRACK && page_shown(&PAGES[i]))
            n += pag_mexida(i, &b, 1);
    return n;
}
/* (0.5, etapa 9b) o volume percebido com o KNOB 1 da VCO em v: onde ele mudava mais de uns 4 dB, a correção do som (P_ED_FX, em meio dB) é
 * a de fábrica mais C, por inteiro a 16 passos do valor em que o som abre; ali, zero. É uma conta do valor: ir, voltar e limpar não acumulam */
UI_SMALL __attribute__((noinline)) static void knob1_nivel(track_t *t, int32_t v)
{
    static const uint8_t SOM[16] = {49, 50, 129, 64, 67, 75, 76, 78, 80, 81, 82, 83, 84, 85, 98, 106};    /* motor x 32 + preset; o 10 no lugar do 2, o 11 no do 3 */
    static const int8_t C[16] = {5, 3, -2, 4, 7, -7, -3, -13, -8, 8, -1, 3, 4, 3, 6, 6};
    uint32_t i, e = t->eng_req, s = (e > 9u ? e - 8u : e) * 32u + t->preset;
    for (i = 0; i < 16u; i++)
        if (SOM[i] == s && (e == 1u || e == 4u || e > 9u)) {
            v -= ENGINES[e]->presets[t->preset].e[knob1_de(t) - P_E0];
            v = v < 0 ? -v : v;
            t->p[P_ED_FX] = (int16_t)(preset_trim(e, t->preset) + C[i] * (v > 16 ? 16 : v) / 16);
            return;
        }
}
/* 0.5: EDIT segurado + FX, SEL, ENV ou LFO: os knobs da página aberta voltam ao ponto de partida (o som guardado, de fábrica ou o seu; o que não
 * é do som, o padrão); com outra família na tela, todas as páginas dessa. O PEDAL são duas páginas e limpa as duas. Na faixa dividida, cada
 * knob no som de quem é (core.h par_trk). EDIT + OCT- traz de volta (fx_back: 2 efeitos, 3 ajustes) */
UI_SMALL static void pag_limpa(uint32_t fam)
{
    const page_t *pg = cur_page();
    uint32_t i, j, k, n = 0, ch = 0, som = fam != FAM_FX || pg->scope == SC_ENGINE;
    pk_t b;
    pk_knob_t o;
    __typeof__(fx_undo) antes = fx_undo;
    if (is_drum(TSEL) && som) {
        ui_message("A BATERIA NÃO TEM");
        return;
    }
    b.de = 0;
    fm1_irq_off();
    locks_restore(TSEL);
    locks_restore(TSOM);
    for (i = 0; i < NPAGES; i++) {
        const page_t *q = &PAGES[i];
        for (k = 0; k < 4u && q->fam == fam && page_shown(q) && (pg->fam != fam || q == pg || (q->graph == GR_INS && pg->graph == GR_INS)); k++) {
            if (n >= PGL_N || !pk_knob(q, k, &b, &o))
                continue;
            fx_undo.pid[n] = o.id, fx_undo.pt[n] = o.geral ? 0 : o.t, fx_undo.pv[n++] = (int16_t)o.v;
            ch |= (uint32_t)(o.v ^ o.base);
        }
    }
    for (i = 0; i < n; i++) {                               /* (só agora: um knob pode mudar de lugar com o valor do outro) */
        track_t *t = fx_undo.pt[i];
        uint32_t id = fx_undo.pid[i];
        if (!t || id >= P_COUNT)
            pgl_poe(t, id, id == PX_BAL ? (int32_t)up_bal(user_of(t)) : id >= PX_O1 ? ORBD[id - PX_O1].def : id == PX_ECO ? GP[G_DRDLY].def :
                           id == PX_SALA ? GP[G_DRREV].def : id == PX_V4 ? GP[G_DRLVL].def : id >= PX_AMODO ? 0 : GP[id].def);
        else {
            if (t != b.de)
                fxc_limpo(b.de = t, b.v);
            pgl_poe(t, id, b.v[id]);
        }
#if FX_FICA
        for (j = 0; t && t == TSEL && !is_drum(t) && j < FXC_N; j++)
            if (FXC_ID[j] == id)
                fx_meu[trk_index(t)] &= (uint16_t)~(1u << j);
#endif
    }
    if (som)
        knob1_nivel(TSOM, TSOM->p[knob1_de(TSOM)]);
    fm1_irq_on();
    fx_undo.pn = (uint8_t)n;
    if (!ch)
        fx_undo = antes;
    else
        fxu = som ? 3u : 2u, undo.sess = 0;                 /* (a próxima mudança de passo abre uma volta nova) */
    fxc_diz(ch, 0);
}
/* tudo = 1, ou fora das páginas de FX: os da faixa inteira; 0: os da página de FX aberta */
UI_SMALL static void fx_clean(int tudo)
{
    track_t *t = TSEL;
    uint32_t k, ch;
    int16_t v[P_COUNT];
    __typeof__(fx_undo) antes = fx_undo;                    /* (já limpo: a volta da limpeza anterior continua valendo) */
    if (!tudo && (cur_page()->fam == FAM_FX || cur_page()->scope == SC_ENGINE)) {
        pag_limpa(cur_page()->fam);
        return;
    }
    fxc_limpo(t, v);
    for (k = 0; k < FXC_N; k++)
        fx_undo.v[k] = v[FXC_ID[k]];
    ch = fxc_troca(t, fx_undo.v, (1u << FXC_N) - 1u);
#if FX_FICA
    if (!is_drum(t))
        fx_meu[trk_index(t)] = 0;                           /* (limpo: volta a ser do som) */
#endif
    if (is_drum(t)) {
        fx_undo.g[0] = GP[G_DRREV].def, fx_undo.g[1] = GP[G_DRDLY].def;
        ch |= fxc_geral(FXC_BAT, fx_undo.g, 2);
    }
    if (!ch)
        fx_undo = antes;
    else
        fxu = 1u, fx_undo.trk = song.sel, undo.sess = 0;
    fxc_diz(ch, 1);
}
UI_SMALL static int fx_back(void)                          /* 1, 2 = os efeitos voltaram; 3 = os ajustes da página (0.5) */
{
    uint32_t m = fxu;
    if (m > 1u) {
        while (fx_undo.pn--)
            pgl_poe(fx_undo.pt[fx_undo.pn], fx_undo.pid[fx_undo.pn], fx_undo.pv[fx_undo.pn]);
        if (m == 3u)
            knob1_nivel(fx_undo.pt[0], fx_undo.pt[0]->p[knob1_de(fx_undo.pt[0])]);
    } else if (m) {
        track_t *t = &trk[fx_undo.trk % NTRK];
        fxc_troca(t, fx_undo.v, (1u << FXC_N) - 1u);
        if (is_drum(t))
            fxc_geral(FXC_BAT, fx_undo.g, 2);
    }
    fxu = 0;
    ui.force = 1;
    return (int)m;
}
