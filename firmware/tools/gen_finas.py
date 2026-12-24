#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM: acrescenta ao felucca_samples.h os sons que tocam os espaços USR1 a USR4 e as gravações leves de assets/finas
(sax, clarinete, trompete e violoncelos; Versilian Studios, CC0). Os sons 11 a 14 e 15 em diante do motor SAMPLE. Roda depois de gen_samples.py:
  gen_finas.py <felucca_samples.h> [sax,clarinete,trompete,violoncelo]
Faltou espaço? CHUVA_FINAS=sax,clarinete ./compilar.sh (ou sax,clarinete,trompete) tira as últimas: BANK (ui.c) e preset_trim.h acompanham por
SMP_NFINAS. A ordem não muda: os números guardados valem."""
import json, os, re, sys
from pathlib import Path
DADOS = Path(__file__).resolve().parents[1] / "assets/finas"
quais = (sys.argv[2] if len(sys.argv) > 2 else os.environ.get("CHUVA_FINAS") or "sax,clarinete,trompete,violoncelo").split(",")
FINAS = [f for f in json.loads((DADOS / "finas.json").read_text()) if f["id"] in quais]
F = DADOS / "presets_niveis.json"; T = json.loads(F.read_text()) if F.exists() else {}
# ---- gravações: quatro sons que tocam os espaços USR e, se couberem, as versões finas dentro do firmware (conjuntos 12 em diante; 8 a 11 continuam USR1 a USR4)
CURTO = {"sax": "SAX FINO", "clarinete": "CLARIN FINO", "trompete": "TROMP FINO", "violoncelo": "CELOS FINO"}; ENVS = {"violoncelo": "{6, 127, 127, 66}"}; ORDEM = ["sax", "clarinete", "trompete", "violoncelo"]
def env(i): return ENVS.get(i, "{0, 127, 127, 56}")
NOVOS4 = [(f"USR{k + 1} SOM", 8 + k, env(i), T.get(CURTO[i], 0)) for k, i in enumerate(ORDEM)] + [(CURTO[f["id"]], 12 + k, env(f["id"]), T.get(CURTO[f["id"]], 0)) for k, f in enumerate(FINAS)]
G = Path(sys.argv[1]); s = G.read_text(); tam = int(re.search(r"SMP_DATA\[(\d+)\]", s)[1]); mais, zon, con, nz = bytearray(), [], [], s[s.index("SMP_ZONES[] = {"):s.index("static const smp_set_t SMP_SETS")].count("\n    {")
for f in FINAS:
    con.append(f'    {{"{CURTO[f["id"]].split()[0]}F", {nz + len(zon)}, {len(f["zonas"])}}},\n'); b = bytes.fromhex(f["dados"])
    for z in f["zonas"]: zon.append("    {%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, 1},\n" % (tam + len(mais) + z["off"], z["n"], z["ls"], z["le"], z["rate"], z["root16"], z["pred"], z["idx"], z["lo"], z["hi"]))
    mais += b
a = s.index("SMP_DATA["); b = s.index("};", a); s = s[:a] + s[a:b].replace(f"SMP_DATA[{tam}]", f"SMP_DATA[{tam + len(mais)}]", 1).rstrip().rstrip(",") + ("," + ",".join(map(str, mais)) if mais else "") + "\n" + s[b:]
a = s.index("};", s.index("SMP_ZONES[] = {")); s = s[:a] + "".join(zon) + s[a:]; a = s.index("};", s.index("SMP_SETS[] = {")); s = s[:a] + "".join(con) + s[a:]
s = s.replace("#define SMP_NSETS 8", f"#define SMP_NSETS 8\n#define SMP_NFINAS {len(FINAS)}u                 /* chuvaFM: conjuntos depois dos USR (os números de antes ficam) */\n#define SMP_FINAS_NOMES " + " ".join(f', "{CURTO[f["id"]].split()[0]}F"' for f in FINAS))
a = s.index("};", s.index("SMP_PRESET_TABLE[] = {")); s = s[:a] + "".join(f'    {{"{n}", {{{c}, 0, 0, 1, 127, 0, 0, 0}}, {e}, 0, 0, FX(0, 0, 0, 24)}},\n' for n, c, e, _ in NOVOS4) + s[a:]; G.write_text(s)
print(f"finas: {len(FINAS)} gravações, {len(mais)} B")
