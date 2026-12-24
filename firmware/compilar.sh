#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# chuvaFM: compila o arquivo do FM-1 (precisa do Docker aberto). Sai em build/chuvafm.fwsc. Não grava nada em aparelho.
set -e
cd "$(dirname "$0")"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" PYTHONDONTWRITEBYTECODE=1
exec "${PYTHON:-/usr/bin/python3}" tools/build.py "$@"
