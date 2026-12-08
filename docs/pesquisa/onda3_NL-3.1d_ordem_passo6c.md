<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 6c da NL-3.1d, pré-troca, troca, pós-troca e eventos

Caetano (CTO), 08/12/2026, em modo autônomo do líder. Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, topo `5fa4c26` (G6b2 `018c307` commitado, host verde; CI do R6b2 e do G6b2 em curso). Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 1, passos 11 a 14; seção 2, P5 a P7; DA-3.1d.6, .7, .15, .17 e .18; 4.3, D5 a D7 e D15; linha 6c da tabela da seção 6; seção 11, itens r e w). Modelo de forma: as ordens do 6a e do 6b (`onda3_NL-3.1d_ordem_passo6a.md` e `_passo6b.md`), com todas as emendas.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte, instância nova a cada parte. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas dez partes (a troca e o DDL do banco real são o ponto mais sensível da fatia); `tech-lead` no 6c1, no 6c1b e no 6c3 (frentes novas e a orquestração da troca); `qa-engineer` no 6c2, no 6c2b e no 6c4 (a 6c1b e a 6c2b seguem a frente da parte de que saem, escolha do main nesta ordem); na 6c4b, `tech-lead` e `security-engineer` (decisão do CTO de 08/12/2026). Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md, AUDITORIAS.md). O main inclui esse caminho no prompt de cada executor e revisor.

**O passo sai em dez partes, em série, cada uma com R e G próprios** (decisão 1 da seção 11; a 6c1b, a 6c2b, a 6c3b, a 6c3c, a 6c3d e a 6c4b entram por decisão do CTO de 08/12/2026, seções 2.5, 3.5, 4.7, 4.8, 4.9 e 5.5):

| Parte | Camada | Assunto |
|---|---|---|
| 6c1 | Mid | os literais da troca no catálogo do produto (RENAME do par, DROP do anterior, páginas do anterior), a validação deles no passo 0, a busca do literal do par antes da cópia (5c), o lugar da troca levado ao plano e a lista fechada `ehDdlDoReal` |
| 6c1b | Mid | a validação dos literais das páginas do anterior (cinco casos novos em `catalogoDoProdutoValidadoAntesDeTudo`) e a fronteira de identificador em `paginaConfere` (átomo `fronteiraDoIdentificador`); já feita |
| 6c2 | Mid | passo 11, a pré-troca: arquivo e SHA-256, posse das duas travas, marca relida, banco e versão do real, e a gravação dos dados da troca na marca (emenda (f) do G4a e ressalva 13 do CISO) |
| 6c2b | Mid | ajustes da pré-troca: a linha `versao_maior`, a divisão de `conferirRealComoNoPasso2` em `conferirBancoDoReal` e `conferirVersaoDoReal`, a marca sem linha ou sem coluna como `migracao.marca_divergente`, e o banco do passo 2 por parâmetro como `DadosDoPasso2` |
| 6c3 | Mid | passos 12 a 14: o RENAME literal, a conferência de que a troca aconteceu, a conferência pós-troca (P7 do líder), o resultado na marca do anterior, o descarte vazio e o fim `Migrado`; o `migracao.nao_implementado` some |
| 6c3b | Mid | leitura pós-troca só do anterior desta troca (o `nl_ant_` guardado não é relido depois de P6); a sessão `notalivre_restauro2` na falsa e `NL_MARIADB_INCLUDE_DIR` no `tst_sql_validacao`; já feita |
| 6c3c | Mid | átomo `gravacaoDoResultadoConfere` (a marca do anterior só é relida quando nenhuma linha foi afetada), descarte do temporário que falha depois da pós-troca sem derrubar o desfecho, e o comentário de `restaurarEsperaNaExcecao` |
| 6c3d | Mid | o desfecho da 6c3c (b) só vale quando o descarte falha e a trava do restauro (`RestauroDoTemporario`) foi solta; se a soltura também falha, sai o erro da soltura e o desfecho cai |
| 6c4 | Mid | os eventos de log da migração (DA-3.1d.15), pela allowlist da ADR-0005 |
| 6c4b | Mid | o log não lança (`RelogioDaMigracao::agoraMs()` e os adaptadores `noexcept`, `try/catch` no `RegistroEmLog`) e o código do evento passa por `codigoParaOLog` antes do log (decisão do CTO de 08/12/2026, seção 5.5) |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e verde no host; o 6c1 espera o CI verde do G6b2.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita.

---

## 0. Leia antes, e pare se a ordem divergir do código

**No plano, leia inteiras:** seção 1 (passos 8 a 14 e o parágrafo final), seção 2 (P5 a P8), 3.3, 4.1 (linhas da troca e da limpeza), 4.3 (D5, D6, D7 e D15), DA-3.1d.6, .7, .9, .11, .15, .17 e .18, a linha 6c da seção 6, a seção 11, itens (r) e (w), e o parágrafo "Ordem de serviço de cada executor".

**Nas ordens do 6a e do 6b:** 6a seções 3.2 (T3 e T4), 9, 11 e 13; 6b seções 3.2 a 3.4 e 10; as emendas inteiras (cada linha do R alcança o caso que nomeia; G não muda teste; pisos só no G; a primeira asserção é o caso).

**No código, por parte:**
- 6c1: `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp` inteiros; `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h:91-160` (`LugarAnterior`, `BancoDeTrabalho`, `NomesDoTrabalho`, `LiteralDaTroca`, `LiteraisDoAnterior`, `literalDaTroca`, `conferirLiteraisDaTroca`) e `src/foundation/sql/copia_troca.cpp` (o formato dos pedaços); `tests/unit/foundation/sql/tst_copia_catalogo.cpp` (as linhas que passam do `literalDaTrocaDoParCobreAsDuasVersoes`, modelo do texto dos literais); `src/mid/persistencia/adaptadores_copia.h` e `operacoes_copia_temporario.cpp:95-140` (`ehDdlDoTemporario`); `src/mid/persistencia/migracao_banco.cpp` (`conferirLugares`, `planoDaMigracao`, `passosDeEstado`); `preservacao_do_temporario.h` (`PlanoDaMigracao`); `estado_migracao.h` (`lugarDaProximaTroca`); `tests/unit/mid/persistencia/falsa_copia.h` (`entradaItens`, `entradaMigracao`, `entradaNovos`, `catalogoDeTeste`); `tst_migracao_banco.cpp` (`catalogoDoProdutoValidadoAntesDeTudo` e os 15 lugares com `mid::OperacoesDaMigracao{`); `tst_adaptadores_copia.cpp` (`segundoNomeNasGuardasDoReservado` do `tst_prova_restauracao` é o modelo da resposta juntada numa `QCOMPARE` só).
- 6c1b: `src/mid/persistencia/catalogo_copia_produto.cpp` (`fronteiraDoIdentificador` e `paginaConfere`).
- 6c2: `src/mid/include/nl/mid/persistencia/copia_seguranca.h` (as frentes e o teto de cinco métodos, DA-3.1c.36); `src/mid/persistencia/copia_seguranca.cpp:110-160` (`abrirPassagem`, a âncora M12) e `:395-410` (o valor da marca, local hoje); `restauracao.h` (`BancoDeTrabalho`); `banco_temporario.h` e `.cpp` (`ddlTabelaDaMarca`, as colunas da troca, `consultaGravarMarca`); `operacoes_copia_temporario.cpp` (`SessaoSqlDeEscrita`); `operacoes_copia_banco.cpp` (`ConexaoSqlDoApp`); `src/foundation/sql/include/nl/foundation/sql/copia_banco.h:75-90` (`posseDaTravaDaBase`, `posseDaTravaNomeada`); `src/mid/persistencia/arquivo_copia.cpp:55-65` (`copia.ausente`); `tools/mutacao/mutante_copia.sh:75-140`.
- 6c3: `preservacao_do_temporario.cpp` inteiro (os átomos do 6b2, que esta parte generaliza); `copia_seguranca.cpp:255-300` e `:680-720` (`descartarNosso`, `comBancoDeTrabalho`); `banco_temporario.cpp:160-300` (`dropsDoResto`, `apagarTabelasConferido`); `entrada_do_estado.cpp:80-90` (o `resultado_pos_troca` lido: 1 é `Aprovada`, outro inteiro é `Retido`); `estado_migracao.h` (`MarcaDoAnterior`, `SituacaoDoLugar`); `retencao.h` (`ResultadoPosTroca`).
- 6c4: `src/foundation/log/include/nl/foundation/log/log.h` e `redacao.h`; `src/foundation/log/redacao.cpp:73-100` (nomes e radicais proibidos); `src/mid/cofre/adaptador_credencial.cpp` (modelo de uso do `Log` no Mid); `src/mid/sefin/cliente/allowlist_log_sefin.cpp` (modelo de allowlist); `docs/adr/0005-logs-sem-pii.md`, seções 1 e 3.

**Lição (a) dos passos 1 a 6b.** Se algo desta ordem contradiz o plano ou o código (nome, assinatura, número de linha, arquivo), **pare antes de escrever** e devolva a divergência ao main, com arquivo e linha. **Lição do 6a3, do 6a4 e do 6b:** antes de escrever cada linha do R, confira contra o código do G anterior que o cenário da linha chega ao caso que o nome dela diz; linha que não chega volta ao CTO antes do push.

**Leis que disparam:** NF-02 (Mid em `src/mid/persistencia` e no cabeçalho público do Mid; nenhum diretório novo; cabeçalho público não inclui privado), NF-03, NF-04, NF-07, NF-09, NF-10, NF-17 (a troca e a pós-troca são schema e apagar dado no banco do usuário; não há instalação com dado real, então o rito da L-70 não roda, plano 3.1 e Fase 0), NF-18, NF-19 (as conferências comparam valores sem converter dinheiro, pela regra `mesmoValor` da Foundation), NF-25, NF-32, NF-33, NF-34 (c). L-17, L-27 (só pela P5), L-35, L-36, L-45, L-53 (nenhum arquivo apagado nesta fatia de código).

**Não disparam, conferidas:** NF-05 (nada a baixar); NF-06, NF-29, NF-30 (nenhum certificado, senha ou segredo); NF-12 (nenhum mutante novo nesta ordem; D5, D6, D7 e D15 só ganham registro de linha para o 12b, seção 6).

---

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

**Pesquisa web, uma busca, 08/12/2026:** o manual do MySQL, "Metadata Locking" (versões 8.4 e 9.x): o servidor não deixa uma sessão fazer DDL numa tabela usada por uma transação ainda aberta em outra sessão, e segura o metadata lock até o fim da transação; o RENAME TABLE toma os locks em ordem de nome e espera. FATO pela documentação. Consequência: se uma sessão de leitura do temporário, a sessão de escrita da marca ou a transação de leitura do real estiver aberta quando o RENAME rodar, o RENAME espera, e com o `lock_wait_timeout` padrão (não lido nesta busca, NÃO MEDIDO) o app parece travado. A falsa não tem metadata lock e esconderia isso: decisão 6. Fontes: <https://dev.mysql.com/doc/refman/8.4/en/metadata-locking.html>, <https://dev.mysql.com/doc/refman/9.5/en/metadata-locking.html>. O MariaDB não foi lido; o 8a mede nas duas famílias.

**Leituras de código, FATO por leitura no `5fa4c26`:**
- **O catálogo do produto não tem os literais da troca.** `CatalogoDeCopia` (`catalogo_copia_produto.h`) não tem campo para `LiteralDaTroca` nem para `LiteraisDoAnterior`; a Foundation já tem `literalDaTroca` e `conferirLiteraisDaTroca` (`copia_catalogo.h:145-160`, passo 1), sem chamador no Mid. Decisão 2.
- **Não há literal de leitura das tabelas `nl_ant_`.** `EntradaCatalogo` tem `primeiraPagina` e `proximaPagina` só da tabela em uso; a conferência pós-troca (DA-3.1d.18) lê `nl_ant_<t>` e `nl_ant2_<t>`, e nenhum SQL pode ser montado em execução (NF-34 (c)). Decisão 3.
- **O lugar da troca se perde.** `conferirLugares` (`migracao_banco.cpp`) calcula `lugarDaProximaTroca` e devolve `Passo<void>`, descartando o lugar. Decisão 4.
- **O valor da marca não fica na memória.** É um local em `copia_seguranca.cpp:402`; `BancoDeTrabalho` (`restauracao.h`) não o guarda, e a pré-troca precisa dele (M-2). Decisão 7.
- **`ConexaoDoBancoReal` está no teto de cinco métodos** (DA-3.1c.36), e `DdlDoTemporario::executarDdl` só aceita a lista do temporário (`operacoes_copia_temporario.cpp:237`). A posse, a gravação da troca e o RENAME pedem frentes novas (plano 11 r; ordem do passo 5, decisão 7). Decisão 5.
- **O descarte de um temporário vazio e sem marca passa:** `dropsDoResto` devolve a lista vazia, nenhum DROP roda, a releitura acha o banco vazio, e `descartarNosso` solta a `nl_restauro` (`banco_temporario.cpp:166-195` e `:252-266`; `copia_seguranca.cpp:260-272`). Depois do RENAME o temporário fica assim: o passo 14 não precisa de código novo.
- **A emenda (f) do G4a** (citada na seção 11 da ordem do 6a e não escrita em documento do repositório; texto achado no registro da sessão do passo 4): "no 4b, nome_da_copia guarda só o nome do arquivo e o instante vem de UTC_TIMESTAMP() no próprio comando literal; teste que prove os dois". A decisão do passo 4 a mandou ao 6c. Entra na 6c2 (seção 3).
- **Onze linhas de hoje terminam em `migracao.nao_implementado`** (`tst_migracao_banco.cpp:569`, `:579`, `:882` com 2 linhas, `:929` com 2 linhas, `:1027`, `:1077` com 3 linhas, `:1192`). O 6c3 troca o esperado delas (seção 4.4).
- **Laços de leitura paginada:** a 6c3 junta os laços gêmeos do 6b2 (`lerTodaOrigem` e `lerTodaTemp`) num só e passa a pós-troca pelos mesmos átomos; nenhum laço novo de paginação nasce (NL-I.443, seção 9).

---

## 2. Parte 6c1 (Mid): os literais da troca, a validação e a lista do real

### 2.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp`.
- `src/mid/persistencia/adaptadores_copia.h` e `src/mid/persistencia/operacoes_copia_temporario.cpp` (só `ehDdlDoReal`).
- `src/mid/persistencia/migracao_banco.cpp` (só `conferirLugares`, `planoDaMigracao` e a chamada dos dois em `passosDeEstado`).
- `src/mid/persistencia/preservacao_do_temporario.h` (só os campos novos de `PlanoDaMigracao`).
- Testes: `tests/unit/mid/persistencia/falsa_copia.h`, `tst_migracao_banco.cpp`, `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt` (os `foreach`).
- No G, e só no G: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

**Não pode tocar:** `src/foundation/**` (a Foundation do passo 1 já tem o que esta parte chama), `copia_seguranca.cpp`, `restauracao.h`, `banco_temporario.*`, `conferencia_ao_vivo.*`, `operacoes_copia_banco.cpp`, `tools/mutacao/**`, `.github/**`, `tst_copia_banco.cpp` e a lista proibida do plano.

### 2.2 Contrato

- **C1, campos, só em `CatalogoDeCopia` e por último** (nenhum campo novo em `EntradaDeCopia`: `Consulta` e `Ddl` não têm construtor padrão, e um membro novo na entrada quebraria todo agregado `EntradaDeCopia{...}` de hoje, inclusive os de `tst_copia_banco.cpp`, que o host não compila): `std::vector<nl::foundation::sql::LiteralDaTroca> trocas;`, `std::vector<nl::foundation::sql::LiteraisDoAnterior> dropsDoAnterior;` e `std::vector<PaginasDoAnterior> paginasDoAnterior;`, com `struct PaginasDoAnterior { QByteArrayView tabela; nl::foundation::sql::LugarAnterior lugar; QByteArrayView tabelaNoAnterior; nl::foundation::sql::Consulta primeiraPagina; nl::foundation::sql::Consulta proximaPagina; };`. Comentário de cada campo cita "NL-3.1d, 6c1" e a DA-3.1d.7.
- **C2, átomos (NF-32), em `catalogo_copia_produto`:**
  - `[[nodiscard]] Resultado<void> conferirLiteraisDoAnterior(const CatalogoDeCopia& produto);`: para cada nome de `uniaoDasTabelas(produto)` e cada lugar, existe exatamente um registro em `paginasDoAnterior`; nele, `tabelaNoAnterior` é exatamente o prefixo do lugar (`NL_PREFIXO_DO_ANTERIOR` ou `NL_PREFIXO_DO_ANTERIOR2`) seguido do nome; e cada uma das duas consultas é exatamente a da entrada (`primeiraPagina`, `proximaPagina`) com a única ocorrência de `" FROM " + tabela` trocada por `" FROM " + prefixo + tabela`. Registro a mais, a menos, de nome fora da união, mais de uma ocorrência, nenhuma, ou qualquer outra diferença: `copia.catalogo_invalido` (o erro de `detalhe::catalogoInvalido()`, como o `conferirLiteraisDoDescarte` já faz). Compara texto, não monta SQL.
  - `validarCatalogoDoProduto` passa a chamar, depois do que já chama e nesta ordem: `sql::conferirLiteraisDaTroca(entradasDoCatalogo(produto), produto.trocas, produto.dropsDoAnterior, nomes)`, com `nomes = NomesDoTrabalho{NL_NOME_DO_TEMPORARIO, NL_NOME_DO_TEMPORARIO2, NL_TABELA_DA_MARCA}` (as macros de `banco_temporario.h`, que o `.cpp` inclui), e `conferirLiteraisDoAnterior(produto.tabelas)`. Erros como vieram.
  - `catalogoDoProduto` preenche `paginasDoAnterior` da `nl_migracao` com os registros dos dois lugares; `trocas` e `dropsDoAnterior` ficam vazios enquanto o produto tiver uma migração só (sem par k menor que N). Se o produto já tiver par declarado, o executor para e devolve ao CTO.
  - `catalogoDeCopiaDaVersao` copia `trocas`, `dropsDoAnterior` e `paginasDoAnterior` do produto para o catálogo da versão, inteiros e sem filtro por versão (a 6c3 lê as páginas do anterior pelo catálogo k e pelo produto).
- **C3, `ehDdlDoReal`** em `adaptadores_copia.h` (declaração) e `operacoes_copia_temporario.cpp` (corpo, ao lado do `ehDdlDoTemporario`): `[[nodiscard]] bool ehDdlDoReal(const nl::foundation::sql::Ddl& ddl, const CatalogoDeCopia& produto);`. Verdadeiro só se o texto do DDL é exatamente o `renomear` de uma entrada de `produto.trocas` ou um dos `apagar` de uma entrada de `produto.dropsDoAnterior`. Comparação de texto inteiro, sem prefixo, sem caixa diferente, sem espaço a mais (DA-3.1d.7; mutante D15).
- **C4, o lugar da troca.** `conferirLugares` passa a devolver `Passo<sql::LugarAnterior>` (o valor de `lugarDaProximaTroca`, como hoje, só que sem descartar). `passosDeEstado` o leva a `planoDaMigracao`.
- **C5, o literal do par antes da cópia (5c).** `planoDaMigracao(produto, versaoK, catalogoK, lugar)`: depois do plano de preservação, busca `sql::literalDaTroca(produto.trocas, par, lugar, BancoDeTrabalho::Primeiro)` e o mesmo com `Segundo`; erro como veio (`copia.par_fora_do_catalogo`), antes de qualquer `ponto:P1`, arquivo ou DDL. `PlanoDaMigracao` ganha, por último, `sql::LugarAnterior lugar = sql::LugarAnterior::Primeiro;`, `std::optional<sql::Ddl> renomearNoPrimeiro;` e `std::optional<sql::Ddl> renomearNoSegundo;` (opcionais porque `Ddl` não tem construtor padrão, e a construção de hoje do `PlanoDaMigracao` tem de seguir compilando no R).
- **Regras:** nenhum DDL roda nesta parte; o fluxo de hoje não muda de passo, só recusa mais cedo um catálogo sem o literal do par.

### 2.3 Testes

**Mudança de teste autorizada no R6c1 (não muda caso nem esperado de nenhuma linha):**
- **Ajudante `operacoesDe(Mundo&)`** em `tst_migracao_banco.cpp`, que devolve o `mid::OperacoesDaMigracao`; os 15 lugares que escrevem `mid::OperacoesDaMigracao{mundo.ops, ...}` passam a chamá-lo. Assim as partes seguintes, que acrescentam frentes, mudam só o ajudante. Se o agregado de referências não puder sair por valor de uma função, o ajudante vira uma macro local ou uma `struct` com as referências; o executor escolhe e declara.
- **Fixtures dos literais** em `falsa_copia.h`: ajudantes estáticos de `PaginasDoAnterior` para `t_itens`, `nl_migracao` e `t_novos` nos dois lugares; `catalogoDeTeste()` ganha o conjunto S12 (abaixo) e as páginas do anterior das suas tabelas. Lição desta noite: **fixture que muda o catálogo muda todas as listas derivadas juntas** (`tabelas`, `tabelasDoDescarte`, `trocas`, `dropsDoAnterior` e `paginasDoAnterior`).
- **Conjuntos de literais estáticos** (o `Ddl::de` só aceita literal; nenhum texto montado no teste), cada um com os 4 `RENAME TABLE` do par (dois lugares vezes dois bancos de trabalho) e os 2 registros de `DROP TABLE` da versão k (um por lugar), no formato que o `conferirLiteraisDaTroca` aceita (copiar das linhas que passam no `tst_copia_catalogo.cpp`):
  - **S12:** par (1, 2), cat(1) e cat(2) com `t_itens` e `nl_migracao`. Usado pelo `catalogoDeTeste()`.
  - **S12n:** par (1, 2), cat(2) com `t_novos` a mais.
  - **S23:** par (2, 3), cat(2) e cat(3) com `t_itens` e `nl_migracao`.
  - **S23n:** par (2, 3), cat(3) com `t_novos` a mais.
  - Ajudante `comTrocas(CatalogoDeCopia&, ConjuntoDeTroca)` que troca juntos `trocas`, `dropsDoAnterior` e `paginasDoAnterior` (as do `t_novos` entram com S12n e S23n), e o conjunto vazio S0 (sem par).
  - **Os conjuntos entram já no R6c1, só como fixture, em toda linha que chega ao passo 0 com outro catálogo** (sem isso o G6c1 recusa essas linhas no passo 0 ou no 5c, a falha do R6b1b e do R6b1d). Conferido em `tst_migracao_banco.cpp` por `grep -n "migracoes.push_back\|versaoInicial = "`:

    | Linha | Conjunto |
    |---|---|
    | `estadoDeAntesDecideAntesDaCopia` `um_lugar_ocupado_segue` e `um_lugar_ocupado_nao_le_o_agora` (k 2, N 3, `:597-608`) | S23 |
    | `geracaoUsaOCatalogoDoNDoBanco` `k1_de_n2` (`t_novos` em 2) | S12n |
    | `geracaoUsaOCatalogoDoNDoBanco` `k2_de_n3` (`t_novos` em 3) | S23n |
    | `anteriorConhecidoForaDaCopia` `primeiro_lugar` e `segundo_lugar` (k 2, N 3) | S23 |
    | `migracaoPreservaIdDeLinha` `tabela_nova_vazia`; `preservacaoDivergenteNaoTroca` `tabela_nova_com_linha`; `estruturaDeNConferida` `tabela_de_n_ausente` (`t_novos` em 2) | S12n |
    | `falhaEmCadaPassoDeixaOOriginal` `catalogo_k` (todas as tabelas a partir de 2: cat(1) vazio). S0: sem par declarado, a conferência dos literais passa, e o `copia.versao_fora_do_catalogo` esperado vem de `catalogoDeCopiaDaVersao` (`migracao_banco.cpp:421`); com S12, a conferência recusaria antes, com `copia.catalogo_invalido` | S0 |
    | as do `catalogoComNotaEmN()` e do `catalogoComTipoTrocado()` (mesmos nomes em 1 e 2) | S12, que já vem do `catalogoDeTeste()` |

    Linha com outro catálogo que não esteja nesta tabela volta ao CTO antes do push. As linhas que só chegam ao passo 0 e recusam antes (`faixas_sobrepostas`, `chave_estrangeira`, coluna cifrada) seguem com o S12, porque a validação de hoje recusa antes da dos literais.

Regra das fixtures (lição do R6b1d): linha que acrescenta ou tira tabela de um catálogo que vai direto a `restaurar` ou a `comBancoDeTrabalho` muda `tabelasDoDescarte` junto; o `comTrocas` muda `trocas`, `dropsDoAnterior` e `paginasDoAnterior` juntos. Ao criar o S12 no `catalogoDeTeste()` (`falsa_copia.h:286-292`), `tabelasDoDescarte` continua igual a `tabelas`, depois de todas as tabelas postas.

- **Antes do push do R6c1:** o executor confere os quatro conjuntos com a função que já existe, `sql::conferirLiteraisDaTroca`, num programa de rascunho fora do repositório (na pasta do R), e cita a saída no relatório. Conjunto que a Foundation recusa volta corrigido antes do push.

**Unidade, `tst_adaptadores_copia`, slot novo `ehDdlDoRealAceitaSoOsLiterais` (sem linhas; entrada nova de CTest).** Catálogo `catalogoDeTeste()` (S12). **Primeira asserção, única `QCOMPARE`** sobre as respostas juntadas por espaço, na ordem: o `RENAME` de S12 no lugar 1 e banco 1; o `DROP TABLE nl_ant_t_itens` de S12; o `DROP TABLE nl_ant_marca` de S12; `DROP TABLE t_itens`; `DROP DATABASE notalivre_produto`; um `RENAME` com tabela fora do catálogo (`RENAME TABLE t_outra TO nl_ant_t_outra, notalivre_restauro.t_outra TO t_outra, notalivre_restauro.nl_restauro_marca TO nl_ant_marca`; o de S23 tem o mesmo texto do de S12 e a comparação só de texto o aceitaria, decisão do CTO no R6c1); o `RENAME` de S12 com um espaço a mais no fim; `DROP TABLE notalivre_restauro.t_itens` (literal do temporário). Esperado: `sim sim sim nao nao nao nao nao`. A resposta juntada numa `QCOMPARE` só é a decisão desta ordem para lista de veredictos misturados: qualquer esboço constante deixa a linha vermelha (precedente `eh_nome_reservado`).

**Unidade, `tst_migracao_banco`, slot existente `catalogoDoProdutoValidadoAntesDeTudo`, +3 linhas:**

| Linha | Cenário | Esperado |
|---|---|---|
| `troca_com_literal_errado` | S12, com o `RENAME` do lugar 1 e banco 1 trocado por outro que tem os pedaços fora de ordem | `copia.catalogo_invalido`; diário vazio |
| `anterior_com_pagina_errada` | `catalogoDeTeste()`, com o registro de `paginasDoAnterior` da `t_itens` no primeiro lugar lendo `FROM nl_ant_nl_migracao` | `copia.catalogo_invalido`; diário vazio |
| `drop_do_anterior_sem_prefixo` | S12, com um `DROP TABLE t_itens` no lugar do `DROP TABLE nl_ant_t_itens` | `copia.catalogo_invalido`; diário vazio |

Vermelhas no R pela primeira asserção: o mundo padrão está em k igual a N, e o fluxo de hoje devolve `nada`.

**Unidade, `tst_migracao_banco`, slot novo `trocaSemLiteralDoParRecusaAntesDaCopia` (sem linhas).** `realEmK1`; o catálogo com `trocas` e `dropsDoAnterior` vazios (sem par declarado, a validação passa). **Primeira asserção:** `copia.par_fora_do_catalogo`; depois, nenhum `ponto:P1`, nenhum `arquivo:novo`, nenhum `ddl:`, travas soltas. Vermelha no R: o fluxo vai até `migracao.nao_implementado`.

### 2.4 R6c1 e G6c1

- **R6c1:** os 2 slots novos e as 3 linhas; o ajudante `operacoesDe`; as fixtures e os 4 conjuntos; os campos de C1 declarados; `conferirLiteraisDoAnterior` como esboço que devolve sucesso; `ehDdlDoReal` como esboço que devolve `false`; `validarCatalogoDoProduto`, `catalogoDoProduto`, `catalogoDeCopiaDaVersao`, `conferirLugares` e `planoDaMigracao` sem mudança. Esperado: **5 linhas vermelhas pela primeira asserção** (1 + 3 + 1); 4 funções `initTestCase`/`cleanupTestCase` novas verdes; tudo o que existe hoje verde (a troca dos 15 lugares pelo ajudante não muda nada).
- **Linhas que nascem verdes:** nenhuma prevista. Se alguma nascer verde, vai listada antes do push, com o valor errado que a mata, para a sabotagem da P5 numa branch descartável nunca mergeada.
- **Conferência dos esboços:** arquivo:linha de cada esboço no relatório; o main confere no blob antes do push (NF-09).
- **G6c1:** C1 a C5; tudo verde; as âncoras do `mutante_copia.sh` conferidas por script (cada `ANTIGOS[i]` exatamente 1 vez; esta parte não toca arquivo mutado por ele).

### 2.5 Parte 6c1b (Mid): registro da ampliação do catálogo (já feita)

Decisão 1 do CTO (08/12/2026). A 6c1b tem R e G feitos e verdes no host; esta seção só registra o que ela acrescentou ao que a 6c1 deixou:
- **Cinco linhas novas em `catalogoDoProdutoValidadoAntesDeTudo`** (`tst_migracao_banco.cpp`), uma por caso de páginas do anterior recusado: `anterior_com_registro_a_mais`, `anterior_com_registro_a_menos`, `anterior_com_nome_fora_da_uniao`, `anterior_com_registro_duplicado` e `anterior_com_tabela_de_mesmo_prefixo`. Cada uma espera `copia.catalogo_invalido`, o erro de C2.
- **Fronteira de identificador em `paginaConfere`**, no átomo `fronteiraDoIdentificador`: a página do anterior só confere quando o nome da tabela termina onde o `FROM` manda; prefixo que casa dentro de outro identificador não passa. Átomo puro, coberto pelas linhas acima; não cria entrada de teste.
- **Pisos:** 2664 nativo, 2382 Flatpak, 534 `piso_suite` (seção 8).
- Arquivos: os da 6c1 (seção 2.1).

---

## 3. Parte 6c2 (Mid): a pré-troca (passo 11)

### 3.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (as duas frentes novas e os campos novos de `OperacoesDaMigracao`).
- `src/mid/persistencia/pre_troca.h` e `pre_troca.cpp` (novos, privados do Mid) e `src/mid/persistencia/CMakeLists.txt` (o `.cpp` novo).
- `src/mid/persistencia/migracao_banco.cpp` (só o encadeamento em `corpoDoTemporario`).
- `src/mid/persistencia/restauracao.h` e `copia_seguranca.cpp` (só o valor da marca no `BancoDeTrabalho` e a extração de `conferirCopiaNaPasta`; decisão 7).
- `src/mid/persistencia/banco_temporario.h` e `.cpp` (os dois literais novos da marca).
- `src/mid/persistencia/adaptadores_copia.h`, `operacoes_copia_temporario.cpp` (o adaptador real da `TrocaNoTemporario`) e `operacoes_copia_banco.cpp` (o adaptador real da `PosseDasTravas`).
- `tools/mutacao/mutante_copia.sh`, só se uma âncora mudar de texto ou de contagem (plano 5.4).
- Testes: `falsa_copia.h`, `tst_migracao_banco.cpp`, `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`.
- No G, e só no G: os dois arquivos de piso.

### 3.2 Contrato

**Frentes novas (DA-3.1c.36: no máximo cinco métodos cada), em `migracao_banco.h`:**
- `class PosseDasTravas { virtual Resultado<bool> possuiABase() = 0; virtual Resultado<bool> possuiORestauro() = 0; };` Decisão do plano 11 (r): a posse sai por frente própria, com um método por trava, sem `enum` nem `switch` (nenhum valor desconhecido cai calado na trava errada).
- `class TrocaNoTemporario { virtual Resultado<QByteArray> lerValorDaMarca(BancoReservado banco) = 0; virtual Resultado<void> gravarDadosDaTroca(BancoReservado banco, const QByteArray& valorDaMarca, const DadosDaTroca& dados) = 0; };` com `struct DadosDaTroca { QByteArray dona; int versaoAnterior = 0; int versaoNova = 0; std::optional<NomeDaCopia> copia; };` (`NomeDaCopia` não tem construtor padrão, `arquivo_copia.h:35-40`; a pré-troca sempre o preenche, e vazio na falsa ou no adaptador é `migracao.marca_divergente`).
- `OperacoesDaMigracao` ganha, por último, `PosseDasTravas& posse;` e `TrocaNoTemporario& trocaNoTemporario;`. O ajudante `operacoesDe` do 6c1 muda junto.

**Literais novos em `banco_temporario.cpp` (NF-34 (c)):**
- `consultaLerValorDaMarca()`: `SELECT valor FROM nl_restauro_marca WHERE id = 1`.
- `consultaGravarDadosDaTroca()`: `UPDATE nl_restauro_marca SET dona = ?, versao_anterior = ?, versao_nova = ?, troca_em = UTC_TIMESTAMP(), nome_da_copia = ? WHERE id = 1 AND valor = ?`. O instante é só o `UTC_TIMESTAMP()` do servidor, dentro do comando, nunca `NOW()` nem valor do app (ressalva 13 do CISO; emenda (f) do G4a; ressalva d do passo 0).

**Adaptadores reais (só compilados no unitário; o 8a os prova no servidor):**
- `PosseSqlDasTravas` em `operacoes_copia_banco.cpp`, sobre o executor da conexão do app: `possuiABase` chama `sql::posseDaTravaDaBase`, e `possuiORestauro` chama `sql::posseDaTravaNomeada` com o mesmo nome literal que o `travar` usa para a `nl_restauro`.
- `TrocaSqlNoTemporario` em `operacoes_copia_temporario.cpp`: abre a sessão de escrita do banco reservado pedido, confere o nome dela (`erroSessaoFora`), roda o literal; na gravação, linhas afetadas diferentes de 1 dão `migracao.marca_divergente`. A sessão fecha antes de devolver.

**Valor da marca e arquivo (decisão 7), em `restauracao.h` e `copia_seguranca.cpp`:**
- `BancoDeTrabalho` ganha `QByteArray valorDaMarca_` e o acessor `[[nodiscard]] const QByteArray& valorDaMarca() const noexcept`; `restaurar` o preenche com o valor que já gera em `:402`. Nenhuma outra linha da restauração muda.
- `conferirCopiaNaPasta(ArquivosDaCopia&, const CopiaGerada&) -> Resultado<void>`, declarada em `restauracao.h`: a primeira metade de hoje de `abrirPassagem` (abrir para leitura, `conferirArquivoCopia`, comparar o SHA-256 com o da memória, `copia.arquivo_trocado`). `abrirPassagem` passa a chamá-la. **A linha da comparação do SHA-256 (âncora do M12) continua uma só no arquivo**, com o mesmo texto; se o texto mudar, o `mutante_copia.sh` muda no mesmo commit do G, e o run mostra os 17 mortos.

**Átomos (NF-32), em `pre_troca.cpp`:**
- `conferirPosseDasTravas(PosseDasTravas&) -> Resultado<void>`: a base, depois o restauro; `false` em qualquer uma dá `migracao.trava_perdida`.
- `conferirMarcaDoTemporario(TrocaNoTemporario&, const BancoDeTrabalho&) -> Resultado<void>`: valor relido diferente do da memória, ou ausente, dá `migracao.marca_divergente`.
- `conferirRealComoNoPasso2(OperacoesDaMigracao&, const QByteArray& bancoDoPasso2, int versaoK, const CatalogoDeCopia& produto) -> Resultado<void>`: `bancoDaConexaoReal()` diferente do do passo 2 dá `migracao.banco_trocado`; `migracoesDoBanco(lerMigracoesOrigem())` com tamanho diferente de k dá `migracao.versao_mudou`.
- `gravarDadosDaTroca(TrocaNoTemporario&, const BancoDeTrabalho&, const DadosDaTroca&) -> Resultado<void>`: chama a frente com o valor da memória.
- `preTroca(...) -> Resultado<void>`: só encadeia, nesta ordem do plano (passo 11): `conferirCopiaNaPasta`, `conferirPosseDasTravas`, `conferirMarcaDoTemporario`, `conferirRealComoNoPasso2`, `gravarDadosDaTroca`. O primeiro erro sai na hora.
- Em `migracao_banco.cpp`, `corpoDoTemporario` ganha a chamada de `preTroca` depois de `preservacaoDoTemporario`; `dona` é o nome do passo 2; `copia` é o `NomeDaCopia` da `CopiaGerada` (só o nome do arquivo, sem pasta, emenda (f)). O banco do passo 2 chega a `corpoDoTemporario` por parâmetro, como `DadosDoPasso2` (a 6c2b troca a via que esta frase descrevia; ver 3.5), e o k continua em `par.versaoAnterior`.
- O fim do 6c2 segue `migracao.nao_implementado` (some no 6c3).

**Códigos novos, com texto fixo (NF-18; sem nome, caminho ou valor):**

| Código | Texto |
|---|---|
| `migracao.trava_perdida` | "a migração perdeu a trava do banco antes da troca; nada foi trocado" |
| `migracao.marca_divergente` | "o banco de trabalho mudou antes da troca; nada foi trocado" |
| `migracao.banco_trocado` | "a conexão mudou de banco antes da troca; nada foi trocado" |
| `migracao.versao_mudou` | "o banco mudou de versão antes da troca; nada foi trocado" |

`copia.ausente` e `copia.arquivo_trocado` saem como vieram.

**Regras de todos os caminhos:** nenhum DDL no banco real; o temporário sai em todo caminho, inclusive com exceção; as travas saem na ordem inversa; a cópia em arquivo publicada fica; o banco real fica igual, byte a byte; exceção de qualquer frente segue o T3.

### 3.3 Testes

**A falsa (`falsa_copia.h`), só opt-in:** `FalsaOperacoes` implementa as duas frentes. `possuiABase` e `possuiORestauro` gravam `posse:base` e `posse:restauro` no diário e devolvem `posseDaBase` e `posseDoRestauro` (padrão `true`). `lerValorDaMarca` grava `troca:marca:ler` e lê a coluna `valor` da linha da `nl_restauro_marca` do temporário pedido. `gravarDadosDaTroca` grava `troca:gravar:<dona>:<k>:<N>:<nome do arquivo>`, confere o valor como o literal faz e grava as colunas na linha da marca. Chaves de falha e de exceção: `posse:base`, `posse:restauro`, `troca:marca:ler`, `troca:gravar`. Ganchos novos: `bool conexaoMudaDepoisDeP5` (o `bancoDaConexaoReal` devolve outro nome depois de `ponto:P5` no diário) e `bool migracoesMudamDepoisDeP5` (o `lerMigracoesOrigem` devolve uma linha a menos depois de `ponto:P5`). A preservação lê a `nl_migracao` por página, não por `lerMigracoesOrigem`; a restauração chama `bancoDaConexaoReal` antes de P5: por isso os ganchos olham o `ponto:P5`.

**Conferido contra o código do G6b2 para cada linha abaixo:** a mudança feita em `ponto:P5` (arquivo, marca, posse, nome, versão) não é lida pela preservação nem pelo descarte, e por isso só a pré-troca a acha. O executor confirma no diário do R que a preservação passou (há `origem:transacao:fim` depois de `ponto:P5`) antes de escrever a linha.

**Unidade, `tst_migracao_banco` (slot novo é entrada nova de CTest).** Em todos, `realEmK1`; depois da primeira asserção: `nomesTemp()` vazio, `travas` vazio, a cópia publicada fica (menos no `copiaApagadaAntesDaTrocaNaoTroca`, em que o próprio teste a apaga; a falsa devolve `copia.ausente` para arquivo ausente, `falsa_copia.h:722`), o real igual ao de antes, nenhum `troca:gravar` (exceto onde dito).

| Slot | Linhas | Cenário | Primeira asserção |
|---|---|---|---|
| `copiaApagadaAntesDaTrocaNaoTroca` (nome do plano) | sem linhas | o observador apaga o arquivo da cópia na falsa em `ponto:P5` | `copia.ausente` |
| `copiaTrocadaAntesDaTrocaNaoTroca` (nome do plano; mata o D5) | sem linhas | o observador troca um byte do arquivo em `ponto:P5` | `copia.arquivo_trocado` |
| `travaPerdidaAntesDaTrocaNaoTroca` (nome do plano; mata o D6) | `trava_da_base`, `trava_do_restauro` | `posseDaBase = false` ou `posseDoRestauro = false` | `migracao.trava_perdida` |
| `marcaDiferenteAntesDaTrocaNaoTroca` (nome do plano; mata o D7) | `valor_trocado`, `linha_apagada` | o observador troca o valor da marca do temporário, ou apaga a linha dela (não a tabela), em `ponto:P5` | `migracao.marca_divergente` |
| `bancoRealTrocadoAntesDaTrocaNaoTroca` (nome do plano) | `nome_trocado`, `versao_mudou` | `conexaoMudaDepoisDeP5` ou `migracoesMudamDepoisDeP5` | `migracao.banco_trocado` e `migracao.versao_mudou` |
| `dadosDaTrocaGravadosNaMarca` | sem linhas | fluxo inteiro até o fim do 6c2 | o diário tem exatamente um `troca:gravar:notalivre_produto:1:2:<nome do arquivo da cópia>`, com o nome sem `/`; depois, `migracao.nao_implementado` |
| `falhaEmCadaPassoDeixaOOriginal` (existente) | +1: `gravacao_da_troca` | falha `troca:gravar` | `teste.falha.troca:gravar`, com as asserções de hoje da entrada e a linha na lista de cópia publicada |
| `travasNaOrdemESoltasNoInverso` (existente) | +1: `pre_troca_lanca` | `lancar` com `posse:base` | `lancou`, depois as travas: o prefixo copiado do diário real do G6b2 em `preservacao_lanca` até `ponto:P5`, e o rabo fixo `trava:restauro:destravar trava:migrando:destravar trava:base:destravar`; se o diário real não cumprir a ordem inversa e a regra de não soltar duas vezes, o executor para e reporta |

**Unidade, `tst_adaptadores_copia`, slot novo `dadosDaTrocaComInstanteDoServidor` (sem linhas).** **Primeira asserção:** `QCOMPARE` do texto de `consultaGravarDadosDaTroca()` com o literal exato da seção 3.2; depois, o texto contém `troca_em = UTC_TIMESTAMP()` e não contém `NOW(`. Vermelha no R: o esboço do literal é a consulta vazia `SELECT 1`. É a prova pedida pela emenda (f) e pela ressalva 13 (a do nome do arquivo é a `dadosDaTrocaGravadosNaMarca`).

### 3.4 R6c2 e G6c2

- **R6c2:** os 7 slots novos e as 2 linhas novas; a falsa; as frentes declaradas e o ajudante `operacoesDe` com elas; `pre_troca.h` e `.cpp` com `preTroca` como esboço que devolve sucesso sem chamar frente; os dois literais como esboço (`SELECT 1`); `restauracao.h`, `copia_seguranca.cpp` e `migracao_banco.cpp` sem mudança. Esperado: **12 linhas vermelhas pela primeira asserção** (1 + 1 + 2 + 2 + 2 + 1 + 1 + 1 + 1); 14 funções `initTestCase`/`cleanupTestCase` novas verdes; o resto verde.
- **Linhas que nascem verdes:** nenhuma prevista; a regra do 6c1 vale.
- **G6c2:** 3.2 inteira; tudo verde; as âncoras do `mutante_copia.sh` conferidas por script e os 19 pares da cópia mortos no run (esta parte toca `copia_seguranca.cpp`).
- **Para o 12b (só registro):** o G6c2 cita no relatório a linha única da chamada de `conferirCopiaNaPasta` em `preTroca` (D5; o mutante muda a chamada, não a comparação do M12), a da conferência de posse (D6) e a da comparação do valor da marca (D7), e as linhas que as matam.

---

### 3.5 Parte 6c2b (Mid): ajustes da pré-troca (decisão 2 do CTO, 08/12/2026)

Parte nova, entre a 6c2 e a 6c3, com R e G próprios. Não muda o desenho da pré-troca: fecha três lacunas que a 6c2 deixou e prepara a conferência que a 6c3 usa antes do RENAME (seção 4.2, emenda E7b).

**Pode tocar (e só estes):**
- `src/mid/persistencia/pre_troca.cpp` (a divisão de `conferirRealComoNoPasso2`).
- `src/mid/persistencia/migracao_banco.cpp` (só a via do `DadosDoPasso2` em `passosDeEstado`, `copiarERestaurar`, `provarEConferirAoVivo` e `corpoDoTemporario`).
- `src/mid/persistencia/operacoes_copia_temporario.cpp` (só `lerValorDaMarca` do adaptador real).
- O cabeçalho onde `DadosDoPasso2` for declarada (privado do Mid; o executor escolhe, sem incluir privado no cabeçalho público).
- Testes: `falsa_copia.h` e `tst_migracao_banco.cpp`.
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `PlanoDaMigracao` e `preservacao_do_temporario.h` (ficam intactos nesta parte); `copia_seguranca.cpp`, `restauracao.h`, `banco_temporario.*`, `src/foundation/**`.

**Contrato:**
- **Divisão de `conferirRealComoNoPasso2`** (6c2) em dois átomos de leitura, sob a composta `conferirRealComoNoPasso2`, que fica e só os chama, nesta ordem (decisão do CTO, T3):
  - `conferirBancoDoReal(OperacoesDaMigracao&, const DadosDoPasso2&) -> Resultado<void>`: `bancoDaConexaoReal()` diferente do banco do passo 2 dá `migracao.banco_trocado`; o Mid deixa de comparar o texto `copia.banco_sem_schema`.
  - `conferirVersaoDoReal(OperacoesDaMigracao&, int versaoK) -> Resultado<void>`: linhas vazias de `nl_migracao` viram `migracao.versao_mudou` antes de `migracoesDoBanco`; `migracoesDoBanco(lerMigracoesOrigem())` com tamanho diferente de k dá `migracao.versao_mudou`.
- **Marca sem linha ou sem coluna:** `lerValorDaMarca` (adaptador `TrocaSqlNoTemporario`) devolve `migracao.marca_divergente` quando a linha da marca está ausente ou a coluna `valor` não existe. Sem teste unitário novo: só a integração (8a) chega ao adaptador real.
- **Via do passo 2:** `bancoDoPasso2` desce como `DadosDoPasso2` por parâmetro em `passosDeEstado`, `copiarERestaurar`, `provarEConferirAoVivo` e `corpoDoTemporario`. `PlanoDaMigracao` e `preservacao_do_temporario.h` ficam intactos.

**Testes:**
- **Linha nova `versao_maior`** em `bancoRealTrocadoAntesDaTrocaNaoTroca` (existente, da 6c2; +1): gancho que acrescenta a migração v2 à `nl_migracao` do real em `ponto:P5`. A falsa ganha o gancho; o nome dele o executor declara no relatório. Esperado `migracao.versao_mudou` pelo ramo do tamanho; as demais asserções da entrada, como as de 6c2 (nenhum `troca:gravar`, travas soltas, real igual).
- **Pode nascer verde:** o ramo do tamanho já existe na 6c2, então `versao_maior` pode passar no R. Se nascer verde, vai listada antes do push com o valor errado que a mata (por exemplo, `conferirVersaoDoReal` ignorando a linha a mais), como manda a seção 9.

**R6c2b e G6c2b:**
- **R6c2b:** a linha `versao_maior` e o gancho da falsa. A divisão e a via do `DadosDoPasso2` são refatoração: as linhas de 6c2 provam o comportamento, e não há esboço a escrever.
- **G6c2b:** 3.5 inteira; tudo verde; `conferirRealComoNoPasso2` vira a composta de `conferirBancoDoReal` e `conferirVersaoDoReal`, com os mesmos chamadores; `copia.banco_sem_schema` fora de comparação no Mid; as âncoras do `mutante_copia.sh` conferidas por script (se alguma citar `conferirRealComoNoPasso2`, o mutante muda no mesmo commit do G).
- **Piso:** +1 (seção 8).

## 4. Parte 6c3 (Mid): a troca e a pós-troca (passos 12 a 14)

### 4.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (a frente `TrocaNoReal`, o campo novo de `OperacoesDaMigracao` e o valor novo de `ResultadoDaMigracao`).
- `src/mid/persistencia/pre_troca.h` e `pre_troca.cpp` (só a `conferenciaDeAntesDoRename` e a chamada dela em `preTroca`, emenda E7b).
- `src/mid/persistencia/troca_do_banco.h` e `troca_do_banco.cpp` (novos, privados) e `src/mid/persistencia/CMakeLists.txt`.
- `src/mid/persistencia/migracao_banco.cpp` (o encadeamento e o fim).
- `src/mid/persistencia/preservacao_do_temporario.h` e `.cpp` (a generalização dos laços, decisão 8).
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `.cpp` (só `entradaNoAnterior`).
- `src/mid/persistencia/adaptadores_copia.h` e `operacoes_copia_banco.cpp` (o adaptador real `TrocaSqlNoReal`).
- `src/foundation/sql/erros.cpp` (só o 1205 em `erroDeExecucao`, E6).
- Testes: `falsa_copia.h`, `tst_migracao_banco.cpp`, `tst_adaptadores_copia.cpp`, `tests/unit/foundation/sql/tst_sql_validacao.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`.
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `copia_seguranca.cpp`, `restauracao.h`, `banco_temporario.*` (o passo 14 já funciona, seção 1), `src/foundation/**` fora do `erros.cpp`, `tools/**`, `.github/**`.

### 4.2 Contrato

**Frente nova, em `migracao_banco.h`:** `class TrocaNoReal { virtual Resultado<void> executarTroca(const nl::foundation::sql::Ddl& renomear, nl::foundation::sql::ParVersoes par, nl::foundation::sql::LugarAnterior lugar, nl::foundation::sql::BancoDeTrabalho banco) = 0; virtual Resultado<void> gravarResultadoPosTroca(nl::foundation::sql::LugarAnterior lugar, ResultadoPosTroca resultado) = 0; };`. `OperacoesDaMigracao` ganha, por último, `TrocaNoReal& trocaNoReal;`. `ResultadoPosTroca` entra em `migracao_banco.h` só por declaração antecipada (`enum class ResultadoPosTroca;`); a definição fica em `retencao.h:36`, e quem implementa a frente inclui `retencao.h` (NF-02; decisão do CTO no R6c3).

**Adaptador real `TrocaSqlNoReal`** em `operacoes_copia_banco.cpp`, sobre o executor da conexão do app e com referência ao catálogo do produto, recebido na construção:
- `executarTroca(const Ddl& renomear, sql::ParVersoes par, sql::LugarAnterior lugar, sql::BancoDeTrabalho banco)` (os tipos da Foundation, `copia_catalogo.h:95-101`; a conversão do `BancoReservado` do Mid é a que o `planoDaMigracao` do 6c1 já faz): antes de qualquer ida ao servidor, chama o átomo puro `renomearConferido(renomear, par, lugar, banco, produto)`, que resolve ele mesmo `sql::literalDaTroca(produto.trocas, par, lugar, banco)` (`copia_catalogo.h:145`) e exige o texto exatamente igual ao recebido e aceito por `ehDdlDoReal`; qualquer outro DDL, inclusive um DROP da lista do anterior, dá `migracao.ddl_fora_da_lista` (ressalva 1 da segurança). O DROP do anterior é do passo 7, por outro método. O literal do par é aceito por `ehDdlDoReal` por construção: `renomearConferido` compara só com o literal do par, que já está em `produto.trocas` e portanto na lista que `ehDdlDoReal` lê (T3).
- Espera do RENAME limitada (ressalva 3): `SET SESSION lock_wait_timeout = 30`, o RENAME por `executarDdl`, e `SET SESSION lock_wait_timeout = DEFAULT` em todo caminho, inclusive com exceção (T3). Os dois `SET` são `Consulta::de` literais estáticos, sem aspas, sem `;` e sem parâmetro (passam no `conferirTextoSql`, `consulta.h:19-27`). O átomo puro `erroDaTroca(const Erro&)` troca `sql.espera_esgotada` por `migracao.troca_ocupada` ("outra conexão está usando o banco; a troca não foi feita e será tentada de novo") e devolve qualquer outro erro como veio.
- **Foundation, mudança única:** em `src/foundation/sql/erros.cpp`, `erroDeExecucao` devolve `sql.espera_esgotada` para o número 1205 (ER_LOCK_WAIT_TIMEOUT), antes do `sql.execucao`; conexão perdida continua como está. Hoje o número do servidor se perde no `comCodigo` (`erros.cpp:39-42`), e sem isso o Mid não tem como reconhecer a expiração. O mesmo número no MariaDB, o `SET` preparado e que o RENAME expirado não deixa efeito ficam NÃO MEDIDOS: o 8a mede nas duas famílias; até lá, a releitura da E8 protege o caminho.
- `gravarResultadoPosTroca` roda um de dois `Consulta::de` literais estáticos (ressalva (c) do tech-lead), `UPDATE nl_ant_marca SET resultado_pos_troca = ? WHERE id = 1` ou `UPDATE nl_ant2_marca SET resultado_pos_troca = ? WHERE id = 1`, escolhidos por `switch` sem `default`, com 1 para `Aprovada` e 2 para `Retido` (a leitura em `entrada_do_estado.cpp:86-88` lê 1 como `Aprovada` e outro inteiro como `Retido`); `SemResultado` não grava e devolve `migracao.resultado_invalido`.
- A composição real fica para o 8a (decisão 10).

**Valor novo do resultado:** `enum class ResultadoDaMigracao { NadaAMigrar, Migrado, MigradoComAnteriorRetido };` (decisão 9). A função pura `avisoDaMigracao(ResultadoDaMigracao) -> std::optional<nl::base::Erro>` devolve `migracao.anterior_divergente` ("o original guardado não confere com o banco atualizado e fica guardado sem prazo") só para o terceiro valor; é o aviso que a interface (Onda 8) e a CLI (NL-3.8) mostram.

**Átomos (NF-32):**
- Em `catalogo_copia_produto`: `[[nodiscard]] Resultado<EntradaDeCopia> entradaNoAnterior(const EntradaDeCopia& entrada, nl::foundation::sql::LugarAnterior lugar, const CatalogoDeCopia& catalogo);`: a cópia da entrada com `catalogo.tabela`, `catalogo.primeiraPagina` e `catalogo.proximaPagina` trocados pelos do registro de `paginasDoAnterior` do nome e do lugar; sem registro, `copia.catalogo_invalido`. Só copia campos; nenhum texto montado.
- Em `preservacao_do_temporario` (decisão 8): `using LerPagina = std::function<Resultado<sql::Linhas>(const EntradaDeCopia&, const std::optional<sql::Linha>&)>;`; `preservarTabelaEmKEEmN(const LerPagina& lerK, const LerPagina& lerN, ...)`, `preservarTabelaSoEmN(const LerPagina& lerN, ...)`, `lerToda(const LerPagina&, const EntradaDeCopia&)` (no lugar de `lerTodaOrigem` e `lerTodaTemp`, que somem), `preservarTabela` e `preservarNlMigracao` recebendo os dois leitores e as duas funções de entrada (k e N). `conferirPreservacao` monta os leitores do passo 10 (real pela `LeituraDaOrigem` com a entrada de cat(k); temporário pela sessão com a de cat(N)), sem mudar comportamento: os testes do 6b2 provam.
- Em `pre_troca.cpp` (emenda E7b, só leitura): `conferenciaDeAntesDoRename(OperacoesDaMigracao& ops, const BancoDeTrabalho& banco, const DadosDoPasso2& passo2, int versaoK, const CatalogoDeCopia& produto) -> Resultado<void>`. Compõe, nesta ordem, `conferirPosseDasTravas(ops.posse)`, `conferirMarcaDoTemporario(ops.trocaNoTemporario, banco)` e `conferirRealComoNoPasso2` (a composta de `conferirBancoDoReal` e `conferirVersaoDoReal` desde a 6c2b). O primeiro erro sai na hora. Não grava nada.
  - Chamadores, só estes dois: `preTroca`, antes de `gravarDadosDaTroca`; e `trocar`, logo antes de `P6`. Uma composição, uma leitura (L-17).
  - `preTroca` da 6c2 passa a chamar essa composição no lugar dos três átomos. A ordem e as leituras são as mesmas, então o diário não muda.
- Em `troca_do_banco.cpp`:
  - `trocar(BancoDeTrabalho&, OperacoesDaMigracao&, const PlanoDaMigracao&, const DadosDoPasso2& passo2, const CatalogoDeCopia& produto, ObservadorDaMigracao&) -> Resultado<void>`: chama `conferenciaDeAntesDoRename(ops, banco, passo2, plano.par.versaoAnterior, produto)` logo antes de `P6`, como composição única (ressalva 4 e emenda E7b; mesma trava, nenhuma escrita); observador `P6`; `executarTroca` com `plano.renomearNoPrimeiro` ou `plano.renomearNoSegundo` pelo banco reservado (vazio é `copia.par_fora_do_catalogo`), mais o par, o lugar e o banco; aprovado, observador `P7`; com erro, `depoisDoErroDaTroca` (E8). Nada mais.
  - `estadoDaTroca(OperacoesDaMigracao&, const PlanoDaMigracao&, const CatalogoDeCopia& produto) -> Resultado<EstadoDaTroca>`, com `enum class EstadoDaTroca { Feita, NaoFeita, Divergente };`: só leitura; `lerMigracoesOrigem` e `descreverOrigem`; versão N com a marca do lugar é `Feita`; versão k sem a marca é `NaoFeita`; o resto é `Divergente`. Usado pelos dois átomos abaixo (L-17: uma releitura só).
  - `depoisDoErroDaTroca(...)` (ressalva 2): relê pelo `estadoDaTroca`. `NaoFeita`: devolve o erro da troca como veio. `Feita`: a troca aconteceu e o erro veio depois do efeito; observador `P7` e o fluxo segue para a pós-troca. `Divergente`: `migracao.troca_divergente`. A releitura falhou: `migracao.troca_incerta` ("não foi possível confirmar se a troca aconteceu; a próxima abertura confere o banco antes de tudo"). Nenhum texto de erro diz que nada foi trocado sem essa releitura; a abertura seguinte decide pelo estado (DA-3.1d.11).
  - `conferirTrocaFeita(OperacoesDaMigracao&, const PlanoDaMigracao&, const CatalogoDeCopia& produto) -> Resultado<void>`: `estadoDaTroca` diferente de `Feita`: `migracao.troca_divergente` ("o banco não ficou na versão nova depois da troca; nada foi apagado"). Nenhum DROP, nenhum DDL, nenhuma gravação.
  - `conferenciaPosTroca(LeituraDaOrigem&, const PlanoDaMigracao&, const CatalogoDeCopia& produto) -> Resultado<ResultadoPosTroca>`: numa `leituraConsistente` nova, as regras do plano com os dois leitores no real: k pelo `entradaNoAnterior(entrada de cat(k), plano.lugar, produto)`, N pela entrada de cat(N). `migracao.preservacao_divergente` vira `Retido`; aprovada vira `Aprovada`; qualquer outro erro sai como veio (sem resultado; a abertura seguinte refaz, plano seção 2, P7).
  - `registrarResultadoPosTroca(TrocaNoReal&, sql::LugarAnterior, ResultadoPosTroca) -> Resultado<ResultadoDaMigracao>`: grava e devolve `Migrado` ou `MigradoComAnteriorRetido`.
  - `trocaEPosTroca(...)`: só encadeia `trocar`, `conferirTrocaFeita`, `conferenciaPosTroca` e `registrarResultadoPosTroca`. Recebe o `produto` e os `DadosDoPasso2` (o mesmo que a `preTroca` já recebe, 6c2b) e os leva só a `trocar`; `conferirTrocaFeita` e `conferenciaPosTroca` seguem as assinaturas acima (T4).
- Em `migracao_banco.cpp`: `corpoDoTemporario` ganha `trocaEPosTroca` depois de `preTroca` e devolve o `ResultadoDaMigracao` dele ao fim do fluxo (o corpo de `comBancoDeTrabalho` continua `Resultado<void>`; o resultado sai por uma variável capturada, como o executor achar mais simples, sem mudar `comBancoDeTrabalho`). `passosDeEstado` devolve esse valor. **O `migracao.nao_implementado` sai do arquivo** (`grep -rn nao_implementado src/mid/persistencia/migracao_banco.cpp` vazio).

**Regras de todos os caminhos:**
- Antes de P6: as do 6c2 (real igual, temporário descartado, travas soltas, cópia publicada).
- **Nenhuma sessão do temporário e nenhuma transação do real aberta quando o RENAME roda** (decisão 6, seção 1): cada sessão aberta pela C1, pela preservação e pela pré-troca fecha no fim do seu átomo; a `leituraConsistente` da preservação terminou.
- Depois de P6: um erro já não quer dizer real intacto. A troca aprovada nunca é desfeita; nenhum DROP no real nesta parte; a marca do anterior fica; o descarte do temporário (vazio) roda e solta a `nl_restauro`; as travas saem na ordem inversa.
- Exceção de qualquer frente segue o T3.

### 4.3 Testes

**A falsa, só opt-in ou sem efeito nos testes de hoje:**
- `FalsaOperacoes` implementa `TrocaNoReal`. `executarTroca` grava `real:troca:<texto>` e, sem falha, aplica a troca no mundo falso: cada tabela do real que não tem prefixo de anterior ganha o prefixo do lugar (o lugar sai do texto: `TO nl_ant2_` é o segundo); as tabelas do temporário do banco do texto (`notalivre_restauro2.` é o segundo) vão para o real sem a marca; a `nl_restauro_marca` vai para o real como a marca do lugar, com a linha dela, e passa a ser a `marcaPrimeiro` ou a `marcaSegundo` da falsa; o temporário fica existindo, vazio. Ganchos: `bool trocaSemEfeito` (grava o diário e não muda nada) e `bool trocaSemMarca` (muda tudo menos a marca). Ordem fixa em `executarTroca`: grava `real:troca:<texto>` no diário primeiro, depois consulta as falhas, depois aplica. Ganchos novos: `bool conexaoMudaDepoisDaGravacao` (depois de um `troca:gravar:` no diário, `bancoDaConexaoReal` devolve outro nome), `bool trocaFalhaDepoisDoEfeito` (aplica a troca e devolve a falha `real:troca`) e `bool releituraFalhaDepoisDaTroca` (depois de um `real:troca:` no diário, `lerMigracoesOrigem` devolve a falha `origem:migracoes`). `executarTroca` grava `real:troca:<texto>` com o texto recebido; a chave do par, do lugar e do banco não muda o diário.
- **Invariante do RENAME (decisão 6):** a falsa conta as sessões abertas (abertura soma, destrutor de `SessaoLeituraFalsa` e `SessaoEscritaFalsa` subtrai) e sabe se uma `leituraConsistente` está em curso; `executarTroca` com sessão aberta ou transação em curso devolve `teste.sessao_aberta_na_troca`. Todo fluxo que chega ao fim prova a regra sem asserção própria.
- `gravarResultadoPosTroca` grava `real:resultado:<primeiro|segundo>:<aprovada|retido>`.
- Chaves de falha e de exceção: `real:troca`, `real:resultado`.
- Gancho novo da emenda E7b: `bool marcaMudaDepoisDaGravacao` (depois de um `troca:gravar:` no diário, o valor da linha da marca do temporário muda na falsa). Usado pela linha `marca_trocada_depois_da_gravacao` abaixo.
- `textoDaMigracao` devolve `migrado_retido` para o valor novo.

**Unidade, `tst_migracao_banco`:**

| Slot | Linhas | Cenário | Primeira asserção | Depois |
|---|---|---|---|---|
| `trocaUsaOLiteralDoPar` (nome do plano) | `primeiro_lugar_primeiro_banco` (`realEmK1`, S12), `segundo_lugar` (o anterior guardado no primeiro lugar, como `um_lugar_ocupado_segue`, S23), `segundo_banco` (`temp:criar_preso`, S12) | fluxo inteiro | o único evento `real:troca:` do diário é o literal exato do conjunto para o lugar e o banco da linha | `ponto:P5` < `ponto:P6` < `real:troca:` < `ponto:P7`; `migrado`; `nomesTemp()` vazio; `travas` vazio |
| `trocaDivergenteNaoApaga` | `versao_nao_e_n` (`trocaSemEfeito`), `marca_do_anterior_ausente` (`trocaSemMarca`) | `realEmK1`, S12 | `migracao.troca_divergente` | nenhum `ddl:` com `nl_ant`, nenhum `real:resultado:`; `travas` vazio |
| `conferenciaPosTrocaDivergenteRetemOAnterior` (nome do plano) | `valor_alterado`, `linha_a_mais` | `realEmK1`, S12; o observador muda o valor de uma linha da `t_itens` do real, ou acrescenta uma, em `ponto:P7` | o diário tem `real:resultado:primeiro:retido` | `migrado_retido`; o real segue com a `nl_ant_marca`; nenhum DROP |
| `conferenciaPosTrocaAprovadaGravaOResultado` | sem linhas | `realEmK1`, S12 | o diário tem `real:resultado:primeiro:aprovada` | depois de `ponto:P7` há exatamente um `origem:transacao:inicio`, e as páginas `nl_ant_` saem dentro dele; `migrado` |
| `leituraDoPosTrocaFalhaSemResultado` | sem linhas | `realEmK1`, S12; o observador põe `origem:pagina` em `falhas` em `ponto:P7` | `teste.falha.origem:pagina` | nenhum `real:resultado:`; `nomesTemp()` vazio; `travas` vazio |
| `erroNaTrocaReleOEstado` | `erro_sem_efeito` (falha `real:troca`), `erro_depois_do_efeito` (`trocaFalhaDepoisDoEfeito`), `releitura_falha` (falha `real:troca` e `releituraFalhaDepoisDaTroca`) | `realEmK1`, S12 | depois do `real:troca:` o diário tem `origem:migracoes` (as três linhas) | `teste.falha.real:troca`, `migrado` e `migracao.troca_incerta`; `travas` vazio; `nomesTemp()` vazio |
| `bancoRealTrocadoAntesDaTrocaNaoTroca` (existente, do 6c2) | +1: `nome_trocado_depois_da_gravacao` (gancho novo `conexaoMudaDepoisDaGravacao`: o nome muda depois de `troca:gravar:` no diário) | `realEmK1`, S12 | `migracao.banco_trocado` | nenhum `real:troca:` e nenhum `ponto:P6` no diário |
| `marcaDiferenteAntesDaTrocaNaoTroca` (existente, do 6c2) | +1: `marca_trocada_depois_da_gravacao` (gancho novo `marcaMudaDepoisDaGravacao`: o valor da marca muda depois de `troca:gravar:` no diário) | `realEmK1`, S12 | `migracao.marca_divergente` | sem `real:troca:` e sem `ponto:P6` no diário; as demais asserções da entrada, como as de 6c2 |
| `falhaEmCadaPassoDeixaOOriginal` (existente) | +1: `troca` | falha `real:troca` (antes do efeito) | `teste.falha.real:troca` | as asserções de hoje da entrada; a linha na lista de cópia publicada |
| `travasNaOrdemESoltasNoInverso` (existente) | +1: `troca_lanca` | `lancar` com `real:troca` | `lancou` | as travas, pelo mesmo método do `pre_troca_lanca` |

As linhas depois de P6 não entram em slot que confere "real igual" (decisão 11).
**Unidade, `tst_adaptadores_copia`, dois slots novos, sem linhas, cada um com uma `QCOMPARE` só de respostas juntadas:**
- `trocaSoComOLiteralDoPar`: `renomearConferido` sobre S12 com, na ordem, o literal exato do par (1, 2) no lugar 1 e banco 1; o `DROP TABLE nl_ant_t_itens`; o literal do lugar 2 passado com a chave do lugar 1; o literal de S12 com a chave (2, 3), que dá `copia.par_fora_do_catalogo` (o de S23 tem o mesmo texto do de S12, gêmea pela L-17 do item 6 de `ehDdlDoRealAceitaSoOsLiterais`). Esperado: `sim nao nao nao`.
- `esperaDoRenameViraTrocaOcupada`: `erroDaTroca` sobre `Erro("sql.espera_esgotada", ...)` e sobre `Erro("sql.execucao", ...)`, códigos juntados por espaço. Esperado: `migracao.troca_ocupada sql.execucao`.

**Unidade, `tst_sql_validacao` (Foundation, inclui `privado/`), slot novo `esperaEsgotadaTemCodigoProprio`, sem linhas:** `detalhe::erroDeExecucao` sobre 1205, 1146 e 2013, códigos juntados por espaço numa `QCOMPARE` só. Esperado: `sql.espera_esgotada sql.execucao sql.conexao_perdida`. Vermelha no R pelo próprio código de hoje (devolve `sql.execucao` para 1205); o R não muda `erros.cpp`.

### 4.4 Linhas de hoje que trocam de esperado no R6c3 (troca nomeada e autorizada aqui)

Cada uma passa a chegar ao fim; o conjunto de literais da linha já entrou no R6c1 (seção 2.3). Conferir contra o código do G6c2 que cada uma chega a `real:troca:` com o seu conjunto.

| Linha | Hoje | Novo esperado | Conjunto |
|---|---|---|---|
| `estadoDeAntesDecideAntesDaCopia` `um_lugar_ocupado_segue` | coluna `nao_implementado` | coluna `migrado` | S23 (troca no segundo lugar) |
| `estadoDeAntesDecideAntesDaCopia` `um_lugar_ocupado_nao_le_o_agora` | idem | `migrado` | S23 (mesma fixture da `um_lugar_ocupado_segue`, `:597-608`) |
| `geracaoUsaOCatalogoDoNDoBanco` `k1_de_n2` | `nao_implementado` | `migrado` | S12n |
| `geracaoUsaOCatalogoDoNDoBanco` `k2_de_n3` | idem | `migrado` | S23n |
| `anteriorConhecidoForaDaCopia` `primeiro_lugar` | idem | `migrado` | S23 (troca no segundo lugar) |
| `anteriorConhecidoForaDaCopia` `segundo_lugar` | idem | `migrado` | S23 (troca no primeiro lugar) |
| `conferenciaAoVivoIgualSegueAoPasso9` | idem | `migrado` | S12 |
| `migracaoPreservaIdDeLinha` `k1_para_n2` e `coluna_nova_com_padrao` | idem | `migrado` | S12 (os nomes de cat(2) são os de cat(1)) |
| `migracaoPreservaIdDeLinha` `tabela_nova_vazia` | idem | `migrado` | S12n |
| `preservacaoLeORealNumaTransacaoNova` | um `origem:transacao:inicio` depois de P5; 3 no diário; `nao_implementado` | **primeira asserção nova:** exatamente um `origem:transacao:inicio` entre `ponto:P5` e `ponto:P6`, com as páginas do real desse trecho dentro dele; depois, 4 no diário inteiro (geração, C1, preservação, pós-troca) e `migrado` | S12 |
| `dadosDaTrocaGravadosNaMarca` (sem linhas, `:1489`; 12ª troca, decisão do CTO no R6c3) | `nao_implementado` | `migrado`; a asserção de `troca:gravar:` continua como está | S12 (fixture `realEmK1`) |

Vermelhas no R pela asserção trocada (o código do R ainda devolve `migracao.nao_implementado`, e no `preservacaoLeORealNumaTransacaoNova` não há `ponto:P6`).

### 4.5 R6c3 e G6c3

- **R6c3:** os 9 slots novos (6 em `tst_migracao_banco`, 2 em `tst_adaptadores_copia`, 1 em `tst_sql_validacao`) e as 4 linhas novas em entradas existentes (`troca`, `troca_lanca`, `nome_trocado_depois_da_gravacao`, `marca_trocada_depois_da_gravacao`); as 12 trocas de esperado (31 vermelhas: 19 novas pela primeira asserção e 12 trocas); a falsa; a frente declarada e o ajudante com ela; `troca_do_banco.h` e `.cpp` com `trocaEPosTroca` como esboço que devolve `migracao.nao_implementado` sem chamar frente; o valor novo do enum e `avisoDaMigracao` como esboço que devolve `std::nullopt`; `migracao_banco.cpp` e `preservacao_do_temporario.*` sem mudança. Esperado: **19 linhas novas vermelhas pela primeira asserção** (3 + 2 + 2 + 1 + 1 + 1 + 1 + 3 do `erroNaTrocaReleOEstado` + 1 do `nome_trocado_depois_da_gravacao` + 1 do `marca_trocada_depois_da_gravacao` + 1 + 1 dos dois slots de adaptador + 1 do `esperaEsgotadaTemCodigoProprio`) **e as 11 trocadas vermelhas pela asserção trocada**; 16 funções `initTestCase`/`cleanupTestCase` novas verdes. E no R6c3 os esboços novos: `renomearConferido` devolve sucesso; `erroDaTroca` devolve o erro como veio; o resto verde. A `conferenciaDeAntesDoRename` nasce real no R (compõe átomos da 6c2 já verdes), e a `preTroca` já a chama no R, sem mudar o diário.
- **Linhas que nascem verdes:** nenhuma prevista; a regra do 6c1 vale.
- **G6c3:** 4.2 inteira; tudo verde; `nao_implementado` fora de `migracao_banco.cpp`; os 19 pares da cópia mortos (esta parte não toca arquivo mutado; confirmar pelo seletor).
- **Para o 12b (só registro):** a linha única da comparação de texto em `ehDdlDoReal` (D15) e a da chamada de `conferenciaPosTroca` em `trocaEPosTroca`, e a linha única da comparação de texto em `renomearConferido`, com o `trocaSoComOLiteralDoPar`, com as linhas que as matam.

### 4.6 Premissas da 6c3 (emenda E7b)

A seção 12 trata do que fica fora do 6c; as premissas da 6c3 moram aqui. Não são medidas nesta ordem: o 8a confere cada uma no servidor. Se uma falhar, a 6c3 volta ao CTO antes do push (lição (a)).
- **S2:** o RENAME roda no mesmo `CONNECTION_ID()` das travas, com reconnect desligado (`src/foundation/sql/opcoes_sessao.cpp:21`, `MYSQL_OPT_RECONNECT`). Trava de uma conexão que reconecta some sem aviso.
- **S3:** os dados do temporário são conferidos em P2 e P3, e a conferência pós-troca (P7) os pega depois. Por isso a `conferenciaDeAntesDoRename` confere só a posse, a marca e o real, e não relê o temporário inteiro.
- **S4:** `troca_em` nasce `NULL` e cada temporário é novo, então o `UPDATE` da marca (`consultaGravarDadosDaTroca`, 6c2) sempre afeta 1 linha, sem precisar de `CLIENT_FOUND_ROWS`.
- **S1 do 8a** (rótulo próprio do 8a, para não confundir com as S2 a S4 acima): o `lock_wait_timeout` que fica em 30 s numa sessão cujo restauro falhou espera menos que o padrão do servidor (31536000 s), não mais. Fechar a sessão soltaria as travas `GET_LOCK` no meio do fluxo, então ela não fecha.
- **S2 do 8a** (mesmo rótulo próprio): a composição do 8a dá ao `TrocaSqlNoReal` o mesmo executor do `PosseSqlDasTravas` e decide se fecha a sessão no fim da migração.
- **B1 do 8a** (mesmo rótulo próprio): exceção lançada pelo descarte depois do resultado gravado não vira `Migrado`; é infraestrutura ou erro de programação, sai como throw pelo caminho T3, e a abertura seguinte decide pelo estado gravado na marca (DA-3.1d.11).
- **S5 do 8a** (mesmo rótulo próprio; decisão do CTO de 08/12/2026, para a 6c4b): na ligação do `RegistroEmLog` à produção, conferir que o `Log` usa só `allowlistDaMigracao()` e `catalogoDeEventosDaMigracao()`, e que o arquivo de destino tem permissão `0600`.

---

### 4.7 Parte 6c3b (Mid): leitura pós-troca só do anterior desta troca (decisão 1 do CTO, 08/12/2026)

Parte feita. Esta seção só registra o que ela acrescentou ao que a 6c3 deixou, como a 2.5 para a 6c1b:
- Em `anteriorConhecidoForaDaCopia`, antes de `ponto:P6` nenhuma leitura de página `nl_ant_`. Depois de `ponto:P6`, a pós-troca nunca lê o anterior que já estava guardado (`nl_ant_` em `primeiro_lugar`, `nl_ant2_` em `segundo_lugar`), só o desta troca.
- `trocaUsaOLiteralDoPar(segundo_banco)`: a falsa informa a sessão `notalivre_restauro2` (decisão 7 intacta).
- `tst_sql_validacao` ganha `NL_MARIADB_INCLUDE_DIR`, porque passou a incluir `estado.h`.
- As 31 vermelhas do R da 6c3 não mudam. Pisos não mudam (seção 8).

### 4.8 Parte 6c3c (Mid): gravação do resultado conferida, descarte sem derrubar o desfecho (decisão 2 do CTO, 08/12/2026)

Parte nova, com R e G próprios. Os arquivos são os da 4.1; o executor declara no relatório onde põe cada átomo.

**(a) Átomo puro `gravacaoDoResultadoConfere`**, `gravacaoDoResultadoConfere(std::uint64_t afetadas, std::optional<int> lidoDepois, int esperado) -> Resultado<void>` (NF-32):
- 1 linha afetada passa.
- 0 linhas afetadas passa só se o valor relido for igual ao `esperado`.
- Qualquer outro caso é `migracao.resultado_invalido`.

O adaptador `TrocaSqlNoReal` só relê a marca quando afetou 0 linhas, por `Consulta::de` literal `SELECT resultado_pos_troca FROM nl_ant_marca WHERE id = 1` (ou `SELECT resultado_pos_troca FROM nl_ant2_marca WHERE id = 1`, no segundo lugar). A gêmea da 6c2, `gravarDadosDaTroca`, não ganha essa releitura: fica como premissa (4.6, S4), porque `troca_em` nasce `NULL` e cada temporário é novo.

Slot novo `resultadoRegravadoComOMesmoValorConfere` (`tst_adaptadores_copia`, sem linhas, uma `QCOMPARE` só de respostas juntadas). Casos, na ordem `(afetadas, lidoDepois, esperado)`: `(1, vazio, 1)`, `(0, 1, 1)`, `(0, 2, 1)`, `(0, vazio, 1)`, `(2, vazio, 1)`. Esperado: `ok ok migracao.resultado_invalido migracao.resultado_invalido migracao.resultado_invalido`.

**(b) Descarte que falha depois da pós-troca.** Se o descarte do temporário falha depois de gravado o resultado da pós-troca, o desfecho não cai: `migrarBanco` devolve `Migrado` ou `MigradoComAnteriorRetido`, conforme o resultado gravado. O temporário que sobra fica para o descarte da abertura seguinte (DA-3.1d.11). As travas saem pelo caminho T3.

Slot novo `descarteFalhaDepoisDaTrocaMantemOResultado` (`tst_migracao_banco`), com duas linhas:
- `migrado`: `realEmK1` e S12.
- `retido`: o anterior retido, como `valor_alterado` do 6c3.

Em ambas, o descarte do temporário falha depois de `real:resultado:`. Primeira asserção: o resultado esperado (`migrado` ou `migrado_retido`, conforme a linha). Depois: `real:resultado:` no diário e `travas` vazio.

**(c) Comentário em `restaurarEsperaNaExcecao`:** "engole de propósito; o erro primário sai pelo throw" (S3). É só comentário; nenhum teste novo.

**Nota (decisão 3 do CTO, 08/12/2026):** a releitura da marca de (a) é feita por `lerResultadoGravado`, que junta o SELECT por lugar e a decodificação do valor. A separação (NF-32) fica para a onda de atomizar.

**Arquivos novos:** nenhum. **Pisos:** 6c3c, 2733 / 2451 / 551 (+7; seção 8).

### 4.9 Parte 6c3d (Mid): descarte e soltura que falham depois da troca (decisão 1 do CTO, 08/12/2026)

Parte nova, com R e G próprios. Restringe a regra "o resultado vence" da 4.8 (b). Essa regra só vale quando o descarte do temporário falha e a trava do restauro (`RestauroDoTemporario`) foi solta. Se a soltura também falha, sai o erro da própria soltura e o desfecho cai: uma trava presa na sessão do app bloqueia outra instância, e `Migrado` esconderia isso.

Os arquivos são os da 4.1; o executor declara no relatório onde põe a soltura.

Slot existente `descarteFalhaDepoisDaTrocaMantemOResultado` (`tst_migracao_banco`, +1 linha `descarte_e_soltura_falham`): `realEmK1` e S12; o descarte falha ao apagar e a soltura da trava do restauro falha, pelas chaves que a falsa já tem. **Primeira asserção:** o código de erro é `teste.falha.` da soltura. Depois: `real:resultado:` no diário. Vermelha sobre o G6c3c (lá sai `migrado`).

**Pisos:** 6c3d, 2734 / 2452 / 551 (+1; `piso_suite` não muda; seção 8).

---

## 5. Parte 6c4 (Mid): os eventos de log (DA-3.1d.15)

### 5.1 Arquivos

**Pode tocar (e só estes):** `src/mid/include/nl/mid/persistencia/migracao_banco.h` (a frente e o evento, e a frente `RelogioDaMigracao` onde `OperacoesDaMigracao` é declarada); `src/mid/persistencia/registro_da_migracao.h` e `.cpp` (novos) e `src/mid/persistencia/CMakeLists.txt` (o `.cpp` novo, e `nl_foundation_log` acrescentado ao `target_link_libraries` de `nl_mid_persistencia`, `src/mid/persistencia/CMakeLists.txt:29`, que hoje não o tem; o `nl_mid` já o linka, `src/mid/CMakeLists.txt:8`); `src/mid/persistencia/migracao_banco.cpp` (o desfecho e a chamada); testes: `falsa_copia.h` (também a falsa de `RelogioDaMigracao`), `tst_migracao_banco.cpp`, `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt` (o link do `tst_adaptadores_copia` com `nl_foundation_log`). No G, os dois arquivos de piso.

### 5.2 Contrato

- **Frente:** `class RegistroDaMigracao { virtual void registrar(const EventoDaMigracao& evento) noexcept = 0; };` e `struct EventoDaMigracao { TipoDoEvento tipo; QByteArray codigo; int versaoAnterior = 0; int versaoNova = 0; qint64 tabelas = 0; qint64 tamanhoBytes = 0; qint64 duracaoMs = 0; };` com `enum class TipoDoEvento { Fim, Recusa };`. Só inteiros e o código estável do `Erro`: nenhum campo de texto livre, nome, caminho, SHA-256 ou valor (C2; ADR-0005, seção 1). `OperacoesDaMigracao` ganha, por último, `RegistroDaMigracao& registro;`.
- **Quando:** um evento por chamada de `migrarBanco` que tomou as duas travas (passo 3), depois da soltura; a falha da segunda trava não registra evento, porque nada foi lido nem mudou: `Migrado` e `MigradoComAnteriorRetido` dão `Fim` (o segundo com `codigo` `migracao.anterior_divergente`); recusa dá `Recusa` com o código dela, k e N quando já lidos; `NadaAMigrar` não registra; recusa antes das travas (passos 0 a 2) não registra; exceção não registra (o `noexcept` da frente não muda o T3). `duracaoMs` por duas leituras de `RelogioDaMigracao::agoraMs()` (início e fim de `migrarBanco`); o instante é o carimbo UTC do próprio `Log`. A primeira leitura do relógio fica no topo de `migrarBanco`. Nível: `Aviso` para recusa e para fim com código (`migracao.anterior_divergente`); `Info` no resto. Se a migração gravou e só a soltura falhou, o evento é `migracao.recusa` com o código da soltura, e `versaoNova` e `tamanhoBytes` mostram que a troca aconteceu (coerente com a 6c3d).
- **Átomos (NF-32), em `registro_da_migracao.cpp`:** `nomeDoEvento(TipoDoEvento) -> std::string_view` (`migracao.fim`, `migracao.recusa`; `switch` sem `default`); `camposDoEvento(const EventoDaMigracao&) -> std::vector<nl::foundation::log::Campo>` (nomes `codigo`, `versaoAnterior`, `versaoNova`, `tabelas`, `tamanhoBytes`, `duracaoMs`; nenhum contém radical proibido de `redacao.cpp:93-97`); `allowlistDaMigracao()` (os seis com `Regra::Cru`); `catalogoDeEventosDaMigracao()`; e o adaptador `RegistroEmLog final : public RegistroDaMigracao`, sobre `nl::foundation::log::Log&`, que engole o erro de escrita do `Log` (o log não derruba a migração). Em `migracao_banco.cpp`: `eventoDoDesfecho(...)`, pura, e a chamada única no fim de `migrarBanco`.
- `tabelas` = tabelas do catálogo da cópia de k, 0 se a recusa vem antes da cópia; `versaoAnterior` e `versaoNova` = os lidos (`versaoNova` é a lida no plano), 0 antes da leitura; `tamanhoBytes` = `CopiaGerada.tamanho`, 0 antes da cópia; `duracaoMs` = diferença de duas leituras de `RelogioDaMigracao::agoraMs()` (início e fim de `migrarBanco`). `OperacoesDaMigracao` ganha, por último, `RelogioDaMigracao& relogio;` (frente com `virtual std::int64_t agoraMs() = 0;`), e o ajudante `operacoesDe` muda junto; não se usa o relógio que dá nome à cópia.

### 5.3 Testes

- **A falsa:** implementa `RegistroDaMigracao`, guardando cada evento como texto `<nome> codigo=<c> versaoAnterior=<k> versaoNova=<N> tabelas=<t> tamanhoBytes=<b> duracaoMs=<d>` numa lista `eventos` (fora do diário, para não mudar as asserções de diário de hoje).
- **`tst_migracao_banco`, slot novo `eventosSemCaminhoNomeOuValor` (nome do plano)**, linhas `migrado` (`realEmK1`, S12), `recusa_na_preservacao` (como `valor_alterado` do 6b2), `anterior_retido` (como `valor_alterado` do 6c3). **Primeira asserção:** a lista `eventos` juntada por `|`, com o texto exato esperado de cada linha (a coluna do esperado escreve `tamanhoBytes={tamanho}`; depois da chamada e antes da `QCOMPARE`, o slot troca `{tamanho}` pelo tamanho do arquivo da cópia que a falsa guardou no mundo, por um acessor `tamanhoDaUltimaCopia()` que o R acrescenta à falsa se ela não o tiver; nenhum número é fixado, o R já traz o esperado exato e o G não muda teste). Depois: nenhum evento contém `notalivre_produto`, `copia-`, `/`, o SHA-256 da cópia em hexadecimal nem um valor de linha da falsa (`alfa`).
- **`tst_adaptadores_copia`, slot novo `camposDoEventoSoDaAllowlist` (sem linhas):** um `Log` sobre `std::ostringstream` com `allowlistDaMigracao()` e `catalogoDeEventosDaMigracao()`, um evento `Fim` registrado pelo `RegistroEmLog`. **Primeira asserção:** a linha JSON tem os seis nomes de campo, e só eles (lidos pelo `QJsonDocument`); depois, `descartados()` igual a 0.

- Na falsa, `agoraMs` começa em 1000 e soma 7 por leitura; as três linhas esperam `duracaoMs=7`, e `tamanhoBytes={tamanho}` segue a E18. O link de `nl_foundation_log` em `tst_migracao_banco` e `tst_adaptadores_copia` entra no R6c4.

### 5.4 R6c4 e G6c4

- **R6c4:** os 2 slots; a falsa; a frente e o evento declarados; o ajudante com a frente; `registro_da_migracao.*` com `camposDoEvento` como esboço que devolve vazio e o adaptador que não registra; `migracao_banco.cpp` sem mudança. Esperado: **4 linhas vermelhas pela primeira asserção** (3 + 1).
- **Linha que nasceria verde, decidida aqui:** "nada a migrar não registra evento" nasceria verde (lista vazia no R e no G) e não vira linha. Entra como **asserção final** da linha existente `estadoDeAntesDecideAntesDaCopia` `nada_a_migrar` (`eventos` vazio), troca nomeada e autorizada aqui; não conta como linha vermelha, não pede sabotagem e não muda piso.
- **G6c4:** 5.2 inteira; tudo verde.

### 5.5 Parte 6c4b (Mid): o log não lança e o código vai filtrado (decisão 2 do CTO, 08/12/2026)

Parte nova, com R e G próprios. Não muda o desenho dos eventos da 6c4: fecha duas lacunas do `RegistroEmLog`.

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (só a frente `RelogioDaMigracao`, com `agoraMs()` `noexcept`).
- `src/mid/persistencia/registro_da_migracao.h` e `.cpp` (`codigoParaOLog` e o `try/catch` do `RegistroEmLog`).
- Testes: `falsa_copia.h` (a falsa de `RelogioDaMigracao`) e `tst_adaptadores_copia.cpp`.
- No G, e só no G: os dois arquivos de piso.

**Contrato:**
- **Relógio sem exceção:** `RelogioDaMigracao::agoraMs()` passa a ser `noexcept`; a falsa e todo adaptador dela também.
- **Log que não lança:** `RegistroEmLog::registrar` (já `noexcept` pela frente) envolve a escrita no `Log` em `try/catch(...)`. O log não derruba a migração. Só no G, sem teste: `bad_alloc` não se simula em unidade, e o commit diz isso.
- **Código filtrado (átomo puro, NF-32):** `codigoParaOLog(std::string_view) -> std::string`, chamado pelo `RegistroEmLog` antes de escrever. Só `[a-z0-9._]`, até 64 caracteres; string vazia passa vazia (o evento de sucesso tem `codigo` vazio). O que não cabe nisso vira `migracao.codigo_fora_do_catalogo`.

**Testes (`tst_adaptadores_copia`, sem linhas):**
- **Slot novo `frentesDoRegistroNaoLancam`:** compara o `noexcept` de `agoraMs` e o de `RegistroDaMigracao::registrar`. Esperado: `sim sim`.
- **Slot novo `codigoForaDoFormatoNaoVaiAoLog`:** uma `QCOMPARE` só, com as respostas de `codigoParaOLog` juntadas por `|`, na ordem: vazia (`""`, primeiro caso), `migracao.preservacao_divergente`, `sql.execucao`, `Senha123`, `copia.x/home/u` e 65 letras `a` seguidas. Esperado: `|migracao.preservacao_divergente|sql.execucao|migracao.codigo_fora_do_catalogo|migracao.codigo_fora_do_catalogo|migracao.codigo_fora_do_catalogo`.

**R6c4b e G6c4b:**
- **R6c4b:** os 2 slots novos; `agoraMs` ainda sem `noexcept`; `codigoParaOLog` como esboço que devolve o texto como veio. Esperado: as 2 linhas vermelhas pela primeira asserção.
- **G6c4b:** 5.5 inteira; tudo verde; os dois arquivos de piso (seção 8).

---

## 6. Para o 12b, em resumo

Os G citam a linha única e a linha de teste que a mata: D5 (a chamada de `conferirCopiaNaPasta` na pré-troca; `copiaTrocadaAntesDaTrocaNaoTroca`), D6 (a conferência de posse; `travaPerdidaAntesDaTrocaNaoTroca`), D7 (a comparação do valor da marca; `marcaDiferenteAntesDaTrocaNaoTroca`), D15 (a comparação de `ehDdlDoReal`; `ehDdlDoRealAceitaSoOsLiterais`). Os nomes desses quatro slots são os do plano 4.3 e não mudam.

## 7. Slots de integração

Nenhum no 6c: os adaptadores reais novos (`PosseSqlDasTravas`, `TrocaSqlNoTemporario`, `TrocaSqlNoReal`, `RegistroEmLog` sobre arquivo) e a composição real são provados no 8a, contra o servidor, nos 16 pares, com a sabotagem por valor errado nos slots de integração (lição do 6a3: o preparo de cada slot imprime o código do erro no `QVERIFY2`). As `slots:` ficam em 78.

## 8. Pisos, no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada nova conta linhas mais 2 (`initTestCase` e `cleanupTestCase`); entrada sem linhas conta 3; linha nova em entrada existente conta 1. **Base:** a do G6b2 (ESTIMADA hoje, nativo 2650 nas quatro distros, Flatpak 2368, `piso_suite` 532, `slots` 78). Se o CI do G6b2 corrigir, cada parte soma a partir do medido. `piso_suite` conta entradas de CTest que rodam no Flatpak; o executor confirma por script que `tst_adaptadores_copia` e `tst_migracao_banco` não têm guarda `NL_FLATPAK_BUILD` (ESTIMADO).

| Parte | Conta | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|
| 6c1 | `ehDdlDoRealAceitaSoOsLiterais` 3; `trocaSemLiteralDoParRecusaAntesDaCopia` 3; +3 linhas em `catalogoDoProdutoValidadoAntesDeTudo`; total +9 | 2659 | 2377 | 534 |
| 6c1b | +5 linhas em `catalogoDoProdutoValidadoAntesDeTudo` (`anterior_com_registro_a_mais`, `anterior_com_registro_a_menos`, `anterior_com_nome_fora_da_uniao`, `anterior_com_registro_duplicado`, `anterior_com_tabela_de_mesmo_prefixo`); a fronteira em `paginaConfere` não cria entrada; total +5 | 2664 | 2382 | 534 |
| 6c2 | `copiaApagada` 3; `copiaTrocada` 3; `travaPerdida` 2 + 2 = 4; `marcaDiferente` 4; `bancoRealTrocado` 4; `dadosDaTrocaGravadosNaMarca` 3; `dadosDaTrocaComInstanteDoServidor` 3; +2 linhas; total +26 | 2690 | 2408 | 541 |
| 6c2b | +1 linha em `bancoRealTrocadoAntesDaTrocaNaoTroca` (`versao_maior`); total +1 | 2691 | 2409 | 541 |
| 6c3 | `trocaUsaOLiteralDoPar` 5; `trocaDivergenteNaoApaga` 4; `conferenciaPosTrocaDivergenteRetemOAnterior` 4; `conferenciaPosTrocaAprovadaGravaOResultado` 3; `leituraDoPosTrocaFalhaSemResultado` 3; `erroNaTrocaReleOEstado` 3 + 2 = 5; `trocaSoComOLiteralDoPar` 3; `esperaDoRenameViraTrocaOcupada` 3; `esperaEsgotadaTemCodigoProprio` 1 (classe `tst_sql_validacao` registrada inteira, sem `initTestCase` novo nem entrada de CTest nova); +4 linhas em entradas existentes (`troca`, `troca_lanca`, `nome_trocado_depois_da_gravacao`, `marca_trocada_depois_da_gravacao`); total +35 | 2726 | 2444 | 549 |
| 6c3b | sem entrada nova; total +0 (pisos não mudam) | 2726 | 2444 | 549 |
| 6c3c | `resultadoRegravadoComOMesmoValorConfere` 3; `descarteFalhaDepoisDaTrocaMantemOResultado` 2 + 2 = 4; total +7 | 2733 | 2451 | 551 |
| 6c3d | `descarteFalhaDepoisDaTrocaMantemOResultado` +1 (`descarte_e_soltura_falham`); total +1 (`piso_suite` não muda) | 2734 | 2452 | 551 |
| 6c4 | `eventosSemCaminhoNomeOuValor` 3 + 2 = 5; `camposDoEventoSoDaAllowlist` 3; total +8 | 2742 | 2460 | 553 |
| 6c4b | `frentesDoRegistroNaoLancam` 3; `codigoForaDoFormatoNaoVaiAoLog` 3; total +6 (`piso_suite` +2) | 2748 | 2466 | 555 |

Os pisos só mudam no G, no fim; o R não toca `funcoes_esperadas_por_distro.txt` nem `piso_suite.txt`. A linha nova do cabeçalho entra **depois** da do 6b2 (ordem cronológica; lição T-b do G6b1).

## 9. Compilação e execução (trabalho pesado)

Vale a seção 8 da ordem do 6a, com as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo6c-<R|G>/<6c1|6c2|6c3|6c4>/` e os logs `/var/tmp/builds/claude-1000/nl3-1d-passo6c-<R|G>-<parte>.log`. **Compilar e rodar no host antes de devolver, R e G** (lição desta noite: o R6b1c existiu porque o R não compilou): `tst_migracao_banco`, `tst_prova_restauracao` (a falsa e a restauração mudam), `tst_adaptadores_copia`, `tst_estado_migracao` e `tst_escrita_no_banco` (linkam o Mid que muda), `tst_sql_validacao` (no 6c3, pelo `erros.cpp`), e `tests/integracao/banco/tst_copia_banco.cpp` só por `-fsyntax-only` com as flags do build (o host não roda a integração, mas pega a quebra de compilação antes do CI), sem janela, pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez. Não roda: build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

**Lições de escrita desta noite (valem para R e G):**
- `QCOMPARE` com lista ou chaves leva o argumento entre parênteses (`QCOMPARE(x, (QStringList{...}))`): a vírgula da lista quebra a macro.
- O que vai a `std::move` é `auto`, nunca `const auto` (`auto restaurada = ...; mid::descartar(std::move(*restaurada))`).
- Fixture que muda o catálogo muda todas as listas derivadas juntas (seção 2.3).
- Lista de veredictos misturados vai numa `QCOMPARE` só, com as respostas juntadas (seção 2.3).
- Linha que nasceria verde: preferir um cenário que a deixe vermelha pela primeira asserção; se não houver, ela fica, listada antes do push com o valor errado que a mata, para a sabotagem da P5 numa branch descartável nunca mergeada (seção 5.4).

## 10. Proibições

- Nada fora da lista da sua parte; arquivo fora dela que precise mudar volta ao CTO antes de ser tocado.
- Sem git que escreva (`add`, `commit`, `stash`, `checkout`, `restore`, `reset`, `clean`, `add -N`).
- SQL só literal (`Consulta::de`, `Ddl::de`); valor só por parâmetro; nenhum SQL montado em execução, nem o nome `nl_ant_` (NF-34 (c)).
- Sem DROP DATABASE; nenhum DROP no banco real nesta ordem (a limpeza do anterior é do passo 7); o único DDL no real é o RENAME do catálogo, pela `ehDdlDoReal`.
- Instante da troca só pelo `UTC_TIMESTAMP()` do servidor no comando; sem `NOW()`, sem relógio do app gravado no banco, sem fuso.
- Sem SHA-256, chave, senha, nome, caminho ou valor em parâmetro público da migração, em mensagem, em evento ou em log (C2, NF-18, ADR-0005).
- Sem `catch` que engula a exceção primária; sem trocar exceção por `std::expected`; sem soltar trava duas vezes.
- Códigos novos só os desta ordem: `migracao.trava_perdida`, `migracao.marca_divergente`, `migracao.banco_trocado`, `migracao.versao_mudou`, `migracao.troca_divergente`, `migracao.anterior_divergente` (aviso), `migracao.ddl_fora_da_lista`, `migracao.resultado_invalido`, `migracao.troca_ocupada`, `migracao.troca_incerta`, `migracao.codigo_fora_do_catalogo`.
- G não muda teste; nenhuma parte muda teste de parte anterior, exceto o que esta ordem nomeia (o ajudante `operacoesDe`, as fixtures de literais, as 12 trocas de esperado da 4.4, `textoDaMigracao` e as linhas novas em entradas existentes).
- Sem mutante, sem sabotagem fora da P5; sem `pkill -f`; nada pesado fora da trava; sem instalar nada (NF-05).
- Sem travessão nem meia-risca em código, comentário, mensagem ou relatório.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 11. Decisões do CTO nesta ordem

1. **Quatro partes.** Os literais e a validação (puros, com fixture grande), a pré-troca (frentes novas e a restauração da NL-3.1c), a troca (o único DDL no real) e os eventos (outra biblioteca) erram menos em pares separados; precedente do 6a e do 6b. Custo: 8 pushes.
2. **Os literais da troca e dos DROP do anterior moram no catálogo do produto**, conferidos no passo 0 pela função que a Foundation já tem; nenhum texto montado (DA-3.1d.4 e .7).
3. **As páginas do anterior são literais do catálogo, um registro por nome e por lugar (`paginasDoAnterior`)**, conferidas por texto contra as da entrada (só a tabela muda). Moram no catálogo, e não na `EntradaDeCopia`, porque `Consulta` não tem construtor padrão e um membro novo na entrada quebraria os agregados de hoje, inclusive os da integração. Alternativa recusada: montar `FROM nl_ant_<t>` em execução (NF-34 (c)).
4. **O literal do par é buscado antes da cópia (5c), para os dois bancos de trabalho**, e o lugar sai de `conferirLugares`: um catálogo sem o par recusa antes de escrever arquivo ou temporário, como a mudança de tipo no 6b2.
5. **Três frentes novas, uma por assunto e lado** (`PosseDasTravas`, `TrocaNoTemporario`, `TrocaNoReal`), mais a `RegistroDaMigracao`: `ConexaoDoBancoReal` está no teto, e o `DdlDoTemporario` é preso à lista do temporário por tipo. Fecha o item (r) da seção 11 do plano.
6. **Nenhuma sessão nem transação aberta no RENAME**, imposta pela falsa: a documentação do metadata lock (seção 1) diz que o RENAME esperaria; a falsa não tem esse lock, então a regra vira invariante dela. O 8a mede nas duas famílias.
7. **O valor da marca passa a viver no `BancoDeTrabalho`, e a conferência do arquivo sai de `abrirPassagem` sem duplicar a comparação** (L-17): a pré-troca e a prova usam a mesma linha, que segue sendo a âncora do M12; o D5 muta a chamada na pré-troca.
8. **Os laços de leitura do 6b2 recebem o leitor por parâmetro**, e a pós-troca usa os mesmos átomos: nenhum laço gêmeo novo (L-17, NF-32), e a dívida NL-I.443 encolhe de dois laços gêmeos para um.
9. **`MigradoComAnteriorRetido` é sucesso com aviso, e não recusa.** A troca já aconteceu e não se desfaz; devolver erro faria a interface e a CLI dizerem que nada mudou. O líder escolheu, na P7, que o app "avisa"; `avisoDaMigracao` dá o código `migracao.anterior_divergente` para o aviso. Muda a redação da DA-3.1d.18 ("o app devolve"): o main acerta o plano num commit de docs pelo technical-writer.
10. **A composição real (`OperacoesReaisDaMigracao`) vai ao 8a,** junto dos adaptadores provados no servidor; o 6c só compila os adaptadores. Fecha o "6c ou 8a" da seção 11 da ordem do 6a.
11. **Linhas depois de P6 ficam fora do `falhaEmCadaPassoDeixaOOriginal`**, que confere o real igual: lá só entra a falha do próprio RENAME, que acontece antes do efeito.
12. **A conferência pós-troca refeita na abertura (plano seção 2, P7, estado `AConferir`) é do passo 7**, que já cuida da abertura; o 6c entrega o átomo `conferenciaPosTroca` que ele chama.
13. **Campos do evento (decisão do CTO de 08/12/2026, seções 5.1 a 5.3).** `duracaoMs` vem de `RelogioDaMigracao::agoraMs()`, frente nova por último em `OperacoesDaMigracao`, e não do relógio da cópia; `tabelas`, `versaoAnterior`, `versaoNova`, `tamanhoBytes` e `duracaoMs` valem 0 antes do ponto que os fixa; pisos da 6c4 sem mudança.
14. **Log que não lança e código filtrado (decisão do CTO de 08/12/2026, seção 5.5).** O relógio é `noexcept`, o `RegistroEmLog` engole a falha de escrita (sem teste, por `bad_alloc` não se simular) e `codigoParaOLog` filtra o código antes do log.

## 12. O que fica fora do 6c

- **Passo 7:** a limpeza do anterior (DROP no real pelos `dropsDoAnterior`), a renomeação com R, a conferência pós-troca refeita na abertura (decisão 12).
- **8a:** a composição real, os adaptadores novos contra o servidor nos 16 pares, o RENAME com a conta de 8 privilégios, o metadata lock medido nas duas famílias (decisão 6), a sabotagem por valor errado nos slots de integração; o executável de integração não pode se chamar `tst_migracao_banco` (ordem do 6a, seção 11).
- **INBOX, Onda 9A (NL-I.443):** depois do G6c3, a dívida cita os laços de hoje com os nomes novos (`lerToda` no lugar de `lerTodaOrigem` e `lerTodaTemp`); o main acerta o texto do `TODO.md` no commit de docs do G6c3.
- **Documento (technical-writer, commit de docs à parte):** a redação da DA-3.1d.18 (decisão 9); a nota de que a emenda (f) do G4a entrou na 6c2.
- **Onda 8 e NL-3.8:** a tela e a saída da CLI para `avisoDaMigracao`.
- **Publicação a terceiros (ressalva 7 da segurança):** a versão que traz o 6c não chega a terceiros sem o rito inteiro da L-70, com a dupla validação manual em staging no lugar da Fase 2 (NF-17).
- **Retenção do anterior retido (ressalva 5 da segurança):** pendência pré-publicação NL-I.444 no `TODO.md`, já levada ao líder com o parecer do CLO; não bloqueia o 6c.
- **8a:** medir nas duas famílias o `SET SESSION lock_wait_timeout` preparado, o número 1205 da expiração e que o RENAME expirado não deixa efeito (E6).

## 13. Pontos para o líder

Nenhuma decisão desta ordem é do líder. As que tocam o que só ele decide já têm resposta dele e são só aplicadas aqui: a troca e a conferência são a Fase 3 ("Copiar, conferir, trocar (Recomendado)"); o segundo lugar é a P1 ("Segundo lugar para o original (Recomendado)"); a pós-troca que segura o anterior é a P7 ("Conferir após a troca e segurar (Recomendado)"); e a L-70 conta do primeiro dado real (Fase 0, "Primeiro dado real (Recomendado)"), que ainda não existe (plano 3.1), então o rito da NF-17 (b) não roda no 6c. A decisão 9 (sucesso com aviso) aplica o "avisa" da P7 e é reversível até o marco.

## 14. O que devolve

Relatório em até 6 linhas, por parte: as pastas e os logs; as linhas vermelhas no R e verdes no G; a conta dos pisos, com o script (só no G); a conferência das âncoras; os objetos do link de host; os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo6c.md`, com uma seção de desvios por parte.
