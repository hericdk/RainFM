#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM, SMK-37 PRO: a cópia (tools/smk37_copia.py) e a conferência (tools/smk37_confere.py) contra o firmware de verdade no emulador,
com um cabo de mentira. Nenhuma porta MIDI é aberta.   smk37_cabo_teste.py [CÓPIA_DO_SLOOP_PRO.json]"""
import contextlib
import io
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / "tools"))
import smk37_copia as S  # noqa: E402
import smk37_confere as F  # noqa: E402

C, I = S.C, S.I
TMP = Path(tempfile.mkdtemp(prefix="smk37-cabo-"))
C.PASTA = TMP / "copias"
I.DELAY.update(hs=0.3, open=0)
ruim = 0


def ok(o, v, x=""):
    global ruim
    print(f"  {o:<92} {'ok' if v else 'FALHOU ' + str(x)}", flush=True)
    ruim += not v


class Emu:                                                     # um aparelho ligado (e a "porta" dele)
    def __init__(self, ident="SMK-37 Pro_900", nome="Felucca"):
        self.ident, self.nome, self.fila, self.lost = ident, nome, [], False
        self.p = subprocess.Popen(["node", str(R / "emulador/smk37_cabo.mjs")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.p.stdout.readline()

    def fala(self, l):
        self.p.stdin.write(l + "\n")
        self.p.stdin.flush()
        r = []
        while (x := self.p.stdout.readline().strip()) != ".":
            r.append(x)
        return r

    def nomes_crus(self):
        return [self.nome]

    input_names = output_names = nomes_crus

    def open(self, a, b):
        self.fila = []
        return self

    def send(self, d):
        d = bytes(d)
        if d == I.HS_QUERY:
            t = self.ident.encode()
            self.fila.append(b"\xF0" + I.pack7(bytes([0, 0x59, 0x11, 0, 0, 0]) + t + bytes(28 - len(t))) + b"\xF7")
        elif d[:4] == C.CAB:
            self.fila += [bytes.fromhex(x) for x in self.fala(d.hex())]
        return True

    def read(self, t):
        return self.fila.pop(0) if self.fila else None

    def drain(self):
        self.fila = []

    def close(self):
        pass

    def fim(self):
        self.p.stdin.close()
        self.p.wait()


def roda(f, argv, ap):
    o, e = io.StringIO(), io.StringIO()
    with contextlib.redirect_stderr(e):
        rc = f(argv, ap, o) if f is F.main else f(argv, ap, o, lambda _t: True)
    return rc, o.getvalue() + e.getvalue()


a = Emu()
for x in "patch patch patch 500ms p5 k1+3 k4+2 k5+1 patch 9000ms".split():
    a.fala("acao " + x)
antes = a.fala("ctl")
rc, t = roda(S.main, ["guardar", str(TMP / "um.json")], a)
ok("guardar: do SMK-37 para o arquivo", rc == 0, t)
m = C.abre(TMP / "um.json")[1]
ok("a cópia leva os CONTROLES, iguais aos do aparelho", m.get(12, b"").hex() == antes[0])
b = Emu()
limpo = b.fala("ctl")
rc, t = roda(S.main, ["devolver", str(TMP / "um.json")], b)
ok("devolver em outro SMK-37: tudo conferido", rc == 0 and "Pronto" in t, t)
ok("... e os controles são os da cópia", limpo != antes and b.fala("ctl") == antes)
ok("... nada fora da área permitida", b.fala("fora") == ["0"])
j = json.loads((TMP / "um.json").read_text())
for o in j["objects"]:
    if o["id"] == 12:
        d = bytearray(C.base64.b64decode(o["data"]))
        d[28], o["data"] = 99, ""
        o.update(data=C.base64.b64encode(bytes(d)).decode(), crc=C.crc(bytes(d)))
(TMP / "torto.json").write_text(json.dumps(j))
velho = b.fala("ctl")
rc, t = roda(S.main, ["devolver", str(TMP / "torto.json")], b)
x = bytes.fromhex(b.fala("ctl")[0])
ok("controles com um valor que não existe: recusados, ou corrigidos na entrada", x[28] < 6 and (rc != 0 or x != bytes(d)), (rc, t))
for nome, ident in (("um FM-1", "FM-1_900"), ("um SMK-37 Elite", "SMK-37 Elite_900")):
    a.ident = ident
    rc, t = roda(S.main, ["guardar", str(TMP / "nao.json")], a)
    ok(f"{nome}: esta cópia não fala com ele", rc == C.SAIDA["porta"] and not (TMP / "nao.json").exists(), t)
a.ident = "SMK-37 Pro_016"
rc, t = roda(S.main, ["guardar", str(TMP / "nao.json")], a)
ok("firmware de fábrica: diz que não se aplica", rc == C.SAIDA["firmware"], t)
a.ident = "SMK-37 Pro_900"
r = subprocess.run([sys.executable, "-B", "-c", "import sys; sys.path.insert(0,'tools'); import fm1_install as I, chuvafm_copia as C\n"
                    "class P:\n def nomes_crus(s): return ['Felucca']\n output_names=nomes_crus\n def open(s,a,b): return s\n lost=False\n"
                    " def send(s,d): s.v=d==I.HS_QUERY; return True\n def drain(s): pass\n def close(s): pass\n"
                    " def read(s,t):\n  t=b'SMK-37 Pro_900'; return b'\\xF0'+I.pack7(bytes([0,0x59,0x11,0,0,0])+t+bytes(28-len(t)))+b'\\xF7'\n"
                    "sys.exit(C.main(['guardar','/dev/null/x'],P()))"], cwd=R, capture_output=True, text=True)
ok("a cópia do FM-1 não fala com um SMK-37", r.returncode == C.SAIDA["porta"], r.stderr)

if len(sys.argv) > 1:
    f, m = C.abre(sys.argv[1])
    b2 = Emu()
    rc, t = roda(S.main, ["devolver", sys.argv[1]], b2)
    ok("a cópia feita no SLOOP PRO deste aparelho volta no RainFM", rc == 0 and "Pronto" in t, t)
    print("    " + t.replace("\n", "\n    "))
    b2.fala("ms 3000")
    ok("... e ele segue tocando", b2.fala("acao p1") == [] and b2.fala("fora") == ["0"])
    b2.fim()

rc, t = roda(F.main, ["saude"], a)
print("    " + t.replace("\n", "\n    "))
ok("conferência: a lista de números chega inteira", "pads (agora" in t and "OLHAR  memoria_ok" not in t, t)
a.fala("acao patch")
rc, t = roda(F.main, ["foto", str(TMP / "f.png")], a)
ok("foto da tela pelo cabo", rc == 0 and (TMP / "f.png").stat().st_size > 500, t)
g = a.fala("som")[0].split()
rc, t = roda(F.main, ["faz", "p1", "p2", "para", "@" + str(TMP / "g.png"), "k5+2", "patch"], a)
ok("aperta pads, botões e knobs pelo cabo", rc == 0 and int(a.fala("som")[0].split()[1]) >= int(g[1]) + 2, (t, g, a.fala("som")))
ok("... e nada fica preso", a.fala("som")[0].split()[2] == "0")
if len(sys.argv) > 2:
    shutil.copy(TMP / "f.png", sys.argv[2])
    shutil.copy(TMP / "g.png", sys.argv[2].replace(".png", "_para.png"))
a.fim(), b.fim()
shutil.rmtree(TMP, ignore_errors=True)
print("CABO DO SMK-37: FALHOU" if ruim else "cabo do SMK-37: tudo certo")
sys.exit(bool(ruim))
