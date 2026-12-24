/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: os 16 pads, no contexto do som (incluído por smk37_toque.c). O que cada um faz está em smk_ctl.pad. */
enum { SF_FX0, SF_MUDO = PUNCH_NFX, SF_SOLO = SF_MUDO + 4, SF_VIRADA = SF_SOLO + 4, SF_VIRADA2, SF_BATE, SF_PARTE,
       SF_PLAY = SF_PARTE + 4, SF_REC, SF_FAIXA, SF_SOMMAIS = SF_FAIXA + 4, SF_SOMMENOS, SF_OITMAIS, SF_OITMENOS, SF_DESFAZ, SF_REFAZ,
       SF_ECO, SF_SALA, SF_CRESCE, SF_DESCE, SF_N };

/* o que o toque de cada pad começou: soltar acaba o mesmo, com outro banco ou outra função já escolhidos */
static struct { uint8_t tipo, a, nota, trk, ev; uint32_t abs; } smk_pt[16] SMK_BAIXA;
static volatile uint32_t smk_pad_aceso;                        /* bit por pad: apertado, ou tocado pela gravação */
static uint32_t smk_pad_seguros;                               /* só os dedos */
static volatile uint32_t smk_pad_ms;                           /* o último toque (a luz do tempo espera 2 s) */
/* para a tela, em ordem: tipo << 24 | a << 8 | b (a troca de som ou a função que não é do som), ou um aviso */
#define SMK_UQ 16u
#define SMK_UQ_CHEIO 0xFFFFFFFFu
#define SMK_UQ_VAZIO 0xFFFFFFFEu
#define SMK_UQ_BATERIA 0xFFFFFFFDu                            /* a gravação passou para a bateria */
#define SMK_UQ_COMECE 0xFFFFFFFCu                             /* gravação livre: começa por um TAMBOR */
static volatile uint32_t smk_uq[SMK_UQ];
static volatile uint8_t smk_uq_w, smk_uq_r;
static void smk_uq_poe(uint32_t v)
{
    if ((uint8_t)(smk_uq_w - smk_uq_r) < SMK_UQ) {
        smk_uq[smk_uq_w % SMK_UQ] = v;
        RING_PUBLISH();
        smk_uq_w++;
    }
}

/* ---- os toques dos pads NOTA gravados: nas travas livres da bateria (passo LOCK_FREE, parâmetro SMK_EV), que o projeto e as
 * partes já guardam e os outros Sloops ignoram. val: passo (6 bits) | banco e pad (6) | nível (2) | duração 1, 2, 4, 8 passos (2) */
#define SMK_EV_E(l) ((l)->step == LOCK_FREE && (l)->param == SMK_EV)
static uint32_t smk_ev_pula;                                   /* bit por trava: já soou ao vivo, não repete na primeira volta */
static struct { uint8_t on, nota, passos, pad; } smk_solta[8]; /* notas da gravação que esperam o fim */
static void smk_ev_apaga(uint32_t q)
{
    uint32_t k;
    for (k = 0; k < NLOCK; k++) {
        plock_t *l = &TDRUM->lock[k];
        if (SMK_EV_E(l) && (((uint16_t)l->val >> 6) & 63u) == q)
            l->param = 0, l->val = 0;
    }
}
static uint32_t smk_ev_grava(uint32_t q, uint32_t lvl, uint32_t *abs)          /* o lugar + 1; 0: não coube */
{
    uint32_t later, k, st, livre = NLOCK;
    *abs = rec_target(TDRUM, &later);
    st = *abs % trk_len(TDRUM);
    for (k = 0; k < NLOCK; k++) {
        plock_t *l = &TDRUM->lock[k];
        if (SMK_EV_E(l) && ((uint16_t)l->val & 0xFFFu) == (st | q << 6))
            break;
        if (livre == NLOCK && l->step == LOCK_FREE && !l->param)
            livre = k;
    }
    k = k < NLOCK ? k : livre;
    if (k == NLOCK) {
        smk_uq_poe(SMK_UQ_CHEIO);
        return 0;
    }
    TDRUM->lock[k].param = SMK_EV;
    TDRUM->lock[k].val = (int16_t)(st | q << 6 | lvl << 12);
    TDRUM->seq_active = 1;
    smk_ev_pula = later ? smk_ev_pula | 1u << k : smk_ev_pula & ~(1u << k);
    return k + 1u;
}

/* ---- a nota de um pad NOTA. A faixa em que soou (TRK_MAO: o som do pad); 0xFF: nada gravado nele --- */
static uint32_t smk_nota_toca(const smk_pad_t *c, uint32_t v)
{
    uint32_t n = c->b & 127u;
    if (!smk_ctl.som[c->a % SMK_NSOM].uso)
        return 0xFFu;
    if (split_on) {                                            /* (o lugar é da mão direita) */
        uint32_t s = is_drum(TSEL) ? 0u : song.sel;
        input_on(&trk[s], n, v);
        return s;
    }
    smk_nota_poe(c->a, c->b >> 7);
    trk_note_on(TMAO, n, v);
    return TRK_MAO;
}

static void smk_funcao(uint32_t f, uint32_t v)
{
    if (f < PUNCH_NFX) {
        if (v) {
            punch_req = (int8_t)f;
            punch.keybit = 0;
            mfx_key = 0;
        } else if (!punch.keybit && punch_req == (int8_t)f) {
            punch_req = -1;
        }
    } else if (f == SF_ECO || f == SF_SALA) {
        uint32_t b = f == SF_ECO ? 2u : 1u;
        smk_thr = (uint8_t)(v ? smk_thr | b : smk_thr & ~b);
    } else if (f == SF_VIRADA) {
        fill_held = (uint8_t)(v != 0u);
    } else if (v) {
        smk_uq_poe((uint32_t)PT_FUNCAO << 24 | f);
    }
}

static void smk_pad_solta(uint32_t p)
{
    uint32_t r;
    for (r = 0; r < NROLL; r++)
        if (roll[r].on && roll[r].key == SMK_QUEM_PAD + p) {
            roll_end(r);
            smk_pt[p].tipo = PT_VAZIO;
        }
    switch (smk_pt[p].tipo) {
    case PT_TAMBOR:
        if (ft_on && ft_trk == TRK_DRUM)
            ft_note_off(smk_pt[p].a);
        midi_out_note(trk_midi_ch(TRK_DRUM), LANE_NOTE[smk_pt[p].a & 15u], 0);
        break;
    case PT_NOTA:
    case PT_TECLA:
        if (smk_pt[p].trk == TRK_MAO) {
            trk_note_off(TMAO, smk_pt[p].nota);
        } else if (smk_pt[p].trk < NPART) {
            input_off(&trk[smk_pt[p].trk], smk_pt[p].nota);
            midi_out_note(trk_midi_ch(smk_pt[p].trk), smk_pt[p].nota, 0);
        }
        if (smk_pt[p].ev && song.playing) {                    /* a duração, para a gravação */
            plock_t *l = &TDRUM->lock[(smk_pt[p].ev - 1u) % NLOCK];
            uint32_t d = TDRUM->seq_abs - smk_pt[p].abs;
            d = d >= 64u || d < 2u ? 0u : d == 2u ? 1u : d < 6u ? 2u : 3u;
            if (SMK_EV_E(l))
                l->val = (int16_t)(((uint16_t)l->val & 0x3FFFu) | d << 14);
        }
        break;
    case PT_FUNCAO:
        smk_funcao(smk_pt[p].a, 0);
        break;
    default:
        break;
    }
    smk_pt[p].tipo = PT_VAZIO;
}

/* REC armado e parado, com outra faixa escolhida, e a mão foi para um pad: quem grava é a bateria */
static void smk_arma(uint32_t nota)
{
    if (!rec_wait || song.playing)
        return;
    if (!is_drum(TSEL)) {
        song.sel = TRK_DRUM;
        smk_uq_poe(SMK_UQ_BATERIA);
    }
    if (!nota)
        return;                                                /* (drum_input começa a gravação) */
    if (project_empty() && !rec_tempo)
        smk_uq_poe(SMK_UQ_COMECE);
    else
        arm_start(TDRUM);
}

static void smk_pad_toca(uint32_t p, uint32_t v)               /* v 0: soltou */
{
    uint32_t bit = 1u << (p &= 15u), q = (uint32_t)smk_pad_banco % SMK_NBANCO * 16u + p, r, lvl, layer = layer_now();
    const smk_pad_t *c = &smk_ctl.pad[q / 16u][p];
    if (!v) {
        if (smk_pad_seguros & bit) {
            smk_pad_seguros &= ~bit;
            smk_pad_aceso &= ~bit;
            smk_pad_solta(p);
        }
        return;
    }
    if (smk_pad_seguros & bit)
        smk_pad_solta(p);
    smk_pad_seguros |= bit;
    smk_pad_aceso |= bit;
    smk_pad_ms = fm1_ms;
    if (smk_ctl.igual)
        v = 100;                                               /* FORÇA: NÃO */
    smk_pt[p].tipo = PT_VAZIO;
    smk_pt[p].ev = 0;
    smk_pt[p].trk = 0xFF;
    if (kb_livre)
        return;
    if (layer == LY_ERASE) {                                   /* PARA seguro + um pad NOTA: os toques gravados dele saem */
        if (c->tipo == PT_NOTA)
            smk_ev_apaga(q);
        return;
    }
    lvl = key_lvl() == LV_NORM ? smk_nivel(v) : key_lvl();
    smk_pt[p].tipo = c->tipo;
    smk_pt[p].a = c->a;
    switch (c->tipo) {
    case PT_TAMBOR:
        smk_pt[p].a &= 15u;
        smk_arma(0);
        if (layer == LY_ROLL) {
            roll_start(SMK_QUEM_PAD + p, TDRUM, c->a & 15u, lvl);
            return;
        }
        if (song.playing && song.rec && !((song.rec >> TRK_DRUM) & 1u))
            rec_hit(TDRUM, c->a & 15u, lvl, 0);                /* gravando outra faixa: o toque entra na da bateria */
        smk_dedo = key_lvl() == LV_NORM ? v : 0u;
        drum_input(c->a & 15u, lvl, 0, 1);
        smk_dedo = 0;
        midi_out_note(trk_midi_ch(TRK_DRUM), LANE_NOTE[c->a & 15u], v);
        return;
    case PT_NOTA:
        smk_pt[p].nota = c->b & 127u;
        smk_pt[p].trk = (uint8_t)smk_nota_toca(c, v);
        if (smk_pt[p].trk == 0xFFu) {
            smk_uq_poe(SMK_UQ_VAZIO);
            return;
        }
        smk_arma(1);
        if (smk_pt[p].trk == TRK_MAO && song.playing && song.rec)
            smk_pt[p].ev = (uint8_t)smk_ev_grava(q, lvl, &smk_pt[p].abs);
        return;
    case PT_TECLA:
        r = c->a < NPART ? c->a : song.sel;
        if (r >= NPART) {                                      /* a bateria escolhida: um som dela */
            smk_pt[p].tipo = PT_TAMBOR;
            smk_pt[p].a = (uint8_t)lane_of_note(c->b & 127u);
            drum_input(smk_pt[p].a, lvl, 0, 1);
            return;
        }
        smk_pt[p].nota = c->b & 127u;
        if (layer == LY_ROLL) {
            roll_start(SMK_QUEM_PAD + p, &trk[r], c->b & 127u, lvl);
            return;
        }
        smk_pt[p].trk = (uint8_t)r;
        input_on(&trk[r], c->b & 127u, v);
        midi_out_note(trk_midi_ch(r), c->b & 127u, v);
        return;
    case PT_SOM:
        smk_uq_poe((uint32_t)PT_SOM << 24 | (uint32_t)c->a << 8 | c->b);
        return;
    case PT_FUNCAO:
        smk_funcao(c->a, v);
        return;
    default:
        return;
    }
}

static void smk_solta_uma(uint32_t i)
{
    smk_solta[i].on = 0;
    smk_pad_aceso &= ~(1u << smk_solta[i].pad) | smk_pad_seguros;
    trk_note_off(TMAO, smk_solta[i].nota);
}
/* a bateria entrou no passo st (seq_tick): os toques gravados dos pads NOTA */
static void smk_nota_passo(uint32_t st)
{
    uint32_t k, i;
    for (i = 0; i < NELEM(smk_solta); i++)
        if (smk_solta[i].on && !--smk_solta[i].passos)
            smk_solta_uma(i);
    if (split_on || trk_silent(TDRUM))
        return;
    for (k = 0; k < NLOCK; k++) {
        const plock_t *l = &TDRUM->lock[k];
        uint32_t v = (uint16_t)l->val, q = (v >> 6) & 63u;
        const smk_pad_t *c = &smk_ctl.pad[q / 16u][q & 15u];
        if (!SMK_EV_E(l) || (v & 63u) != st)
            continue;
        if ((smk_ev_pula >> k) & 1u) {
            smk_ev_pula &= ~(1u << k);
            continue;
        }
        if (c->tipo != PT_NOTA)
            continue;
        for (i = 0; i < NELEM(smk_solta) - 1u && smk_solta[i].on; i++)
            ;
        if (smk_solta[i].on)
            smk_solta_uma(i);
        if (smk_nota_toca(c, lvl_vel(v >> 12 & 3u, 100)) != TRK_MAO)
            continue;
        smk_solta[i].on = 1;
        smk_solta[i].nota = c->b & 127u;
        smk_solta[i].pad = (uint8_t)(q & 15u);
        smk_solta[i].passos = (uint8_t)(1u << (v >> 14));
        if (q / 16u == smk_pad_banco)
            smk_pad_aceso |= 1u << (q & 15u);
    }
}
static void smk_pads_block(void)
{
    static uint8_t tocava;
    uint32_t i;
    if (tocava && !song.playing) {                             /* parou: as notas da gravação acabam */
        for (i = 0; i < NELEM(smk_solta); i++)
            if (smk_solta[i].on)
                smk_solta_uma(i);
        smk_ev_pula = 0;
    }
    tocava = song.playing;
}
