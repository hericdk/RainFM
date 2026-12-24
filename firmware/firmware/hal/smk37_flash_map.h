/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Parte SMK-37: Copyright (C) 2026 M. Geisler (genkigenki/makkuro); adaptada para o chuvaFM */
/* SMK-37 PRO: o mapa da memória de 1 MiB, e o que pode ser apagado ou gravado nela. Lista do que PODE; o resto não.
 * Fonte de cada faixa: genkigenki/sloop-fm1 2cfc69409d, firmware/hal/fm1_flash_map.h:18-58 e tools/fm1pkg_make.py:37-43
 * (a tabela de regiões do pacote oficial V016).
 *
 *   0x00000-0x03FFF  início do chip                                             NUNCA
 *   0x04000-0x9CFFF  firmware                                                   só o carregador
 *   0x9D000-0xBAFFF  projetos, ajustes, sons do usuário (VM do oficial)         sim (FL_DATA)
 *   0xBB000-0xBFFFF  carregador e recibo da atualização                         sim (FL_OTA)
 *   0xC0000-0xC0FFF  Bluetooth                                                  NUNCA
 *   0xC1000-0xC1FFF  calibração de fábrica de teclas e pads, única do aparelho  NUNCA
 *   0xC2000-0xEAFFF  mapa e presets de fábrica                                  NUNCA (chuvaFM)
 *   0xEB000-0xF3FFF  livre                                                      não usado
 *   0xF4000-0xFDFFF  recursos de fábrica                                        NUNCA
 *   0xFE000-0xFEFFF  livre                                                      não usado
 *   0xFF000-0xFFFFF  chave e endereço do chip                                   NUNCA
 *
 * Diferença para o Snoop37: ele guarda samples em 0xC2000-0xE9FFF e apaga a marca "usrdata" de 0xEAFF8. Sem essa marca o
 * firmware oficial refaz a área e, no caminho, pode apagar a calibração (genkigenki/fm1-to-smk37, issue 2). Aqui não há
 * samples do usuário e nada acima de 0xBFFFF é apagado ou gravado, nunca. */
#pragma once

#define FL_HEAD_HI   0x00004000u                   /* protegido: [0, FL_HEAD_HI) */
#define FL_PROIB_LO  0x000C0000u                   /* protegido: daqui até o fim da memória */
#define FL_APP_LO    0x00004000u
#define FL_APP_HI    0x0009D000u
#define FL_REC_LO    0x0009D000u                   /* onde o carregador pode apagar recibos */
#define FL_REC_HI    0x000C0000u
#define FL_PLAIN_LO  0x0009D000u                   /* daqui para cima a memória é lida sem a cifra */
#define FL_DATA_LO   0x0009D000u
#define FL_DATA_HI   0x000BB000u
#define FL_OTA_LO    0x000BB000u
#define FL_OTA_HI    0x000C0000u

#define FL_JANELA_OK(lo, hi) ((lo) % 0x1000u == 0u && (hi) % 0x1000u == 0u && (lo) < (hi) && \
                              (lo) >= FL_HEAD_HI && (hi) <= FL_PROIB_LO)
_Static_assert(FL_JANELA_OK(FL_DATA_LO, FL_DATA_HI) && FL_JANELA_OK(FL_OTA_LO, FL_OTA_HI) &&
               FL_JANELA_OK(FL_APP_LO, FL_APP_HI) && FL_JANELA_OK(FL_REC_LO, FL_REC_HI), "SMK-37: janela em area protegida");
_Static_assert(FL_APP_HI <= FL_DATA_LO && FL_DATA_HI <= FL_OTA_LO && FL_OTA_LO >= FL_REC_LO && FL_OTA_HI <= FL_REC_HI,
               "SMK-37: janelas sobrepostas");

#define FL_STORE_OK(off, n) FL_IN(off, n, FL_DATA_LO, FL_DATA_HI)
#define FL_LDR_RANGE_OK(off, n) (FL_IN(off, n, FL_APP_LO, FL_APP_HI) || FL_IN(off, n, FL_REC_LO, FL_REC_HI))
#ifndef FL_RANGE_OK
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI))
#endif
/* segunda rede, dentro do driver: recusa de novo o que encosta numa área protegida, qualquer que seja FL_RANGE_OK.
 * FL_EXTRA: só o carregador, e só num FM-1 que recebeu por engano o pacote do SMK-37 (smk37_carga.c) */
#define FL_PROTEGIDO(off, n) ((uint32_t)(off) < FL_HEAD_HI || (uint32_t)(off) >= FL_PROIB_LO || \
                              (uint32_t)(n) > FL_PROIB_LO - (uint32_t)(off))
#ifndef FL_EXTRA
#define FL_EXTRA(off, n) 0
#endif
#define FL_GUARD(off, n) ((FL_RANGE_OK(off, n) && !FL_PROTEGIDO(off, n)) || FL_EXTRA(off, n))
