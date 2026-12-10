#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

# 1. Auto-setup portable Python venv if missing or moved to another computer
if [ ! -x .venv/bin/python ] || ! .venv/bin/python -c "import chess, highspy" >/dev/null 2>&1; then
  echo "Configurando ambiente Python local (.venv)..."
  rm -rf .venv
  python3 -m venv .venv
  .venv/bin/pip install --upgrade pip >/dev/null
  .venv/bin/pip install -r requirements.txt
fi

# 2. Auto-compile C++ engines if missing or incompatible with this machine's CPU (e.g. moved to another PC)
need_build=0
if [ ! -x engines/bin/titan_ab ] || [ ! -x engines/bin/valkyrie_x ] || [ ! -x engines/bin/tal_romantic ]; then
  need_build=1
else
  if ! (printf "quit\n" | ./engines/bin/titan_ab >/dev/null 2>&1) || \
     ! (printf "quit\n" | ./engines/bin/valkyrie_x >/dev/null 2>&1) || \
     ! (printf "quit\n" | ./engines/bin/tal_romantic >/dev/null 2>&1); then
    echo "CPU diferente detectada — recompilando engines nativamente para esta máquina..."
    need_build=1
  fi
fi

if [ "$need_build" -eq 1 ]; then
  ./build_engines.sh
fi

exec .venv/bin/python app.py "$@"
