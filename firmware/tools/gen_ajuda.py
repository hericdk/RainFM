#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM: os textos da AJUDA em menos espaço. Lê AJ_TXT em firmware/src/tela_ajuda.c (é lá que se escreve) e grava a mesma
coisa com um dicionário de pares: cada código que o texto não usa (de 0xA0 em diante menos 0xC3, do UTF-8;
os de controle; as minúsculas) vale outros dois. Sem perda.
O build roda sozinho.   gen_ajuda.py saida.h [--smk37: os do SMK-37 PRO, em smk37_ajuda.c]"""
import re
import sys
from collections import Counter
from pathlib import Path

LIVRES = [c for c in range(0xA0, 0x100) if c != 0xC3] + list(range(1, 32)) + [c for c in range(0x5B, 0x80) if c != 0x7C]     # o texto é todo em maiúsculas


def textos(smk):
    s = (Path(__file__).resolve().parent.parent / "firmware/src" / ("smk37_ajuda.c" if smk else "tela_ajuda.c")).read_text(encoding="utf-8")
    i = s.index("AJ_TXT[] =")
    b = "".join(re.findall(r'"([^"]*)"', s[i:s.index(";\n", i)])).encode("utf-8")
    assert b.endswith(b"\\0") and b.count(b"\\") == b.count(b"\\0"), "AJ_TXT: só \\0 no fim de cada página"
    return b[:-2].split(b"\\0")


def aperta(pag):
    pag, par = [list(p) for p in pag], []
    assert not any(c in LIVRES for p in pag for c in p), "letra que o dicionário usa"
    for cod in LIVRES:
        n = Counter()
        for p in pag:
            k = 0
            while k + 1 < len(p):
                q = (p[k], p[k + 1])
                n[q] += 1
                k += 2 if k + 2 < len(p) and q == (p[k + 1], p[k + 2]) else 1      # (AAA conta uma vez só)
        q, v = min(n.items(), key=lambda x: (-x[1], x[0]))
        if v < 3:
            break
        par.append((cod, q))
        for p in pag:
            k = 0
            while k + 1 < len(p):
                if (p[k], p[k + 1]) == q:
                    p[k:k + 2] = [cod]
                k += 1
    return [bytes(p) for p in pag], par


def solta(p, par):
    d, r, pilha = dict(par), bytearray(), list(reversed(p))
    while pilha:
        c = pilha.pop()
        if c in d:
            pilha += [d[c][1], d[c][0]]
        else:
            r.append(c)
    return bytes(r)


if __name__ == "__main__":
    P = textos("--smk37" in sys.argv)
    A, par = aperta(P)
    assert [solta(p, par) for p in A] == P
    d = dict(par)
    lugar = lambda c: c - 0xA0 if c >= 0xA0 else c + 96 if c < 32 else c + 37        # a mesma conta de aj_texto (tela_ajuda.c)
    tab = {lugar(c): q for c, q in par}
    ult = max(tab) + 1
    fundo = lambda c: 1 + max(fundo(d[c][0]), fundo(d[c][1]) - 1) if c in d else 0       # quantas metades esperam ao mesmo tempo
    linha = lambda b: ",".join(map(str, b))
    out = ["/* gerado por tools/gen_ajuda.py a partir de AJ_TXT (tela_ajuda.c): não edite */",
           f"#define AJ_TXT_N {len(P)}u", f"#define AJ_TXT_MAX {max(map(len, P)) + 1}u",
           f"#define AJ_FUNDO {max(map(fundo, d)) + 1}u",
           f"static const uint8_t AJ_PAR[{ult}][2] = {{{','.join('{%d,%d}' % tab.get(i, (0, 0)) for i in range(ult))}}};",
           "static const uint8_t AJ_CURTO[] = {"] + [linha(p + b"\0") + "," for p in A] + ["};"]
    Path(sys.argv[1]).write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"AJUDA: {sum(map(len, P)) + len(P)} B de texto em {sum(map(len, A)) + len(A)} + {2 * ult} do dicionário")
