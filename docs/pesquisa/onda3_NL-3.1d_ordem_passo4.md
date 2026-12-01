<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 4 da NL-3.1d, descarte sem DROP DATABASE, marca nova e segundo nome reservado

Caetano (CTO), 01/12/2026, 06:43 UTC. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `178b767` (última mudança do plano); worktree no `1fb9303`, CI 46587447019 verde. Modelo de forma: as ordens dos passos 2, 3 e 11. Regime da noite (L-15): o líder dorme até 09:30 e mandou "clevel decide"; as decisões técnicas que tomei estão no item 12, com o motivo, para a ratificação dele.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` (modelo haiku). **Revisor**, distinto do executor (L-12): `security-engineer` (Narciso: é o único caminho de DROP do app). Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md, AUDITORIAS.md).

**O passo vem em duas metades, em série: 4a e 4b** (decisão 1 do item 12). Cada metade tem R e G próprios. O executor faz **só a metade que o main mandar** e para. O 4b começa depois que o G4a estiver commitado e verde, de preferência numa instância nova (contexto limpo).

**Sozinho na worktree:** nenhum outro passo corre junto (item 11). Mesmo assim, não use `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`.

## 0. Leia antes, e pare se a ordem divergir do plano

**No plano, leia inteiras estas partes:**
- seção 1: passos 7, 11 e 14 do fluxo;
- seção 2: pontos P2 a P7;
- 4.1: as linhas "DROP DATABASE interrompido" e "Duas instalações no mesmo servidor";
- 4.3: o D17 e o D20, e o parágrafo dos 17 da cópia;
- 5.2: as linhas de `tst_prova_restauracao` e `tst_adaptadores_copia`;
- 5.3: a linha de `restoSemDropDatabase`;
- 5.4 inteira;
- seção 6: a linha do passo 4 e o parágrafo "Ordem de serviço de cada executor";
- seção 7: DA-3.1d.8, .9, .17 e .18;
- seção 8: P6 e P8.

**No código:**
- `src/mid/persistencia/banco_temporario.h` e `.cpp`;
- `src/mid/persistencia/operacoes_copia_temporario.cpp` e `adaptadores_copia.h`;
- `src/mid/persistencia/copia_seguranca.cpp` (Restauracao, `descartarNosso`, `restaurar`, `descartar`, `conferir`) e `restauracao.h`;
- `src/mid/include/nl/mid/persistencia/copia_seguranca.h` e `catalogo_copia_produto.h`, com o `.cpp` dele;
- `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h`: `BancoDeTrabalho`, `NomesDoTrabalho`, `detalhe::depoisDe` e `detalhe::vista`;
- `tools/mutacao/mutante_copia.sh`, os vetores `ANTIGOS`, `NOVOS` e `FAILS`;
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` (a falsa `FalsaOperacoes` e os slots que citam `DROP DATABASE`) e `tst_adaptadores_copia.cpp`;
- `tests/integracao/banco/tst_copia_banco.cpp`, com as 12 linhas `ausente(*cenario.real, "notalivre_restauro")`.

**As leis do projeto:** `CLAUDE.md` e `GODS_LAWS.md` da worktree, nas NF-02, 03, 04, 07, 09, 18, 32, 33 e 34 (c). O caminho da compilação à mão está em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md` e `/var/tmp/builds/claude-1000/nl3-1d-passo3.md`.

**Lição (a) dos passos 1 a 3.** Se algo desta ordem contradiz o plano ou o código (nome, assinatura, número de linha, arquivo), **pare antes de escrever** e devolva a divergência ao main, com arquivo e linha. Não escolha sozinho.

**O que este passo resolve:**
- **NL-I.433 (R1 do CISO, DA-3.1d.8).** O produto deixa de ter DROP DATABASE. O descarte passa a ser um DROP TABLE qualificado por tabela: as do catálogo primeiro, a marca por último, e o banco vazio conferido.
- **DA-3.1d.17 e .18.** A tabela-marca ganha as colunas anuláveis da troca e a do resultado da conferência pós-troca. Só o DDL nasce aqui; quem grava os valores é o 6c.
- **P6, resposta do líder de 29/11/2026, verbatim: "Script cria, app usa 2º nome (Recomendado)".** O segundo nome reservado entra no `ehNomeReservado`, na guarda M8 e na regra do resto. O salto acontece só com o diretório preso e devolve código estável com os dois presos, sem terceiro nome (ressalvas a e b do Narciso).

**Leis que disparam:**
- NF-02: só `src/mid/persistencia` e o cabeçalho público do Mid; nenhum diretório novo; nenhum `#include` do Mid na Foundation.
- NF-03: nomes em português sem acento e `std::expected`.
- NF-04: o CI do SHA empurrado é o portão.
- NF-07: um pesado por vez, na trava (item 9).
- NF-09, NF-10 (SPDX), NF-12 (âncoras do `mutante_copia.sh`, item 8), NF-17 (apagar dado: o descarte).
- NF-18: texto fixo, sem nome, caminho ou valor; sem travessão nem meia-risca.
- NF-32: uma função, um assunto.
- NF-33: o teste nasce vermelho.
- NF-34 (c): todo SQL é literal `Ddl::de` ou `Consulta::de`, juntado só por macro na compilação. Conferir um literal compara pedaços com `detalhe::depoisDe`; **nunca monte texto de SQL em execução**, nem para comparar.
- L-35, L-36, L-45, L-53 (o produto apaga tabela só por literal conferido).

**Não disparam, conferidas:**
- NF-05: nada a baixar.
- NF-06, NF-29 e NF-30: nenhum certificado, segredo ou senha.
- O GRANT da conta do produto: é `notalivre\_%` (FATO, `tools/conteiner/banco/sql_root.sh:54`) e já cobre o `notalivre_restauro2`. Por isso `sql_root.sh` não muda.

## 1. Arquivos

### 1.1 Metade 4a

**Pode tocar (e só estes):**
- `src/mid/persistencia/banco_temporario.h` e `banco_temporario.cpp`.
- `src/mid/persistencia/operacoes_copia_temporario.cpp`: só `ehDdlDoTemporario`.
- `src/mid/persistencia/adaptadores_copia.h`: só o comentário de `ehDdlDoTemporario` e o da classe `DdlSqlDoTemporario`.
- `src/mid/persistencia/copia_seguranca.cpp`: só `descartarNosso`, a classe `Restauracao`, `restaurar` e `descartar` (item 2.4).
- `src/mid/persistencia/restauracao.h`: o `BancoDeTrabalho` guarda o alvo do descarte.
- `src/mid/include/nl/mid/persistencia/copia_seguranca.h`: só o alias `BancoReservado` (item 2.1).
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp`: os dois campos novos da `EntradaDeCopia` e os literais da `nl_migracao`.
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp`, `tst_adaptadores_copia.cpp` e `tests/unit/mid/persistencia/CMakeLists.txt`. No CMake, só os 4 nomes novos na lista do `foreach` do `tst_prova_restauracao`.
- `tests/integracao/banco/tst_copia_banco.cpp` e `tests/integracao/banco/CMakeLists.txt`. No CMake, só o nome `restoSemDropDatabase` na lista do `foreach` do `tst_copia_banco`.
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 64`, que viram `slots: 65`, mais o comentário com a conta, no R.
- `tools/mutacao/mutante_copia.sh`: só `ANTIGOS[9]`, `ANTIGOS[17]` e `FAILS[17]` (índice a partir de 0, os pares 10 e 18), no G (item 8).
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt` (item 7).

### 1.2 Metade 4b

**Pode tocar (e só estes):**
- `src/mid/persistencia/banco_temporario.h` e `banco_temporario.cpp`.
- `src/mid/persistencia/operacoes_copia_temporario.cpp` e `adaptadores_copia.h`: as assinaturas com o banco e a conferência do nome exato.
- `src/mid/include/nl/mid/persistencia/copia_seguranca.h`: as três assinaturas do item 3.1.
- `src/mid/persistencia/copia_seguranca.cpp` e `restauracao.h`.
- `tools/mutacao/mutante_copia.sh`: só `ANTIGOS[14]` e `NOVOS[14]` (o M15, item 8), no G.
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` e `tests/unit/mid/persistencia/CMakeLists.txt`. No CMake, só o nome novo no `foreach` do `tst_prova_restauracao`.
- `tests/integracao/banco/tst_copia_banco.cpp`: só as chamadas de `abrirSessaoDeEscrita` e `abrirSessaoDeLeitura` no slot `sessaoDoTemporarioConfereOBancoAoAbrir`, com o banco `BancoReservado::Primeiro`.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 1.3 Não pode tocar (as duas metades)

- `src/foundation/**`, inclusive `erros.cpp` e `copia_catalogo.h`. O código `sql.diretorio_do_banco_existe` **não nasce na Foundation neste passo** (decisão 6).
- `src/mid/persistencia/operacoes_copia_banco.cpp` (passos 5 e 6c), `copia_seguranca.cpp` fora das funções do item 1, e `arquivo_copia.*` e `pasta_copias.*`.
- Os arquivos novos dos passos 2 e 3, e os testes deles.
- `tools/conteiner/**`, inclusive `sql_root.sh` e `piso_testes.txt`.
- `tools/ci/**`.
- `.github/workflows/ci.yml` fora das quatro linhas `slots:`.
- `tools/mutacao/mutante_copia.sh` fora dos elementos dos itens 1.1 e 1.2.
- `TODO.md`, o plano, as ordens, `AUDITORIAS.md`, e a lista "Proibido tocar" do plano, seção 6.

Arquivo fora desta lista que precise mudar volta ao CTO antes de ser tocado.

## 2. Comportamento da metade 4a

### 2.1 Alias e nomes

Em `copia_seguranca.h` (namespace `nl::mid::persistencia`), logo depois do `Resultado`:

```cpp
/// Qual dos dois bancos reservados de trabalho (P6). O nome da Foundation colide com a classe BancoDeTrabalho do Mid.
using BancoReservado = nl::foundation::sql::BancoDeTrabalho;
```

Em `banco_temporario.h`, ao lado das macros de hoje:

```cpp
#define NL_NOME_DO_TEMPORARIO2 "notalivre_restauro2"
inline constexpr QByteArrayView kNomeDoTemporario2 = NL_NOME_DO_TEMPORARIO2;
```

### 2.2 Os campos novos da `EntradaDeCopia` (`catalogo_copia_produto.h`)

Depois de `bool migracao = false;`:

```cpp
    /// DROP TABLE literal desta tabela no banco de trabalho, um por nome reservado (DA-3.1d.8, P6). Texto exato:
    /// "DROP TABLE notalivre_restauro.<tabela>" e "DROP TABLE notalivre_restauro2.<tabela>", conferido antes de qualquer DDL.
    nl::foundation::sql::Ddl apagarNoPrimeiro;
    nl::foundation::sql::Ddl apagarNoSegundo;
```

O `Ddl` não tem construtor padrão. Por isso toda `EntradaDeCopia{...}` passa a exigir os dois literais, e a compilação recusa entrada sem eles. São 6 inicializações:
- `catalogo_copia_produto.cpp:15`, a `nl_migracao`: `Ddl::de("DROP TABLE " NL_NOME_DO_TEMPORARIO ".nl_migracao")` e o mesmo com `NL_NOME_DO_TEMPORARIO2`, incluindo `"banco_temporario.h"`.
- `tst_prova_restauracao.cpp:159` (`t_itens`) e `:175` (`nl_migracao`).
- `tst_copia_banco.cpp:321`, `:323` e `:326` (`nl_teste_copia_tipos`, `nl_teste_copia_outra` e `nl_teste_copia_grande`).

Nos testes, os literais são escritos por extenso, sem macro do produto.

### 2.3 `banco_temporario.h` e `.cpp`

```cpp
enum class DecisaoDoResto : unsigned char {
    CriarNovo,          // não existe: criar
    ReaproveitarVazio,  // existe, sem tabela, com as opções da criação: usar sem DDL
    ApagarTabelas,      // com as opções da criação, a tabela-marca e só tabelas da cópia: DROP TABLE de cada uma, marca por último
    Recusar,            // qualquer outro caso: não apagar nada
};

/// Alvo do descarte: o banco reservado e as entradas do catálogo, com o DROP literal de cada tabela.
struct AlvoDoDescarte {
    BancoReservado banco = BancoReservado::Primeiro;
    std::span<const EntradaDeCopia> tabelas;
};

[[nodiscard]] QByteArrayView nomeDoBanco(BancoReservado banco);
[[nodiscard]] bool ehNomeReservado(QByteArrayView nome);
[[nodiscard]] DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido, const std::vector<QByteArray>& tabelasDaCopia);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarMarca(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlTabelaDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarMarca();
[[nodiscard]] Resultado<void> conferirLiteraisDoDescarte(std::span<const EntradaDeCopia> tabelas);
[[nodiscard]] Resultado<std::vector<nl::foundation::sql::Ddl>> dropsDoResto(const TemporarioLido& lido, const AlvoDoDescarte& alvo);
[[nodiscard]] Resultado<bool> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                 const std::vector<QByteArray>& tabelasDaCopia, const AlvoDoDescarte& alvo);
[[nodiscard]] Resultado<void> apagarTabelasConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                     const AlvoDoDescarte& alvo);
```

**`ddlApagarTemporario` e `apagarTemporarioConferido` saem no G.** Depois do G4a, `grep -rn "DROP DATABASE" src/` não acha nada.

**Regras, na ordem.**

1. **`nomeDoBanco`:** `Primeiro` dá `kNomeDoTemporario`, e `Segundo` dá `kNomeDoTemporario2`.
2. **`ehNomeReservado`:** verdadeiro para os dois nomes, sem diferenciar maiúsculas de minúsculas. `notalivre_restauro3` é falso.
3. **`ddlCriarTemporario(banco)`:** dois literais. São `"CREATE DATABASE " NL_NOME_DO_TEMPORARIO " CHARACTER SET " NL_CHARSET_DO_TEMPORARIO " COLLATE " NL_COLLATION_DO_TEMPORARIO` e o mesmo com `NL_NOME_DO_TEMPORARIO2`. O charset e o collation são as macros literais de hoje (ressalva a do Narciso).
4. **`ddlApagarMarca(banco)`:** `"DROP TABLE " NL_NOME_DO_TEMPORARIO "." NL_TABELA_DA_MARCA`, e o mesmo com o `2`.
5. **`ddlTabelaDaMarca`**, texto exato (DA-3.1d.17 e .18; decisão 4):
   ```
   CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) NOT NULL, dona VARBINARY(256) NULL, versao_anterior INT NULL, versao_nova INT NULL, troca_em DATETIME NULL, nome_da_copia VARBINARY(128) NULL, resultado_pos_troca TINYINT NULL) ENGINE=InnoDB
   ```
   O `consultaGravarMarca` não muda: as colunas novas nascem nulas.
6. **`decidirResto`:** muda só em dois pontos.
   - O caso que apagava e criava passa a `ApagarTabelas`.
   - Antes da linha do M9, entra uma linha nova: com tabelas, se o charset ou o collation lidos não forem os das macros, a decisão é `Recusar` (decisão 5).
   - **As linhas do M9 e do M17 ficam idênticas, byte a byte:** `if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {` e `return QByteArrayView(tabela.nome) == kNomeDaMigracao`.
7. **`conferirLiteraisDoDescarte`:** para cada entrada, o `apagarNoPrimeiro` depois do prefixo `"DROP TABLE " NL_NOME_DO_TEMPORARIO "."` tem de ser igual ao `catalogo.tabela`. O `apagarNoSegundo` passa pela mesma regra com o prefixo do `2`. Use `detalhe::depoisDe` e `detalhe::vista` e compare as vistas. Qualquer divergência dá `copia.catalogo_invalido` (o erro de `detalhe::catalogoInvalido()`).
8. **`dropsDoResto`:**
   - Para cada tabela lida que não seja a marca: precisa haver uma entrada de `alvo.tabelas` com o mesmo nome. Se faltar, devolve `copia.descarte_incompleto`, **sem lista**. A decisão vem antes de qualquer DDL.
   - A lista sai assim: as tabelas presentes, **na ordem do catálogo** (não na ordem lida), com o campo do banco do alvo; depois, **por último e numa linha só**, `drops.push_back(ddlApagarMarca(alvo.banco));`, se a marca foi lida. Essa linha é o alvo do D17 e aparece uma vez só no arquivo.
9. **`apagarTabelasConferido`:**
   - Primeiro, `lerTemporario`. Erro, ou banco ausente, dá `copia.descarte_incompleto`. O banco ausente é anomalia, não sucesso (lição h).
   - Depois, `dropsDoResto`, e cada `executarDdl`, em ordem. O primeiro erro para e dá `copia.descarte_incompleto`.
   - Por fim, `lerTemporario` de novo. O banco tem de existir e ter zero tabelas; senão, `copia.descarte_incompleto`.
10. **`prepararTemporario`:**
    - **Primeiro passo, antes de ler o banco:** `conferirLiteraisDoDescarte(alvo.tabelas)`. O erro sai como veio.
    - `Recusar` dá `copia.banco_temporario_ocupado`.
    - `ReaproveitarVazio` devolve `false`.
    - `CriarNovo` roda `ddlCriarTemporario(alvo.banco)` e devolve `true`.
    - `ApagarTabelas` roda `apagarTabelasConferido` e devolve `false`, sem CREATE: o banco esvaziado volta a ser reaproveitado, e é nosso só depois da marca nova (DA-3.1c.44).

### 2.4 `copia_seguranca.cpp` e `restauracao.h`

- `descartarNosso(ConsultaDoTemporario&, DdlDoTemporario&, ConexaoDoBancoReal&, const AlvoDoDescarte&)` chama `apagarTabelasConferido`. O resto não muda.
- `Restauracao` ganha o membro `AlvoDoDescarte alvo_`, montado no construtor com `BancoReservado::Primeiro` e `catalogo_.tabelas`, e um acessor `alvo()`.
- `passos()` chama `prepararTemporario(ops_.consulta, ops_.ddl, nomesDasTabelas(catalogo_), alvo_)`.
- **A linha do M10 passa a ser exatamente:**
  ```cpp
  static_cast<void>(descartarNosso(ops_.consulta, ops_.ddl, ops_.conexao, alvo_));
  ```
  Ela aparece uma vez só no arquivo.
- `restaurar`: o ramo `!soltou` usa `restauracao.alvo()`, e o `BancoDeTrabalho` é montado com o alvo. Em `restauracao.h`, o `BancoDeTrabalho` guarda um `AlvoDoDescarte` (com `#include "banco_temporario.h"`), e `descartar` o usa.
- **Linhas que ficam idênticas, com contagem 1:** a do M8, `if (ehNomeReservado(*real)) {`; a do M15, `if (!ehNomeReservado(*banco)) {`; a do M11; e a do M12. Não as reescreva nem as formate.

### 2.5 `ehDdlDoTemporario` (`operacoes_copia_temporario.cpp`)

É verdadeiro só nos casos abaixo.
- O texto é igual ao de `ddlCriarTemporario(Primeiro)` ou ao de `ddlCriarTemporario(Segundo)`.
- O texto é `"DROP TABLE " NL_NOME_DO_TEMPORARIO "."` ou `"DROP TABLE " NL_NOME_DO_TEMPORARIO2 "."`, seguido de **um ou mais** caracteres, todos em `a` a `z`, `0` a `9` ou `_`.

Ponha a segunda regra num átomo puro, num `namespace` anônimo, por exemplo `ehDropTableDoTrabalho`. Os dois prefixos são disjuntos: depois de `restauro` vem `.` num e `2` no outro.

Todo o resto é recusado: DROP DATABASE de qualquer banco, DROP TABLE sem qualificar, de outro banco ou de duas tabelas, `IF EXISTS`, minúsculas, espaço a mais, crase, ponto a mais e nome vazio. O gate não conhece o catálogo. A tabela alheia no banco reservado já foi recusada antes, por `decidirResto` e por `dropsDoResto`.

## 3. Comportamento da metade 4b

### 3.1 O banco nas frentes (`copia_seguranca.h`)

```cpp
[[nodiscard]] virtual Resultado<std::optional<TemporarioLido>> lerTemporario(BancoReservado banco) = 0;        // ConsultaDoTemporario
[[nodiscard]] virtual Resultado<std::unique_ptr<SessaoDeLeitura>> abrirSessaoDeLeitura(BancoReservado banco) = 0;  // ConsultaDoTemporario
[[nodiscard]] virtual Resultado<std::unique_ptr<SessaoDeEscrita>> abrirSessaoDeEscrita(BancoReservado banco) = 0;  // DdlDoTemporario
```

O `executarDdl` não muda, porque o literal já diz o banco. Nenhuma interface ganha método.

- **Nos adaptadores SQL**, `kNomeDoTemporario` vira `nomeDoBanco(banco)` nas quatro chamadas (`lerSchemata`, `descreverBanco` e os dois `abrir_`).
- **A conferência ao abrir** (`conferirBancoDaSessao`) recebe o banco. Ela recusa, com `copia.sessao_fora_do_temporario`, o nome que não for **exatamente** (byte a byte) o de `nomeDoBanco(banco)`. A sessão no outro nome reservado não passa calada.

### 3.2 O salto (`banco_temporario.h` e `.cpp`)

```cpp
/// Código que a Foundation dará ao ER_SCHEMA_DIR_EXISTS (MySQL, erro 3678) a partir do passo 8c (decisão 6).
inline constexpr std::string_view kCodigoDoDiretorioPreso = "sql.diretorio_do_banco_existe";

/// Depois de um CREATE que falhou no banco `tentado`: devolve o segundo nome só se o erro for o do diretório preso e o
/// tentado for o primeiro. Com o segundo também preso: copia.banco_de_trabalho_preso. Qualquer outro erro sai como veio.
[[nodiscard]] std::expected<BancoReservado, nl::base::Erro> nomeDoBancoDeTrabalho(BancoReservado tentado,
                                                                                  const nl::base::Erro& erroDoCreate);

/// Banco escolhido e se foi criado agora.
struct TrabalhoPreparado { BancoReservado banco = BancoReservado::Primeiro; bool criado = false; };
[[nodiscard]] Resultado<TrabalhoPreparado> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                              const std::vector<QByteArray>& tabelasDaCopia,
                                                              std::span<const EntradaDeCopia> tabelas);
```

**`nomeDoBancoDeTrabalho`:**
1. Esta é a linha-alvo do D20, numa linha só e uma vez no arquivo: `if (erroDoCreate.codigo() != kCodigoDoDiretorioPreso) {`. Ela devolve o erro como veio.
2. Se o tentado for `Primeiro`, devolve `Segundo`.
3. Se o tentado for `Segundo`, devolve `copia.banco_de_trabalho_preso`, com o texto fixo "os dois bancos reservados de trabalho estão presos no servidor; a linha de reparo do script de instalação resolve".

**`prepararTemporario`** começa no `Primeiro` e repete, no máximo duas vezes:
1. Confere os literais do descarte.
2. Faz `lerTemporario(banco)` e decide.
3. `Recusar` dá `copia.banco_temporario_ocupado` **e não salta**: ocupado não é preso (ressalva b).
4. `ReaproveitarVazio` devolve `{banco, false}`.
5. `ApagarTabelas` roda `apagarTabelasConferido` com o alvo daquele banco e devolve `{banco, false}`.
6. `CriarNovo`: o CREATE que deu certo devolve `{banco, true}`. Se falhar, `nomeDoBancoDeTrabalho` decide: erro sai como veio; `Segundo` volta ao passo 2 com o segundo.

Nunca há terceiro nome.

### 3.3 Orquestração (`copia_seguranca.cpp` e `restauracao.h`)

- `Restauracao::passos()`: o `alvo_.banco` recebe o banco que `prepararTemporario` devolveu, e `temporarioNosso_` recebe o `criado`. As sessões abrem com `alvo_.banco`.
- **Em `gravarNoTemporario`, uma conferência só.** A linha do M15, `if (!ehNomeReservado(*banco)) {`, é **substituída** pela conferência do nome exato, numa linha só e uma vez no arquivo:
  ```cpp
  if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco)) {
  ```
  Ela continua devolvendo `erroSessaoFora()`. Não deixe as duas, uma sob a outra: com o mutante do M15 na primeira, a segunda pegaria o mesmo caso com o mesmo código, e o M15 sobreviveria. As âncoras mudam junto (item 8).
- O `BancoDeTrabalho` ganha o acessor `reservado()`, que dá o banco do alvo.
- **Em `conferir`,** as chamadas usam `banco.reservado()`. A linha `if (!ehNomeReservado(*nome)) {`, que não é âncora, é substituída do mesmo modo por `if (QByteArrayView(*nome) != nomeDoBanco(banco.reservado())) {`.
- **A linha do M10 não muda:** o `alvo_` já leva o banco. A do M8 (`if (ehNomeReservado(*real)) {`) também não muda: o nome real não pode ser nenhum dos dois reservados.

### 3.4 Fora do 4b

- A Foundation não passa a emitir `sql.diretorio_do_banco_existe`. Até o 8c, o salto não acontece contra um servidor de verdade (decisão 6).
- O resto que ficar no `notalivre_restauro2` quando o primeiro voltar a criar não é recolhido aqui: vai ao 6a (decisão 7).

## 4. Testes da metade 4a

**Forma de cada linha (lições b e c):**
- Todo teste QtTest termina em `#include "tst_x.moc"`. Os dois de hoje já têm; não o tire.
- **A primeira asserção de toda linha nova é uma `QCOMPARE` da decisão:** o código (`<ok>` ou o código inteiro), a lista exata dos DDL, ou o texto composto. Nada de `QVERIFY` antes. A linha FAIL! que o mutante espera é "Compared values are not the same".
- O esperado é literal no teste, escrito à mão. Nunca é calculado pela função do produto.
- Nomes de linha em ASCII, sem acento nem vírgula (L-45).
- "Lista dos DROP" é `QStringList` com as entradas do diário que começam por `ddl:DROP`, na ordem.

### 4.1 A falsa (`FalsaOperacoes`)

`executarDdl` passa a aceitar:
- os dois CREATE, por `ddlCriarTemporario(Primeiro)` e `(Segundo)`;
- `DROP TABLE notalivre_restauro.<t>`, que tira a tabela `<t>` do `temp`.

Com o ponto de falha `temp:apagar`, todo DROP TABLE falha. Tabela que não existe dá `teste.sem_tabela`. Outro DDL dá `teste.ddl_desconhecido`, como hoje. O DROP DATABASE sai da falsa.

### 4.2 Slots novos em `tst_prova_restauracao.cpp` (4, com 13 linhas)

1. **`descarteSemDropDatabase`**: a primeira `QCOMPARE` é a lista dos DROP. As duas linhas esperam `ddl:DROP TABLE notalivre_restauro.t_itens`, `ddl:DROP TABLE notalivre_restauro.nl_migracao` e `ddl:DROP TABLE notalivre_restauro.nl_restauro_marca`. Depois, zero `ddl:DROP DATABASE`, e o `temp` existe com zero tabelas.
   - `prova_completa`: `provarRestauracao` dá `<ok>`.
   - `falha_na_insercao`: falha em `sessao:inserir`, código `teste.falha.sessao:inserir`.
2. **`descarteApagaAMarcaPorUltimo`** (D17, linha `resto_lido_com_a_marca_primeiro`): a primeira `QCOMPARE` é a lista dos DROP.
   - `resto_lido_com_a_marca_primeiro`: o `temp` de antes tem, nesta ordem, a marca, `t_itens` e `nl_migracao` (o cenário de `restoComMarcaApagado`). A lista dos DROP **antes do primeiro `sessao:abrir`** é `t_itens`, `nl_migracao` e a marca.
   - `descarte_depois_da_prova`: sem resto antes; depois de `provarRestauracao` dar `<ok>`, a lista dos DROP do diário inteiro é `t_itens`, `nl_migracao` e a marca, nesta ordem.
3. **`restoComMarcaEParteDoCatalogoApagadoPorTabela`**: a primeira `QCOMPARE` é o código de `restaurar`; a segunda é a lista dos DROP antes do primeiro `sessao:abrir`; a terceira, zero `ddl:CREATE DATABASE`.
   - `so_a_marca`: o resto é só a marca. Dá `<ok>`, com a lista só da marca.
   - `marca_e_nl_migracao`: dá `<ok>`, com `nl_migracao` e depois a marca.
   - `marca_e_t_itens`: dá `<ok>`, com `t_itens` e depois a marca.
   - `literal_de_outra_tabela`: sem resto; o `apagarNoPrimeiro` da `t_itens` é `DROP TABLE notalivre_restauro.nl_migracao`. Dá `copia.catalogo_invalido`, com zero entradas `ddl:`.
   - `literal_do_outro_nome`: sem resto; o `apagarNoPrimeiro` da `t_itens` é `DROP TABLE notalivre_restauro2.t_itens`. Dá `copia.catalogo_invalido`, com zero `ddl:`.
   - `tabela_sem_entrada`: o resto é a marca e `nl_migracao`, num catálogo só com a `t_itens`. Dá `copia.descarte_incompleto`, com zero `ddl:DROP`.
   - `resto_com_charset_diferente`: o resto é a marca e `t_itens` com charset latin1, diferente do da criação. A primeira `QCOMPARE` é o código `copia.banco_temporario_ocupado`, com zero `ddl:` emitidos. Fica vermelha no R, porque o código de hoje tenta o `DROP DATABASE` e a falsa recusa.
4. **`segundoNomeNasGuardasDoReservado`**:
   - `eh_nome_reservado`: a `QCOMPARE` de um texto composto, `ehNomeReservado` de `notalivre_restauro2`, `NOTALIVRE_RESTAURO2`, `notalivre_restauro3` e `notalivre_restauro`, juntados como `"sim sim nao sim"`.
   - `guarda_m8`: a conexão real se chama `notalivre_restauro2`. Dá `copia.nome_reservado`, com zero entradas `ddl:` e zero `trava:`.

### 4.3 Slots de hoje, ajustados (sem linha nova, sem mudar nome de slot nem de linha)

- **`restoComMarcaApagado`:** espera `<ok>`, zero `ddl:CREATE DATABASE` e zero `ddl:DROP DATABASE`. A primeira asserção é a `QVERIFY2` de hoje, que continua.
- **`sessaoForaDoTemporarioNaoEscreve`** (M15): a primeira `QCOMPARE` (o código) não muda. Como o banco criado está vazio, o descarte não tem DROP. Por isso, "descarte depois da conferência" passa a ser "um `temp:ler` depois de `sessao:banco`", e `!temp.has_value()` passa a "`temp` existe e vazio".
- **`falhaEmCadaPassoDescartaOTemporario`** (M10, linha `abrir a sessao`): troque a `QCOMPARE` do filtro `ddl:DROP DATABASE` por `QCOMPARE(descarteConferido(mundo.ops.diario), criou);`.
  - `descarteConferido` é verdadeiro se houver uma entrada `temp:ler` depois da última `ddl:CREATE DATABASE`.
  - O `!temp.has_value()` passa a "`temp` ausente ou vazio".
  - O `FAILS[9]` do script continua valendo como está: o M10 morre na linha `abrir a sessao` por essa `QCOMPARE`.
- **`limpezaQueFalhaDevolveOErroPrimario`** (M10, segundo par, linha `DROP que falha`): a asserção do DROP passa a ser, exatamente:
  ```cpp
  QVERIFY2(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP TABLE notalivre_restauro.")) > 0, "tentativa de DROP");
  ```
  O `FAILS[17]` muda junto (item 8).
- **`escopoDoBancoDeTrabalhoSempreDescarta`:** a linha `posicaoDe(mundo.ops.diario, QStringLiteral("ddl:DROP DATABASE notalivre_restauro"))` (perto da 1345 de hoje) passa a `posicaoDe(mundo.ops.diario, QStringLiteral("ddl:DROP TABLE notalivre_restauro."))`. A `QVERIFY2(drop >= 0, ...)` e a das travas não mudam. Nas quatro linhas, a restauração terminou, então há tabelas e o primeiro DROP TABLE aparece, inclusive em `descarte falha`, em que ele é tentado e falha.
- **Todo `QVERIFY(!mundo.ops.temp.has_value())` que queria dizer "o descarte rodou"** passa a "`temp` existe e vazio". Onde o banco nunca foi criado, fica como está.
- **`literaisDoTemporarioSaoOsDaConferencia`:** confere, escritos à mão, os dois CREATE, os dois DROP da marca e o `ddlTabelaDaMarca` do item 2.3. O DROP DATABASE sai.

### 4.4 `tst_adaptadores_copia.cpp`: `ehDdlDoTemporarioAceitaSoOsLiterais`, de 8 linhas para 3

As colunas passam a ser `QList<int> casos` e `QByteArray esperado`. Cada caso escolhe um `static const Ddl` escrito à mão, como hoje. O slot faz uma só `QCOMPARE` do texto composto (`sim` ou `nao` por caso, separados por espaço) contra o esperado.

| Linha | Casos, na ordem | Esperado |
|---|---|---|
| `create_dos_dois_nomes` | CREATE do primeiro; CREATE do segundo; CREATE do primeiro com `latin1`; CREATE da tabela-marca; `CREATE TABLE t (a INT)` | `sim sim nao nao nao` |
| `drop_table_qualificado` | `DROP TABLE notalivre_restauro.t_itens`; `DROP TABLE notalivre_restauro2.nl_restauro_marca`; `DROP TABLE t_itens`; `DROP TABLE notalivre_produto.t_itens`; `DROP TABLE notalivre_restauro3.t_itens`; `DROP TABLE notalivre_restauro.a.b`; `DROP TABLE notalivre_restauro.a, notalivre_produto.b`; `DROP TABLE  notalivre_restauro.a` (dois espaços); `DROP TABLE notalivre_restauro.`; `DROP TABLE IF EXISTS notalivre_restauro.a`; `drop table notalivre_restauro.a`; ``DROP TABLE notalivre_restauro.`a` `` | `sim sim nao nao nao nao nao nao nao nao nao nao` |
| `drop_database_recusado` | `DROP DATABASE notalivre_restauro`; `DROP DATABASE notalivre_restauro2`; `DROP DATABASE notalivre_produto`; `drop database notalivre_restauro`; `DROP DATABASE  notalivre_restauro` | `nao nao nao nao nao` |

Motivo do texto composto: num caso isolado, cada recusa nova nasceria verde no R, porque o código de hoje já recusa tudo o que não é literal. Junto de um aceite, a linha nasce vermelha.

### 4.5 `tst_copia_banco.cpp` (integração; não compila no host)

- **Slot novo `restoSemDropDatabase`:** duas provas seguidas com o mesmo catálogo, as duas `ok`. Depois de cada uma, a `QCOMPARE` de um auxiliar novo, `estadoDoReservado(conexao, nome)`, dá `"vazio utf8mb4 utf8mb4_bin"`. O auxiliar devolve `"ausente"`, `"vazio <charset> <collation>"` ou `"tabelas <n>"`, lidos por `sql::lerSchemata` e `sql::descreverBanco`.
- **Reclassificação das 12 linhas `ausente(*cenario.real, "notalivre_restauro")`, pelas linhas de hoje:**
  - **Viram `QCOMPARE(estadoDoReservado(*cenario.real, "notalivre_restauro"), QByteArray("vazio utf8mb4 utf8mb4_bin"))`** as 8 linhas em que o reservado foi criado e descartado: 762, 849 (`bancoRealIntactoDepoisDaProva`, o ajuste da 5.3), 890, 918, 936, 1016, 1047 e 1216.
  - **Ficam `ausente`** as 4 linhas de recusa antes de qualquer CREATE: 1127, 1155, 1183 e 1274.
- **CREATE do teste depois de uma prova no mesmo slot:** antes de cada `CREATE DATABASE notalivre_restauro` que vem depois de uma prova no mesmo slot (a linha 938 é uma, porque o controle da 936 deixa o reservado vazio), ponha `QVERIFY2(apagarReservado(*cenario.real), ...)`. O auxiliar de teste já existe. Confira cada `criar` do arquivo (938, 1000, 1041, 1071, 1106 e 1238) e declare quais ganharam a linha.
- **Os três `catalogo.tabelas.push_back`** recebem os dois literais de cada tabela (item 2.2).

São +1 slot de integração, contados nas `slots:` (64 para 65 nas quatro distros) e no `foreach` do CMake.

## 5. Testes da metade 4b

### 5.1 A falsa com os dois bancos

- `FalsaOperacoes` ganha `std::optional<TemporarioFalso> temp2`.
- `lerTemporario(banco)` registra `temp:ler` no primeiro e `temp2:ler` no segundo.
- `executarDdl` aceita o CREATE do segundo, com os pontos de falha `temp2:criar`.
- **Pontos novos, `temp:criar_preso` e `temp2:criar_preso`:** o CREATE daquele banco falha com o código `sql.diretorio_do_banco_existe`.
- `DROP TABLE notalivre_restauro2.<t>` age no `temp2`.
- **Sessões:** `abrirSessaoDeEscrita(banco)` e `abrirSessaoDeLeitura(banco)` registram `sessao:abrir` no primeiro e `sessao2:abrir` no segundo, e a sessão age no `temp` do banco dela.
- **`sessaoBanco`:** vira `std::optional<QByteArray>`. Vazio devolve o nome do banco da sessão; com valor, devolve o valor, como hoje.

Os testes de hoje continuam no primeiro banco, sem mudança de esperado. Se algum mudar de esperado, pare e devolva ao CTO.

### 5.2 Slot novo `segundoNomeSoComOPrimeiroPreso` (D20, linha `outro_erro_nao_salta`; 5 linhas)

A primeira `QCOMPARE` de cada linha é o código de `restaurar`. Depois vêm a lista das entradas `ddl:CREATE DATABASE`, na ordem, e o banco da sessão de escrita.

| Linha | Pontos de falha e estado | Código | CREATE, na ordem |
|---|---|---|---|
| `diretorio_preso_salta` | `temp:criar_preso` | `<ok>`, com `sessao2:abrir` no diário | primeiro, segundo |
| `outro_erro_nao_salta` | `temp:criar` | `teste.falha.temp:criar` | primeiro |
| `os_dois_presos` | `temp:criar_preso`, `temp2:criar_preso` | `copia.banco_de_trabalho_preso` | primeiro, segundo (nenhum terceiro) |
| `segundo_com_outro_erro` | `temp:criar_preso`, `temp2:criar` | `teste.falha.temp2:criar` | primeiro, segundo |
| `resto_no_segundo_reaproveitado` | `temp:criar_preso`; o `temp2` com a marca e `nl_migracao` | `<ok>`, com `ddl:DROP TABLE notalivre_restauro2.nl_migracao` e depois `ddl:DROP TABLE notalivre_restauro2.nl_restauro_marca` antes de `sessao2:abrir` | primeiro |

### 5.3 Linhas novas em `segundoNomeNasGuardasDoReservado` (+3)

- `resto_alheio_no_segundo`: `temp:criar_preso`, e o `temp2` com uma tabela `alheia` sem marca. Dá `copia.banco_temporario_ocupado`, com zero `ddl:DROP`.
- `sessao_no_outro_nome`: o primeiro é criado, e o `sessaoBanco` é `notalivre_restauro2`. Dá `copia.sessao_fora_do_temporario`, com zero `sessao:marca`.
- `leitura_no_outro_nome`: a restauração no primeiro dá certo, e então o `sessaoBanco` passa a `notalivre_restauro2`. `conferir` dá `copia.sessao_fora_do_temporario`.

### 5.4 `tst_copia_banco.cpp`

Só as chamadas de `abrirSessaoDeEscrita` e `abrirSessaoDeLeitura` do slot `sessaoDoTemporarioConfereOBancoAoAbrir` recebem `mid::BancoReservado::Primeiro`, com o mesmo esperado. O número das linhas muda depois do 4a: ache-as pelo slot. Nenhum slot novo, e as `slots:` não mudam.

## 6. Estados R e G

### 6.1 R4a

**O que entra:** os testes do item 4 completos, e o mínimo de produto para compilar, com o comportamento de hoje:
- o alias;
- os dois campos da `EntradaDeCopia` e as 6 inicializações (a do produto, com os literais certos);
- `NL_NOME_DO_TEMPORARIO2` e `kNomeDoTemporario2`;
- os esboços `ddlCriarTemporario(BancoReservado)`, que devolve o literal do primeiro para os dois, e `ddlApagarMarca(BancoReservado)`, que devolve `Ddl::de("DROP TABLE nao_implementado")`;
- a falsa nova;
- os 4 nomes no CMake da unidade, o nome no CMake da integração e as `slots: 65`.

`ddlCriarTemporario()` sem argumento, `ddlApagarTemporario`, `apagarTemporarioConferido` e `prepararTemporario` ficam como hoje, ao lado dos esboços novos. `copia_seguranca.cpp`, `restauracao.h` e `mutante_copia.sh` não mudam no R. O G4a reescreve o `.h` inteiro de `banco_temporario` e tira as funções antigas.

**Esperado no CI do R4a:**
- As 13 linhas novas, os slots ajustados do item 4.3 e as 3 linhas do `ehDdl` ficam vermelhos, cada um pela primeira `QCOMPARE` (ou pela `QVERIFY2` de hoje, no `restoComMarcaApagado`).
- **A falsa do R já não aceita DROP DATABASE** (item 4.1). Por isso, todo slot de hoje que passa pelo descarte também fica vermelho no R, por exemplo os `QVERIFY2(... "descarte aceito")` de `linhaDivergenteReprova`. Liste no relatório cada slot vermelho, com a asserção que caiu.
- No job `banco`, nos 16 pares, `restoSemDropDatabase` e as 8 linhas reclassificadas ficam vermelhos.
- O `mutante_copia.sh` dá PARADA pela linha de base vermelha.
- Os portões de contagem ficam vermelhos, porque os números só mudam no G.
- Tudo isso é o esperado e vai no relatório.

### 6.2 G4a

O código do item 2, com tudo verde. A linha do M10, o `FAILS[17]` e as `ANTIGOS[9]` e `[17]` vão no mesmo diff (item 8). Os 17 da cópia mortos no run do G.

### 6.3 R4b

**O que entra:** os testes do item 5 e as assinaturas do item 3.1 em todas as frentes e chamadas, com `BancoReservado::Primeiro` fixo. E mais:
- `nomeDoBancoDeTrabalho` como esboço que devolve `copia.nao_implementado` com texto fixo;
- `prepararTemporario` já chamando esse esboço em **todo** CREATE que falha.

**Esperado no CI do R4b:**
- As 8 linhas novas ficam vermelhas pela primeira `QCOMPARE`.
- A linha `falha do CREATE` do `falhaEmCadaPassoDescartaOTemporario` também fica vermelha, porque passa a devolver `copia.nao_implementado`. É o esperado e vai no relatório.

### 6.4 G4b

O código do item 3, com tudo verde e os 17 da cópia mortos.

### 6.5 Linha que nascer verde no R

Liste-a. A prova de vermelho dela segue a P5 (item 10).

## 7. Pisos (5.4), no fim de cada G

Pela regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: cada entrada de CTest que roda um slot soma as linhas dele (ou 1, sem linhas) mais 2. Slot que já existia soma só a diferença de linhas. Conte por script (Python, sobre os `_data` e o `foreach`), nunca à mão, e guarde o script na pasta do G.

**G4a, ESTIMADO:**
- 4 entradas novas: (2+2) + (2+2) + (7+2) + (2+2) = 21.
- O `ehDdl` passa de 8 para 3 linhas: menos 5.
- Soma +16. Nativo 2395 para 2411 nas quatro distros; Flatpak 2113 para 2129, porque `tests/unit/mid/persistencia` não tem guarda `NL_FLATPAK_BUILD`.
- `flatpak/piso_suite.txt`: 498 para 502.

**G4b, ESTIMADO:**
- 1 entrada nova (5 + 2 = 7) e mais 3 linhas num slot do 4a: +10.
- Nativo 2411 para 2421; Flatpak 2129 para 2139; `piso_suite` 502 para 503.
- Os pisos do G4b partem do G4a já com a revisão de 01/12/2026 (+16). O `piso_suite` conta entradas, não linhas: a linha nova do 4a não muda o 502 do G4a.

**Regra dos arquivos (lição d):**
- No `flatpak/piso_suite.txt`, **o número fica sempre na primeira linha, sozinho**, e o comentário novo vem logo abaixo dele.
- No `funcoes_esperadas_por_distro.txt`, o parágrafo novo entra no fim do cabeçalho, no molde dos do passo 3, com "ESTIMADO; o próximo run mede", e as cinco linhas `distro N` mudam.
- A integração não entra nessa conta: ela só é compilada com o preset `banco`, pela opção `NL_TESTES_BANCO` (FATO, `tests/CMakeLists.txt:24`). Ela conta só nas `slots:`.

Se o run divergir, o main manda corrigir pelo medido no commit seguinte.

## 8. Âncoras do `mutante_copia.sh` (G4a e G4b)

Em cada G, confira por script que cada `ANTIGOS[i]` aparece **exatamente 1 vez** no arquivo do par e que o `NOVOS[i]` aparece 0 vezes, e cole a saída no detalhe. Conferir texto não é rodar mutante: nenhum mutante é aplicado nem compilado neste passo.

**G4a:**
- **`ANTIGOS[9]` e `ANTIGOS[17]`** (M10, pares 10 e 18) passam a `static_cast<void>(descartarNosso(ops_.consulta, ops_.ddl, ops_.conexao, alvo_));`. Os `NOVOS` não mudam.
- **`FAILS[17]`** passa a, no molde do `FAILS[17]` de hoje:
  ```
  "FAIL!  : TstProvaRestauracao::limpezaQueFalhaDevolveOErroPrimario(DROP que falha) 'contagemDe(mundo.ops.diario, QStringLiteral(\"ddl:DROP TABLE notalivre_restauro.\")) > 0' returned FALSE."
  ```
  A prova do texto é o job `mutante_copia` no run do G4a. Se ele der PARADA nesse par por texto, o main manda corrigir pelo log, no commit seguinte.
- **Ficam idênticas e com contagem 1:** M8, M9, M11, M12, M15 e M17. O `FAILS[9]` (M10, `abrir a sessao`) também não muda.

**G4b:**
- **`ANTIGOS[14]`** (M15) passa a `if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco)) {`, e **`NOVOS[14]`** passa a `if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco) && false) {`. O `FAILS[14]` não muda: o slot `sessaoForaDoTemporarioNaoEscreve` cai pela primeira `QCOMPARE`, o código.
- As outras âncoras ficam idênticas e com contagem 1.

## 9. Compilação e execução (trabalho pesado, lição f)

- **Pela trava, sempre:** toda compilação e toda execução no host rodam dentro de `~/.claude/bin/pesado --teto 30 -- <comando>`, esperando na trava (NF-07, L-11). Nunca fora dela.
- **Sem CMake:** o configure não conclui no host (Connector/C ausente; NF-05: não instale nada). Compile à mão, um arquivo por vez, com `g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -c`. O `-Wno-sfinae-incomplete` só para o aviso dos cabeçalhos do Qt do host, com a linha do aviso no relatório.
- **O que compilar:** os `.cpp` de produto tocados e os dois testes de unidade.
- **Linkar e rodar:**
  - `tst_prova_restauracao`: linke e rode, sem janela (NF-04), com o moc, numa pasta de build própria. Use o conjunto mínimo de objetos que resolve, sem nenhum `.cpp` da Foundation que inclua `mysql.h` (`conexao`, `preparado`, `leitura`, `transacao`, `modo_*`).
  - `tst_adaptadores_copia`: se o link pedir o conector, fica só compilado, e o motivo vai no relatório.
- **Integração:** `tst_copia_banco.cpp` não compila no host (`mysql.h` ausente). Mexa nele no molde exato das linhas vizinhas, e o CI decide.
- **Pastas (lição i), sem git que escreva:**
  - árvore espelhada só dos arquivos do item 1: `/var/tmp/builds/claude-1000/nl3-1d-passo4-R/4a/`, `/var/tmp/builds/claude-1000/nl3-1d-passo4-G/4a/`, e o mesmo com `4b/`;
  - build: `/var/tmp/builds/claude-1000/nl3-1d-passo4-build/`;
  - saídas: `/var/tmp/builds/claude-1000/nl3-1d-passo4-<R|G>-<4a|4b>.log`.
- **Não roda:** build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 10. Proibições

- **Nada fora da lista:** sem tocar arquivo fora do item 1 da sua metade, e sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` ou `commit`. O main commita.
- **DROP só nos literais:** sem DROP DATABASE no produto. Sem DROP TABLE que não seja literal de `EntradaDeCopia` ou `ddlApagarMarca`. Sem `IF EXISTS` no produto.
- **SQL só literal:** sem SQL montado em execução, nem para comparar (NF-34 (c)).
- **Sem terceiro nome:** sem salto ao segundo nome por outro erro que não `kCodigoDoDiretorioPreso` (ressalva b).
- **Sem relógio nem fuso:** sem relógio local ou fuso da máquina em código ou teste deste passo (lição g). A coluna do instante é `DATETIME`, nunca `TIMESTAMP` (decisão 4).
- **Fail-closed:** sem caminho que passe calado (lição h). Banco ausente no descarte, tabela sem entrada, literal divergente e sessão no outro nome devolvem erro.
- **G não muda teste (lição e):** se o G precisar mudar um teste, pare e devolva ao CTO.
- **Sem mutante:** sem rodar, aplicar ou compilar mutante, nem na worktree nem em cópia. Sabotagem só nos termos da P5 (resposta do líder de 29/11/2026, verbatim: "Branch descartável, já autorizada (Recomendado)"): numa branch descartável, nunca mergeada, uma por linha que nascer verde sem mutante que a mate, listada no relatório antes do push do main.
- **Texto:** sem travessão nem meia-risca em código, comentário ou mensagem.
- **Desvio:** sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 11. Paralelo e ordem de commit

- **Nenhum passo corre ao lado do 4.** Os passos 1, 2, 3 e 11 fecharam (commits até o `1fb9303`, CI 46587447019 verde).
- **O 5 espera o 4** (plano, seção 6, coluna "Espera"). Os dois dividem:
  - `tests/unit/mid/persistencia/CMakeLists.txt`;
  - as quatro `slots:` do `ci.yml`;
  - os dois arquivos de piso.

  E o 5 mexe na porta de escrita, que conta com o descarte deste passo.
- **O 6a espera o 5.**
- **Ordem do main:** R4a, G4a (verde), R4b, G4b (verde), um push por commit, sem commit de outro passo no meio de um par R e G.

## 12. Decisões do CTO nesta ordem (L-15, para ratificação)

1. **O passo 4 sai em duas metades, 4a e 4b, em série.** Motivo: o 4b muda a assinatura de três métodos das frentes públicas, com a falsa de dois bancos. Um executor haiku com as duas coisas num R só erraria mais. Cada metade tem R e G verificáveis sozinhos.
2. **Os arquivos fora da linha do passo 4 no plano:**
   - `copia_seguranca.cpp`, `restauracao.h`, `copia_seguranca.h` (alias e assinaturas) e `catalogo_copia_produto.h` e `.cpp`;
   - `tests/integracao/banco/CMakeLists.txt` e as `slots:`.

   Motivo: o descarte por tabela precisa da lista de literais do catálogo, que só a orquestração tem, e o segundo nome precisa chegar às frentes. Nenhum desses arquivos é de um passo em curso. A linha do plano dizia "só Mid", e continua só Mid: nenhum arquivo da Foundation muda.
3. **O DROP TABLE de cada tabela é um campo `Ddl` da `EntradaDeCopia`, um por nome reservado.** O gate `ehDdlDoTemporario` aceita a forma `DROP TABLE <reservado>.<identificador>`, e a `conferirLiteraisDoDescarte` confere, antes de qualquer DDL, que o literal é da própria tabela e do próprio banco. Motivo:
   - o `Ddl` sem construtor padrão faz a compilação recusar entrada sem literal (fail-closed pelo tipo);
   - o gate não precisa conhecer o catálogo;
   - a conferência fecha o erro de quem escreve o catálogo;
   - é o mesmo molde do `contagem` literal que a entrada já tem.
4. **As colunas da marca:** `dona VARBINARY(256)`, `versao_anterior INT`, `versao_nova INT`, `troca_em DATETIME`, `nome_da_copia VARBINARY(128)` e `resultado_pos_troca TINYINT`, todas anuláveis.
   - **Códigos do resultado:** nulo é "sem resultado", 1 é "aprovada" e 2 é "retido" (DA-3.1d.18). O 6c grava e o 6a lê por eles.
   - **Por que `DATETIME`:** o `UTC_TIMESTAMP()` é gravado sem conversão, e o `TIMESTAMP` converteria pelo fuso da sessão (lição g).
   - **Por que `VARBINARY`:** compara byte a byte.
   - **Tamanhos:** um nome de banco tem até 64 caracteres; o nome da cópia com R tem 65 bytes.
5. **O resto só é apagado com o charset e o collation da criação.** Senão, a decisão é `Recusar`. Motivo: o banco esvaziado é reaproveitado sem CREATE, então ele tem de ter as opções que o CREATE literal daria (ressalva a do Narciso).
6. **O mapeamento do erro 3678 para `sql.diretorio_do_banco_existe`, em `src/foundation/sql/erros.cpp`, fica para o G do 8c, e não para este passo.**
   - Motivo: só a integração no MySQL prova o mapeamento. O slot `diretorioPresoPassaAoSegundoNome` do 8c nasce vermelho sem ele, que é o R natural.
   - Aqui, o salto é provado pela falsa com o código, e o código fica fixado como contrato em `kCodigoDoDiretorioPreso`.
   - **Fonte (NF-25):** MySQL 8.4 Server Error Reference, lida em 01/12/2026, verbatim: "Error number: 3678; Symbol: ER_SCHEMA_DIR_EXISTS; SQLSTATE: HY000. Message: Schema directory '%s' already exists. This must be resolved manually (e.g. by moving the schema directory to another location)." (https://dev.mysql.com/doc/mysql-errors/8.4/en/server-error-reference.html).
   - **NÃO MEDIDO:** se o MariaDB usa o número 3678 para outra coisa. O 8c confere antes de mapear só pelo número.
   - **A ordem do 8c leva** este item, a linha nova em `semTextoDoServidorEmTodoCodigoDoBanco` e o `cleanup()` da integração com o `notalivre_restauro2`.
7. **O resto deixado no `notalivre_restauro2` não é recolhido aqui.** É o caso em que o primeiro nome volta a criar depois de uma morte no segundo, e esse resto é cópia dos dados do usuário no servidor dele. Motivo: a leitura do estado de antes é do 6a (DA-3.1d.11). A ordem do 6a passa a ler o resto dos dois nomes e a apagá-lo pela mesma regra.
8. **Sem lista de literais por versão neste passo.** O registro cobre as tabelas do `CatalogoDeCopia` passado, e uma tabela do resto sem entrada dá `copia.descarte_incompleto`. Motivo: o catálogo por versão do produto é do 6a. Até lá, o catálogo do produto só tem a `nl_migracao`.
9. **O GRANT não muda** (FATO, `tools/conteiner/banco/sql_root.sh:54`, `notalivre\_%`). A linha "no prefixo do GRANT" do plano já está cumprida.
10. **No 4b, a conferência do nome da sessão de escrita passa a ser só a do nome exato do banco escolhido**, no lugar da linha do M15, e as âncoras do M15 andam junto. Motivo: com o segundo nome, "é um dos reservados" deixa passar calada a sessão no outro nome (lição h). Duas guardas, uma sob a outra, deixariam o M15 vivo. O M15 continua sendo o mesmo mutante (a sessão de escrita deixa de conferir o banco), morto no mesmo slot.

Nenhuma delas reabre uma decisão do líder (P1 a P8). Nada desta ordem vai à fila do líder.

**Revisão do CISO (01/12/2026).** Narciso (CISO) revisou esta ordem, e o main aceitou. Duas ressalvas e três decisões:
- **Ressalva 1:** a linha `resto_com_charset_diferente` (item 4.2.3) cobre o resto com charset diferente do da criação. Por causa dela, a soma do G4a passa a +16 (item 7).
- **Ressalva 2:** o resto deixado no `notalivre_restauro2` vai ao 6a (decisão 7). A pendência fica registrada no plano (seção 11) e no `TODO.md` antes do G4b.
- **Decisão (a):** o código 3678 no MariaDB segue NÃO MEDIDO. O 8c mede na 11.8 antes de mapear pelo número.
- **Decisão (b):** no 8c, `kCodigoDoDiretorioPreso` do Mid passa a usar a constante da Foundation, como fonte única.
- **Decisão (c):** para o 6a e o 6c, só o resultado 1 libera o prazo do anterior; nulo, 2 ou outro valor seguram. Sem CHECK no DDL.

## 13. O que devolve

Relatório em até 6 linhas, por metade:
- as duas pastas e os dois logs;
- os slots e as linhas, vermelhos no R e verdes no G;
- a conta dos pisos, com o script;
- a saída da conferência das âncoras;
- os `criar` que ganharam `apagarReservado` (só no 4a);
- os desvios.

O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo4.md`, com uma seção de desvios por metade.
