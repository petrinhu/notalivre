<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 5c da NL-3.1d, transação da Foundation que se desfaz em todo caminho

Caetano (CTO), 01/12/2026, 10:34 UTC. Worktree no `7b3aa03` (G5b e a guarda RAII da porta de escrita). Regime da noite (L-15): o líder dorme; esta decisão é do CTO e fica **a ratificar às 09:30** (horário do líder). Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, seção 11, item (v).

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer`. **Revisor**, distinto do executor (L-12): `security-engineer` (Narciso: integridade do dado gravado). Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/`. Leia `CLAUDE.md` e `GODS_LAWS.md` da worktree (NF-03, NF-18, NF-32, NF-34) e as seções 7 a 9 da ordem do passo 5 (`docs/pesquisa/onda3_NL-3.1d_ordem_passo5.md`), que valem aqui como estão: pisos contados por script, compilação pela trava `~/.claude/bin/pesado`, sem CMake no host.

## 1. Achado e decisão

`src/foundation/sql/transacao.cpp:23-33`: se o corpo lança, o `mysql_rollback`, o `emTransacao = false` e o `mysql_autocommit(conexao, 1)` são pulados, e a conexão fica presa numa transação aberta, com o estado do `Executor` dizendo que ainda está em transação. A porta `comEscritaNoBanco` do Mid já solta a trava da base pela guarda RAII (`7b3aa03`), mas não alcança a transação real.

Na mesma função, pela L-17 (o espaço de caminhos é pequeno, então foi enumerado inteiro, item 3), há três gêmeas sem exceção nenhuma:

- linha 30: o retorno do `mysql_rollback` é ignorado;
- linha 33: o retorno do `mysql_autocommit(conexao, 1)` é ignorado;
- linhas 26-28: commit que falha não chama rollback.

**Armadilha que decide o contrato (FATO):** religar o autocommit com uma transação aberta faz COMMIT implícito. MySQL 8.4, "Statements That Cause an Implicit Commit": "SET autocommit = 1 (if the value is not already 1)". MariaDB, "SQL statements That Cause an Implicit Commit": "`SET autocommit = 1` causes an implicit commit if the value was 0." Logo, hoje, um rollback que falha seguido da linha 33 pode **gravar o trabalho parcial** do corpo. Depois de um rollback que falhou, o autocommit nunca é religado.

**Por que fechar a conexão (FATO):** a sessão não reconecta (`MYSQL_OPT_RECONNECT` desligado em `src/foundation/sql/opcoes_sessao.cpp:21`). Fechada, o servidor desfaz a transação aberta (FATO no MySQL 8.4; no MariaDB, INFERÊNCIA pelo mesmo comportamento do InnoDB, não lido) (MySQL 8.4, "autocommit, Commit, and Rollback": sessão com autocommit desligado que termina sem COMMIT tem a transação desfeita) e solta as travas de sessão (MySQL 8.4, "Locking Functions": "A lock obtained with GET_LOCK() is released explicitly by executing RELEASE_LOCK() or implicitly when your session terminates (either normally or abnormally)."). Uma sessão cujo rollback falhou está em estado desconhecido; fechar é o único caminho que garante o desfazer.

**Decisão D1 (lugar):** par próprio **R5c e G5c, só Foundation, antes do 6a**. Não entra no 6a porque o 6a é só Mid e já constrói em cima de `Executor::transacao` (a preservação do 6b lê o real numa transação nova). O 6a espera o G5c verde, além do G5b. Esta ordem não muda a tabela nem a linha "Ordem" da seção 6 do plano: quem acerta as duas é o main, no próximo commit de plano.

## 2. Contrato (G5c)

- **C1.** Corpo devolve erro: rollback; religa o autocommit; devolve o erro do corpo.
- **C2.** Corpo lança: rollback; religa o autocommit; zera o estado; **repropaga a mesma exceção** (`throw;` dentro de `catch (...)`). Nenhuma exceção é trocada por `std::expected`.
- **C3.** Commit falha: rollback; religa o autocommit; devolve o erro do commit (`sql.transacao`, como hoje).
- **C4.** Rollback falha (em C1, C2 ou C3): **não religa o autocommit; fecha a sessão**. O erro ou a exceção primária sai sem mudança, exceto no caminho C3 com rollback que falha (commit falhou e o rollback também): aí sai `sql.conexao_perdida` (emenda R1 do CISO, abaixo).
- **C5.** Religar o autocommit falha (em qualquer caminho): fecha a sessão. Se o commit tinha dado certo, **devolve sucesso**: o dado já está gravado, e devolver erro levaria o chamador a repetir a gravação. A chamada seguinte recebe `sql.conexao_perdida`; na porta de escrita isso vira `escrita.trava_nao_solta` ("a gravação foi feita, mas a trava do banco não foi solta"), que é a verdade.
- **C6.** Em todo caminho, inclusive C4, C5 e a exceção, `emTransacao` sai `false`.
- **C7.** Sessão fechada: `mysql_close` e o ponteiro anulado no `Executor::Estado` (o destrutor já confere o nulo, `estado.h:24`). Toda entrada do `Executor` (`consultar`, `executar`, `executarDdl`, `transacao`) devolve `sql.conexao_perdida`, com o texto fixo "a conexão com o banco foi fechada", sem tocar o ponteiro; `cifraTlsDaSessao` devolve vazio; as duas da costura em `conexao.cpp` também conferem o nulo. Código de erro novo não entra: reusa-se `sql.conexao_perdida`, que o Mid já trata.
- **C8.** O caminho de limpeza depois da exceção não monta `nl::base::Erro` nem aloca: só chama o conector e confere o retorno, para não lançar dentro do `catch`.
- **C9.** Transação aninhada e falha do `mysql_autocommit(conexao, 0)` seguem como hoje (`sql.transacao_aninhada`; `sql.transacao` sem rodar o corpo).

**Desenho (para o dublê, NF-32):** uma interface privada em `detalhe`, `SessaoDaTransacao`, com `desligarAutocommit()`, `confirmar()`, `desfazer()`, `religarAutocommit()`, todas `bool` e `noexcept` (sinal do conector, não erro devolvido ao chamador), `fechar() noexcept` e `erroDoConector()`, que monta o `sql.transacao` com o `mysql_error` e só é chamada fora do caminho da exceção. A decisão fica numa função pura `conduzirTransacao(SessaoDaTransacao&, bool& emTransacao, const std::function<std::expected<void, nl::base::Erro>()>& corpo)`: o corpo não recebe `Executor`, e o adaptador amarra o `Executor&` num lambda. `transacao.h` e `transacao.cpp` não incluem `<mysql.h>` nem `estado.h`. **No C3, o erro do commit é lido (`erroDoConector()`) antes do rollback**, porque o `mysql_error` é sobrescrito pela chamada seguinte. O adaptador sobre o `MYSQL*` e o `Estado` fica em arquivo próprio. A assinatura de `executarTransacao` passa de `(MYSQL*, bool&, ...)` para `(Executor::Estado&, Executor&, corpo)`, porque precisa anular o ponteiro.

## 3. Ordem fechada

**1. Arquivos que pode tocar:**
- `src/foundation/sql/privado/nl/foundation/sql/transacao.h` (novo: a interface e a declaração de `conduzirTransacao`);
- `src/foundation/sql/transacao.cpp` (só `conduzirTransacao` e os átomos dela);
- `src/foundation/sql/transacao_mysql.cpp` (novo: o adaptador e `executarTransacao`);
- `src/foundation/sql/privado/nl/foundation/sql/estado.h` (assinatura nova; declaração de `fecharSessao`);
- `src/foundation/sql/conexao.cpp` (`fecharSessao` e as guardas de nulo da costura);
- `src/foundation/sql/executor.cpp` (guardas de nulo e a chamada nova);
- `src/foundation/sql/erros.cpp` (só uma função que monte o `sql.conexao_perdida` de sessão fechada, se o executor a separar);
- `src/foundation/sql/CMakeLists.txt` (o `.cpp` novo);
- `tests/unit/foundation/sql/tst_transacao.cpp` (novo) e `tests/unit/foundation/sql/CMakeLists.txt` (bloco novo, no molde do `tst_migracao_trava`, com o `privado` no include);
- `tests/integracao/banco/tst_executor_banco.cpp` e `tests/integracao/banco/CMakeLists.txt` (2 slots no `foreach` do executor; o comentário "27 slots" vira 29);
- no R: `.github/workflows/ci.yml`, só as quatro linhas `slots: 71`, que viram `slots: 73`;
- no G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

**Não pode tocar:** nada em `src/mid`, nenhum outro arquivo de `src/foundation`, nenhum outro teste, o `mutante_copia.sh`, o plano e o `TODO.md`.

**2. Comportamento esperado:** C1 a C9 do item 2.

**3. Teste que prova:**

Unidade, `tst_transacao` (entrada nova de CTest, sem servidor), com um dublê de `SessaoDaTransacao` que registra um diário e falha onde a linha mandar. Cada linha confere o diário inteiro, o código devolvido e `emTransacao == false`.
- Slot `transacaoConduzidaPorCaminho`, 10 linhas, com o diário esperado:
  - `corpo_ok`: `auto:0 corpo commit auto:1`, sucesso;
  - `corpo_ok_religar_falha`: `auto:0 corpo commit auto:1 fechar`, sucesso (C5);
  - `commit_falha`: `auto:0 corpo commit erro rollback auto:1`, `sql.transacao`;
  - `commit_falha_rollback_falha`: `auto:0 corpo commit erro rollback fechar`, `sql.conexao_perdida`, sem `auto:1` (emenda R1 do CISO);
  - `commit_falha_religar_falha`: `auto:0 corpo commit erro rollback auto:1 fechar`, `sql.transacao`;
  - (`erro` é a chamada de `erroDoConector()`; no `desligar_falha` ela também aparece: `auto:0 erro`.)
  - `corpo_erro`: `auto:0 corpo rollback auto:1`, o código do corpo;
  - `corpo_erro_rollback_falha`: `auto:0 corpo rollback fechar`, o código do corpo, sem `auto:1`;
  - `corpo_erro_religar_falha`: `auto:0 corpo rollback auto:1 fechar`, o código do corpo;
  - `desligar_falha`: `auto:0 erro`, `sql.transacao`, sem `corpo`;
  - `aninhada`: entra com `emTransacao == true`, diário vazio, `sql.transacao_aninhada` (e aqui `emTransacao` continua `true`, porque a transação de fora segue).
- Slot `excecaoDoCorpoDesfazERepropaga`, 3 linhas, com o corpo lançando `std::runtime_error("corpo lançou de propósito")`; cada linha confere que sai a mesma exceção (tipo e `what()`), o diário e `emTransacao == false`:
  - `lanca`: `auto:0 corpo rollback auto:1`;
  - `lanca_rollback_falha`: `auto:0 corpo rollback fechar`, sem `auto:1`;
  - `lanca_religar_falha`: `auto:0 corpo rollback auto:1 fechar`.

Integração, no `tst_executor_banco` (rótulo `banco`, 16 pares), molde de `transacaoComFalhaDesfaz` e de `quedaDeConexaoViraErro`:
- `transacaoComExcecaoDesfazERepropaga`: tabela temporária `nl_tx`; o corpo insere 1 e lança; o teste pega a mesma exceção; depois `SELECT COUNT(*) FROM nl_tx` dá `0`, `SELECT @@autocommit` dá `1`, `executarDdl` de outra tabela temporária é aceito e uma segunda `transacao` que insere grava. Vermelho hoje pela primeira asserção: a linha não desfeita é vista pela própria sessão.
- `rollbackFalhoFechaASessao`: o corpo lê o `CONNECTION_ID()`, a sessão de teste dá `KILL` nele, e o corpo lança; o teste pega a mesma exceção; depois uma `transacao` vazia, `consultar("SELECT 1")`, `executar` de um `SELECT 1` e `executarDdl` de uma tabela temporária devolvem `sql.conexao_perdida` (sem a guarda de nulo, as três últimas derrubam o processo), e `costura::sessaoDoConector` devolve nulo. Vermelho hoje pela primeira asserção (`sql.transacao_aninhada`).

Sem mutação nova e sem sabotagem (piso de testes). Prova da costura: `rollbackFalhoFechaASessao` é o único slot que passa por rollback que falha num servidor de verdade.

**R5c:** os testes completos; `transacao.h` completo (arquivo novo; conferido em 01/12/2026 que não existe em `privado`); `conduzirTransacao` em `transacao.cpp` como esboço que devolve `sql.nao_implementado` (código que a Foundation já usou nos esboços da NL-3.1a, `src/foundation/sql/CMakeLists.txt:5`) com o texto fixo "não implementado", sem chamar a sessão; a `executarTransacao` de hoje vai **verbatim** para `transacao_mysql.cpp`, sem mudar o corpo dela; os blocos de CMake; `slots: 73`. **Esperado no CI do R5c:** as 13 linhas da unidade vermelhas pela primeira asserção; os 2 slots novos vermelhos nos 16 pares; os portões de contagem (funções e `piso_suite`) vermelhos. Linha que nascer verde: liste-a; a prova de vermelho dela vai ao líder, como o item (u) da seção 11.

**G5c:** o código de C1 a C9; `executarTransacao` passa a chamar `conduzirTransacao` pelo adaptador; os pisos no fim, pela regra do item 7 da ordem do passo 5, ESTIMADO: `tst_transacao` é 1 entrada nova com 13 linhas, então +15 por distro; nativo 2470 para 2485 nas quatro distros; Flatpak 2188 para 2203 (a pasta só guarda os `naoCompila` com `NL_FLATPAK_BUILD`); `flatpak/piso_suite.txt` de 508 para 509. Conta por script na pasta do G; se o run divergir, o main manda corrigir pelo medido.

**4. Critério de pronto:** CI do G5c verde, com as 13 linhas e os 2 slots verdes nos 16 pares e os 4 slots de transação que já existiam verdes; revisão do Narciso com APROVA no SHA do G; `transacao.cpp` sem `mysql_` (só a interface) e sem nenhuma chamada de religar depois de rollback que falhou.

**Portão `tools/portoes/sql_seguro.py`:** lê `conexao.cpp` (S6: `mysql_real_connect` uma vez só, lá) e proíbe `mysql_query` e afins em `src/`. `mysql_close`, `mysql_commit`, `mysql_rollback` e `mysql_autocommit` não estão na lista; o portão tem de seguir verde no R e no G, sem mudar o portão.

**5. Proibições:** sem git que escreva (`add`, `commit`, `stash`, `checkout`, `restore`, `reset`, `clean`); sem código de erro novo (o `sql.nao_implementado` do esboço do R5c já existiu e some no G5c); sem tocar o Mid; sem `catch` que engula a exceção; sem `pkill -f`; nada pesado fora de `~/.claude/bin/pesado`; sem instalar nada (NF-05); sem mutação nem sabotagem.

**6. Relatório em até 5 linhas:** o que entrou, os SHAs se o main commitar, a contagem do script, as linhas que nasceram verdes e o que ficou NÃO MEDIDO.

## 4. Gêmeas (L-17), lidas só, sem mudar nada aqui

- **Na própria função:** as três do item 1 (rollback e religar ignorados, commit falho sem rollback). Entram neste par.
- **Foundation, sem defeito:** `detalhe::TravaDaBase` (`trava_da_base.h:33-57`) é RAII e solta no destrutor; o migrador a usa (`migracao_aplicacao.cpp:116`). O `Preparado` fecha o `MYSQL_STMT` no destrutor (`preparado.cpp:51-56`). O único outro uso de `Executor::transacao` na Foundation, `copia_restauracao_banco.cpp:97`, fica certo com este par, sem mudança. Fora do assunto (memória, não estado da sessão): `mysql_free_result` manual em `leitura.cpp`. Alcance da busca: todo `std::function` de `src/foundation` (`.cpp` e `.h`); além do executor, só o `PassoFn` do gzip, sem estado de sessão.
- **Mid, mesma classe de defeito (trava tomada à mão em volta de código que pode lançar):** em `src/mid/persistencia/copia_seguranca.cpp`, `Restauracao::executar` (345-355, `travar` e `destravar` da trava do restauro), `gerarCopia` (575-587, trava da base em volta de `leituraConsistente`) e `restaurar` (612-617, trava da base em volta da restauração). Uma exceção lá deixa a trava presa na sessão, e a porta de escrita passa a recusar com `escrita.ocupada` até a conexão fechar. **Destino: o 6a**, que é só Mid e já mexe no contrato das travas (itens p e q da seção 11, NL-I.438): a mesma guarda RAII de `escrita_no_banco.cpp`, com uma linha de teste com corpo que lança em cada uma das três.

## 5. Ressalvas do CISO (01/12/2026)

Emendas do CISO (Narciso) que o main aceitou e que valem acima do texto da ordem, nos pontos citados:

- **R1.** No caminho em que o commit falha e o rollback também falha (a sessão fecha), devolver `sql.conexao_perdida`, não `sql.transacao`. Muda o C4 (linha 33) e a linha `commit_falha_rollback_falha` (linha 69). A frase "conexão perdida depois da transação = estado desconhecido, conferir antes de repetir" fica para o 6a; `escrita_no_banco.h` não muda neste par.
- **R2.** No C3, nada aloca entre o fim do corpo e a limpeza: o `mysql_error` é copiado para um buffer fixo `noexcept` antes do rollback, e o `nl::base::Erro` é montado só depois da limpeza (ou todo o pós-corpo fica sob o mesmo `catch (...)` de limpeza). Vale para o G.
- **R3.** No slot `rollbackFalhoFechaASessao`, duas asserções a mais: `costura::reexecutarPreparadoSemVinculo` e `cifraTlsDaSessao` com a sessão fechada devolvem erro (C7), não chegam ao ponteiro nulo.

Consequência de contagem: as linhas da unidade e os slots de integração não mudam de número por causa de R1 a R3; só as asserções de `rollbackFalhoFechaASessao` crescem (R3).
