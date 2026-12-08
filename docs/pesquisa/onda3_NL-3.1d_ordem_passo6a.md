<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 6a da NL-3.1d, travas endurecidas, gêmeas e orquestração até a C1

Caetano (CTO), 01/12/2026, 11:56 UTC (08:56 do líder). Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, topo `0ec7895` (G5c), CI do G5c rodando. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (linha 6a da tabela da seção 6; seção 11, itens n a v). Modelo de forma: as ordens do passo 5 e do passo 5c. Decisões da noite ratificadas pelo líder hoje, perto das 08:00 ("Ratificar todas"; registro em `~/.local/share/notalivre/registros-onda3/NL-3.1d/decisoes-noite-2026-12-01.txt`, lido).

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte, instância nova a cada parte. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) em todas as partes; `qa-engineer` no 6a3 e no 6a4 (linha 6a do plano); `tech-lead` no 6a1 e no 6a2 (travas). Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md, AUDITORIAS.md).

**O passo sai em quatro partes, em série, cada uma com R e G próprios** (decisão 1 da seção 12):

| Parte | Camada | Assunto |
|---|---|---|
| 6a1 | Foundation | as três solturas recusam 0 e nulo (NL-I.440); o valor de 256 bytes que a linha seguinte sobrescreve (achado desta ordem, seção 2.2) |
| 6a2 | Mid | `switch` sem `default` e o valor `Trava::MigracaoEmCurso` (NL-I.438); as quatro gêmeas da trava tomada à mão (NL-I.442, L-17); a recolha do resto no segundo nome (NL-I.437); o texto do `migracao.trava_falhou`; a frase do estado desconhecido (R1 do CISO no 5c); a falsa comum dos testes |
| 6a3 | Mid | `migrarBanco`, passos 1 a 5 da seção 1 do plano: confirmação, nome, travas, estado de antes, catálogo da versão k |
| 6a4 | Mid | passos 6 a 8: cópia com o catálogo de k e o anterior conhecido, prova, C1 ao vivo |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e verde. O 6a1 espera o G5c verde.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita.

---

## 0. Leia antes, e pare se a ordem divergir do código

**No plano, leia inteiras:** seção 1 (passos 1 a 8 e o parágrafo final), seção 2 (pontos P1 a P5), 4.1 (as linhas de escrita durante a migração, de trava perdida e de dado pessoal no log), 4.2 (C1 e C2), 4.3 (D1 e D2), 5.1, 5.4, a linha 6a da seção 6 e o parágrafo "Ordem de serviço de cada executor", seção 7 (DA-3.1d.1 a .7, .10, .11, .12, .16 e .19), seção 11 (n, p, q, t, u, v).

**Nas ordens:** `onda3_NL-3.1d_ordem_passo5.md`, seções 7 a 10 (pisos por script, âncoras, compilação pela trava, proibições) e 12; `onda3_NL-3.1d_ordem_transacao.md`, seções 2, 4 e 5.

**No código, por parte:**
- 6a1: `src/foundation/sql/trava_da_base.cpp` e `privado/nl/foundation/sql/trava_da_base.h`; `trava_migracao.h` e `.cpp`; `copia_restauracao_banco.cpp:123-155`; `copia_geracao_banco.cpp:505-535`; `include/nl/foundation/sql/copia_banco.h:71-85`; `leitura.cpp` inteiro e `privado/nl/foundation/sql/leitura.h:19`; `tests/unit/foundation/sql/tst_migracao_trava.cpp`; `tests/integracao/banco/tst_travas_banco.cpp` e `tst_executor_banco.cpp`.
- 6a2: `src/mid/persistencia/copia_seguranca.cpp` inteiro; `restauracao.h`; `banco_temporario.h` e `.cpp:180-252`; `operacoes_copia_banco.cpp:46-116`; `operacoes_copia_temporario.cpp:35-67`; `src/mid/include/nl/mid/persistencia/copia_seguranca.h` e `escrita_no_banco.h`; `tests/unit/mid/persistencia/tst_prova_restauracao.cpp:300-980` (a falsa) e os slots que comparam diário; `tst_adaptadores_copia.cpp:140-170`; `tools/mutacao/mutante_copia.sh:75-140`.
- 6a3 e 6a4: `estado_migracao.h` e `.cpp`; `lugar_da_troca.cpp`; `retencao.h`; `catalogo_copia_produto.h` e `.cpp`; `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h` (inteiro); `escrita_no_banco.h` e `.cpp` (molde de frente, fábrica e guarda).

**Lição (a) dos passos 1 a 5.** Se algo desta ordem contradiz o plano ou o código (nome, assinatura, número de linha, arquivo), **pare antes de escrever** e devolva a divergência ao main, com arquivo e linha. As divergências já declaradas na seção 12 não são motivo de parada: são decisões do CTO, com o motivo.

**Leis que disparam:** NF-02 (Foundation em `src/foundation/sql`; Mid em `src/mid/persistencia` e no cabeçalho público do Mid; nenhum diretório novo; nenhum `#include` do Mid na Foundation; cabeçalho público do Mid não inclui cabeçalho privado), NF-03 (português sem acento nos identificadores, `std::expected`), NF-04, NF-07, NF-09, NF-10 (SPDX nos arquivos novos), NF-17 (a recolha do 6a2 apaga a cópia de dado do usuário deixada no servidor; não há instalação com dado real, então o rito da L-70 não roda, plano 3.1), NF-18 (texto fixo, sem nome, caminho ou valor; sem travessão nem meia-risca), NF-22 (esta ordem é da NL-3.1d; a NL-3.8 segue depois), NF-25 (pesquisa na seção 2), NF-32 (uma função, um assunto; arquivo por assunto), NF-33 (teste nasce vermelho), NF-34 (c) (todo SQL literal, valor só por parâmetro). L-17, L-35, L-36, L-45.

**Não disparam, conferidas:** NF-05 (nada a baixar); NF-06, NF-29, NF-30 (nenhum certificado, senha ou segredo); NF-12 (nenhum mutante novo aqui; os D1 e D2 são do 12b, e o 6a4 só registra as linhas deles).

---

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

- **RELEASE_LOCK, MySQL 8.4**, "Locking Functions" (https://dev.mysql.com/doc/refman/8.4/en/locking-functions.html), lida em 01/12/2026, verbatim: "Returns `1` if the lock was released, `0` if the lock was not established by this thread (in which case the lock is not released), and `NULL` if the named lock did not exist. The lock does not exist if it was never obtained by a call to `GET_LOCK()` or if it has previously been released."
- **RELEASE_LOCK, MariaDB** (https://mariadb.com/docs/server/reference/sql-functions/secondary-functions/miscellaneous-functions/release_lock), lida em 01/12/2026, verbatim: "Returns `1` if the lock was released, `0` if the lock was not established by this connection (in which case the lock is not released), and `NULL` if the named lock did not exist." FATO pela documentação: as duas famílias dão o mesmo contrato; NÃO MEDIDO nos 16 pares até o slot do 6a1.
- **Vida útil de `MYSQL_RES` em `Linhas` (ressalva c da revisão do G5c), FATO por leitura:** `Linhas` é `QList<QList<Valor>>` com valores próprios (`parametro.h:40-41`); `lerLinhas` libera o `MYSQL_RES` dos metadados nos cinco caminhos de volta (`leitura.cpp:63`, `:92`, `:104`, `:128`, `:142`); nenhum `Valor` aponta para memória do conector. **Sem achado de vida útil.** Resíduo: uma exceção (`bad_alloc`) entre `leitura.cpp:54` e `:142` vaza os metadados (memória, não estado da sessão; o `MYSQL_STMT` sai pelo destrutor do `Preparado`). Destino: INBOX, Onda 9A (seção 11).
- **Achado na mesma leitura, FATO por leitura do Qt do host:** `QByteArray::left(n) const &` devolve `*this` quando `n >= size()` (`/usr/include/qt6/QtCore/qbytearray.h:181-184`), uma cópia rasa, que divide o bloco. Em `leitura.cpp:114`, `bytes[i] = buffers[i].left(lido)` com `lido == 256` (`kBufferInicialLeitura`, `leitura.h:19`) divide o bloco de `buffers[i]`, e o `mysql_stmt_fetch` da linha seguinte escreve nesse bloco pelo ponteiro ligado em `:84`. **Um valor de texto ou bytes de exatamente 256 bytes muda depois de lido, para o valor da linha seguinte.** A cópia, a prova e a C1 leem pelos dois lados com a mesma função: a divergência pode sumir dos dois lados ao mesmo tempo, e a cópia em arquivo sair errada com a prova aprovando. INFERÊNCIA quanto ao efeito no servidor real (o slot do 6a1 mede); NÃO LIDO o cabeçalho do Qt 6.12 do CI (a regra `n >= size()` vem do Qt 6.0, INFERÊNCIA). Entra no 6a1 (decisão 3).
- **`DATETIME` não se lê como data:** `ehData` só aceita `MYSQL_TYPE_DATE` e `MYSQL_TYPE_NEWDATE` (`leitura.cpp:28-30`); um `DATETIME` cai no caminho de bytes com o `MYSQL_TIME` binário. Por isso o instante da troca e o "agora" do servidor saem como inteiro, por `TO_SECONDS(x) - 62167219200` (62167219200 é `TO_SECONDS` de 1970-01-01, 719528 dias de 86400 s). O literal de SQL não aceita aspas (`consulta.h:24`, `textoSqlComAspas`), então nenhuma data entra escrita no SQL. `TO_SECONDS` sobre `DATETIME` e `UTC_TIMESTAMP()` não dependem do fuso, e a sessão do app já fixa `time_zone='+00:00'` na conexão (`opcoes_sessao.cpp:25`). `UNIX_TIMESTAMP(coluna)` e `FROM_UNIXTIME` foram recusados: dependem do fuso da sessão (decisão 9).
- **Texto do `migracao.trava_falhou` no Mid:** `mensagemDoGrupo` dá "a trava da migração não foi dada" a todo `migracao.trava_` (`operacoes_copia_temporario.cpp:49-50`). Para a soltura que falha, o texto é falso (NF-18). Decisão 5.
- **Falsa de hoje não é reentrante:** `FalsaOperacoes::travar` recusa a segunda tomada da mesma trava (`tst_prova_restauracao.cpp:452-453`); o servidor real dá a mesma trava de novo à mesma sessão, por contador (plano 0.3). O fluxo da migração toma a base e depois chama `gerarCopia` e `restaurar`, que tomam de novo. Decisão 6.

---

## 2. Parte 6a1 (Foundation): solturas e leitura

### 2.1 Arquivos

**Pode tocar (e só estes):**
- `src/foundation/sql/privado/nl/foundation/sql/trava_migracao.h` e `src/foundation/sql/trava_migracao.cpp`: uma função pura nova, `respostaDaSoltura`, e o comentário de topo.
- `src/foundation/sql/trava_da_base.cpp` e `privado/nl/foundation/sql/trava_da_base.h`: as duas solturas e os comentários delas.
- `src/foundation/sql/copia_restauracao_banco.cpp`: só `soltarTravaNomeada` e o comentário dela.
- `src/foundation/sql/include/nl/foundation/sql/copia_banco.h`: só o comentário do bloco "Travas" (linhas 71-73: a frase "Do RELEASE_LOCK, só o erro de SQL vira falha" sai).
- `src/foundation/sql/leitura.cpp`: **só a linha 114** (autorização desta ordem; o plano proíbe o arquivo, decisão 3).
- `tests/unit/foundation/sql/tst_migracao_trava.cpp`: 1 slot novo.
- `tests/integracao/banco/tst_travas_banco.cpp` e o `foreach` dele em `tests/integracao/banco/CMakeLists.txt`: 1 slot.
- `tests/integracao/banco/tst_executor_banco.cpp` e o `foreach` dele: 1 slot.
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 73`, que viram `slots: 75`, no R.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt`.
- No G6a1 (ressalva 3 do CISO; decisão do líder, P-6a.1, "Corrigir no 6a1 e registrar"): `AUDITORIAS.md`, uma linha no aceite da cópia da NL-3.1c registrando que a prova da cópia tinha o defeito dos 256 bytes e que o G6a1 o corrigiu, com o SHA e o run do CI; e, no `TODO.md`, só a linha da NL-3.1c, com a mesma nota, **sem mudar o `Status`**.

### 2.2 Contrato

- **S1.** `respostaDaSoltura(const Linhas&)`: uma linha com uma coluna inteira 1 é sucesso. Inteiro 0, nulo e qualquer outra forma (sem linha, duas colunas, texto, outro inteiro) devolvem `migracao.trava_falhou` com o texto fixo "o servidor não soltou a trava". Função pura, no molde de `respostaDaTrava`.
- **S2.** `soltarTravaDaBase`, `soltarTravaDaMigracaoEmCurso` e `soltarTravaNomeada` passam a devolver `respostaDaSoltura(*linhas)`. O erro de SQL sai como hoje, primeiro. **As três juntas** (L-17).
- **S3.** As duas solturas da base passam a `SELECT IF(DATABASE() IS NULL, NULL, RELEASE_LOCK(CONCAT(?, LEFT(SHA2(DATABASE(), 256), N))))`, com N 56 e 52, no molde das posses do `72d7e3e`: sem banco na conexão, o nulo vira `migracao.trava_falhou` nas duas famílias, em vez de erro de SQL numa e nulo na outra.
- **S4.** `TravaDaBase` (o RAII do migrador, `trava_da_base.h:33-57`) não muda no 6a1: o destrutor ignora o retorno, e só solta o que tomou. Por isso o migrador (`migracao_aplicacao.cpp:116`) ainda descarta o 0 e o nulo do RELEASE_LOCK (ressalva 4 do CISO). **Dono: o passo 8c** (já mexe na Foundation do migrador e da cópia): a soltura do migrador passa a ser explícita no fim do caminho, com o resultado conferido pela regra S1, e o destrutor fica só para a exceção. Registrado na seção 11 desta ordem e no plano, seção 11, item (w).
- **S5.** Os comentários que dizem "só o erro de SQL conta" (`trava_da_base.h:20` e `:27`, `copia_restauracao_banco.cpp:133`, `copia_banco.h:73`) passam a descrever S1 e S2.
- **S7, a porta, FATO por leitura:** a metade da NL-I.440 na porta já vale sem mudança: `comEscritaNoBanco` converte **qualquer** erro da soltura depois do corpo gravado em `escrita.trava_nao_solta` e mantém o erro primário quando houver (`escrita_no_banco.cpp:143-149`), provado pelas linhas `soltar_falha_depois_da_gravacao` e `soltar_falha_depois_do_erro` (`tst_escrita_no_banco.cpp:252-253`). Com S2, o `migracao.trava_falhou` do servidor chega a esse ramo pelo adaptador (`escrita_no_banco_sql.cpp:34-41`). Nada muda na porta.
- **S8, testes de hoje, FATO por leitura:** toda soltura dos testes de integração de hoje solta trava que a própria sessão segura (`tst_travas_banco.cpp:232-391`, `tst_copia_sql_banco.cpp:473-486`, `tst_copia_banco.cpp:685` e `:1211`, em que a outra sessão solta a trava que ela mesma tomou): S2 não quebra slot de hoje.
- **S6.** `leitura.cpp:114`: o valor sai em cópia funda, com o comprimento `lido`, e nunca dividindo o bloco do buffer ligado (por exemplo `QByteArray(buffers[i].constData(), static_cast<qsizetype>(lido))`). Nenhuma outra linha do arquivo muda. **Gêmeas (L-17):** o executor procura `.left(`, `.first(`, `.sliced(` e `.mid(` sobre buffer ligado ao conector em `src/foundation/sql` e lista o que achou, sem corrigir fora da linha 114; achado novo volta ao CTO.

### 2.3 Testes

**Unidade, `tst_migracao_trava`** (entrada única de CTest, já existe). Slot `respostaDaSolturaPorForma`, 7 linhas, cada uma com a forma das `Linhas` e o texto esperado (`ok` ou o código):

| Linha | Entrada | Esperado |
|---|---|---|
| `um` | uma linha, inteiro 1 | `ok` |
| `zero` | uma linha, inteiro 0 | `migracao.trava_falhou` |
| `nulo` | uma linha, nulo | `migracao.trava_falhou` |
| `sem_linha` | nenhuma linha | `migracao.trava_falhou` |
| `duas_colunas` | uma linha, 1 e 1 | `migracao.trava_falhou` |
| `texto` | uma linha, bytes "1" | `migracao.trava_falhou` |
| `dois` | uma linha, inteiro 2 | `migracao.trava_falhou` |

A primeira `QCOMPARE` é o código; a segunda, a mensagem fixa, nas linhas de erro.

**Integração, `tst_travas_banco`, slot `solturaQueASessaoNaoSeguraRecusada`** (rótulo `banco`, 16 pares, `RESOURCE_LOCK notalivre_restauro`, banco `notalivre_teste_travas`, molde dos slots do 5a). Texto composto, nesta ordem: (1 a 3) A toma a base, a `nl_migrando_` e a nomeada de teste; (4 a 6) B solta as três; (7 a 9) A solta as três; (10 a 12) A solta as três de novo; (13) uma conexão sem banco solta a base; (14) a mesma conexão sem banco solta a `nl_migrando_` (ressalva 2 do CISO). Esperado: `ok ok ok migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou ok ok ok migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou`. Depois da primeira `QCOMPARE`, `QVERIFY` de que a posse da base é de A entre (4) e (7) (B não soltou a de A). Vermelho hoje pela primeira `QCOMPARE`: as solturas de B e as repetidas dão `ok`.

**Integração, `tst_executor_banco`, slot `valorDoTamanhoDoBufferNaoMudaComALinhaSeguinte`.** Tabela temporária `nl_buf (id INT PRIMARY KEY, v VARBINARY(300) NOT NULL)`, cinco linhas (ressalva 1 do CISO): id 1 com 255 bytes `A`, id 2 com 256 bytes `B`, id 3 com 257 bytes `C`, id 4 com 256 bytes `D`, id 5 com 10 bytes `E`; `consultar("SELECT v FROM nl_buf ORDER BY id")`. Primeira `QCOMPARE`: o texto composto dos cinco valores como `<letra><tamanho>` (esperado `A255 B256 C257 D256 E10`, com a letra lida do primeiro e do último byte e a conferência de que todos os bytes são a mesma letra). Vermelho esperado hoje (INFERÊNCIA pela seção 1; se nascer verde, liste-o: a prova de vermelho vai ao líder, como o item u do plano).

### 2.4 R6a1 e G6a1

- **R6a1:** os testes completos; `respostaDaSoltura` como esboço que devolve `migracao.nao_implementado` com o texto "não implementado"; as três solturas **ainda sem** chamá-la (o vermelho da integração vem do comportamento de hoje); `leitura.cpp` sem mudança; os blocos de CMake; `slots: 75`. Esperado no CI: as 7 linhas da unidade vermelhas pela primeira `QCOMPARE`; os 2 slots novos vermelhos nos 16 pares; o portão de funções vermelho; o `mutante_copia` em PARADA pela base vermelha.
- **G6a1:** S1 a S6; tudo verde; os 19 pares da cópia mortos (o filtro do CI casa `copia_banco.h`).

---

## 3. Parte 6a2 (Mid): travas, gêmeas, recolha e texto

### 3.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/copia_seguranca.h`: só o enum `Trava` (valor novo `MigracaoEmCurso`, por último) e o comentário dele.
- `src/mid/persistencia/operacoes_copia_banco.cpp`: só `travar` e `destravar` de `ConexaoSqlDoApp`.
- `src/mid/persistencia/copia_seguranca.cpp`: `Restauracao::executar`, `Restauracao::passos` (só a chamada da recolha, T4), `gerarCopia`, `restaurar`, `comBancoDeTrabalho`, e um átomo novo de guarda, se o executor o separar (NF-32).
- `src/mid/persistencia/trava_segura.h` (novo, privado do Mid), se o executor separar a guarda: a guarda de trava sobre `ConexaoDoBancoReal`.
- `src/mid/persistencia/banco_temporario.h` e `.cpp`: só o átomo novo `recolherOutroNome` (T4); `prepararTemporario` e `decidirResto` não mudam.
- `src/mid/persistencia/operacoes_copia_temporario.cpp`: só `mensagemDoGrupo`, o ramo de `migracao.trava_`.
- `src/mid/include/nl/mid/persistencia/escrita_no_banco.h`: só o comentário de `comEscritaNoBanco` (R1 do CISO no 5c).
- `tests/unit/mid/persistencia/falsa_copia.h` (novo): a falsa das seis frentes, **movida verbatim** de `tst_prova_restauracao.cpp`, com as três mudanças da decisão 6.
- `tests/unit/mid/persistencia/tst_prova_restauracao.cpp`: a falsa sai para o cabeçalho; 2 slots novos; nenhum slot de hoje muda.
- `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp`: só o texto esperado do `migracao.trava_falhou` em `semTextoDoServidorEmTodoCodigoDoBanco`.
- `tests/unit/mid/persistencia/CMakeLists.txt`: os 2 nomes no `foreach` da prova.
- `tests/integracao/banco/tst_travas_banco.cpp` e o `foreach` dele: 1 slot.
- `tools/mutacao/mutante_copia.sh`: só os pares `SEM_DESCARTE_NA_FALHA` (índices 9 e 17) e qualquer âncora de `copia_seguranca.cpp` ou `banco_temporario.cpp` que deixar de aparecer exatamente 1 vez.
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 75`, que viram `slots: 76`, no R.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 3.2 Contrato

- **T1, `switch` sem `default` (NL-I.438, R2 do CISO).** `travar` e `destravar` de `ConexaoSqlDoApp` escolhem por `switch (trava)` sem `default`, um `case` por valor, cada um com `return`. Depois do `switch`, `return std::unexpected(...)` com `migracao.trava_falhou` (valor fora do enum, por conversão: fail-closed). Com `-Wall -Werror`, um valor novo sem `case` não compila. **O `switch` entra no mesmo commit que o valor novo**, e isso cumpre o R2: o propósito é que nenhum valor novo caia calado no `else` da `nl_restauro`, e no commit em que o valor existe o `switch` já existe (decisão 4).
- **T2, `Trava::MigracaoEmCurso`.** `travar` chama `tomarTravaDaMigracaoEmCurso`, `destravar` chama `soltarTravaDaMigracaoEmCurso`, os dois por `semTextoDoServidor`. A ordem das travas (plano 11 q) é contrato de quem chama, o 6a3.
- **T3, gêmeas da trava tomada à mão (NL-I.442, L-17): exceção segue o mesmo caminho de limpeza do erro.** Nos quatro pontos abaixo, uma exceção que atravessa o trecho faz a mesma limpeza que o erro faria hoje, na mesma ordem, e **repropaga a mesma exceção** (`throw;`). A forma é obrigatória (ressalva 7 do CISO): `catch (...)` com a limpeza e `throw;` no fim; guarda RAII sozinha não cumpre. Exceção secundária na limpeza é engolida num `try` aninhado, só ela, e a soltura da trava roda no seu próprio `try`, mesmo quando o descarte lançou; a primária nunca é engolida nem trocada por `std::expected`. No caminho de erro e no de sucesso, **o diário de hoje não muda** (nenhum slot de hoje muda).
  - `gerarCopia` (575-587): a base sai.
  - `restaurar` (612-617): a base sai, depois da limpeza da restauração.
  - `Restauracao::executar` (345-355): **não é trava de escopo.** No sucesso, a `nl_restauro` fica tomada e passa ao `BancoDeTrabalho` (quem a solta é `descartarNosso`, no fim de `comBancoDeTrabalho`). Só na falha e na exceção a limpeza roda: com o temporário nosso, `descartarNosso`; sem ele, só a soltura da `nl_restauro`. Uma guarda, se usada, é desarmada no sucesso; soltar duas vezes é proibido (com o 6a1, a segunda soltura daria `migracao.trava_falhou`).
  - `comBancoDeTrabalho` (642-643), **a quarta gêmea, fora da lista da NL-I.442:** o corpo que lança hoje pula o `descartar`, deixa a `nl_restauro` presa e a cópia do dado do usuário no banco de trabalho. A partir do 6a3 esse corpo é a migração. Com a exceção, `descartar` roda (DROP por tabela, marca por último, e a soltura), e a exceção primária sai. Isto não fere a DA-3.1c.41, que proíbe entrada e saída no **destrutor** do `BancoDeTrabalho`: a limpeza roda no `catch` do escopo, e o destrutor segue sem entrada e saída (decisão 2).
- **T4, recolha do resto no segundo nome (NL-I.437, plano 11 n).** Em `Restauracao::passos()`, logo depois de `temporarioNosso_` receber o `criado` do preparo, e só quando o nome escolhido foi o primeiro, um átomo novo de `banco_temporario.cpp`, `recolherOutroNome`, lê o segundo nome e o decide pela mesma `decidirResto`. Por decisão: `ApagarTabelas` apaga pelo `apagarTabelasConferido` com o alvo do segundo (DROP por tabela, marca por último, conferência de vazio); `CriarNovo` (não existe), `ReaproveitarVazio` e `Recusar` (resto alheio) não fazem DDL nenhum e seguem. Erro da leitura ou da recolha sai como veio (`copia.descarte_incompleto` da recolha), fail-closed: a cópia do dado do usuário não fica no servidor calada; e, por rodar depois da marcação, o caminho de erro de hoje descarta o primeiro quando ele foi criado agora. Quando o segundo foi o escolhido (primeiro preso), o primeiro não é lido. Roda sob a `nl_restauro`, que `Restauracao::executar` já segura (A-1). Vale também para a prova da NL-3.1c (decisão 7). **No 6b** (ressalva 8 do CISO), `recolherOutroNome` passa a decidir o resto do segundo nome pela união das tabelas de todas as versões do produto, a mesma da seção 11.
- **T5, texto (NF-18).** `mensagemDoGrupo`: `migracao.trava_ocupada` fica "a trava da migração não foi dada"; `migracao.trava_falhou` passa a "a trava da migração falhou no servidor", verdade para tomar, soltar, posse e uso.
- **T6, frase do estado desconhecido (R1 do CISO no 5c).** No comentário de `comEscritaNoBanco`: "`sql.conexao_perdida` vindo da transação é estado desconhecido: o commit pode ter sido gravado ou não. Quem recebe confere no banco antes de repetir o corpo." Sem código novo.

### 3.3 Testes

**A falsa comum (decisão 6).** `falsa_copia.h` recebe, verbatim, as classes falsas, os tipos e os auxiliares de `tst_prova_restauracao.cpp` (de perto da linha 300 até antes de `class TstProvaRestauracao`), com só três mudanças: (1) `travas` vira contador por trava (`std::map<mid::Trava, int>`, a entrada sai quando chega a 0), e a tomada de uma trava já tomada **pela mesma falsa** soma 1, como o servidor; o diário continua `trava:<nome>:travar` e `trava:<nome>:destravar`; soltar trava que a falsa não segura registra `trava:<nome>:destravar:sem_posse` e devolve `migracao.trava_falhou`; (2) `nomeDaTrava` ganha o `case` de `MigracaoEmCurso` (`migrando`); (3) uma lista `lancar` de pontos, no molde de `falhas`, que lança `std::runtime_error("lançou de propósito")` no ponto. As asserções de hoje com `travas.empty()` seguem valendo. **Nenhum slot de hoje muda e todos seguem verdes no R e no G**: é a prova de que a mudança foi verbatim.

**Unidade, `tst_prova_restauracao`**, 2 slots novos, cada um entrada nova de CTest:
- `excecaoLimpaComoOErro`, 7 linhas. **A primeira asserção de cada linha é o diário** (ressalva 5 do CISO): o diário de travas e de DDL termina como na tabela, com cada trava solta na ordem inversa da tomada. Depois: sai a mesma exceção (tipo e `what()`) e `travas` vazio.

| Linha | Onde lança | Diário esperado no fim (só travas e DDL do temporário) |
|---|---|---|
| `geracao_lanca` | `lerPaginaOrigem` da primeira tabela | `trava:base:travar` ... `trava:base:destravar` |
| `restauracao_lanca` | `inserirPagina` | ... os DROP do temporário, `trava:restauro:destravar`, `trava:base:destravar` (o temporário era nosso: mesmo descarte do erro) |
| `escopo_lanca` | o corpo de `comBancoDeTrabalho` | ... `trava:base:destravar` (da restauração), os DROP do temporário, `trava:restauro:destravar` |
| `escopo_lanca_descarte_lanca` | o corpo e o primeiro DROP do descarte | sai a exceção **do corpo**; depois do DROP que lançou, `trava:restauro:destravar` (a soltura roda no seu próprio `try`, mesmo com o descarte lançando) |
| `executar_lanca_antes_de_ser_nosso` | dentro de `executar`, antes de `temporarioNosso_` (o caminho de `copia_seguranca.cpp:354-355`) | só `trava:restauro:destravar` e depois `trava:base:destravar`; **nenhum DROP** |
| `descarte_de_restaurar_lanca` | `executar` aprova, a soltura da base falha e o `descartarNosso` de `copia_seguranca.cpp:622` lança | sai a exceção do descarte; `trava:restauro:destravar` no seu próprio `try` |
| `descartar_lanca_com_corpo_ok` | o corpo de `comBancoDeTrabalho` aprova e o `descartar` de `copia_seguranca.cpp:643` lança | sai a exceção do descarte; `trava:restauro:destravar` no seu próprio `try`; nenhuma trava presa |
- `restoNoSegundoNomeRecolhido`, 5 linhas. Cada linha confere o código e o diário do segundo nome (`temp2:ler` e `ddl:DROP TABLE notalivre_restauro2.`).

| Linha | Segundo nome | Esperado |
|---|---|---|
| `resto_nosso_recolhido` | marca e só tabelas da cópia | `<ok>`; DROP de cada tabela e da marca por último; depois a prova segue no primeiro |
| `resto_alheio_intacto` | tabela fora da cópia | `<ok>`; `temp2:ler` presente (primeira asserção); nenhum DDL no segundo |
| `segundo_ausente` | não existe | `<ok>`; `temp2:ler` presente (primeira asserção); nenhum DDL no segundo |
| `segundo_vazio` | existe, vazio | `<ok>`; `temp2:ler` presente (primeira asserção); nenhum DDL no segundo |
| `recolha_falha` | marca e tabelas; o DROP falha | `copia.descarte_incompleto`; o primeiro, criado agora, é descartado e as travas saem: o caminho de erro de hoje, porque a recolha roda em `passos()` **depois** de `temporarioNosso_` ser marcado (T4) |

**Unidade, `tst_adaptadores_copia`:** o texto esperado do `migracao.trava_falhou` muda no R (vermelho pela asserção do texto), sem linha nova.

**Integração, `tst_travas_banco`, slot `travaDaMigracaoPelaConexaoDaCopia`.** A conexão da cópia é a de `OperacoesReaisDaCopia::geracao().conexao`, montada no molde de `opsSobre` de `tst_copia_banco.cpp:299-307`, sobre a sessão A. Texto composto: A toma a base pela conexão da cópia; A toma `MigracaoEmCurso` pela conexão da cópia; B lê `migracaoEmCurso`; A solta `MigracaoEmCurso`; B lê de novo; A solta `MigracaoEmCurso` de novo; A solta a base. Esperado: `ok ok sim ok nao migracao.trava_falhou ok`. Vermelho no R pela primeira `QCOMPARE` (o `case` novo do R devolve `migracao.nao_implementado`).

### 3.4 R6a2 e G6a2

- **R6a2:** antes de escrever, o executor lista por `grep` os slots de hoje da prova cujas asserções leem o fim do diário, o tamanho dele, posições fixas (`diario.at(`) ou eventos com prefixo `temp` (que casaria com `temp2:ler`), e cola a lista no detalhe: a recolha do G6a2 põe `temp2:ler` no diário de toda restauração que escolhe o primeiro nome. Se algum desses slots for quebrar no G, pare e devolva ao CTO (G não muda teste). Depois: a falsa movida, com as três mudanças; os 2 slots de unidade e o de integração; o texto novo esperado no `tst_adaptadores_copia`; o valor `MigracaoEmCurso` no enum; o `switch` de T1 com os `case` de hoje iguais e o `case MigracaoEmCurso` devolvendo `migracao.nao_implementado`; `copia_seguranca.cpp`, `banco_temporario.cpp` e `mensagemDoGrupo` sem mudança; `slots: 76`. Esperado no CI: as 9 linhas novas da prova vermelhas pela primeira asserção (as de exceção terminam o slot com a exceção não pega ou com o diário errado: o executor escreve o slot para a exceção ser pega por `QVERIFY_THROWS_EXCEPTION` ou por `try` no teste, e a asserção do diário falhar); o slot do texto vermelho; o de integração vermelho nos 16 pares; **os 28 slots de hoje da prova verdes**; os portões de contagem vermelhos; `mutante_copia` em PARADA.
- **Conferência dos esboços do R6a2:** no relatório do R6a2, o executor cita arquivo:linha de cada esboço (os dois `case MigracaoEmCurso`, em `travar` e em `destravar` de `ConexaoSqlDoApp`, que devolvem `migracao.nao_implementado`); antes do push do R6a2, o main confere esses corpos no blob commitado (spot-check da NF-09). Corpo de contrato no R6a2 volta ao executor antes do push.
- **G6a2:** T1 a T6; tudo verde; as âncoras do `mutante_copia.sh` conferidas por script (cada `ANTIGOS[i]` exatamente 1 vez no arquivo do par); onde a linha de `descartarNosso` em `Restauracao::executar` mudar, os pares 9 e 17 ganham ANTIGO e NOVO novos, de uma linha cada, e o NOVO segue sendo "sem descarte na falha" (só a soltura da `nl_restauro`); os 19 pares mortos no run do G.

### 3.5 Emenda do CTO (07/12/2026)

Caetano (CTO), em modo autônomo do líder, sobre as divergências que o executor do R6a2 devolveu pela seção 0 (relatório em `/var/tmp/builds/claude-1000/nl3-1d-passo6a.md`, seção "6a2: R"). Conferidas no código do `d9a0f11`. Esta emenda vale sobre o texto das seções 3.3, 3.4, 9 e 13 onde ele diverge.

1. **Linha do descarte em `restaurar`.** O `descartarNosso` da soltura da base que falha está em `copia_seguranca.cpp:622` (o `if (!soltou)` em 621). A 3.3 foi corrigida. O `:620` da ressalva 6 do CISO (seção 13) se lê `:622`: é o mesmo ponto, e não é motivo de parada.
2. **`migracao.nao_implementado` é código de esboço, não código de produto.** Código `migracao.nao_implementado`, mensagem "não implementado", a mesma forma do esboço do R6a1 (seção 2.4) e do fim do 6a3 e do 6a4 (4.3 e 5.2). No R6a2, os dois `case MigracaoEmCurso` (em `travar` e em `destravar` de `ConexaoSqlDoApp`) devolvem `std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"})` direto, **sem** `semTextoDoServidor`: o erro não vem do servidor, e assim `mensagemDoGrupo` fica fora do caminho e sem mudança no R (3.4). Texto fixo, sem nome, caminho ou valor (NF-18); código no prefixo da família, por `std::expected` (NF-03). O código sai no G6a2, quando T2 dá corpo aos dois `case`; volta nos esboços do R6a3 e fica no fim do fluxo do G6a3 e do G6a4, até o 6b e o 6c. `mensagemDoGrupo` não ganha ramo para ele em nenhuma parte: se um dia passar por `semTextoDoServidor`, o ramo `migracao.` já dá "a migração do banco não pôde seguir", texto fixo e verdadeiro. `tst_adaptadores_copia` não ganha linha para ele. **A frase da seção 9 se lê assim:** "o `migracao.nao_implementado` é código de esboço: nasce em cada R que precisa dele, sai no G6a2, fica no fim do 6a3 e do 6a4 e some no 6b e no 6c; não conta como código novo para esta proibição". A sabotagem do 6a1, que usou esse código, segue coerente.
3. **A lista `lancar` da falsa: sem ponto novo.** Forma: um membro `QStringList lancar;` ao lado de `falhas`, e uma linha no começo de `falha(ponto)`: se `lancar.contains(ponto)`, lança `std::runtime_error("lançou de propósito")`. Assim todo ponto de falha de hoje também é ponto de lançamento, com o mesmo nome e no mesmo lugar do diário, e o resto da falsa fica verbatim. Pontos por linha do `excecaoLimpaComoOErro` (o `lancar` é posto depois de `gerarCopia`, exceto em `geracao_lanca`; o `Mundo` começa sem resto em `temp` e em `temp2`, porque o caminho feliz não faz DROP antes do descarte e é isso que deixa `temp:apagar` cair só no descarte):

| Linha | `falhas` | `lancar` | Quem lança |
|---|---|---|---|
| `geracao_lanca` | vazio | `origem:pagina` | a primeira chamada é a da primeira tabela |
| `restauracao_lanca` | vazio | `sessao:inserir` | a falsa, depois da marca (temporário nosso) |
| `escopo_lanca` | vazio | vazio | o corpo do teste: `throw std::runtime_error("o corpo lançou")` |
| `escopo_lanca_descarte_lanca` | vazio | `temp:apagar` | o corpo do teste, com "o corpo lançou", e o primeiro DROP do descarte; a exceção que sai tem `what()` "o corpo lançou", distinto do da falsa, e é isso que prova que a primária não foi trocada |
| `executar_lanca_antes_de_ser_nosso` | vazio | `temp:ler` | a primeira leitura do `prepararTemporario`, antes de `temporarioNosso_` (`copia_seguranca.cpp:372`); o ramo de 354-355 não lê o temporário de novo |
| `descarte_de_restaurar_lanca` | `destravar:base` | `temp:apagar` | o primeiro DROP do `descartarNosso` de 622 (`temp:ler` não serve: lançaria no preparo, antes de `executar` aprovar); no diário, um `trava:base:destravar` só: a limpeza não solta a base de novo |
| `descartar_lanca_com_corpo_ok` | vazio | `temp:apagar` | o primeiro DROP do `descartar` de 643 |

A 3.3 não muda além do 622: a coluna "Onde lança" segue certa, e esta tabela diz como a falsa chega lá. No R, as 7 linhas ficam vermelhas pela primeira asserção, o diário: sem `catch` no produto, a exceção sai sem as solturas e sem o descarte (NF-33). Em `recolha_falha`, `falhas` com `temp:apagar` vale para os dois nomes; não atrapalha, porque o primeiro, recém-criado, está vazio quando a recolha roda e o descarte dele não faz DROP. **`segundo_ausente` não pede mudança na falsa:** com `temp2` vazio, `lerTemporario` devolve o `optional` vazio (`tst_prova_restauracao.cpp:540-542`), e `decidirResto` dá `CriarNovo` (`banco_temporario.cpp:76-77`), que pela T4 não faz DDL.

---

### 3.6 Emenda do CTO (07/12/2026): revisão do G6a2 e o par 6a2b

Caetano (CTO), em modo autônomo do líder, sobre as revisões do G6a2 (tech-lead REPROVA por `copia_seguranca.cpp:381`; security-engineer APROVA COM RESSALVAS). Vale sobre as seções 3.2 a 3.5 onde elas divergem.

1. **`Restauracao::executar`, caminho de erro, fica como está.** Uma exceção que nasce sem outra em curso é a primária; engoli-la fere a seção 9 ("sem catch que engula a exceção primária", "sem trocar exceção por `std::expected`"). O erro em mãos não é exceção. É a mesma regra de `restaurar` e `comBancoDeTrabalho` (linhas `descarte_de_restaurar_lanca` e `descartar_lanca_com_corpo_ok` da 3.3). Nesse caminho as duas travas saem: a do restauro por `descartarNossoSeguro` e a da base por `executarSobBase`.
2. **Desvio aceito.** `apagarTabelasDoLido` no lugar de `apagarTabelasConferido` na T4, com a releitura depois dos DROP mantida; o executor declara o desvio no relatório.
3. **Soltura dupla da `nl_restauro` em `descartarNossoSeguro`: aceita, sem linha de teste.** A segunda soltura, no `catch`, é o único jeito de garantir que a trava sai quando a exceção veio antes de o servidor soltar; se o servidor já tinha soltado, ela dá `migracao.trava_falhou` (regra S1 do 6a1) e o `catch` engole. A `nl_restauro` só é tomada uma vez em todo fluxo, então nada de fora perde posse. A proibição de soltar duas vezes da 3.2 vale para o caminho de sucesso.
4. **Par 6a2b (R e G), antes do 6a3.** Lacuna: em `restaurar`, se a soltura da trava da base lança depois de `executar` aprovar, o temporário com dado do usuário e a `nl_restauro` ficam sem descarte (NL-I.437, privacidade).
   - G6a2b: `try`/`catch (...)` só em volta dessa soltura. No `catch`, `descartarNossoSeguro` roda num `try` aninhado que engole só a exceção dele, e depois vem `throw;`. A base nunca é solta de novo nesse `catch`: a trava é reentrante, e uma segunda soltura tiraria a posse do `migrarBanco` de fora.
   - A soltura da base na geração (`gerarCopia`) não muda: a base presa por exceção ali fica a cargo do T3 do `migrarBanco` no 6a3, ou do fim da sessão. A ressalva do security-engineer fica registrada assim.
   - R6a2b: 2 linhas novas em `excecaoLimpaComoOErro`, com o `lancar` posto depois de `gerarCopia`; a primeira asserção é o diário.

| Linha | `falhas` | `lancar` | Fim esperado do diário | Depois |
|---|---|---|---|---|
| `soltura_da_base_lanca_com_restauracao_aprovada` | vazio | `destravar:base` | `trava:base:destravar`, os `ddl:DROP TABLE notalivre_restauro.<t>`, o DROP da `nl_restauro_marca`, `trava:restauro:destravar` | sai a exceção com `what()` "lançou de propósito"; `travas` vazio; um só `trava:base:destravar` depois da geração |
| `erro_e_limpeza_lanca` | `sessao:inserir` | `temp:apagar` | o primeiro `ddl:DROP`, `trava:restauro:destravar`, `trava:base:destravar` | sai a exceção "lançou de propósito"; `travas` vazio |

   - `soltura_da_base_lanca_com_restauracao_aprovada` nasce vermelha. `erro_e_limpeza_lanca` nasce verde (cobre o caminho de erro de `executar` pedido pelo tech-lead) e entra listada antes do push (P5).
   - Pisos: nativo e Flatpak +2; `piso_suite` e `slots:` sem mudança. Todas as bases da seção 7 do 6a3 e do 6a4 sobem 2.
   - Revisores: tech-lead e Narciso.
5. **Ficam como estão:** os pares 9 e 17 do `mutante_copia.sh` (alvo repetido já no HEAD, fora do escopo do 6a2) e o texto "a trava da migração falhou no servidor" (decisão 5; o valor fora do enum só chega por conversão, e o `-Werror` já barra valor sem `case`).

## 4. Parte 6a3 (Mid): `migrarBanco` até o catálogo da versão k

### 4.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (novo, público): a API da seção 4.2. Só tipos da Foundation e do próprio cabeçalho público do Mid; nenhum cabeçalho privado.
- `src/mid/persistencia/migracao_banco.cpp` (novo): `migrarBanco` e os átomos da ordem dos passos.
- `src/mid/persistencia/migracao_estado.h` e `.cpp` (novos, privados): `marcaDaLinha`, `cifradaSaiDoAnterior`, a montagem da `EntradaDoEstado` e dos dois `LugarOcupado`.
- `src/mid/persistencia/estado_do_real_sql.cpp` (novo): o adaptador real de `EstadoDoReal` e o gancho sem implementação de `VersoesDosCofres`.
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp`: `catalogoDeCopiaDaVersao` e `validarCatalogoDoProduto`.
- `src/mid/persistencia/CMakeLists.txt`: os três `.cpp` novos no `add_library`.
- `tests/unit/mid/persistencia/tst_migracao_banco.cpp` (novo) e o bloco dele em `tests/unit/mid/persistencia/CMakeLists.txt` (`target_include_directories` com `src/mid/persistencia`, link com `nl_mid_persistencia` e `nl_foundation_sql`, um teste de CTest por slot, `mid.persistencia.migracao.<slot>`).
- `tests/unit/mid/persistencia/falsa_copia.h`: só o acréscimo das duas frentes novas (`EstadoDoReal`, `VersoesDosCofres`) e do observador falso.
- `tests/integracao/banco/tst_copia_banco.cpp` e o `foreach` dele: 1 slot.
- `.github/workflows/ci.yml`: só as quatro linhas `slots: 76`, que viram `slots: 78`, no R.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 4.2 A API (`migracao_banco.h`)

- `ConfirmacaoDaMigracao`: objeto vazio de marca, que só a interface constrói pela função `ConfirmacaoDaMigracao::doUsuario()`; a API recebe `std::optional<ConfirmacaoDaMigracao>` (DA-3.1d.12).
- `PontoDaMigracao`: enum com os pontos P1 a P8 da seção 2 do plano, na ordem. `ObservadorDaMigracao`: interface com um só método `virtual void chegou(PontoDaMigracao) noexcept {}` (vazio no produto; o passo 9 o usa). O 6a3 declara e não chama; o 6a4 chama P1, P2 e P3.
- `EstadoDoReal` (frente nova, 2 métodos): `lerMarca(LugarAnterior) -> Resultado<Linhas>` (a linha crua da marca do lugar; o Mid lê a forma em `marcaDaLinha`) e `agoraDoServidor() -> Resultado<qint64>` (segundos UTC do servidor).
- `VersoesDosCofres` (o gancho da DA-3.1d.10, 1 método): `cofreAtrasado() -> Resultado<bool>`. Contrato escrito no comentário (C1 do CLO): cofre removido pela NF-28 nunca conta como atrasado. O gancho de hoje, `cofresSemGancho()`, devolve `cofre.indisponivel` ("a versão dos cofres não está disponível"); o orquestrador lê esse erro como `EstadoDosCofres::Indisponivel`, que segura como `Atrasado` (decisão 3 da noite, ratificada). Erro de outro código sai como veio.
- `OperacoesDaMigracao`: as seis frentes de hoje (`tempo`, `conexao`, `origem`, `consulta`, `ddl`, `arquivos`), mais `estado` e `cofres`, por referência.
- `RecusaDaMigracao { nl::base::Erro erro; std::optional<qint64> esperaAteSegundosUtc; }`: o instante de `migracao.lugares_ocupados` não cabe no `Erro` (molde de `LugaresOcupados`).
- `enum class ResultadoDaMigracao { NadaAMigrar, Migrado }`.
- `migrarBanco(OperacoesDaMigracao&, const CatalogoDeCopia& produto, std::optional<ConfirmacaoDaMigracao>, ObservadorDaMigracao&) -> std::expected<ResultadoDaMigracao, RecusaDaMigracao>`. **N é `produto.migracoes.size()`**: sem parâmetro de versão à parte, para N e o catálogo nunca divergirem.
- Fábricas reais: `estadoDoRealSobre(Executor&)` e `cofresSemGancho()`, no molde de `conexaoDaEscritaSobre`. A composição real inteira (`OperacoesReaisDaMigracao`) não é deste passo (seção 11).

### 4.3 Contrato por caminho (passos 1 a 5 da seção 1 do plano)

| Passo | O que faz | Recusa (código fixo) | Travas na volta |
|---|---|---|---|
| 0 | `validarCatalogoDoProduto(produto)`: `validarCatalogo` sobre as entradas, `recusarChaveEstrangeiraNaMigracao` sobre `produto.migracoes` (DA-3.1d.19: a promessa da revisão do passo 1) | os da Foundation, como vieram | nenhuma tomada, nenhuma chamada a frente |
| 1 | sem confirmação | `migracao.sem_confirmacao`, "a atualização do banco não foi confirmada" | idem |
| 2 | `bancoDaConexaoReal`; recusa o nome reservado (`ehNomeReservado`) e o nome que começa por `nl_ant_` ou `nl_ant2_`, sem distinguir maiúsculas | `migracao.nome_reservado`, "o banco da conexão usa um nome reservado do app" | nenhuma tomada |
| 3 | toma a base, depois `MigracaoEmCurso` (plano 11 q) | o erro da tomada, como veio | a base sai se a segunda falhar |
| 4 | estado de antes, na ordem: `lerMigracoesOrigem` e `migracoesDoBanco` contra `produto.migracoes` (dá k); `descreverOrigem` (as tabelas); `lerMarca` de cada lugar cuja tabela-marca exista; `lerTemporario` dos dois nomes, e `restoNoTrabalho` é verdadeiro se `decidirResto` der `ApagarTabelas` em algum deles (com os nomes de `produto.tabelas`); `estadoDoBanco` | os da leitura e os de `estadoDoBanco` (`copia.schema_mais_novo`, `migracao.anterior_alheio`, `migracao.estado_inconsistente`) | as duas saem, na ordem inversa |
| 4a | `precisaMigrar` falso | volta `NadaAMigrar` | idem |
| 4b | lugares: os dois `LugarOcupado` pelo `EstadoDoBanco` e pelas marcas; **só com os dois ocupados**, lê `agoraDoServidor` e, só se algum lugar tem coluna cifrada que sai (`cifradaSaiDoAnterior`), consulta o gancho; o vencimento é o de `prazoDoAnterior`; `lugarDaProximaTroca` | `migracao.lugares_ocupados` com `esperaAteSegundosUtc` do menor vencimento, ou sem ele | idem |
| 5 | `catalogoDeCopiaDaVersao(produto, k)` | `copia.versao_fora_do_catalogo` | idem |
| fim do 6a3 | o 6a4 ainda não existe | `migracao.nao_implementado`, "não implementado" (esboço de passo seguinte, some no 6a4) | idem |

Regras de todos os caminhos: o temporário só é lido, nunca escrito, no 6a3; nenhum DDL; nenhum arquivo aberto; exceção de qualquer frente solta as duas travas na ordem inversa e repropaga (T3); a soltura que falha não troca o erro primário (regra do 5b); na volta com sucesso (`NadaAMigrar`), a soltura que falha devolve o erro da soltura.

**`marcaDaLinha(const Linhas&) -> std::expected<std::optional<MarcaDoAnterior>, Erro>`**, pura, colunas na ordem do SELECT do adaptador: `dona` (bytes ou nulo), `versao_anterior` e `versao_nova` (inteiro ou nulo), o instante da troca em segundos (inteiro ou nulo), `nome_da_copia` (bytes ou nulo), `resultado_pos_troca` (nulo dá `SemResultado`; 1 dá `Aprovada`; 2 e qualquer outro inteiro dão `Retido`, pela decisão (c) do CISO: só o 1 libera o prazo). Nenhuma linha: `nullopt`. Qualquer outra forma (duas linhas, coluna a mais ou a menos, tipo trocado): `migracao.estado_inconsistente`.

**`instanteDaLinha(const Linhas&) -> std::expected<qint64, Erro>`** (ressalva 12 do CISO), pura, no molde de `marcaDaLinha`: uma linha com uma coluna inteira é o instante; nulo, texto, sem linha e qualquer outra forma dão `migracao.estado_inconsistente`. O adaptador de `agoraDoServidor` devolve `instanteDaLinha(*linhas)`; mora em `migracao_estado.cpp`, e o adaptador real a chama (o `estado_do_real_sql.cpp` inclui `migracao_estado.h`, privado do mesmo diretório).

**`cifradaSaiDoAnterior(catalogo, k, versaoEmUso) -> bool`**, pura: verdadeiro se alguma coluna `cifrada` existe no catálogo da versão k e não existe no da versão em uso (coluna ou tabela). A limpeza do passo 7 a reusa.

**`catalogoDeCopiaDaVersao(produto, k) -> Resultado<CatalogoDeCopia>`**, pura: as `EntradaDeCopia` cuja faixa contém k, na ordem do produto (a regra de `catalogoDaVersao` da Foundation decide, e o erro dela sai como veio); `migracoes` são as k primeiras do produto (k maior que o tamanho: `copia.versao_fora_do_catalogo`); `versaoDoApp` igual.

**Adaptador real (`estado_do_real_sql.cpp`).** SQL literal, sem montar nome e sem aspas: `SELECT dona, versao_anterior, versao_nova, TO_SECONDS(troca_em) - 62167219200, nome_da_copia, resultado_pos_troca FROM nl_ant_marca` e o mesmo para `nl_ant2_marca` (um literal por lugar, escolhido por `switch` sem `default`); `SELECT TO_SECONDS(UTC_TIMESTAMP()) - 62167219200`. Os prefixos vêm das macros ou constantes de `copia_catalogo.h` quando houver macro; sem macro, o literal é escrito inteiro e um `static_assert` confere que começa pelo prefixo da Foundation. Erros por `semTextoDoServidor`. O orquestrador só chama `lerMarca` do lugar cuja tabela-marca está nas tabelas do real (passo 4).

### 4.4 Testes

**Unidade, `tst_migracao_banco`** (novo; a falsa de `falsa_copia.h`, com o observador falso que registra `ponto:Pn` no diário). Cada slot é entrada nova de CTest:

| Slot | Linhas | Entrada e esperado |
|---|---|---|
| `semConfirmacaoNaoMigra` | sem linhas | sem confirmação: `migracao.sem_confirmacao`; diário vazio |
| `nomeReservadoRecusadoSemTravar` | `restauro` (`notalivre_restauro`), `restauro2_maiusculo` (`NOTALIVRE_RESTAURO2`), `prefixo_ant` (`nl_ant_x`), `prefixo_ant2` (`NL_ANT2_x`) | `migracao.nome_reservado`; diário só `banco:conexao` |
| `catalogoDoProdutoValidadoAntesDeTudo` | `produto_passa` (o `catalogoDoProduto` real passa a validação; a falsa traz o real sem linha na `nl_migracao`, e o fluxo para no passo 4 com `copia.banco_sem_schema`, depois das duas travas tomadas e soltas), `chave_estrangeira` (migração com `REFERENCES`: `copia.chave_estrangeira_na_migracao`), `coluna_cifrada_removida` (`copia.coluna_cifrada_removida`), `faixas_sobrepostas` (`copia.catalogo_invalido`) | nas três de recusa, diário vazio |
| `catalogoDeCopiaDaVersao` | `versao_1`, `versao_do_meio` (catálogo de teste com tabela que nasce em 2 e uma que termina em 2), `versao_fora` | as tabelas e o número de migrações; `copia.versao_fora_do_catalogo` |
| `marcaLidaPorForma` | `completa`, `colunas_da_troca_nulas`, `resultado_dois_retido`, `resultado_tres_retido`, `sem_linha`, `duas_linhas`, `tipo_trocado` | a marca lida (texto composto dos campos) ou `migracao.estado_inconsistente` |
| `instanteDoServidorPorForma` | `inteiro` (86400), `nulo`, `texto`, `sem_linha`, `duas_colunas` | `86400` ou `migracao.estado_inconsistente` |
| `cifradaSaiPeloCatalogo` | sem linhas: uma `QCOMPARE` do texto composto dos quatro casos (sem cifrada, cifrada que fica, coluna cifrada que sai, tabela cifrada que termina) | `nao nao sim sim` (um esboço que devolve sempre o mesmo valor reprova) |
| `estadoDeAntesDecideAntesDaCopia` | `nada_a_migrar` (k = N), `schema_mais_novo`, `anterior_alheio`, `estado_inconsistente`, `um_lugar_ocupado_segue`, `lugares_ocupados_com_instante`, `lugares_ocupados_cofre_atrasado_sem_instante`, `cofre_indisponivel_segura` | `NadaAMigrar`; os três códigos; `migracao.nao_implementado` (o fluxo seguiu até o fim do 6a3, usando o `nl_ant2_`); `migracao.lugares_ocupados` com o instante esperado (o menor vencimento, troca + 48 h); sem instante nas duas últimas. Nas linhas de lugares (ressalva 10 do CISO), **a primeira `QCOMPARE` é o texto composto de código e instante** (`migracao.lugares_ocupados@<segundos>` ou `migracao.lugares_ocupados@sem`). Nas linhas de recusa e em `nada_a_migrar`: nenhum `arquivo:novo`, nenhum `ddl:`, nenhum `sessao:`. Em `um_lugar_ocupado_segue`, a primeira asserção é o **prefixo** do diário até as leituras do passo 4, e não o diário inteiro: assim a linha segue válida no 6a4, que continua o fluxo e também termina em `migracao.nao_implementado` |
| `falhaEmCadaPassoDeixaOOriginal` | as 6 primeiras linhas (seção 5.3) | como na seção 5.3 |
| `travasNaOrdemESoltasNoInverso` | `nada_a_migrar`, `segunda_trava_falha`, `estado_falha`, `estado_lanca`, `soltura_falha_no_nada_a_migrar`, `soltura_falha_com_erro_primario` | o diário de travas exato: `base:travar migrando:travar ... migrando:destravar base:destravar`; na segunda, `base:travar base:destravar`; na que lança, a mesma exceção e o mesmo diário; nas duas de soltura (ressalva 9 do CISO), o diário completo das duas solturas, e o código: o erro da soltura em `soltura_falha_no_nada_a_migrar` (a volta era sucesso), o erro primário do estado em `soltura_falha_com_erro_primario` |

**Integração, `tst_copia_banco`, slot `estadoDoRealLidoPeloServidor`** (`RESOURCE_LOCK notalivre_restauro`). O harness cria `nl_ant_marca` no banco do slot com o DDL literal de teste (as colunas de `ddlTabelaDaMarca`, `banco_temporario.cpp:109-115`), grava uma linha com `UTC_TIMESTAMP()` no `troca_em` e `resultado_pos_troca` 1, e lê pela `estadoDoRealSobre`. Texto composto: a marca de `lerMarca(Primeiro)` lida por `marcaDaLinha` (dona, k, N, nome e resultado) e `sim` se `agoraDoServidor() - troca` está entre 0 e 300 s. `lerMarca(Segundo)` não entra: o orquestrador nunca o chama sem a tabela. Vermelho no R pelo esboço.

**Integração, `tst_copia_banco`, slot `instanteDaTrocaLidoComoInteiro`** (ressalva 11 do CISO, `RESOURCE_LOCK notalivre_restauro`). O harness grava `troca_em = MAKEDATE(1970, 2)` na `nl_ant_marca` e lê por `lerMarca(Primeiro)`; primeira `QCOMPARE`: o instante lido é `86400`. Prova a constante 62167219200 e a conversão nas duas famílias, sem relógio. Vermelho no R pelo esboço.

### 4.5 R6a3 e G6a3

- **R6a3:** a API completa; `migrarBanco`, `marcaDaLinha`, `instanteDaLinha`, `cifradaSaiDoAnterior`, `catalogoDeCopiaDaVersao`, `validarCatalogoDoProduto` e os dois métodos do adaptador como esboços que devolvem `migracao.nao_implementado` sem chamar frente; `cofresSemGancho` já completo (é contrato, não lógica); os testes; o bloco de CMake; `slots: 78`. Esperado: as 65 funções novas vermelhas pela primeira asserção (a de `um_lugar_ocupado_segue` é o prefixo do diário, que o esboço não produz, e não o código); os 2 slots de integração vermelhos nos 16 pares; portões de contagem vermelhos.
- **Conferência dos esboços do R6a3:** no relatório do R6a3, o executor cita arquivo:linha de cada esboço (o corpo que devolve `migracao.nao_implementado`; em `cifradaSaiDoAnterior`, que devolve `bool`, o valor fixo que a seção 4.4 prevê); antes do push do R6a3, o main confere esses corpos no blob commitado (spot-check da NF-09). Corpo de contrato num esboço do R6a3 volta ao executor antes do push; `cofresSemGancho`, que esta ordem pede completo no R6a3, fica fora dessa volta.
- **G6a3:** 4.2 e 4.3; tudo verde; os 19 pares da cópia mortos.

---

### 4.6 Emenda do CTO (07/12/2026)

Caetano (CTO), em modo autônomo do líder, depois da conferência das seções 4 e 5 contra o `8d7d73d` e a árvore do R6a2 (G6a2 pendente; por isso as referências a `copia_seguranca.cpp` e `banco_temporario.cpp` vão por nome de função). Esta emenda vale sobre as seções 0, 4.1 a 4.5 onde elas divergem.

1. **Inclusão circular.** `Resultado` mora em `copia_seguranca.h`, que inclui `catalogo_copia_produto.h`. Em `catalogo_copia_produto.h`, `catalogoDeCopiaDaVersao` devolve `std::expected<CatalogoDeCopia, nl::base::Erro>` e `validarCatalogoDoProduto` devolve `std::expected<void, nl::base::Erro>`; o cabeçalho não inclui `copia_seguranca.h`.
2. **Auxiliares do catálogo.** `entradasDoCatalogo` e `nomesDasTabelas` saem, verbatim, do namespace anônimo de `copia_seguranca.cpp` para `catalogo_copia_produto.h` e `.cpp`, públicas; em `copia_seguranca.cpp` só somem as duas definições (as chamadas ficam iguais; nenhuma âncora do `mutante_copia.sh` as cita). `catalogoDeCopiaDaVersao` chama `catalogoDaVersao` sobre `entradasDoCatalogo(produto)` e volta a cada `EntradaDeCopia` pela ordem (mesma tabela e mesma `versaoInicial`).
3. **Gancho dos cofres pelo átomo.** `validarCatalogo` recusa coluna cifrada que sai antes do topo; com uma entrada aberta até o fim (a `nl_migracao` do produto), `cifradaSaiDoAnterior` nunca é verdadeira dentro de `migrarBanco`. A decisão do passo 4b vira o átomo `lugaresOcupados`, no privado da decisão 5 desta emenda, que recebe as entradas do catálogo, as duas marcas, a versão em uso, o agora e `VersoesDosCofres&`, e devolve os dois `LugarOcupado`. As linhas `lugares_ocupados_cofre_atrasado_sem_instante` e `cofre_indisponivel_segura` de `estadoDeAntesDecideAntesDaCopia` chamam o átomo direto, com um catálogo de teste não validado; as outras 6 linhas seguem por `migrarBanco`. A contagem da seção 7 não muda. A decisão 8 da seção 12 (ratificada pelo líder) fica como está; o consumidor dela dentro de `migrarBanco` é latente até um catálogo poder tirar coluna cifrada.
4. **Dois slots em `tst_copia_banco`.** A 4.1 lê-se "2 slots" (`estadoDoRealLidoPeloServidor` e `instanteDaTrocaLidoComoInteiro`), e o comentário "16 slots" do `foreach` vira 18. `marcaDaLinha` é privada: `tests/integracao/banco/CMakeLists.txt` acrescenta `${CMAKE_SOURCE_DIR}/src/mid/persistencia` ao `target_include_directories` de `tst_copia_banco` (precedente: `tst_executor_banco`, com o privado da Foundation).
5. **Privado novo, com outro nome, e `instanteDaLinha`.** O privado da 4.1 se chama `entrada_do_estado.h` e `.cpp` (e não `migracao_estado`, gêmeo de nome do `estado_migracao.h` existente). Ele guarda `marcaDaLinha`, `instanteDaLinha`, `cifradaSaiDoAnterior`, `lugaresOcupados` e a montagem da `EntradaDoEstado`. Só o erro do executor passa por `semTextoDoServidor`; o `migracao.estado_inconsistente` de `instanteDaLinha` sai como veio (senão `mensagemDoGrupo` troca o texto).
6. **Pontos de falha da falsa no 6a3** (`lerMigracoesOrigem` e `descreverOrigem` não chamam `falha()`). `travasNaOrdemESoltasNoInverso`: `segunda_trava_falha` com `falhas` `travar:migrando`; `estado_falha` com `falhas` `temp:ler`; `estado_lanca` com `lancar` `temp:ler`; `soltura_falha_no_nada_a_migrar` com `falhas` `destravar:migrando`; `soltura_falha_com_erro_primario` com `falhas` `temp:ler` e `destravar:migrando`. `falhaEmCadaPassoDeixaOOriginal`: `trava_da_base` `travar:base`; `trava_da_migracao` `travar:migrando`; `estado` `temp:ler`; `catalogo_k` com um catálogo de teste sem entrada que cubra k. Pontos das frentes novas: `estado:marca:primeiro`, `estado:marca:segundo`, `estado:agora`, `cofres:atrasado`.
7. **`um_lugar_ocupado_segue`.** Sai do esperado o "usando o `nl_ant2_`", que nada mostra antes do 6c. O cenário da linha já nasce completo para o 6a4: `nl_ant_` exatamente igual a cat(k da marca) mais a marca, e a origem com estrutura e linhas, para a linha terminar em `migracao.nao_implementado` no G6a4 sem mudar.
8. **R6a3.** Lê-se: 45 linhas vermelhas pela primeira asserção, e as 20 funções `initTestCase` e `cleanupTestCase` verdes (o total de 65 da seção 7 segue certo).

**Lista da 4.1 corrigida (só estes):** `src/mid/include/nl/mid/persistencia/migracao_banco.h` (novo); `src/mid/persistencia/migracao_banco.cpp` (novo); `src/mid/persistencia/entrada_do_estado.h` e `.cpp` (novos, privados); `src/mid/persistencia/estado_do_real_sql.cpp` (novo); `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` e `src/mid/persistencia/catalogo_copia_produto.cpp` (as funções da 4.3 e os dois auxiliares do item 2); `src/mid/persistencia/copia_seguranca.cpp` (só a retirada das duas definições do item 2); `src/mid/persistencia/CMakeLists.txt` (os três `.cpp` novos); `tests/unit/mid/persistencia/tst_migracao_banco.cpp` (novo) e o bloco dele em `tests/unit/mid/persistencia/CMakeLists.txt` (com `Qt6::Core`, `Qt6::Test` e `nl_warnings`, como o vizinho); `tests/unit/mid/persistencia/falsa_copia.h` (as duas frentes novas e o observador falso); `tests/integracao/banco/tst_copia_banco.cpp` (2 slots) e `tests/integracao/banco/CMakeLists.txt` (`foreach`, comentário e o diretório de include do item 4); `.github/workflows/ci.yml` (`slots: 76` para `slots: 78`, no R); no G, só no fim, `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

**Leituras que não param o executor:** (a) na 4.4, as travas sem o prefixo do diário leem-se com ele (`trava:base:travar`, `trava:migrando:travar`); (b) a seção 0 "seção 2 (pontos P1 a P5)" lê-se P1 a P8 (plano, seção 2); (c) o link do teste leva `Qt6::Core`, `Qt6::Test` e `nl_warnings`, como `tst_estado_migracao`; (d) o `banco_temporario.cpp:109-115` da 4.4 lê-se `ddlTabelaDaMarca`.

## 5. Parte 6a4 (Mid): cópia, prova e C1

### 5.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/persistencia/migracao_banco.cpp`: os passos 6 a 8 no lugar do esboço do fim do 6a3.
- `src/mid/persistencia/conferencia_ao_vivo.h` e `.cpp` (novos, privados): a C1.
- `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h`: o campo `anteriorConhecido` (`std::vector<QByteArray>`, vazio é o comportamento de hoje).
- `src/mid/persistencia/copia_seguranca.cpp`: só as chamadas de `conferirCompletude` (geração) e de `compararEstrutura` (`conferir`), que passam a receber `catalogo.anteriorConhecido`.
- `src/mid/persistencia/CMakeLists.txt`: o `.cpp` novo.
- `tests/unit/mid/persistencia/tst_migracao_banco.cpp` e o `foreach` dele: 5 slots novos e 4 linhas na `falhaEmCadaPassoDeixaOOriginal`.
- `tests/unit/mid/persistencia/falsa_copia.h`: só os comportamentos que as linhas do 6a4 pedem (real que muda entre a geração e a C1; isolamento que muda na segunda leitura; tabelas do real antes e depois), sem mudar o que os slots da prova usam.
- Nenhuma linha do 6a3 muda: a única que segue além do passo 5, `um_lugar_ocupado_segue`, confere só o prefixo do diário e o código, que o 6a4 mantém (`migracao.nao_implementado`).
- `tools/mutacao/mutante_copia.sh`: só âncora de `copia_seguranca.cpp` que deixar de aparecer exatamente 1 vez.
- No G, só no fim: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 5.2 Contrato

| Passo | O que faz | Recusa |
|---|---|---|
| 5b | `conjuntoDoAnteriorConhecido` de cada lugar ocupado (dona, banco da conexão, k da marca, lugar, as tabelas do real, o catálogo); a união vai a `catalogoK.anteriorConhecido` (DA-3.1d.16) | `copia.estrutura_divergente`, como veio |
| 6 | observador `P1`; `gerarCopia(geracao, catalogoK)` | os da geração |
| 7 | observador `P2`; `comBancoDeTrabalho(restauracao, catalogoK, copia, corpo)`; o corpo roda `conferir` (a prova da NL-3.1c) | os da prova; o descarte roda em todo caminho (T3) |
| 8 | dentro do mesmo corpo, observador `P3`; `conferirAoVivo` | `migracao.conferencia_ao_vivo_divergente`, "a cópia não confere com o banco em uso"; os do isolamento |
| fim do 6a4 | C1 aprovada: o 6b ainda não existe | `migracao.nao_implementado` (some no 6b) |

**`conferirAoVivo(BancoDeTrabalho&, origem, conexao, consulta, catalogoK)`** (DA-3.1d.5, M-4): tudo dentro de `origem.leituraConsistente`: `conexao.lerIsolamento` e `conferirIsolamento` **antes** de qualquer leitura (D2); `descreverOrigem` do real e `lerTemporario` do reservado, `compararEstrutura(real, temporario, marca, catalogoK.anteriorConhecido)`; abre a sessão de leitura do reservado e confere o nome dela; para cada tabela do catálogo k, página a página pela chave, a página do real e a do temporário, linha a linha por `linhasIguais` (a mesma regra da prova), até as duas acabarem juntas. Diferença de valor, linha a mais ou a menos dos dois lados, e estrutura diferente: `migracao.conferencia_ao_vivo_divergente` (D1). Nenhum SHA-256 entra aqui; a C2 vale porque a cópia só chega como o `CopiaGerada` da mesma chamada. O real nunca é escrito.

Regras de todos os caminhos: nenhum DDL no banco real (todo `ddl:` do diário é literal do temporário); o temporário criado sai em todo caminho, inclusive com exceção; as travas saem na ordem inversa (`restauro`, `migrando`, `base`); a cópia em arquivo publicada fica (Fase 5); `P1`, `P2` e `P3` aparecem na ordem, e só até o passo em que o fluxo parou.

### 5.3 Testes (`tst_migracao_banco`, slots novos, cada um entrada nova de CTest)

| Slot | Linhas | Esperado |
|---|---|---|
| `geracaoUsaOCatalogoDoNDoBanco` (nome do plano) | `k1_de_n2`, `k2_de_n3` | as seções da cópia são as de cat(k), em ordem; `sessao:migrar:k`; `migracao.nao_implementado` no fim |
| `anteriorConhecidoForaDaCopia` | `primeiro_lugar`, `segundo_lugar` (o real tem o `nl_ant_` ou o `nl_ant2_` conhecido de outra migração) | a geração passa, a cópia não tem seção `nl_ant`, a C1 passa |
| `conferenciaAoVivoDivergenteNaoTroca` (D1) | `valor_alterado`, `linha_a_mais_no_real`, `linha_a_menos_no_real`, `estrutura_divergente` (a falsa muda o real depois da geração, antes da C1) | `migracao.conferencia_ao_vivo_divergente`; temporário descartado; travas soltas; nenhum DDL no real |
| `conferenciaAoVivoForaDoRepeatableReadRecusada` (D2) | `read_committed` (o isolamento muda só na segunda leitura), `isolamento_falha` | **primeira asserção: nenhuma página lida antes do isolamento** (ressalva 14 do CISO: no diário, nenhum `origem:pagina` nem `leitura:pagina` da C1 antes de `origem:isolamento`); depois, o código de `conferirIsolamento` e o erro da leitura |
| `falhaEmCadaPassoDeixaOOriginal` | **nasce no 6a3** com `sem_confirmacao`, `nome_reservado`, `trava_da_base`, `trava_da_migracao`, `estado`, `catalogo_k` (6 linhas, que no 6a4 já passariam: abri-las no 6a4 as faria nascer verdes); o 6a4 acrescenta `geracao`, `restauracao`, `prova`, `conferencia_ao_vivo` (4 linhas na entrada que já existe) | o código do passo; o real igual ao de antes (a falsa compara as tabelas do real antes e depois); travas soltas; temporário descartado quando criado; cópia publicada fica |
| `conferenciaAoVivoIgualSegueAoPasso9` | sem linhas | `migracao.nao_implementado`; diário com `ponto:P1 ponto:P2 ponto:P3`, a C1 lida até o fim, o descarte e as travas soltas |

**Para o 12b (só registro):** o G6a4 cita no relatório a linha exata do D1 (a decisão de `linhasIguais` na C1) e a do D2 (a chamada de `conferirIsolamento` na C1), em `conferencia_ao_vivo.cpp`, cada uma única no arquivo, e a linha que as mata (`valor_alterado` e `read_committed`).

### 5.4 R6a4 e G6a4

- **R6a4:** os 5 slots novos e as 4 linhas novas; `conferirAoVivo` como esboço que devolve `migracao.nao_implementado` sem ler nada; `migracao_banco.cpp` sem os passos novos; o campo `anteriorConhecido` declarado. Esperado: as funções novas vermelhas pela primeira asserção (o diário); a linha `conferenciaAoVivoIgualSegueAoPasso9` vermelha pelo diário, não pelo código.
- **Conferência do esboço do R6a4:** no relatório do R6a4, o executor cita arquivo:linha do esboço de `conferirAoVivo` (o corpo que devolve `migracao.nao_implementado` sem ler nada); antes do push do R6a4, o main confere esse corpo no blob commitado (spot-check da NF-09). Corpo de contrato no R6a4 volta ao executor antes do push.
- **G6a4:** 5.2; tudo verde; os 19 pares da cópia mortos.

---

### 5.5 Emenda do CTO (07/12/2026)

Caetano (CTO), na mesma conferência da 4.6. Vale sobre as seções 5.1 a 5.4 onde elas divergem.

1. **Comparação de linhas.** `linhasIguais` e `valoresIguais` saem, verbatim, do namespace anônimo de `copia_seguranca.cpp` para o privado novo `src/mid/persistencia/comparacao_de_linhas.h` e `.cpp`; `copia_seguranca.cpp` passa a incluí-lo, e a chamada da prova não muda (as âncoras de `linhasIguais` no `mutante_copia.sh` seguem valendo). A C1 usa a mesma função.
2. **Códigos da C1 sem auxiliar novo.** `erroSessaoFora` e `erroEstruturaSemTemporario` não se movem. Na C1, temporário ausente e sessão fora do reservado dão `migracao.conferencia_ao_vivo_divergente`; nenhum código novo.
3. **D2, isolamento.** A geração lê o isolamento antes da C1, e a falsa de hoje falha em toda leitura. O comportamento da falsa na 5.1 passa a ser: o isolamento muda ou falha a partir da n-ésima leitura. `read_committed`, `isolamento_falha` e a linha `conferencia_ao_vivo` da `falhaEmCadaPassoDeixaOOriginal` usam n = 2. A primeira asserção da ressalva 14 olha só o trecho do diário depois de `ponto:P3`.
4. **D1, quando o real muda.** Mudar o real "depois da geração" faria a prova (`conferir`, com `descreverOrigem` e `compararEstrutura`) recusar antes da C1, com `copia.estrutura_divergente`. Nas 4 linhas de `conferenciaAoVivoDivergenteNaoTroca`, o observador falso muda o real em `ponto:P3`.
5. **Passo 5b.** `conjuntoDoAnteriorConhecido` recebe `entradasDoCatalogo(produto)` e o k da marca, e não o `catalogoK`. Um lugar em `LimpezaInterrompida` (subconjunto) dá `copia.estrutura_divergente` ali, porque falta tabela no conjunto: fica assim no 6a, como recusa segura, sem linha nova; o caso vai ao passo 7.
6. **Pontos de falha do 6a4.** `falhaEmCadaPassoDeixaOOriginal`: `geracao` `origem:pagina`; `restauracao` `sessao:inserir`; `prova` `leitura:abrir`; `conferencia_ao_vivo` com o isolamento falhando na segunda leitura (item 3).
7. **R6a4.** Lê-se: 15 linhas vermelhas pela primeira asserção (11 novas e as 4 da entrada que já existe), e as 10 funções `initTestCase` e `cleanupTestCase` verdes (o total de 25 da seção 7 segue certo).

**Lista da 5.1 corrigida (só estes):** `src/mid/persistencia/migracao_banco.cpp` (passos 5b a 8); `src/mid/persistencia/conferencia_ao_vivo.h` e `.cpp` (novos, privados); `src/mid/persistencia/comparacao_de_linhas.h` e `.cpp` (novos, privados, item 1); `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` (o campo `anteriorConhecido`, por último na struct); `src/mid/persistencia/copia_seguranca.cpp` (as chamadas de `conferirCompletude` e `compararEstrutura` com `catalogo.anteriorConhecido`, e a retirada das duas definições do item 1 com o `#include` novo); `src/mid/persistencia/CMakeLists.txt` (os dois `.cpp` novos); `tests/unit/mid/persistencia/tst_migracao_banco.cpp` e o `foreach` dele; `tests/unit/mid/persistencia/falsa_copia.h` (só os comportamentos das linhas do 6a4, inclusive a n-ésima leitura do isolamento e a mudança do real em `ponto:P3`, sem mudar o que os slots da prova usam); `tools/mutacao/mutante_copia.sh` (só âncora de `copia_seguranca.cpp` que deixar de aparecer exatamente 1 vez); no G, só no fim, `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

### 5.6 Emenda do CTO (07/12/2026): a base presa na geração

Caetano (CTO), sobre a condição do Narciso ao aprovar o 6a2b: o T3 do `migrarBanco` tem de provar, com uma linha vermelha, que recolhe a base presa por exceção na soltura da base em `gerarCopia`. Como `gerarCopia` só é chamada a partir do 6a4, a linha entra no R6a4. Vale sobre as seções 5.1, 5.3, 5.4 e 7 onde divergem.

1. **Linha nova `soltura_da_base_lanca_na_geracao`** na entrada existente `travasNaOrdemESoltasNoInverso`; as linhas do 6a3 não mudam.
   - Montagem: `falhas` vazio e `lancar` com `destravar:base` desde o início. Antes da geração nada solta a base, e na falsa o `travar` não passa por esse ponto. Na falsa, `destravar` registra no diário, desconta e só então lança; por isso a soltura da base dentro de `gerarCopia` lança depois de descontar.
   - Fim esperado do diário: `trava:base:travar`, `trava:migrando:travar`, ..., `ponto:P1`, `trava:base:travar` (a da geração), ..., `trava:base:destravar` (a da geração, que lançou), `trava:migrando:destravar`, `trava:base:destravar`. Não aparece `arquivo:publicar`, `ponto:P2` nem nenhum `ddl:`. A segunda soltura da base, no `catch` do T3, também lança e é engolida no `try` dela.
   - Depois do diário: sai a mesma exceção, com `what()` "lançou de propósito", e `travas` termina vazio.
   - A primeira asserção é o diário. No R6a4 a linha fica vermelha por ele, porque o esboço não chega à geração.
2. **Limite declarado.** A falsa só reproduz a exceção que vem depois de o servidor soltar. Se a exceção vier antes, uma contagem da base fica presa até o fim da sessão, porque soltar de novo tiraria a posse do `migrarBanco` de fora (dívida já registrada na 3.6).
3. **5.1** lê-se: "Nenhuma linha do 6a3 muda; o 6a4 acrescenta 1 linha em `travasNaOrdemESoltasNoInverso`".
4. **5.4**: a contagem de vermelhas do R6a4 passa de 15 para 16.
5. **Seção 7, 6a4**: +26 (eram +25), com nativo e Flatpak +1 sobre as bases que o 6a2b já subiu 2; `piso_suite` e `slots:` não mudam.
6. **G6a3**: nada muda.

### 5.7 Emenda do CTO (07/12/2026): achados das revisões do G6a3

Caetano (CTO), sobre os desvios do executor do G6a3 e as revisões do tech-lead (REPROVA) e do security-engineer (APROVA COM RESSALVAS). Vale sobre as seções 4.3, 5.1, 5.3, 5.4 e 7 onde divergem.

1. **Entram no G6a3.** A versão em uso de `lugaresOcupados` e `cifradaSaiDoAnterior` é a do real (k), não o N do binário (DA-3.1d.10). `cifradaSaiDoAnterior` confere a presença por faixa, sem `catalogoDaVersao`; `presenteNaVersao` tem uma só definição, em `catalogo_copia_produto`. `lerEstadoDeAntes` (NF-32) passa só a encadear quatro átomos em `migracao_banco.cpp`: `lerVersaoETabelasDoReal` (`lerMigracoesOrigem`, `migracoesDoBanco` e `descreverOrigem`; devolve k e os nomes das tabelas do real), `lerMarcasDosLugares` (as duas chamadas de `lerMarcaDoLugar`), `restoNoTrabalho` (já existe) e `decidirEstadoDeAntes` (monta a `EntradaDoEstado` e chama `estadoDoBanco`).
2. **Ficam para o G6a4, com linha vermelha antes no R6a4** (sem par R6a3c: os defeitos só aparecem com exceção, que hoje só vem de `bad_alloc` ou da falsa, e não saem da branch antes do 6a4).
   - `travar_migrando_lanca`, em `travasNaOrdemESoltasNoInverso`: `lancar` com `travar:migrando` (a falsa lança antes de tomar a trava). Travas do diário: `trava:base:travar trava:base:destravar`; depois sai a exceção com `what()` "lançou de propósito", e `travas` termina vazio. Correção no G6a4: `try`/`catch (...)` só em volta do `travar(MigracaoEmCurso)`; no `catch`, a base sai no seu próprio `try`, que engole só a exceção dela, e depois `throw;`. A soltura da base na recusa da segunda trava fica como está (exceção dela sem outra em curso é a primária, regra da 3.6).
   - `soltura_de_migrando_lanca`, na mesma entrada, com o `Mundo` padrão (nada a migrar): `lancar` com `destravar:migrando`. Travas do diário: `trava:base:travar trava:migrando:travar trava:migrando:destravar trava:base:destravar`, sem nenhum `:sem_posse`; sai a exceção, e `travas` termina vazio. Correção no G6a4: só `passosDeEstado` fica dentro do `try`; `soltarTravas` vai para depois do `catch`, e dentro dela a soltura da migração ganha `try`/`catch (...)`: se lançar, a base sai no seu próprio `try` e depois `throw;`. Nada é solto duas vezes.
   - Faixa do instante: `marcaDaLinha` e `instanteDaLinha` recusam instante fora de [0, 253402300799] (9999-12-31 23:59:59 UTC, teto do DATETIME) com `migracao.estado_inconsistente`, antes de `prazoDoAnterior` (some o estouro de inteiro com sinal em `retencao.cpp`). Constante `kMaiorInstanteDoServidor`. Linhas: `marcaLidaPorForma`, `troca_fora_da_faixa`, com `marcaLinha("notalivre_produto", 1, 2, 253402300800, "copia_x", 1)`, dá `migracao.estado_inconsistente`; `instanteDoServidorPorForma`, `fora_da_faixa`, com -1, dá `migracao.estado_inconsistente`.
3. **`um_lugar_ocupado_nao_le_o_agora`**, na entrada `estadoDeAntesDecideAntesDaCopia` do R6a4: a fixture de `um_lugar_ocupado_segue` mais `falhas` com `estado:agora`. Primeira asserção: nenhum `estado:agora` no diário; depois, o código `migracao.nao_implementado`. Nasce verde (o G6a3 já se comporta assim) e entra listada antes do push, para a sabotagem da P5: trocar a condição dos dois ocupados por sempre ler o agora tem de deixar a linha vermelha.
4. **5.4**: as 4 linhas do item 2 nascem vermelhas pela primeira asserção; a do item 3 nasce verde.
5. **Seção 7, 6a4**: +31 (com a 5.6: eram +25, +1 da 5.6, +1 do item 3, +4 do item 2); nativo e Flatpak sobem 5 além do +1 da 5.6; `piso_suite` e `slots:` não mudam.

### 5.8 Emenda do CTO (07/12/2026): par R6a4b, divergências do G6a4 e ressalvas do security

Caetano (CTO), sobre a parada do executor do G6a4 e a revisão do security-engineer ao G6a3 (APROVA COM RESSALVAS). Vale sobre 5.3, 5.5, 5.7 e 7 onde divergem. Tudo entra num commit só de teste, R6a4b, antes do G6a4.

1. **Três linhas do R6a4 que o G não alcança sem mudar teste.**
   - `geracaoUsaOCatalogoDoNDoBanco`: conta só o diário antes de `ponto:P2` (a C1 lê as páginas do real depois). Ganha uma tabela `t_novos` com `versaoInicial = k + 1`; o esperado segue `t_itens nl_migracao`, e a linha passa a separar cat(k) de cat(N).
   - `anteriorConhecidoForaDaCopia`: o real fica em k=2 (sem `realEmK1`) e o binário ganha uma terceira migração, para a marca 1 para 2 passar a regra 3 de `estadoDoBanco`.
   - Em `anteriorConhecidoForaDaCopia` e `conferenciaAoVivoIgualSegueAoPasso9`, P1, P2 e P3 deixam de ser exigidos contíguos e passam a ser exigidos em ordem, por índice no diário.
2. **Faixa do instante completa** (ressalva do security sobre a 5.7). Vermelhas: `marcaLidaPorForma` `troca_negativa` (troca -1) e `instanteDoServidorPorForma` `acima_do_teto` (253402300800), ambas com `migracao.estado_inconsistente`. Verdes, listadas para sabotagem depois do G6a4: `troca_no_teto` e `troca_zero` na marca, `no_teto` e `zero` no instante. A sabotagem troca `>` por `>=` no teto e `< 0` por `<= 0` no piso, e as linhas da borda correspondente têm de ficar vermelhas.
3. **Marca incompleta num lugar ocupado** (achado novo do security, fail-open). Em `lugaresOcupados`, antes de `cifradaSaiDaMarca`, um lugar fora de `Livre` sem marca, sem `versaoAnterior` ou sem `troca` devolve `migracao.estado_inconsistente`; nunca é tratado como "cifrada não sai". Linha vermelha `lugar_ocupado_sem_versao_anterior`, pelo átomo, no molde das linhas de cofre.
4. **Lista de arquivos da 5.5:** `src/mid/persistencia/entrada_do_estado.cpp` entra no 6a4 (a faixa da 5.7 e a regra do item 3 moram nele).
5. **Totais:** o R6a4b deixa 23 linhas vermelhas pela primeira asserção. Seção 7, 6a4: +38 (eram +31); nativo 2613, Flatpak 2331; `piso_suite` 526; `slots:` 78. Os números entram no G6a4.

## 6. Slots de integração (`slots:` do `ci.yml`)

| Parte | Slot | Executável | `slots:` |
|---|---|---|---|
| base | (G5c) | | 73, ESTIMADO até o CI do G5c fechar |
| 6a1 | `solturaQueASessaoNaoSeguraRecusada` | `tst_travas_banco` | 74 |
| 6a1 | `valorDoTamanhoDoBufferNaoMudaComALinhaSeguinte` | `tst_executor_banco` | 75 |
| 6a2 | `travaDaMigracaoPelaConexaoDaCopia` | `tst_travas_banco` | 76 |
| 6a3 | `estadoDoRealLidoPeloServidor` | `tst_copia_banco` | 77 |
| 6a3 | `instanteDaTrocaLidoComoInteiro` | `tst_copia_banco` | 78 |
| 6a4 | nenhum (o fluxo contra o servidor é o 8a) | | 78 |

Cada R muda as quatro linhas `slots:` no mesmo commit, com a conta no comentário (plano 5.4). O comentário "N slots" do `foreach` de cada executável muda junto.

## 7. Pisos (5.4), no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada de CTest **nova** soma as linhas de cada slot (ou 1, sem linhas) mais 2; slot novo numa entrada que já existe soma só as linhas. A integração não entra (só nas `slots:`). Conte por script (Python, sobre os `newRow` e os `foreach`), guarde-o na pasta do G; se o script divergir desta estimativa, vale o script, e o desvio vai no relatório.

**Base, ESTIMADA até o CI do G5c fechar:** nativo 2485 (quatro distros), Flatpak 2203, `piso_suite` 509, `slots` 73. Se o G5c corrigir pelo medido, cada parte soma a partir do número corrigido.

| Parte | Conta | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|
| 6a1 | `tst_migracao_trava` (entrada existente): +7 | 2492 | 2210 | 509 |
| 6a2 | `excecaoLimpaComoOErro` 7 + 2 = 9; `restoNoSegundoNomeRecolhido` 5 + 2 = 7; total +16 | 2508 | 2226 | 511 |
| 6a3 | 10 entradas novas: semConfirmacao 3, nomeReservado 6, catalogoDoProduto 6, catalogoDeCopiaDaVersao 5, marcaLida 9, instanteDoServidor 7, cifradaSai 3, estadoDeAntes 10, travasNaOrdem 8, falhaEmCadaPasso 8 = +65 | 2573 | 2291 | 521 |
| 6a4 | 5 entradas novas e 4 linhas na `falhaEmCadaPassoDeixaOOriginal`: 4 + 4 + 6 + 4 + 3 + 4 = +25 | 2598 | 2316 | 526 |

`tests/unit/foundation/sql` só guarda os `naoCompila` com `NL_FLATPAK_BUILD`, e `tests/unit/mid/persistencia` não tem guarda: tudo acima roda no Flatpak. No `flatpak/piso_suite.txt`, o número fica sozinho na primeira linha, com o comentário novo logo abaixo; no `funcoes_esperadas_por_distro.txt`, o parágrafo novo vai ao fim do cabeçalho, com "ESTIMADO; o próximo run mede", e as cinco linhas `distro N` mudam.

## 8. Compilação e execução (trabalho pesado)

Vale a seção 9 da ordem do passo 5, com estas trocas:
- Pastas: `/var/tmp/builds/claude-1000/nl3-1d-passo6a-<R|G>/<6a1|6a2|6a3|6a4>/`, árvore espelhada só dos arquivos da parte; logs em `/var/tmp/builds/claude-1000/nl3-1d-passo6a-<R|G>-<parte>.log`.
- Tudo pela trava: `~/.claude/bin/pesado --teto 30 -- <comando>`. Sem CMake no host; `g++ -std=c++23 -O2 -Wall -Wextra -Wpedantic -Werror -c`, um arquivo por vez; molde de includes e do moc: `/var/tmp/builds/claude-1000/nl3-1d-passo4b-G/compila.sh` (copie; não rode o de lá).
- Linkar e rodar no host, sem janela, sem `--unresolved-symbols=ignore-all`: 6a1 `tst_migracao_trava`; 6a2 `tst_prova_restauracao` (os 28 slots de hoje e os 2 novos) e `tst_adaptadores_copia`; 6a3 e 6a4 `tst_migracao_banco`. Objeto que faltar no link entra e vai listado no relatório.
- `leitura.cpp`, os adaptadores reais e os testes de integração não compilam no host (`mysql.h` ausente): escritos no molde exato dos vizinhos, e o CI decide.
- Não roda: build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 9. Proibições

- Nada fora da lista da sua parte; arquivo fora dela que precise mudar volta ao CTO antes de ser tocado.
- Sem git que escreva (`add`, `commit`, `stash`, `checkout`, `restore`, `reset`, `clean`, `add -N`).
- SQL só literal (`Consulta::de`, `Ddl::de`); nome de trava e valor só por parâmetro; nenhum SQL montado em execução (NF-34 (c)).
- Sem DROP DATABASE; sem DDL no banco real no 6a (nenhum passo do 6a escreve no real).
- Sem SHA-256, chave, senha, nome, caminho ou valor em parâmetro público da migração, em mensagem ou em log (C2, NF-18).
- Sem `catch` que engula a exceção primária; sem trocar exceção por `std::expected`.
- Sem código de erro novo além de `migracao.sem_confirmacao`, `migracao.nome_reservado`, `migracao.conferencia_ao_vivo_divergente` e `cofre.indisponivel`; o `migracao.nao_implementado` do fim do 6a3 e do 6a4 já existe e some no 6b e no 6c.
- G não muda teste (lição e); nenhuma parte muda teste de parte anterior, exceto o texto esperado do `tst_adaptadores_copia` no R6a2.
- Sem mutante, sem sabotagem (P5 só para linha que nascer verde, listada antes do push do main); sem `pkill -f`; nada pesado fora da trava; sem instalar nada (NF-05).
- Sem relógio nem fuso no produto: o instante vem do servidor como inteiro (decisão 9).
- Sem travessão nem meia-risca em código, comentário, mensagem ou relatório.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 10. Critério de pronto

- **Por parte:** CI do G verde, com as linhas e os slots da parte verdes (os de integração nos 16 pares), os 19 pares da cópia mortos, os pisos pelo medido; APROVA do Narciso no SHA do G, e do `tech-lead` (6a1, 6a2) ou do `qa-engineer` (6a3, 6a4).
- **Do 6a:** as três solturas recusam 0 e nulo nas duas famílias; nenhum valor lido muda com a linha seguinte; nenhum dos quatro pontos deixa trava presa nem a cópia do usuário no servidor com exceção; o resto do segundo nome é recolhido; `migrarBanco` faz os passos 1 a 8 da seção 1 do plano e para antes da migração do temporário, com o banco real intacto em todo caminho.

## 11. O que fica fora do 6a

- **6b:** passos 9 e 10; o descarte e a `decidirResto` passam a usar a **união** das tabelas de todas as versões do produto, porque um resto morto em P4 ou P5 tem as tabelas de N, que o catálogo de k recusaria (`copia.banco_temporario_ocupado`) e prenderia a migração (seção 2 do plano, P4 e P5). O 6b troca o esperado `migracao.nao_implementado` do `conferenciaAoVivoIgualSegueAoPasso9`.
- **6c:** pré-troca, troca, pós-troca; `conferirLiteraisDaTroca` sobre o catálogo do produto; os eventos de log (DA-3.1d.15, `eventosSemCaminhoNomeOuValor`); por qual frente a pré-troca lê a posse (plano 11 r); a emenda (f) do G4a.
- **6c ou 8a:** a composição real `OperacoesReaisDaMigracao`.
- **6c (ressalva 13 do CISO):** a frente `TrocaNoTemporario` grava `troca_em` só com `UTC_TIMESTAMP()` dentro do próprio comando literal, nunca com `NOW()` nem valor vindo do app.
- **8c (ressalva 4 do CISO):** a soltura do migrador (`TravaDaBase`, `migracao_aplicacao.cpp:116`) passa a explícita no fim do caminho, com o resultado conferido pela regra S1 do 6a1; o destrutor fica só para a exceção. Plano, seção 11, item (w).
- **8a:** o executável de integração do plano 5.3 não pode se chamar `tst_migracao_banco`, que já é o nome do de unidade (alvo de CMake repetido não configura): proposta `tst_migracao_sql_banco`.
- **Passo 7:** a limpeza reusa `cifradaSaiDoAnterior` e o gancho `VersoesDosCofres`, que passam a ser do 6a3 (decisão 8).
- **INBOX, Onda 9A:** os metadados de `lerLinhas` vazam com exceção (`leitura.cpp:54-142`, memória).
- **Documento, commit de docs à parte (technical-writer, não o executor):** as frases da ordem do passo 5 que dizem "só o erro de SQL conta" (plano 11 t) e a tabela e a linha "Ordem" da seção 6 do plano (6a em quatro partes; o 5c antes do 6a), que o main acerta.
- **NL-3.5 e NL-3.7:** NL-I.439 (teste-guarda de escrita fora da porta).
- **NL-3.3:** a implementação real do gancho dos cofres.

## 12. Decisões do CTO nesta ordem

1. **Quatro partes, e não metades.** A linha 6a do plano passou de "só Mid, 6 slots" a: duas correções da Foundation (NL-I.440 e o achado da leitura), quatro gêmeas e a recolha no Mid, a falsa comum, duas frentes novas com adaptador real, e a orquestração com 16 slots e perto de 90 funções. Um R só, por um executor só, erraria mais (precedente do 5a e do 5b, separados por camada). Custo: 8 pushes em vez de 2, perto de 20 min de CI cada (plano 6.1).
2. **A quarta gêmea, `comBancoDeTrabalho`, entra com contrato e teste**, e não como pergunta: a limpeza roda no `catch` do escopo, não no destrutor, e a DA-3.1c.41 (destrutor sem entrada e saída) fica intacta. Motivo: a partir do 6a3 o corpo desse escopo é a migração inteira, e uma exceção ali deixaria a `nl_restauro` presa e a cópia do dado do usuário no servidor até a próxima restauração. Corrigir é coerente com a NL-I.437 (recolher a cópia do usuário) e com a L-17.
3. **O valor de 256 bytes (`leitura.cpp:114`) entra no 6a1**, com autorização de tocar só essa linha de um arquivo que o plano proíbe. Motivo: corrompe em silêncio a cópia e as duas conferências que leem pela mesma função; a migração lê tudo por ali; o defeito é de integridade do dado gravado, e não pode esperar a Onda 9A.
4. **O `switch` sem `default` entra no mesmo commit que o valor novo** (R6a2). O R2 do CISO pede o `switch` "antes de existir valor novo": no commit em que o valor nasce, o `switch` já está lá, e o `-Werror` recusa valor sem `case`. Separar em dois commits não protege nada a mais.
5. **`migracao.trava_falhou` ganha texto neutro no Mid**, "a trava da migração falhou no servidor", em vez de um código novo para a soltura: o código foi decidido pelo CISO e ratificado; o texto antigo seria falso para a soltura (NF-18).
6. **A falsa da prova vai a um cabeçalho comum, verbatim, com trava por contador e lançamento por ponto.** Motivo: a migração precisa de toda a cópia e a restauração falsas (geração, arquivo, restauração, prova), e duplicar perto de 650 linhas fere a NF-32; o contador é como o servidor se comporta (plano 0.3), e a falsa de hoje recusaria a reentrância do fluxo. Prova da mudança verbatim: os 28 slots de hoje da prova seguem verdes no R e no G.
7. **A recolha do segundo nome mora na restauração (`passos()`, depois da marcação do temporário)**, sob a `nl_restauro`, e não na orquestração nem dentro de `prepararTemporario` (lá, a falha da recolha voltaria antes de o primeiro criado ser marcado como nosso, e ele ficaria no servidor): assim vale para toda restauração (a prova da NL-3.1c também deixa resto), sob a trava certa (A-1), e a cópia do usuário não espera uma migração para sair.
8. **(RATIFICADA pelo líder em 01/12/2026: "Nasce no 6a3".) O gancho `VersoesDosCofres` nasce no 6a3** (a proposta da noite, no registro ratificado, era o passo 7): o 6a3 é o primeiro consumidor, pelo vencimento de `migracao.lugares_ocupados` (L-21, consumidor real). Contrato de 1 método, `cofreAtrasado()`, e o gancho de hoje recusa com `cofre.indisponivel`, que segura como atrasado (decisão 3 da noite). Emenda o "dono da interface" pendente no plano.
9. **Instantes do servidor como inteiro, por `TO_SECONDS(x) - 62167219200`.** Motivo: `leitura.cpp` não lê `DATETIME` como data; o literal de SQL não aceita aspas, o que tira `TIMESTAMPDIFF` com data escrita; `UNIX_TIMESTAMP(coluna)` e `FROM_UNIXTIME` dependem do fuso da sessão. `TO_SECONDS` existe nas duas famílias (NÃO MEDIDO nos 16 pares até o slot do 6a3).
10. **A marca chega crua (`Linhas`) e é lida por `marcaDaLinha`, pura:** o cabeçalho público não pode incluir o privado `estado_migracao.h` (NF-02), e as formas estranhas só se provam em unidade (precedente de `respostaDaTrava`). Resultado 2 e outro inteiro dão `Retido` (decisão c do CISO).
11. **`migracao.nome_reservado` é código novo**, e não o `copia.nome_reservado`: o texto deste é "o nome reservado da restauração", falso para o prefixo `nl_ant_` (NF-18); o nome com `nl_ant2_` também recusa (P1, o segundo lugar).
12. **`RecusaDaMigracao` com o instante**, no molde do `LugaresOcupados` do passo 3: o `Erro` só leva código, campo e mensagem fixa.
13. **Sem slot de integração no 6a4:** o fluxo contra o servidor é o 8a; o 6a4 é orquestração sobre falsas, onde os mutantes D1 e D2 morrem (plano 4.3).

**Decisões do líder sobre esta ordem (01/12/2026, por AskUserQuestion):**

- **P-6a.1, decidida:** "Corrigir no 6a1 e registrar". O 6a1 corrige `leitura.cpp:114` e o G6a1 registra no `AUDITORIAS.md` e na linha da NL-3.1c do `TODO.md`, sem mudar o `Status` da NL-3.1c.
- **Decisão 8, ratificada:** "Nasce no 6a3".

Nenhuma pergunta ao líder fica aberta nesta ordem.

## 13. Ressalvas do CISO (01/12/2026)

Narciso revisou esta ordem no `a5b1980`: APROVA COM RESSALVAS, 14 itens, todos aceitos pelo main e já incorporados nas seções acima.

1. 6a1: slot do buffer com 255 `A`, 256 `B`, 257 `C`, 256 `D` e 10 `E`, esperado `A255 B256 C257 D256 E10` (2.3).
2. 6a1: passo (14), a conexão sem banco solta a `nl_migrando_` (2.3).
3. 6a1: o G6a1 registra o defeito dos 256 bytes no `AUDITORIAS.md` e na linha da NL-3.1c do `TODO.md`, sem mudar o `Status` (2.1; decisão do líder, P-6a.1).
4. 6a1: o `TravaDaBase` do migrador ainda descarta 0 e nulo; dono, o passo 8c (S4; seção 11; plano 11 w).
5. 6a2: a primeira asserção do `excecaoLimpaComoOErro` é o diário (3.3).
6. 6a2: três linhas a mais no `excecaoLimpaComoOErro`, nos pontos `:354-355`, `:620` e `:643` (3.3).
7. 6a2: a T3 exige `catch (...)` e `throw;` (3.2).
8. 6a2: a T4 diz que no 6b a recolha usa a união das tabelas (3.2; seção 11).
9. 6a3: linhas `soltura_falha_no_nada_a_migrar` e `soltura_falha_com_erro_primario` (4.4).
10. 6a3: nas linhas de lugares, a primeira `QCOMPARE` é o texto de código e instante (4.4).
11. 6a3: slot de integração `instanteDaTrocaLidoComoInteiro`, com `MAKEDATE(1970, 2)` lido como 86400 (4.4; seção 6).
12. 6a3: `instanteDaLinha`, função pura para a forma de `agoraDoServidor`, com o slot `instanteDoServidorPorForma` (4.3, 4.4).
13. 6c: `troca_em` gravado só com `UTC_TIMESTAMP()`, nunca `NOW()` (seção 11).
14. 6a4: na D2, a primeira asserção é "nenhuma página lida antes do isolamento" (5.3).

## 14. O que devolve

Relatório em até 6 linhas, por parte: as pastas e os logs; os slots e as linhas vermelhos no R e verdes no G; a conta dos pisos, com o script; a conferência das âncoras (6a2 e 6a4); os objetos do link de host; os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo6a.md`, com uma seção de desvios por parte.
