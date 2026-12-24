#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM: refaz a lista BANK de ui.c na ordem dos grupos (assets/grupos-de-sons.json): girar PRESETS anda por um grupo de
cada vez. Roda à mão quando os grupos mudarem:  tools/gen_banco.py
(etapa 10c: a lista tem o número fixo de cada som e o desenho dele; este programa ainda é do formato antigo e para com erro. Mude ui.c à mão.)"""
import json, re
from pathlib import Path
R = Path(__file__).resolve().parents[1]; U = R / "firmware/src/ui.c"; s = U.read_text()
BK = {"BAIXOS": "BK_BASS", "TECLADOS": "BK_KEYS", "PADS": "BK_PAD", "SOLOS": "BK_LEAD", "SOPROS E METAIS": "BK_WIND", "CORDAS E SINOS": "BK_PLUCK", "ACORDES": "BK_STAB", "EFEITOS": "BK_FX"}
a = s.index("enum { BK_BASS"); b = s.index("} BANK[] = {", a); c = s.index("\n};", b)
eng = dict(reversed(x) for x in re.findall(r'\{BK_\w+, (\w+), "([^"]+)"\}', s[b:c])); fora = {"BREAK 16", "CHOP 8", "USR SLICE", "REVERSE"}
G = json.loads((R / "assets/grupos-de-sons.json").read_text()); G = [[g, list(l)] for g, l in G]
for g, l in G:
    if g == "SOPROS E METAIS": l[:0] = [n for n in ("SAX FINO", "CLARIN FINO", "TROMP FINO") if n in eng and n not in l]
    if g == "PADS" and "CELOS FINO" in eng and "CELOS FINO" not in l: l.insert(l.index("CELLO BOW") + 1, "CELOS FINO")
G.append(["SEUS SONS", [n for n in eng if re.fullmatch(r"USR\d SOM", n)]]); BK["SEUS SONS"] = "BK_USR"
usados = {n for _, l in G for n in l}; assert not set(eng) - usados - fora, set(eng) - usados - fora
o = ["enum { BK_BASS, BK_KEYS, BK_PAD, BK_LEAD, BK_WIND, BK_PLUCK, BK_STAB, BK_FX, BK_USR, BK_N };", 'static const char *const BANK_KIND[] = {"BASS", "KEYS", "PAD", "LEAD", "WIND", "PLCK", "STAB", "FX", "USR"};',
     "/* (feita por tools/gen_banco.py) */", "static const struct { uint8_t kind, e; const char *name; } BANK[] = {"]
for g, l in G:
    ln = "   "
    for n in l:
        t = f' {{{BK[g]}, {eng[n]}, "{n}"}},'
        if len(ln) + len(t) > 118: o.append(ln); ln = "   "
        ln += t
    o.append(ln)
for n, k in (("TROMP FINO", 2), ("CELOS FINO", 3)):      # as gravações que podem ficar de fora (gen_finas.py): cada uma com o seu #if
    for i, l in enumerate(o):
        if f'"{n}"' in l: t = re.search(r" \{\w+, \w+, \"" + n + r"\"\},", l)[0]; q = l.index(t); o[i:i + 1] = [l[:q], f"#if SMP_NFINAS > {k}u", "   " + t, "#endif", "   " + l[q + len(t):]]; break
o.append("#if FELUCCA_SLICE\n    " + " ".join(f'{{BK_FX, {eng[n]}, "{n}"}},' for n in eng if n in fora) + "\n#endif") if fora & set(eng) else None
U.write_text(s[:a] + "\n".join(o) + s[c:]); print(sum(len(l) for _, l in G), "sons em", len(G), "grupos")
