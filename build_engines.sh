#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-}"
if [ -z "$CXX" ]; then
  if command -v g++ >/dev/null 2>&1; then
    CXX="g++"
  elif command -v clang++ >/dev/null 2>&1; then
    CXX="clang++"
  else
    echo "ERRO: Nenhum compilador C++20 (g++ ou clang++) encontrado." >&2
    exit 1
  fi
fi

mkdir -p engines/bin pipeline/bin data

# Test if -march=native is supported by this compiler/CPU
ARCH_FLAGS="-march=native"
if ! echo 'int main(){return 0;}' | "$CXX" -x c++ -std=c++20 -O3 -march=native - -o /tmp/.xadrez_arch_test 2>/dev/null; then
  ARCH_FLAGS=""
fi
rm -f /tmp/.xadrez_arch_test

LTO_FLAGS="-flto=auto"
if ! echo 'int main(){return 0;}' | "$CXX" -x c++ -std=c++20 -O3 -flto=auto - -o /tmp/.xadrez_lto_test 2>/dev/null; then
  LTO_FLAGS=""
fi
rm -f /tmp/.xadrez_lto_test

COMMON_FLAGS="-O3 $ARCH_FLAGS $LTO_FLAGS -pthread -std=c++20 -Wall -Wextra"
echo "Compilando com $CXX ($COMMON_FLAGS)..."

echo "  [1/5] engines/bin/titan_ab"
$CXX $COMMON_FLAGS -o engines/bin/titan_ab engines/cpp/titan_ab.cpp

echo "  [2/5] engines/bin/valkyrie_x"
$CXX $COMMON_FLAGS -o engines/bin/valkyrie_x engines/cpp/valkyrie_x.cpp

echo "  [3/5] engines/bin/tal_romantic"
$CXX $COMMON_FLAGS -o engines/bin/tal_romantic engines/cpp/tal_romantic.cpp

echo "  [4/5] pipeline/bin/datagen"
$CXX $COMMON_FLAGS -o pipeline/bin/datagen pipeline/datagen.cpp

echo "  [5/5] pipeline/bin/train_nnue"
$CXX $COMMON_FLAGS -o pipeline/bin/train_nnue pipeline/train_nnue.cpp

echo "Todas as engines e ferramentas do pipeline compiladas com sucesso!"
