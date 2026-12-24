#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Cópia de segurança do SMK-37 Pro pelo cabo USB. É o chuvafm_copia.py com a trava trocada: só fala com um SMK-37 Pro
(o do FM-1 só fala com um FM-1), e leva também a HOME CONTROLES (o que cada pad, knob, fader e roda faz).

  smk37_copia.py guardar [ARQUIVO]     do aparelho para o arquivo (só lê)
  smk37_copia.py conferir ARQUIVO      vê se o arquivo está inteiro (não usa o aparelho)
  smk37_copia.py devolver ARQUIVO      do arquivo para o aparelho (pede confirmação)

Serve com o RainFM, o SLOOP PRO e o Snoop37 no SMK-37 Pro. Uma cópia feita no SLOOP PRO volta no RainFM: as músicas, os sons e os kits;
o mapa de botões dele não vem, porque o nosso é outro."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fm1_install as I  # noqa: E402

de_quem = I.model_of
import smk37_instala  # noqa: E402,F401  (a identidade e os nomes de porta do SMK-37)
import chuvafm_copia as C  # noqa: E402

MODELO = "SMK-37 Pro"
I.model_of = lambda t: "FM-1" if de_quem(t) == MODELO else "outro"       # (o "FM-1" de C.procura, aqui, é o SMK-37 Pro)
C.PASTA = Path.home() / "RainFM-backups/smk37"
C.ORDEM += (12,)
C.OPCIONAIS += (12,)
C.NOME[12] = "HOME CONTROLES"
liga_base = C.liga


def liga(portas, porta, out):
    ident = C.procura(portas, porta)[1:]
    texto = ident[0].text
    ident[1].close()
    if texto == MODELO + "_000":
        raise C.Erro("firmware", "o SMK-37 está no modo de resgate, que só instala. Desligue, ligue sem segurar botão e rode de novo.")
    return liga_base(portas, porta, out)


C.liga = liga


class Troca:                                                    # as frases do outro programa, com o nome deste aparelho
    def __init__(self, s):
        self.s = s

    def write(self, t):
        return self.s.write(t.replace("FM-1", "SMK-37"))

    def __getattr__(self, n):
        return getattr(self.s, n)


def main(argv=None, portas=None, out=None, pergunta=C.pergunta_tela):
    C.__doc__ = __doc__
    velho, sys.stderr = sys.stderr, Troca(sys.stderr)
    try:
        return C.main(argv, portas, Troca(out or sys.stdout), pergunta)
    finally:
        sys.stderr = velho


if __name__ == "__main__":
    sys.exit(main())
