/* SPDX-License-Identifier: GPL-3.0-only */
/* chuvaFM: a AJUDA (um item do menu). Um capítulo por botão e por knob do FM-1: em cima o nome dele; no meio a tela de verdade em
 * miniatura, com os knobs mexendo, e o desenho do aparelho com o lugar onde pôr a mão; embaixo, até três linhas curtas.
 * 0.5, etapa 2b: em cima, os 14 botões do FM-1 com o do capítulo aberto em azul; no pé, à esquerda SELECT: 1/3 (a página do capítulo,
 * quando ele tem mais de uma) e à direita OCT- MENU e HOME SAI.
 * Etapa 14: SELECT segue a ordem dos botões de cima, da esquerda para a direita, linha por linha, depois OCT-, OCT+, os knobs e as teclas;
 * OCT- volta ao menu, na AJUDA, e OCT+ não faz nada (os capítulos deles abrem pelo SELECT).
 *   aj_abre()               abre no começo
 *   aj_shown()              está aberta
 *   aj_draw()               desenha a tela toda (chuva_draw a chama)
 *   aj_input(pressed, home, notas) o botão apertado abre o capítulo dele, e de novo a página seguinte; SELECT anda; girar um knob ou
 *                           tocar uma tecla abre o dele; HOME (toque) sai. Antes das camadas: aqui nenhum botão faz outra coisa */
enum { AJ_KNOB = NB, AJ_SEL, AJ_ALGO, AJ_PRE, AJ_MASTER, AJ_TECLA };    /* depois dos 14 botões (panel.c B_*) */
enum { AJ_TOQUE, AJ_SEGURE, AJ_GIRE };                         /* o gesto */
enum { AJ_CAM = 0x60, AJ_MENU = 0x70, AJ_CRIA, AJ_GRAVA, AJ_FEITO, AJ_VISU };  /* telas que não são uma página de PAGES (+ LY_*) */
#define AJ(q, g, c) (uint16_t)((q) | (g) << 5 | (c) << 8)
/* as páginas usadas, na ordem de PAGES (params.c) */
enum { AJP_ENV, AJP_ENVD, AJP_LFO, AJP_LFO2, AJP_LFOD, AJP_FXBAT, AJP_VCO, AJP_FILTRO, AJP_ECO, AJP_ORBITA, AJP_MESTRE, AJP_FX, AJP_SALA,
       AJP_PEDAL, AJP_PMIX, AJP_TEXTURA, AJP_FATIA, AJP_TOM, AJP_SELVCO,
       AJP_ACORDE,
       AJP_EDIT, AJP_EDIT2, AJP_FSOM, AJP_VOZ, AJP_VOZ2, AJP_MESA, AJP_GERAL,
       AJP_MAOS,
       AJP_RELOGIO, AJP_MIDI,
       AJP_MIDI2, AJP_MIDI3, AJP_PARTES, AJP_MUSICA, AJP_MEUS, AJP_FERRA, AJP_ARP, AJP_ARP2, AJP_NOTAS,
       AJP_NOTAS2, AJP_BATERIA, AJP_BATERIA2, AJP_KIT, AJP_TAMBOR, AJP_PADRAO, AJP_TEMPO, AJP_FAIXAS, AJP_SONS, AJP_N };
_Static_assert(AJP_N == NPAGES, "a ajuda conhece todas as páginas");
#if BOARD_SMK37
#include "smk37_ajuda.c"          /* os capítulos, os textos e o desenho do SMK-37 */
#else
static const uint16_t AJ_PAG[] = {
    AJ(B_FX, AJ_TOQUE, AJP_VCO), AJ(B_FX, AJ_TOQUE, AJP_FILTRO), AJ(B_FX, AJ_TOQUE, AJP_ECO), AJ(B_FX, AJ_TOQUE, AJP_ORBITA),
    AJ(B_FX, AJ_TOQUE, AJP_MESTRE), AJ(B_FX, AJ_TOQUE, AJP_FX), AJ(B_FX, AJ_TOQUE, AJP_SALA), AJ(B_FX, AJ_TOQUE, AJP_PEDAL),
    AJ(B_FX, AJ_TOQUE, AJP_TEXTURA), AJ(B_FX, AJ_TOQUE, AJP_FATIA), AJ(B_FX, AJ_TOQUE, AJP_FXBAT), AJ(B_FX, AJ_SEGURE, AJ_CAM + LY_FX),
    AJ(B_SCL, AJ_TOQUE, AJP_TOM), AJ(B_SCL, AJ_TOQUE, AJP_SELVCO), AJ(B_SCL, AJ_TOQUE, AJP_ACORDE), AJ(B_SCL, AJ_SEGURE, AJ_CAM + LY_SCALE),
    AJ(B_SCL, AJ_SEGURE, AJP_SONS),
    AJ(B_ENV, AJ_TOQUE, AJP_ENV), AJ(B_ENV, AJ_TOQUE, AJP_ENVD),
    AJ(B_LFO, AJ_TOQUE, AJP_LFO), AJ(B_LFO, AJ_TOQUE, AJP_LFO2), AJ(B_LFO, AJ_TOQUE, AJP_LFOD),
    AJ(B_EDIT, AJ_TOQUE, AJP_EDIT), AJ(B_EDIT, AJ_TOQUE, AJP_EDIT2), AJ(B_EDIT, AJ_TOQUE, AJP_VOZ), AJ(B_EDIT, AJ_TOQUE, AJP_VOZ2),
    AJ(B_EDIT, AJ_TOQUE, AJP_KIT), AJ(B_EDIT, AJ_TOQUE, AJP_TAMBOR), AJ(B_EDIT, AJ_SEGURE, AJ_CAM + LY_ERASE), AJ(B_EDIT, AJ_SEGURE, AJP_FX),
    AJ(B_EDIT, AJ_SEGURE, AJP_ENV),
    AJ(B_GLO, AJ_TOQUE, AJP_MESA), AJ(B_GLO, AJ_TOQUE, AJP_GERAL), AJ(B_GLO, AJ_TOQUE, AJP_MAOS), AJ(B_GLO, AJ_SEGURE, AJ_CAM + LY_MIX),
    AJ(B_HOME, AJ_TOQUE, AJP_FAIXAS), AJ(B_HOME, AJ_TOQUE, AJP_SONS), AJ(B_HOME, AJ_GIRE, AJP_SONS), AJ(B_HOME, AJ_TOQUE, AJ_CRIA),
    AJ(B_HOME, AJ_GIRE, AJ_CRIA), AJ(B_HOME, AJ_GIRE, AJ_CRIA), AJ(B_HOME, AJ_TOQUE, AJ_CRIA), AJ(B_HOME, AJ_TOQUE, AJ_CRIA), AJ(B_HOME, AJ_TOQUE, AJ_CRIA), AJ(B_HOME, AJ_SEGURE, AJ_CRIA),
    AJ(B_HOME, AJ_SEGURE, AJ_MENU), AJ(B_HOME, AJ_SEGURE, AJP_MIDI), AJ(B_HOME, AJ_SEGURE, AJ_VISU), AJ(B_HOME, AJ_SEGURE, AJ_CAM + LY_MIX),
    AJ(B_SAVE, AJ_TOQUE, AJP_PARTES), AJ(B_SAVE, AJ_TOQUE, AJP_MUSICA), AJ(B_SAVE, AJ_TOQUE, AJP_MEUS), AJ(B_SAVE, AJ_TOQUE, AJP_FERRA),
    AJ(B_SAVE, AJ_SEGURE, AJ_CAM + LY_SONG),
    AJ(B_ARP, AJ_TOQUE, AJP_ARP), AJ(B_ARP, AJ_TOQUE, AJP_ARP2), AJ(B_ARP, AJ_SEGURE, AJ_CAM + LY_ROLL),
    AJ(B_SEQ, AJ_TOQUE, AJP_NOTAS), AJ(B_SEQ, AJ_TOQUE, AJP_NOTAS2), AJ(B_SEQ, AJ_TOQUE, AJP_PADRAO), AJ(B_SEQ, AJ_TOQUE, AJP_TEMPO),
    AJ(B_SEQ, AJ_TOQUE, AJP_BATERIA), AJ(B_SEQ, AJ_SEGURE, AJ_CAM + LY_STEP),
    AJ(B_PLAY, AJ_TOQUE, AJP_FAIXAS), AJ(B_PLAY, AJ_SEGURE, AJ_FEITO),
    AJ(B_REC, AJ_TOQUE, AJ_GRAVA), AJ(B_REC, AJ_GIRE, AJ_GRAVA), AJ(B_REC, AJ_SEGURE, AJP_FAIXAS),
    AJ(B_OCTDN, AJ_TOQUE, AJP_MAOS),
    AJ(B_OCTUP, AJ_TOQUE, AJP_MAOS),
    AJ(AJ_KNOB, AJ_GIRE, AJP_FX), AJ(AJ_KNOB, AJ_GIRE, AJP_FAIXAS), AJ(AJ_KNOB, AJ_GIRE, AJP_FAIXAS), AJ(AJ_KNOB, AJ_GIRE, AJ_MENU),
    AJ(AJ_SEL, AJ_GIRE, AJP_LFO),
    AJ(AJ_ALGO, AJ_GIRE, AJP_FAIXAS),
    AJ(AJ_PRE, AJ_GIRE, AJP_SONS),
    AJ(AJ_MASTER, AJ_GIRE, AJP_MESA),
    AJ(AJ_TECLA, AJ_TOQUE, AJP_EDIT),
};
/* um texto por página, na mesma ordem; '|' troca de linha (até 3 linhas; até 33 letras, 32 com rótulo). O que vem antes de ":", do começo
 * da linha ou da frase, é um rótulo: branco sobre azul. Curto, e nunca partido em duas linhas */
/* (etapa 15) escreva aqui; na imagem vai AJ_CURTO, o mesmo texto com um dicionário de pares (tools/gen_ajuda.py, 2 KB a menos) */
static const char __attribute__((unused)) AJ_TXT[] =
    "VCO: O SOM POR DENTRO.|KNOB 1 A 4: MUDAM COM O SOM.|FX DE NOVO: A PÁGINA SEGUINTE.\0"
    "FILTRO: ABAFA OU TIRA O GRAVE.|ASSOBIO: O FILTRO CANTA.|ABRE: PELO ENV. ONDA: PELO LFO.\0"
    "DLY: O ECO DA MÚSICA TODA.|REPETE: QUANTO ELE DURA.\0"
    "ÓRBITA: GRÃOS DA MÚSICA TODA.|KNOB 4: QUANTO SE OUVE.\0"
    "ECLIPSE: MUDA A MÚSICA TODA.|RESPIRO: BAIXA A CADA BUMBO.\0"
    "EFEITOS: SALA, CORO, ECO E|SUJEIRA DA FAIXA. O QUE VOCÊ|MEXEU FICA AO TROCAR DE SOM.\0"
    "TAMANHO E ABAFA: A SALA.|GIRO E VAIVÉM: O CORO.\0"
    "PEDAL: MAIS UM EFEITO DA FAIXA.|TIPO: QUAL. MOLHADO: QUANTO.\0"
    "FUNDO: CHUVA, VENTO, ONDAS,|VINIL, FITA OU RÁDIO.\0"
    "FATIADOR: CORTA O SOM NO RITMO.\0"
    "BATERIA: AQUI A PRIMEIRA É|VOLUME, SALA, ECO E FILTRO.\0"
    "SEGURE: CADA TECLA É UM EFEITO,|SÓ ENQUANTO ESTÁ APERTADA.\0"
    "TOM E ESCALA: AS NOTAS CERTAS.|GUIA: SÓ SAEM ELAS.|ACORDE: UMA TECLA TOCA VÁRIAS.\0"
    "VCO: A MESMA PÁGINA DE FX.\0"
    "SUBIR: MAIS AGUDO OU GRAVE.|DEDILHA: O ACORDE EM CASCATA.|VOZES: VÁRIAS NOTAS OU UMA.\0"
    "SEGURE: A TECLA ESCOLHE O TOM.\0"
    "SEL + PRESETS: PULA DE GRUPO.|SEL + ALGORITHM: DE MOTOR.|SÓ NA TELA DE SOM.\0"
    "SOBE E DESCE: COMO NASCE.|FICA: COM A TECLA APERTADA.|SOME: DEPOIS DE SOLTAR.\0"
    "ALTURA: A CURVA ENTORTA A NOTA.|FORMA: ELA MUDA O TIMBRE.\0"
    "UMA ONDA BALANÇA O SOM.|VELOC: A PRESSA DELA.|ENTRADA: DEMORA PARA CHEGAR.\0"
    "COMEÇO: NA NOTA OU SOLTA.|LADOS: DOIS, OU SÓ UM.\0"
    "O QUE A ONDA MEXE.|ALTURA: A NOTA TREME.|BALANÇO: VAI DE LADO A LADO.\0"
    "O SOM POR DENTRO.|VOZES: CORO JUNTA CANTORES.|FALA: SÍLABA OU ABC NA TECLA.\0"
    "ANALOG: TEM TAMBÉM UM FILTRO.\0"
    "DESLIZA: DE UMA NOTA À OUTRA.|MANDA: A NOTA QUE VALE.\0"
    "LARGURA: O SOM ABRE.|LADO: ESQUERDA OU DIREITA.|CALAR: FAIXA MUDA.\0"
    "BATERIA: O KIT INTEIRO.\0"
    "BATERIA: UM TAMBOR DE CADA VEZ.|TOQUE A TECLA DELE.\0"
    "SEGURE: A TECLA APAGA A NOTA.|OCT-: DESFAZ. OCT+: REFAZ.|KNOB 4: PÕE NO TEMPO.\0"
    "EDIT + FX: LIMPA O EFEITO.|FX POR 1 SEGUNDO: TODOS.\0"
    "EDIT + SEL, ENV OU LFO:|VOLTA AO SOM GUARDADO.\0"
    "MESA: O VOLUME DE CADA FAIXA.|FECHADO: VOLUME EM 0.|CINZA: FAIXA MUDA.\0"
    "TEMPO, SWING, CLIQUE|E AFINAÇÃO.\0"
    "LIGA: DOIS SONS NA MESMA FAIXA.|ESQ E DIR: O SOM DE CADA MÃO.|TECLA: ONDE ELAS SE SEPARAM.\0"
    "SEGURE: BRANCAS 1 A 4 CALAM,|5 A 8 DEIXAM SÓ UMA.|KNOB 1 A 4: OS VOLUMES.\0"
    "PRINCIPAL: AS 4 FAIXAS.|AZUL: A ESCOLHIDA.|DE OUTRA TELA, HOME VEM AQUI.\0"
    "HOME DE NOVO: ESCOLHA O SOM.|PRESETS: DE SOM EM SOM.|SELECT: DE GRUPO EM GRUPO.\0"
    "KNOB 3: FAVORITO, COM ESTRELA,|NO PRIMEIRO GRUPO.\0"
    "MAIS UMA VEZ: O CRIADOR.|SELECT: O ESTILO. PLAY: TOCA.|SAIU E VOLTOU: ELA SEGUE.\0"
    "KNOB 1: SORTEIO. KNOB 2: O TOM.|KNOB 3: QUANTO MUDA SOZINHA.|KNOB 4: A VELOCIDADE.\0"
    "KNOB 3, VARIA: DE NADA A TUDO.|JUNTO: BAIXO, ACORDE E SOLO|VÃO ATRÁS DAS SUAS TECLAS.\0"
    "REC, UM TOQUE: OUTRA MÚSICA.|REC SEGURADO: LIMPA A FAIXA|ESCOLHIDA, E ELA FICA SUA.\0"
    "ALGORITHM: ESCOLHE A FAIXA.|PRESETS: TROCA O SOM DELA.|SEL: TRAVA, E ELA NÃO MUDA.\0"
    "TECLAS: SUA NOTA FICA, EM AZUL,|SÓ NA FAIXA ESCOLHIDA.|OCT: A OITAVA DELA.\0"
    "EDIT + OCT-: TIRA SUAS NOTAS.|DE NOVO: VOLTA O QUE HAVIA.\0"
    "SEGURE: ABRE O MENU.|SELECT: A SEÇÃO. OCT-: FECHA.|KNOB 1 A 4: OS AJUSTES DELA.\0"
    "MIDI, NO MENU: RELÓGIO E CANAIS.\0"
    "HOME + SELECT: DESENHOS QUE|DANÇAM COM O SOM.\0"
    "GLO + HOME: GLO FICA PRESO.|ASSIM TAMBÉM: FX, SEL, EDIT,|SAVE, ARP E SEQ. HOME: SOLTA.\0"
    "SELECT: A PARTE, DE A ATÉ D.|KNOB 4: GUARDA. KNOB 3: ABRE.|KNOB 2: APAGA.\0"
    "A ORDEM DAS PARTES NA MÚSICA.|KNOB 1: O LUGAR. KNOB 2: QUAL.|KNOB 3: QUANTAS VEZES.\0"
    "MEUS SONS: 32 GAVETAS PARA|OS SONS QUE VOCÊ FEZ.\0"
    "LIMPAR: TIRA AS NOTAS DA FAIXA.|ZERAR: O SOM VOLTA AO PADRÃO.|NOVO: COMEÇA DO ZERO.\0"
    "SEGURE: BRANCAS 1 A 4 TOCAM|A PARTE, 5 A 8 GUARDAM NELA,|9 DESCE E 10 CRESCE.\0"
    "MODO: SIM. SEGURE UM ACORDE, E|AS NOTAS TOCAM UMA POR VEZ.|SORTE: A ORDEM SEMPRE MUDA.\0"
    "LOAD: EM QUE PASSOS ELE TOCA.|LADO: QUE MÃO ARPEJA, NA FAIXA|DIVIDIDA.\0"
    "SEGURE: A TECLA SE REPETE.\0"
    "AS NOTAS QUE VOCÊ GRAVOU.|KNOB 1: ESCOLHE. KNOB 2 A 4:|ALTURA, TAMANHO E FORÇA.\0"
    "PRESETS: APROXIMA OU AFASTA.|OCT+ SEGURADO: MAIS DA NOTA.\0"
    "TAMANHO: OS PASSOS DA FAIXA.\0"
    "QUANTO: PUXA AS NOTAS PARA O|TEMPO. EM 0, ELAS VOLTAM.\0"
    "BATERIA: AS BRANCAS SÃO PASSOS,|AS PRETAS ESCOLHEM O TAMBOR.\0"
    "SEGURE: AS BRANCAS SÃO PASSOS.|ACESA: TOCA. APAGADA: NÃO.\0"
    "TOQUE: TOCA. DE NOVO: PARA, E|CORTA NOTAS, ECO E SALA.\0"
    "SEGURE 1 SEGUNDO: O QUE VOCÊ|GRAVOU, POR FAIXA.|OCT-: DESFAZ. OCT+: REFAZ.\0"
    "REC: PREPARA. TOQUE E JÁ GRAVA.|NOTA NOVA SOMA COM A ANTIGA.\0"
    "KNOB 1: COMPASSOS. 2: CLIQUE.|KNOB 3: NOTA, OU CONTA ATÉ 4.|KNOB 4: NO TEMPO OU SOLTO.\0"
    "LIMPA A FAIXA: 2 SEGUNDOS.|EDIT + OCT-: TRAZ DE VOLTA.\0"
    "TOQUE: TECLADO MAIS GRAVE.|BATERIA: SEGURE E BATA FRACO.\0"
    "TOQUE: TECLADO MAIS AGUDO.|BATERIA: SEGURE E BATA FORTE.|OS DOIS JUNTOS: VOLTA AO MEIO.\0"
    "MEXEM NOS 4 NOMES DE BAIXO.|GIRO RÁPIDO: ANDA MAIS.\0"
    "HOMES: EFEITO (ABAFA OU SALA),|ACORDE, FAVORITO E VOLUME.\0"
    "NA BATERIA, KNOB 2: BATE 2, 3|OU 4 VEZES. KNOB 3: REPETE COM|A TECLA APERTADA.\0"
    "TROCAR: NO MENU, EM TOCAR,|GIRE KNOB 1.|CUSTOM: VOCÊ ESCOLHE OS 4.\0"
    "SELECT: TROCA DE PÁGINA.|TRAÇO AZUL: PÁGINA MEXIDA.|NA PRINCIPAL: A VELOCIDADE.\0"
    "ESCOLHE A FAIXA.|BATERIA: É A QUARTA, SEM SEL,|ENV, LFO E ARP.\0"
    "TROCA O SOM DA FAIXA.|FAIXA DIVIDIDA: O LADO AZUL.\0"
    "O VOLUME DE TUDO.\0"
    "TOCAM O SOM.|BATERIA: BRANCA É UM TAMBOR.\0";
#endif
#include "ajuda_texto.h"
#define AJ_FN UI_SMALL __attribute__((noinline)) static

static int chuva_tela(void);                                            /* ui_chuva.c */
AJ_FN int aj_shown(void) { return aj.on; }
AJ_FN void aj_abre(void)
{
    aj.on = 1;
    aj.p = 0;
    aj.sel = song.sel;                                                  /* (as páginas de exemplo são de uma faixa de notas) */
    song.rec = rec_wait = 0;                                            /* (trocar de faixa levaria a gravação junto) */
    if (is_drum(TSEL))
        track_select(0);
    ui.menu = 0;
    vis_on = 0;
    ui.home = 0;
    ui.force = 1;
}
AJ_FN void aj_vai(uint32_t q)                                           /* o capítulo q, ou a página seguinte dele */
{
    uint32_t i = aj.p;
    if ((AJ_PAG[i] & 31u) == q) {
        if (i + 1u < NELEM(AJ_PAG) && (AJ_PAG[i + 1u] & 31u) == q)
            aj.p++;
        return;
    }
    for (i = 0; i < NELEM(AJ_PAG); i++)
        if ((AJ_PAG[i] & 31u) == q) {
            aj.p = (uint8_t)i;
            return;
        }
}
AJ_FN void aj_sai(void)                                                 /* a faixa que estava escolhida volta */
{
    aj.on = 0;
    track_select(aj.sel);
    ui.force = 1;
}
AJ_FN void aj_input(uint32_t pressed, uint32_t home, uint32_t notas)
{
    uint32_t b;
    int32_t s;
    if (home == 1u) {                                                   /* BT_TAP (ui_input.c) */
        aj_sai();
        return;
    }
    if (pressed >> panel.btn[B_OCTDN] & 1u) {                           /* (etapa 14) OCT-: o menu, de onde ela abriu */
        aj_sai();
        ui.menu = 1;
        ui.menu_sel = MI_AJUDA;
        return;
    }
    for (b = 0; b < B_OCTDN; b++)
        if (b != B_HOME && (pressed >> panel.btn[b] & 1u))
            aj_vai(b);
    if (notas)
        aj_vai(AJ_TECLA);
#if BOARD_SMK37
    if (smk_aj_pega(&b))
        aj_vai(b);
#endif
    if ((s = panel_enc(EN_SELECT)) != 0)
        aj.p = (uint8_t)clamp(aj.p + (s > 0 ? 1 : -1), 0, (int32_t)NELEM(AJ_PAG) - 1);
    for (b = EN_ALGO; b < NE; b++)                                      /* (girar mais não anda: SELECT passa as páginas) */
        if (panel_enc(b) && (AJ_PAG[aj.p] & 31u) != (b < EN_K1 ? AJ_ALGO + b - EN_ALGO : (uint32_t)AJ_KNOB))
            aj_vai(b < EN_K1 ? AJ_ALGO + b - EN_ALGO : AJ_KNOB);
}
/* a tela c, desenhada inteira e encolhida pela metade até o quadro em (6, 34); nada do estado muda */
AJ_FN void tl_desce(uint8_t *d, const uint8_t *s, uint32_t n)
{
    while (n--)
        d[n] = s[n];
}
AJ_FN void aj_cena(uint32_t c)
{
    __typeof__(rd) r = rd;
    uint8_t dp = drum_page, pg = ui.page, ly = ui.layer, me = ui.menu;
    int32_t mx = ce.mexe, x, y;
    ui.page = (uint8_t)(c < NPAGES ? c : (uint32_t)AJP_FAIXAS);
    ce.mexe = ce.t % 3000u < 2000u && c != AJP_FAIXAS ? (int32_t)(ce.t / 3000u & 3u) : -1;      /* um knob de cada vez */
    rd_pag = 0xFFFFFFFFu;
    drum_page = c == AJP_KIT ? 1 : c == AJP_TAMBOR ? 2 : 0;
    if (c > AJ_CAM && c < AJ_MENU)
        ui.layer = (uint8_t)(c - AJ_CAM);
    if (c == AJ_MENU)
        ui.menu = 1;
#if BOARD_SMK37
    if (c == AJ_CTL)
        ct_draw();
    else
#endif
    if (c == AJ_CRIA)
        tc_draw();
    else if (c == AJ_GRAVA)
        es_gravar();
    else if (c == AJ_FEITO)
        ri_camadas();
    else if (c == AJ_VISU)
        es_visual();
    else
        chuva_tela();
    drum_page = dp, ui.page = pg, ui.layer = ly, ui.menu = me;
    ce.mexe = mx;
    rd = r;
    for (y = 0; y < 120; y++)                                           /* cada 2 x 2 vira um ponto; nunca escreve à frente do que lê */
        for (x = 0; x < 120; x++) {
            const uint8_t *p = tl + y * 480 + x * 2;
            uint32_t a = p[0] == T_A || p[241] == T_A, n = (p[0] != 0) + (p[1] != 0) + (p[240] != 0) + (p[241] != 0);
            tl[y * 240 + x] = (uint8_t)(a ? T_A : n > 1u || (n && ((x ^ y) & 1)) ? T_B : T_P);
        }
    for (y = 119; y >= 0; y--)
        tl_desce(tl + (y + 34) * 240 + 6, tl + y * 240, 120);
    tl_r(0, 0, 240, 34, T_P);
    tl_r(0, 34, 6, 120, T_P);
    tl_r(126, 34, 114, 120, T_P);
    tl_r(0, 154, 240, 86, T_P);
    tl_moldura(4, 32, 124, 124, T_B);
}
#if !BOARD_SMK37                                                        /* (o do SMK-37: smk37_ajuda.c) */
/* o FM-1 visto de cima, 100 x 66 em (134, 46); azul: onde pôr a mão */
AJ_FN void aj_aparelho(uint32_t q)
{
    static const uint8_t BX[NB] = {[B_FX] = 56, [B_SCL] = 63, [B_ENV] = 70, [B_LFO] = 77, [B_EDIT] = 84, [B_GLO] = 91, [B_HOME] = 56,
                                   [B_SAVE] = 63, [B_ARP] = 70, [B_SEQ] = 77, [B_PLAY] = 84, [B_REC] = 91, [B_OCTDN] = 3, [B_OCTUP] = 13};
    static const uint8_t KQ[8] = {AJ_MASTER, AJ_SEL, AJ_PRE, AJ_ALGO, AJ_KNOB, AJ_KNOB, AJ_KNOB, AJ_KNOB};
    static const uint8_t KX[8] = {6, 18, 6, 18, 60, 70, 80, 90}, KY[8] = {7, 7, 18, 18, 10, 10, 10, 10};
    uint32_t i;
    tl_moldura(134, 46, 102, 68, T_B);
    tl_moldura(163, 49, 24, 32, T_B);
    for (i = 0; i < 8u; i++)
        if (KQ[i] == q)
            tl_disco(136 + KX[i], 46 + KY[i], 5, T_A);
        else
            tl_aro(136 + KX[i], 46 + KY[i], 3, T_B);
    for (i = 0; i < NB; i++) {
        int32_t baixo = i == B_HOME || i == B_SAVE || i == B_ARP || i == B_SEQ || i == B_PLAY || i == B_REC, o = i == B_OCTDN || i == B_OCTUP;
        int32_t e = i == q, x = 136 + BX[i], y = 46 + (o || baixo ? 29 : 22);
        tl_r(x - e, y - e, (o ? 8 : 5) + 2 * e, 5 + 2 * e, e ? T_A : T_B);
    }
    for (i = 0; i < 16u; i++)
        tl_r(137 + (int32_t)i * 6, 84, 5, 27, q == AJ_TECLA ? T_A : T_B);
    for (i = 1; i < 27u; i++)
        if (punch_key(i) < 0)
            tl_r(137 + punch_key(i - 1u) * 6 + 3, 84, 5, 14, T_P);
}
#endif
/* uma linha do texto: os rótulos (até ":", no começo da linha ou da frase) em branco sobre azul, com 3 pontos de folga de cada lado */
AJ_FN void aj_linha(char *s, int32_t y)
{
    int32_t x = 4, w;
    while (*s) {
        char *q = s, c;
        while (*q && *q != ':' && *q != '.')
            q++;
        if (*q == ':') {
            *q = 0;
            w = tl_larg(s, 1);
            tl_r(x - 3, y - 4, w + 6, 20, T_A);
            tl_alto(s, x, y, T_B, 0);
            x += w + 4;
            *q = ':', s = q;
        }
        while (*q && !(*q == '.' && q[1] == ' '))
            q++;
        q += *q ? 2 : 0;
        c = *q, *q = 0;
        tl_alto(s, x, y, T_B, 0);
        x += tl_larg(s, 1) + 1;
        *q = c, s = q;
    }
}
/* o texto da página p, solto do dicionário */
AJ_FN void aj_texto(char *d, uint32_t p)
{
    const uint8_t *s = AJ_CURTO;
    uint8_t vem[AJ_FUNDO];                                              /* as segundas metades que ainda faltam */
    uint32_t c, k, n = 0;
    while (p)
        p -= !*s++;
    do {
        c = n ? vem[--n] : *s++;
        while ((k = c >= 0xA0u ? c - 0xA0u : c < 32u ? c + 96u : c < 0x5Bu ? 96u : c + 37u) < NELEM(AJ_PAR) && AJ_PAR[k][0]) {
            vem[n++] = AJ_PAR[k][1];
            c = AJ_PAR[k][0];
        }
        *d++ = (char)c;
    } while (c);
}
AJ_FN void aj_draw(void)
{
#if BOARD_SMK37
    static const char *const NOME[] = {"K1 A K4", "K5", "K7", "K6", "K8", "TECLAS", "CHORD", "NOTE REPEAT", "< E >", "BANCOS", "PADS", "FADERS", "RODAS"};
#else
    static const char *const NOME[6] = {"KNOB 1 A 4", "SELECT", "ALGORITHM", "PRESETS", "MASTER", "TECLAS"};
#endif
    static const char *const GESTO[3] = {"TOQUE", "SEGURE", "GIRE"};
    uint32_t a = AJ_PAG[aj.p % NELEM(AJ_PAG)], q = a & 31u, i, n = 0, k = 0;
    char b[40], tx[AJ_TXT_MAX], *t = tx;
    int32_t y = 162, w;
    aj_cena(a >> 8);
    for (i = 0; i < NELEM(AJ_PAG); i++)                                 /* em que página do capítulo */
        if ((AJ_PAG[i] & 31u) == q)
            k += i < aj.p, n++;
#if BOARD_SMK37
    aj_botoes(q);
#else
    for (i = 0; i < NB; i++) {                                          /* os botões como no aparelho: OCT à esquerda, duas fileiras de seis */
        int32_t x = i < 12u ? 35 + (int32_t)(i % 6u) * 34 : 1, yy = 1 + (int32_t)(i < 12u ? i / 6u : i - 12u) * 15;
        if (i == q)
            tl_r(x, yy, 33, 14, T_A);
        tl_g(B_NAME[i], x + 17, yy + 4, T_B, 1, 1);
    }
#endif
    if (q >= NB) {                                                      /* (knobs e teclas não são botão: o nome junto do desenho) */
        w = tl_larg(NOME[q - NB], 1);
        tl_r(181 - w / 2, 33, w + 8, 11, T_A);
        tl_g(NOME[q - NB], 185, 35, T_B, 1, 1);
    }
    aj_aparelho(q);
    tl_alto(GESTO[(a >> 5 & 7u) % 3u], 185, 124, T_B, 1);
    aj_texto(tx, aj.p);
    for (i = 0;; t++) {
        if (*t && *t != '|') {
            if (i + 1u < sizeof b)
                b[i++] = *t;
            continue;
        }
        b[i] = 0;
        aj_linha(b, y);
        y += 22;
        i = 0;
        if (!*t)
            break;
    }
    if (n > 1u) {
        w = tl_larg(NO_SMK("SELECT", "K5"), 1);
        tl_r(1, 229, w + 6, 11, T_A);
        tl_g(NO_SMK("SELECT", "K5"), 4, 231, T_B, 1, 0);
        str_cpy(b, ": ", sizeof b);
        fmt_int(b + 2, (int32_t)k + 1);
        ri_junta(b, sizeof b, "/");
        fmt_int(b + str_len(b), (int32_t)n);
        tl_g(b, w + 8, 231, T_B, 1, 0);
    }
    w = 236 - tl_larg(NO_SMK("HOME SAI", "PATCH SAI"), 1);
    tl_g("OCT- MENU", w - 12, 231, T_B, 1, 2);
    tl_r(w - 7, 234, 2, 2, T_B);
    tl_g(NO_SMK("HOME SAI", "PATCH SAI"), 236, 231, T_B, 1, 2);
}
