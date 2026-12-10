#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

if [ ! -x .venv/bin/python ] || ! .venv/bin/python -c "import chess" >/dev/null 2>&1; then
  rm -rf .venv
  python3 -m venv .venv
  .venv/bin/pip install -r requirements.txt
fi

if [ ! -x pipeline/bin/datagen ] || [ ! -x pipeline/bin/train_nnue ] || \
   [ ! -x engines/bin/titan_ab ] || [ ! -x engines/bin/valkyrie_x ]; then
  ./build_engines.sh
fi

exec .venv/bin/python pipeline/run_pipeline.py "$@"
