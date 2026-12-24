#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# RainFM: compila o arquivo do aparelho (precisa do Docker aberto). Sai em build/chuvafm.fwsc e, igual, com o nome de entrega
# (build/rainfm-<versão>-<aparelho>-<idioma>.fwsc). Não grava nada em aparelho.
#   ./compilar.sh                 português
#   ./compilar.sh --idioma en     as telas em outro idioma (tools/idioma.py, idiomas/): sai também em build/chuvafm-en.fwsc
#   As opções de build.py vão no fim (./compilar.sh --idioma en --placa smk37)
set -e
cd "$(dirname "$0")"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" PYTHONDONTWRITEBYTECODE=1
PY="${PYTHON:-/usr/bin/python3}"
faz() {                                                       # a árvore, o idioma e as opções de build.py; o nome vem da versão (ui.c) e do aparelho (--placa)
    D="$1"; I="$2"; shift 2
    v=$(sed -n 's/^#define FELUCCA_VERSION "RainFM \([0-9.]*\)".*/\1/p' firmware/src/ui.c)
    case " $* " in *" smk37 "*|*=smk37*) a=smk37 ;; *) a=fm1 ;; esac
    (cd "$D" && "$PY" tools/build.py "$@")
    P=$(ls -t "$D"/build/*.fwsc "$D"/build/smk37/*.fwsc 2>/dev/null | grep -v '/rainfm-.*-[a-z][a-z]\.fwsc$' | head -1)
    [ "$D" = . ] || cp "$P" "build/chuvafm-$I.fwsc"
    cp "$P" "build/rainfm-$v-$a-$I.fwsc"
    echo "build/rainfm-$v-$a-$I.fwsc"
}
if [ "$1" = "--idioma" ]; then
    I="$2"; shift 2
    "$PY" tools/idioma.py "$I"
    faz "build/$I/firmware" "$I" "$@"
else
    faz . pt "$@"
fi
