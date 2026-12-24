#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""chuvaFM: seis kits de percussão brasileira e latina, no formato do sintetizador de bateria do Sloop (drum_synth.c,
tools/gen_drumkits.py): 22 bytes por som. A maioria é síntese; G(...) é uma peça da bateria gravada (CC0) que já está no firmware,
com outra afinação, outro final e o seu lugar no volume. Roda à mão quando a tabela mudar:
  tools/gen_kits_novos.py firmware/src/kits_novos.h        (volumes: tools/kits_novos_niveis.json, de nivela_kits.py em _estudo/timbres/codigo)
A ordem é a dos 16 tambores do Sloop (a da tela e dos passos). O PEDAL (6) usa a gaveta CLAVE da tabela, que nos kits de fábrica
nenhum dos 16 alcança; ali o pedal é o chimbal meio tom abaixo. BEND negativo = a nota sobe (cuíca, güiro)."""
import json, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_drumkits as g
S = g.S
CAIXA_, PALMA_, ARO_, SURDO_, TOM_, PANDEIROLA_, SINO_, CONGA_, GANZA_, CLAVE_ = 38, 39, 37, 43, 48, 54, 56, 63, 70, 75     # as peças gravadas (nota GM)
def G(gm, st=0, ms=0): return dict(grav=gm, st=st, ms=ms, wave=None, hz=100)   # st: semitons (até 7,9); ms: final mais curto (-60 dB), 0 = inteira
def enc(s, dB):
    if "grav" not in s: return g.enc(s, dB)
    v = [0] * 22; v[1], v[2], v[3] = 6, s["grav"], round(s["st"] * 16); v[14] = g.dec(s["ms"]) if s["ms"] else 0; v[21] = max(1, min(228, round(128 * 10 ** (dB / 20)))); assert abs(v[3]) < 128; return v
# posição (0..15) -> gaveta da tabela
GAVETA = ["KICK", "KICK2", "SNARE", "CLAP", "CHH", "OHH", "CLAVE", "RIM", "SNARE2", "TOMLO", "TOMHI", "CRASH", "RIDE", "SHAKER", "CONGA", "COWBELL"]
W = "white"
# ---- peças que se repetem entre kits
PRATO = S(None, 230, src="cym", nlev=108, nhold=10, ndec=1500, filt=("hp", 4800, .2))
PALMA = G(PALMA_)
PALMA_S = S(None, src="clap", nlev=124, ndec=190, filt=("bp", 1250, .4), hpf=700)
GANZA = G(GANZA_)
TRI_F = S("fm", 4650, 0, 5, 0, 70, 96, 2.0, 40, 8, "metal", 40, 0, 34, ("hp", 6500, .2))
TRI_A = S("fm", 4650, 0, 5, 20, 2600, 96, 2.0, 40, 8, "metal", 30, 0, 300, ("hp", 6500, .2))
AGO_A = G(SINO_, 7.5, 300)
AGO_G = G(SINO_, 1.5, 380)
PLATI = G(PANDEIROLA_, 1, 110)
PLATA = G(PANDEIROLA_, 0)
PAND_G = S("sine", 118, 5, 24, 8, 260, 120, 1.59, 46, 10, "metal", 46, 0, 150, ("bp", 6200, .4), hpf=4000, drive=26)
PAND_T = S("sine", 330, 4, 8, 2, 60, 84, 1.5, 40, 20, "clap", 110, 0, 60, ("bp", 2100, .25), drive=70)
TAMBORIM = S("sine", 760, 3, 8, 4, 90, 116, 1.59, 84, 44, W, 70, 0, 20, ("bp", 3400, .35), drive=60)
# raspar: um trem de batidinhas regulares (as duas beiradas de uma onda quadrada grave) tocando a caixa do instrumento, um filtro que ressoa.
# No 0.1 era ruído digital contínuo de até 300 ms: era o "ruído extra" da salsa
RECO = S("square", 118, -3, 60, 70, 50, 127, filt=("bp", 3300, .72, "all"), drive=20, level=12)
GUI_C = S("square", 92, -4, 50, 46, 34, 127, filt=("bp", 3900, .74, "all"), drive=20, level=12)
GUI_L = S("square", 66, -7, 190, 200, 60, 127, filt=("bp", 3500, .74, "all"), drive=20, level=12)
REPI_M = S("sine", 345, 2, 10, 4, 260, 116, 1.59, 70, 56, W, 40, 0, 14, ("bp", 3000, .3), drive=18)
KITS = [
    ("FORRO", "BAIAO XOTE", 0, [
        ("ZABUMBA", -0, S("sine", 66, 9, 34, 18, 640, 124, 1.59, 50, 10, W, 40, 0, 18, ("lp", 900, .1), drive=40)),
        ("ZABUMBA ABAFADA", -2, S("sine", 84, 8, 18, 4, 100, 122, 1.59, 70, 44, W, 70, 0, 14, ("lp", 2200, .15), drive=44)),
        ("CAIXA", -2.5, G(CAIXA_, 1)),
        ("PALMA", -3, PALMA),
        ("TRIANGULO FECHADO", -12, TRI_F),
        ("TRIANGULO ABERTO", -10, TRI_A),
        ("TRIANGULO MEIO", -11, S("fm", 4650, 0, 5, 4, 260, 92, 2.0, 40, 16, "metal", 36, 0, 90, ("hp", 6500, .2))),
        ("BACALHAU", -4, S("tri", 610, 4, 6, 2, 60, 104, 1.7, 80, 40, W, 116, 4, 46, ("bp", 2900, .35), drive=80)),
        ("BACALHAU FRACO", -7, S("tri", 455, 2, 6, 2, 46, 110, 1.7, 60, 10, W, 60, 0, 14, ("bp", 1700, .35), drive=50)),
        ("ZABUMBA BORDA", -3, S("tri", 168, 4, 16, 4, 170, 118, 1.59, 90, 40, W, 80, 0, 22, ("bp", 1300, .3), drive=34)),
        ("PANDEIRO TAPA", -5, PAND_T),
        ("PRATO", -10, PRATO),
        ("AGOGO GRAVE", -8, AGO_G),
        ("GANZA", -15, GANZA),
        ("PANDEIRO GRAVE", -4, PAND_G),
        ("AGOGO AGUDO", -8, AGO_A)]),
    ("SAMBA", "SAMBA", 0, [
        ("SURDO DE SEGUNDA", -1, S("sine", 82, 4, 40, 20, 1000, 122, 1.59, 44, 10, W, 34, 0, 20, ("lp", 900, .1), drive=34)),
        ("SURDO ABAFADO", -4, S("sine", 70, 3, 24, 8, 190, 122, 1.59, 40, 6, W, 30, 0, 16, ("lp", 900, .1), drive=30)),
        ("CAIXA", -3, S("tri", 250, 3, 8, 0, 70, 80, 1.6, 60, 30, W, 120, 2, 160, ("lp", 9500, .15), hpf=2000, drive=30)),
        ("PALMA", -4, PALMA),
        ("PLATINELA", -13, G(PANDEIROLA_, -1, 80)),
        ("ROCAR", -12, G(PANDEIROLA_, 7.5, 480)),
        ("CUICA GRAVE", -7, S("square", 270, 5, 80, 60, 150, 100, filt=("lp", 1250, .55, "all"), fenv=.3)),
        ("TAMBORIM", -6, TAMBORIM),
        ("AGOGO GRAVE", -8, AGO_G),
        ("SURDO DE PRIMEIRA", 0, S("sine", 56, 5, 46, 30, 1500, 124, 1.59, 44, 10, W, 34, 0, 20, ("lp", 800, .1), drive=44)),
        ("REPINIQUE", -4, S("sine", 265, 5, 12, 4, 260, 116, 1.59, 80, 70, W, 64, 0, 18, ("bp", 3600, .3), drive=34)),
        ("PRATO", -10, PRATO),
        ("RECO-RECO", -12, RECO),
        ("GANZA", -15, GANZA),
        ("CUICA AGUDA", -7, S("square", 560, -7, 60, 70, 110, 100, filt=("lp", 2100, .6, "all"), fenv=-.5)),
        ("AGOGO AGUDO", -8, AGO_A)]),
    ("PAGODE", "PAGODE", 0, [
        ("SURDO", -1, S("sine", 62, 5, 40, 24, 1100, 122, 1.59, 44, 10, W, 30, 0, 18, ("lp", 800, .1), drive=40)),
        ("TANTA ABAFADO", -3.5, G(SURDO_, 1, 110)),
        ("CAIXA", -3.5, G(CAIXA_, 2, 200)),
        ("PALMA", -4, PALMA),
        ("PLATINELA", -13, PLATI),
        ("PLATINELA ABERTA", -13, PLATA),
        ("PANDEIRO GRAVE", -5, PAND_G),
        ("TAMBORIM", -7, G(ARO_, 3)),
        ("PANDEIRO TAPA", -6, PAND_T),
        ("TANTA GRAVE", -0.5, G(SURDO_, 0)),
        ("TANTA TAPA", -5, S("sine", 265, 3, 8, 4, 80, 108, 1.7, 80, 20, W, 108, 2, 40, ("bp", 1100, .35), drive=60)),
        ("PRATO", -11, PRATO),
        ("RECO-RECO", -12, RECO),
        ("GANZA", -15, GANZA),
        ("REPIQUE DE MAO", -4, G(CONGA_, 6.5, 260)),
        ("REPIQUE ARO", -8, S("fm", 1250, 0, 5, 2, 110, 106, 1.9, 50, 20, W, 40, 0, 8, ("bp", 4200, .4)))]),
    ("FUNK BR", "TAMBORZAO", 0, [
        ("BUMBO", 0, S("sine", 54, 24, 30, 16, 420, 124, click=36, drive=64)),
        ("BUMBO BOCA", -2, S("tri", 72, 20, 46, 10, 130, 122, 2.0, 40, 12, W, 90, 0, 26, ("lp", 700, .45, "all"), fenv=1.6, drive=60)),
        ("CAIXA", -1, S("tri", 215, 7, 12, 0, 80, 92, 1.6, 60, 46, W, 120, 4, 130, ("hp", 1500, .15), drive=44)),
        ("PALMA", -2, S(None, src="clap", nlev=126, ndec=240, filt=("bp", 1350, .4), hpf=700)),
        ("CHIMBAL", -15, S(None, 240, src="cym", nlev=110, ndec=36, filt=("hp", 8400, .25), hpf=7000, click=10)),
        ("ABERTO", -12, S(None, 240, src="cym", nlev=106, nhold=16, ndec=300, filt=("hp", 7800, .25), hpf=6800)),
        ("BOCA TS", -14, S(None, src=W, nlev=118, nhold=30, ndec=80, filt=("bp", 4700, .68), hpf=3000)),
        ("ESTALO", -7, S("tri", 1500, 3, 6, 4, 60, 112, 1.47, 60, 16, W, 70, 0, 14, ("bp", 2300, .5, "all"), drive=60)),
        ("BOCA TCHA", -3, S("tri", 300, 5, 30, 0, 70, 60, src=W, nlev=124, nhold=26, ndec=80, filt=("bp", 2300, .6), fenv=.7, hpf=900, drive=30)),
        ("TAMBORZAO GRAVE", -1.5, S("sine", 102, 10, 46, 12, 260, 122, 1.59, 60, 34, W, 44, 0, 16, ("lp", 2200, .1), drive=46)),
        ("TAMBORZAO AGUDO", -3, S("sine", 176, 9, 34, 8, 190, 118, 1.59, 64, 46, W, 44, 0, 14, ("lp", 3200, .1), drive=40)),
        ("PRATO", -10, PRATO),
        ("BOCA TCHU", -4, S("tri", 190, 8, 50, 0, 90, 70, src=W, nlev=124, nhold=24, ndec=90, filt=("bp", 1050, .6), fenv=1.2, hpf=400, drive=30)),
        ("GANZA", -16, GANZA),
        ("ATABAQUE", -4, S("sine", 290, 5, 16, 4, 150, 118, 1.59, 60, 60, W, 60, 0, 14, ("bp", 2400, .3), drive=34)),
        ("LATA", -8, S("bell", 620, 0, 5, 4, 220, 110, filt=("bp", 2300, .4, "all"), click=8, drive=40))]),
    ("SALSA", "CUMBIA SALSA", 0, [
        ("BUMBO", -1, S("sine", 63, 8, 26, 8, 230, 122, 1.59, 40, 14, W, 36, 0, 14, ("lp", 1100, .1), drive=36)),
        ("TUMBADORA", -3, G(CONGA_, -1)),
        ("CONGA TAPA", -4, S("sine", 300, 3, 8, 2, 70, 90, 2.4, 100, 60, W, 120, 4, 46, ("bp", 1600, .3), drive=90)),
        ("CONGA ABAFADA", -7, G(CONGA_, 2, 90)),
        ("GUIRO CURTO", -13, GUI_C),
        ("GUIRO LONGO", -13, GUI_L),
        ("BONGO GRAVE", -5, S("sine", 320, 2, 10, 4, 250, 116, 1.5, 50, 40, W, 30, 0, 10, ("bp", 2200, .2), drive=8)),
        ("CLAVE", -7, G(CLAVE_)),
        ("BONGO AGUDO", -5, S("sine", 505, 2, 8, 4, 160, 116, 1.5, 60, 60, W, 40, 0, 10, ("bp", 3200, .25), drive=16)),
        ("TIMBAL GRAVE", -3.5, S("tri", 248, 3, 14, 8, 560, 112, 2.3, 100, 50, "metal", 60, 0, 160, ("bp", 3300, .4), drive=30)),
        ("TIMBAL AGUDO", -4, S("tri", 392, 3, 12, 6, 460, 110, 2.3, 100, 56, "metal", 60, 0, 140, ("bp", 4200, .4), drive=30)),
        ("PRATO", -10, PRATO),
        ("CASCARA", -11, G(ARO_, 6)),
        ("MARACAS", -20, G(GANZA_, 4, 320)),
        ("CONGA ABERTA", -3.5, G(CONGA_, 4)),
        ("CAMPANA", -7, G(SINO_, -2))]),
    ("MERENGUE", "DEMBOW", 0, [
        ("BUMBO", 0, S("sine", 55, 20, 28, 14, 330, 124, click=40, drive=48)),
        ("BUMBO GRAVE", 0, S("sine", 46, 18, 40, 60, 1200, 124, click=14, drive=44)),
        ("CAIXA DEMBOW", -1, S("tri", 280, 6, 10, 0, 85, 96, 1.6, 70, 54, W, 112, 0, 115, ("bp", 3000, .25), drive=44)),
        ("PALMA", -2.5, PALMA),
        ("CHIMBAL", -15, S(None, 230, src="metal", nlev=118, nhold=4, ndec=44, filt=("bp", 9600, .45), hpf=8000)),
        ("ABERTO", -12, S(None, 230, src="metal", nlev=110, nhold=16, ndec=290, filt=("bp", 9200, .4), hpf=7000)),
        ("TAMBORA ABAFADA", -5, S("sine", 150, 4, 14, 4, 90, 116, 1.59, 70, 16, W, 60, 0, 18, ("lp", 1500, .1), drive=24)),
        ("ARO DEMBOW", -6, S("tri", 1050, 3, 6, 4, 70, 114, 1.47, 70, 16, W, 50, 0, 10, ("bp", 2100, .45, "all"), drive=50)),
        ("CAIXA FINA", -3, S("tri", 390, 5, 8, 0, 50, 92, 1.6, 70, 60, W, 108, 0, 70, ("bp", 5200, .3), drive=30)),
        ("TAMBORA GRAVE", -1.5, S("sine", 112, 4, 26, 12, 480, 122, 1.59, 56, 22, W, 34, 0, 14, ("lp", 1600, .1), drive=26)),
        ("TAMBORA PALO", -5, S("tri", 720, 2, 6, 2, 90, 112, 2.9, 80, 30, W, 60, 0, 12, ("bp", 3300, .3), drive=50)),
        ("PRATO", -10, PRATO),
        ("GUIRA LONGA", -14, S("square", 150, -5, 150, 160, 60, 127, src=W, nlev=50, nhold=150, ndec=60, filt=("bp", 6600, .55, "all"), hpf=4000, level=10)),
        ("GUIRA CURTA", -15, S("square", 190, 0, 5, 30, 30, 127, src=W, nlev=50, nhold=26, ndec=30, filt=("bp", 7400, .55, "all"), hpf=4600, level=10)),
        ("CONGA", -4, G(CONGA_, 4)),
        ("CAMPANA", -7, S("bell", 660, 0, 5, 6, 380, 108, filt=("bp", 2700, .5, "all"), click=18))]),
]

# o desenho de cada posição (KD_* em drums.c: kit_desenho)
DESENHO = {
    "FORRO": "BUMBO BUMBO CAIXA PALMA TRIANGULO TRIANGULO TRIANGULO MADEIRA MADEIRA MADEIRA PANDEIRO PRATO SINO GANZA PANDEIRO SINO",
    "SAMBA": "SURDO SURDO CAIXA PALMA PANDEIRO GANZA CUICA MAO SINO SURDO TOM PRATO RASPA GANZA CUICA SINO",
    "PAGODE": "SURDO MAO CAIXA PALMA PANDEIRO PANDEIRO PANDEIRO MAO PANDEIRO MAO MAO PRATO RASPA GANZA MAO MADEIRA",
    "FUNK BR": "BUMBO BOCA CAIXA PALMA CHIMBAL ABERTO BOCA MADEIRA BOCA MAO MAO PRATO BOCA GANZA MAO SINO",
    "SALSA": "BUMBO MAO MAO MAO RASPA RASPA MAO MADEIRA MAO TOM TOM PRATO MADEIRA GANZA MAO SINO",
    "MERENGUE": "BUMBO BUMBO CAIXA PALMA CHIMBAL ABERTO SURDO MADEIRA CAIXA SURDO MADEIRA PRATO RASPA RASPA MAO SINO",
}

def tabela(niveis):
    """[(nome, estilo, crush, {gaveta: 22 bytes})]"""
    r = []
    for nome, estilo, crush, sons in KITS:
        assert len(sons) == 16 and len(nome) <= 8 and len(estilo) <= 12, nome
        r.append((nome, estilo, crush, {GAVETA[i]: [x & 255 for x in enc(s, niveis.get(nome, [0] * 16)[i])] for i, (_, _, s) in enumerate(sons)}))
    return r

def cabecalho(niveis):
    L = ["/* SPDX-License-Identifier: GPL-3.0-only", " * chuvaFM: gerado por tools/gen_kits_novos.py. Percussão brasileira e latina. */", "#pragma once",
         f"#define DS_NNOVOS {len(KITS)}u", "static const dkit_t DS_NOVOS[DS_NNOVOS] = {"]
    for nome, estilo, crush, t in tabela(niveis):
        L.append(f'    {{"{nome}", "{estilo}", 0x{crush:02X}, {{')
        for gav in g.LANES:
            v = list(t[gav]); v[17] = v[17] - 256 if v[17] > 127 else v[17]
            L.append("        {" + ", ".join(map(str, v)) + f"}},   /* {KITS[[k[0] for k in KITS].index(nome)][3][GAVETA.index(gav)][0]} */")
        L.append("    }},")
    L += ["};", "#define DS_NOVOS_TIPOS { \\\n" + ", \\\n".join("    {" + ", ".join("KD_" + x for x in DESENHO[k[0]].split()) + "}" for k in KITS) + "}", "#define DS_NOVOS_NOMES " + ", ".join(f'"{k[0]}"' for k in KITS), "#define DS_NOVOS_ESTILOS " + ", ".join(f'"{k[1]}"' for k in KITS)]
    return "\n".join(L) + "\n"

if __name__ == "__main__":
    f = Path(__file__).with_name("kits_novos_niveis.json")
    Path(sys.argv[1]).write_text(cabecalho(json.loads(f.read_text()) if f.exists() else {}))
    print(f"{len(KITS)} kits -> {sys.argv[1]}")
