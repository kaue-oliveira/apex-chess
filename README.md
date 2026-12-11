# ♛ ApexChess v5 — Exact MIP Solver, Hand-Crafted Factorized NNUE-768 Engines & Personal Chess Trainer

**ApexChess v5** é uma plataforma completa, portável e 100% independente de xadrez de alto desempenho e **treinamento personalizado** — **todo o motor de busca, avaliação, arquitetura NNUE, gerador de self-play, treinador e plataforma de treino foram escritos 100% à mão do zero**, sem importar nenhuma engine pronta ou pesos externos:

1. **Solver MIP Exato (`HiGHS`)**:
   - **MIP Puro (`.md`, Zero Heurísticas)** — Implementação matemática estrita via Programação Inteira Mista (MIP) com execução *Anytime*, aprofundamento iterativo por horizonte $T$ e limitantes exatos $[L_a, U_a] \in [-1, +1]$ (validado **16/16** bit-a-bit contra oráculo Minimax exato).
   - **MIP-Apex v5 (Paralelo com `stop` Assíncrono)** — Executa o Solver MIP Exato (`HiGHS`) em thread dedicada **em paralelo** com a busca profunda **Valkyrie-X v5**; ao provar vitória/empate/derrota exata, aborta imediatamente a busca UCI via `stop` assíncrono (**~0,10s** em mates forçados mesmo com orçamento de 5s) e valida/poda blunders via `[L, U]`.
2. **Três Engines de Xadrez C++20 v5 feitas 100% na mão (`engines/cpp/search_v5.hpp`):**
   - **Arquitetura NNUE v5 (`nnue.hpp`):** Rede neural pura AVX2 **Factorized King-Bucketed Multi-Output SCReLU NNUE `(8 × 768 → 768) × 2 → 8`** (~9,1 MB/rede) com espelhamento horizontal do rei, **Virtual Factorized Feature Transformer** (`base_w + bucket_w` fundido no export com custo zero em inferência), **Lazy Accumulator Updates** (~14,6 MNPS em 14 threads em Kiwipete), 8 *output buckets* por fase de material e fallback portátil sem AVX2.
   - **Busca v5:** MovePicker preguiçoso em 5 estágios, **Lazy Threat-Aware Move Ordering & LMR** (`ThreatMasks`), **5-Way Correction History** (Pawn + W-NonPawn + B-NonPawn + Prev-Move + Prev2-Move), **Prior-Move Fail-Low Refutation Bonus**, **Capture-History LMR**, TT 256 MB 4-buckets com `static_eval` em cache e `TT-PV`, 4-Ply Continuation History (`1+2+4`), Singular/Double/Multi-Cut/Negative Extensions, ProbCut, NMP adaptativo, Bitbase KPK retrógrada exata, KBNK e empates teóricos exatos de 4 peças, mais suporte real a `stop` assíncrono.
   - **Valkyrie-X v5** (Tática Extrema · Double Singular Extensions · `valkyrie.nnue`, `wdl=0.07`, `best_val_loss=0.001952`).
   - **Titan-AB v5** (Posicional · Repertório GM sólido · `titan.nnue`, `wdl=0.03`, `best_val_loss=0.001780`).
   - **Tal-Romantic v5** (Xadrez Romântico Criativo · Repertório de Gambitos: Rei, Evans, Dinamarquês, Fried Liver, Smith-Morra, Benko, Marshall · Contempt anti-empate no meio-jogo que zera no final · `tal.nnue`, `wdl=0.11`, `best_val_loss=0.002097`).
3. **Pipeline Próprio de Self-Play RL + Treinamento NNUE v5 em C++ (`pipeline/`):**
   - Gerador multi-thread (`datagen.cpp`) com Lazy NNUE Accumulator, 50% aberturas GM + 50% plies aleatórios e **3.803.787 posições 100% puras NNUE** (a 16.000 nós/lance).
   - Treinador multi-thread vetorizado AVX2/FMA (`train_nnue.cpp`) com decomposição fatorada virtual, AdamW, Cosine Annealing e quantização exata `int16`.
4. **Academia Pessoal de Treino & UI/UX Minimalista (`trainer/` + `static/`):**
   - **🏠 Menu Inicial (`Início`):** entrada limpa com resumo do perfil, mini-Pentágono ao vivo e 4 acessos rápidos (sem modal bloqueando a tela).
   - **♟ Arena de Jogo (`Jogar`):** Humano vs IA (Sparring com **ELO Adaptativo 800–2800** ou **Força Máxima v5**), IA vs IA, Humano vs Humano, tempo infinito para o humano, tempo independente por IA, regra exata de repetição tripla, botão **◎/○** para ligar/desligar lances legais no tabuleiro, 3 temas de tabuleiro, som, setas com botão direito, saldo de material e **Dicas do Coach em 3 níveis**.
   - **📊 Perfil & Pentágono (`Perfil`):** Radar interativo de **5 eixos** (*Abertura, Tática, Estratégia, Finais, Defesa*), **ELO estimado automaticamente após sua 1ª partida** (com base em precisão ponderada, ACPL, blunders e desempenho — sem âncora artificial), gráfico de evolução do ELO, desempenho por abertura, missões, Plano Personalizado do Coach + Sparring em 1 clique, **salvamento automático** em `data/trainer.db` e opção **Resetar Perfil**.
   - **🎯 Hub de Treino (`Treinar`):** Auto-Puzzles dos seus próprios erros reais, **Gerador Infinito de Exercícios por IA (`🎲`)**, **52 exercícios temáticos curados** nos 5 eixos, **10 linhas interativas de Repertório de Aberturas** (Brancas e Pretas) e **Puzzle Rush (3 vidas)** com recorde salvo.
   - **🔍 Estúdio de Análise & Laboratório (`Análise`):** Classificador lance-a-lance (`!! ! ✓ ?! ? ??`), gráfico clicável de avaliação, setas melhor-vs-jogado, importação/cópia de PGN, atalho "Refazer este erro" e **Laboratório FEN / MIP ao vivo**.
   - **📜 Histórico (`Histórico`):** todas as partidas analisadas salvas localmente com reabertura instantânea.

---

## Benchmarks Empíricos Verificados (v5 vs v4)

Medidos localmente com `pipeline/arena.py` (**60 partidas**, 10 pares de aberturas GM com cores alternadas por motor, 180ms/lance, 4 threads) contra os binários e pesos salvos da **v4** (que por sua vez já havia superado a v3 em `+102` a `+232 ELO`):

| IA | Confronto v5 vs v4 | Placar (W-D-L) | Ganho v5 vs v4 | Ganho Acumulado vs v3 | `best_val_loss` (3,8M) | Kiwipete 14T (2s) |
|---|---|---:|---:|---:|---:|---:|
| **Tal-Romantic v5** | vs Tal-Romantic v4 (20 jogos) | `+9 =7 -4` | **`+88,7 ELO`** | **`~+320 ELO`** | `0.002097` | **14,66 MNPS · d18/51** |
| **Valkyrie-X v5** | vs Valkyrie-X v4 (20 jogos) | `+9 =5 -6` | **`+52,5 ELO`** | **`~+212 ELO`** | `0.001952` | **14,54 MNPS · d19/52** |
| **Titan-AB v5** | vs Titan-AB v4 (20 jogos) | `+5 =12 -3` | **`+34,9 ELO`** | **`~+137 ELO`** | `0.001780` | **14,53 MNPS · d20/46** |
| **Total Combinado v5** | 60 jogos vs v4 | **`+23 =24 -13`** | **`+58,5 ELO`** | **58,3% sobre v4** | **8-KB 768×2→8** | **~14,6 MNPS** |
| **MIP-Apex v5** | Paralelo HiGHS + Valkyrie-X v5 | `stop` assíncrono | **~0,10s em M1** | **50× mais rápido** | Provas exatas `[L, U]` | **16/16 Oracle** |

---

## Início Rápido (100% Portável entre Computadores)

Requisitos mínimos em qualquer Linux/macOS: **Python 3.10+** e **g++ ou clang++ (C++20)**.

```bash
./run.sh
```

O script `run.sh` automaticamente:
1. Cria o ambiente virtual `.venv` e instala `python-chess` e `highspy` caso ainda não existam na máquina.
2. Detecta a arquitetura da CPU atual — se os binários ainda não existirem ou vierem de outro processador (com/sem AVX2 ou BMI2), recompila nativamente com `./build_engines.sh` preservando integralmente os pesos treinados em `data/*.nnue`.
3. Inicia o servidor em **`http://127.0.0.1:8765`** (ou próxima porta livre automaticamente) com detecção automática de núcleos da CPU e banco portátil em `data/trainer.db`.

Para rodar sem abrir o navegador automaticamente:
```bash
./run.sh --no-browser
```

---

## Treinar Mais Gerações NNUE v5 (Pipeline Self-Play Próprio)

Os pesos treinados **v5** (`data/valkyrie.nnue`, `data/titan.nnue` e `data/tal.nnue`, ~9,1 MB cada) já vêm inclusos. Para gerar novas gerações de auto-jogo e evoluir ainda mais as redes em todos os núcleos da máquina:

```bash
./train_pipeline.sh --generations 2 --samples 500000 --nodes 16000 --epochs 20 --batch 16384
```

Para rodar uma partida direta de benchmark entre duas engines/pesos:
```bash
.venv/bin/python pipeline/arena.py \
  --a engines/bin/valkyrie_x --b engines/bin/titan_ab \
  --name-a "Valkyrie-X-v5" --name-b "Titan-AB-v5" \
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

# 4. Teste ponta a ponta da Arena, MIP-Apex paralelo e repetição tripla
.venv/bin/python tests/test_server_e2e.py

# 5. Teste ponta a ponta completo da Academia (Perfil, Pentágono, 52 Treinos, 10 Aberturas, Rush, Lab, Reset)
.venv/bin/python tests/test_trainer_e2e.py
```

---

## Estrutura do Projeto

```text
.
├── app.py                     # Servidor HTTP (Arena + 17 endpoints do Trainer + auto-porta)
├── build_engines.sh           # Compilação nativa portável C++20 (engines + pipeline)
├── run.sh                     # Launcher portável (auto-venv + auto-rebuild + server)
├── train_pipeline.sh          # Launcher do pipeline próprio de self-play + NNUE v5
├── requirements.txt           # python-chess, highspy
├── ROADMAP_TRAINER.md         # Especificação completa da arquitetura v5 e da Academia
├── data/
│   ├── valkyrie.nnue          # Pesos v5 Factorized 8-KB SCReLU NNUE-768 (wdl=0.07)
│   ├── titan.nnue             # Pesos v5 Factorized 8-KB SCReLU NNUE-768 (wdl=0.03)
│   └── tal.nnue               # Pesos v5 Factorized 8-KB SCReLU NNUE-768 (wdl=0.11)
├── engines/
│   ├── mip_solver.py          # Solver MIP Exato Anytime (HiGHS, Zero Heurísticas)
│   ├── manager.py             # Orquestrador (MIP-Apex v5 async stop + 3 engines C++ + MIP Puro)
│   └── cpp/
│       ├── chess_core.hpp     # Bitboards 64-bit, BMI2 PEXT + fallback, staged movegen, SEE, KPK
│       ├── nnue.hpp           # AVX2 Factorized 8-KB SCReLU NNUE (8x768->768)x2->8 + fallback
│       ├── opening_book.hpp   # Livros de aberturas GM Posicional, Tático e Romântico embutidos
│       ├── search_v5.hpp      # Núcleo v5 (Lazy Acc, Threat LMR, 5-Way CorrHist, Async Stop)
│       ├── valkyrie_x.cpp     # Engine Valkyrie-X v5 (Tática Extrema)
│       ├── titan_ab.cpp       # Engine Titan-AB v5 (Posicional)
│       └── tal_romantic.cpp   # Engine Tal-Romantic v5 (Romântica/Sacrifícios)
├── trainer/
│   ├── db.py                  # Persistência SQLite portátil (Perfil, Pentágono, ELO, Histórico, Reset)
│   ├── analyzer.py            # Analisador lance-a-lance ponderado, ACPL, auto-puzzles e aberturas
│   ├── coach.py               # ELO adaptativo, Dicas em 3 níveis, Plano do Coach e Gerador Infinito
│   ├── exercises_extra.py     # Banco expandido de 52 exercícios temáticos validados
│   └── repertoire.py          # 10 linhas interativas de Repertório + 16 Puzzles Rush graduados
├── pipeline/
│   ├── datagen.cpp            # Gerador multi-thread v5 de self-play NNUE em C++
│   ├── train_nnue.cpp         # Treinador multi-thread AVX2/FMA Factorized AdamW NNUE v5
│   ├── arena.py               # Arena automatizada de confrontos com cálculo de ELO
│   └── run_pipeline.py        # Loop iterativo de RL (datagen -> train -> arena -> promote)
├── static/                    # Interface minimalista & completa (HTML/CSS/JS + SVGs embutidos)
└── tests/                     # Validação MIP, Oráculo Minimax, Perft/WAC, Arena E2E e Trainer E2E
```
