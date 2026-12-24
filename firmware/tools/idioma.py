#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""RainFM: outro idioma nas telas, do mesmo código. Copia a árvore do firmware para build/<idioma>/firmware trocando cada texto de tela pelo do
dicionário; lá dentro compilar.sh, emulador/compila.sh e tests/run_tests.sh são os de sempre. O português não passa por aqui.

  tools/idioma.py en              faz (ou atualiza) build/en/firmware
  tools/idioma.py en --lista      só confere: diz o que falta, o que sobra e o que não cabe. Não escreve nada
  tools/idioma.py en --falta      os textos sem tradução em JSON, prontos para colar num dicionário
  tools/idioma.py en --sonda      a árvore também anota cada texto que a tela escreve (tests/idioma_telas.mjs)
  tools/idioma.py pt              a árvore sem trocar nada (serve para provar que a cópia não muda o binário; com --sonda, para comparar)

O dicionário é idiomas/<idioma>.json mais todo idiomas/<idioma>-*.json, na ordem do nome (o de outro aparelho só traz o que ele tem a mais):
  "textos"   {"no código": "na tela"}. A chave é o texto como está entre aspas no .c. Só num arquivo: "tela.c|SOBE"; só dentro de uma função
             ou tabela: "tela.c@RI_MENU_PT|SOBE" (vale a mais estreita). "" tira o texto. Letra por letra ('S','O','M') conta como "SOM"
  "ficam"    os textos que não mudam: já em inglês, nome próprio, chave, protocolo
  "codigo"   [{"arquivo", "de", "para"}]: um trecho exato do código, trocado inteiro; o que está nele não passa pelos textos
  "gerados"  o mesmo que "textos", para os .h que as ferramentas escrevem (felucca_samples.h)
  "sem"      chaves dos dicionários de antes que esta árvore não tem mais (o outro aparelho tirou a tela)
Falha com a lista: texto com letra que não está em lugar nenhum; chave que não existe mais; texto que não cabe no vetor ou no recado."""
import json
import os
import re
import shutil
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
TOK = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|[A-Za-z_]\w*|[(){}\[\]=;,]|\n[ \t]*#[ \t]*(?:include|error|pragma)[^\n]*', re.S)
FORA = {"_Static_assert", "__attribute__", "asm", "__asm__", "section"}       # o que está dentro destes não é texto
RECADO = 27                                                                   # letras (bytes) de ui.msg, sem o zero


def conteudo(s):
    """os bytes que o C guarda para um texto como escrito (sem o zero do fim)"""
    s = re.sub(r"\\x[0-9A-Fa-f]+|\\[0-7]{1,3}|\\.", "\x01", s)
    return len(s.encode("utf-8"))


def letras(s):
    return bool(re.search(r"[A-Za-z]|[^\x00-\x7f]", re.sub(r"\\x[0-9A-Fa-f]+|\\[0-7]{1,3}|\\.", "", s)))


def le_textos(t):
    """[(de, até, texto, função ou tabela, é 'l','e','t','r','a', nome do vetor mais perto)] de um .c"""
    out, pilha, nome, ult, chars = [], [], "", "", []
    prof = 0

    def fecha():
        if len(chars) >= 3:
            out.append((chars[0][0], chars[-1][1], "".join(c[2] for c in chars), nome, True, pilha[-1] if pilha else ""))
        chars.clear()
    for m in TOK.finditer("\n" + t):
        a, x = m.start() - 1, m.group(0)
        b = m.end() - 1
        if x[0] == "\n" or x[:2] in ("/*", "//"):
            continue
        if x[0] == "'":
            if len(x) == 3:
                chars.append((a, b, x[1]))
            continue
        if x == ",":
            continue
        fecha()
        if x[0] == '"':
            if not any(p in FORA for p in pilha):
                out.append((a, b, x[1:-1], nome, False, ult))
            continue
        if x in "([":
            if prof == 0 and not pilha and ult not in FORA and t[:a].rstrip()[-1:] != "]":
                nome = ult
            pilha.append(ult if x == "(" else "")
        elif x in ")]":
            if pilha:
                pilha.pop()
        elif x == "{":
            prof += 1
        elif x == "}":
            prof -= 1
            if prof <= 0:
                prof, pilha = 0, []
        elif x == "=" and prof == 0 and not pilha:
            nome = nome if t[:a].rstrip().endswith("]") else ult
        elif x == ";":
            pilha = []
        elif x not in "=;":
            ult = x
    fecha()
    return sorted(out)


VETOR = re.compile(r"\bchar\s+(\w+)((?:\s*\[[^\]\n]*\])+)\s*(?:__attribute__\s*\(\(.*?\)\)\s*)?=\s*")


def vetores(t):
    """[(de, até, bytes por texto)] das tabelas char X[..][N] = {...} e char x[N] = "..." """
    r = []
    for m in VETOR.finditer(t):
        n = re.findall(r"\[([^\]]*)\]", m.group(2))[-1].strip()
        if not n.isdigit():
            continue
        i = m.end()
        if t[i] == "{":
            k, prof = i, 0
            for y in re.finditer(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|[{}]', t[i:]):
                prof += {"{": 1, "}": -1}.get(y.group(0), 0)
                if not prof:
                    k = i + y.end()
                    break
        else:
            k = t.index(";", i)
        r.append((i, k, int(n)))
    return r


class Dicionario:
    def __init__(self, idioma, raiz):
        self.textos, self.ficam, self.codigo, self.gerados, self.usados = {}, set(), [], {}, set()
        arqs = [p for p in [raiz / f"idiomas/{idioma}.json", *sorted((raiz / "idiomas").glob(f"{idioma}-*.json"))] if p.exists()]
        if not arqs:
            raise SystemExit(f"idioma: falta idiomas/{idioma}.json")
        for p in arqs:
            d = json.loads(p.read_text(encoding="utf-8"))
            for k in d.get("sem", []):
                self.textos.pop(k, None), self.gerados.pop(k, None), self.ficam.discard(k)
                self.codigo = [c for c in self.codigo if c["de"] != k]
            for k in d.get("textos", {}):
                self.ficam.discard(k)
            for k in d.get("ficam", []):
                self.textos.pop(k, None)
            self.textos.update(d.get("textos", {}))
            self.gerados.update(d.get("gerados", {}))
            self.ficam.update(d.get("ficam", []))
            self.codigo += d.get("codigo", [])

    def acha(self, arq, simb, s):
        if re.fullmatch(r"RainFM [0-9.]+", s):
            return s
        for k in (f"{arq}@{simb}|{s}", f"{arq}|{s}", s):
            if k in self.textos:
                self.usados.add(k)
                return self.textos[k]
            if k in self.ficam:
                self.usados.add(k)
                return s
        return None


def troca(arq, t, dic, erros, falta):
    """o .c em outro idioma"""
    fixo, muda = [], []
    for n, c in enumerate(dic.codigo):
        if c["arquivo"] != arq:
            continue
        i = t.find(c["de"])
        if i < 0 or t.find(c["de"], i + 1) >= 0:
            erros.append(f"{arq}: o trecho de \"codigo\" {'não existe mais' if i < 0 else 'aparece mais de uma vez'}: {c['de'][:90]}")
            continue
        dic.usados.add(("codigo", n))
        fixo.append((i, i + len(c["de"])))
        muda.append((i, i + len(c["de"]), c["para"]))
    vet = vetores(t)
    for a, b, s, simb, solto, perto in le_textos(t):
        if not letras(s) or any(i <= a < j for i, j in fixo):
            continue
        novo = dic.acha(arq, simb, s)
        onde = f"{arq}:{t.count(chr(10), 0, a) + 1}"
        if novo is None:
            falta.append((s, onde, simb))
            continue
        for i, j, n in vet:
            if i <= a < j and conteudo(novo) + 1 > max(n, conteudo(s) + 1 if conteudo(s) >= n else 0):
                erros.append(f"{onde}: \"{novo}\" não cabe em {n} B")
        if perto == "ui_message" and conteudo(novo) > RECADO:
            erros.append(f"{onde}: recado com mais de {RECADO} letras: \"{novo}\"")
        if s.count("\\0") != novo.count("\\0") and novo and s.endswith("\\0") != novo.endswith("\\0"):
            erros.append(f"{onde}: \"{novo}\" perdeu o \\0 do fim")
        if s.count("|") != novo.count("|") and arq != "tela_ajuda.c":
            erros.append(f"{onde}: \"{novo}\" tem outro número de |")
        if novo != s:
            muda.append((a, b, ",".join(f"'{x}'" for x in novo) if solto else f'"{novo}"'))
    for a, b, n in sorted(muda, reverse=True):
        t = t[:a] + n + t[b:]
    return t


def cabecalho(p, idioma, raiz=RAIZ):
    """um .h gerado, já escrito: os nomes que vão à tela. Chamado pela ferramenta que o escreve, na árvore do idioma"""
    dic, falta, erros = Dicionario(idioma, raiz), [], []
    dic.textos.update(dic.gerados)
    t = p.read_text(encoding="utf-8")
    dic.codigo = []
    t = troca(p.name, t, dic, erros, falta)
    erros += [f'"gerados": não existe mais "{k}"' for k in dic.gerados if k not in dic.usados]
    if falta or erros:
        raise SystemExit("idioma: " + p.name + ": " + "; ".join(erros + [f'falta "{s}" ({o})' for s, o, _ in falta]))
    p.write_text(t, encoding="utf-8")


def escreve(p, t):                                            # só o que mudou: a data dos outros fica, e nada se refaz à toa
    b = t.encode("utf-8")
    if not p.exists() or p.is_symlink() or p.read_bytes() != b:
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(b)


def copia(de, para):
    for d, sub, arqs in os.walk(de):
        r = Path(d).relative_to(de)
        sub[:] = [s for s in sub if s != "__pycache__"]
        (para / r).mkdir(parents=True, exist_ok=True)
        for f in arqs:
            a, b = Path(d) / f, para / r / f
            if not b.exists() or b.read_bytes() != a.read_bytes():
                shutil.copy2(a, b)
    for d, _, arqs in os.walk(para):                         # o que saiu da árvore sai daqui
        for f in arqs:
            if not (de / Path(d).relative_to(para) / f).exists() and "__pycache__" not in d:
                (Path(d) / f).unlink()


def testes(idioma, raiz, dest, dic):
    """os textos que os testes esperam, pelo mesmo dicionário: só o texto inteiro entre aspas, igual a uma chave sem arquivo.
    idiomas/testes-<idioma>.json (e testes-<idioma>-*.json): "trocas" {"arquivo": [["de", "para"], ...]}, trechos exatos, antes; "ficam" {"arquivo": [...]}"""
    x = {"trocas": {}, "ficam": {}}
    for p in [raiz / f"idiomas/testes-{idioma}.json", *sorted((raiz / "idiomas").glob(f"testes-{idioma}-*.json"))]:
        for q, v in (json.loads(p.read_text(encoding="utf-8")) if p.exists() else {}).items():
            for a, l in v.items():
                x[q].setdefault(a, []).extend(l)
    ruim = []
    for f in sorted((raiz / "tests").iterdir()):
        if f.suffix not in (".mjs", ".c"):
            continue
        t, fica = f.read_text(encoding="utf-8"), set(x.get("ficam", {}).get(f.name, [])) | set(x.get("ficam", {}).get("*", []))
        for de, para in x.get("trocas", {}).get(f.name, []):
            if de not in t:
                ruim.append(f"{f.name}: não existe mais: {de[:90]}")
            t = t.replace(de, para.replace("'", "\x02").replace('"', "\x03"))
        um = lambda k: dic.textos[k] if k in dic.textos and k not in fica else k
        for q in ("'", '"'):                                 # (ou uma lista deles: 'SALA,CORO,ECO' e 'RAIN|TEMPESTADE')
            t = re.sub(q + r"((?:[^'\"\\\n`])+)" + q, lambda m: q + (um(m[1]) if m[1] in dic.textos or m[1] in fica else "".join(map(um, re.split(r"([,|])", m[1])))) + q, t)
        escreve(dest / "tests" / f.name, t.replace("\x02", "'").replace("\x03", '"'))
    for f, l in x["trocas"].items():
        if "/" in f:                                          # fora de tests/: "web/test_web.mjs"
            t = (raiz / f).read_text(encoding="utf-8")
            for de, para in l:
                if de not in t:
                    ruim.append(f"{f}: não existe mais: {de[:90]}")
                t = t.replace(de, para)
            escreve(dest / f, t)
    if ruim:
        raise SystemExit("idioma: testes:\n  " + "\n  ".join(ruim))
    # os renders guardados levam o nome do som: "preset/VOICE/11_FALA"; o som é o mesmo, muda o nome
    for f in (dest / "tests/golden.txt", dest / "tests/cpu_baseline.txt"):
        if f.exists():
            nome = lambda n: (dic.textos.get(n.replace("_", " ")) or dic.gerados.get(n.replace("_", " ")) or n).replace(" ", "_")
            escreve(f, re.sub(r"(?m)^(\w+/)(\w+)(/\d\d_)(\S+)", lambda m: m[1] + nome(m[2]) + m[3] + nome(m[4]), f.read_text(encoding="utf-8")))
    # os testes comparam com firmwares de etapas antigas, em português: o que eles dizem (nome de som, de knob, aviso) passa pelo mesmo dicionário.
    # O firmware deste idioma não passa: é o que tem o texto de garantia já traduzido
    m = dest / "emulador/motor.js"
    t = m.read_text(encoding="utf-8")
    de = "  txt(p) { "
    assert t.count(de) == 1, "motor.js: txt mudou"
    nomes = {k: v for k, v in dic.textos.items() if "|" not in k} | {k: v for k, v in dic.gerados.items() if isinstance(v, str)}
    t = t.replace(de, "  txt(p) { const s = this.txtCru(p); if (this.antigo === undefined) this.antigo = !Buffer.from(this.e.memory.buffer).includes(" + json.dumps(dic.textos["SEM GARANTIA"]) + "); "
                      "return this.antigo && Object.hasOwn(NOMES, s) ? NOMES[s] : s; }\n  txtCru(p) { ")
    escreve(m, "const NOMES = " + json.dumps(nomes, ensure_ascii=False) + ";\n" + t)


def sonda(dest):
    """o emulador anota cada texto escrito na folha: onde, tamanho e o texto (emu_escrito); a miniatura da AJUDA não conta"""
    def poe(arq, de, para):
        p = dest / arq
        t = p.read_text(encoding="utf-8")
        assert t.count(de) == 1, f"sonda: {arq}: {de}"
        escreve(p, t.replace(de, para))
    poe("firmware/src/tela.c", "    int32_t w = tl_larg(s, k);\n    x -= al == 2 ? w : al == 1 ? w / 2 : 0;\n",
        "    int32_t w = tl_larg(s, k);\n    x -= al == 2 ? w : al == 1 ? w / 2 : 0;\n"
        "    if (sd_n < 256u) { int16_t *q = sd[sd_n].q; q[0] = (int16_t)x; q[1] = (int16_t)y; q[2] = (int16_t)w; q[3] = (int16_t)k; q[4] = (int16_t)ky; q[5] = (int16_t)c; str_cpy(sd[sd_n++].s, s, 64); }\n")
    poe("firmware/src/tela.c", "/* ---- texto. k = tamanho", "static struct { int16_t q[6]; char s[64]; } sd[256];\nstatic uint32_t sd_n;\n/* ---- texto. k = tamanho")
    poe("firmware/src/tela_ajuda.c", "    drum_page = dp, ui.page = pg, ui.layer = ly, ui.menu = me;\n", "    drum_page = dp, ui.page = pg, ui.layer = ly, ui.menu = me;\n    sd_n = 0;\n")
    t = (dest / "emulador/chuvafm_porta.c").read_text(encoding="utf-8")
    escreve(dest / "emulador/chuvafm_porta.c", t + '\nWASM_EXPORT("emu_escrito_n") uint32_t emu_escrito_n(void) { return sd_n; }\n'
            'WASM_EXPORT("emu_escrito_zera") void emu_escrito_zera(void) { sd_n = 0; }\nWASM_EXPORT("emu_escrito") void *emu_escrito(uint32_t i) { return &sd[i & 255u]; }\n')


def arvore(idioma, com_sonda=False, raiz=RAIZ):
    dest = raiz / "build" / (idioma + ("-sonda" if com_sonda else "")) / "firmware"
    fontes = {p: p.read_text(encoding="utf-8") for p in sorted((raiz / "firmware/src").glob("*.[ch]"))}
    dic, erros = None, []
    if idioma != "pt":
        dic, falta = Dicionario(idioma, raiz), []
        fontes = {p: troca(p.name, t, dic, erros, falta) for p, t in fontes.items()}
        for k in sorted(set(dic.textos) | dic.ficam):
            if k not in dic.usados:
                erros.append(f'está no dicionário e não existe mais no código: "{k}"')
        if falta:
            vistos = {}
            for s, o, simb in falta:
                vistos.setdefault(s, f"{o} ({simb})")
            if "--falta" in sys.argv:
                print(json.dumps({"textos": {s: "" for s in vistos}}, ensure_ascii=False, indent=1))
                sys.exit(1)
            erros += [f'sem tradução: "{s}"  {o}' for s, o in vistos.items()]
        if erros:
            raise SystemExit(f"idioma {idioma}: {len(erros)} para acertar em idiomas/{idioma}*.json\n  " + "\n  ".join(erros))
        print(f"idioma {idioma}: {len(dic.textos)} textos trocados, {len(dic.ficam)} ficam, {len(dic.codigo)} trechos de código")
    if "--lista" in sys.argv or "--falta" in sys.argv:
        return dest
    for d in [f"firmware/{p.name}" for p in (raiz / "firmware").iterdir() if p.is_dir() and p.name != "src"] + ["tools", "emulador", "idiomas", "web"]:
        if (raiz / d).is_dir():
            copia(raiz / d, dest / d)
    for p, t in fontes.items():
        escreve(dest / "firmware/src" / p.name, t)
    for p in (dest / "firmware/src").iterdir():
        if raiz / "firmware/src" / p.name not in fontes:
            p.unlink()
    for p in [*(raiz / "firmware").iterdir(), *raiz.iterdir()]:
        if p.is_file():
            escreve_bin(p, dest / p.relative_to(raiz))
    copia(raiz / "tests", dest / "tests")
    if dic:
        testes(idioma, raiz, dest, dic)
        p = dest / "tools/gen_finas.py"                      # o último a escrever felucca_samples.h
        escreve(p, p.read_text(encoding="utf-8") + f"\nsys.path.insert(0, str(Path(__file__).resolve().parent)); import idioma; idioma.cabecalho(G, {idioma!r})\n")
    if com_sonda:
        sonda(dest)
    # o que é igual nos dois idiomas não se copia
    for de, para in [(raiz / n, dest / n) for n in ("assets", "_etapas", "instalar", "volta", "docs")] + \
                    [(raiz.parent / n, dest.parent / n) for n in ("web", "dados", "_visual", "_estudo", "_medida", "_guia", "index.html")]:
        if de.exists() and not para.exists():
            para.symlink_to(de.resolve())
    g, h = raiz / "build", dest / "build"
    h.mkdir(exist_ok=True)
    if (g / "genwav").is_dir() and not (h / "genwav").exists():       # as gravações já convertidas: minutos a menos
        shutil.copytree(g / "genwav", h / "genwav")
        if (g / "gen_samples.cache").exists():
            shutil.copy2(g / "gen_samples.cache", h)
    return dest


def escreve_bin(a, b):
    if not b.exists() or b.read_bytes() != a.read_bytes():
        shutil.copy2(a, b)


if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1].startswith("-"):
        raise SystemExit(__doc__)
    print(arvore(sys.argv[1], "--sonda" in sys.argv))
