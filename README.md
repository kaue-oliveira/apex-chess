# ♛ ApexChess v4 — Exact MIP Chess Solver + Hand-Crafted C++20 King-Bucket NNUE Engines & Self-Play RL Pipeline

**ApexChess** é uma plataforma completa, portável e 100% independente de xadrez de alto desempenho — **todo o motor de busca, avaliação, arquitetura NNUE, gerador de self-play e treinador foram escritos 100% à mão do zero**, sem importar nenhuma engine pronta ou pesos externos:

1. **Solver MIP Exato (`HiGHS`)**:
   - **MIP Puro (`.md`, Zero Heurísticas)** — Implementação matemática estrita via Programação Inteira Mista (MIP) com execução *Anytime*, aprofundamento iterativo por horizonte $T$ e limitantes exatos $[L_a, U_a] \in [-1, +1]$ (validado **16/16** bit-a-bit contra oráculo Minimax exato).
   - **MIP-Apex v4 (Execução Paralela)** — Executa o Solver MIP Exato (`HiGHS`) em thread dedicada **em paralelo** com a busca profunda **Valkyrie-X v4** em todos os demais núcleos (0% de perda de tempo), retornando provas matemáticas instantâneas (`PROVEN_WIN`, `PROVEN_DRAW`, `PROVEN_LOSS`) ou validando/podando blunders via `[L, U]`.
2. **Três Engines de Xadrez C++20 v4 feitas 100% na mão (`engines/cpp/search_v4.hpp`):**
   - **Arquitetura NNUE v4 (`nnue.hpp`):** Rede neural pura AVX2 **King-Bucketed Multi-Output SCReLU NNUE `(4 × 768 → 512) × 2 → 8`** com espelhamento horizontal do rei, **Lazy Accumulator Updates** (~14–20 MNPS em 8–14 threads), 8 *output buckets* por fase de material e fallback portátil sem AVX2.
   - **Busca v4:** MovePicker preguiçoso em 5 estágios (evita `movegen` em ~88% dos cutoffs de TT), TT 256 MB 4-buckets alinhada a 64 bytes com `static_eval` em cache e `TT-PV`, LMR fracionário *CutNode-aware* com *deeper/shallower re-search*, 4-Ply Continuation History (`1+2+4`), Pawn History, Capture History, **Quad Correction History** (Pawn + W-NonPawn + B-NonPawn + Prev-Move), Singular/Double/Multi-Cut/Negative Extensions, ProbCut, NMP adaptativo com verificação, Bitbase KPK retrógrada exata, KBNK e empates teóricos exatos de 4 peças (`KNNvK`, `KBPvK` bispo de cor errada, amortecimento de `KRvKB`/`KRvKN`).
   - **Valkyrie-X v4** (Tática Extrema · Double Singular Extensions · LMR agressivo · `valkyrie.nnue`, `wdl=0.08`).
   - **Titan-AB v4** (Posicional · Repertório GM sólido · Precisão em finais de bispos de cores opostas · `titan.nnue`, `wdl=0.04`).
   - **Tal-Romantic v4** (Xadrez Romântico Criativo · inspirada em Mikhail Tal e Paul Morphy · Repertório de Gambitos: Rei, Evans, Dinamarquês, Fried Liver, Smith-Morra, Benko, Marshall · Contempt anti-empate no meio-jogo que zera no final · Proteção de sacrifícios na zona do rei · `tal.nnue`, `wdl=0.12`).
3. **Pipeline Próprio de Self-Play RL + Treinamento NNUE v4 em C++ (`pipeline/`):**
   - Gerador multi-thread de auto-jogo (`datagen.cpp`) com bootstrapping NNUE (Geração 1 + Geração 2 = **1,40 milhão de posições quiet filtradas** a 10.000–14.000 nós/lance).
   - Treinador multi-thread vetorizado AVX2/FMA (`train_nnue.cpp`) com AdamW, Cosine Annealing, inicialização compartilhada entre *king buckets* e quantização exata `int16` (`_mm256_madd_epi16`).
   - Arena automatizada (`arena.py`) com 24 aberturas GM em cores invertidas e cálculo estatístico de ganho de ELO.
4. **Arena Web Interativa (`app.py` + `static/`):**
   - Configuração pré-jogo: **Brancas**, **Pretas**, **IA vs IA** (Pausar/Retomar/Passo-a-Passo) ou **Humano vs Humano**.
   - **Sem limite de tempo para o jogador humano** + tempo independente (em segundos) para cada IA.
   - **Regra oficial de empate por repetição tripla** (3 ocorrências reais da mesma posição; a IA pode aceitar ou evitar conforme a melhor avaliação).
   - **Seleção automática de porta** (tenta `8765`, depois `8766..8815` automaticamente caso já exista outro servidor em execução).

---

## Benchmarks Empíricos Verificados (v4 vs v3)

Medidos localmente com `pipeline/arena.py` (aberturas GM com cores alternadas, `--nobook`, 200ms/lance, 4 threads por engine) contra os binários e pesos salvos da **v3**:

| IA | Confronto v4 vs v3 | Placar (W-D-L) | Aproveitamento | Ganho de ELO (v4 vs v3) | Suíte 16 Pos. (8T · 0,6s) | Velocidade Ativa (8T) |
|---|---|---:|---:|---:|---:|---:|
| **Tal-Romantic v4** | vs Tal-Romantic v3 (12 jogos) | `+9 =1 -2` | **79,2%** | **`+231,9 ELO`** | **16/16** | **14,4 MNPS** |
| **Valkyrie-X v4** | vs Valkyrie-X v3 (28 jogos) | `+18 =4 -6` | **71,4%** | **`+159,2 ELO`** | **16/16*** | **18,2 MNPS** |
| **Titan-AB v4** | vs Titan-AB v3 (28 jogos) | `+16 =4 -8` | **64,3%** | **`+102,0 ELO`** | **16/16*** | **17,9 MNPS** |
| **MIP-Apex v4** | Paralelo HiGHS + Valkyrie-X v4 | Zero perda de tempo | Provas `[L, U]` | **+200+ ELO vs MIP-Apex v3** | **16/16*** | **16,8 MNPS** |

> *Na suíte de 16 posições, os únicos lances distintos do gabarito estrito foram equivalentes matematicamente (ex.: `Nf7#` mate em 1 em vez de `Qg8+` mate em 2, e outro lance empatante exato `0.00` no final de afogamento). Em 14 threads (Kiwipete, 1,0s), os motores v4 atingem **19,9 MNPS** e **profundidade 20 / seldepth 51** (**+6 plies** e **4,3× mais rápidos** que a v3).*

---

## Início Rápido (100% Portável entre Computadores)

Requisitos mínimos em qualquer Linux/macOS: **Python 3.10+** e **g++ ou clang++ (C++20)**.

```bash
./run.sh
```

O script `run.sh` automaticamente:
1. Cria o ambiente virtual `.venv` e instala `python-chess` e `highspy` caso ainda não existam na máquina.
2. Detecta a arquitetura da CPU atual — se os binários ainda não existirem ou vierem de outro processador (ex.: com/sem AVX2 ou BMI2), recompila nativamente com `./build_engines.sh` preservando integralmente os pesos treinados em `data/*.nnue`.
3. Inicia a Arena em **`http://127.0.0.1:8765`** (ou próxima porta livre automaticamente) com detecção automática de núcleos da CPU.

Para rodar sem abrir o navegador automaticamente:
```bash
./run.sh --no-browser
```

---

## Treinar Mais Gerações NNUE v4 (Pipeline Self-Play Próprio)

Os pesos treinados v4 (`data/valkyrie.nnue`, `data/titan.nnue` e `data/tal.nnue`, ~3,1 MB cada) já vêm inclusos. Para gerar novas gerações de auto-jogo e evoluir ainda mais as redes em todos os núcleos da máquina:

```bash
./train_pipeline.sh --generations 2 --samples 500000 --nodes 14000 --epochs 28
```

Para rodar uma partida direta de benchmark entre duas engines/pesos:
```bash
.venv/bin/python pipeline/arena.py \
  --a engines/bin/valkyrie_x --b engines/bin/titan_ab \
  --name-a "Valkyrie-X-v4" --name-b "Titan-AB-v4" \
  --pairs 12 --movetime 200 --threads 4
```

---

## Testes de Validação

```bash
# 1. Testes obrigatórios do Solver MIP Exato (.md)
.venv/bin/python tests/test_mip_solver.py

# 2. Prova de equivalência bit-a-bit do MIP contra Oráculo Minimax Exato (16 posições)
.venv/bin/python tests/test_mip_oracle.py

# 3. Perft (5 posições padrão), suíte tática WAC/KPK e confronto direto
.venv/bin/python tests/benchmark_engines.py

# 4. Teste ponta a ponta do servidor web, MIP-Apex paralelo e repetição tripla
.venv/bin/python tests/test_server_e2e.py
```

---

## Estrutura do Projeto

```text
.
├── app.py                     # Servidor HTTP da Arena (auto-porta + repetição tripla exata)
├── build_engines.sh           # Compilação nativa portável C++20 (engines + pipeline)
├── run.sh                     # Launcher portável (auto-venv + auto-rebuild + server)
├── train_pipeline.sh          # Launcher do pipeline próprio de self-play + NNUE v4
├── requirements.txt           # python-chess, highspy
├── data/
│   ├── valkyrie.nnue          # Pesos v4 King-Bucket SCReLU NNUE (512x2->8, wdl=0.08)
│   ├── titan.nnue             # Pesos v4 King-Bucket SCReLU NNUE (512x2->8, wdl=0.04)
│   └── tal.nnue               # Pesos v4 King-Bucket SCReLU NNUE (512x2->8, wdl=0.12)
├── engines/
│   ├── mip_solver.py          # Solver MIP Exato Anytime (HiGHS, Zero Heurísticas)
│   ├── manager.py             # Orquestrador (MIP-Apex v4 paralelo + 3 engines C++ + MIP Puro)
│   └── cpp/
│       ├── chess_core.hpp     # Bitboards 64-bit, BMI2 PEXT + fallback, staged movegen, SEE, KPK
│       ├── nnue.hpp           # AVX2 King-Bucket Multi-Output SCReLU NNUE (4x768->512)x2->8
│       ├── opening_book.hpp   # Livros de aberturas GM Posicional, Tático e Romântico embutidos
│       ├── search_v4.hpp      # Núcleo v4 (Lazy Acc, 5-Stage Picker, CutNode LMR, Quad CorrHist)
│       ├── valkyrie_x.cpp     # Engine Valkyrie-X v4 (Tática Extrema)
│       ├── titan_ab.cpp       # Engine Titan-AB v4 (Posicional)
│       └── tal_romantic.cpp   # Engine Tal-Romantic v4 (Romântica/Sacrifícios)
├── pipeline/
│   ├── datagen.cpp            # Gerador multi-thread de self-play NNUE em C++
│   ├── train_nnue.cpp         # Treinador multi-thread AVX2/FMA AdamW SCReLU NNUE v4
│   ├── arena.py               # Arena automatizada de confrontos com cálculo de ELO
│   └── run_pipeline.py        # Loop iterativo de RL (datagen -> train -> arena -> promote)
├── static/                    # Interface web responsiva (HTML/CSS/JS + SVGs embutidos)
└── tests/                     # Validação MIP, Oráculo Minimax, Perft, WAC e E2E
```
