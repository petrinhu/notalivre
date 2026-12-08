<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 5 da NL-3.1d, posse das travas, trava da migração em curso e porta de escrita

Caetano (CTO), 01/12/2026, 08:58 UTC. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `6ef994e` (última mudança do plano); worktree no `e0b7408`, CI 46606216178 verde (20/20), mutantes da cópia 19/19 mortos. Modelo de forma: a ordem do passo 4, com a revisão do CISO (seção 12 dela). Regime da noite (L-15): o líder dorme até 09:30 e mandou "clevel decide"; as decisões técnicas que tomei estão no item 12, com o motivo, para a ratificação dele.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` (modelo haiku). **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) e `tech-lead` (a trava), como manda a linha do passo 5 no plano. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md, AUDITORIAS.md).

**O passo vem em duas metades, em série: 5a e 5b** (decisão 1 do item 12). 5a é só Foundation: a posse das travas, a trava da migração em curso e as respostas puras. 5b é o Mid: a porta `comEscritaNoBanco` e o adaptador real dela. Cada metade tem R e G próprios. O executor faz **só a metade que o main mandar** e para. O 5b começa depois que o G5a estiver commitado e verde, de preferência numa instância nova.

**Sozinho na worktree:** nenhum outro passo corre junto (item 11). Mesmo assim, não use `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`.

## 0. Leia antes, e pare se a ordem divergir do plano

**No plano, leia inteiras estas partes:**
- seção 0.3: os itens "Locking Functions" (MySQL e MariaDB) e "Locking Reads";
- seção 1: passos 3, 11 e 14 do fluxo;
- 4.1: as linhas "Escrita no banco real durante a migração" e "App aberto em versão antiga";
- 4.3: o D8 e o D9;
- 5.1 inteira; 5.2: a linha de `tst_escrita_no_banco`; 5.3: a linha de `tst_travas_banco`; 5.4 inteira;
- seção 6: a linha do passo 5 e o parágrafo "Ordem de serviço de cada executor";
- seção 7: DA-3.1d.2 e DA-3.1d.3;
- seção 10: a linha "A reentrância da trava e o `IS_USED_LOCK` nos 16 pares";
- seção 11: o item (a).

**No código:**
- `src/foundation/sql/include/nl/foundation/sql/copia_banco.h` (bloco "Travas") e `migrador.h` (`kEsperaDaTravaSegundos`);
- `src/foundation/sql/privado/nl/foundation/sql/trava_da_base.h` e `trava_migracao.h`, com os `.cpp` deles;
- `src/foundation/sql/copia_geracao_banco.cpp`: o comentário das linhas 7 e 8 (ADL) e os dois invólucros perto da linha 506;
- `src/foundation/sql/copia_restauracao_banco.cpp`: `tomarTravaNomeada` e `soltarTravaNomeada` (linhas 123 a 144);
- `src/mid/persistencia/operacoes_copia_banco.cpp`: a classe `ConexaoSqlDoApp` (o `travar` cai num `else` para a `nl_restauro`);
- `src/mid/persistencia/adaptadores_copia.h` e `operacoes_copia_temporario.cpp`: `semTextoDoServidor` e `mensagemDoGrupo`;
- `tests/unit/foundation/sql/tst_migracao_trava.cpp` (molde da resposta pura);
- `tests/integracao/banco/tst_copia_sql_banco.cpp` inteiro (molde da integração: `Arranjo`, `arranjoProduto`, `arranjoDoSlot`, `ehMysql`, `dadosDe`, `abrir`, `abrirSemLinha`, `situacao`, `initTestCase`, `cleanup`, e o slot `travasTomadasEsperadasESoltas`);
- `tests/unit/mid/persistencia/CMakeLists.txt` e `tests/integracao/banco/CMakeLists.txt`.

**As leis do projeto:** `CLAUDE.md` e `GODS_LAWS.md` da worktree, nas NF-02, 03, 04, 07, 09, 10, 18, 32, 33 e 34 (c).

**Lição (a) dos passos 1 a 4.** Se algo desta ordem contradiz o plano ou o código (nome, assinatura, número de linha, arquivo), **pare antes de escrever** e devolva a divergência ao main, com arquivo e linha. Não escolha sozinho. **As divergências já declaradas no item 12 não são motivo de parada:** são decisões do CTO, com o motivo, e valem sobre a linha do plano.

**O que este passo resolve:**
- **DA-3.1d.2, posse conferida pelo servidor (M-2).** A Foundation passa a responder "esta sessão segura a trava?" para a trava da base e para a trava nomeada. Quem usa a resposta é a pré-troca do 6c.
- **DA-3.1d.3, a segunda trava e a porta de escrita.** A trava `nl_migrando_` da base, tomada pela migração só durante o fluxo (quem toma é o 6a), e a porta `comEscritaNoBanco`, que toda escrita do app no banco real usará (NL-3.5 e NL-3.7, plano 11 (a)).
- **Seção 10 do plano:** a reentrância da trava e o `IS_USED_LOCK` medidos nos 16 pares.

**Leis que disparam:**
- NF-02: Foundation em `src/foundation/sql`, Mid em `src/mid/persistencia` e no cabeçalho público do Mid; nenhum diretório novo; nenhum `#include` do Mid na Foundation.
- NF-03: nomes em português sem acento e `std::expected`.
- NF-04: o CI do SHA empurrado é o portão.
- NF-07: um pesado por vez, na trava (item 9).
- NF-09, NF-10 (SPDX nos arquivos novos), NF-18 (texto fixo, sem nome, caminho ou valor; sem travessão nem meia-risca), NF-32 (uma função, um assunto), NF-33 (o teste nasce vermelho).
- NF-34 (c): todo SQL é literal `Consulta::de` ou `Ddl::de`; o prefixo da trava vai por parâmetro vinculado, como hoje.
- L-35, L-36, L-45.

**Não disparam, conferidas:**
- NF-05: nada a baixar. NF-06, NF-29 e NF-30: nenhum certificado, segredo ou senha.
- NF-12 e o `mutante_copia.sh`: nenhum arquivo deste passo é mutado por ele (FATO, `tools/mutacao/mutante_copia.sh:85-103`). As âncoras não mudam. O filtro do CI (`ci.yml:667`) casa `copia_banco.h`, os `CMakeLists.txt` e o `ci.yml`, então os 19 pares rodam no run de cada G e têm de dar 19 mortos.
- NF-17: este passo não apaga dado nem muda schema do produto.

## 1. Arquivos

### 1.1 Metade 5a (Foundation)

**Pode tocar (e só estes):**
- `src/foundation/sql/include/nl/foundation/sql/copia_banco.h`: só o bloco "Travas" (5 declarações novas e o comentário).
- `src/foundation/sql/privado/nl/foundation/sql/trava_da_base.h` e `src/foundation/sql/trava_da_base.cpp`: 4 funções novas em `detalhe`. A classe `TravaDaBase`, `tomarTravaDaBase` e `soltarTravaDaBase` não mudam.
- `src/foundation/sql/privado/nl/foundation/sql/trava_migracao.h` e `src/foundation/sql/trava_migracao.cpp`: 2 funções puras novas. `respostaDaTrava` não muda.
- `src/foundation/sql/copia_geracao_banco.cpp`: só os 4 invólucros públicos novos, logo depois de `soltarTravaDaBase` (perto da linha 514).
- `src/foundation/sql/copia_restauracao_banco.cpp`: só `posseDaTravaNomeada`, logo depois de `soltarTravaNomeada`.
- `tests/unit/foundation/sql/tst_migracao_trava.cpp`: 2 slots novos. O CMake dele não muda (o executável inteiro é uma entrada de CTest).
- `tests/integracao/banco/tst_travas_banco.cpp` (novo) e `tests/integracao/banco/CMakeLists.txt` (o bloco novo do item 4.3, no fim do arquivo).
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 65`, que viram `slots: 69`, no R (passo 5a: 4 slots de integração).
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` (item 7). O `flatpak/piso_suite.txt` não muda no 5a.

### 1.2 Metade 5b (Mid)

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/escrita_no_banco.h` (novo, público).
- `src/mid/persistencia/escrita_no_banco.cpp` (novo: a porta, pura sobre a frente).
- `src/mid/persistencia/escrita_no_banco_sql.cpp` (novo: o adaptador real da frente).
- `src/mid/persistencia/CMakeLists.txt`: só os dois nomes novos na lista do `add_library`.
- `tests/unit/mid/persistencia/tst_escrita_no_banco.cpp` (novo) e `tests/unit/mid/persistencia/CMakeLists.txt` (o bloco novo do item 5.2, no fim do arquivo).
- `tests/integracao/banco/tst_travas_banco.cpp`: só o slot `escritaAlheiaEsperaATrava`, o `#include` do cabeçalho do Mid e o que ele usa.
- `tests/integracao/banco/CMakeLists.txt`: no bloco do `tst_travas_banco`, o nome do slot novo no `foreach` e `nl_mid_persistencia` no `target_link_libraries`.
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 69`, que viram `slots: 70`, no R (passo 5b: 1 slot de integração).
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt` (item 7).

### 1.3 Não pode tocar (as duas metades)

- `src/mid/persistencia/operacoes_copia_banco.cpp` e `src/mid/include/nl/mid/persistencia/operacoes_copia_banco.h`. A linha 5 do plano já não cita o `operacoes_copia_banco.cpp` (alinhada na revisão do CISO, seção 12); este passo não o toca (decisões 6 e 7).
- `src/mid/include/nl/mid/persistencia/copia_seguranca.h`: o enum `Trava` e a interface `ConexaoDoBancoReal` não mudam (decisão 7).
- `executor.h`, `executor.cpp`, `leitura.cpp`, `conexao.cpp`, `opcoes_sessao.cpp`, `vinculos.cpp`, `erros.cpp`; `src/foundation/cripto`, `src/mid/cofre`, `src/foundation/pkcs12`, `src/mid/composicao`, `apps/`.
- `src/foundation/sql/CMakeLists.txt`: nenhum `.cpp` novo na Foundation.
- `banco_temporario.*`, `copia_seguranca.cpp`, `restauracao.h`, `adaptadores_copia.h`, `operacoes_copia_temporario.cpp`, `arquivo_copia.*`, `pasta_copias.*`, `retencao*`, `estado_migracao.*`, `lugar_da_troca.cpp`.
- `tools/**`, inclusive `tools/mutacao/mutante_copia.sh` e `tools/conteiner/**`.
- `.github/workflows/ci.yml` fora das quatro linhas `slots:`.
- Os testes de hoje, fora dos listados acima.
- `TODO.md`, o plano, as ordens, `AUDITORIAS.md`.

Arquivo fora desta lista que precise mudar volta ao CTO antes de ser tocado.

## 2. Comportamento da metade 5a

### 2.1 As respostas puras (`trava_migracao.h` e `.cpp`)

Ao lado de `respostaDaTrava`, no namespace `nl::foundation::sql::detalhe`:

```cpp
/// Lê a resposta de "IS_USED_LOCK(nome) = CONNECTION_ID()". Uma linha com uma coluna inteira 1: esta sessão segura a
/// trava (true). Inteiro 0 ou nulo: não segura (false); o nulo é a trava livre. Qualquer outra forma (sem linha, mais de
/// uma coluna, texto, outro inteiro): "migracao.trava_falhou".
[[nodiscard]] std::expected<bool, nl::base::Erro> respostaDaPosse(const Linhas& linhas);

/// Lê a resposta de "IS_USED_LOCK(nome) IS NOT NULL". Inteiro 1: a trava está em uso por alguma sessão (true). Inteiro 0:
/// livre (false). Qualquer outra forma, inclusive o nulo, que a consulta devolve só sem banco na conexão (DATABASE() nulo): "migracao.trava_falhou".
[[nodiscard]] std::expected<bool, nl::base::Erro> respostaDoUso(const Linhas& linhas);
```

Use o `inteiroUnico` que o arquivo já tem para o inteiro. O nulo é uma linha com uma coluna `Nulo`: confira com `std::holds_alternative<Nulo>` numa função pequena própria, no `namespace` anônimo. O erro `migracao.trava_falhou` usa a mesma mensagem fixa de `respostaDaTrava`.

### 2.2 As consultas (`trava_da_base.h` e `.cpp`, em `detalhe`)

```cpp
/// IS_USED_LOCK da trava da base igual ao CONNECTION_ID() desta sessão (DA-3.1d.2, M-2).
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& executor);
/// GET_LOCK da trava da migração em curso, com a espera do migrador (DA-3.1d.3). Respostas: as de respostaDaTrava.
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& executor);
/// RELEASE_LOCK da trava da migração em curso. Só o erro de SQL conta.
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& executor);
/// A trava da migração em curso desta base está em uso por alguma sessão.
[[nodiscard]] std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& executor);
```

**Nome da trava nova (decisão 2):** prefixo `nl_migrando_` (12 caracteres) mais os **52** primeiros dígitos do SHA-256 de `DATABASE()`, que somam 64. Constante nova no `namespace` anônimo, ao lado de `kPrefixoDaTravaDaBase`:

```cpp
// Trava da migração em curso (DA-3.1d.3): o prefixo de 12 caracteres e 52 dígitos do SHA-256 da base somam os 64 que o
// MySQL aceita como nome de trava.
constexpr QByteArrayView kPrefixoDaMigracaoEmCurso = "nl_migrando_";
```

**SQL, literal, com o prefixo sempre por parâmetro (texto exato):**

| Função | Consulta | Parâmetros | Resposta |
|---|---|---|---|
| `posseDaTravaDaBase` | `SELECT IS_USED_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 56))) = CONNECTION_ID()` | `kPrefixoDaTravaDaBase` | `respostaDaPosse` |
| `tomarTravaDaMigracaoEmCurso` | `SELECT GET_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52)), ?)` | `kPrefixoDaMigracaoEmCurso`, `kEsperaDaTravaSegundos` | `respostaDaTrava` |
| `soltarTravaDaMigracaoEmCurso` | `SELECT RELEASE_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52)))` | `kPrefixoDaMigracaoEmCurso` | só o erro de SQL |
| `migracaoEmCurso` | `SELECT IF(DATABASE() IS NULL, NULL, IS_USED_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), 52))) IS NOT NULL)` | `kPrefixoDaMigracaoEmCurso` | `respostaDoUso` |

Erro do Executor volta como veio. Copie a forma de `tomarTravaDaBase` e `soltarTravaDaBase`, que estão no mesmo arquivo.

### 2.3 A nomeada (`copia_restauracao_banco.cpp`)

```cpp
// IS_USED_LOCK da trava nomeada igual ao CONNECTION_ID() desta sessão; a resposta passa por respostaDaPosse.
std::expected<bool, Erro> posseDaTravaNomeada(Executor& executor, QByteArrayView nome)
```

Consulta, texto exato: `SELECT IS_USED_LOCK(?) = CONNECTION_ID()`, com o nome por parâmetro. Inclua `trava_migracao.h` se o arquivo ainda não o inclui.

### 2.4 A API pública (`copia_banco.h`)

No bloco "Travas", depois de `soltarTravaNomeada`, e com o comentário do bloco acrescido de uma frase: "A posse pergunta ao servidor se esta sessão segura a trava (DA-3.1d.2); a trava da migração em curso é a segunda trava da DA-3.1d.3, com o nome `nl_migrando_` e 52 dígitos do hash da base."

```cpp
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& executor);
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaNomeada(Executor& executor, QByteArrayView nome);
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& executor);
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& executor);
[[nodiscard]] std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& executor);
```

Os 4 que não são da nomeada ganham, em `copia_geracao_banco.cpp`, invólucros que chamam `detalhe::` **de forma qualificada**, como os dois de hoje (o comentário das linhas 7 e 8 do arquivo explica a ambiguidade por ADL).

**Ordem das travas (contrato para o 6a, decisão 5), no comentário do bloco:** base, depois `nl_migrando_`, depois `nl_restauro`, que é sempre a mais de dentro. Solta-se na ordem inversa: primeiro a `nl_restauro`, depois a `nl_migrando_`, por último a base. Ninguém toma a `nl_migrando_` sem segurar a base.

## 3. Comportamento da metade 5b

### 3.1 O cabeçalho público (`escrita_no_banco.h`)

Namespace `nl::mid::persistencia`. Não inclua `copia_seguranca.h`: use `std::expected<..., nl::base::Erro>` por extenso (o alias `Resultado` mora lá e não pode ser declarado de novo).

```cpp
/// Frente da porta de escrita sobre a conexão do app com o banco real (DA-3.1d.3). Cinco métodos, no máximo (DA-3.1c.36).
class ConexaoDaEscrita {
public:
    virtual ~ConexaoDaEscrita() = default;
    /// GET_LOCK da trava da base, com a espera do migrador.
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> tomarTravaDaBase() = 0;
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> soltarTravaDaBase() = 0;
    /// A trava da migração em curso desta base está em uso.
    [[nodiscard]] virtual std::expected<bool, nl::base::Erro> migracaoEmCurso() = 0;
    /// Linhas da nl_migracao do banco real, em ordem de versão.
    [[nodiscard]] virtual std::expected<std::vector<nl::foundation::sql::LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes() = 0;
    /// Roda o corpo numa transação da mesma conexão: erro do corpo desfaz.
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> transacao(
        const std::function<std::expected<void, nl::base::Erro>()>& corpo) = 0;
};

/// Porta de toda escrita do app no banco real (DA-3.1d.3). Toma a trava da base; ocupada além da espera, devolve
/// migracao.em_curso se a trava da migração em curso estiver em uso, ou escrita.ocupada se não. Com a trava, confere a
/// versão do schema do real contra a do binário (migracao.schema_diferente) e roda o corpo numa transação. Solta a trava
/// em todo caminho em que a tomou, inclusive com erro. O erro do corpo sai primeiro; corpo gravado com trava que não
/// saiu: escrita.trava_nao_solta. Quem recebe escrita.trava_nao_solta não repete o corpo e fecha a conexão: o servidor solta as travas da sessão, e a reconexão automática está desligada (opcoes_sessao.cpp:21). O corpo escreve pela mesma conexão da frente.
[[nodiscard]] std::expected<void, nl::base::Erro> comEscritaNoBanco(
    ConexaoDaEscrita& conexao, int versaoDoBinario, const std::function<std::expected<void, nl::base::Erro>()>& corpo);

/// Adaptador real sobre a conexão do app (escrita_no_banco_sql.cpp). Vive enquanto o executor viver.
[[nodiscard]] std::unique_ptr<ConexaoDaEscrita> conexaoDaEscritaSobre(nl::foundation::sql::Executor& executor);
```

### 3.2 A porta (`escrita_no_banco.cpp`), átomos em `namespace` anônimo

Códigos e mensagens fixas (NF-18), escritos à mão:

| Código | Mensagem |
|---|---|
| `migracao.em_curso` | "o banco está sendo atualizado; tente de novo quando a atualização terminar" |
| `escrita.ocupada` | "outra gravação está em curso neste banco; tente de novo em instantes" |
| `migracao.schema_diferente` | "o banco está numa versão diferente da deste app" |
| `escrita.trava_nao_solta` | "a gravação foi feita, mas a trava do banco não foi solta" |

Quem recebe `escrita.trava_nao_solta` não repete o corpo e fecha a conexão (R3 da revisão do CISO, seção 12; ver o comentário de 3.1).

**Átomos:**

1. **`versaoDoReal(const std::vector<LinhaMigracaoBanco>& linhas)`** devolve `std::expected<int, Erro>`. Regra: não vazio, e cada linha `i` (a partir de 0) com `versao == i + 1` e `sucesso == 1`; devolve `linhas.size()`. Qualquer outro caso, `migracao.schema_diferente` (fail-closed: vazio, sucesso 0, buraco ou repetição na sequência).
2. **`recusaDaTrava(ConexaoDaEscrita&, const Erro& daTrava)`**: se o código não for `migracao.trava_ocupada`, devolve o erro como veio, sem consultar mais nada. Se for: `migracaoEmCurso()`; erro dela sai como veio; `true` dá `migracao.em_curso`; `false` dá `escrita.ocupada`.
3. **`escreverComTrava(ConexaoDaEscrita&, int versaoDoBinario, corpo)`**: `lerMigracoes()`; erro sai como veio; `versaoDoReal`; erro sai como veio; depois a conferência, **numa linha só e uma vez no arquivo** (a linha do D9, para o 12b):
   ```cpp
   if (*versao != versaoDoBinario) {
   ```
   que devolve `migracao.schema_diferente`. Por fim, `conexao.transacao(corpo)`, e o resultado sai como veio.

**`comEscritaNoBanco`**, nesta ordem:
1. A linha do D8, **numa linha só e uma vez no arquivo**:
   ```cpp
   auto tomada = conexao.tomarTravaDaBase();
   ```
   Sem a trava, devolve `recusaDaTrava(conexao, tomada.error())`, **sem soltar** (só solta o que tomou).
2. Logo depois de tomar a base (R4 da revisão do CISO, seção 12): `migracaoEmCurso()`. Se der verdadeiro, solta a base e devolve `migracao.em_curso`, porque o `GET_LOCK` é reentrante e uma escrita na mesma conexão que migra passaria. Se der falso, segue. Se a consulta falhar, solta a base e devolve o erro da consulta como veio, sem ler as migrações nem abrir transação (seção 12, pendência 1). Nos dois ramos que param aqui, a soltura roda sempre e o erro que sai é o primário (`migracao.em_curso` ou o da consulta), mesmo que a soltura falhe: sem gravação não há `escrita.trava_nao_solta` (seção 12, pendência 2).
3. `auto resultado = escreverComTrava(...)`.
4. `auto soltada = conexao.soltarTravaDaBase();`, sempre, depois do passo 3.
5. Se `resultado` tem erro, devolve o erro dele (o primário), mesmo que a soltura também tenha falhado.
6. Se a soltura falhou, devolve `escrita.trava_nao_solta` (decisão 4).
7. Senão, sucesso.

Sem relógio, sem fuso, sem `sleep`: a espera é a do `GET_LOCK` no servidor.

### 3.3 O adaptador real (`escrita_no_banco_sql.cpp`)

Uma classe `final` no `namespace` anônimo, `ConexaoSqlDaEscrita`, com o `Executor&`, e a fábrica `conexaoDaEscritaSobre`. Inclua `adaptadores_copia.h` para o `semTextoDoServidor`.

- `tomarTravaDaBase`, `soltarTravaDaBase`, `migracaoEmCurso` e `lerMigracoes` chamam as funções públicas de `copia_banco.h` (`sql::tomarTravaDaBase`, `sql::soltarTravaDaBase`, `sql::migracaoEmCurso`, `sql::lerMigracoes`), e todo erro sai por `semTextoDoServidor`, como em `ConexaoSqlDoApp`.
- `transacao(corpo)`: `executor_.transacao([&corpo](Executor&) { return corpo(); })`. O erro sai por `semTextoDoServidor` **só se o código começar por `sql.`**; os outros (os do corpo) saem como vieram, com a mensagem deles (decisão 8).

## 4. Testes da metade 5a

**Forma de cada linha (lições b e c):**
- Todo teste QtTest termina em `#include "tst_x.moc"`. O `tst_migracao_trava.cpp` já tem; o `tst_travas_banco.cpp` novo termina em `#include "tst_travas_banco.moc"`.
- **A primeira asserção de cada linha nova é uma `QCOMPARE`** de um texto composto. Nada de `QVERIFY` antes dela.
- O esperado é literal no teste, escrito à mão. Nunca é calculado pela função do produto.
- Nomes de linha em ASCII, sem acento nem vírgula (L-45).
- **Texto de um resultado:** `std::expected<bool, Erro>` vira `sim`, `nao` ou o código; `std::expected<void, Erro>` vira `ok` ou o código. Escreva um auxiliar `textoDe` por tipo no próprio teste.

### 4.1 `tst_migracao_trava.cpp`: 2 slots novos, 13 linhas

Colunas: `QByteArray forma` e `QByteArray esperado`. Um auxiliar `linhasDaForma(forma)` monta a resposta a partir do nome da forma (não use `sql::Linhas` como coluna: o tipo não tem metatipo registrado).

| Forma | Linhas montadas |
|---|---|
| `um` | uma linha, uma coluna, `qint64{1}` |
| `zero` | uma linha, uma coluna, `qint64{0}` |
| `dois` | uma linha, uma coluna, `qint64{2}` |
| `nulo` | uma linha, uma coluna, `sql::Nulo{}` |
| `sem_linha` | nenhuma linha |
| `duas_colunas` | uma linha, `qint64{1}` e `qint64{1}` |
| `texto` | uma linha, uma coluna, `QByteArray("1")` |

1. **`posseSoComUmDoServidor`** (`respostaDaPosse`), 7 linhas: `um` dá `sim`; `zero` dá `nao`; `nulo` dá `nao`; `dois`, `sem_linha`, `duas_colunas` e `texto` dão `migracao.trava_falhou`. Uma `QCOMPARE(textoDe(resposta), esperado)`.
2. **`usoSoComZeroOuUmDoServidor`** (`respostaDoUso`), 6 linhas: `um` dá `sim`; `zero` dá `nao`; `nulo`, `dois`, `sem_linha` e `texto` dão `migracao.trava_falhou`. Uma `QCOMPARE`.

O nome de linha é o nome da forma.

### 4.2 `tst_travas_banco.cpp` (integração, novo; não compila no host)

**Molde:** copie de `tst_copia_sql_banco.cpp`, sem mudar a lógica, `Arranjo`, `arranjoProduto`, `arranjoDoSlot`, `ehMysql`, `dadosDe`, `abrir`, `abrirSemLinha`, `situacao`, `initTestCase` (a linha NL-CONECTOR, uma por processo) e `cleanup`. Banco do executável: `notalivre_teste_travas`, criado e apagado como no `prepararBanco` e no `cleanup` do molde, com literais próprios. Cada slot abre a primeira conexão por `abrir(a, a.dados->base.toUtf8(), "<slot>")` (uma linha NL-TLS por slot, antes de qualquer asserção) e as outras por `abrirSemLinha(a, kBancoDeTeste)`. Comentário de cabeçalho no molde do de `tst_copia_sql_banco.cpp`, com NL-3.1d, passo 5, DA-3.1d.2 e .3.

Antes da primeira `QCOMPARE`, só o que o molde já faz: `QVERIFY2(a.falta.isEmpty(), ...)`, a abertura das conexões e o `prepararBanco`. Todo resultado das travas entra no texto composto.

Sessões: `A` e `B`, duas conexões ao `notalivre_teste_travas`. Nome de trava nomeada de teste: `nl_teste_travas`.

1. **`travaDaBaseReentranteNasDuasFamilias`**: em ordem, A toma a da base; A toma de novo; B tenta tomar; A solta uma vez; B tenta tomar; posse da base em A; A solta de novo; posse da base em A; B toma; B solta. O texto composto (separado por espaço) é dos 10 resultados; esperado: `ok ok migracao.trava_ocupada ok migracao.trava_ocupada sim ok nao ok ok`.
2. **`posseDaTravaConferidaPeloServidor`**: A toma a da base; posse da base em A; posse da base em B; A toma a nomeada `nl_teste_travas`; posse da nomeada em A; posse da nomeada em B; A solta a nomeada; posse da nomeada em A; A solta a da base; posse da base em A. Esperado: `ok sim nao ok sim nao ok nao ok nao`.
3. **`travaAtravessaOCommitDoDdl`**: A toma a da base; A executa `CREATE TABLE nl_teste_travas_ddl (id INT NOT NULL PRIMARY KEY) ENGINE=InnoDB` (o DDL confirma a transação implícita); A roda uma transação com `INSERT INTO nl_teste_travas_ddl (id) VALUES (?)`, `id` 1; posse da base em A; B tenta tomar; A solta; B toma; B solta. Esperado: `ok ok ok sim migracao.trava_ocupada ok ok ok`.

4. **`travaDaMigracaoEmCursoVistaPorOutraSessao`** (R1 da revisão do CISO, seção 12): A toma a trava da migração em curso (`nl_migrando_` mais 52 dígitos do hash da base, 64 caracteres no total); B lê o uso (`sql::migracaoEmCurso`); B tenta tomar a mesma trava; A solta; B lê de novo. Esperado: `ok sim migracao.trava_ocupada ok nao`. O nome tem 64 caracteres, então o slot mede o limite de nome no MariaDB (NÃO MEDIDO até este slot rodar). O slot mede o primitivo sozinho: não toma a base, e por isso não prova a ordem do item 2.4.

Cada tentativa recusada espera os 5 s do servidor: o slot 1 tem 2, o 3 tem 1 e o 4 tem 1. Nenhum limite de tempo nestes quatro.

**Cor no R (decisão 9):** os quatro ficam vermelhos pela primeira `QCOMPARE`, porque a posse é esboço no R e põe `migracao.nao_implementado` no lugar de `sim` e `nao`. Nenhum nasce verde.

### 4.3 `tests/integracao/banco/CMakeLists.txt`, bloco novo no fim

No molde exato do bloco do `tst_copia_sql_banco`, com:
- comentário: "Travas no banco (NL-3.1d, passo 5, DA-3.1d.2 e .3): posse, reentrância, commit do DDL e, no 5b, a porta de escrita. Banco próprio, `notalivre_teste_travas`. RESOURCE_LOCK notalivre_restauro, pela regra 5.1 do plano: os slots dividem o banco e a trava dele.";
- `add_executable(tst_travas_banco tst_travas_banco.cpp)`, os mesmos `target_include_directories` e `target_compile_definitions`, e `target_link_libraries(... Qt6::Core Qt6::Test nl_foundation_sql ${NL_MARIADB_LIB} nl_warnings)`;
- `foreach(slot IN ITEMS travaDaBaseReentranteNasDuasFamilias posseDaTravaConferidaPeloServidor travaAtravessaOCommitDoDdl)`, nome `integracao.banco.travas.${slot}`, `LABELS banco`, `TIMEOUT 120` e `RESOURCE_LOCK notalivre_restauro`.

São +4 slots de integração: `slots:` de 65 para 69 nas quatro distros, no R.

## 5. Testes da metade 5b

### 5.1 A falsa (`FalsaConexaoDaEscrita`, em `tst_escrita_no_banco.cpp`)

Classe `final` que herda `mid::ConexaoDaEscrita`, com:
- `QStringList diario;`
- `std::optional<nl::base::Erro> erroAoTomar, erroDoUso, erroDasMigracoes, erroDaTransacao, erroAoSoltar;`
- `bool emCurso = false;`
- `std::vector<sql::LinhaMigracaoBanco> migracoes;` (padrão: versões 1, 2 e 3, todas com sucesso 1, checksum `QByteArray(32, '\x01')`).

| Método | Entrada no diário | Volta |
|---|---|---|
| `tomarTravaDaBase` | `trava:tomar` | `erroAoTomar` ou ok |
| `soltarTravaDaBase` | `trava:soltar` (sempre, mesmo quando falha) | `erroAoSoltar` ou ok |
| `migracaoEmCurso` | `uso:ler` | `erroDoUso` ou `emCurso` |
| `lerMigracoes` | `migracoes:ler` | `erroDasMigracoes` ou `migracoes` |
| `transacao(corpo)` | `transacao:abrir`; se `erroDaTransacao`, volta com ele sem chamar o corpo; senão chama o corpo, registra `transacao:fim` e devolve o resultado do corpo | |

O corpo do teste registra `corpo` no mesmo diário e devolve `erroDoCorpo` (um `std::optional<nl::base::Erro>` do teste) ou ok. Erros de teste: `nl::base::Erro{"teste.falha.<ponto>", std::nullopt, "falha de teste"}`, com `<ponto>` em `uso`, `migracoes`, `transacao`, `corpo` e `soltar`. A trava ocupada é `Erro{"migracao.trava_ocupada", ...}` e a trava que falhou, `Erro{"migracao.trava_falhou", ...}`.

Versão do binário em todo slot: `constexpr int kVersaoDoBinario = 3;`.

**Texto das linhas:** `codigo` é `<ok>` ou o código; `diario` é o diário juntado por um espaço.

### 5.2 `tst_escrita_no_banco.cpp`: 3 slots, 22 linhas

Cada linha: **primeira `QCOMPARE` é o código**; a segunda é o diário. A linha FAIL! que o mutante espera é "Compared values are not the same" na primeira.

**1. `escritaDuranteMigracaoRecusada`** (D8). Colunas: `QByteArray trava` (`ocupada`, `falhou` ou `tomada`; `tomada` é a trava dada, sem `erroAoTomar`), `QByteArray uso` (`sim`, `nao` ou `falha`), `codigo`, `diario`.

| Linha | trava | uso | codigo | diario |
|---|---|---|---|---|
| `migracao_segura_as_duas` | ocupada | sim | `migracao.em_curso` | `trava:tomar uso:ler` |
| `outro_escritor` | ocupada | nao | `escrita.ocupada` | `trava:tomar uso:ler` |
| `uso_falha` | ocupada | falha | `teste.falha.uso` | `trava:tomar uso:ler` |
| `trava_falhou` | falhou | sim | `migracao.trava_falhou` | `trava:tomar` |
| `mesma_conexao_migra` | tomada | sim | `migracao.em_curso` | `trava:tomar uso:ler trava:soltar` |
| `uso_falha_com_trava` | tomada | falha | `teste.falha.uso` | `trava:tomar uso:ler trava:soltar` |

**2. `escritaComSchemaDiferenteRecusada`** (D9). Colunas: `QByteArray versoes`, `codigo`, `diario`. `versoes` é uma lista `versao:sucesso` separada por espaço; vazio é nenhuma linha; `falha` é `erroDasMigracoes`. Seja `C` = `trava:tomar uso:ler migracoes:ler transacao:abrir corpo transacao:fim trava:soltar` e `R` = `trava:tomar uso:ler migracoes:ler trava:soltar`.

| Linha | versoes | codigo | diario |
|---|---|---|---|
| `mesma_versao` | `1:1 2:1 3:1` | `<ok>` | C |
| `real_mais_velho` | `1:1 2:1` | `migracao.schema_diferente` | R |
| `real_mais_novo` | `1:1 2:1 3:1 4:1` | `migracao.schema_diferente` | R |
| `versao_interrompida` | `1:1 2:1 3:0` | `migracao.schema_diferente` | R |
| `fora_de_sequencia` | `1:1 2:1 4:1` | `migracao.schema_diferente` | R |
| `sem_schema` | (vazio) | `migracao.schema_diferente` | R |
| `leitura_falha` | `falha` | `teste.falha.migracoes` | R |

**3. `escritaSoltaATravaEmTodoCaminho`**. Colunas: `QByteArray falhas` (pontos separados por espaço: `corpo`, `transacao`, `soltar`, `ocupada`, `versao`, `em_curso`, `uso`), `codigo`, `diario`. `ocupada` põe a trava ocupada com `emCurso` falso; `versao` põe as versões `1:1 2:1`; `em_curso` põe `emCurso` verdadeiro com a trava dada; `uso` põe `erroDoUso` com a trava dada.

| Linha | falhas | codigo | diario |
|---|---|---|---|
| `corpo_ok` | (vazio) | `<ok>` | C |
| `corpo_falha` | `corpo` | `teste.falha.corpo` | C |
| `transacao_falha` | `transacao` | `teste.falha.transacao` | `trava:tomar uso:ler migracoes:ler transacao:abrir trava:soltar` |
| `schema_diferente` | `versao` | `migracao.schema_diferente` | R |
| `soltar_falha_depois_da_gravacao` | `soltar` | `escrita.trava_nao_solta` | C |
| `soltar_falha_depois_do_erro` | `corpo soltar` | `teste.falha.corpo` | C |
| `trava_ocupada` | `ocupada` | `escrita.ocupada` | `trava:tomar uso:ler` |
| `em_curso_soltar_falha` | `em_curso soltar` | `migracao.em_curso` | `trava:tomar uso:ler trava:soltar` |
| `uso_falha_soltar_falha` | `uso soltar` | `teste.falha.uso` | `trava:tomar uso:ler trava:soltar` |

**Cor no R:** as 22 linhas ficam vermelhas pela primeira `QCOMPARE`, porque o esboço devolve `migracao.nao_implementado` sem chamar a frente. Nenhuma nasce verde.

**CMake (`tests/unit/mid/persistencia/CMakeLists.txt`), bloco novo no fim**, no molde do `tst_retencao`: comentário "Porta de escrita (NL-3.1d, passo 5b, DA-3.1d.3): sem servidor, com a frente falsa. Um teste no CTest por slot (mid.persistencia.escrita.<slot>), sem vírgula no nome (L-45)."; `add_executable(tst_escrita_no_banco tst_escrita_no_banco.cpp)`; `target_link_libraries(tst_escrita_no_banco PRIVATE Qt6::Core Qt6::Test nl_mid_persistencia nl_foundation_sql nl_warnings)`; `foreach` com os 3 nomes, `nl_registra_teste_qt(NAME mid.persistencia.escrita.${nome} ...)` e `FAIL_REGULAR_EXPRESSION "FAIL!"`. O teste usa só o cabeçalho público: sem `target_include_directories`.

### 5.3 `tst_travas_banco.cpp`: slot novo `escritaAlheiaEsperaATrava` (prova do adaptador real)

Uma migração de teste, no molde do `kTiposV1` do molde: `{"V0001__cria_itens.sql", sql::Ddl::de("CREATE TABLE nl_teste_travas_itens (id INT NOT NULL PRIMARY KEY) ENGINE=InnoDB")}`.

Em ordem:
1. `sql::migrar(*A, kItensV1)` (o banco fica na versão 1).
2. A toma a da base; A toma a da migração em curso (a ordem do contrato da decisão 5).
3. `auto porta = mid::conexaoDaEscritaSobre(*B);` e um corpo que insere `id` 1 em `nl_teste_travas_itens` por `B->executar(...)`.
4. `comEscritaNoBanco(*porta, 1, corpo)`, com o tempo medido por `QElapsedTimer` (relógio monótono, sem fuso).
5. A solta a da migração em curso.
6. `comEscritaNoBanco` de novo, com o tempo medido.
7. A solta a da base.
8. `comEscritaNoBanco` de novo.
9. `SELECT COUNT(*) FROM nl_teste_travas_itens`, por `sql::contarLinhas(*B, ...)`.

Primeira `QCOMPARE`, o texto composto de 9 resultados, nesta ordem (o passo 3 não entra; o passo 2 dá dois): (1) `migrar`, (2) A toma a da base, (3) A toma a da migração em curso, (4) a primeira porta, (5) A solta a da migração em curso, (6) a segunda porta, (7) A solta a da base, (8) a terceira porta, (9) a contagem. Esperado: `ok ok ok migracao.em_curso ok escrita.ocupada ok ok 1`. O `textoDe` cobre também `std::expected<ResultadoMigracao, Erro>` (dá `ok` ou o código) e `std::expected<qint64, Erro>` (dá o número ou o código). Depois, `QVERIFY2(espera1 >= 4000 && espera2 >= 4000, "a porta não esperou a trava")`: limite só de baixo, contra os 5 s do servidor (decisão 9).

No CMake: o nome no `foreach` do bloco do `tst_travas_banco` e `nl_mid_persistencia` no `target_link_libraries`. +1 slot: `slots:` de 69 para 70, no R.

**Cor no R:** vermelho pela primeira `QCOMPARE`, porque `comEscritaNoBanco` é esboço e a fábrica devolve uma frente esboço.

## 6. Estados R e G

### 6.1 R5a

**O que entra:** os testes do item 4 completos; as 5 declarações públicas e as 4 de `detalhe`, com esboços que devolvem `migracao.nao_implementado` com o texto fixo "não implementado"; as 2 respostas puras como esboço com o mesmo código; o bloco do CMake da integração; `slots: 69`. Nos esboços, o parâmetro sem uso fica sem nome na definição (por exemplo `Executor& /*executor*/`), para o `-Werror` não recusar; o mesmo vale nos esboços do R5b.

**Esperado no CI do R5a:**
- `tst_migracao_trava` vermelho, com as 13 linhas novas vermelhas pela primeira `QCOMPARE`; os 6 slots de hoje verdes.
- No job `banco`, nos 16 pares, os 4 slots novos da integração do 5a vermelhos pela primeira `QCOMPARE`.
- O `mutante_copia` dá PARADA pela linha de base vermelha.
- O portão de funções por distro fica vermelho, porque o número só muda no G.
- Tudo isso é o esperado e vai no relatório, slot por slot, com a asserção que caiu.

### 6.2 G5a

O código do item 2, com tudo verde, e os 19 pares da cópia mortos no run do G.

### 6.3 R5b

**O que entra:** os testes do item 5 completos; o `escrita_no_banco.h` completo; `comEscritaNoBanco` como esboço que devolve `migracao.nao_implementado` **sem chamar a frente**; a fábrica devolvendo uma `ConexaoSqlDaEscrita` cujos 5 métodos devolvem `migracao.nao_implementado`; os dois `.cpp` no `add_library`; o bloco do CMake da unidade; o slot e o link da integração; `slots: 70`.

**Esperado no CI do R5b:** as 22 linhas da unidade vermelhas pela primeira `QCOMPARE`; o slot novo da integração vermelho nos 16 pares; `mutante_copia` em PARADA; os portões de contagem (funções e `piso_suite`) vermelhos.

### 6.4 G5b

O código do item 3, com tudo verde, e os 19 pares da cópia mortos.

### 6.5 Linha que nascer verde no R

Nenhuma é esperada. Se alguma nascer verde, liste-a: a prova de vermelho dela segue a P5 (item 10).

## 7. Pisos (5.4), no fim de cada G

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: cada entrada de CTest **nova** soma as linhas de cada slot dela (ou 1, sem linhas) mais 2; slot novo numa entrada que já existe soma só as linhas dele. A integração não entra nesta conta (só o preset `banco` a compila, `tests/CMakeLists.txt:24`): conta só nas `slots:`. **Conte por script** (Python, sobre os `_newRow` e os `foreach`), nunca à mão, e guarde o script na pasta do G. Se o script der número diferente do estimado abaixo, vale o script, e o desvio vai no relatório.

**G5a, ESTIMADO:**
- `tst_migracao_trava` é uma entrada só, que já existe: +7 +6 = +13.
- Nativo 2425 para 2438 nas quatro distros; Flatpak 2143 para 2156 (a pasta `tests/unit/foundation/sql` só guarda os `naoCompila` com `NL_FLATPAK_BUILD`).
- `flatpak/piso_suite.txt`: 504, sem mudança (nenhuma entrada nova).

**G5b, ESTIMADO:**
- 3 entradas novas: (6 + 2) + (7 + 2) + (9 + 2) = 28 (eram 24 antes das pendências 1 a 3 do item 12).
- Nativo 2438 para 2466; Flatpak 2156 para 2184 (`tests/unit/mid/persistencia` não tem guarda `NL_FLATPAK_BUILD`).
- `flatpak/piso_suite.txt`: 504 para 507.

**Regra dos arquivos (lição d):**
- No `flatpak/piso_suite.txt`, **o número fica sempre na primeira linha, sozinho**, e o comentário novo vem logo abaixo dele, no molde dos do passo 4.
- No `funcoes_esperadas_por_distro.txt`, o parágrafo novo entra no fim do cabeçalho, no molde dos do passo 4, com "ESTIMADO; o próximo run mede", e as cinco linhas `distro N` mudam.
- Slot novo é entrada nova só quando tem `foreach` próprio no CMake (5b); slot novo dentro do executável inteiro não é (5a).

Se o run divergir, o main manda corrigir pelo medido no commit seguinte.

## 8. Âncoras do `mutante_copia.sh`

Nenhuma muda: nenhum arquivo deste passo é mutado por ele. Em cada G, confira por script que cada `ANTIGOS[i]` continua aparecendo **exatamente 1 vez** no arquivo do par, e cole a saída no detalhe. Conferir texto não é rodar mutante.

**Para o 12b (só registro, nada a fazer aqui):** a linha do D8 é `auto tomada = conexao.tomarTravaDaBase();` e a do D9 é `if (*versao != versaoDoBinario) {`, as duas em `src/mid/persistencia/escrita_no_banco.cpp`, uma vez cada. O D8 morre na linha `migracao_segura_as_duas` de `escritaDuranteMigracaoRecusada` (o código vira `<ok>`), e o D9 na `real_mais_velho` de `escritaComSchemaDiferenteRecusada`.

## 9. Compilação e execução (trabalho pesado, lição f)

- **Pela trava, sempre:** toda compilação e toda execução no host rodam dentro de `~/.claude/bin/pesado --teto 30 -- <comando>`, esperando na trava (NF-07, L-11). Nunca fora dela, nem com `nice` e `taskset` soltos.
- **Sem CMake:** o configure não conclui no host (Connector/C ausente; NF-05: não instale nada). Compile à mão, um arquivo por vez, com `g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -c`. O `-Wno-sfinae-incomplete` só para o aviso dos cabeçalhos do Qt do host, com a linha do aviso no relatório. Molde dos includes, do moc e do link: `/var/tmp/builds/claude-1000/nl3-1d-passo4b-G/compila.sh` (copie para a sua pasta; não rode o de lá).
- **O que compilar:** todo `.cpp` de produto tocado (no 5a, `trava_da_base.cpp`, `trava_migracao.cpp`, `copia_geracao_banco.cpp`, `copia_restauracao_banco.cpp`; no 5b, `escrita_no_banco.cpp` e `escrita_no_banco_sql.cpp`) e o teste de unidade da metade.
- **Linkar e rodar, sem janela (NF-04), com o moc:**
  - 5a, `tst_migracao_trava`: o objeto do teste, `trava_migracao.o` e o objeto de `src/foundation/base/erro.cpp`, com `-lQt6Test -lQt6Core`. **Sem** `--unresolved-symbols=ignore-all`: o link tem de fechar. Se o link pedir mais algum símbolo, ponha o objeto que o define e liste-o no relatório. O `fonte_de_tempo.o` e o `operacoes_copia_banco.o` da lição f não entram aqui nem no 5b: eles faltavam porque o link do passo 4 levava o `copia_seguranca.o`, que estes dois testes não levam.
  - 5b, `tst_escrita_no_banco`: o objeto do teste, `escrita_no_banco.o` e o `erro.o` da base. **Sem** `escrita_no_banco_sql.o` e sem `--unresolved-symbols=ignore-all`. Se o link pedir mais algum símbolo, ponha o objeto que o define e liste-o no relatório. Foi o `ignore-all` com objeto faltando que deu o SIGSEGV do passo 4.
- **Integração:** `tst_travas_banco.cpp` não compila no host (`mysql.h` ausente). Escreva-o no molde exato de `tst_copia_sql_banco.cpp`, e o CI decide.
- **Pastas (lição i), sem git que escreva:** árvore espelhada só dos arquivos do item 1 da metade em `/var/tmp/builds/claude-1000/nl3-1d-passo5-R/<5a|5b>/` e `/var/tmp/builds/claude-1000/nl3-1d-passo5-G/<5a|5b>/`; build e objetos dentro de cada uma; saídas em `/var/tmp/builds/claude-1000/nl3-1d-passo5-<R|G>-<5a|5b>.log`.
- **Não roda:** build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 10. Proibições

- **Nada fora da lista:** sem tocar arquivo fora do item 1 da sua metade, e sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` ou `commit`. O main commita.
- **SQL só literal:** sem SQL montado em execução (NF-34 (c)); o prefixo de trava só por parâmetro.
- **Sem enum novo em `Trava` e sem método novo em `ConexaoDoBancoReal`** (decisão 7).
- **Sem relógio nem fuso** no produto (lição g). No teste, só o `QElapsedTimer` do item 5.3.
- **Fail-closed (lição h):** nulo nunca é posse nem trava dada; resposta fora da forma é `migracao.trava_falhou`; schema que não é a sequência exata de 1 a N com sucesso 1 é recusado; a trava tomada sai em todo caminho; trava não tomada nunca é solta.
- **G não muda teste (lição e):** se o G precisar mudar um teste, pare e devolva ao CTO.
- **Sem mutante:** sem rodar, aplicar ou compilar mutante, nem na worktree nem em cópia. Sabotagem só nos termos da P5 (resposta do líder de 29/11/2026, verbatim: "Branch descartável, já autorizada (Recomendado)"): numa branch descartável, nunca mergeada, uma por linha que nascer verde sem mutante que a mate, listada no relatório antes do push do main.
- **Texto:** sem travessão nem meia-risca em código, comentário ou mensagem.
- **Desvio:** sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 11. Paralelo e ordem de commit

- **Nenhum passo corre ao lado do 5.** Os que faltam dividem arquivos com ele: o 6a espera esta API (plano, seção 6) e, como o 7, o 8a a 8c, o 9 e o 10, mexe nos dois arquivos de piso, nos `CMakeLists.txt` de `tests/unit/mid/persistencia` ou de `src/mid/persistencia`, ou nas `slots:` do `ci.yml`. O 12 e o 13 esperam o 10.
- **O 6a espera o G5b verde.**
- **Ordem do main:** R5a, G5a (verde), R5b, G5b (verde), um push por commit, sem commit de outro passo no meio de um par R e G.

## 12. Decisões do CTO nesta ordem (L-15, para ratificação)

1. **O passo 5 sai em duas metades, 5a (Foundation) e 5b (Mid), em série.** Motivo: um executor haiku com a Foundation, a porta, a falsa nova e o teste de integração num R só erraria mais; o 4a e o 4b provaram o molde. Cada metade tem R e G verificáveis sozinhos, e o slot de integração da porta só nasce quando a porta existe (lição j). Custo: dois pushes a mais no CI.
2. **O nome da trava da migração em curso é `nl_migrando_` mais 52 dígitos do SHA-256 da base, não 56.** Diverge da DA-3.1d.3 ("o mesmo hash da base"). Motivo: 12 mais 56 dão 68 caracteres, e o MySQL 8.4 recusa nome de trava acima de 64. Fonte (NF-25), MySQL 8.4 Reference Manual, "Locking Functions", lida em 01/12/2026, verbatim: "MySQL enforces a maximum length on lock names of 64 characters." (https://dev.mysql.com/doc/refman/8.4/en/locking-functions.html). A página do MariaDB sobre GET_LOCK, lida em 01/12/2026, não fala de limite (https://mariadb.com/docs/server/reference/sql-functions/secondary-functions/miscellaneous-functions/get_lock): o limite no MariaDB fica NÃO MEDIDO, e 64 é o teto seguro nas duas famílias. Colisão entre bases: 52 dígitos hexadecimais são 208 bits, sem risco prático.
3. **Posse e uso por consultas que devolvem só 0, 1 ou nulo, lidas por funções puras com teste de unidade.** A posse é `IS_USED_LOCK(nome) = CONNECTION_ID()`; o uso é `IS_USED_LOCK(nome) IS NOT NULL`. Motivo: o `IS_USED_LOCK` cru devolve o identificador da conexão, de tipo que o `leitura.cpp` (proibido e sem teste no host) teria de mapear; a comparação no servidor devolve só 0, 1 ou nulo, como o `GET_LOCK`. As formas estranhas (nulo onde não cabe, texto, outro inteiro) só se provam em unidade, porque nenhum servidor as devolve (precedente: `respostaDaTrava`, parecer do CISO I-a). Por isso tocam arquivos fora da linha do plano: `trava_migracao.*`, `trava_da_base.*`, `copia_geracao_banco.cpp`, `copia_restauracao_banco.cpp` e `tst_migracao_trava.cpp`. Fonte do valor de `IS_USED_LOCK`, a mesma página do MySQL, verbatim: "If so, it returns the connection identifier of the client session that holds the lock. Otherwise, it returns NULL."
4. **A porta: frente `ConexaoDaEscrita` com 5 métodos, corpo sem argumento, versão do binário por parâmetro, e um código novo, `escrita.trava_nao_solta`.**
   - O corpo é `std::function<std::expected<void, Erro>()>`, e não recebe o `Executor&`: o `Executor` não tem falsa possível (só nasce de `conectar`), e o corpo escreve pela mesma conexão que montou a frente.
   - A versão do real é a sequência exata 1 a N da `nl_migracao`, toda com sucesso 1; o resto é `migracao.schema_diferente`. A conferência roda com a trava tomada, para a versão não mudar entre conferir e gravar.
   - `escrita.trava_nao_solta`: com o corpo gravado e a soltura falhando, a porta não pode dizer que deu certo calada (lição h), nem dizer que a gravação falhou, porque ela foi confirmada e quem chama poderia gravar de novo (na NL-3.7, uma nota em dobro). O código diz as duas coisas. O erro do corpo, quando houver, sai primeiro.
5. **Contrato das duas travas para o 6a:** quem migra toma a da base e depois a da migração em curso, e solta na ordem inversa. Motivo: a de fora protege a de dentro; quem escreve só consulta a de dentro depois de esperar a de fora.
6. **O adaptador real da porta mora num arquivo novo, `escrita_no_banco_sql.cpp`, e não no `operacoes_copia_banco.cpp`** que a linha do plano cita. Motivo: NF-32 (a porta de escrita é outro assunto que a cópia) e o link de host do teste de unidade, que fica só com a lógica pura. A fábrica `conexaoDaEscritaSobre` sai no cabeçalho novo, e o `operacoes_copia_banco.h` não muda.
7. **A posse e a trava da migração em curso não entram no Mid da cópia neste passo.** A `ConexaoDoBancoReal` já tem os 5 métodos do teto (DA-3.1c.36), e o `ConexaoSqlDoApp::travar` trata todo valor que não é `BaseDoMigrador` como a `nl_restauro`, num `else`: um terceiro valor no enum `Trava` cairia, calado, na trava errada (fail-open). **Pendência para as ordens do 6a e do 6c:** o 6a, que toma a trava da migração em curso, troca esse `else` por uma escolha explícita que recusa valor desconhecido antes de acrescentar o valor novo; o 6c decide por qual frente a pré-troca lê a posse. As funções da Foundation deste passo são o que eles chamam.
8. **`semTextoDoServidor` na porta:** os quatro métodos de trava e de leitura passam por ele, como hoje em `ConexaoSqlDoApp`; a transação passa só os códigos `sql.`. Motivo: o `mensagemDoGrupo` dá "falha interna da cópia" a todo prefixo que não conhece, e a mensagem própria do corpo (NL-3.5 e NL-3.7) se perderia. Os quatro códigos da porta nascem na própria porta, fora do adaptador, com mensagem própria.
9. **Integração:** o slot da porta mede só um limite de baixo, 4000 ms contra os 5 s do `GET_LOCK`, e não é medida de massa (L-43): é o comportamento "espera" do nome do slot. Os slots de reentrância e de commit do DDL nascem vermelhos porque a posse entra no primeiro texto composto; sem ela, repetiriam o `travasTomadasEsperadasESoltas` de hoje e nasceriam verdes. As 4 esperas de 5 s do 5a e as 2 do 5b somam perto de 30 s por par (a conta de 25 s anterior não contava o slot novo).
10. **`RESOURCE_LOCK notalivre_restauro` nos slots novos, com o banco próprio `notalivre_teste_travas`.** Motivo: a regra 5.1 do plano, e os slots dividem o banco e a trava dele, que dois slots ao mesmo tempo disputariam.

**Revisão do CISO (01/12/2026).** Narciso (CISO) revisou esta ordem e aprovou com ressalvas. O main aceitou as cinco, e o texto acima já as incorpora:
- **R1:** slot novo `travaDaMigracaoEmCursoVistaPorOutraSessao` (item 4.2). A sessão A toma a trava da migração em curso, B lê o uso, B tenta tomar, A solta e B lê de novo; esperado `ok sim migracao.trava_ocupada ok nao`. Com 64 caracteres, o slot mede o limite de nome no MariaDB. Os slots passam a 69 no 5a e a 70 no 5b.
- **R2:** no 6a, `travar` e `destravar` de `ConexaoSqlDoApp` (`src/mid/persistencia/operacoes_copia_banco.cpp:82-112`) trocam o `if` por `switch` sem `default`, antes de existir valor novo no enum `Trava` (plano, seção 11, item (p)).
- **R3:** quem recebe `escrita.trava_nao_solta` não repete o corpo e fecha a conexão (item 3.1).
- **R4 (decisão do CISO):** a porta chama `migracaoEmCurso()` logo depois de tomar a base; se der verdadeiro, solta a base e devolve `migracao.em_curso` (item 3.2, passo 2). O `uso:ler` entra nos diários C e R do item 5.2; a linha do D8 fica como está.
- **R5:** teste-guarda estrutural de `INSERT`, `UPDATE`, `DELETE` e `REPLACE` em `Consulta::de`, só nos arquivos listados, porque a porta `comEscritaNoBanco` hoje é só convenção (plano, seção 11, item (s)).
- **Ordem das travas:** base, `nl_migrando_`, `nl_restauro`; soltar na ordem inversa (item 2.4).

O plano foi alinhado a estas decisões: a linha 5 do plano sai de `operacoes_copia_banco.cpp`, e a DA-3.1d.3 passa a 52 dígitos. As decisões 2 e 6 acima ficam como foram ditas; a conta de slots e de esperas acima já usa 69 e 70.

Pendências 1 a 3, decididas pelo CTO em 01/12/2026, antes do R5b (regime "clevel decide", L-15, para ratificação). Nenhuma muda a metade 5a.
1. **`migracaoEmCurso()` falha depois de tomar a base (passo 2 do item 3.2): a porta solta a base e devolve o erro da consulta como veio**, sem ler as migrações nem abrir transação. Motivo: fail-closed (sem saber se há migração, não se grava) e "a trava tomada sai em todo caminho" (item 10). O código é o da consulta, e não `migracao.em_curso`: inventar que há migração esconderia a falha real, e é a mesma regra do `recusaDaTrava`, em que o erro do uso também sai como veio.
2. **A soltura que falha nesses dois ramos (uso verdadeiro ou consulta com erro) não vira `escrita.trava_nao_solta`: prevalece o erro primário** (`migracao.em_curso` ou o da consulta), pela mesma regra do passo 5 do item 3.2. Motivo: a mensagem de `escrita.trava_nao_solta` afirma que a gravação foi feita, o que aqui seria falso, e quem a recebe deixa de repetir uma gravação que não houve. A trava presa só bloqueia os outros escritores (falha para o lado fechado) e sai quando a conexão fecha.
3. **Quatro linhas novas no item 5.2, todas com o diário que termina em `trava:soltar`:** em `escritaDuranteMigracaoRecusada`, `mesma_conexao_migra` (trava `tomada`, uso `sim`, `migracao.em_curso`) e `uso_falha_com_trava` (trava `tomada`, uso `falha`, `teste.falha.uso`); em `escritaSoltaATravaEmTodoCaminho`, `em_curso_soltar_falha` (`migracao.em_curso`) e `uso_falha_soltar_falha` (`teste.falha.uso`), que provam a decisão 2. O diário `trava:tomar uso:ler trava:soltar` prova que a base sai e que nem as migrações nem o corpo rodam. A unidade vai de 18 para 22 linhas; o piso do G5b, de +24 para +28 (item 7). As linhas do D8 e do D9 e as linhas que os matam não mudam (item 8).
4. **O slot `travaDaMigracaoEmCursoVistaPorOutraSessao` toma a `nl_migrando_` sem a base, e isso está certo.** A ordem do item 2.4 é contrato de quem chama (o 6a), não regra imposta pelas primitivas da Foundation, que fazem um `GET_LOCK` só (item 2.2). Motivo: o slot mede o primitivo e o limite de 64 caracteres no MariaDB; impor a base na primitiva mudaria a 5a em curso sem ganho de segurança, porque o escritor sempre toma a base e depois consulta o uso, e assim recusa a escrita com ou sem a base do migrador. O slot fica como está.

Nenhuma delas reabre uma decisão do líder (P1 a P8). Nada desta ordem vai à fila do líder: não há lei, permissão, gasto nem GPU em jogo.

## 13. O que devolve

Relatório em até 6 linhas, por metade:
- as duas pastas e os dois logs;
- os slots e as linhas, vermelhos no R e verdes no G;
- a conta dos pisos, com o script;
- a saída da conferência das âncoras (só no G);
- os objetos do link de host;
- os desvios.

O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo5.md`, com uma seção de desvios por metade.
