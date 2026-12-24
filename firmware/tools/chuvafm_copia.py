#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# chuvaFM, sobre o Sloop (isod89) e o Felucca (Leo Kuroshita, Hügelton Instruments)
"""Cópia de segurança do FM-1 pelo cabo USB: guarda num arquivo tudo o que você criou e põe de volta.

  chuvafm_copia.py guardar [ARQUIVO]     do aparelho para o arquivo
  chuvafm_copia.py conferir ARQUIVO      vê se o arquivo está inteiro e o que tem nele (não usa o aparelho)
  chuvafm_copia.py devolver ARQUIVO      do arquivo para o aparelho (pede confirmação)

Opção: --porta NOME escolhe a porta MIDI, quando há mais de um aparelho ligado.

Entra na cópia: a música em andamento, as partes A a D, os sons guardados, os sons FM6, os kits SYN, as gavetas
USR1 a USR4, o MIDI, as cores e os ajustes. Serve para o Sloop 2.4 ou mais novo e para os firmwares feitos sobre
ele (FM1 Quest, winampFM, No Man Sky FM, chuvaFM). O arquivo é o mesmo do editor web do Sloop, nos dois sentidos.

Saída: 0 certo, 1 cancelado, 2 arquivo ou comando errado, 3 aparelho não encontrado (ou mais de um),
4 o cabo caiu ou o aparelho parou de responder, 5 a cópia não se aplica a este firmware, 6 o aparelho recusou.
"""
# O protocolo é o do editor do Sloop (firmware/src/editor.c; web/EDITOR_PROTOCOL.md, "backup / restore"):
# F0 7D 46 4C comando argumentos F7, uma pergunta por vez, sempre com resposta.
import argparse
import base64
import binascii
import datetime
import json
import os
import re
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fm1_install as I  # noqa: E402  (a conversa MIDI e a escolha da porta são as do instalador)

PASTA = Path.home() / "RainFM-backups"
CAB = bytes([0xF0, 0x7D, 0x46, 0x4C])
INFO, SMP_BEGIN, SMP_WRITE, SMP_END, SMP_ERASE, SMP_INFO = 1, 11, 12, 13, 14, 15
LISTA, LE, GRAVA = 34, 35, 36
# a ordem de devolver é a do editor web: os sons antes das músicas que usam eles, os ajustes depois, as gavetas no fim
ORDEM = (6, 7, 8, 9, 10, 11, 2, 3, 4, 5, 0, 1)
GAVETAS = (32, 33, 34, 35)
OPCIONAIS = (8, 9, 10, 11)                      # um firmware mais antigo pode não ter estes
NOME = {0: "música em andamento", 1: "ajustes", 2: "parte A", 3: "parte B", 4: "parte C", 5: "parte D",
        6: "sons guardados 1 a 16", 7: "sons guardados 17 a 32", 8: "sons FM6", 9: "kits SYN",
        10: "ajustes de MIDI", 11: "cores próprias", 32: "gaveta USR1", 33: "gaveta USR2", 34: "gaveta USR3",
        35: "gaveta USR4"}
MIDI_PADRAO = bytes(32) + bytes([1, 2, 3, 10, 2, 0, 0, 0])
CABEC_SMP, DADOS_SMP = 480, 512

# segundos; o teste encurta
TEMPO = {"info": 1.0, "lista": 8.0, "le": 1.5, "grava": 3.0, "fecha": 8.0, "marca": 2.0, "para": 0.2}

SAIDA = {"cancelado": 1, "arquivo": 2, "porta": 3, "cabo": 4, "firmware": 5, "recusou": 6}


class Erro(Exception):
    def __init__(self, tipo, texto):
        super().__init__(texto)
        self.tipo = tipo


class Refazer(Exception):
    """um pedaço não chegou inteiro: recomeça o item. rc: o motivo que o aparelho deu, se deu"""

    def __init__(self, rc=0):
        super().__init__()
        self.rc = rc


# ------------------------------------------------------------- os números ---

def n5(v):
    return bytes((v >> (7 * k)) & 127 for k in range(5))


def le5(a):
    return sum(a[k] << (7 * k) for k in range(5)) & 0xFFFFFFFF


def empacota(d):
    """grupos de 7 bytes: antes de cada um, os bits altos"""
    s = bytearray()
    for i in range(0, len(d), 7):
        g = d[i:i + 7]
        s.append(sum((b >> 7) << k for k, b in enumerate(g)))
        s += bytes(b & 127 for b in g)
    return bytes(s)


def desempacota(a):
    s = bytearray()
    for i in range(0, len(a), 8):
        s += bytes(b | ((a[i] >> k) & 1) << 7 for k, b in enumerate(a[i + 1:i + 8]))
    return bytes(s)


def crc(d):
    return zlib.crc32(d) & 0xFFFFFFFF


def texto(b):
    return "".join(chr(c) if 32 <= c < 127 else "" for c in b.split(b"\0")[0]).strip()


# ----------------------------------------------------------------- portas ---

class Portas(I.MidoBackend):
    def nomes_crus(self):                       # com os repetidos: dois aparelhos iguais têm o mesmo nome
        return list(self.mido.get_input_names())


def procura(portas, porta=None):
    """o único FM-1 ligado. Só fala com portas que têm nome de FM-1 (a regra do instalador)"""
    crus, saidas, achados = portas.nomes_crus(), portas.output_names(), []
    nomes = [n for n in dict.fromkeys(crus) if (porta.lower() in n.lower() if porta else I.PORT_RE.search(n))]
    try:
        for nome in nomes:
            saida = I.pair_output(nome, saidas)
            if not saida:
                continue
            try:
                link = portas.open(nome, saida)
            except Exception:
                continue
            ident = I.handshake(link, 2)
            if ident and I.model_of(ident.text) == "FM-1":
                achados.append((nome, ident, link))
            else:
                link.close()
        if not achados:
            lista = ", ".join(crus) if crus else "nenhuma"
            raise Erro("porta", "não achei o FM-1. Confira se ele está ligado, se o cabo é de dados e se nenhum outro "
                                "programa está usando ele (editor no navegador, programa de música).\n"
                                f"Portas MIDI que o computador vê: {lista}")
        if len(achados) > 1 or crus.count(achados[0][0]) > 1:
            linhas = "\n".join(f"  {n}  ({i.text})" for n, i, _ in achados)
            mesmo = len({n for n, _, _ in achados}) < 2
            raise Erro("porta", "há mais de um FM-1 ligado e não vou adivinhar qual é. Nada foi lido nem gravado.\n"
                       + linhas + ("\nOs dois têm o mesmo nome: deixe só um ligado e rode de novo."
                                   if mesmo else '\nDeixe só um ligado, ou escolha com --porta "NOME".'))
    except Erro:
        for _, _, link in achados:
            link.close()
        raise
    return achados[0]


# --------------------------------------------------------------- conversa ---

class Aparelho:
    """uma pergunta por vez. Se a resposta demora, uma marca (um pedido sem efeito, com um número único) diz se o
    aparelho já passou por ela: só então a pergunta é repetida, e nenhuma resposta atrasada é confundida com outra"""

    def __init__(self, link):
        self.link, self.marca = link, 0x40000000
        self.repetiu = False

    def envia(self, cmd, args):
        if not self.link.send(CAB + bytes([cmd]) + bytes(args) + b"\xF7"):
            raise Erro("cabo", "o cabo caiu ou o aparelho foi desligado.")

    def recebe(self, tempo):
        """(comando, argumentos) da próxima resposta do editor, ou None"""
        fim = time.monotonic() + tempo
        while True:
            p = self.link.read(min(0.25, max(0.0, fim - time.monotonic())))
            if p and p[:4] == CAB and len(p) > 5:
                return p[4], p[5:-1]
            if p is None and self.link.lost:
                raise Erro("cabo", "o cabo caiu ou o aparelho foi desligado.")
            if time.monotonic() >= fim:
                return None

    def espera(self, cmd, casa, tempo):
        fim = time.monotonic() + tempo
        while (falta := fim - time.monotonic()) > 0:
            r = self.recebe(falta)
            if r and r[0] == cmd and casa(r[1]):
                return r[1]
        return None

    def acerta(self, cmd, casa):
        """espera a fila esvaziar; devolve a resposta atrasada, se era só atraso"""
        minhas, achada = set(), None
        for _ in range(10):
            self.marca += 1
            minhas.add(self.marca)
            self.envia(LE, bytes([0]) + n5(self.marca) + b"\0\0")
            fim = time.monotonic() + TEMPO["marca"]
            while (falta := fim - time.monotonic()) > 0:
                r = self.recebe(falta)
                if not r:
                    break
                if r[0] == LE and len(r[1]) >= 7 and le5(r[1][2:]) in minhas:
                    return achada
                if r[0] == cmd and casa(r[1]):
                    achada = r[1]
        raise Erro("cabo", "o aparelho parou de responder.")

    def pede(self, cmd, args, casa, tempo):
        self.repetiu = False
        for _ in range(5):
            self.envia(cmd, args)
            r = self.espera(cmd, casa, TEMPO[tempo]) or self.acerta(cmd, casa)
            if r:
                return r
            self.repetiu = True
        raise Erro("cabo", "o aparelho não responde a um pedido da cópia.")

    # ---- quem é
    def info(self):
        self.link.drain()
        for _ in range(3):
            self.envia(INFO, b"")
            a = self.espera(INFO, lambda a: len(a) > 8, TEMPO["info"])
            if a:
                break
        else:
            return None
        try:
            fim = a.index(0)
            v, r = a[:fim].decode("ascii", "replace"), a[fim + 1:]
            o = {"versao": v, "pcount": r[1], "motores": []}
            n, r = r[0], r[5:]
            for _ in range(n):
                fim = r.index(0)
                o["motores"].append(r[:fim].decode("ascii", "replace"))
                r = r[fim + 1:]
            o["proto"] = r[1] if len(r) > 1 else 0
            return o
        except (ValueError, IndexError):
            return None

    # ---- ler
    def lista(self):
        a = self.pede(LISTA, b"", lambda a: len(a) >= 2 and (a[0] or len(a) == 2 + 11 * a[1]), "lista")
        if a[0]:
            raise Erro("firmware", "este firmware não reconhece a memória do aparelho, então nada fica guardado nele: "
                                   "não há o que copiar.")
        return [(a[k], le5(a[k + 1:]), le5(a[k + 6:])) for k in range(2, len(a), 11)]

    def le(self, oid, tam, anda):
        d = bytearray()
        while len(d) < tam:
            n, pos = min(256, tam - len(d)), n5(len(d))
            a = self.pede(LE, bytes([oid]) + pos + bytes([n & 127, n >> 7]),
                          lambda a: len(a) >= 9 and a[0] == oid and a[2:7] == pos, "le")
            x = desempacota(a[9:])
            if a[1] or len(x) != n:
                raise Refazer()
            d += x
            anda(n)
        return bytes(d)

    # ---- gravar
    def _grava(self, op, oid, resto, tempo="grava"):
        return self.pede(GRAVA, bytes([op, oid]) + resto, lambda a: len(a) == 3 and a[0] == op and a[1] == oid, tempo)[2]

    def grava(self, oid, d, anda):
        """um item, inteiro ou nada: o aparelho junta na memória, confere o CRC e só então troca.
        False: este firmware não tem este item"""
        rc = self._grava(0, oid, n5(len(d)) + n5(crc(d)))
        if rc in (1, 5) and oid in OPCIONAIS:
            return False
        if rc:
            self.recusa(oid, rc)
        for k in range(0, len(d), 256):
            if self._grava(1, oid, n5(k) + empacota(d[k:k + 256])):
                raise Refazer()
            anda(len(d[k:k + 256]))
        rc = self._grava(2, oid, b"", "fecha")
        if rc == 3:                             # tocando; ou ainda parando, logo depois de abrir a música devolvida
            time.sleep(TEMPO["para"])
        if rc in (2, 3, 5):
            raise Refazer(rc)
        if rc:
            self.recusa(oid, rc)
        return True

    def gavetas(self):
        return self.pede(SMP_INFO, b"", lambda a: len(a) > 2, "le")[0]

    def grava_gaveta(self, oid, d, anda):
        k = oid - 32

        def um(cmd, resto, tempo, n=1):
            a = self.pede(cmd, bytes([k]) + resto, lambda a: len(a) == n + 1 and a[:n] == (bytes([k]) + resto)[:n], tempo)
            return a[n]
        if not d:
            if um(SMP_ERASE, b"", "fecha"):
                self.recusa(oid, 4)
            return True
        if um(SMP_BEGIN, b"", "grava"):
            self.recusa(oid, 4)
        for p in range(DADOS_SMP, len(d), 256):
            if um(SMP_WRITE, n5(p)[:3] + empacota(d[p:p + 256]), "grava", 4):
                raise Refazer()
            anda(len(d[p:p + 256]))
        if um(SMP_END, empacota(d[:CABEC_SMP]), "fecha"):
            raise Refazer()
        return True

    def recusa(self, oid, rc):
        porque = {1: "ele não aceita este item", 2: "o conteúdo não serve para este firmware",
                  3: "a música está tocando. Aperte PLAY para parar e rode de novo",
                  4: "a memória dele não gravou", 5: "a conversa foi interrompida no meio"}.get(rc, f"código {rc}")
        raise Erro("recusou", f"o aparelho recusou {NOME.get(oid, oid)}: {porque}.")


# ---------------------------------------------------------------- arquivo ---

def versao(v):
    return re.sub(r"^FELUCCA\s+(?=\D*\d)", "", v or "?")


def abre(caminho):
    """o arquivo conferido -> (dados do arquivo, {item: bytes})"""
    try:
        f = json.loads(Path(caminho).read_text(encoding="utf-8"))
    except OSError as e:
        raise Erro("arquivo", f"não consegui abrir {caminho}: {e.strerror}")
    except ValueError:
        raise Erro("arquivo", f"{caminho} está estragado ou não é uma cópia do FM-1.")
    if not isinstance(f, dict) or f.get("format") != "sloop-backup" or not isinstance(f.get("objects"), list):
        raise Erro("arquivo", f"{caminho} não é uma cópia do FM-1.")
    m = {}
    for o in f["objects"]:
        try:
            oid, d = o["id"], base64.b64decode(o["data"], validate=True)
            certo = type(oid) is int and oid not in m and len(d) == o["len"] and crc(d) == o["crc"]
        except (KeyError, TypeError, ValueError, binascii.Error):
            certo, oid = False, o.get("id") if isinstance(o, dict) else None
        if not certo:
            raise Erro("arquivo", f"arquivo estragado: {NOME.get(oid, 'um item')} não confere. Nada foi gravado no aparelho.")
        m[oid] = d
    if not m.get(0) or not m.get(1):
        raise Erro("arquivo", "cópia incompleta: falta a música em andamento ou os ajustes. Nada foi gravado no aparelho.")
    if formato(m[0]) == 0:
        raise Erro("arquivo", "cópia estragada: a música em andamento não é um projeto do FM-1. Nada foi gravado no aparelho.")
    return f, m


def formato(d):
    """o formato do projeto: FUN6 -> 6; 0 não é projeto"""
    return d[0] - 0x30 if len(d) > 80 and d[1:4] == b"NUF" else 0


def motores_de(d, nomes):
    """os motores das três faixas de som de um projeto FUN6 (project.c proj_trk_t)"""
    if formato(d) != 6 or (len(d) - 80) % 4 or not nomes:
        return []
    passo = (len(d) - 80) // 4
    return [nomes[e] if (e := d[76 + passo * k + 132]) < len(nomes) else f"motor {e}" for k in range(3)]


def resumo(f, m):
    nomes = (f.get("aparelho") or {}).get("motores") or []
    r = [f"Firmware:             {versao(f.get('firmware'))}"]
    if f.get("date"):
        r.append(f"Feita em:             {f['date'][:16].replace('T', ' ')}")
    mot = motores_de(m[0], nomes)
    r.append("Música em andamento:  sim" + (f" ({', '.join(mot)} e bateria)" if mot else ""))
    partes = ["ABCD"[k] for k in range(4) if m.get(2 + k)]
    r.append("Partes guardadas:     " + (", ".join(partes) if partes else "nenhuma"))
    sons = []
    for k in (6, 7):
        d = m.get(k, b"")
        sons += [texto(d[p + 4:p + 16]) for p in range(8, len(d) - 191, 192) if 0 < d[p] < 255 and d[p + 4]]
    r.append(f"Sons guardados:       {len(sons)}" + (f" ({', '.join(sons)})" if sons else ""))
    if 8 in m:
        r.append(f"Sons FM6:             {bin(int.from_bytes(m[8][8:12], 'little')).count('1')}")
    if m.get(9):
        r.append("Kits SYN:             4")
    for k in GAVETAS:
        if k in m:
            d = m[k]
            r.append(f"Gaveta USR{k - 31}:          " + (f"{texto(d[8:16]) or 'sem nome'} ({(len(d) + 1023) // 1024} KB)" if d else "vazia"))
    r.append("Ajustes:              sim" + (", com cores próprias" if m.get(11) else ""))
    estranhos = [k for k in m if k not in NOME]
    if estranhos:
        r.append(f"Itens que não conheço: {len(estranhos)}")
    return "\n".join(r)


def nome_livre(p):
    q, k = p, 2
    while q.exists():
        q = p.with_name(f"{p.stem}_{k}{p.suffix}")
        k += 1
    return q


def agora(fim=""):
    return PASTA / (datetime.datetime.now().strftime("%Y-%m-%d_%H%M") + fim + ".json")


# --------------------------------------------------------------- comandos ---

class Barra:
    def __init__(self, out, oque, total):
        self.out, self.oque, self.total, self.feito, self.ult = out, oque, max(total, 1), 0, -1

    def __call__(self, n):
        self.feito += n
        p = min(100, self.feito * 100 // self.total)
        if p != self.ult and self.out.isatty():
            print(f"\r{self.oque} {p:3d}%", end="", file=self.out, flush=True)
            self.ult = p

    def fim(self):
        if self.ult >= 0:
            print(file=self.out)


def liga(portas, porta, out):
    nome, ident, link = procura(portas, porta)
    try:
        if ident.loader:
            raise Erro("firmware", "o FM-1 está no meio de uma instalação. Termine a instalação (rode o instalador de novo) "
                                   "e depois volte aqui.")
        if ident.text == "FM-1_000":
            raise Erro("firmware", "o FM-1 está no modo de resgate, que só instala. Desligue, ligue sem segurar botão e rode de novo.")
        if not 900 <= ident.version <= 999:
            raise Erro("firmware", f"este FM-1 está com firmware de outro autor ou de fábrica ({ident.text}). Esta cópia não se aplica: ela "
                                   "usa o editor do Sloop, que esse firmware não tem. O que foi criado nele não passa para o Sloop "
                                   "nem para o RainFM. Nada foi lido nem gravado.")
        ap = Aparelho(link)
        info = ap.info()
        if not info or info["proto"] < 7:
            raise Erro("firmware", f"o firmware deste FM-1 ({versao(info['versao']) if info else ident.text}) não tem a cópia do "
                                   "Sloop 2.4 ou mais novo. Nada foi lido nem gravado.")
    except BaseException:
        link.close()
        raise
    print(f"Aparelho: {versao(info['versao'])}, porta {nome}", file=out)
    return ap, info


def captura(ap, info, out):
    """tudo do aparelho, conferido -> o conteúdo do arquivo"""
    for _ in range(3):                          # mexeu no aparelho no meio: a foto muda, começa de novo
        lista, objetos = ap.lista(), []
        barra = Barra(out, "Guardando", sum(t for _, t, _ in lista))
        try:
            for oid, tam, soma in lista:
                d = ap.le(oid, tam, barra)
                if crc(d) != soma:
                    raise Refazer()
                objetos.append({"id": oid, "len": tam, "crc": soma, "data": base64.b64encode(d).decode()})
        except Refazer:
            continue
        finally:
            barra.fim()
        return {"format": "sloop-backup", "version": 1, "firmware": info["versao"],
                "date": datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
                "aparelho": {k: info[k] for k in ("proto", "pcount", "motores")}, "objects": objetos}
    raise Erro("cabo", "a cópia não conferiu três vezes seguidas. Não mexa no aparelho durante a cópia e rode de novo.")


def escreve(f, caminho):
    """grava ao lado, relê, confere e só então dá o nome final"""
    caminho.parent.mkdir(parents=True, exist_ok=True)
    tmp = caminho.with_name(caminho.name + ".incompleto")
    try:
        with open(tmp, "w", encoding="utf-8") as s:
            json.dump(f, s)
            s.flush()
            os.fsync(s.fileno())
        lido = abre(tmp)
        os.replace(tmp, caminho)
    except OSError as e:
        raise Erro("arquivo", f"não consegui gravar {caminho}: {e.strerror}")
    finally:
        if tmp.exists():
            tmp.unlink()
    return lido


def guardar(a, portas, out, pergunta):
    destino = Path(a.arquivo).expanduser().absolute() if a.arquivo else nome_livre(agora())
    if destino.exists():
        raise Erro("arquivo", f"{destino} já existe. Escolha outro nome.")
    ap, info = liga(portas, a.porta, out)
    try:
        lido = escreve(captura(ap, info, out), destino)
    finally:
        ap.link.close()
    print(resumo(*lido), file=out)
    print(f"\nCópia guardada e conferida:\n{destino}", file=out)
    return 0


def conferir(a, portas, out, pergunta):
    f, m = abre(a.arquivo)
    print(resumo(f, m), file=out)
    print(f"\nArquivo inteiro: {len(m)} itens conferidos.", file=out)
    return 0


def devolver(a, portas, out, pergunta):
    f, m = abre(a.arquivo)                      # o arquivo inteiro conferido antes de falar com o aparelho
    print(resumo(f, m) + "\n", file=out)
    ap, info = liga(portas, a.porta, out)
    feitos, comecou = [], False
    try:
        novo = max(formato(m.get(k, b"")) for k in (0, 2, 3, 4, 5))
        if novo > (6 if info["pcount"] >= 71 else 5):
            raise Erro("recusou", "esta cópia é de um firmware mais novo do que o do aparelho, que não sabe abrir essas músicas. "
                                  "Atualize o firmware primeiro. Nada foi gravado.")
        meus = (f.get("aparelho") or {}).get("motores") or []
        falta = sorted({x for k in (0, 2, 3, 4, 5) for x in motores_de(m.get(k, b""), meus) if x not in info["motores"]})
        if falta:
            print(f"Atenção: {', '.join(falta)} não existe neste firmware. As faixas que usam esse som abrem com outro.", file=out)
        print("Isto troca tudo o que está no aparelho pelo que está no arquivo. Antes, guardo uma cópia do que está nele agora.", file=out)
        if not pergunta("Pare a música. Para continuar, escreva SIM: "):
            print("Cancelado. Nada foi gravado.", file=out)
            return SAIDA["cancelado"]
        antes = nome_livre(agora("_antes-de-devolver"))
        _, tinha = escreve(captura(ap, info, out), antes)
        print(f"Cópia do que estava no aparelho:\n{antes}", file=out)
        # uma cópia sem estes dois itens é de um aparelho que os tinha de fábrica: voltam ao de fábrica
        pc, pr = (f.get("aparelho") or {}).get("pcount", 0), (f.get("aparelho") or {}).get("proto", 0)
        if 10 not in m and 10 in tinha and (pc >= 71 or _sloop26(f.get("firmware"))):
            m[10] = MIDI_PADRAO
        if 11 not in m and 11 in tinha and pr >= 11:
            m[11] = b""
        n_gav, pulou = ap.gavetas(), [k for k in m if k not in NOME]
        fila = []
        for oid in ORDEM + GAVETAS:
            if oid not in m or (oid not in (0, 1) and tinha.get(oid) == m[oid]):
                continue                        # já está igual: não gasta a memória do aparelho
            if oid in GAVETAS and oid - 32 >= n_gav:
                pulou.append(oid)
            else:
                fila.append(oid)
        barra = Barra(out, "Devolvendo", sum(len(m[k]) for k in fila))
        comecou = True
        try:
            for oid in fila:
                for _ in range(4):
                    ponto = barra.feito
                    try:
                        tem = (ap.grava_gaveta if oid in GAVETAS else ap.grava)(oid, m[oid], barra)
                        (feitos if tem else pulou).append(oid)
                        break
                    except Refazer as e:
                        barra.feito, rc = ponto, e.rc
                else:
                    if oid == 1 and rc == 2 and any(m[1][4:8]):     # a paleta gravada não existe neste firmware (o chuvaFM tem uma só)
                        m[1] = m[1][:4] + bytes(4) + m[1][8:]
                        fila.append(1)
                        continue
                    if rc:
                        ap.recusa(oid, rc)
                    raise Erro("cabo", f"{NOME[oid]} não chega inteiro ao aparelho. Troque o cabo ou a entrada USB.")
        finally:
            barra.fim()
        ficou = {oid: (t, c) for oid, t, c in ap.lista()}
        difere = [k for k in ORDEM + GAVETAS if k in m and k not in pulou and k not in (0, 1)
                  and ficou.get(k, (0, 0)) != (len(m[k]), crc(m[k])) and not (k == 10 and m[k] == MIDI_PADRAO and k not in ficou)]
    except Erro as e:
        if comecou:
            e.args = (f"{e}\nJá devolvidos: {', '.join(NOME[k] for k in feitos) or 'nenhum'}. "
                      "Cada item troca inteiro ou fica como estava; uma gaveta USR cortada no meio fica vazia. "
                      "Resolva o problema e rode o mesmo comando de novo: ele termina o que falta.",)
        raise
    finally:
        ap.link.close()
    if pulou:
        print("Este firmware não tem lugar para: " + ", ".join(str(NOME.get(k, f"item {k}")) for k in pulou), file=out)
    if difere:
        print("Devolvido, com adaptação ao formato deste firmware: " + ", ".join(NOME[k] for k in difere), file=out)
    print("Pronto: tudo devolvido e conferido. Espere 30 segundos sem mexer antes de desligar: "
          "é quando ele guarda a música em andamento.", file=out)
    return 0


def _sloop26(v):
    n = re.search(r"SLOOP (\d+)\.(\d+)", v or "")
    return bool(n) and (int(n[1]), int(n[2])) >= (2, 6)


def pergunta_tela(t):
    try:
        return input(t).strip().lower() == "sim"
    except EOFError:
        return False


def main(argv=None, portas=None, out=sys.stdout, pergunta=pergunta_tela):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="comando", required=True, metavar="guardar | conferir | devolver")
    for nome, f in (("guardar", guardar), ("conferir", conferir), ("devolver", devolver)):
        s = sub.add_parser(nome)
        s.add_argument("arquivo", nargs="?" if nome == "guardar" else None)
        if nome != "conferir":
            s.add_argument("--porta", metavar="NOME", help="a porta MIDI (parte do nome)")
        s.set_defaults(f=f)
    a = ap.parse_args(argv)
    try:
        if portas is None and a.comando != "conferir":
            try:
                portas = Portas()
            except ImportError:
                raise Erro("arquivo", "falta o mido. Rode: /usr/bin/python3 -m pip install --user mido python-rtmidi")
        return a.f(a, portas, out, pergunta)
    except Erro as e:
        print(f"Não deu: {e}", file=sys.stderr)
        return SAIDA[e.tipo]
    except KeyboardInterrupt:
        print("\nInterrompido. Se estava devolvendo, rode o mesmo comando de novo para terminar.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())
