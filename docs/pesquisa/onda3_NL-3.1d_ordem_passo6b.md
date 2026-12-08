<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 6b da NL-3.1d, migração do temporário e preservação

Caetano (CTO), 07/12/2026, em modo autônomo do líder. Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, topo `968ec64` (G6a4, local). Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 1, passos 9 e 10; seção 2, P4 e P5; DA-3.1d.6; linha 6b da tabela da seção 6). Modelo de forma: a ordem do 6a (`onda3_NL-3.1d_ordem_passo6a.md`), com as emendas 3.5 a 5.7.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte, instância nova a cada parte. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas duas partes; `tech-lead` no 6b1 (mexe na restauração da NL-3.1c); `qa-engineer` no 6b2. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md, AUDITORIAS.md).

**O passo sai em duas partes, em série, cada uma com R e G próprios** (decisão 1 da seção 10):

| Parte | Camada | Assunto |
|---|---|---|
| 6b1 | Mid | a união das tabelas de todas as versões no descarte, no resto e na recolha do segundo nome (seção 11 da ordem do 6a; ressalva 8 do CISO; nota da T4) |
| 6b2 | Mid | passos 9 e 10: o plano de preservação antes da cópia, a migração do temporário de k para N, a estrutura de N, a preservação numa transação nova, P4 e P5 |

O executor faz **só a parte que o main mandar** e para. O 6b2 começa depois do G6b1 commitado e verde. O 6b1 espera o G6a4 verde no CI.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita.

---

## 0. Leia antes, e pare se a ordem divergir do código

**No plano, leia inteiras:** seção 1 (passos 6 a 10 e o parágrafo final), seção 2 (P2 a P5), DA-3.1d.4, .6, .8 e .16, a linha 6b da seção 6 e o parágrafo "Ordem de serviço de cada executor".

**Na ordem do 6a:** seções 3.2 (T3 e T4), 9, 11 e 13, e as emendas 3.5 a 5.7 inteiras (cada linha do R alcança o caso que nomeia; G não muda teste; pisos só no G).

**No código:**
- 6b1: `src/mid/persistencia/copia_seguranca.cpp` (a classe `Restauracao`, `alvo_`, as chamadas de `prepararTemporario` e `recolherOutroNome`); `banco_temporario.h` e `.cpp` (`decidirResto`, `dropsDoResto`, `prepararTemporario`, `recolherOutroNome`, `conferirLiteraisDoDescarte`); `restauracao.h`; `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp`; `tests/unit/mid/persistencia/falsa_copia.h` e `tst_prova_restauracao.cpp`; `tools/mutacao/mutante_copia.sh:75-140`.
- 6b2: `src/mid/persistencia/migracao_banco.cpp` inteiro; `conferencia_ao_vivo.h` e `.cpp`; `comparacao_de_linhas.h`; `src/foundation/sql/include/nl/foundation/sql/copia_preservacao.h` (inteiro) e `copia_catalogo.h` (`conferirCompletude`); `adaptadores_copia.h` e `operacoes_copia_temporario.cpp` (`SessaoSqlDeEscrita::migrarAsPrimeiras`); a falsa (`SessaoEscritaFalsa::migrarAsPrimeiras`, `SessaoLeituraFalsa::lerPagina`, `leituraConsistente`); `tst_migracao_banco.cpp` inteiro.

**Lição (a) dos passos 1 a 6a.** Se algo desta ordem contradiz o plano ou o código (nome, assinatura, número de linha, arquivo), **pare antes de escrever** e devolva a divergência ao main, com arquivo e linha. **Lição do 6a3 e do 6a4:** antes de escrever cada linha do R, confira contra o código do G anterior que o cenário da linha chega ao caso que o nome dela diz; linha que não chega volta ao CTO antes do push.

**Leis que disparam:** NF-02 (Mid em `src/mid/persistencia` e no cabeçalho público do Mid; nenhum diretório novo; cabeçalho público não inclui privado), NF-03, NF-04, NF-07, NF-09, NF-10, NF-17 (o descarte apaga a cópia do dado do usuário deixada no servidor; não há instalação com dado real, então o rito da L-70 não roda, plano 3.1), NF-18, NF-19 (a preservação compara valores sem converter dinheiro, pela regra `mesmoValor` da Foundation), NF-25, NF-32, NF-33, NF-34 (c). L-17, L-35, L-36, L-45.

**Não disparam, conferidas:** NF-05 (nada a baixar); NF-06, NF-29, NF-30 (nenhum certificado, senha ou segredo); NF-12 (nenhum mutante novo; os do 12b só ganham registro de linha, seção 5.4).

---

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

Sem pesquisa web nova: as regras da preservação são as da DA-3.1d.6, já pesquisadas no passo 2 e implementadas puras na Foundation. Leituras de código desta ordem, FATO por leitura no `968ec64`:

- **O descarte de hoje só conhece cat(k).** `Restauracao` monta `alvo_{BancoReservado::Primeiro, catalogo.tabelas}` (`copia_seguranca.cpp:308`), e o preparo e a recolha usam `nomesDasTabelas(catalogo_)` e `catalogo_.tabelas` (`:362`, `:369`). Depois do passo 9, o temporário tem as tabelas de N; uma tabela só de N não tem entrada no alvo, e `dropsDoResto` devolve `copia.descarte_incompleto` sem apagar nada (`banco_temporario.h:77-80`): a cópia do dado do usuário ficaria no servidor. O mesmo resto morto em P4 ou P5 faz `decidirResto` dar `Recusar` na abertura seguinte e prende a migração (`copia.banco_temporario_ocupado`). Decisão 2.
- **A falsa recria o temporário a cada `migrarAsPrimeiras`.** `SessaoEscritaFalsa::migrarAsPrimeiras` monta as tabelas a partir de `origem` com linhas vazias (só a `nl_migracao` ganha linhas) e substitui `tempDe(banco_)->tabelas`. Uma segunda chamada, a do passo 9, apagaria as linhas restauradas e toda preservação reprovaria por linha a menos. Decisão 5.
- **`gerarCopia` e a restauração não precisam mudar no 6b2:** a migração do temporário usa a frente `DdlDoTemporario::abrirSessaoDeEscrita` e `SessaoDeEscrita::migrarAsPrimeiras(N)`, a mesma que a restauração usa com k (`copia_seguranca.cpp:413`); o adaptador real aplica as N primeiras embutidas pelo migrador da NL-3.1b (`operacoes_copia_temporario.cpp:284-296`), que pula as já aplicadas.
- **`abrirSessaoDoReservado`** mora no namespace anônimo de `conferencia_ao_vivo.cpp` (`:103`) e devolve `migracao.conferencia_ao_vivo_divergente` com o nome errado; `erroSessaoFora` mora no anônimo de `copia_seguranca.cpp:52`. Decisão 7.
- **Laços de paginação sem guarda de progresso:** a dívida registrada no `363c58d` (geração, prova, C1) passa a cobrir também os três laços novos da preservação (dois em `preservarTabela`, um em `preservarNlMigracao`; seção 9, NL-I.443).

---

## 2. Parte 6b1 (Mid): a união das tabelas no descarte, no resto e na recolha

### 2.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp`: o campo `tabelasDoDescarte` (por último em `CatalogoDeCopia`), `uniaoDasTabelas`, `tabelasParaDescarte`, a sobrecarga de `nomesDasTabelas` sobre um `span`, e o preenchimento do campo em `catalogoDeCopiaDaVersao`.
- `src/mid/persistencia/copia_seguranca.cpp`: só as três leituras do catálogo da `Restauracao` (`alvo_`, o preparo e a recolha), que passam a `tabelasParaDescarte(catalogo)`.
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` e o `foreach` dele: 1 slot novo.
- `tests/unit/mid/persistencia/tst_migracao_banco.cpp` e o `foreach` dele: 1 slot novo.
- `tests/unit/mid/persistencia/falsa_copia.h`: só um auxiliar `entradaNovos()` (a `EntradaDeCopia` de `t_novos`, cópia de `entradaItens()` com o nome trocado e os dois DROP literais `"DROP TABLE " NL_NOME_DO_TEMPORARIO ".t_novos"` e `"DROP TABLE " NL_NOME_DO_TEMPORARIO2 ".t_novos"`), sem mudar o que os slots de hoje usam.
- `tools/mutacao/mutante_copia.sh`: só âncora de `copia_seguranca.cpp` que deixar de aparecer exatamente 1 vez.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 2.2 Contrato

- **U1, campo.** `std::vector<EntradaDeCopia> tabelasDoDescarte;` por último em `CatalogoDeCopia`, com o comentário "Tabelas que o descarte, o resto e a recolha conhecem: a união de todas as versões do produto, um registro por nome (NL-3.1d, 6b1). Vazio é recusado com copia.catalogo_invalido antes de qualquer trava, sem cair para as tabelas da cópia."
- **U2, átomos (NF-32), em `catalogo_copia_produto`:**
  - `[[nodiscard]] std::vector<EntradaDeCopia> uniaoDasTabelas(const CatalogoDeCopia& produto);`: as entradas do produto, na ordem dele, só a primeira de cada nome.
  - `[[nodiscard]] Resultado<std::span<const EntradaDeCopia>> tabelasParaDescarte(const CatalogoDeCopia& catalogo);`: devolve `tabelasDoDescarte`. Vazio dá `copia.catalogo_invalido`, sem cair para `tabelas`. A sobrecarga `const CatalogoDeCopia&&` fica `= delete`.
  - `std::vector<QByteArray> nomesDasTabelas(std::span<const EntradaDeCopia> tabelas);`: o laço único; a versão de hoje, sobre `CatalogoDeCopia`, passa a chamá-la com `catalogo.tabelas` (nenhum laço gêmeo).
- **U3, `catalogoDeCopiaDaVersao`** preenche `tabelasDoDescarte = uniaoDasTabelas(produto)`. `catalogoDoProduto` também preenche `tabelasDoDescarte = uniaoDasTabelas(catalogo)`.
- **U4, `Restauracao`:** `restaurar` (`copia_seguranca.cpp:640`) chama `tabelasParaDescarte` antes de qualquer trava e de qualquer DDL, logo depois da conferência do nome reservado, e recusa ali. A `Restauracao` recebe o span já aprovado. `alvo_` recebe `tabelasParaDescarte(catalogo)`; o preparo e a recolha recebem `nomesDasTabelas(alvo_.tabelas)` e `alvo_.tabelas`, o span aprovado em `restaurar`; nenhum caminho de descarte, resto ou recolha lê `catalogo_.tabelas`, e `tabelasParaDescarte` não é chamada de novo. `conferirLiteraisDoDescarte` passa a valer sobre a união (já roda dentro de `prepararTemporario`). A prova (`conferir`) e a geração seguem com `catalogo.tabelas`. Os catálogos de teste preenchem o campo (§2.3).

  `AlvoDoDescarte::tabelas` é `std::span` (`banco_temporario.h:54`): não copia nada, só aponta para `tabelasDoDescarte` do catálogo passado à `Restauracao`. A `Restauracao` já guarda o catálogo por referência (`copia_seguranca.cpp:522`). O `BancoDeTrabalho` copia o alvo junto com o span (`restauracao.h:48`), então o catálogo tem de viver mais que a `Restauracao` e mais que todo `BancoDeTrabalho` saído dela. Em `passosDeEstado`, isso vale para o `catalogoK` local, que dura o fluxo inteiro. É proibido passar um catálogo temporário. Para que o compilador barre isso, entra em U2 a sobrecarga `std::span<const EntradaDeCopia> tabelasParaDescarte(const CatalogoDeCopia&&) = delete;`. Ela não muda nenhum piso, porque não ganha teste próprio.
- **U5, regra que fica:** a ordem dos DROP é a do catálogo, a marca por último, e só tabela presente no resto sai (`dropsDoResto`); a união não acrescenta DROP de tabela ausente.
- **U6.** Resto nosso, isto é, temporário com a nossa marca deixado por descarte anterior que falhou: a abertura seguinte o esvazia com a união, pelo `prepararTemporario`, e segue. Não recusa por `copia.banco_temporario_ocupado`; essa recusa fica só para temporário sem a nossa marca. Quem prova é `resto_de_n_no_primeiro` e `resto_de_n_no_segundo`.

### 2.3 Testes

**Unidade, `tst_prova_restauracao`, slot `descarteLevaAsTabelasDeOutraVersao`** (entrada nova de CTest), 5 linhas. O catálogo é `catalogoDeTeste()` com `tabelasDoDescarte = {entradaItens(), entradaMigracao(), entradaNovos()}`. A primeira asserção de cada linha é o diário.

| Linha | Cenário | Esperado |
|---|---|---|
| `escopo_com_tabela_de_n` | o corpo de `comBancoDeTrabalho` acrescenta `t_novos` (vazia) ao temporário e devolve sucesso | diário com `ddl:DROP TABLE notalivre_restauro.t_novos` antes do DROP da `nl_restauro_marca`; depois `<ok>`, `nomesTemp()` vazio e `travas` vazio |
| `resto_de_n_no_primeiro` | `temp` começa com a marca, `t_itens` e `t_novos`, charset e collation da criação | diário com `ddl:DROP TABLE notalivre_restauro.t_novos` antes de `sessao:abrir`; depois `<ok>` |
| `resto_de_n_no_segundo` | o primeiro nome está preso (`temp:criar_preso`), o preparo escolhe o segundo, e `temp2` começa com a marca e `t_novos` | diário com `ddl:DROP TABLE notalivre_restauro2.t_novos`; depois `<ok>` |
| `recolha_de_n_no_segundo` | o primeiro nome é o escolhido; `temp2` tem a marca e `t_novos` | diário com `ddl:DROP TABLE notalivre_restauro2.t_novos` e `ddl:DROP TABLE notalivre_restauro2.nl_restauro_marca`; restauração aceita, descarte aceito, travas vazias. Nasce vermelha |

Vermelhas no R pela primeira asserção (hoje: `copia.descarte_incompleto`, `copia.banco_temporario_ocupado` e nenhum DDL no segundo).

**Unidade, `tst_migracao_banco`, slot `descarteDaVersaoLevaAUniao`** (entrada nova), 2 linhas, sobre `catalogoDeCopiaDaVersao(produto, 1)`; a primeira `QCOMPARE` é o texto dos nomes de `tabelasDoDescarte`, separados por espaço:

| Linha | Produto | Esperado |
|---|---|---|
| `nome_em_duas_faixas` | `t_itens` em 1..1 e em 2..máx, `nl_migracao` em 1..máx, duas migrações | `t_itens nl_migracao` |
| `tabela_so_de_n` | `catalogoDeTeste()` mais `entradaNovos()` com `versaoInicial = 2` | `t_itens nl_migracao t_novos` |

Vermelhas no R (o esboço deixa o campo vazio).

A fixture de `geracaoUsaOCatalogoDoNDoBanco` usa `entradaNovos()` com `versaoInicial = k + 1` (R6b1b).

### 2.4 R6b1 e G6b1

- **R6b1:** os 2 slots e o auxiliar da falsa; o campo declarado; `uniaoDasTabelas` como esboço que devolve o vetor vazio; `tabelasParaDescarte` como esboço que devolve `catalogo.tabelas`; a sobrecarga de `nomesDasTabelas` completa (refatoração sem mudança, coberta pelos slots de hoje); `copia_seguranca.cpp` sem mudança. `descarteLevaAsTabelasDeOutraVersao` / `descarte_sem_uniao_recusa`: `catalogoDeTeste()` com `tabelasDoDescarte` vazio; primeira asserção `copia.catalogo_invalido`; depois nenhum `ddl:` e nenhum `trava:` no diário. Nasce vermelha. As fixtures `catalogoDeTeste()` (`falsa_copia.h:266` e `tst_copia_banco.cpp:322`) e o catálogo de `falsa_copia.h:957` passam a fazer `tabelasDoDescarte = tabelas`, por cópia explícita, sem `uniaoDasTabelas`. Esperado: 7 linhas vermelhas pela primeira asserção; 4 funções `initTestCase`/`cleanupTestCase` verdes; os 92 da prova e os do `tst_migracao_banco` de hoje verdes; portões de contagem vermelhos.
- **Conferência dos esboços:** o relatório cita arquivo:linha dos dois esboços; o main confere no blob antes do push (NF-09).
- **G6b1:** U1 a U5; tudo verde; as âncoras do `mutante_copia.sh` conferidas por script (cada `ANTIGOS[i]` exatamente 1 vez); os 19 pares mortos.

---

## 3. Parte 6b2 (Mid): passos 9 e 10

### 3.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/persistencia/migracao_banco.cpp`: o plano de preservação no passo 5, P4 e P5, o corpo do temporário estendido, e o fim do fluxo depois do passo 10.
- `src/mid/persistencia/preservacao_do_temporario.h` e `.cpp` (novos, privados): os átomos dos passos 9 e 10 (3.2).
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h`: o campo `padroesDasColunasNovas` (por último em `CatalogoDeCopia`).
- `src/mid/persistencia/catalogo_copia_produto.cpp`: só a conferência da S1 em `tabelasParaDescarte` e a da S2 em `catalogoDeCopiaDaVersao` (emendas à U2, 3.2).
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp`: só a linha `uniao_velha_recusa` em `descarteLevaAsTabelasDeOutraVersao` (3.3).
- `src/mid/persistencia/banco_temporario.h` e `.cpp`: `erroSessaoFora` movida verbatim de `copia_seguranca.cpp` (declarada no cabeçalho), e o átomo `abrirLeituraDoReservado` (decisão 7).
- `src/mid/persistencia/copia_seguranca.cpp`: só a retirada da definição de `erroSessaoFora` (as chamadas ficam iguais).
- `src/mid/persistencia/conferencia_ao_vivo.cpp`: só a troca do corpo de `abrirSessaoDoReservado` por `abrirLeituraDoReservado`, com `copia.sessao_fora_do_temporario` mapeado para `migracao.conferencia_ao_vivo_divergente` (o comportamento da 5.5 item 2 não muda).
- `src/mid/persistencia/CMakeLists.txt`: o `.cpp` novo.
- `tests/unit/mid/persistencia/tst_migracao_banco.cpp` e o `foreach` dele: a linha `literal_da_segunda_faixa_recusa` em `descarteDaVersaoLevaAUniao`, 4 slots novos, linhas em entradas existentes (3.3), a troca do esperado de `conferenciaAoVivoIgualSegueAoPasso9` e a fixture das duas linhas de `geracaoUsaOCatalogoDoNDoBanco` (decisão 6).
- `tests/unit/mid/persistencia/falsa_copia.h`: só os comportamentos da decisão 5, todos opt-in, sem mudar o que os slots da prova usam.
- `tools/mutacao/mutante_copia.sh`: só âncora de `copia_seguranca.cpp` que deixar de aparecer exatamente 1 vez.
- O R6b2 toca também `src/mid/CMakeLists.txt` (o `.cpp` novo) e o `foreach` de `tests` (os slots novos); no ramo `if (lanca)` de `travasNaOrdemESoltasNoInverso`, `QVERIFY(lancou)` vem antes do `QCOMPARE` das travas, para `preservacao_lanca` nascer vermelha pela primeira asserção (decisão do CTO).
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 3.2 Contrato

| Passo | O que faz | Recusa |
|---|---|---|
| 5c | depois de `catalogoK` e do anterior conhecido, e antes de P1: `catalogoN = catalogoDeCopiaDaVersao(produto, N)` e `planoDePreservacao(entradasDoCatalogo(produto), ParVersoes{k, N}, produto.padroesDasColunasNovas)` | os da Foundation, como vieram (`migracao.mudanca_nao_suportada`, `copia.catalogo_invalido`); nenhum arquivo, nenhum DDL, nenhum P1 |
| 6 a 8 | como no 6a4 | como no 6a4 |
| 9 | dentro do corpo de `comBancoDeTrabalho`, depois de `conferirAoVivo`: observador `P4`; `migrarTemporarioParaN` | `copia.sessao_fora_do_temporario`; os da migração, como vieram |
| 10 | observador `P5`; `conferirPreservacao`, numa `origem.leituraConsistente` nova (ressalva c do Narciso) | os de `conferirCompletude`, como vieram; `migracao.preservacao_divergente`; os da leitura |
| fim do 6b | preservação aprovada: o 6c ainda não existe | `migracao.nao_implementado` (some no 6c) |

**Átomos (NF-32), com estes nomes:**
- Em `migracao_banco.cpp`: `planoDaMigracao(const CatalogoDeCopia& produto, int versaoK, const CatalogoDeCopia& catalogoK) -> Passo<PlanoDaMigracao>` (passo 5c, chamada depois de `catalogoK`, que ela recebe pronto) (passo 5c; `PlanoDaMigracao` leva `catalogoN`, as regras e o par); `migracaoDoTemporario(banco, operacoes, plano, observador) -> Resultado<void>` (passo 9: observador `P4` e `migrarTemporarioParaN`, nada mais); `preservacaoDoTemporario(banco, operacoes, plano, observador) -> Resultado<void>` (passo 10: observador `P5` e `conferirPreservacao`, nada mais); `corpoDoTemporario(...)`, o corpo de `comBancoDeTrabalho`, só encadeia `provaEConferenciaAoVivo`, `migracaoDoTemporario` e `preservacaoDoTemporario`. O primeiro erro devolve na hora, sem lógica própria, no papel de orquestração que `passosDeEstado` já tem (emenda do tech-lead à 0db9940).
- Em `preservacao_do_temporario.cpp`: `migrarTemporarioParaN(BancoDeTrabalho&, DdlDoTemporario&, std::size_t n) -> Resultado<void>` (abre a sessão de escrita do reservado, confere o nome dela com `erroSessaoFora`, chama `migrarAsPrimeiras(n)`); `conferirPreservacao(BancoDeTrabalho&, LeituraDaOrigem&, ConsultaDoTemporario&, const PlanoDaMigracao&) -> Resultado<void>` (só o `leituraConsistente` e a sequência dos três abaixo); `conferirEstruturaEmN` (lê o temporário, tira a `nl_restauro_marca`, `conferirCompletude` sobre as entradas de `catalogoN`; temporário ausente dá `copia.estrutura_divergente`); `preservarTabela` (uma regra: `EmKEEmN` lê, página a página pela chave, a página do real pela entrada de cat(k) e a do temporário pela de cat(N), e chama `conferirPaginaPreservada` em cada par até as duas acabarem juntas, uma acabar antes dá `migracao.preservacao_divergente`; `SoEmN` lê só a primeira página do temporário e a confere contra `Linhas{}`); `preservarNlMigracao` (lê a `nl_migracao` inteira dos dois lados e chama `conferirNlMigracaoPreservada`).
- Em `banco_temporario.cpp`: `abrirLeituraDoReservado(BancoDeTrabalho&, ConsultaDoTemporario&) -> Resultado<std::unique_ptr<SessaoDeLeitura>>` (abre e confere o nome; fora dá `copia.sessao_fora_do_temporario`), usado pela preservação e pela C1.

**Emendas à U2 da parte 6b1 (ressalvas S1 e S2 do CTO, 08/12/2026).** A U2 está na seção 2.2 (6b1). A 6b2 acrescenta a ela:
- S1. Em U2, `tabelasParaDescarte` passa a conferir, antes de devolver o span, que cada entrada de `catalogo.tabelas` tem na união uma entrada do mesmo nome, com os dois DROP literais iguais. Faltar o nome ou divergir o literal dá `copia.catalogo_invalido`. Compara só nome e DROP (o `comInsercaoTrocada`, tst_copia_banco.cpp:532, troca só o INSERT e segue verde; o INSERT não entra no descarte).
- S2. `catalogoDeCopiaDaVersao` passa a chamar `conferirLiteraisDoDescarte(produto.tabelas)` antes de montar a união, e devolve o erro dela como veio. `catalogoDoProduto` fica de fora (não devolve erro; a conferência da S1 em restaurar o cobre).

**Regras de todos os caminhos:** nenhum DDL no banco real; o temporário sai em todo caminho, inclusive com exceção, e sai com as tabelas de N (6b1); as travas saem na ordem inversa (`restauro`, `migrando`, `base`); a cópia em arquivo publicada fica; `P1` a `P5` aparecem na ordem, e só até o passo em que o fluxo parou; exceção de qualquer frente segue o T3 (limpeza na mesma ordem do erro, `catch (...)` e `throw;`, secundária engolida só no seu `try`); a preservação nunca reusa o snapshot da C1.

Textos (NF-18), sem nome de tabela, coluna ou valor: `migracao.preservacao_divergente` sai sempre com o texto fixo da Foundation, "a cópia migrada não preserva as linhas do banco" (`copia_preservacao.cpp:26`); `copia.estrutura_divergente` sai com o texto da Foundation como veio, e no temporário ausente, o único criado no Mid, o texto é "banco temporário ausente na conferência da migração". O Mid não monta outro texto para esses dois códigos.

### 3.3 Testes (`tst_migracao_banco`; slot novo é entrada nova de CTest)

| Slot | Linhas | Esperado |
|---|---|---|
| `migracaoPreservaIdDeLinha` (nome do plano) | `k1_para_n2` (mesma estrutura), `coluna_nova_com_padrao` (`t_itens` ganha `nota` em 2, com padrão declarado em `padroesDasColunasNovas`; a falsa acrescenta a coluna e o padrão na migração), `tabela_nova_vazia` (`entradaNovos()` com `versaoInicial = 2`; a falsa cria `t_novos` vazia) | **primeira asserção:** índices `ponto:P3` < `ponto:P4` < a última `sessao:migrar:2` < `ponto:P5`; depois `migracao.nao_implementado`, `nomesTemp()` vazio, `travas` vazio |
| `preservacaoDivergenteNaoTroca` | `valor_alterado`, `linha_a_menos`, `linha_a_mais`, `coluna_nova_fora_do_padrao`, `tabela_nova_com_linha`, `nl_migracao_linha_antiga_mudada` (cada uma pela alteração da falsa na migração para N), `mudanca_de_tipo` (`t_itens` em 2 com `nome` de outro tipo) | **primeira asserção:** o código: `migracao.preservacao_divergente` nas seis primeiras, `migracao.mudanca_nao_suportada` na última; depois, nas seis, `nomesTemp()` vazio, `travas` vazio e nenhum `ddl:` com `notalivre_produto`; na última, nenhum `ponto:P1` e nenhum `arquivo:novo` (o plano recusa antes da cópia) |
| `preservacaoLeORealNumaTransacaoNova` (nome do plano) | sem linhas | **primeira asserção:** depois de `ponto:P5` há exatamente um `origem:transacao:inicio`, e todo `origem:pagina:` depois de `ponto:P5` fica entre ele e o `origem:transacao:fim` seguinte; depois, 3 `origem:transacao:inicio` no diário inteiro (geração, C1, preservação) e `migracao.nao_implementado` |
| `estruturaDeNConferida` | `coluna_de_n_ausente` (a falsa não acrescenta a `nota` declarada em N), `tabela_de_n_ausente` (a falsa não cria `t_novos`) | o código de `conferirCompletude`: `copia.coluna_divergente` e `copia.estrutura_divergente`; `nomesTemp()` vazio; `travas` vazio |
| `falhaEmCadaPassoDeixaOOriginal` (existente) | +2: `migracao_do_temporario` (a falsa falha só na segunda chamada de `migrarAsPrimeiras`), `preservacao` (o observador põe `origem:pagina` em `falhas` em `ponto:P5`) | `teste.falha.sessao:migrar` e `teste.falha.origem:pagina`; as asserções de hoje da entrada (cópia publicada, temporário descartado, real igual, travas soltas), com as duas linhas na lista de cópia publicada |
| `travasNaOrdemESoltasNoInverso` (existente) | +1: `preservacao_lanca` (o observador põe `origem:pagina` em `lancar` em `ponto:P5`; `realEmK1`) | travas do diário: `trava:base:travar trava:migrando:travar trava:base:travar trava:base:destravar trava:base:travar trava:restauro:travar trava:base:destravar trava:restauro:destravar trava:migrando:destravar trava:base:destravar`; sai a exceção "lançou de propósito"; `travas` vazio. O prefixo até `ponto:P5` é copiado do diário real do G6a4 em `conferenciaAoVivoIgualSegueAoPasso9`; o rabo fixo é `trava:restauro:destravar trava:migrando:destravar trava:base:destravar`. Se o diário real não cumprir a ordem inversa e a regra de não soltar duas vezes, o executor para e reporta. |
| `conferenciaAoVivoIgualSegueAoPasso9` (existente, sem linhas) | troca do esperado (seção 11 da ordem do 6a) | **primeira asserção nova:** `ponto:P4` depois de `ponto:P3`, e `sessao:migrar:2` depois de `ponto:P4`; o resto como hoje |
| `descarteLevaAsTabelasDeOutraVersao` (existente da 6b1, `tst_prova_restauracao`; linha nova, S1) | `uniao_velha_recusa`: `catalogoDeTeste()`; troca depois o DROP do primeiro nome de `t_itens` em `tabelas` e deixa a união como está | **primeira asserção:** `copia.catalogo_invalido`; depois, nenhum `ddl:` e nenhum `trava:` no diário |
| `descarteDaVersaoLevaAUniao` (existente da 6b1, `tst_migracao_banco`; linha nova, S2) | `literal_da_segunda_faixa_recusa`: `t_itens` em duas faixas, com o DROP da segunda trocado para outro banco | `copia.catalogo_invalido` |

**Linhas que seguem até o fim do fluxo e precisam continuar verdes no G6b2** (conferir contra o código do G6b2 antes do commit): `um_lugar_ocupado_segue`, `um_lugar_ocupado_nao_le_o_agora`, `anteriorConhecidoForaDaCopia` (2), `geracaoUsaOCatalogoDoNDoBanco` (2, com a fixture da decisão 6). Nas quatro primeiras a estrutura de k e de N é a mesma, e a falsa da decisão 5 leva as linhas restauradas e acrescenta a linha N da `nl_migracao`.

**Para o 12b (só registro):** o G6b2 cita no relatório a linha exata da chamada de `conferirPaginaPreservada` em `preservarTabela` e a do `leituraConsistente` de `conferirPreservacao`, cada uma única no arquivo, e as linhas que as matam (`valor_alterado` e `preservacaoLeORealNumaTransacaoNova`).

### 3.4 R6b2 e G6b2

- **R6b2:** os 4 slots novos e as 5 linhas novas (as 3 da 6b2 mais as 2 de S1 e S2); a troca do esperado de `conferenciaAoVivoIgualSegueAoPasso9`; a fixture da decisão 6; a falsa da decisão 5; o campo `padroesDasColunasNovas` declarado; `preservacao_do_temporario.h` e `.cpp` com `migrarTemporarioParaN` e `conferirPreservacao` como esboços que devolvem `migracao.nao_implementado` sem chamar frente; `migracao_banco.cpp`, `banco_temporario`, `copia_seguranca.cpp` e `conferencia_ao_vivo.cpp` sem mudança. Esperado: 18 linhas vermelhas pela primeira asserção (3 + 7 + 1 + 2 + 2 + 1 + as 2 linhas de S1 e S2) mais `conferenciaAoVivoIgualSegueAoPasso9`; 8 funções `initTestCase`/`cleanupTestCase` verdes; as linhas do 6a de hoje verdes (inclusive as duas de `geracaoUsaOCatalogoDoNDoBanco` com a fixture nova); a prova 92/92 com a falsa nova.
- **Linhas que nascem verdes:** nenhuma prevista. Se alguma nascer verde, vai listada antes do push para a sabotagem da P5, com o valor errado que a mata.
- **Conferência dos esboços:** arquivo:linha de cada esboço no relatório; o main confere no blob antes do push (NF-09).
- **G6b2:** 3.2 inteira; tudo verde; os 19 pares da cópia mortos; as âncoras conferidas por script.
- **Fixture antiga (R6b1d):** A fixture de `restoComMarcaEParteDoCatalogoApagadoPorTabela` espelha `tabelas` em `tabelasDoDescarte` (R6b1d). O G6b2 confere que as 3 linhas de literal e de entrada seguem recusando pelo caminho de antes, e não pela S1.

---

## 4. Slots de integração

Nenhum no 6b: o fluxo contra o servidor é o 8a, que traz a sabotagem por valor errado nos slots de integração (a lição do 6a3: o preparo de cada slot imprime o código do erro no `QVERIFY2`, `inserida ? "..." : situacao(inserida).constData()`). As `slots:` ficam em 78.

## 5. Pisos, no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`, como na seção 7 da ordem do 6a. **Base:** a medida no CI do G6a4 (ESTIMADA hoje: nativo 2613 nas quatro distros, Flatpak 2331, `piso_suite` 526, `slots` 78). Se o CI do G6a4 corrigir, cada parte soma a partir do medido.

| Parte | Conta | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|
| 6b1 | `descarteLevaAsTabelasDeOutraVersao` 5 + 2 = 7; `descarteDaVersaoLevaAUniao` 2 + 2 = 4; total +11 | 2624 | 2342 | 528 |
| 6b2 | `migracaoPreservaIdDeLinha` 3 + 2 = 5; `preservacaoDivergenteNaoTroca` 7 + 2 = 9; `preservacaoLeORealNumaTransacaoNova` 1 + 2 = 3; `estruturaDeNConferida` 2 + 2 = 4; +2 em `falhaEmCadaPasso` e +1 em `travasNaOrdem`; +2 de S1 e S2 (uma linha em cada entrada da 6b1); total +26 | 2650 | 2368 | 532 |

Os pisos só mudam no G, no fim; o R não toca `funcoes_esperadas_por_distro.txt` nem `piso_suite.txt`.

## 6. Compilação e execução (trabalho pesado)

Vale a seção 8 da ordem do 6a, com as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo6b-<R|G>/<6b1|6b2>/` e os logs `/var/tmp/builds/claude-1000/nl3-1d-passo6b-<R|G>-<parte>.log`. Linkar e rodar no host, sem janela: 6b1 `tst_prova_restauracao` e `tst_migracao_banco`; 6b2 `tst_migracao_banco` e `tst_prova_restauracao` (a falsa mudou). Tudo pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez. Não roda: build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 7. Proibições

- Nada fora da lista da sua parte; arquivo fora dela que precise mudar volta ao CTO antes de ser tocado.
- Sem git que escreva (`add`, `commit`, `stash`, `checkout`, `restore`, `reset`, `clean`, `add -N`).
- SQL só literal (`Consulta::de`, `Ddl::de`); valor só por parâmetro; nenhum SQL montado em execução (NF-34 (c)).
- Sem DROP DATABASE; sem DDL no banco real.
- Sem SHA-256, chave, senha, nome, caminho ou valor em parâmetro público da migração, em mensagem ou em log (C2, NF-18).
- Sem `catch` que engula a exceção primária; sem trocar exceção por `std::expected`; sem soltar trava duas vezes.
- Sem código de erro novo: os do 6b já existem (`migracao.preservacao_divergente` e `migracao.mudanca_nao_suportada` na Foundation, `copia.sessao_fora_do_temporario` na restauração); o `migracao.nao_implementado` do fim do 6b2 some no 6c.
- G não muda teste; nenhuma parte muda teste de parte anterior, exceto o que esta ordem nomeia (a troca do esperado de `conferenciaAoVivoIgualSegueAoPasso9`, a fixture da decisão 6 e as linhas novas em entradas existentes).
- Sem mutante, sem sabotagem fora da P5; sem `pkill -f`; nada pesado fora da trava; sem instalar nada (NF-05).
- Sem relógio nem fuso no produto.
- Sem travessão nem meia-risca em código, comentário, mensagem ou relatório.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 8. Critério de pronto

- **Por parte:** CI do G verde, com as linhas da parte verdes, os 19 pares da cópia mortos, os pisos pelo medido; APROVA do Narciso no SHA do G, e do `tech-lead` (6b1) ou do `qa-engineer` (6b2).
- **Do 6b:** o descarte, o resto e a recolha conhecem as tabelas de todas as versões; `migrarBanco` faz os passos 1 a 10 e para antes da pré-troca, com o banco real intacto em todo caminho e o temporário descartado, inclusive com as tabelas de N; a preservação lê o real numa transação nova e recusa toda divergência da DA-3.1d.6.

## 9. O que fica fora do 6b

- **6c:** pré-troca, troca, pós-troca; o fim `migracao.nao_implementado` sai; os eventos de log; a composição real, se não for do 8a.
- **8a:** o fluxo contra o servidor, com a migração real do temporário e a preservação nos 16 pares; a sabotagem por valor errado nos slots de integração.
- **INBOX, Onda 9A (NL-I.443) (dívida do `363c58d`, ampliada):** a guarda de progresso passa a cobrir também os dois laços de `preservarTabela` e o de `preservarNlMigracao` (L-17: seis laços, um átomo).
- **Passo 7:** a limpeza do anterior.

## 10. Decisões do CTO nesta ordem

1. **Duas partes, e não uma.** A união das tabelas muda a restauração da NL-3.1c (alvo, preparo e recolha), com âncoras de mutante e o revisor de travas; a preservação é orquestração nova. Juntas, um R só erraria mais (precedente do 6a). Custo: 4 pushes.
2. **A união mora no catálogo da versão, num campo próprio**, e não num parâmetro novo de `comBancoDeTrabalho`: a API pública da NL-3.1c não muda, a prova da NL-3.1c (campo vazio) segue igual, e o mesmo catálogo leva a união ao descarte, ao resto e à recolha (T4, ressalva 8 do CISO). Um registro por nome, porque o mesmo nome em duas faixas daria dois DROP da mesma tabela.
3. **O plano de preservação é calculado antes da cópia (passo 5c).** É puro e só depende do catálogo: uma migração que muda tipo recusa antes de escrever qualquer arquivo ou temporário.
4. **O fim do 6b2 segue `migracao.nao_implementado`,** e some no 6c. A "troca do esperado" de `conferenciaAoVivoIgualSegueAoPasso9` (seção 11 da ordem do 6a) é a asserção nova de P4 e da migração para N; o código do fim só muda quando o passo 11 existir.
5. **A falsa ganha, só opt-in ou sem efeito na prova:** (a) `migrarAsPrimeiras` mantém as linhas de tabela que já existe no temporário e acrescenta à `nl_migracao` só as versões que faltam até a quantidade (na prova o temporário só tem a marca nessa hora, então nada muda); (b) `std::function<void(std::vector<Tabela>&)> alterarNaMigracaoParaN`, que roda na segunda chamada sobre o mesmo temporário (a do passo 9) e monta o N da linha (coluna nova com padrão, tabela nova, valor alterado); (c) `int migracaoFalhaNaChamada = 0` (0 nunca; 2 falha a segunda chamada com `teste.falha.sessao:migrar`).
6. **As duas linhas de `geracaoUsaOCatalogoDoNDoBanco` ganham `alterarNaMigracaoParaN` que cria `t_novos` vazia** (descrição de `t_itens` com o nome trocado): sem isso, a estrutura de N reprovaria no G6b2 e a linha mudaria de caso. É mudança de fixture para a linha seguir alcançando o caso que nomeia, autorizada aqui (precedente do `a84559b`).
7. **Uma só abertura conferida da leitura do reservado.** `erroSessaoFora` sai do anônimo de `copia_seguranca.cpp` para `banco_temporario`, e `abrirLeituraDoReservado` passa a ser a única abertura de leitura conferida da migração (preservação e C1); a C1 mapeia `copia.sessao_fora_do_temporario` para o código dela, como a 5.5 item 2 manda. A conferência inline da prova (`conferir`) fica como está, por causa da âncora M15.
8. **Sem slot de integração no 6b:** o fluxo contra o servidor é o 8a.

Nenhuma pergunta ao líder fica aberta nesta ordem.

## 11. O que devolve

Relatório em até 6 linhas, por parte: as pastas e os logs; as linhas vermelhas no R e verdes no G; a conta dos pisos, com o script (só no G); a conferência das âncoras; os objetos do link de host; os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo6b.md`, com uma seção de desvios por parte.
