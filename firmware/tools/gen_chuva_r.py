#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM, comparação fora do build padrão: um trecho de chuva gravada para o motor GRÃOS tocar em fatias sorteadas (CHUVA_R, eng_grain.c).
  gen_chuva_r.py ENTRADA --inicio S --seg S [--taxa 16000] --firmware felucca_samples.h    dentro do firmware, no conjunto 6 (vazio desde a 0.5)
  gen_chuva_r.py ENTRADA --inicio S --seg S [--taxa 22050] --wav SAIDA.wav                 para uma gaveta: fm1_sample_upload.py load 4 CHUVA SAIDA.wav:60:0-127
As fatias já entram e saem macias no motor: não precisa de laço nem de emenda. Precisa de numpy e do ffmpeg."""
import argparse
import re
import wave
from pathlib import Path

import numpy as np

import laco_gravacao as lg

p = argparse.ArgumentParser()
p.add_argument("entrada"), p.add_argument("--inicio", type=float, default=0), p.add_argument("--seg", type=float, default=1)
p.add_argument("--taxa", type=float, default=16000), p.add_argument("--firmware"), p.add_argument("--wav"), p.add_argument("--gaveta")
q = p.parse_args()
tx = lg.taxa_certa(q.taxa)
x = lg.abre(q.entrada, tx)[int(q.inicio * tx):int((q.inicio + q.seg) * tx) & ~1]
x = x * .89 / np.abs(x).max()
s = [int(round(v * 32767)) for v in x]
b, _ = lg.sio.ima_encode(s, 0)
r = round(tx / 44100 * 65536)
if q.wav:
    with wave.open(q.wav, "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(round(tx)), w.writeframes(np.array(s, "<i2").tobytes())
if q.gaveta:
    import struct, zlib
    cab = struct.pack("<IHBB8sII8x", 0x504D5346, 1, 1, 0, b"CHUVA\0\0\0", len(b), zlib.crc32(b)) + struct.pack("<5I2h4B", 0, len(s), 0, len(s) - 1, r, 960, 0, 0, 0, 127, 1)
    Path(q.gaveta).write_bytes(cab.ljust(512, b"\0") + b)
if q.firmware:
    G = Path(q.firmware)
    t = G.read_text()
    tam = int(re.search(r"SMP_DATA\[(\d+)\]", t)[1])
    a = t.index("SMP_ZONES[] = {")
    nz = t[a:t.index("static const smp_set_t SMP_SETS")].count("\n    {")
    i = t.index("SMP_DATA[")
    f = t.index("};", i)
    t = t[:i] + t[i:f].replace(f"SMP_DATA[{tam}]", f"SMP_DATA[{tam + len(b)}]", 1).rstrip().rstrip(",") + "," + ",".join(map(str, b)) + "\n" + t[f:]
    f = t.index("};", t.index("SMP_ZONES[] = {"))
    t = t[:f] + f"    {{{tam}, {len(s)}, 0, {len(s) - 1}, {r}, 960, 0, 0, 0, 127, 1}},\n" + t[f:]
    t, n = re.subn(r'\{"VAZIO", \d+, 0\}', f'{{"CHUVA", {nz}, 1}}', t)
    assert n == 1, "o conjunto 6 não está vazio"
    G.write_text(t)
print(f"{len(s)} amostras a {tx:.0f} Hz: {len(b)} B de dados + 28 B de zona")
