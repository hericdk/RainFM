/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 PRO: o que cada controle faz (a HOME CONTROLES, smk37_controles.c), guardado no aparelho (smk37_partida.c).
 * Incluído por felucca.c antes de fx.c. A tela escreve, a interrupção do som lê. */
#pragma once
#define SMK_NBANCO 4u             /* bancos de pads, A a D */
#define SMK_NSOM 8u               /* sons diferentes nos pads NOTA */
enum { PT_VAZIO, PT_TAMBOR, PT_NOTA, PT_TECLA, PT_SOM, PT_FUNCAO, PT_NTIPO };
/* a: TAMBOR o som (0..15) | NOTA o lugar em som[] | TECLA a faixa (0..2, 3 a escolhida) | SOM o motor | FUNÇÃO qual (SF_*)
 * b: NOTA e TECLA a nota (NOTA: + 128, sem efeitos) | SOM o preset */
typedef struct { uint8_t tipo, a, b, cor; } smk_pad_t;
typedef struct { uint8_t uso, motor, preset, bal; int8_t p[P_COUNT]; } smk_som_t;     /* uso 0: livre */
enum { SMK_LUZ_TEMPO, SMK_LUZ_FAIXAS, SMK_LUZ_PARADA, SMK_LUZ_N };
#define SMK_CTL_MARCA 0x4C54u     /* "TL" */
#define SMK_CTL_VERSAO 1u
typedef struct {
    uint16_t marca;
    uint8_t versao, np;           /* np: P_COUNT de quem gravou */
    uint8_t knob[2][4], fader[2][4], roda[2], luz, brilho, toque;    /* knob: K5..K8, dois bancos; toque: 0 LEVE, 1 NORMAL, 2 FIRME */
    uint8_t igual, roda_fx[2];    /* (eram zeros na 1.0) igual: 1 = os pads tocam sempre com a mesma força; FX seguro + a roda: efeito + 1, para cima e para baixo (0: SMK_RODA_FAB) */
    smk_pad_t pad[SMK_NBANCO][16];                             /* na ordem de leitura: 0..7 a fila de cima, 8..15 a de baixo */
    smk_som_t som[SMK_NSOM];
} smk_ctl_t;
#define SMK_BAIXA __attribute__((section(".lowram")))           /* a memória que sobra abaixo da RAM (app.ld) */
static smk_ctl_t smk_ctl SMK_BAIXA;
_Static_assert(sizeof(smk_ctl_t) == 884u, "CONTROLES: a cópia guardada pela 1.0 continua valendo");
static const uint8_t SMK_RODA_FAB[2] = {1, 6};                 /* LOOP 8 e FREIO (punch.c PX_*) */
UI_SMALL static uint32_t smk_roda_fx(uint32_t i) { return smk_ctl.roda_fx[i] ? smk_ctl.roda_fx[i] - 1u : SMK_RODA_FAB[i]; }
#define SMK_KB_RODA 0x80000000u   /* punch.keybit: quem segura o efeito é a roda */
#define SMK_EV 0xF0u              /* uma trava livre da bateria com este parâmetro: um toque de pad NOTA gravado (smk37_pads.c) */
static volatile uint8_t smk_thr;                               /* ECO e SALA lançados pelos pads (como thr_req, fx.c) */
static volatile uint8_t smk_ctl_tela;                          /* na HOME CONTROLES, um pad seguro espera a tecla: a tecla não toca */
static volatile uint8_t smk_pad_banco;                         /* o banco de pads de agora */

/* ---- o som dos pads NOTA. Usa o lugar do som da mão direita (TMAO) enquanto nenhuma faixa está dividida, e o devolve antes
 * de dividir, guardar o projeto ou mostrar DUAS MÃOS. Com uma faixa dividida, o pad toca a nota dele na faixa escolhida */
static struct { uint8_t eng, preset, user, bal, tem; int16_t p[P_COUNT]; } smk_mao SMK_BAIXA;     /* o som da direita, guardado à parte (tem: vale) */
static volatile uint8_t smk_nota_de;                           /* o som de pad que está em TMAO: lugar + 1 (+ 0x80 sem efeitos); 0: o da mão direita */
static void smk_troca_som(uint32_t eng, uint32_t preset, uint32_t user, uint32_t bal)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (TMAO->v[i].gate)
            TMAO->v[i].gate = 0, TMAO->v[i].stage = 3;
    TMAO->nmono = 0, TMAO->mono_note = 0;
    TMAO->eng_req = (uint8_t)eng, TMAO->preset = (uint8_t)preset, TMAO->user = (uint8_t)user, TMAO->bal = (uint8_t)bal;
}
static void smk_antes(void)                                    /* (como sound_change: o que soa some com o som antigo) */
{
    if (!TMAO->pold) {
        memcpy(TMAO->p_old, TMAO->p, sizeof TMAO->p_old);
        __asm__ volatile("" ::: "memory");
        TMAO->pold = 1;
    }
}
static void smk_mao_volta(void)                                /* do laço principal: o som da mão direita de volta */
{
    if (!smk_nota_de)
        return;
    fm1_irq_off();
    if (smk_nota_de && smk_mao.tem) {
        smk_antes();
        memcpy(TMAO->p, smk_mao.p, sizeof TMAO->p);
        smk_troca_som(smk_mao.eng, smk_mao.preset, smk_mao.user, smk_mao.bal);
        fm6_track_loaded(TMAO);
    }
    smk_nota_de = 0;
    fm1_irq_on();
}
static void smk_nota_poe(uint32_t s, uint32_t seco)            /* no contexto do som: o som s em TMAO */
{
    const smk_som_t *g = &smk_ctl.som[s % SMK_NSOM];
    uint32_t i, q = (s % SMK_NSOM + 1u) | (seco ? 0x80u : 0u);
    if (smk_nota_de == q)
        return;
    if (!smk_nota_de) {
        smk_mao.eng = TMAO->eng_req, smk_mao.preset = TMAO->preset, smk_mao.user = TMAO->user, smk_mao.bal = TMAO->bal;
        memcpy(smk_mao.p, TMAO->p, sizeof smk_mao.p);
        smk_mao.tem = 1;
    }
    smk_antes();
    for (i = 0; i < P_COUNT; i++)
        TMAO->p[i] = g->p[i];
    TMAO->p[P_AMODE] = TMAO->p[P_AHOLD] = TMAO->p[P_MUTE] = 0;
    if (seco)
        TMAO->p[P_DIST] = TMAO->p[P_CHOR] = TMAO->p[P_DLY] = TMAO->p[P_REV] = TMAO->p[P_TFLT] = 0;
    smk_troca_som(g->motor % NENGINES, g->preset, 0, g->bal);
    smk_nota_de = (uint8_t)q;
    fm6_track_loaded(TMAO);
}
/* a conferência pelo cabo (smk37_ver.c): botões segurados pelo computador, soltos sozinhos em 3 s */
static uint32_t ver_btn, ver_btn_ms;
static uint8_t smk_trim_usada;                                 /* a calibração de fábrica dos pads e teclas foi lida e vale */
#define VER_BTN() (ver_btn && fm1_ms - ver_btn_ms < 3000u ? ver_btn : (ver_btn = 0))
