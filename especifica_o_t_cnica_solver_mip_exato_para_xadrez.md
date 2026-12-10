# Especificação Técnica: Solver Exato de Xadrez via Programação Inteira Mista (MIP) com Execução *Anytime*

## 1. Objetivo do Projeto
Implementar um sistema em Python que, dada uma posição arbitrária de xadrez $s_0$ (em formato FEN) e um tempo limite de execução $X$ (em segundos), construa e resolva um **modelo matemático exato de Programação Inteira Mista (MIP)** para encontrar o melhor lance a partir de $s_0$.

### Requisitos Inegociáveis
1. **100% Exato (Zero Heurísticas):** O modelo **não pode** usar funções de avaliação heurísticas (como contagem de material, mobilidade, redes neurais ou tabelas de peças-quadrados). Os únicos valores permitidos para estados terminais são os resultados reais do jogo: $+1$ (vitória do jogador da vez em $s_0$), $0$ (empate) e $-1$ (derrota).
2. **Formulação MIP:** A decisão ótima sobre a árvore de jogo deve ser modelada e resolvida por um solver de Programação Inteira Mista (ex.: `HiGHS`, `OR-Tools`, `PuLP`, `Gurobi` ou `SCIP`).
3. **Propriedade *Anytime* com Convergência Exata:**
   - Se executado sem limite de tempo ($X \to \infty$), o algoritmo deve convergir matematicamente para a solução exata do jogo a partir de $s_0$ (garantida pela finitude do xadrez sob a regra dos 75 lances e repetição quíntupla da FIDE).
   - Se interrompido após $X$ segundos, o sistema deve retornar imediatamente o melhor lance encontrado até aquele instante, acompanhado dos seus **limitantes matemáticos exatos** $[L_a, U_a] \subseteq [-1, +1]$.

---

## 2. Arquitetura do Sistema

Para garantir que o modelo seja exato, sem heurísticas e *anytime*, a arquitetura deve combinar:
1. **Gerador de Árvore de Jogo Exata** (usando `python-chess`, respeitando todas as regras da FIDE: roque, *en passant*, promoção, afogamento, material insuficiente, regra dos 75 lances e repetição quíntupla).
2. **Aprofundamento Iterativo por Horizonte ($T = 1, 2, 3, \dots$):** Em vez de tentar construir a árvore inteira de uma só vez (o que estouraria a memória antes de o solver começar), o sistema expande e resolve o MIP para profundidades crescentes $T$ enquanto houver tempo restante no orçamento $X$.
3. **Resolução por Limitantes Exatos (MIP Pessimista e MIP Otimista):** Como não há heurísticas, folhas não terminais na profundidade $T$ possuem valor real desconhecido no intervalo $[-1, +1]$. Para manter o rigor exato, o modelo calcula limitantes inferiores e superiores reais para cada lance $a \in A(s_0)$.

---

## 3. Formulação Matemática do MIP

Seja $s_0$ o nó raiz (onde joga o jogador **MAX**). Considere a árvore de jogo $\mathcal{T}_T = (V, E)$ gerada a partir de $s_0$ até o horizonte de profundidade $T$:
- $V_{\text{MAX}}$: conjunto de nós não terminais onde é a vez do jogador de $s_0$.
- $V_{\text{MIN}}$: conjunto de nós não terminais onde é a vez do oponente.
- $V_{\text{TERM}}$: conjunto de nós terminais reais (xeque-mate ou empate) alcançados com profundidade $\le T$, cada um com valor conhecido $r_u \in \{-1, 0, +1\}$.
- $V_{\text{HOR}}$: conjunto de nós não terminais exatamente na profundidade $T$ (folhas de horizonte).
- $N(u)$: conjunto de nós filhos legais de um nó $u$.

### 3.1. Variáveis de Decisão
- $v_u \in [-1, 1]$: variável contínua representando o valor minimax do nó $u \in V$.
- $x_{u,w} \in \{0, 1\}$: variável binária para cada nó $u \in V_{\text{MAX}}$ e cada filho $w \in N(u)$, indicando se o jogador MAX escolhe a transição $u \to w$.

*(Nota matemática: Ao maximizar $v_{s_0}$, os nós $V_{\text{MIN}}$ não precisam de variáveis binárias; restrições lineares puras forçam $v_u = \min_{w \in N(u)} v_w$ automaticamente.)*

### 3.2. Função Objetivo
$$\max \; v_{s_0}$$

### 3.3. Restrições
1. **Nós Terminais Reais:**
   $$v_u = r_u \quad \forall u \in V_{\text{TERM}}$$

2. **Nós de Horizonte ($u \in V_{\text{HOR}}$):**
   - **No MIP Pessimista (Limitante Inferior Exato $L$):** assume-se o pior cenário possível nas folhas não resolvidas:
     $$v_u = -1 \quad \forall u \in V_{\text{HOR}}$$
   - **No MIP Otimista (Limitante Superior Exato $U$):** assume-se o melhor cenário possível nas folhas não resolvidas:
     $$v_u = +1 \quad \forall u \in V_{\text{HOR}}$$

3. **Nós MAX ($u \in V_{\text{MAX}}$) — Escolha de exatamente um lance:**
   $$\sum_{w \in N(u)} x_{u,w} = 1 \quad \forall u \in V_{\text{MAX}}$$
   $$v_u \le v_w + 2(1 - x_{u,w}) \quad \forall u \in V_{\text{MAX}}, \; \forall w \in N(u)$$
   *(Como $v_u, v_w \in [-1, 1]$, a constante Big-M exata e mais justa possível é $M = 2$.)*

4. **Nós MIN ($u \in V_{\text{MIN}}$) — Defesa ótima do oponente:**
   $$v_u \le v_w \quad \forall u \in V_{\text{MIN}}, \; \forall w \in N(u)$$

### 3.4. Interpretação Matemática Exata
- Se o **MIP Pessimista** na profundidade $T$ retorna $v_{s_0}^* = +1$, existe uma **vitória forçada 100% provada** em até $T$ meias-jogadas, e o lance $w$ com $x_{s_0, w}^* = 1$ é matematicamente ótimo. O algoritmo pode encerrar imediatamente.
- Se o **MIP Otimista** na profundidade $T$ retorna $v_{s_0}^* = -1$, a posição é **derrota forçada 100% provada**. O algoritmo pode encerrar imediatamente.
- Para avaliar cada lance candidato $a \in A(s_0)$ individualmente e podar lances perdedores:
  - Se o limitante superior $U(a) = -1$, o lance $a$ leva à derrota forçada provada e deve ser **podado permanentemente** nas iterações seguintes ($T+1, T+2, \dots$).
  - Se $L(a) = 0$, o lance $a$ garante matematicamente no mínimo um empate.

---

## 4. Algoritmo de Execução *Anytime* (Controle de Tempo $X$)

Implemente o loop principal seguindo exatamente esta lógica:

1. **Inicialização:**
   - Receba `fen` ($s_0$) e `time_limit` ($X$ segundos).
   - Registre `start_time = time.monotonic()`.
   - Liste todos os lances legais na raiz $A(s_0)$.
   - Inicialize para cada lance $a \in A(s_0)$ os limitantes exatos: $L[a] = -1$, $U[a] = +1$.
   - Defina `best_move` inicialmente como o primeiro lance legal (fallback caso $X$ seja extremamente curto).

2. **Loop de Aprofundamento Iterativo ($T = 1, 2, 3, \dots$):**
   - Calcule `remaining = time_limit - (time.monotonic() - start_time)`.
   - Se `remaining <= 0`, interrompa o loop.
   - Construa a árvore $\mathcal{T}_T$ apenas para os lances da raiz que ainda não foram provados como perdedores ($U[a] > -1$).
   - **Passo A (MIP Pessimista):** Resolva o MIP Pessimista com `TimeLimit = remaining`.
     - Se o solver encontrar solução ótima (ou incumbente com $v_{s_0} > -1$), atualize $L[a]$ e `best_move`.
     - Se $v_{s_0} == +1$, **encerre imediatamente** (vitória provada).
   - **Passo B (MIP Otimista):** Com o tempo restante atualizado, resolva o MIP Otimista para os lances candidatos.
     - Atualize $U[a]$. Se algum lance tiver $U[a] == -1$, marque-o como podado.
     - Se todos os lances tiverem $U[a] == -1$, **encerre imediatamente** (derrota provada).
   - **Condição de Convergência Total:** Se $V_{\text{HOR}} = \emptyset$ (nenhuma folha atingiu o horizonte $T$, ou seja, toda a árvore terminou em estados reais), a solução é **100% exata**; encerre imediatamente.

3. **Critério de Seleção do Melhor Lance ao Expirar o Tempo $X$:**
   Ordene os lances $a \in A(s_0)$ lexicograficamente por:
   1. Maior limitante inferior provado $L[a]$ (prioriza vitória provada $+1$, depois empate provado $0$, depois indefinido $-1$).
   2. Em caso de empate em $L[a]$, maior limitante superior provado $U[a]$ (evita lances com derrota provada $-1$).

---

## 5. Requisitos de Implementação e Boas Práticas

- **Linguagem e Bibliotecas:** Python 3.10+, `python-chess` para geração de lances e detecção de finais FIDE (`board.is_game_over(claim_draw=True)`), e `highspy` ou `pulp` (com backend `HiGHS` ou `CBC`) para o MIP.
- **Reutilização de Estados (Transposição):** Opcionalmente, identifique nós idênticos no mesmo nível de profundidade (mesmo FEN simplificado) para reduzir o número de variáveis no MIP sem perder a exatidão.
- **Saída Estruturada:** Ao finalizar (por prova exata ou por tempo limite $X$), o programa deve retornar um JSON/dicionário contendo:
  - `best_move_uci`: melhor lance encontrado (ex.: `"e2e4"`).
  - `status`: `"PROVEN_WIN"`, `"PROVEN_DRAW"`, `"PROVEN_LOSS"` ou `"TIME_LIMIT_REACHED"`.
  - `max_depth_completed`: maior horizonte $T$ resolvido completamente.
  - `elapsed_seconds`: tempo total gasto.
  - `move_bounds`: dicionário com `[L, U]` exatos para cada lance legal de $s_0$.

---

## 6. Testes de Validação Obrigatórios
Antes de considerar a implementação concluída, valide o código nos seguintes cenários:
1. **Mate em 1 lance (ex.: Mate do Pastor):** Deve retornar `PROVEN_WIN` em $T=1$ em milissegundos.
2. **Mate forçado em 2 lances ($T=3$ meias-jogadas):** Deve ignorar lances que dão mate cooperativo e encontrar apenas o lance que força mate contra **todas** as defesas das Pretas.
3. **Posição de Afogamento / Empate Forçado:** Deve retornar `PROVEN_DRAW` ($L=0, U=0$).
4. **Teste de Interrupção (*Anytime*):** Rodar na posição inicial do xadrez com $X = 3$ segundos e verificar se o programa respeita o limite de tempo e retorna a estrutura completa sem erros ou travamentos.