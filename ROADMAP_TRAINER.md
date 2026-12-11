# ♛ ApexChess — Roadmap Oficial (v5 ~3300 ELO + Plataforma de Treino Pessoal)

Este documento registra a visão de médio/longo prazo do projeto **ApexChess** em duas grandes fases sequenciais.

---

## Fase 1 — Motores v5 (Em andamento · Meta ~3250–3350 ELO 100% do Zero)

Objetivo: levar todas as 4 IAs principais (`Valkyrie-X`, `MIP-Apex`, `Titan-AB`, `Tal-Romantic`) ao máximo possível em um único computador, 100% feito à mão sem importar engines ou pesos externos, preservando o **MIP Puro (`.md`)** exato.

### Marcos técnicos da v5
1. **Conclusão do ciclo v4+RL (4,4M posições)** e medição A/B contra a v4 base (1,4M).
2. **Turbina no `datagen` (Busca v4/v5 com Lazy Accumulator):**
   - Substituir a busca simplificada do gerador pela busca v5 completa (5-Stage MovePicker, Lazy Accumulator, TT com eval, CutNode LMR, Quad CorrHist), gerando posições muito mais profundas e limpas no mesmo tempo.
   - Purgar as 603k posições antigas geradas pela HCE v1/v2 para treinar 100% em dados limpos de alto nível (janela deslizante).
3. **Arquitetura NNUE v5:**
   - Evolução para **8 King Buckets** com espelhamento horizontal + camada oculta expandida (`768` ou `1024` neurônios por perspectiva) + **8 Output Buckets** por fase de material, mantendo inferência AVX2 ultrarrápida com Lazy Accumulator e fallback portátil.
   - Regularização calibrada (WDL ótimo por personalidade + *weight decay* ajustado para eliminar overfitting).
4. **Busca v5 (validada empiricamente na Arena — só entra o que ganhar ELO):**
   - *Threat-aware* Move Ordering & LMR (ameaças de peão/peça menor/torre sobre peças adversárias).
   - *Capture History* na redução LMR e poda em qsearch.
   - *5-Way Correction History* (Pawn + W-NonPawn + B-NonPawn + Minor/Major + Prev-Move).
   - Precisão adicional de finais (fortalezas, peões passados conectados, torres ativas, empates de 4 peças).
   - **MIP-Apex v5:** paralelismo HiGHS + Valkyrie-X v5 com envio assíncrono de `stop` assim que o MIP provar vitória/empate/derrota instantânea.

---

## Fase 2 — ApexChess Trainer (UI/UX de Excelência & Plataforma Completa de Treino Pessoal)

**Objetivo central:** transformar o ApexChess em uma **ferramenta completa, bonita e eficaz de treinamento de xadrez**, desenhada para que o jogador humano evolua de verdade jogando e treinando com as nossas próprias IAs.

### Pilares do Produto (Requisitos Confirmados)

1. **Perfil do Jogador & Gráfico Radar (Pentágono / Hexágono de Habilidades):**
   - Avaliação contínua (pontuação `0–100` + tendência histórica) em cada dimensão essencial do jogo:
     - **Tática & Cálculo** (visão de golpes, sacrifícios, mates, blunders táticos evitados).
     - **Abertura & Desenvolvimento** (qualidade dos primeiros 10–12 lances, segurança inicial, repertório).
     - **Estratégia & Posicional** (estrutura de peões, atividade de peças, planos de meio-jogo).
     - **Finais & Técnica** (conversão de vantagem, precisão em finais de peões/torres/peças menores).
     - **Defesa & Segurança do Rei** (resiliência sob ataque, encontrar recursos defensivos sob pressão).
     - *(Opcional 6º eixo / métrica auxiliar)* **Consistência & Precisão (ACPL / Accuracy %)**.
   - Persistência local portável (SQLite/JSON dentro da pasta do projeto, sem depender de nuvem, preservando todo o histórico ao trocar de computador).

2. **Análise Pós-Partida Inteligente & Diagnóstico de Erros:**
   - Ao terminar qualquer partida jogada contra a IA (ou importada via PGN/FEN), a engine analisa automaticamente todos os lances do jogador:
     - Classificação clara lance a lance: **Brilhante (`!!`)**, **Excelente (`!`)**, **Bom**, **Imprecisão (`?!`)**, **Erro (`?`)**, **Blunder (`??`)** e **Oportunidade Perdida**.
     - Gráfico interativo de vantagem ao longo da partida + linha principal da IA explicando *por que* um lance foi erro (ex.: deixou peça sem defesa, permitiu garfo/cravada, enfraqueceu o roque, perdeu oposição no final).
     - **Detector automático de padrões de fraqueza** (ex.: *"Você perdeu 40% dos pontos em finais de torre"* ou *"Tende a sofrer ataques no roque contra gambitos"*).

3. **Partidas Personalizadas & Sparring Adaptativo ao Nível do Jogador:**
   - **ELO Adaptativo / Calibração automática:** as IAs ajustam força real (nível humano calibrado de ~800 até ~3300 ELO, sem parecer robô que entrega a dama do nada) para oferecer partidas desafiadoras e educativas no nível exato do usuário.
   - **Spars direcionados aos pontos fracos:**
     - Precisa melhorar defesa? Treino guiado contra **Tal-Romantic** em posições agudas.
     - Precisa melhorar técnica posicional e finais? Treino contra **Titan-AB**.
     - Precisa melhorar cálculo tático? Treino contra **Valkyrie-X**.
     - Precisa dominar mates forçados e finais exatos? Exercícios certificados pelo **MIP-Apex / MIP Exato**.

4. **Central de Treinos Interativos com a Própria IA:**
   - **"Refaça seus Erros" (Auto-Puzzles):** toda imprecisão/blunder cometido em partidas reais vira automaticamente um exercício na fila de repetição espaçada do jogador.
   - **Treinos Temáticos Guiados:**
     - Módulos de **Finais** (oposição KPK, Lucena, Philidor, bispos de cores opostas, finais de torre) jogados ao vivo contra a IA a partir da posição-chave até converter/empatar.
     - Módulos de **Tática & Cálculo** (cravadas, garfos, desvio, mate sufocado, sacrifícios no roque).
     - Módulos de **Aberturas & Repertório** (praticar linhas contra respostas reais da IA com feedback imediato quando sair da teoria ou errar o plano).
   - **Modo Coach ao Vivo (Opcional durante o treino):**
     - Dicas graduais (sem entregar a resposta de cara: 1º aponta a peça/tema, 2º mostra a ameaça, 3º mostra a linha), setas visuais no tabuleiro e avaliação explicada em linguagem simples.

5. **Redesign Completo de UI/UX:**
   - Interface moderna, limpa, responsiva e sem poluição visual (modo foco no tabuleiro + navegação por abas: **Jogar**, **Treinar**, **Análise**, **Meu Perfil**, **Histórico de Partidas**).
   - Setas e marcações visuais no tabuleiro (botão direito para desenhar setas/destaques, setas de melhor lance/ameaça na análise), sons sutis de movimento/captura/xeque, animações suaves, atalhos de teclado (←/→ para navegar lances) e revisão completa de UX ponta a ponta.
