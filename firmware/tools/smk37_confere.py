#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Conferência do RainFM no SMK-37 Pro pelo cabo USB, depois de instalar. Lê o estado e a tela, e aperta botões, pads e knobs como se
fossem os dedos. Não grava nada na memória do aparelho (o que se muda na tela é guardado por ele, como sempre).

  smk37_confere.py saude                       os números do aparelho, com o que se espera de cada um
  smk37_confere.py foto ARQUIVO.png            a tela de agora
  smk37_confere.py faz PASSO [PASSO ...]       em ordem: um botão (fx, scale, para, globe, patch, bt, arp, repeat, chord, seq, play, rec,
                                               oct-, oct+, knobbank, faderbank, menor, maior), p1..p16, k5+2 ou k1-1, 300ms, @arquivo.png;
                                               botao_ segura e -botao solta
  smk37_confere.py roteiro PASTA               passa pelas telas principais, tira as fotos e confere a saúde no começo e no fim

O volume do aparelho não é mexido: o roteiro toca alguns pads e a música por 4 segundos, num volume baixo se o MASTER estiver baixo."""
import struct
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import smk37_copia as S  # noqa: E402

C = S.C
SMK = 100
BOTAO = {"oct-": 4, "oct+": 5, "arp": 6, "repeat": 7, "scale": 8, "chord": 9, "globe": 10, "bt": 11, "patch": 12, "para": 13,
         "fx": 14, "seq": 15, "play": 16, "rec": 17, "knobbank": 0, "faderbank": 1, "menor": 2, "maior": 3, "env": 20, "lfo": 21}
CAMPOS = ["formato", "ligado_ms", "partidas", "memoria_ok", "dono_da_loja", "sram_baixa", "calibracao_de_fabrica", "pilha_livre", "pilha2_livre",
          "cpu_pct", "audio_max_us", "vozes_cortadas", "vozes_perdidas", "nucleo2", "nucleo2_atrasos", "nucleo2_pilha", "quedas",
          "varreduras", "adc_ok", "adc_falta", "pagina", "botoes", "roda_pitch", "roda_mod", "pedal", "bateria",
          "fader1", "fader2", "fader3", "fader4"] + [f"pad{i}" for i in range(1, 17)]
CORES = [(0, 0, 0), (255, 255, 255), (0, 64, 255), (118, 118, 118)] + [(v, v, v) for v in (32, 64, 96, 128, 160, 192, 224)] + [(255, 0, 255)] * 5


def pede(ap, resto, casa, n=1):
    for _ in range(4):
        ap.envia(SMK, resto)
        a = ap.espera(SMK, casa, 1.5)
        if a is not None:
            return a
    raise C.Erro("cabo", "o aparelho não respondeu à conferência. É o RainFM 1.1 do SMK-37 que está nele?")


def saude(ap):
    a = pede(ap, b"\0", lambda a: len(a) == 1 + 5 * len(CAMPOS) and a[0] == 0)
    d = {k: C.le5(a[1 + 5 * i:]) for i, k in enumerate(CAMPOS)}
    for i in range(1, 17):
        v = d[f"pad{i}"]
        d[f"pad{i}"] = (v & 1023, v >> 10 & 1023, v >> 20)      # agora, repouso, limiar a mais
    return d


def julga(d):
    """[(campo, valor, certo, o que é)]"""
    r = [("memoria_ok", d["memoria_ok"] == 1, "a memória do aparelho é uma das conhecidas: dá para guardar"),
         ("calibracao_de_fabrica", d["calibracao_de_fabrica"] == 1, "as curvas de força de fábrica foram lidas (0: usa as padrão)"),
         ("sram_baixa", d["sram_baixa"] == 1, "a memória de baixo passou no teste ao ligar"),
         ("nucleo2", d["nucleo2"] == 3, "o segundo núcleo trabalha (3)"),
         ("nucleo2_atrasos", d["nucleo2_atrasos"] == 0, "nenhum atraso do segundo núcleo"),
         ("quedas", d["quedas"] == 0, "nenhuma parada por erro"),
         ("audio_max_us", d["audio_max_us"] < 5800, "o pior bloco de som coube no tempo dele (5805 us)"),
         ("vozes_perdidas", d["vozes_perdidas"] == 0, "nenhuma voz perdida por falta de tempo"),
         ("pilha_livre", d["pilha_livre"] > 1024, "sobra pilha"),
         ("pilha2_livre", d["pilha2_livre"] > 512, "sobra pilha (a outra)"),
         ("adc_falta", d["adc_falta"] * 100 <= d["adc_ok"], "pads, faders e rodas respondem"),
         ("pads", all(d[f"pad{i}"][2] == 0 for i in range(1, 17)), "nenhum pad disparando sozinho"),
         ("faders", all(d[f"fader{i}"] < 128 for i in range(1, 5)), "faders na faixa")]
    return [(k, d.get(k, ""), certo, oque) for k, certo, oque in r]


def mostra(d, out):
    print("  " + ", ".join(f"{k} {v}" for k, v in d.items() if not k.startswith("pad") or k == "padrao"), file=out)
    print("  pads (agora, repouso, limiar a mais): " + " ".join("/".join(map(str, d[f"pad{i}"])) for i in range(1, 17)), file=out)
    r = julga(d)
    for k, v, certo, oque in r:
        print(f"  {'ok    ' if certo else 'OLHAR '} {k} {v}  {oque}", file=out)
    return all(x[2] for x in r)


def tela(ap):
    linhas = []
    for y in range(240):
        q = bytes([1, y & 127, y >> 7])
        a = pede(ap, q, lambda a: len(a) > 3 and a[:3] == q)
        b = C.desempacota(a[3:])
        if len(b) != 120:
            raise C.Erro("cabo", f"a linha {y} da tela veio incompleta.")
        linhas.append([p for x in b for p in (x & 15, x >> 4)])
    return linhas


def png(linhas, caminho, esc=2):
    crua = b"".join((b"\0" + b"".join(bytes(CORES[p]) * esc for p in li)) * esc for li in linhas)

    def bloco(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    Path(caminho).parent.mkdir(parents=True, exist_ok=True)
    Path(caminho).write_bytes(b"\x89PNG\r\n\x1a\n" + bloco(b"IHDR", struct.pack(">IIBBBBB", 240 * esc, 240 * esc, 8, 2, 0, 0, 0)) +
                              bloco(b"IDAT", zlib.compress(crua)) + bloco(b"IEND", b""))


class Mao:
    def __init__(self, ap, out):
        self.ap, self.out, self.seg = ap, out, 0

    def botoes(self):
        pede(self.ap, bytes([2]) + C.n5(self.seg), lambda a: a[:1] == b"\2")

    def espera(self, s):                                        # (segurar passa de 3 s: repete o pedido, senão ele solta sozinho)
        fim = time.monotonic() + s
        while (f := fim - time.monotonic()) > 0:
            time.sleep(min(f, 1.0))
            if self.seg:
                self.botoes()

    def passo(self, p):
        p = p.lower() if not p.startswith("@") else p
        if p.startswith("@"):
            png(tela(self.ap), p[1:])
            print(f"  foto: {p[1:]}", file=self.out)
        elif p.endswith("ms") and p[:-2].isdigit():
            self.espera(int(p[:-2]) / 1000)
        elif p[0] == "p" and p[1:].isdigit() and 1 <= int(p[1:]) <= 16:
            for f in (100, 0):
                pede(self.ap, bytes([3, int(p[1:]) - 1, f]), lambda a: a[:1] == b"\3")
                time.sleep(0.12)
        elif p[0] == "k" and len(p) > 2 and p[1] in "12345678" and p[2:].lstrip("+-").isdigit():
            pede(self.ap, bytes([4, int(p[1]) - 1, 64 + max(-60, min(60, int(p[2:])))]), lambda a: a[:1] == b"\4")
            time.sleep(0.15)
        elif p.endswith("_") and p[:-1] in BOTAO:
            self.seg |= 1 << BOTAO[p[:-1]]
            self.botoes()
            time.sleep(0.15)
        elif p in BOTAO:
            self.seg |= 1 << BOTAO[p]
            self.botoes()
            time.sleep(0.12)
            self.seg &= ~(1 << BOTAO[p])
            self.botoes()
            time.sleep(0.25)
        elif p[0] == "-" and p[1:] in BOTAO:
            self.seg &= ~(1 << BOTAO[p[1:]])
            self.botoes()
            time.sleep(0.15)
        else:
            raise C.Erro("arquivo", f"não conheço o passo {p}")

    def solta(self):
        self.seg = 0
        self.botoes()


ROTEIRO = """patch 700ms @01_home.png patch 700ms @02_home2.png patch 700ms @03_criador.png patch 1800ms @04_controles.png p1 300ms p5 300ms @05_pad5.png
para 700ms @06_ajustes.png para patch fx 700ms @07_fx.png fx_ 700ms @08_fx_seguro.png -fx patch seq 700ms @09_seq.png patch globe 700ms @10_globe.png
patch para 700ms @11_edit.png para 700ms @12_env.png para 700ms @13_lfo.png patch p9 200ms p10 200ms p11 200ms play 4000ms @14_tocando.png play 500ms patch"""


def main(argv=None, portas=None, out=sys.stdout):
    a = list(sys.argv[1:] if argv is None else argv)
    if not a or a[0] not in ("saude", "foto", "faz", "roteiro") or (a[0] != "saude" and len(a) < 2):
        print(__doc__, file=out)
        return 2
    ap = None
    try:
        ap, _ = C.liga(portas or C.Portas(), None, out)
        mao, certo = Mao(ap, out), True
        try:
            if a[0] == "saude":
                certo = mostra(saude(ap), out)
            elif a[0] == "foto":
                png(tela(ap), a[1])
            else:
                if a[0] == "roteiro":
                    print("Antes:", file=out)
                    certo = mostra(saude(ap), out)
                for p in a[1:] if a[0] == "faz" else ROTEIRO.split():
                    mao.passo("@" + str(Path(a[1]) / p[1:]) if a[0] == "roteiro" and p[0] == "@" else p)
                if a[0] == "roteiro":
                    print("Depois:", file=out)
                    certo = mostra(saude(ap), out) and certo
        finally:
            if mao.seg:
                mao.solta()
        return 0 if certo else 1
    except C.Erro as e:
        print(f"Não deu: {e}".replace("FM-1", "SMK-37"), file=sys.stderr)
        return C.SAIDA[e.tipo]
    finally:
        if ap:
            ap.link.close()


if __name__ == "__main__":
    sys.exit(main())
