#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM: gera firmware/src/cordas_caixa.h, quatro modos do corpo por instrumento do motor CORDAS (frequência em Hz, Q, ganho).
Modo do ar, do tampo e dois acima. As do violão são as mais conhecidas da literatura; as outras, aproximação pelo tamanho da caixa.
0.5: viola caipira com a caixa menor e mais brilhante; ukulele novo (o tipo BABY). Roda à mão:  tools/gen_caixa.py"""
import math
from pathlib import Path
CAIXA = {"violão de nylon": [(102, 16, .9), (204, 22, 1.0), (392, 26, .55), (560, 28, .40)],
         "violão de aço": [(98, 18, .4), (186, 24, .55), (420, 28, .50), (2300, 12, .50)],   # (0.5: menos grave e um modo no agudo, para se afastar do nylon)
         "viola caipira": [(150, 14, .5), (290, 20, .8), (560, 24, .70), (1250, 20, .60)],
         "cavaquinho": [(262, 14, .8), (470, 18, .9), (820, 22, .60), (1340, 24, .45)],
         "tres cubano": [(118, 15, .7), (228, 20, .95), (480, 24, .65), (890, 26, .50)],
         "requinto": [(140, 12, .35), (290, 16, .5), (620, 18, .5), (1900, 10, .42)],
         "baby bass": [(62, 7, .8), (118, 9, .9), (235, 10, .5), (640, 8, .22)],
         "ukulele": [(240, 12, .8), (450, 16, .9), (780, 20, .55), (1150, 22, .40)]}
L = ["/* SPDX-License-Identifier: GPL-3.0-only\n * gerado por tools/gen_caixa.py: {2 r cos w (Q28), r^2 (Q28), ganho de pico (Q28)} */",
     "static const int32_t CD_CAIXA[%d][4][3] = {" % len(CAIXA)]
for nome, ms in CAIXA.items():
    ls = []
    for f, q, g in ms:
        w = 2 * math.pi * f / 44100
        r = math.exp(-w / (2 * q))
        ls.append("{%d, %d, %d}" % (round(2 * r * math.cos(w) * 2**28), round(r * r * 2**28), round(g * 2 * (1 - r) * math.sin(w) * 2**28)))
    L.append("    {" + ", ".join(ls) + "},   /* " + nome + " */")
L.append("};")
Path(__file__).resolve().parents[1].joinpath("firmware/src/cordas_caixa.h").write_text("\n".join(L) + "\n")
