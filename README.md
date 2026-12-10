# ♛ ApexChess — Exact MIP Chess Solver + Hand-Crafted C++ SCReLU-NNUE Engines & Self-Play RL Pipeline

**ApexChess** é uma plataforma completa, portável e 100% independente de xadrez de alto desempenho contendo:

1. **Solver MIP Exato (`HiGHS`)** — Implementação matemática exata via Programação Inteira Mista (MIP) com execução *Anytime*, aprofundamento iterativo por horizonte $T$, limitantes exatos $[L_a, U_a] \in [-1, +1]$ e modo **100% Zero Heurísticas** (validado bit-a-bit contra oráculo Minimax exato em 16/16 posições) além do modo **MIP-Apex v3** (provas exatas HiGHS + poda de blunders + busca profunda SCReLU NNUE sobre os lances seguros).
2. **Três Engines de Xadrez C++ feitas 100% na mão do zero (sem importar nenhuma engine externa):**
   - **Titan-AB v3** (Posicional · AVX2 SCReLU NNUE · Lazy-SMP · Dual Correction History · ProbCut · Singular Extensions · Bitbase KPK retrógrada exata).
   - **Valkyrie-X v3** (Tática Extrema · AVX2 SCReLU NNUE · 4-Ply Continuation History · Triple Correction History · Singular/Double/Multi-Cut/Negative Extensions · LMR Deeper Re-search · Avaliação de Ameaças, Xeques Seguros, Espaço e KBNK/KPK exatos).
   - **Tal-Romantic v3** (Xadrez Romântico Criativo · inspirada em Mikhail Tal e Paul Morphy · Repertório de Gambitos: Rei, Evans, Dinamarquês, Fried Liver, Smith-Morra, Benko, Marshall · Contempt anti-empate · Proteção de sacrifícios na zona do rei · Tempestade de peões em roques opostos · SCReLU NNUE orientada à vitória `wdl=0.50`).
3. **Pipeline Próprio de Self-Play + Treinamento NNUE em C++ Multi-Thread (`pipeline/`):**
   - Gerador de dados de auto-jogo em C++ (`datagen.cpp`) rodando em todos os núcleos da CPU (~3.000+ posições filtradas/seg).
   - Treinador de rede neural SCReLU NNUE `(768 → 256) × 2 → 1` escrito 100% à mão em C++ (`train_nnue.cpp`) com AdamW, Cosine Annealing e quantização exata `int16` AVX2 (~700.000 posições/seg em 16 cores).
   - Arena automatizada de torneios com 24 aberturas GM em pares invertidos (`arena.py`) para promoção automática de pesos apenas quando há ganho comprovado de ELO.
4. **Arena Web Interativa (sem limite de tempo para o jogador humano):**
   - Tela de configuração pré-jogo: **Jogar de Brancas**, **Jogar de Pretas**, **IA vs IA** (com Pausar/Retomar/Passo-a-Passo) ou **Humano vs Humano**.
   - **Tempo de pensamento independente (em segundos)** para a IA das Brancas e para a IA das Pretas.
   - Telemetria ao vivo (tabela exata de limitantes `[L, U]` do MIP, `depth/seldepth`, `MNPS`, `PV`, barra de avaliação e presets FEN).

---

## Início Rápido (100% Portável entre Computadores)

Requisitos mínimos em qualquer Linux/macOS: **Python 3.10+** e **g++ ou clang++ (C++20)**.

```bash
./run.sh
```

O script `run.sh` automaticamente:
1. Cria o ambiente virtual `.venv` e instala `python-chess` e `highspy` caso ainda não existam na máquina.
2. Detecta a arquitetura da CPU do computador atual — se os binários ainda não existirem ou vierem de outro processador (ex.: com/sem AVX2 ou BMI2), recompila nativamente com `./build_engines.sh` preservando integralmente os pesos treinados em `data/*.nnue`.
3. Inicia a Arena em **`http://127.0.0.1:8765`** com auto-detecção do número de núcleos da CPU.

Para rodar sem abrir o navegador automaticamente:
```bash
./run.sh --no-browser
```

---

## Treinar Mais Gerações NNUE (Pipeline Self-Play Próprio)

Os pesos treinados iniciais (`data/titan.nnue` e `data/valkyrie.nnue`) já vêm inclusos. Para evoluir ainda mais a força das redes neurais gerando novas gerações de auto-jogo em todos os núcleos do seu computador:

```bash
# Exemplo: 3 gerações de 500.000 posições cada, com validação automática em arena
./train_pipeline.sh --generations 3 --samples 500000 --nodes 12000 --epochs 35
```

Para rodar uma partida direta de benchmark entre duas engines/pesos:
```bash
.venv/bin/python pipeline/arena.py \
  --a engines/bin/valkyrie_x --b engines/bin/titan_ab \
  --name-a "Valkyrie-X-v3" --name-b "Titan-AB-v3" \
  --pairs 12 --movetime 200 --threads 4
```

---

## Testes de Validação e Benchmarks

```bash
# 1. Testes obrigatórios do Solver MIP Exato (.md)
.venv/bin/python tests/test_mip_solver.py

# 2. Prova de equivalência bit-a-bit do MIP contra Oráculo Minimax Exato (16 posições)
.venv/bin/python tests/test_mip_oracle.py

# 3. Perft (5 posições padrão), suíte tática WAC/KPK e confronto direto
.venv/bin/python tests/benchmark_engines.py

# 4. Teste ponta a ponta do servidor web e das 4 configurações de IA
.venv/bin/python tests/test_server_e2e.py
```

---

## Estrutura do Projeto

```text
.
├── app.py                     # Servidor HTTP da Arena de Xadrez
├── build_engines.sh           # Compilação nativa portável C++20 (engines + pipeline)
├── run.sh                     # Launcher portável (auto-venv + auto-rebuild + server)
├── train_pipeline.sh          # Launcher do pipeline próprio de self-play + NNUE
├── requirements.txt           # python-chess, highspy
├── data/
│   ├── titan.nnue             # Pesos SCReLU NNUE quantizados (Titan-AB v3)
│   ├── valkyrie.nnue          # Pesos SCReLU NNUE quantizados (Valkyrie-X v3)
│   └── tal.nnue               # Pesos SCReLU NNUE quantizados (Tal-Romantic v3)
├── engines/
│   ├── mip_solver.py          # Solver MIP Exato Anytime (HiGHS, Zero Heurísticas)
│   ├── manager.py             # Orquestrador (MIP-Apex, Titan-AB, Valkyrie-X, Tal-Romantic, MIP Puro)
│   └── cpp/
│       ├── chess_core.hpp     # Bitboards 64-bit, BMI2 PEXT + fallback, SEE, Perft, Bitbase KPK
│       ├── nnue.hpp           # Rede Neural AVX2 SCReLU (768->256)x2->1 incremental
│       ├── opening_book.hpp   # Livros de aberturas GM & Romântico embutidos
│       ├── titan_ab.cpp       # Engine Titan-AB v3 (Posicional + NNUE)
│       ├── valkyrie_x.cpp     # Engine Valkyrie-X v3 (Tática + NNUE)
│       └── tal_romantic.cpp   # Engine Tal-Romantic v3 (Romântica/Sacrifícios + NNUE)
├── pipeline/
│   ├── datagen.cpp            # Gerador multi-thread de self-play em C++
│   ├── train_nnue.cpp         # Treinador multi-thread AdamW SCReLU NNUE em C++
│   ├── arena.py               # Arena automatizada de confrontos com cálculo de ELO
│   └── run_pipeline.py        # Loop iterativo de RL (datagen -> train -> arena -> promote)
├── static/                    # Interface web responsiva (HTML/CSS/JS + SVGs embutidos)
└── tests/                     # Validação MIP, Oráculo Minimax, Perft, WAC e E2E
```
