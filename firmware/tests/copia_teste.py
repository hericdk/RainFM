#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A cópia de segurança (tools/chuvafm_copia.py) contra um FM-1 simulado, sem aparelho e sem USB.

O simulado roda o firmware de verdade compilado no computador (editor.c, project.c, storage.c, usb.c: o banco de
tests/editor_host.c) com uma memória de 1 MiB em RAM. Python e ele conversam por um par de portas falsas, que também
sabe atrasar, perder e estragar mensagens e soltar o cabo. O que cada aparelho guarda é lido direto da memória dele,
sem passar pelo protocolo, e comparado byte a byte.

  /usr/bin/python3 tests/copia_teste.py            (depois de ./compilar.sh: usa build/gen; leva 1 a 3 minutos)

Com _fontes/sloop-2.8.5 ao lado, testa também a troca entre o Sloop e o chuvaFM."""
import base64
import io
import json
import os
import queue
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.dont_write_bytecode = True
RAIZ = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(RAIZ / "tools"))
import chuvafm_copia as C  # noqa: E402

SLOOP = RAIZ.parent / "_fontes/sloop-2.8.5"
TMP = Path(tempfile.mkdtemp(prefix="chuvafm-copia-"))
C.PASTA = TMP / "copias"
C.I.DELAY.update(hs=0.3, open=0)
C.TEMPO.update(info=0.3, lista=3.0, le=0.25, grava=0.5, fecha=3.0, marca=0.5, para=0.02)
ITENS = C.ORDEM + C.GAVETAS
falhas = 0


def ok(certo, oque, detalhe=""):
    global falhas
    print(f"{oque:<84} {'ok' if certo else 'FALHOU'}", flush=True)
    if not certo:
        falhas += 1
        if detalhe:
            print(f"    {detalhe}")


# ------------------------------------------------- o aparelho: firmware de verdade, memória em RAM ---

FRENTE = r"""
#define COM_CRIADOR 1
#include "editor_host_copia.c"
static uint32_t sd = 1;
static uint32_t rn(uint32_t n) { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return n ? sd % n : 0; }
static void musica(void)                                   /* uma música qualquer, dentro das faixas de valores */
{
    uint32_t k, i, j;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        if (k < NPART) { set_engine_of(t, k ? rn(NENGINES) : COPIA_MOTOR); t->engine = t->eng_req; }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = k == TRK_DRUM && i == P_E0 ? &DRUM_KIT_DESC :
                                    i >= P_E0 && i <= P_E7 ? &ENGINES[t->eng_req]->edit[i - P_E0] : tp_desc(t->eng_req, i);   /* (10d: P_FTYPE é o tipo do filtro no ANALOG e o CORO nas vozes) */
            t->p[i] = (int16_t)(d->min + (int32_t)rn((uint32_t)(d->max - d->min) + 1u));
        }
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &t->step[i];
            if (k == TRK_DRUM) { uint8_t *b = (uint8_t *)s; for (j = 0; j < sizeof *s; j++) b[j] = (uint8_t)rn(256); continue; }
            memset(s, 0, sizeof *s);
            s->n = (uint8_t)rn(5); s->time = rn(2) ? ST_NOTE : ST_REST; s->vel = (uint8_t)rn(128);
            for (j = 0; j < 4; j++) s->note[j] = (uint8_t)rn(128);
            t->micro[i] = (int8_t)(MICRO_MIN + (int32_t)rn((uint32_t)(MICRO_MAX - MICRO_MIN) + 1u));
        }
    }
}
static void enche(uint32_t semente)                        /* tudo o que alguém pode criar */
{
    uint32_t k, i;
    persist_t p;
    sd = semente * 7919u + 1u;
    for (k = 0; k < 4; k++)
        if (k != semente % 4u) { musica(); project_save(k); }   /* (uma parte fica vazia) */
    for (k = 0; k < 32; k += 1 + rn(5)) {
        up_rec_t r;
        memset(&r, 0, sizeof r);
        r.used = UP_USED; r.ver = UP_VER; r.engine = (uint8_t)rn(12); r.np = P_COUNT;
        snprintf(r.name, sizeof r.name, "SOM %u-%u", semente, k);
        for (i = 0; i < P_COUNT; i++) r.p[i] = (int16_t)rn(90);
        up_put(k, &r);
    }
    for (k = 0; k < 27; k += 1 + rn(6)) {
        uint8_t pk[FM6_PACKED];
        for (i = 0; i < sizeof pk; i++) pk[i] = (uint8_t)rn(128);
        fm6_bank_put(k, pk);
    }
    (void)dsu_kit(0);
    for (k = 0; k < DSU_N; k++) { snprintf(dsu.k[k].name, sizeof dsu.k[k].name, "KIT%u%u", semente, k); dsu_fix_kit(&dsu.k[k]); }
    for (k = 0; k < SMP_USER_SLOTS; k++) {                 /* as gavetas, escritas direto na memória */
        uint8_t *x = nor + SMP_USER_OFF(k);
        smp_user_hdr_t h;
        uint32_t n = 3000u + rn(SMP_USER_SIZE - 512u - 3000u);
        if (k == (semente + 1u) % 4u) continue;            /* (uma fica vazia) */
        if (semente == 1u && k == 0u) n = SMP_USER_SIZE - 512u;   /* e uma cheia até o fim */
        memset(x, 0xFF, SMP_USER_SIZE);
        for (i = 0; i < n; i++) x[512 + i] = (uint8_t)rn(256);
        memset(&h, 0, sizeof h);
        h.magic = SMP_USER_MAGIC; h.version = 1; h.nz = 1;
        snprintf(h.name, 8, "VOZ%u%u", semente, k);
        h.data_len = n; h.crc = st_crc32(x + 512, n);
        h.zone[0].n = 2 * n; h.zone[0].le = 2 * n - 1; h.zone[0].rate = 0x8000; h.zone[0].hi = 127; h.zone[0].root16 = 60 * 16;
        memcpy(x, &h, sizeof h);
        smp_user_scan(k);
    }
    memset(&theme, 0, sizeof theme);
    theme.magic = THEME_MAGIC; memcpy(theme.name, "CHUVA", 5);
    for (k = 0; k < 5; k++) theme.c[k] = (uint16_t)(0x4208u * k + 0x2104u + semente);
    for (k = 0; k < 4; k++) theme.trk[k] = (uint16_t)(0xFFFFu - k * 0x1000u);
    theme.c[4] = 0xFFFF; theme.hi = 0xFFFF; theme.crc = st_crc32(&theme, __builtin_offsetof(theme_t, crc));
    theme_valid = (uint8_t)theme_check(&theme); theme_on = theme_valid;
    midi_set[0] = (uint8_t)(4u + semente); midi_set[5] = 7; song.g[G_CH1] = midi_set[0]; song.g[G_BEND] = 7;
    arrangement.count = 3; arrangement.entry[0].bars = (uint8_t)(10u + semente);
    for (k = 0; k < 3; k++) arrangement.entry[k].scene = (uint8_t)((semente + 1u + k) % 4u);
    settings.lowcut = (uint8_t)(semente & 1u); settings.zoom = (uint8_t)(semente & 1u);
    persist_fill(&p);
    if (!settings_write(&p)) persist_saved = p;
    musica();
}
static const uint8_t *cru(uint32_t id, uint32_t *n)        /* um item, direto da memória: sem o protocolo */
{
    static project_t q; static persist_t p; static uint8_t ml[MIDI_PART];
    *n = 0;
    if (id == 0) { proj_capture(&q); *n = sizeof q; return (uint8_t *)&q; }
    if (id == 1) { memset(&p, 0, sizeof p); persist_fill(&p); *n = sizeof p; return (uint8_t *)&p; }
    if (id < 6) { if (project_used(id - 2)) *n = sizeof proj_slot[0]; return (uint8_t *)&proj_slot[id - 2]; }
    if (id < 8) { if (up_bank_xip[id - 6]) *n = sizeof(up_bank_t); return (const uint8_t *)up_bank_xip[id - 6]; }
    if (id == 8) { if (fm6_bank_cur >= 0) *n = sizeof(fm6_bank_t); return (const uint8_t *)fm6_bank_flash(fm6_bank_cur < 0 ? 0 : (uint32_t)fm6_bank_cur); }
    if (id == 9) { (void)dsu_kit(0); *n = sizeof dsu; return (uint8_t *)&dsu; }
    if (id == 10) { midi_part_fill(ml); *n = sizeof ml; return ml; }
    if (id == 11) { if (theme_valid) *n = sizeof theme; return (uint8_t *)&theme; }
    if (id >= 32 && id < 36) { const uint8_t *x = nor + SMP_USER_OFF(id - 32);
        if (usr_nz[id - 32]) *n = 512u + ((const smp_user_hdr_t *)x)->data_len; return x; }
    return nor;
}
static void sai(const void *p, uint32_t n) { fwrite(&n, 4, 1, stdout); if (n) fwrite(p, 1, n, stdout); fflush(stdout); }
int main(int argc, char **argv)
{
    static uint8_t b[4096];
    uint32_t n, i;
    uint8_t op;
    harness_init();
    if (argc > 1) {                                        /* ligar com a memória de antes */
        FILE *f = fopen(argv[1], "rb");
        if (!f || fread(nor, 1, sizeof nor, f) != sizeof nor) return 3;
        fclose(f);
        persist_boot();
        autosave_resume();
        song.g[G_SYNC] = (int16_t)lights_sync; song.g[G_MIDI] = (int16_t)lights_mout; song.g[G_ROUTE] = (int16_t)lights_min;
        song.g[G_CH1] = midi_set[0]; song.g[G_CH2] = midi_set[1]; song.g[G_CH3] = midi_set[2];      /* (como felucca_init) */
        song.g[G_DRCH] = midi_set[3]; song.g[G_CHOTH] = midi_set[4]; song.g[G_BEND] = midi_set[5]; song.g[G_FXCH] = midi_set[6];
        song.g[G_DRMAP] = midi_set[7]; song.g[G_CLKOUT] = midi_set[9]; song.g[G_RMCH] = midi_set[8]; song.g[G_FXFADE] = fxfade;
    }
    while (fread(&op, 1, 1, stdin) == 1 && fread(&n, 4, 1, stdin) == 1 && n <= sizeof b && fread(b, 1, n, stdin) == n) {
        if (op == 'S') { usb_sysex(b, n); sai(rx_last, rx_n); rx_n = 0; audio_blocks(1); if (!rn(16)) { ui_frame(); rx_n = 0; } }
        else if (op == 'E') { enche(b[0]); sai(0, 0); }
        else if (op == 'R') { const uint8_t *p = cru(b[0], &n); sai(p, n); }
        else if (op == 'Q') { for (i = 0; i < b[0] * 63u; i++) ui_frame(); sai(0, 0); }       /* b[0] segundos */
        else if (op == 'P') { transport_req = b[0]; for (i = 0; i < 5; i++) ui_frame(); sai(0, 0); }
        else if (op == 'N') sai(nor, sizeof nor);
        else if (op == 'C') { flash_ok = 0; sai(0, 0); }   /* um chip que este firmware não conhece */
        else if (op == 'B') { uint32_t v = fl_bad; sai(&v, 4); }
        else return 4;
    }
    return 0;
}
"""


def compila(fw, gen, nome, motor):
    """o banco de tests/editor_host.c com a árvore fw e os dados gerados em gen"""
    d = TMP / nome
    (d / "gen").mkdir(parents=True)
    # as gavetas são lidas como distância a partir de SMP_DATA: por ponteiro, o compilador não estranha
    s = (gen / "felucca_samples.h").read_text().replace("static const uint8_t SMP_DATA[", "static const uint8_t SMP_DATA_ARR[", 1)
    (d / "gen/felucca_samples.h").write_text("#define SMP_DATA (smp_data_v)\n" + s +
                                            "\nstatic const uint8_t *volatile smp_data_v = SMP_DATA_ARR;\n")
    h = ((RAIZ if fw == RAIZ / "firmware" or (Path(fw) / "firmware/src/tela.c").exists() or (Path(fw) / "src/tela.c").exists() else SLOOP) / "tests/editor_host.c").read_text()
    src = fw / "firmware/src"
    ja, tem = h + (fw / "tests/hostsim.c").read_text(), (src / "felucca.c").read_text()
    novo = "".join(f'#include "../firmware/src/{f}"\n' for f in ("criador.c", "tela.c", "ui_chuva.c")    # (só no chuvaFM)
                   if f'"{f}"' in tem and f'/{f}"' not in ja)
    if novo:
        novo = "#undef inst\n" + novo          # (um atalho de hostsim.c, com o nome de um parâmetro das telas)
    h = h.replace('#include "../firmware/src/ui_input.c"', novo + '#include "../firmware/src/ui_input.c"')
    if "fm1_flash_id.h" not in h:
        h = h.replace("#define FL_FAR(fn) fn", '#define FL_FAR(fn) fn\n#include "fm1_flash_id.h"')
    (d / "editor_host_copia.c").write_text(h.replace('#include "../', f'#include "{fw}/').replace(
        '#include "hostsim.c"', f'#include "{fw}/tests/hostsim.c"'))
    tem = "tp_desc(" in (Path(fw) / "firmware/src/params.c").read_text()       # (10d; o Sloop e as versões antigas só têm a tabela TP)
    (d / "a.c").write_text(FRENTE if tem else FRENTE.replace("tp_desc(t->eng_req, i)", "&TP[i]"))
    cmd = [os.environ.get("CC", "cc"), "-O1", "-w", f"-DCOPIA_MOTOR={motor}", f"-I{d}/gen", f"-I{gen}", f"-I{src}", f"-I{fw}/firmware/hal",
           f"-I{fw}/tests", "-o", str(d / "a"), str(d / "a.c"), "-lm"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:3000])
        sys.exit("não compilou o aparelho simulado")
    return d / "a"


class FM1:
    def __init__(self, prog, memoria=None):
        arg = []
        if memoria:
            f = TMP / "memoria.bin"
            f.write_bytes(memoria)
            arg = [str(f)]
        self.p = subprocess.Popen([str(prog), *arg], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def op(self, c, d=b""):
        self.p.stdin.write(c.encode() + struct.pack("<I", len(d)) + bytes(d))
        self.p.stdin.flush()
        n = struct.unpack("<I", self.p.stdout.read(4))[0]
        return self.p.stdout.read(n) if n else b""

    def tudo(self):
        return {k: self.op("R", [k]) for k in ITENS}

    def desliga(self):
        m = self.op("N")
        self.p.stdin.close()
        self.p.wait()
        self.p.stdout.close()
        return m


# ------------------------------------------------------------------- o par de portas falsas ---

class Cabo:
    """lado do computador: as mesmas chamadas de fm1_install.MidoLink"""

    def __init__(self, portas, dev):
        self.portas, self.dev, self.q, self.fora = portas, dev, queue.Queue(), []

    @property
    def lost(self):
        return self.portas.caiu

    def send(self, pkt):
        p = self.portas
        if p.caiu:
            return False
        p.enviadas += 1
        if pkt == C.I.HS_QUERY:
            t = p.ident.encode()
            self.q.put((0, b"\xF0" + C.I.pack7(bytes([0, 0x59, 0x11, 0, 0, 0]) + t + bytes(28 - len(t))) + b"\xF7"))
            return True
        assert pkt[0] == 0xF0 and pkt[-1] == 0xF7 and max(pkt[1:-1]) < 128 and len(pkt) <= 640, "mensagem fora do MIDI"
        p.editor += 1
        if not self.dev:                        # firmware de fábrica: não responde ao editor
            return True
        if pkt[4] == C.GRAVA or C.SMP_BEGIN <= pkt[4] <= C.SMP_ERASE:
            p.gravacoes += 1
            if p.corta and p.gravacoes >= p.corta:
                p.caiu = True
                return False
        acaso = p.acaso.random
        if acaso() < p.perde / 2:               # o pedido se perde
            return True
        d = pkt[1:-1]
        if pkt[4] == C.GRAVA and pkt[5] == 1 and acaso() < p.estraga:
            d = d[:-1] + bytes([d[-1] ^ 1])
        r = self.dev.op("S", d)
        if r and acaso() >= p.perde / 2:        # (a resposta também pode se perder)
            atraso = p.acaso.uniform(*p.demora) if acaso() < p.atrasa else 0
            self.q.put((time.monotonic() + atraso, r))
        return True

    def read(self, timeout):
        fim = time.monotonic() + max(timeout, 0)
        if not self.fora:
            try:
                self.fora.append(self.q.get(timeout=max(timeout, 0)))
            except queue.Empty:
                return None
        quando, r = self.fora[0]                # em ordem: uma atrasada segura as seguintes
        falta = quando - time.monotonic()
        if falta > 0:
            time.sleep(min(falta, max(0, fim - time.monotonic())))
            if quando > time.monotonic():
                return None
        self.fora.pop()
        return r

    def drain(self):
        pass

    def close(self):
        self.portas.abertas -= 1


class Portas:
    def __init__(self, dev, ident="FM-1_900", nomes=("FM-1",), **defeitos):
        self.dev, self.ident, self.nomes = dev, ident, list(nomes)
        self.caiu, self.enviadas, self.editor, self.gravacoes, self.abertas = False, 0, 0, 0, 0
        self.corta, self.perde, self.atrasa, self.demora, self.estraga = 0, 0, 0, (0, 0), 0
        self.acaso, self.tocadas = random.Random(5), []
        self.__dict__.update(defeitos)

    def nomes_crus(self):
        return [] if self.caiu else self.nomes

    def input_names(self):
        return list(dict.fromkeys(self.nomes_crus()))

    output_names = input_names

    def open(self, i, o):
        self.abertas += 1
        self.tocadas.append(i)
        return Cabo(self, self.dev)


def roda(args, portas=None, resposta=True):
    out, err = io.StringIO(), io.StringIO()
    guarda, sys.stderr = sys.stderr, err
    try:
        rc = C.main([str(a) for a in args], portas=portas, out=out, pergunta=lambda _t: resposta)
    finally:
        sys.stderr = guarda
    if portas:
        assert portas.abertas == 0, "porta MIDI ficou aberta"
    return rc, out.getvalue(), err.getvalue()


def iguais(a, b, menos=()):
    """tudo igual, byte a byte. Só o número da paleta (um byte dos ajustes) pode virar 0: o chuvaFM tem uma paleta só"""
    a, b = ({**x, 1: x[1][:4] + bytes(4) + x[1][8:]} for x in (a, b))
    dif = [C.NOME[k] for k in ITENS if k not in menos and a[k] != b[k]]
    return not dif, ", ".join(dif)


def do_arquivo(p):
    return {o["id"]: base64.b64decode(o["data"]) for o in json.loads(Path(p).read_text())["objects"]}


# ----------------------------------------------------------------------------------- os testes ---

def ida_e_volta(prog):
    a, arq = FM1(prog), TMP / "a.json"
    a.op("E", [1])
    antes = a.tudo()
    total = sum(map(len, antes.values()))
    rc, out, err = roda(["guardar", arq], Portas(a))
    print(out)
    ok(rc == 0, "guardar", err)
    f = do_arquivo(arq)
    ok(all(f.get(k, b"") == antes[k] for k in ITENS), f"o arquivo tem a memória do aparelho, byte a byte ({total} bytes, {len(f)} itens)")
    ok(roda(["conferir", arq])[0] == 0, "conferir: arquivo inteiro")
    ok(roda(["guardar", arq], Portas(a))[0] == 2, "guardar não escreve por cima de um arquivo que já existe")

    b = FM1(prog)                               # um aparelho recém-instalado, vazio
    rc, out, err = roda(["devolver", arq], Portas(b))
    ok(rc == 0, "devolver num aparelho vazio", err)
    ok(iguais(antes, b.tudo())[0], "devolvido é igual ao original, byte a byte", iguais(antes, b.tudo())[1])
    b.op("Q", [40])
    b2 = FM1(prog, b.desliga())
    ok(iguais(antes, b2.tudo())[0], "desligou e ligou de novo: continua igual, byte a byte", iguais(antes, b2.tudo())[1])

    c = FM1(prog)                               # um aparelho com outras coisas
    c.op("E", [2])
    velho = c.tudo()
    rc, out, err = roda(["devolver", arq], Portas(c))
    ok(rc == 0 and iguais(antes, c.tudo())[0], "devolver por cima de outras coisas: fica igual ao arquivo", err + iguais(antes, c.tudo())[1])
    seg = sorted(C.PASTA.glob("*_antes-de-devolver*.json"))[-1]
    f = do_arquivo(seg)
    ok(all(f.get(k, b"") == velho[k] for k in ITENS), "a cópia automática de antes de devolver tem o que havia, byte a byte",
       str([C.NOME[k] for k in ITENS if f.get(k, b"") != velho[k]]))
    rc, out, err = roda(["devolver", seg], Portas(c))
    ok(rc == 0 and iguais(velho, c.tudo())[0], "e ela desfaz a devolução", err + iguais(velho, c.tudo())[1])
    ok(struct.unpack("<I", c.op("B"))[0] == 0, "nenhuma gravação fora da área permitida da memória")

    vazio, va = FM1(prog), TMP / "vazio.json"
    limpo = vazio.tudo()
    ok(roda(["guardar", va], Portas(vazio))[0] == 0, "guardar um aparelho vazio")
    rc, out, err = roda(["devolver", va], Portas(c))
    ok(rc == 0 and iguais(limpo, c.tudo())[0], "devolver a cópia vazia limpa tudo: partes, sons, gavetas, MIDI e cores",
       err + iguais(limpo, c.tudo())[1])
    for x in (a, b2, c, vazio):
        x.desliga()
    return arq, antes


def recusas(prog, arq):
    a = FM1(prog)
    a.op("E", [2])
    antes = a.tudo()

    def recusa(nome, muda, oque):
        f = json.loads(arq.read_text())
        muda(f)
        p = TMP / nome
        p.write_text(json.dumps(f))
        po = Portas(a)
        rc, _, err = roda(["devolver", p], po)
        ok(rc == 2 and po.enviadas == 0 and roda(["conferir", p])[0] == 2, f"{oque}: recusado sem falar com o aparelho", err)

    def troca_byte(f):
        d = bytearray(base64.b64decode(f["objects"][2]["data"]))
        d[100] ^= 1
        f["objects"][2]["data"] = base64.b64encode(d).decode()
    recusa("byte.json", troca_byte, "arquivo com um bit trocado")
    recusa("falta.json", lambda f: f["objects"].pop(0), "arquivo sem a música em andamento")
    recusa("curto.json", lambda f: f["objects"][-1].update(data=f["objects"][-1]["data"][:-8]), "arquivo com um item cortado")
    recusa("outro.json", lambda f: f.update(format="outra-coisa"), "arquivo de outro programa")
    p = TMP / "metade.json"
    p.write_bytes(arq.read_bytes()[:100000])
    po = Portas(a)
    ok(roda(["devolver", p], po)[0] == 2 and po.enviadas == 0, "arquivo cortado pela metade: recusado sem falar com o aparelho")
    ok(roda(["devolver", TMP / "nao-existe.json"], po)[0] == 2, "arquivo que não existe")

    po = Portas(a)
    rc, out, _ = roda(["devolver", arq], po, resposta=False)
    ok(rc == 1 and po.gravacoes == 0, "resposta diferente de SIM: nada gravado")
    a.op("P", [1])
    rc, _, err = roda(["devolver", arq], Portas(a))
    ok(rc == 6 and "PLAY" in err, "música tocando: pede para parar", err)
    a.op("P", [2])
    a.op("Q", [2])
    ok(iguais(antes, a.tudo(), (0,))[0], "depois de todas as recusas, partes, sons, gavetas e ajustes seguem iguais", iguais(antes, a.tudo(), (0,))[1])

    po = Portas(None, ident="FM-1_015")
    rc, _, err = roda(["guardar"], po)
    ok(rc == 5 and "de outro autor ou de fábrica" in err and po.editor == 0, "firmware de fábrica: explica que não se aplica, sem mandar nada do editor")
    po = Portas(None, ident="FM-1_84010002")
    rc, _, err = roda(["guardar"], po)
    ok(rc == 5 and "de outro autor ou de fábrica (FM-1_84010002)" in err and po.editor == 0, "firmware de outro autor: diz isso, sem mandar nada do editor")
    rc, _, err = roda(["guardar"], Portas(None, ident="FM-1_000"))
    ok(rc == 5 and "resgate" in err, "modo de resgate: explica")
    rc, _, err = roda(["guardar"], Portas(None, ident="ota-FM-1_900"))
    ok(rc == 5 and "instalação" in err, "instalação pela metade: explica")
    rc, _, err = roda(["guardar"], Portas(None, ident="FM-1_901", nomes=["Clipper"]))
    ok(rc == 5, "outro firmware, sem a cópia do Sloop: explica", err)
    po = Portas(None, ident="SMK-37_100", nomes=["USB-MIDI"])
    ok(roda(["guardar"], po)[0] == 3 and po.editor == 0, "outro modelo numa porta parecida: só pergunta quem é, e larga")
    po = Portas(a, nomes=["IAC Driver Bus 1", "Scarlett 2i2", "Digitakt"])
    rc, _, err = roda(["guardar"], po)
    ok(rc == 3 and po.enviadas == 0 and "Digitakt" in err, "outros equipamentos: nenhuma mensagem enviada a eles")
    po = Portas(a, nomes=["FM-1", "Felucca"])
    rc, _, err = roda(["devolver", arq], po)
    ok(rc == 3 and "mais de um" in err and po.editor == 0, "dois FM-1 ligados: recusa e pede para escolher")
    ok(roda(["guardar", TMP / "escolhido.json", "--porta", "feluc"], Portas(a, nomes=["FM-1", "Felucca"]))[0] == 0, "--porta escolhe um dos dois")
    rc, _, err = roda(["guardar"], Portas(a, nomes=["FM-1", "FM-1"]))
    ok(rc == 3 and "mesmo nome" in err, "dois FM-1 com o mesmo nome: pede para deixar um só")
    a.op("C")
    rc, _, err = roda(["guardar"], Portas(a))
    ok(rc == 5 and "não reconhece a memória" in err, "firmware que não conhece o chip de memória: explica", err)
    a.desliga()


def cabo_ruim(prog, arq, certo):
    casos = (("resposta atrasada (1 em cada 50, quase todas além da espera)", dict(atrasa=0.02, demora=(0.2, 0.6))),
             ("mensagens perdidas (1 em cada 50)", dict(perde=0.02)),
             ("bytes estragados no caminho", dict(estraga=0.004)),
             ("tudo junto", dict(atrasa=0.01, demora=(0.2, 0.6), perde=0.01, estraga=0.002)))
    for oque, d in casos:
        a = FM1(prog)
        a.op("E", [3])
        antes, p = a.tudo(), TMP / f"ruim{len(list(TMP.glob('ruim*')))}.json"
        rc, _, err = roda(["guardar", p], Portas(a, **d))
        f = do_arquivo(p) if rc == 0 else {}
        ok(rc == 0 and all(f.get(k, b"") == antes[k] for k in ITENS), f"guardar com {oque}: igual, byte a byte", err)
        rc, _, err = roda(["devolver", arq], Portas(a, **d))
        ok(rc == 0 and iguais(certo, a.tudo())[0], f"devolver com {oque}: igual, byte a byte", err + iguais(certo, a.tudo())[1])
        a.desliga()


def cabo_cai(prog, arq, certo):
    a = FM1(prog)
    a.op("E", [2])
    n0 = len(list(TMP.glob("corte*")))

    class Cai(Portas):
        pass
    po = Cai(a)
    real = Cabo.send

    def cai_lendo(self, pkt):                   # cai no meio da leitura
        if self.portas is po and po.enviadas > 300:
            po.caiu = True
        return real(self, pkt)
    Cabo.send = cai_lendo
    rc, _, err = roda(["guardar", TMP / "corte.json"], po)
    Cabo.send = real
    ok(rc == 4 and len(list(TMP.glob("corte*"))) == n0, "cabo cai ao guardar: avisa e não deixa arquivo pela metade", err)
    memoria = a.desliga()
    a = FM1(prog, memoria)
    velho = a.tudo()
    a.desliga()

    inteiro = Portas(FM1(prog, memoria))
    roda(["devolver", arq], inteiro)
    total = inteiro.gravacoes
    inteiro.dev.desliga()
    sorte, ruins, terminou, vazias, trocas = random.Random(11), [], 0, 0, 0
    pontos = sorted({1, 2, 18, total - 1, total, *(sorte.randrange(1, total) for _ in range(19))})
    for k, corte in enumerate(pontos):
        x = FM1(prog, memoria)
        rc, _, err = roda(["devolver", arq], Portas(x, corta=corte))
        if rc != 4 or "rode o mesmo comando de novo" not in err:
            ruins.append(f"corte {corte}: saída {rc}")
        if k % 2:                               # em metade dos cortes, o aparelho também desliga
            x = FM1(prog, x.desliga())
        meio = x.tudo()
        for i in ITENS:
            if meio[i] == certo[i]:
                trocas += 1
            elif i in C.GAVETAS and not meio[i]:
                vazias += 1
            elif meio[i] != velho[i] and not (i == 0 and k % 2):
                ruins.append(f"corte {corte}: {C.NOME[i]} ficou pela metade")
        rc, _, err = roda(["devolver", arq], Portas(x))
        terminou += rc == 0 and iguais(certo, x.tudo())[0]
        x.desliga()
    ok(not ruins, f"cabo cai em {len(pontos)} pontos de {total} gravações: cada item inteiro, o novo ou o antigo ({vazias} gavetas vazias)",
       "; ".join(ruins[:6]))
    ok(terminou == len(pontos), f"rodar devolver de novo termina o serviço: {terminou} de {len(pontos)}")


def com_o_sloop(prog):
    if not SLOOP.exists():
        print("troca entre o Sloop e o chuvaFM: pulado (falta _fontes/sloop-2.8.5)")
        return
    s = TMP / "sloop"                           # uma cópia: a fonte não é tocada
    shutil.copytree(SLOOP, s, ignore=shutil.ignore_patterns("docs", "web", "screens"))
    gen = s / "build/gen"
    gen.mkdir(parents=True)
    for g, h in (("font", "font"), ("icons", "icons"), ("tables", "tables"), ("samples", "samples"), ("drumkits", "drumkits"),
                 ("fm6_patches", "fm6"), ("logo", None)):
        subprocess.run([sys.executable, str(s / f"tools/gen_{g}.py"), str(gen / (f"felucca_{h}.h" if h else "sloop_logo.h"))],
                       check=True, capture_output=True, cwd=s)
    ps = compila(s, gen, "fm1-sloop", 3)
    a, arq = FM1(ps), TMP / "sloop.json"
    a.op("E", [1])
    sloop = a.tudo()
    ok(roda(["guardar", arq], Portas(a))[0] == 0, "Sloop 2.8.5: guardar")
    f = do_arquivo(arq)
    ok(all(f.get(k, b"") == sloop[k] for k in ITENS), "Sloop 2.8.5: o arquivo é a memória dele, byte a byte")
    b = FM1(prog)
    rc, _, err = roda(["devolver", arq], Portas(b))
    veio = b.tudo()                             # o RainFM acrescenta só isto, em bytes que o Sloop não lê: a marca do som da mão direita
    dif = {k: [n for n, (p, q) in enumerate(zip(sloop[k], veio[k])) if p != q] for k in (0, 1)}     # (0.4, project.c) e o desenho (0.5)
    so = (iguais(sloop, veio, (0, 1))[0] and all(len(sloop[k]) == len(veio[k]) for k in (0, 1)) and set(dif[0]) <= {3010, 3011, 3812, 3813, 3814, 3815}
          and veio[0][3010] & 0x80 and set(dif[1]) <= {4, 5, 6, 7, 86} and veio[1][86] >> 1 & 15 in (3, 6, 7))
    ok(rc == 0 and so, "cópia do Sloop devolvida no RainFM: igual, fora a marca da mão direita, a soma e o desenho", err + str(dif))
    x, arq2 = FM1(prog), TMP / "chuva.json"
    x.op("E", [4])
    chuva = x.tudo()
    roda(["guardar", arq2], Portas(x))
    rc, out, err = roda(["devolver", arq2], Portas(a))
    ok(rc == 0 and iguais(chuva, a.tudo(), (0,))[0] and "PIANO" in out,
       "cópia do chuvaFM devolvida no Sloop: avisa do som que não existe lá; o resto igual", err + out + iguais(chuva, a.tudo(), (0,))[1])
    m = FM1(prog, a.desliga())                  # instalar por cima: a mesma memória, lida pelo chuvaFM
    ok(iguais(chuva, m.tudo(), (0,))[0], "trocar o Sloop pelo chuvaFM sem devolver nada: partes, sons e gavetas continuam",
       iguais(chuva, m.tudo(), (0,))[1])
    for d in (b, x, m):
        d.desliga()


def principal():
    t0 = time.monotonic()
    prog = compila(RAIZ, RAIZ / "build/gen", "fm1", 12)
    arq, certo = ida_e_volta(prog)
    recusas(prog, arq)
    cabo_ruim(prog, arq, certo)
    cabo_cai(prog, arq, certo)
    com_o_sloop(prog)
    print(f"{time.monotonic() - t0:.0f} s")


try:
    principal()
finally:
    shutil.rmtree(TMP, ignore_errors=True)
print(f"FALHARAM {falhas} TESTES DA CÓPIA" if falhas else "testes da cópia: todos passaram")
sys.exit(1 if falhas else 0)
