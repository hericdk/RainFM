/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: a HOME CONTROLES (incluído por felucca.c depois de ui_chuva.c). PATCH anda HOME 1, 2, 3 e esta.
 *   mexer escolhe: tocar um pad, girar K5 a K8, mover um fader ou uma roda; K1 a K4 editam o escolhido.
 *   pad seguro + tecla: o pad guarda o som da faixa e essa nota (na bateria, o tambor da tecla).
 *   PARA: os ajustes gerais (LUZ, FORÇA, BRILHO, FÁBRICA; OCT+ confirma).
 * Vale para o aparelho, não para a música; vai para a memória ao sair daqui (smk37_partida.c smk_ctl_guarda). */

/* ---- o que um knob, um fader ou uma roda pode fazer. A partir de SD_KF: as funções dos knobs da HOME 1 (ui.c KF) --- */
enum { SD_NADA, SD_SELECT, SD_SOM, SD_FAIXA, SD_MASTER, SD_VOL, SD_OITAVA = SD_VOL + 4, SD_TIMBRE, SD_VIBRA = SD_TIMBRE + 8, SD_ENTORTA,
       SD_KF, SD_N = SD_KF + KF_VBAT };
static const char *const SD_NOME[SD_KF] = {"NADA", "PÁGINA", "SOM", "FAIXA", "VOL GERAL", "VOL FAIXA 1", "VOL FAIXA 2", "VOL FAIXA 3",
                                           "VOL BATERIA", "OITAVA", "TIMBRE 1", "TIMBRE 2", "TIMBRE 3", "TIMBRE 4", "TIMBRE 5",
                                           "TIMBRE 6", "TIMBRE 7", "TIMBRE 8", "VIBRATO", "AFINAÇÃO"};
UI_SMALL static const char *sd_nome(uint32_t d) { return d < SD_KF ? SD_NOME[d] : d < SD_N ? KF[d - SD_KF].nome : ""; }
/* em q (0 knob, 1 fader, 2 PITCH, 3 MOD) a função d serve? Os que andam um a um não servem onde a posição manda.
 * Nas rodas, fora DOBRA (kf_do_knob a troca por FORÇA) e, na MOD, que só sobe, VOL TOQUE, que já nasce no máximo */
UI_SMALL static int sd_serve(uint32_t d, uint32_t q)
{
    if (d >= SD_KF) {
        uint32_t f = d - SD_KF;
        return !q || (f != KF_EFEITO && f != KF_FAV && f != KF_MAOS && f != KF_ENERGIA && (q < 2u || f != KF_DOBRA) && (q < 3u || f != KF_TOQUE));
    }
    if (d == SD_MASTER)                                         /* (numa roda ele nunca fez nada) */
        return q < 2u;
    return d == SD_ENTORTA ? q >= 2u : !q || d == SD_NADA || (d >= SD_MASTER && d != SD_OITAVA);
}
UI_SMALL static uint32_t sd_anda(uint32_t d, int32_t s, uint32_t q)        /* o seguinte que serve; para nas pontas */
{
    int32_t i = (int32_t)d;
    do
        i += s > 0 ? 1 : -1;
    while (i > 0 && i < (int32_t)SD_N && !sd_serve((uint32_t)i, q));
    return i < 0 || i >= (int32_t)SD_N ? d : (uint32_t)i;
}
/* o valor e a faixa de valores de d, agora (0: não é um número). As funções da HOME 1 passam pelo mesmo caminho dela, emprestando o
 * lugar do PERSONALIZADO por um instante (só o laço principal lê) */
static uint8_t sd_c, sd_m;
UI_SMALL static void sd_pede(uint32_t f) { sd_c = knob_conj, sd_m = knob_meu[0], knob_conj = KJ_MEU, knob_meu[0] = (uint8_t)f; }
UI_SMALL static void sd_larga(void) { knob_conj = sd_c, knob_meu[0] = sd_m; }
UI_SMALL static int16_t *sd_valor(uint32_t d, const param_desc_t **pd)
{
    static const param_desc_t CEM = {"", F_INT, 0, 127, 100, 0, 0};
    int16_t *vp = 0;
    uint32_t f;
    *pd = &CEM;
    if (d >= SD_VOL && d < SD_VOL + 4u)
        return d == SD_VOL + 3u ? &song.g[G_DRLVL] : &trk[d - SD_VOL].p[P_LEVEL];
    if (d >= SD_TIMBRE && d < SD_TIMBRE + 8u) {
        uint32_t k = d - SD_TIMBRE;
        *pd = is_drum(TSEL) ? 0 : &ENGINES[TSOM->eng_req % NENGINES]->edit[k];
        return *pd && (*pd)->label && (*pd)->max > (*pd)->min ? &TSOM->p[P_E0 + k] : 0;
    }
    if (d < SD_KF || d >= SD_N)
        return 0;
    sd_pede(d - SD_KF);
    *pd = home_param(0, &vp, &f);
    sd_larga();
    return *pd ? vp : 0;
}
UI_SMALL static int sd_texto(uint32_t d, char *b)                          /* o valor de d, escrito em b (14). 0: não é um número */
{
    const param_desc_t *pd;
    const char *un = "";
    int16_t *v = d == SD_MASTER ? 0 : sd_valor(d, &pd);
    if (d == SD_MASTER)
        fmt_int(b, smk_master * 100 / 1023);
    else if (!v)
        return 0;
    else if (d < SD_TIMBRE)
        fmt_int(b, *v * 100 / 127);
    else
        param_format(pd, *v, b, &un);
    if (d != SD_MASTER && pd->names)
        str_cpy(b, pt_valor(b), 14);
    return 1;
}
UI_SMALL static void sd_recado(uint32_t d, const char *b)                  /* "NOME 80" na tira do recado */
{
    char a[20];
    str_cpy(a, sd_nome(d), sizeof a - 2u);
    str_cpy(a + str_len(a), " ", 2);
    ui_say(a, b);
}
UI_SMALL static void sd_diz(uint32_t d)
{
    char b[14];
    if (sd_texto(d, b))
        sd_recado(d, b);
}
/* o valor que a roda i dá agora à função dela, e em q a posição dele (0..256; na AFINAÇÃO -256..256, do meio). 0: nada a dizer */
UI_SMALL static int smk_roda_texto(uint32_t i, char *b, int32_t *q)
{
    uint32_t d = smk_ctl.roda[i];
    const param_desc_t *pd;
    int16_t *v;
    if (d == SD_ENTORTA) {
        int32_t s = perf_bend * 10 / 4096;
        *q = perf_bend * 256 / (int32_t)(SMK_BEND_ST * 4096u);
        str_cpy(b, s < 0 ? "-0" : s ? "+0" : "0", 3);             /* (fmt_fix não põe o zero antes do ponto) */
        fmt_fix(b + (s != 0) + (tl_abs(s) < 10), tl_abs(s), 1);
        str_cpy(b + str_len(b), " ST", 4);
        return 1;
    }
    if (d == SD_VIBRA) {
        *q = perf_modw * 256 / 127;
        fmt_int(b, perf_modw * 100 / 127);
        return 1;
    }
    if (d == SD_MASTER || !(v = sd_valor(d, &pd)) || pd->max <= pd->min)
        return 0;
    *q = (*v - pd->min) * 256 / (pd->max - pd->min);
    return sd_texto(d, b);
}
UI_SMALL static void sd_gira(uint32_t d, int32_t s)                        /* um knob extra andou s cliques */
{
    const param_desc_t *pd;
    int16_t *v;
    if (d >= SD_SELECT && d <= SD_FAIXA) {
        static const uint8_t EN[3] = {EN_SELECT, EN_PRESET, EN_ALGO};
        smk_nav[EN[d - SD_SELECT]] = (int16_t)(smk_nav[EN[d - SD_SELECT]] + s);
        return;
    }
    if (d == SD_MASTER)
        smk_master = clamp(smk_master + s * 24, 0, 1023);
    else if (d == SD_OITAVA) {
        char b[6];
        song.octave = (int8_t)clamp(song.octave + (s > 0 ? 1 : -1), -3, 3);
        fmt_int(b, song.octave);
        ui_say("OITAVA ", b);
        return;
    } else if (d == SD_VIBRA)
        smk_vibra = clamp(smk_vibra + s * 4, 0, 127);
    else if (d >= SD_KF && d < SD_N) {
        sd_pede(d - SD_KF);
        tracks_edit(0, s);
        sd_larga();
    } else if ((v = sd_valor(d, &pd)) != 0)
        *v = (int16_t)clamp(*v + accel(EN_K1, s, pd->names ? 0 : pd->max - pd->min), pd->min, pd->max);
    if (d == SD_VIBRA) {
        char b[6];
        fmt_int(b, smk_vibra * 100 / 127);
        ui_say("VIBRATO ", b);
    } else if (!ui.msg_t || d < SD_KF || (d - SD_KF != KF_EFEITO && d - SD_KF != KF_FAV))
        sd_diz(d);
}

/* ---- as cores dos pads. 0: a do tipo --- */
static const struct { const char *nome; uint32_t rgb; } SMK_COR[] = {
    {"DO TIPO", 0}, {"BRANCO", 0xFFC8A0}, {"AZUL", 0x0040FF}, {"CÉU", 0x00A0FF}, {"CIANO", 0x00FFB0}, {"VERDE", 0x00FF10}, {"LIMA", 0x90FF00},
    {"AMARELO", 0xFFB000}, {"LARANJA", 0xFF4800}, {"VERMELHO", 0xFF0000}, {"ROSA", 0xFF0050}, {"ROXO", 0xA000FF}, {"APAGADO", 0}};
#define SMK_NCOR NELEM(SMK_COR)
static const uint8_t SMK_COR_TIPO[PT_NTIPO] = {12, 1, 2, 4, 11, 8};
UI_SMALL static uint32_t smk_cor_de(const smk_pad_t *c)
{
    return SMK_COR[c->cor && c->cor < SMK_NCOR ? c->cor : SMK_COR_TIPO[c->tipo % PT_NTIPO]].rgb;
}

/* ---- de fábrica --- */
static const uint8_t SMK_FAB_KNOB[2][4] = {{SD_SELECT, SD_SOM, SD_FAIXA, SD_MASTER}, {SD_KF + KF_TEMPO, SD_KF + KF_GERAL, SD_KF + KF_ECO, SD_KF + KF_SALA}};
static const uint8_t SMK_FAB_FADER[2][4] = {{SD_VOL, SD_VOL + 1, SD_VOL + 2, SD_VOL + 3},
                                            {SD_KF + KF_FILTRO, SD_KF + KF_ECO, SD_KF + KF_SALA, SD_KF + KF_GERAL}};
static const uint8_t SMK_FAB_RODA[2] = {SD_ENTORTA, SD_VIBRA};
/* banco A: os 16 tambores, o grave embaixo à esquerda. B: os efeitos de toque. C: as faixas, a música e o som.
 * D: as 16 notas da faixa escolhida, da escala de DÓ */
UI_SMALL static void smk_pad_fabrica(uint32_t b, uint32_t p)
{
    static const uint8_t F[16] = {SF_MUDO, SF_MUDO + 1, SF_MUDO + 2, SF_MUDO + 3, SF_PARTE, SF_PARTE + 1, SF_PARTE + 2, SF_PARTE + 3,
                                  SF_FAIXA, SF_FAIXA + 1, SF_FAIXA + 2, SF_FAIXA + 3, SF_VIRADA, SF_BATE, SF_ECO, SF_SALA};
    static const uint8_t E[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 19, 20, 22, 23};
    static const uint8_t M[16] = {62, 64, 65, 67, 69, 71, 72, 74, 48, 50, 52, 53, 55, 57, 59, 60};
    smk_pad_t *c = &smk_ctl.pad[b % SMK_NBANCO][p & 15u];
    c->cor = 0;
    c->b = 0;
    c->tipo = b == 0u ? PT_TAMBOR : b == 3u ? PT_TECLA : PT_FUNCAO;
    c->a = b == 0u ? (uint8_t)(p ^ 8u) : b == 1u ? E[p & 15u] : b == 2u ? F[p & 15u] : 3u;
    if (b == 3u)
        c->b = M[p & 15u];
    if (b == 1u)
        c->cor = (uint8_t)(p < 8u ? 8u : 7u);
    if (b == 2u)
        c->cor = (uint8_t)(p < 4u ? 9u : p < 8u ? 5u : p < 12u ? 2u : 7u);
}
UI_SMALL static void smk_fabrica(void)
{
    uint32_t b, p;
    memset(&smk_ctl, 0, sizeof smk_ctl);
    smk_ctl.marca = SMK_CTL_MARCA;
    smk_ctl.versao = SMK_CTL_VERSAO;
    smk_ctl.np = P_COUNT;
    smk_ctl.brilho = smk_ctl.toque = 1;
    memcpy(smk_ctl.knob, SMK_FAB_KNOB, sizeof smk_ctl.knob);
    memcpy(smk_ctl.fader, SMK_FAB_FADER, sizeof smk_ctl.fader);
    memcpy(smk_ctl.roda, SMK_FAB_RODA, sizeof smk_ctl.roda);
    for (b = 0; b < SMK_NBANCO; b++)
        for (p = 0; p < 16u; p++)
            smk_pad_fabrica(b, p);
}
/* o que veio da memória, conferido valor por valor. 0: não é nosso, ou é de outra versão */
UI_SMALL static int smk_ctl_confere(smk_ctl_t *c)
{
    uint32_t b, i, k;
    if (c->marca != SMK_CTL_MARCA || c->versao != SMK_CTL_VERSAO || c->np != P_COUNT)
        return 0;
    for (b = 0; b < 2u; b++)
        for (i = 0; i < 4u; i++) {
            if (!sd_serve(c->knob[b][i], 0) || c->knob[b][i] >= SD_N)
                c->knob[b][i] = SMK_FAB_KNOB[b][i];
            if (!sd_serve(c->fader[b][i], 1) || c->fader[b][i] >= SD_N)
                c->fader[b][i] = SMK_FAB_FADER[b][i];
        }
    for (i = 0; i < 2u; i++)
        if (!sd_serve(c->roda[i], 2u + i) || c->roda[i] >= SD_N)
            c->roda[i] = SMK_FAB_RODA[i];
    c->igual &= 1u;
    for (i = 0; i < 2u; i++)
        if (c->roda_fx[i] > PUNCH_NFX)
            c->roda_fx[i] = 0;
    c->luz %= SMK_LUZ_N, c->brilho %= 3u, c->toque %= 3u;
    for (i = 0; i < SMK_NSOM; i++) {
        smk_som_t *s = &c->som[i];
        const engine_t *e;
        s->uso = s->uso == 1u && s->motor < NENGINES;
        if (!s->uso)
            continue;
        e = ENGINES[s->motor];
        s->preset = (uint8_t)(e->npresets ? s->preset % e->npresets : 0u);
        s->bal &= 127u;
        for (k = 0; k < P_COUNT; k++) {
            const param_desc_t *d = k >= P_E0 && k <= P_E7 ? &e->edit[k - P_E0] : tp_desc(s->motor, k);
            s->p[k] = (int8_t)clamp(s->p[k], d->min, d->max);
        }
    }
    for (i = 0; i < SMK_NBANCO * 16u; i++) {
        smk_pad_t *p = &c->pad[i / 16u][i & 15u];
        int bom = p->tipo < PT_NTIPO && p->cor < SMK_NCOR;
        bom = bom && (p->tipo != PT_TAMBOR || p->a < 16u) && (p->tipo != PT_NOTA || p->a < SMK_NSOM) && (p->tipo != PT_TECLA || (p->a < 4u && p->b < 128u)) &&
              (p->tipo != PT_SOM || (p->a < NENGINES && p->b < ENGINES[p->a % NENGINES]->npresets)) && (p->tipo != PT_FUNCAO || p->a < SF_N);
        if (!bom)
            p->tipo = PT_VAZIO, p->a = p->b = p->cor = 0;
    }
    return 1;
}

/* ---- os nomes das funções dos pads --- */
static const char *const SF_NOME[SF_N - SF_MUDO] = {
    "MUDO 1", "MUDO 2", "MUDO 3", "MUDO 4", "SOLO 1", "SOLO 2", "SOLO 3", "SOLO 4", "VIRADA", "VIRA NO FIM", "BATE TEMPO", "PARTE A", "PARTE B",
    "PARTE C", "PARTE D", "PLAY", "REC", "FAIXA 1", "FAIXA 2", "FAIXA 3", "FAIXA 4", "SOM +", "SOM -", "OITAVA +", "OITAVA -", "DESFAZ", "REFAZ",
    "JOGA ECO", "JOGA SALA", "CRESCE", "DESCE"};
UI_SMALL static const char *sf_nome(uint32_t f) { return f < PUNCH_NFX ? RI_TOQUE[f] : f < SF_N ? SF_NOME[f - SF_MUDO] : ""; }
UI_SMALL static void smk_nota_nome(uint32_t n, char *b)                    /* "DÓ# 4"; dó central = DÓ 4 */
{
    str_cpy(b, N_NOTE[n % 12u], 6);
    str_cpy(b + str_len(b), " ", 2);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}
UI_SMALL static uint32_t smk_banco_de(uint32_t e, uint32_t pr)             /* o lugar em BANK do som (motor, preset) */
{
    uint32_t i;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e == e && bank_pi[i] == pr)
            return i;
    return 0;
}
UI_SMALL static void smk_som_nome(uint32_t e, uint32_t pr, char *b)        /* b: 13 */
{
    const engine_t *g = ENGINES[e % NENGINES];
    str_cpy(b, g->npresets ? g->presets[pr % g->npresets].name : "", 13);
}
UI_SMALL static void smk_pad_diz(const smk_pad_t *c, char *b)              /* o que o pad faz, curto (b: 24) */
{
    b[0] = 0;
    switch (c->tipo) {
    case PT_TAMBOR: str_cpy(b, ri_tambor(c->a & 15u), 14); break;
    case PT_NOTA:
        smk_som_nome(smk_ctl.som[c->a % SMK_NSOM].motor, smk_ctl.som[c->a % SMK_NSOM].preset, b);
        str_cpy(b + str_len(b), " ", 2);
        smk_nota_nome(c->b & 127u, b + str_len(b));
        break;
    case PT_TECLA: smk_nota_nome(c->b & 127u, b); break;
    case PT_SOM: smk_som_nome(c->a, c->b, b); break;
    case PT_FUNCAO: str_cpy(b, sf_nome(c->a), 14); break;
    default: str_cpy(b, "SEM FUNÇÃO", 14); break;
    }
}

/* ---- guardar o som da faixa num dos oito lugares: o mesmo, se já está lá. -1: cheio --- */
UI_SMALL static int32_t smk_som_guarda(void)
{
    static smk_som_t n SMK_BAIXA;
    const track_t *t = TSOM;
    uint32_t i, j, usados = 0;
    memset(&n, 0, sizeof n);
    n.uso = 1, n.motor = t->eng_req, n.preset = t->preset, n.bal = t->bal;
    for (i = 0; i < P_COUNT; i++)
        n.p[i] = (int8_t)clamp(t->p[i], -128, 127);
    n.p[P_MUTE] = n.p[P_AMODE] = n.p[P_AHOLD] = 0;
    for (i = 0; i < SMK_NBANCO * 16u; i++)
        if (smk_ctl.pad[i / 16u][i & 15u].tipo == PT_NOTA)
            usados |= 1u << smk_ctl.pad[i / 16u][i & 15u].a;
    for (i = 0; i < SMK_NSOM; i++)
        if (smk_ctl.som[i].uso && !memcmp(&smk_ctl.som[i], &n, sizeof n))
            return (int32_t)i;
    for (j = 0; j < SMK_NSOM && ((usados >> j) & 1u); j++)
        ;
    if (j == SMK_NSOM)
        return -1;
    fm1_irq_off();
    if ((smk_nota_de & 0x7Fu) == j + 1u)
        smk_nota_de = 0xFFu;                                   /* (o lugar mudou: o próximo toque o põe de novo) */
    smk_ctl.som[j] = n;
    fm1_irq_on();
    return (int32_t)j;
}

/* ---- a tela --- */
enum { CT_PAD = 0, CT_KNOB = 16, CT_FADER = 20, CT_RODA = 24, CT_GERAL = 26 };
static struct {
    uint8_t sel, volta, fab;                                   /* o escolhido; o de antes de GERAL; o que FÁBRICA vai fazer (0: nada) */
    uint8_t mudou, seguro, pego;                                     /* há o que guardar; pad + 1 que espera a tecla */
    uint8_t era_f[4];
    uint32_t t0, sel_t;                                        /* quando a tela abriu; quando a escolha mudou */
    uint16_t era_r[2];
    uint64_t teclas;
} ct SMK_BAIXA;
static int ct_shown(void)
{
    return home_n == 3u && !ui.home && cur_page()->scope == SC_TRK && !ui.menu && !vis_on && !cam_on && !kp_on && !rec_wait && !ft_on && !aj_shown();
}
UI_SMALL static void ct_escolhe(uint32_t s)
{
    if (s != ct.sel)
        ct.sel_t = fm1_ms, ct.fab = 0;
    ct.sel = (uint8_t)s;
}
UI_SMALL static void ct_banco(uint32_t s)                      /* KNOB BANK ou FADER BANK: mostra um do banco que entrou */
{
    if (ct.sel < s || ct.sel >= s + 4u)
        ct_escolhe(s);
}
UI_SMALL static void ct_abre(void)
{
    uint32_t i;
    home_vai(3);
    ct.t0 = fm1_ms;
    ct.fab = 0;
    if (ct.sel == CT_GERAL)
        ct.sel = 0;
    for (i = 0; i < 4u; i++)
        ct.era_f[i] = fm1_in.slider[i];
    ct.era_r[0] = fm1_in.roda[0], ct.era_r[1] = fm1_in.roda[1];
    ct.teclas = fm1_in.keys;
}
UI_SMALL static void ct_geral(void)                            /* PARA: os ajustes gerais, e de volta */
{
    if (ct.sel == CT_GERAL)
        ct_escolhe(ct.volta);
    else
        ct.volta = ct.sel, ct_escolhe(CT_GERAL);
    ui.force = 1;
}
UI_SMALL static uint8_t *ct_destino(uint32_t *q)               /* o byte do knob, fader ou roda escolhido */
{
    *q = ct.sel < CT_FADER ? 0u : ct.sel < CT_RODA ? 1u : 2u;
    return !*q ? &smk_ctl.knob[smk_banco_k][ct.sel - CT_KNOB] : *q == 1u ? &smk_ctl.fader[smk_banco_f][ct.sel - CT_FADER] : &smk_ctl.roda[ct.sel - CT_RODA];
}
UI_SMALL static void ct_nota(uint32_t p, uint32_t k)           /* pad p seguro + tecla k (0: F3; 27 a 36 as pontas) */
{
    smk_pad_t n = smk_ctl.pad[smk_pad_banco][p];
    if (is_drum(TSEL)) {
        n.tipo = PT_TAMBOR, n.a = (uint8_t)lane_of_key(k), n.b = 0;
    } else {
        uint32_t m = kb_map(TSEL, k);
        int32_t s;
        if (m == KB_SILENT)
            return;
        s = smk_som_guarda();
        if (s < 0) {
            ui_message("JÁ HÁ 8 SONS EM PADS");
            return;
        }
        n.b = (uint8_t)(m | (n.tipo == PT_NOTA ? n.b & 128u : 0u));
        n.tipo = PT_NOTA, n.a = (uint8_t)s;
    }
    fm1_irq_off();
    smk_pad_toca(p, 0);
    smk_ctl.pad[smk_pad_banco][p] = n;
    smk_pad_toca(p, 100);                                      /* (e já soa) */
    fm1_irq_on();
    ct.pego = 1;
    ct.mudou = 1;
}
UI_SMALL static void ct_tipo(smk_pad_t *c, int32_t s)
{
    uint32_t t = (uint32_t)clamp(c->tipo + (s > 0 ? 1 : -1), 0, PT_NTIPO - 1), nota = last_note < 128u && last_note ? last_note : 60u;
    int32_t g;
    if (t == c->tipo)
        return;
    c->a = c->b = 0;
    c->tipo = (uint8_t)t;
    if (t == PT_TAMBOR)
        c->a = (uint8_t)((ct.sel & 15u) ^ 8u);
    else if (t == PT_NOTA) {
        g = is_drum(TSEL) ? -2 : smk_som_guarda();
        if (g < 0) {
            c->tipo = PT_NOTA, c->a = 0, c->b = (uint8_t)nota;
            ui_message(g == -1 ? "JÁ HÁ 8 SONS EM PADS" : "ESCOLHA UMA FAIXA 1 A 3");
        } else
            c->a = (uint8_t)g, c->b = (uint8_t)nota;
    } else if (t == PT_TECLA)
        c->a = 3, c->b = (uint8_t)nota;
    else if (t == PT_SOM && !is_drum(TSEL))
        c->a = TSOM->eng_req, c->b = TSOM->preset;
}
static const uint8_t SF_GRUPO[] = {0, 4, 8, 16, SF_MUDO, SF_SOLO, SF_VIRADA, SF_PARTE, SF_PLAY, SF_FAIXA, SF_SOMMAIS, SF_DESFAZ, SF_ECO, SF_CRESCE};
UI_SMALL static void ct_gira_pad(uint32_t k, int32_t s)
{
    smk_pad_t *v = &smk_ctl.pad[smk_pad_banco][ct.sel & 15u], n = *v;
    uint32_t i;
    s = s > 0 ? 1 : -1;
    if (!k)
        ct_tipo(&n, s);
    else if (k == 3u)
        n.cor = (uint8_t)clamp(n.cor + s, 0, (int32_t)SMK_NCOR - 1);
    else
        switch (n.tipo) {
        case PT_TAMBOR:
            n.a = (uint8_t)clamp(n.a + s, 0, 15);
            break;
        case PT_NOTA:
            if (k == 1u)
                n.b = (uint8_t)((n.b & 128u) | (uint32_t)clamp((n.b & 127) + s, 12, 119));
            else
                n.b = (uint8_t)((n.b & 127u) | (s < 0 ? 128u : 0u));
            break;
        case PT_TECLA:
            if (k == 1u)
                n.a = (uint8_t)clamp(n.a + s, 0, 3);
            else
                n.b = (uint8_t)clamp(n.b + s, 12, 119);
            break;
        case PT_SOM:
            i = smk_banco_de(n.a, n.b);
            if (k == 2u)
                i = (uint32_t)clamp((int32_t)i + s, 0, (int32_t)NBANK - 1);
            else {
                uint32_t g = BANK[i].kind;
                if (s > 0) {
                    while (i + 1u < NBANK && BANK[i].kind == g)
                        i++;
                } else {
                    while (i && BANK[i].kind == g)
                        i--;
                    for (g = BANK[i].kind; i && BANK[i - 1u].kind == g; i--)
                        ;
                }
            }
            n.a = BANK[i].e, n.b = bank_pi[i];
            break;
        case PT_FUNCAO:
            if (k == 2u)
                n.a = (uint8_t)clamp(n.a + s, 0, SF_N - 1);
            else if (s > 0) {
                for (i = 0; i + 1u < NELEM(SF_GRUPO) && SF_GRUPO[i] <= n.a; i++)
                    ;
                n.a = SF_GRUPO[i] > n.a ? SF_GRUPO[i] : n.a;
            } else {
                for (i = NELEM(SF_GRUPO) - 1u; i && SF_GRUPO[i] >= n.a; i--)
                    ;
                n.a = SF_GRUPO[i];
            }
            break;
        default:
            break;
        }
    if (!memcmp(&n, v, sizeof n))
        return;
    fm1_irq_off();
    if (k != 3u)
        smk_pad_toca(ct.sel & 15u, 0);                         /* (o que soava acaba como começou) */
    *v = n;
    if (n.tipo == PT_TAMBOR && k && k != 3u && !song.playing)
        audition_req(1u << n.a, 0u);
    fm1_irq_on();
    ct.mudou = 1;
}
UI_SMALL static void ct_fabrica(void)
{
    static const char *const D[4] = {"", "ESTE DE FÁBRICA", "PADS DE FÁBRICA", "TUDO DE FÁBRICA"};
    uint32_t p, q, i = ct.volta;
    fm1_irq_off();
    for (p = 0; p < 16u; p++)
        smk_pad_toca(p, 0);
    if (ct.fab == 1u) {
        if (i < CT_KNOB)
            smk_pad_fabrica(smk_pad_banco, i);
        else if (i < CT_GERAL) {
            uint32_t era = ct.sel;
            uint8_t *d;
            ct.sel = (uint8_t)i;
            d = ct_destino(&q);
            if (i == CT_RODA)
                smk_ctl.roda_fx[0] = smk_ctl.roda_fx[1] = 0;
            *d = !q ? SMK_FAB_KNOB[smk_banco_k][i - CT_KNOB] : q == 1u ? SMK_FAB_FADER[smk_banco_f][i - CT_FADER] : SMK_FAB_RODA[i - CT_RODA];
            ct.sel = (uint8_t)era;
        }
    } else if (ct.fab == 2u) {
        for (p = 0; p < 16u; p++)
            smk_pad_fabrica(smk_pad_banco, p);
    } else
        smk_fabrica();
    fm1_irq_on();
    ui_message(D[ct.fab & 3u]);
    ct.fab = 0;
    ct.mudou = 1;
}
/* a tela aberta, sem camada nenhuma: tudo o que se mexe chega aqui antes de fazer a função dele */
UI_SMALL __attribute__((noinline)) static void ct_input(uint32_t pressed, uint32_t home, uint32_t tocados, const int16_t *extra)
{
    uint32_t i, b;
    int32_t s;
    if (home == 1u /* BT_TAP (ui_input.c) */) {
        go_home();
        return;
    }
    for (i = 0; i < 16u; i++)
        if ((tocados >> i) & 1u)
            ct_escolhe(i);
    for (i = 0; i < 4u; i++) {
        int32_t f = fm1_in.slider[i];
        if (extra[i])
            ct_escolhe(CT_KNOB + i);
        if (f > ct.era_f[i] + 3 || f < ct.era_f[i] - 3)
            ct.era_f[i] = (uint8_t)f, ct_escolhe(CT_FADER + i);
    }
    for (i = 0; i < 2u; i++) {
        int32_t r = fm1_in.roda[i];
        if (r > ct.era_r[i] + 24 || r < ct.era_r[i] - 24)
            ct.era_r[i] = (uint16_t)r, ct_escolhe(CT_RODA + i);
    }
    {   /* pad seguro + tecla */
        uint64_t novas = fm1_in.keys & ~ct.teclas;
        ct.teclas = fm1_in.keys;
        for (i = 0; i < 16u && !((smk_pad_seguros >> i) & 1u); i++)
            ;
        ct.seguro = (uint8_t)(i < 16u ? i + 1u : 0u);
        ct.pego &= ct.seguro != 0u;
        if (i < 16u && novas)
            for (b = 0; b < FM1_NKEY; b++)
                if ((novas >> b) & 1u) {
                    ct_escolhe(i);
                    ct_nota(i, b < SMK_TECLA_F3 ? b + 32u : b - SMK_TECLA_F3);
                    break;
                }
    }
    if (pressed >> panel.btn[B_PLAY] & 1u)
        toca_ou_para();
    if (pressed >> panel.btn[B_ENV] & 1u)
        open_family(FAM_ENV);
    if (pressed >> panel.btn[B_LFO] & 1u)
        open_family(FAM_LFO);
    if (ct.sel == CT_GERAL && ct.fab && (pressed >> panel.btn[B_OCTUP] & 1u))
        ct_fabrica();
    else if (pressed & (1u << panel.btn[B_OCTDN] | 1u << panel.btn[B_OCTUP]))
        song.octave = (int8_t)clamp(song.octave + (pressed >> panel.btn[B_OCTUP] & 1u ? 1 : -1), -3, 3);
    for (i = 0; i < 4u; i++) {
        if (!(s = panel_enc(EN_K1 + i)))
            continue;
        ui.hot_col = (uint8_t)i, ui.hot_t = 40;
        if (ct.sel < CT_KNOB)
            ct_gira_pad(i, s);
        else if (ct.sel < CT_GERAL) {
            uint8_t *d;
            if ((i == 1u || i == 2u) && ct.sel == CT_RODA) {   /* K2 e K3: os efeitos de FX + PITCH */
                smk_ctl.roda_fx[i - 1u] = (uint8_t)(clamp((int32_t)smk_roda_fx(i - 1u) + (s > 0 ? 1 : -1), 0, (int32_t)PUNCH_NFX - 1) + 1);
                ct.mudou = 1;
            }
            if (i)
                continue;
            d = ct_destino(&b);
            *d = (uint8_t)sd_anda(*d, s, b + (ct.sel == CT_RODA + 1u));
            ct.mudou = 1;
        } else if (i == 3u)
            ct.fab = (uint8_t)clamp(ct.fab + (s > 0 ? 1 : -1), 0, 3);
        else if (i == 1u) {                                    /* FORÇA: NÃO, LEVE, NORMAL, FIRME */
            int32_t f = clamp((smk_ctl.igual ? 0 : smk_ctl.toque + 1) + (s > 0 ? 1 : -1), 0, 3);
            smk_ctl.igual = !f;
            if (f)
                smk_ctl.toque = (uint8_t)(f - 1);
            ct.mudou = 1;
        } else {
            uint8_t *d = i == 0u ? &smk_ctl.luz : &smk_ctl.brilho;
            *d = (uint8_t)clamp(*d + (s > 0 ? 1 : -1), 0, 2);
            ct.mudou = 1;
        }
    }
    enc_drop();
}

/* ---- o desenho: o teclado inteiro, no lugar em que cada coisa está --- */
#define CT_PX(p) (57 + ((int32_t)(p) & 7) * 16)
#define CT_PY(p) ((p) < 8u ? 62 : 78)
UI_SMALL static void ct_pad(uint32_t p, int32_t dy)
{
    const smk_pad_t *c = &smk_ctl.pad[smk_pad_banco][p];
    int32_t x = CT_PX(p), y = CT_PY(p) + dy;
    uint32_t cor = ct.sel == p ? T_A : T_B, on = (smk_pad_aceso >> p) & 1u;
    if (on) {
        tl_r(x - 1, y - 1, 15, 15, cor);
        return;
    }
    if (ct.sel == p)
        tl_r(x, y, 13, 13, T_A), cor = T_B;
    else
        tl_moldura(x, y, 13, 13, c->tipo ? T_B : T_CZ);
    switch (c->tipo) {                                         /* um sinal para cada tipo */
    case PT_TAMBOR: tl_disco(x + 6, y + 6, 3, cor); break;
    case PT_NOTA: tl_r(x + 7, y + 3, 1, 6, cor), tl_r(x + 4, y + 8, 4, 2, cor), tl_r(x + 7, y + 3, 3, 2, cor); break;
    case PT_TECLA: tl_r(x + 4, y + 3, 2, 7, cor), tl_r(x + 7, y + 3, 2, 7, cor); break;
    case PT_SOM: tl_r(x + 3, y + 6, 2, 3, cor), tl_r(x + 6, y + 3, 1, 7, cor), tl_r(x + 8, y + 5, 2, 4, cor); break;
    case PT_FUNCAO: tl_r(x + 3, y + 6, 7, 1, cor), tl_r(x + 6, y + 3, 1, 7, cor); break;
    default: break;
    }
}
UI_SMALL __attribute__((noinline)) static void ct_desenho(void)
{
    int32_t i, k, x, u = clamp((int32_t)(ce.t - ct.t0) * 256 / 420, 0, 256), dy = (256 - rod_ex(u)) * 40 / 256, y0 = 30 + dy;
    uint32_t c;
    tl_moldura(1, y0, 238, 122, T_CZ);
    for (i = 0; i < 2; i++) {                                  /* as rodas */
        c = ct.sel == CT_RODA + (uint32_t)i ? T_A : T_B;
        x = 7 + i * 10;
        tl_moldura(x, y0 + 7, 8, 28, c);
        tl_r(x + 2, y0 + (i ? 30 - smk_roda_x[1] * 20 / 127 : 20 - smk_roda_x[0] * 10 / 8192), 4, 3, c);
    }
    tl_rd(29, y0 + 7, 22, 22, T_CZ, 6);                        /* a tela, e nela esta mesma tela */
    tl_moldura(29, y0 + 7, 22, 22, ct.sel == CT_GERAL ? T_A : T_CZ);
    if (ct.sel == CT_GERAL)
        tl_r(33, y0 + 22, 14, 3, T_A);
    for (i = 0; i < 6; i++)                                    /* os botões da esquerda: KNOB BANK, FADER BANK, < >, OCT- OCT+ */
        tl_r(29 + (i & 1) * 12, y0 + 33 + i / 2 * 7, 10, 3, (!i && smk_banco_k) || (i == 1 && smk_banco_f) ? T_A : T_CZ);
    for (k = 0; k < 8; k++) {                                  /* os knobs */
        c = k > 3 && ct.sel == CT_KNOB + (uint32_t)k - 4u ? T_A : k < 4 && ce.mexe == k ? T_A : k < 4 ? T_CZ : T_B;
        x = 63 + k * 16;
        tl_aro2(x, y0 + 15, 6, 6, 2, c, 16);
        tl_r(x, y0 + 10, 1, 5, c);
    }
    for (i = 0; i < 16; i++)
        ct_pad((uint32_t)i, dy);
    for (i = 0; i < 4; i++) {                                  /* os faders, onde estão */
        c = ct.sel == CT_FADER + (uint32_t)i ? T_A : T_B;
        x = 194 + i * 12;
        tl_r(x, y0 + 7, 1, 30, c == T_A ? T_A : T_CZ);
        tl_r(x - 4, y0 + 34 - (int32_t)fm1_in.slider[i] * 26 / 127, 9, 4, c);
    }
    for (i = 0; i < 12; i++) {                                 /* os doze botões da direita */
        c = i == 10 && song.playing ? T_B : T_CZ;
        tl_r(190 + i % 6 * 8, y0 + 44 + i / 6 * 9, 6, 4, c);
    }
    for (i = 0; i < 22; i++) {                                 /* as 37 teclas: de dó a dó, três oitavas */
        static const uint8_t W[7] = {0, 2, 4, 5, 7, 9, 11};
        int on = (int)(fm1_in.keys >> (i / 7 * 12 + W[i % 7]) & 1u);
        x = 5 + i * 21 / 2;
        if (on)
            tl_r(x, y0 + 70, 9, 46, ct.seguro ? T_A : T_B);
        else
            tl_moldura(x, y0 + 70, 10, 46, T_B);
    }
    for (i = 0; i < 36; i++)
        if (0x54A >> i % 12 & 1) {
            static const uint8_t BX[12] = {0, 0, 0, 1, 0, 0, 3, 0, 4, 0, 5, 0};
            x = 5 + (i / 12 * 7 + BX[i % 12] + 1) * 21 / 2 - 3;
            tl_r(x - 1, y0 + 70, 7, 29, T_P);
            tl_r(x, y0 + 70, 5, 28, fm1_in.keys >> i & 1u ? ct.seguro ? T_A : T_CZ : T_B);
        }
}
UI_SMALL __attribute__((noinline)) static void ct_draw(void)
{
    static const char *const T[PT_NTIPO] = {"VAZIO", "TAMBOR", "NOTA", "FAIXA", "TROCA SOM", "FUNÇÃO"};
    static const char *const L[SMK_LUZ_N] = {"TEMPO", "FAIXAS", "PARADA"}, *const B[3] = {"BAIXO", "MÉDIO", "ALTO"};
    static const char *const Q[4] = {"NÃO", "LEVE", "NORMAL", "FIRME"}, *const F[4] = {"NÃO", "ESTE", "16 PADS", "TUDO"};
    static const char *const FX[4] = {"FAIXA 1", "FAIXA 2", "FAIXA 3", "ESCOLHIDA"}, *const FE[2] = {"SIM", "NÃO"};
    static const char *const G[] = {"LOOPS", "PARADAS", "FILTROS", "MAIS", "MUDO", "SOLO", "RITMO", "PARTES", "TRANSPORTE", "FAIXA", "SOM", "DESFAZER",
                                    "ENVIOS", "ENERGIA"};
    char a[24], b[24];
    uint32_t q, i;
    ct_desenho();
    a[0] = 0;
    if (ct.sel < CT_KNOB) {
        const smk_pad_t *c = &smk_ctl.pad[smk_pad_banco][ct.sel];
        str_cpy(a, "PAD ", 6);
        fmt_int(a + 4, (int32_t)ct.sel + 1);
        str_cpy(a + str_len(a), "  A", 5);
        a[str_len(a) - 1u] = (char)('A' + smk_pad_banco);
        smk_pad_diz(c, b);
        rod_texto(0, "TIPO", T[c->tipo % PT_NTIPO]);
        rod[0].n = PT_NTIPO, rod[0].k = c->tipo;
        switch (c->tipo) {
        case PT_TAMBOR:
            rod_texto(1, "SOM", ri_tambor(c->a & 15u));
            rod[1].n = 16, rod[1].k = c->a & 15u;
            break;
        case PT_NOTA:
        case PT_TECLA: {
            char n[12];
            smk_nota_nome(c->b & 127u, n);
            if (c->tipo == PT_NOTA) {
                rod_num(1, "NOTA", c->b & 127, 12, 119);
                str_cpy(rod[1].v, n, sizeof rod[1].v);
                rod_texto(2, "EFEITOS", FE[c->b >> 7]);
                rod[2].n = 2, rod[2].k = c->b >> 7;
            } else {
                rod_texto(1, "FAIXA", FX[c->a & 3u]);
                rod[1].n = 4, rod[1].k = c->a & 3u;
                rod_num(2, "NOTA", c->b & 127, 12, 119);
                str_cpy(rod[2].v, n, sizeof rod[2].v);
            }
            break;
        }
        case PT_SOM:
            i = smk_banco_de(c->a, c->b);
            rod_texto(1, "GRUPO", PT_GRUPO[BANK[i].kind % BK_N]);
            rod_num(2, "SOM", (int32_t)i, 0, (int32_t)NBANK - 1);
            str_cpy(rod[2].v, BANK[i].name, sizeof rod[2].v);
            break;
        case PT_FUNCAO:
            for (i = NELEM(SF_GRUPO) - 1u; SF_GRUPO[i] > c->a; i--)
                ;
            rod_texto(1, "GRUPO", G[i]);
            rod[1].n = NELEM(SF_GRUPO), rod[1].k = (uint8_t)i;
            rod_num(2, "QUAL", c->a, 0, SF_N - 1);
            str_cpy(rod[2].v, sf_nome(c->a), sizeof rod[2].v);
            break;
        default:
            break;
        }
        rod_texto(3, "COR", SMK_COR[c->cor % SMK_NCOR].nome);
        rod[3].n = SMK_NCOR, rod[3].k = c->cor;
    } else if (ct.sel < CT_GERAL) {
        static const char *const N[3] = {"KNOB K", "FADER ", "RODA "}, *const R[2] = {"RODA ESQUERDA", "RODA DIREITA"};
        uint32_t d = *ct_destino(&q);
        if (q == 2u)
            str_cpy(a, R[ct.sel - CT_RODA], sizeof a);
        else {
            str_cpy(a, N[q], 8);
            fmt_int(a + str_len(a), (int32_t)(q ? ct.sel - CT_FADER + 1u : ct.sel - CT_KNOB + 5u));
            str_cpy(a + str_len(a), (q ? smk_banco_f : smk_banco_k) ? "  BANCO 2" : "  BANCO 1", 10);
        }
        str_cpy(b, sd_nome(d), sizeof b);
        rod_num(0, "FAZ", (int32_t)d, 0, SD_N - 1);
        str_cpy(rod[0].v, sd_nome(d), sizeof rod[0].v);
        for (i = 0; i < 2u && ct.sel == CT_RODA; i++) {
            static const char *const S[2] = {"FX CIMA", "FX BAIXO"};
            rod_num(1u + i, S[i], (int32_t)smk_roda_fx(i), 0, PUNCH_NFX - 1);
            str_cpy(rod[1u + i].v, RI_TOQUE[smk_roda_fx(i)], sizeof rod[0].v);
        }
        if (ct.sel >= CT_RODA) {
            char n[14];
            int32_t p;
            if (smk_roda_texto(ct.sel - CT_RODA, n, &p))
                rod_texto(3, "AGORA", n);
        }
    } else {
        str_cpy(a, "AJUSTES", sizeof a);
        str_cpy(b, ct.fab ? "OCT+ CONFIRMA" : "PARA: VOLTA", sizeof b);
        rod_texto(0, "LUZ", L[smk_ctl.luz % 3u]), rod[0].n = 3, rod[0].k = smk_ctl.luz;
        i = smk_ctl.igual ? 0u : smk_ctl.toque % 3u + 1u;
        rod_texto(1, "FORÇA", Q[i]), rod[1].n = 4, rod[1].k = (uint8_t)i;
        rod_texto(2, "BRILHO", B[smk_ctl.brilho % 3u]), rod[2].n = 3, rod[2].k = smk_ctl.brilho;
        rod_texto(3, "FÁBRICA", F[ct.fab & 3u]), rod[3].n = 4, rod[3].k = ct.fab;
    }
    ch_pag = NPAGES + 19u;
    if (ui.msg_t)
        ;                                                      /* (a tira do recado ocupa a linha de cima) */
    else if (ce.t - ct.t0 < 1400u && !aj.on)
        tl_g("CONTROLES", 121, 8, T_B, 2, 1);                  /* ao entrar: o nome da tela no lugar da linha de cima */
    else {
        tl_alto(a, 3, 8, T_B, 0);
        tl_alto(ct.seguro && !ct.pego && ce.t - ct.sel_t > 600u ? "TOQUE UMA TECLA" : b, 237, 8, ct.seguro ? T_A : T_B, 2);
    }
    tl_r(0, 156, 240, 84, T_P);
    if (ct.sel < CT_KNOB)
        tl_g("SEGURE O PAD E TOQUE UMA TECLA", 121, 160, T_CZ, 1, 1);
    else if (ct.sel < CT_RODA)
        tl_g(ct.sel < CT_FADER ? "KNOB BANK: O OUTRO BANCO" : "FADER BANK: O OUTRO BANCO", 121, 160, T_CZ, 1, 1);
    else if (ct.sel < CT_GERAL)
        tl_g(ct.sel == CT_RODA ? "K2 E K3: COM FX SEGURO" : "GIRE K1: O QUE ELA FAZ", 121, 160, T_CZ, 1, 1);
    else
        tl_g("VALE PARA TODA MÚSICA", 121, 160, T_CZ, 1, 1);
    rodape(NPAGES + (ct.sel < CT_KNOB ? 19u : ct.sel < CT_GERAL ? 21u : 22u));
}
