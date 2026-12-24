#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM: de uma gravação comprida (WAV, OGG... o que o ffmpeg abre) a um laço sem emenda no formato das gravações do firmware
(IMA ADPCM, 4 bits, mono). Serve a sons sem nota: chuva, mar, vento. Precisa de numpy e do ffmpeg.

  laco_gravacao.py ENTRADA SAIDA [--seg 1.0] [--taxa 22050] [--inicio S] [--raiz 60] [--nome CHUVA] [--cruza 0.15]
  laco_gravacao.py --pesos          quanto pesa um laço de 0,5, 1 e 2 s
  laco_gravacao.py --teste          gera um arquivo, faz o laço e confere a emenda

Sem --inicio, escolhe o trecho mais parado e sem gota que se destaque (é ela que denuncia a volta). Escreve:
  SAIDA.adpcm   os dados, como entram em SMP_DATA          SAIDA.txt   a linha de SMP_ZONES e os bytes
  SAIDA.gaveta  a gaveta USR inteira (cabeçalho de 512 B + dados), como fica na memória do FM-1
  SAIDA.wav     o que o firmware toca: três voltas, já decodificadas
A emenda: o fim do trecho se mistura (potência igual) ao que vinha antes do começo dele, e PRE amostras do fim vão na frente do laço, para o
decodificador já estar no passo certo quando a volta recomeça (o firmware guarda esse estado: pred e idx de smp_zone_t)."""
import argparse
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sampleio as sio  # noqa: E402

PRE = 128
ZONA = 28                                    # sizeof(smp_zone_t)


def taxa_certa(t):
    """o motor lê a taxa em passos de 1/256 de 44100"""
    return max(1, round(t * 256 / 44100)) * 44100 / 256


def abre(arq, taxa):
    p = subprocess.run(["ffmpeg", "-v", "error", "-i", str(arq), "-ac", "1", "-ar", "44100", "-f", "f32le", "-"], capture_output=True, check=True)
    x = np.frombuffer(p.stdout, "<f4").astype(float)
    n = len(x)                               # a taxa nova pelo espectro: o corte é exato e nada dobra para baixo
    m = int(round(n * taxa / 44100))
    X = np.fft.rfft(x)
    Y = X[:m // 2 + 1].copy()
    f = np.arange(len(Y)) / (m / 2)
    Y *= np.clip((1 - f) / .06, 0, 1)
    return np.fft.irfft(Y, m) * m / n


def escolhe(x, n, c, taxa):
    """o começo do trecho: nível parado, cor igual à da gravação toda, sem pico"""
    j = int(taxa * .02)
    e = np.convolve(x * x, np.ones(j) / j, "same") + 1e-12
    geral = 10 * np.log10(np.mean(x * x) + 1e-12)
    melhor = None
    for a in range(c, len(x) - n, max(1, int(taxa * .05))):
        d = 10 * np.log10(e[a:a + n:j])
        nota = d.std() + .5 * (d.max() - np.median(d)) + .5 * abs(np.median(d) - geral) + 20 * np.log10(np.abs(x[a:a + n]).max() / (np.sqrt(np.mean(x[a:a + n] ** 2)) + 1e-9)) / 4
        if melhor is None or nota < melhor[0]:
            melhor = nota, a
    if melhor is None:
        raise SystemExit("a gravação é mais curta que o laço pedido mais a mistura")
    return melhor[1]


def laco(x, taxa, seg, inicio, cruza):
    n, c = int(seg * taxa) & ~1, int(min(cruza, seg / 2) * taxa)
    a = escolhe(x, n, c, taxa) if inicio is None else max(c, int(inicio * taxa))
    if a + n > len(x):
        raise SystemExit("o trecho passa do fim da gravação")
    y = x[a:a + n].copy()
    t = np.linspace(0, np.pi / 2, c, endpoint=False)
    y[n - c:] = y[n - c:] * np.cos(t) + x[a - c:a] * np.sin(t)     # o fim vira o que vinha antes do começo
    y -= y.mean()
    return y * .89 / np.abs(y).max(), a / taxa


def decodifica(b, n, pred=0, idx=0):
    o = np.zeros(n)
    for i in range(n):
        k = b[i >> 1] >> 4 if i & 1 else b[i >> 1] & 15
        s = sio.IMA_STEP[idx]
        d = (s >> 3) + (s if k & 4 else 0) + (s >> 1 if k & 2 else 0) + (s >> 2 if k & 1 else 0)
        pred = max(-32768, min(32767, pred - d if k & 8 else pred + d))
        idx = max(0, min(88, idx + sio.IMA_IDX[k & 7]))
        o[i] = pred
    return o


def faz(arq, sai, seg=1.0, taxa=22050, inicio=None, raiz=60, nome="CHUVA", cruza=.15):
    taxa = taxa_certa(taxa)
    y, a = laco(abre(arq, taxa), taxa, seg, inicio, cruza)
    s = [int(round(v * 32767)) for v in np.concatenate([y[-PRE:], y])]
    b, (pred, idx) = sio.ima_encode(s, PRE)
    r = round(taxa / 44100 * 65536)
    z = (0, len(s), PRE, len(s) - 1, r, raiz * 16, pred, idx, 0, 127, 1)
    nm = nome.upper().encode()[:8].ljust(8, b"\0")
    cab = struct.pack("<IHBB8sII8x", 0x504D5346, 1, 1, 0, nm, len(b), zlib.crc32(b)) + struct.pack("<5I2h4B", *z)
    d = decodifica(b, len(s))
    volta = decodifica(b[PRE // 2:], len(s) - PRE, pred, idx)
    tudo = np.concatenate([d, volta, volta])
    sai = Path(sai)
    sai.with_suffix(".adpcm").write_bytes(b)
    sai.with_suffix(".gaveta").write_bytes(cab.ljust(512, b"\0") + b)
    with wave.open(str(sai.with_suffix(".wav")), "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(round(taxa))
        w.writeframes(tudo.astype("<i2").tobytes())
    q = 10 * np.log10(np.mean(np.array(s, float) ** 2) / (np.mean((d - s) ** 2) + 1e-9))
    txt = (f"de {a:.2f} s a {a + seg:.2f} s, {taxa:.1f} Hz, {len(s)} amostras: {len(b)} B de dados + {ZONA} B de zona = {len(b) + ZONA} B"
           f"; na gaveta USR, {len(b) + 512} B de 81920. Ruído da conversão: {q:.0f} dB abaixo\n    {{off, {', '.join(map(str, z[1:]))}}},")
    sai.with_suffix(".txt").write_text(txt + "\n")
    return txt, volta, taxa


def emenda(volta, taxa):
    """o ponto da volta contra os outros pontos do laço: o salto e o nível de 10 ms (dB)"""
    v = np.concatenate([volta, volta])
    n, j = len(volta), int(taxa * .01)
    dif = np.abs(np.diff(v))
    niv = np.array([10 * np.log10(np.mean(v[i:i + j] ** 2) + 1e-9) for i in range(0, n, j)])
    na = 10 * np.log10(np.mean(v[n - j // 2:n + j // 2] ** 2) + 1e-9)
    return dif[n - 1] / np.percentile(dif, 99), na - np.median(niv), niv.std()


def teste():
    fs, r = 44100, np.random.default_rng(5)
    X = np.fft.rfft(r.standard_normal(fs * 8))
    X /= np.sqrt(np.arange(len(X)) + 20)
    x = np.fft.irfft(X)
    for p in r.integers(0, len(x) - 900, 60):
        t = np.arange(900)
        x[p:p + 900] += x.std() * 4 * np.sin(t * r.uniform(.1, .4)) * np.exp(-t / 150)
    x *= .7 / np.abs(x).max()
    ruim = 0
    with tempfile.TemporaryDirectory() as d:
        w = Path(d) / "gerado.wav"
        with wave.open(str(w), "wb") as f:
            f.setnchannels(2), f.setsampwidth(2), f.setframerate(fs)
            f.writeframes(np.repeat((x * 32767).astype("<i2"), 2).tobytes())
        o = Path(d) / "gerado.ogg"
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", w, "-c:a", "flac", o], check=True)
        for arq in (w, o):
            for seg, tx in ((.5, 16000), (1, 22050), (2, 22050)):
                txt, v, t = faz(arq, Path(d) / "s", seg, tx)
                s, n, dp = emenda(v, t)
                g = (Path(d) / "s.gaveta").read_bytes()
                ok = s < 1.5 and abs(n) < 4 * dp + 1 and zlib.crc32(g[512:]) == struct.unpack_from("<I", g, 20)[0]
                ruim += not ok
                print("ok   " if ok else "FALHA", arq.suffix, f"{seg} s a {t:.0f} Hz: {len(g) - 512} B; salto na volta {s:.2f} do normal; nível {n:+.1f} dB (o laço varia {dp:.1f})")
    return ruim


if __name__ == "__main__":
    if "--teste" in sys.argv:
        sys.exit(1 if teste() else 0)
    if "--pesos" in sys.argv:
        for tx in (16000, 22050):
            print(f"{taxa_certa(tx):.0f} Hz:", "; ".join(f"{s} s = {((int(s * taxa_certa(tx)) & ~1) + PRE) // 2 + ZONA} B" for s in (.5, 1, 2)))
        sys.exit()
    p = argparse.ArgumentParser()
    p.add_argument("entrada"), p.add_argument("saida")
    p.add_argument("--seg", type=float, default=1), p.add_argument("--taxa", type=float, default=22050), p.add_argument("--inicio", type=float)
    p.add_argument("--raiz", type=int, default=60), p.add_argument("--nome", default="CHUVA"), p.add_argument("--cruza", type=float, default=.15)
    q = p.parse_args()
    t, v, tx = faz(q.entrada, q.saida, q.seg, q.taxa, q.inicio, q.raiz, q.nome, q.cruza)
    s, n, dp = emenda(v, tx)
    print(t), print(f"emenda: salto {s:.2f} do normal, nível {n:+.1f} dB (o laço varia {dp:.1f})")
