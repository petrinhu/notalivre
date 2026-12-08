<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 7 da NL-3.1d, retenção na abertura

Caetano (CTO), 08/12/2026, em modo autônomo do líder. Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`. Versão 2 desta ordem: a versão 1 (commit `5eb0095`) recebeu as revisões da segurança (S1 a S10) e do tech-lead (E1 a E16); a seção 15 diz o que foi aceito e recusado, e a seção 16 separa o que é decisão só do líder. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 1, passos 13 e 14; seção 2, P7 e P8; DA-3.1d.7, .9, .10, .11, .15, .16 e .18; 4.3, D10 a D13 e D19; linha 7 da tabela da seção 6; 5.2, linhas de `tst_arquivo_copia` e `tst_retencao_abertura`), com a emenda da seção 17 aplicada antes do R7a. Modelo de forma: `docs/pesquisa/onda3_NL-3.1d_ordem_passo6c.md`.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte, instância nova a cada parte. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas quatro partes (é a remoção de dado do usuário, no banco e no disco: L-53 dentro do produto, NF-17 "apagar dado"); `tech-lead` na 7b e na 7d (frentes novas, extrações, orquestração da abertura, evento novo).

**O passo sai em quatro partes, em série, cada uma com R e G próprios** (decisão 1 da seção 11):

| Parte | Camada | Assunto |
|---|---|---|
| 7a | Mid (arquivo) | a listagem da pasta de cópias, a renomeação com R por `renameat2` com `RENAME_NOREPLACE` e a remoção por `unlinkat`, só de nome do padrão e só de arquivo regular do dono, com um só vínculo, conferido de novo logo antes; um único sítio de `renameat2` para a publicação e para o R |
| 7a2 | Mid (arquivo) | ressalvas da revisão do G7a (seção 2.5): `O_PATH` na conferência, `nomeComR` que confere o nome novo, ENOENT como `copia.ausente`, `DIR` em `unique_ptr`, comentários; seis linhas novas (a sétima, `saida_fora_da_faixa`, saiu no R7a2b); nenhuma assinatura pública muda |
| 7b | Mid (orquestração) | `retencaoNaAbertura`: trava da base, leitura do estado e travas extraídas do `migrarBanco` (L-17), pós-troca refeita antes de tudo (P7), limpeza do anterior vencido na ordem dados, R, marca, com posse e banco conferidos antes de cada DROP e do R, e só com a cópia citada presente; a refeitura conservadora depois de morte (P8); as frentes `LimpezaNoReal` e `ArquivosDaRetencao` e o adaptador real do DROP do anterior |
| 7c | Mid (orquestração) | a remoção das cópias vencidas na abertura, pelo relógio local e pelo do servidor juntos (seção 16, ponto L2), e a prova de que só a abertura limpa |
| 7d | Mid (log) | a trilha de cada remoção no log (evento `migracao.limpeza`, seção 16, ponto L3) |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e verde no host; a 7a espera o CI verde do G6c4b e a emenda do plano (seção 17) commitada.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita.

**Nada do passo 7 é ligado ao app nesta fatia:** a chamada de `retencaoNaAbertura` na abertura é da composição do 8a. Nenhuma linha deste passo apaga dado de usuário antes disso, e nada vai a terceiros sem o rito da L-70 (NF-17).

## 0. Leia antes, e pare se a ordem divergir do código

- 7a: `src/mid/include/nl/mid/persistencia/arquivo_copia.h` e `pasta_copias.h` inteiros; `src/mid/persistencia/arquivo_copia.cpp` inteiro (`nomeDaCopia` em `:170-178`, `publicar` e o `renameat2` de `:285-287`, `conferirRegularDoDono` em `:158-166`, `erroDeGravacao` em `:42`); `src/mid/persistencia/retencao.h` e `retencao_nome.cpp` (`lerNomeDaCopia(QByteArrayView)`); `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` inteiro (`UmaskZero` em `:41-48`, `arquivoNasceSoDoDono` em `:162-180`, `fallbackNuncaSobrescreve`, os ajudantes `gravaTudo`, `caminhoDaPasta`, `modoDe`, `instanteUtc`); `tests/unit/mid/persistencia/CMakeLists.txt:24-46`; `tools/mutacao/mutante_copia.sh:75-150` (as âncoras M3 e M4).
- 7b: `src/mid/include/nl/mid/persistencia/migracao_banco.h` inteiro; `src/mid/persistencia/migracao_banco.cpp:23-342` (o namespace anônimo começa em `:27`; travas em `:59-105`; estado de antes em `:29-241`; `conferirLugares` em `:245`; `planoDaMigracao` em `:309-342`); `estado_migracao.h` e `.cpp` inteiros (`marcaCompleta` em `:39-42`, a dona em `:75-78`, a `LimpezaInterrompida` só com aprovação em `:116-120`, a regra 3 em `:142-147`); `entrada_do_estado.h` e `.cpp` (`marcaDaLinha`, `instanteDaLinha`, `cifradaSaiDoAnterior`, `cifradaSaiDaMarca` e `estadoDosCofres` em `:123-145`, no namespace anônimo); `retencao.h` e `retencao.cpp` (`prazoDoAnterior`); `pre_troca.h` e `.cpp:79-86` (`conferirBancoDoReal`); `troca_do_banco.h` e `.cpp:21-184` (`conferenciaPosTroca` e `registrarResultadoPosTroca`, no namespace anônimo); `adaptadores_copia.h` e `operacoes_copia_banco.cpp:319-430` (`renomearConferido`, `erroDaTroca`, `TrocaSqlNoReal`, `semTextoDoServidor`, `restaurarEsperaNaExcecao`); `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h:60-160` (`ColunaCatalogo::cifrada`, `LiteraisDoAnterior`, `literaisDoDropDoAnterior`: tabelas primeiro, marca por último); `tests/unit/mid/persistencia/falsa_copia.h` (`FalsaOperacoes`, `marcaPrimeiro`, `agoraSegundosUtc`, `cofreAtrasadoResposta`, `posseDaBase`, `arquivos`, `eventos`, `instanteFixo`, `kApagarPrimeiro`, `kApagarSegundo`, `conjuntoDoPar`, `Mundo`, `ObservadorFalso`); `tst_migracao_banco.cpp:85-100` (`operacoesDe`), `:240` (`realEmK1`), `:975-1000` (`geracaoUsaOCatalogoDoNDoBanco`, o produto de três versões do `k2_de_n3`) e `:1605` (`segundo_lugar` de `trocaUsaOLiteralDoPar`).
- 7c: o mesmo da 7b, mais `retencao.cpp:41-62` (`prazoDaCopia`).
- 7d: `src/mid/persistencia/registro_da_migracao.h` e `.cpp` inteiros (`nomeDoEvento`, `camposDoEvento`, `allowlistDaMigracao`, `catalogoDeEventosDaMigracao`, `codigoParaOLog`, `RegistroEmLog`); `falsa_copia.h:1028-1040` (o `registrar` da falsa); `tst_adaptadores_copia.cpp` (`camposDoEventoSoDaAllowlist`); `docs/adr/0005-*.md` (a lista de campos do log).

Pare e devolva ao CTO se: `literaisDoDropDoAnterior` não devolver a marca como último literal; `conferenciaPosTroca` precisar de algo além da origem, do plano e do produto; `OperacoesDaMigracao{` for montado em outro lugar além de `operacoesDe` e da composição; uma âncora do `mutante_copia.sh` mudar de contagem; um bloco movido arrastar função que esta ordem não nomeia; ou uma fixture desta ordem não puder ser montada como descrita.

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

- `renameat2(2)`, man7.org (lido em 08/12/2026, https://man7.org/linux/man-pages/man2/rename.2.html): "RENAME_NOREPLACE: Don't overwrite newpath of the rename. Return an error if newpath already exists."; EEXIST: "flags contains RENAME_NOREPLACE and newpath already exists."; EINVAL: "The filesystem does not support one of the flags in flags."; "If oldpath refers to a symbolic link, the link is renamed."; wrapper desde o glibc 2.28. Consequência: a renomeação confere antes que o nome é arquivo regular do dono com um vínculo só; EINVAL nunca cai num `rename` sem a flag (que sobrescreveria).
- `unlink(2)` e `unlinkat(2)`, man7.org (https://man7.org/linux/man-pages/man2/unlink.2.html): "If the name referred to a symbolic link, the link is removed."; sem `AT_REMOVEDIR`, diretório dá EISDIR. Consequência: o `unlinkat` não segue link, mas a regra do produto é mais estreita: link, diretório, FIFO, arquivo de outro dono ou com mais de um vínculo não são removidos.
- `fdopendir(3p)`, man7.org (https://man7.org/linux/man-pages/man3/fdopendir.3p.html): depois do `fdopendir`, "the file descriptor is under the control of the system", e o `closedir` o fecha; o deslocamento do descritor no momento da chamada decide as entradas lidas. Consequência (ressalva S7): a listagem abre um descritor próprio da pasta, `openat(pasta, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)`, que nasce no início e não divide deslocamento com o `PastaCopias`; sem `dup`, sem `lseek`.
- Corrida entre a conferência e o `unlinkat` ou o `renameat2` (ressalva S6): a pasta é 0700 e do dono (`pasta_copias.h`). A conferência abre o nome com `O_NOFOLLOW`, confere o descritor por `fstat` e, logo antes do `unlinkat` ou do `renameat2`, repete `fstatat` sem seguir link e compara `st_dev` e `st_ino`. A janela que sobra, entre o último `fstatat` e a chamada, só um processo do próprio usuário usa. Residual BAIXO, declarado (decisão 12), para a ADR-0010 do passo 13.
- MySQL e MariaDB: o DROP TABLE espera o metadata lock como o RENAME (mesmas fontes da ordem do 6c, seção 1); por isso o DROP do anterior usa a mesma espera limitada do `TrocaSqlNoReal` (decisão 8). Os literais `DROP TABLE nl_ant_<tabela>` não levam nome de banco (`copia_catalogo.h:130-160`): valem para o banco da conexão, que por isso é conferido antes de cada DROP (ressalvas S2 e E2; DA-3.1d.7, "o banco da conexão, conferido logo antes").
- NL-I.434, M3: FATO, `tst_arquivo_copia.cpp:231` (era `:166` antes da 7a) fixa o umask em 0 (`UmaskZero`) desde `5200561` (NL-3.1c, passo 3), antes do parecer do CISO de 29/11/2026; com umask 0, o mutante `0644` cria o arquivo com 0644 e o `QCOMPARE(modoDe(arquivo), 0600)` o mata, qualquer que seja o umask do runner. A 7a não muda o slot; o Narciso confirma essa leitura na revisão da 7a (decisão 11).

## 2. Parte 7a (Mid): listagem, renomeação com R e remoção

### 2.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/arquivo_copia.h` (as quatro funções novas e o comentário do topo, que hoje diz "Esta fatia não apaga nem sobrescreve cópia").
- `src/mid/persistencia/arquivo_copia.cpp`.
- Testes: `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` e `tests/unit/mid/persistencia/CMakeLists.txt` (os cinco nomes no `foreach` de `:27-41`).
- `tools/mutacao/mutante_copia.sh`, só se uma âncora de `arquivo_copia.cpp` mudar de contagem (não deve: seção 7).
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `pasta_copias.*`, `retencao*.{h,cpp}`, `copia_seguranca.*`, `migracao_banco.*`, `src/foundation/**`, `.github/**`.

### 2.2 Contrato

Nomes são `QByteArray` em toda a camada nova (E6): `lerNomeDaCopia` recebe `QByteArrayView`, a marca guarda `std::optional<QByteArray>` e `prazoDaCopia` recebe `std::span<const QByteArray>`. A fronteira com `NomeDaCopia` (que guarda `QString`) é uma conversão só, `nome.texto().toLatin1()`, onde o adaptador precisar (o nome do padrão é ASCII por construção).

Quatro funções públicas novas em `arquivo_copia.h`, implementadas em `arquivo_copia.cpp` (que inclui o cabeçalho privado `retencao.h`, como `.cpp` do mesmo alvo; o cabeçalho público não o inclui, NF-02):

- `[[nodiscard]] std::expected<std::vector<QByteArray>, nl::base::Erro> listarCopias(const PastaCopias& pasta);` Todos os nomes da pasta, menos `.` e `..`, em ordem crescente de bytes, sem filtro (o filtro é da retenção). Descritor próprio por `openat(pasta.descritor(), ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)`, `fdopendir`, `readdir`, `closedir` (S7). Falha: `copia.leitura` ("não foi possível ler a pasta das cópias"), sem caminho.
- `[[nodiscard]] std::expected<QByteArray, nl::base::Erro> renomearCopiaComR(const PastaCopias& pasta, const QByteArray& nome, std::chrono::system_clock::time_point saida);` Na ordem: (1) `lerNomeDaCopia(nome)` válido e sem R; senão `copia.nome_fora_do_padrao` ("o nome não é de uma cópia do app; nada foi mudado"). (2) `conferirEntradaRegularDoDono` (abaixo). (3) Nome novo: o nome sem `.nlcopia`, mais `-R`, mais `textoDoInstanteUtc(saida)`, mais `.nlcopia` (**nota da 7a2:** a partir do G7a2, pelo átomo `nomeComR`, que confere o nome novo, seção 2.5, itens 3 e 8). (4) `mesmaEntrada` (abaixo), e então `renomearSemSobrescrever`: EEXIST é `copia.destino_existe` ("já existe uma cópia com esse nome; nada foi mudado"); qualquer outro errno, EINVAL inclusive, passa por `erroDeGravacao(errno)` de hoje (ENOSPC e EDQUOT viram `copia.sem_espaco`; o resto, `copia.gravacao`) (E10). (5) `fsync` da pasta; falha depois do nome trocado passa por `erroDeGravacao` e o nome novo fica. Devolve o nome novo.
- `[[nodiscard]] std::expected<void, nl::base::Erro> conferirCopia(const PastaCopias& pasta, const QByteArray& nome);` Só leitura (S5, usada pelo pré-voo da 7b): `lerNomeDaCopia(nome)` válido, com ou sem R, senão `copia.nome_fora_do_padrao`; e `conferirEntradaRegularDoDono`.
- `[[nodiscard]] std::expected<void, nl::base::Erro> removerCopia(const PastaCopias& pasta, const QByteArray& nome);` Na ordem: (1) `lerNomeDaCopia(nome)` válido, com ou sem R; senão `copia.nome_fora_do_padrao`. (2) `conferirEntradaRegularDoDono`. (3) `mesmaEntrada`, e então `unlinkat(pasta, nome, 0)`; falha passa por `erroDeGravacao`. (4) `fsync` da pasta; falha passa por `erroDeGravacao` (o nome já saiu).

**Átomos (NF-32, L-17), em `arquivo_copia.cpp`:**
- `renomearSemSobrescrever(int descritorDaPasta, const std::string& de, const std::string& para) -> int` (0 ou o errno): o **único** `renameat2` do arquivo, usado pelo caminho alternativo de `publicar` (`:285-287` hoje) e por `renomearCopiaComR`. O D19 do 12b muta este sítio e morre por `fallbackNuncaSobrescreve` e por `renomeacaoComRNuncaSobrescreve`.
- `textoDoInstanteUtc(std::chrono::system_clock::time_point) -> QByteArray` (`AAAAMMDDTHHMMSSZ`): usado por `nomeDaCopia` e pelo nome com R.
- `conferirEntradaRegularDoDono(int descritorDaPasta, const std::string& nome) -> std::expected<IdentidadeDaEntrada, Erro>` (S6, S8): `openat(pasta, nome, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)` (**nota da 7a2:** a partir do G7a2, `O_PATH | O_NOFOLLOW | O_CLOEXEC`, seção 2.5, item 4); ENOENT é `copia.ausente`; ELOOP é `copia.arquivo_inseguro`; `fstat` no descritor: não regular, outro dono ou `st_nlink` diferente de 1 é `copia.arquivo_inseguro`; fecha o descritor; devolve `IdentidadeDaEntrada{st_dev, st_ino}`. Abrir diretório com `O_RDONLY` é permitido e cai no "não regular".
- `mesmaEntrada(int descritorDaPasta, const std::string& nome, IdentidadeDaEntrada) -> std::expected<void, Erro>`: `fstatat(..., AT_SYMLINK_NOFOLLOW)` logo antes da chamada; `st_dev` ou `st_ino` diferente, ou erro, é `copia.arquivo_inseguro`.

As âncoras do `mutante_copia.sh` em `arquivo_copia.cpp` não mudam de texto nem aparecem de novo (E12). M3: `'constexpr mode_t modoArquivoPrivado = 0600;'`. M4: `'if (::linkat(AT_FDCWD, origem.c_str(), e.descritorDaPasta_, destino.c_str(), AT_SYMLINK_FOLLOW) != 0) {'`. O executor confere com `grep -c -F` que cada uma dá 1, antes e depois.

### 2.3 Testes (`tst_arquivo_copia`, cinco slots novos, cada um entrada nova de CTest)

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `listagemTrazOsNomesDaPasta` | sem linhas | pasta com duas cópias gravadas (`gravaTudo`), uma subpasta `sub` e um link `lnk` para uma delas | `QCOMPARE` da lista juntada por `|` com os quatro nomes em ordem de bytes | nenhum `.` nem `..` |
| `renomeacaoComRNuncaSobrescreve` (nome do plano) | `renomeia_com_r`; `destino_existe` (arquivo regular com o nome de destino e conteúdo `outro`); `ja_tem_r` (o nome já tem R); `link_simbolico` (link com nome do padrão para uma cópia) | cópia `nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL)`; `saida` = 2026-12-01 00:00:00 UTC | `QCOMPARE` do nome devolvido ou do código: `copia-20261128T183900Z-0001020304050607-R20261201T000000Z.nlcopia`, `copia.destino_existe`, `copia.nome_fora_do_padrao`, `copia.arquivo_inseguro` | `renomeia_com_r`: o nome antigo não existe, o novo tem o conteúdo e o modo 0600; `destino_existe`: os dois arquivos com o conteúdo de antes; `link_simbolico`: o link e o alvo intactos |
| `conferenciaDaCopiaNaoMudaNada` | `regular_do_dono`, `link_simbolico` (link com nome do padrão para uma cópia), `ausente` | pasta das cópias | `QCOMPARE` de `<ok>` ou do código: `<ok>`, `copia.arquivo_inseguro`, `copia.ausente` | a pasta lista os mesmos nomes de antes, e o arquivo tem o conteúdo de antes |
| `remocaoNaoSegueLinkSimbolico` (nome do plano) | sem linhas | arquivo regular `alvo.txt` fora da pasta; na pasta, um link com nome do padrão para ele | `QCOMPARE` do código: `copia.arquivo_inseguro` | o link e o alvo existem, o alvo com o conteúdo de antes |
| `remocaoSoDeArquivoRegularDoDono` (nome do plano) | `regular_do_dono`; `diretorio` (subpasta com nome do padrão); `fifo` (`mkfifo` com nome do padrão); `fora_do_padrao` (arquivo regular `notas.txt`); `ausente`; `hardlink_nao_remove` (cópia gravada e um segundo vínculo dela, por `link`, com outro nome do padrão) | pasta das cópias | `QCOMPARE` de `<ok>` ou do código: `<ok>`, `copia.arquivo_inseguro`, `copia.arquivo_inseguro`, `copia.nome_fora_do_padrao`, `copia.ausente`, `copia.arquivo_inseguro` | `regular_do_dono`: o arquivo sumiu; as outras: as entradas existem como antes |

Arquivo de outro dono não se monta sem root: fica pela leitura do diff, com a mesma regra de `conferirRegularDoDono` (seção 12).

### 2.4 R7a e G7a

- **R7a:** os cinco slots e as cinco entradas de CMake; as quatro funções declaradas, com esboço: a listagem devolve vetor vazio, as outras três devolvem `copia.nao_implementado` (E11). Esperado: **15 linhas vermelhas pela primeira asserção** (1 + 4 + 3 + 1 + 6), o resto verde, nenhuma nascida verde.
- **G7a:** o código e os átomos da 2.2, sem mudar teste; o CI do G mostra os 17 mutantes da cópia mortos (M3 e M4 inclusive). Pisos na seção 8.

### 2.5 Parte 7a2 (Mid): ressalvas da revisão de segurança do G7a (decisão do CTO, 08/12/2026)

Revisão do Narciso sobre o G7a (`7accd78`): sem achado bloqueante, dez itens. **Não muda assinatura pública:** `listarCopias`, `conferirCopia`, `renomearCopiaComR` e `removerCopia` ficam como estão, com os mesmos códigos; o R7b, que corre sobre `7accd78`, não é afetado. A 7a2 entra depois do G7b, ou antes dele se o main preferir, sem tocar arquivo da 7b. Arquivos: `src/mid/include/nl/mid/persistencia/arquivo_copia.h`, `src/mid/persistencia/arquivo_copia.cpp`, `tests/unit/mid/persistencia/tst_arquivo_copia.cpp`; no G, os dois arquivos de piso. As âncoras M3 e M4 continuam com contagem 1.

| Item | Decisão | Onde |
|---|---|---|
| 1 (média) renomeação e conferência sem prova de não regular e de segundo vínculo | par R7a2/G7a2, linhas de cobertura | abaixo |
| 2 (média-baixa) cabeçalho sem `copia.leitura`, `copia.sem_espaco`, o `fsync` depois da mudança e a regra de um vínculo | só texto, no G7a2 | comentários de `arquivo_copia.h` das quatro funções |
| 3 (baixa-média) nome de destino não conferido | só código, no G7a2, sem linha (emenda do R7a2b) | átomo `nomeComR`, com o item 8; a conferência fica como defesa, com comentário de quando dispararia (`textoDoInstanteUtc` com ano fora de quatro dígitos), mas não se alcança pela função pública: o nome chamado já foi lido sem R, e todo `time_point` representável do `system_clock` em ns (1677 a 2262) dá ano de quatro dígitos. Vai ao aceite do Narciso sem prova de unidade |
| 4 (baixa-média) `O_RDONLY` na conferência (modo 000 nunca sai; FIFO ou dispositivo aberto de verdade) | par R7a2/G7a2 | `O_PATH | O_NOFOLLOW | O_CLOEXEC`; o `fstat` vale no descritor `O_PATH`, e um link aberto assim é o próprio link (`S_IFLNK`), que cai em `copia.arquivo_inseguro` como hoje; o `ELOOP` deixa de existir nesse caminho |
| 5 (baixa) ENOENT no meio vira `copia.gravacao` ou `copia.arquivo_inseguro` | só código, no G7a2, sem linha | ENOENT do `renameat2`, do `unlinkat` e do `fstatat` de `mesmaEntrada` vira `copia.ausente`; a corrida não se monta em unidade, e a mudança só troca o código de um erro que já é erro |
| 6 (baixa) comentário "nada entre `mesmaEntrada` e o `renameat2`" falso | só código, no G7a2 | a conversão do nome novo para `std::string` sai para antes de `mesmaEntrada` |
| 7 (baixa) `bad_alloc` pula o `closedir` | só código, no G7a2 | `std::unique_ptr<DIR, decltype(&closedir)>`; sem teste (a falta de memória não se simula em unidade) |
| 8 (baixa, NF-32) `renomearCopiaComR` com cinco assuntos | só código, no G7a2, com o item 3 (emenda do R7a2b) | `nomeComR(const QByteArray& nome, std::chrono::system_clock::time_point saida) -> std::expected<QByteArray, Erro>`: monta o nome e exige `lerNomeDaCopia(novo)` com `saidaDoAnterior` presente; senão `copia.nome_fora_do_padrao` |
| 9 (baixa) janela residual só na ordem | só comentário, no G7a2 | acima de `renomearCopiaComR` e de `removerCopia`: a janela entre o último `fstatat` e a chamada, pasta 0700 do dono, decisão 12 desta ordem e ADR-0010 do passo 13 |
| 10 (baixa, doc) linha velha e o M3 em `AUDITORIAS.md:119` e na ADR-0009 (`:86`) | linha da ordem corrigida aqui (seção 1); o resto ao passo 13 | `AUDITORIAS.md` e a ADR-0009 mudam quando a NL-I.434 fechar, depois do aceite do Narciso (decisão 11) |

**Linhas novas (R7a2), todas em slots que já existem (cada uma conta 1, sem entrada nova de CTest):**

| Slot | Linha nova | Montagem | Primeira asserção (esperado exato) | Depois | No G7a |
|---|---|---|---|---|---|
| `renomeacaoComRNuncaSobrescreve` | `diretorio` | subpasta com nome do padrão sem R | `copia.arquivo_inseguro` | a subpasta segue com o mesmo nome | verde (cobertura) |
| idem | `fifo` | `mkfifo` com nome do padrão sem R | `copia.arquivo_inseguro` | a FIFO segue com o mesmo nome | verde (cobertura) |
| idem | `hardlink_nao_renomeia` | cópia gravada e um segundo vínculo dela, por `link`, com outro nome do padrão | `copia.arquivo_inseguro` | os dois nomes seguem, com o conteúdo de antes | verde (cobertura) |
| idem | ~~`saida_fora_da_faixa`~~ | **retirada no R7a2b** | | | o vermelho do R7a2 vinha de estouro de int64 no auxiliar `instanteUtc` (ano 10000 em ns de `system_clock`, comportamento indefinido), não do código |
| `conferenciaDaCopiaNaoMudaNada` | `diretorio` | subpasta com nome do padrão | `copia.arquivo_inseguro` | a pasta lista os mesmos nomes de antes | verde (cobertura) |
| idem | `hardlink` | cópia gravada e um segundo vínculo dela | `copia.arquivo_inseguro` | idem | verde (cobertura) |
| `remocaoSoDeArquivoRegularDoDono` | `sem_permissao_de_leitura` | cópia gravada e depois `chmod 000` | `<ok>` | o arquivo sumiu | **vermelha** (o `O_RDONLY` do G7a dá EACCES) |

**Prova das cinco de cobertura (molde do 6c1b):** rodam no host, pela trava, sobre a árvore do R7a (`66502d8`), cujo esboço devolve `copia.nao_implementado`: lá ficam vermelhas pela primeira asserção; no G7a, verdes. Os dois resultados vão no relatório. Não é sabotagem: usa o vermelho que já existe.

**`sem_permissao_de_leitura` e o usuário do CI:** root ignora o modo 000 (`CAP_DAC_OVERRIDE`), e a linha ficaria verde no G7a se o teste rodar como root. O executor confere com que usuário os testes de unidade rodam no CI; se for root, a linha fica (ela continua certa), e a prova do vermelho é a do host, como usuário comum, gravada no relatório.

- **R7a2:** as sete linhas; nenhum esboço novo. Esperado: **2 vermelhas pela primeira asserção** sobre o G7a (`saida_fora_da_faixa` e `sem_permissao_de_leitura`), mais as 5 de cobertura provadas sobre o R7a.
- **R7a2b (emenda do CTO, 08/12/2026, depois da parada do G7a2):** commit novo, só teste, sem amend do `fcc0ade`. Em `tests/unit/mid/persistencia/tst_arquivo_copia.cpp`, apaga a linha `saida_fora_da_faixa` do `_data` de `renomeacaoComRNuncaSobrescreve`, o ternário da `saida` (que vira `instanteUtc(2026, 12, 1, 0, 0, 0)` direto) e o ramo `else if` do caso na montagem. Nenhuma linha nova e **nenhum vermelho novo**: não existe entrada pela função pública que leve `nomeComR` a recusar, e uma linha com instante fora do alcance do `system_clock` só testaria o comportamento indefinido do auxiliar. A prova do vermelho de `sem_permissao_de_leitura` fica a do R7a2, já gravada. Pronto quando, sobre `fcc0ade` mais o R7a2b mais o G7a2 completo, todas as linhas de `tst_arquivo_copia` passam no host pela trava e no CI.
- **G7a2:** `nomeComR`, o `O_PATH`, o ENOENT como `copia.ausente`, o `unique_ptr` do `DIR`, a ordem da conversão e os comentários dos itens 2 e 9, sem mudar teste. Pisos na seção 8.

## 3. Parte 7b (Mid): a abertura, o anterior e a pós-troca refeita

### 3.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (as duas frentes, os dois membros de `OperacoesDaMigracao`, `ResumoDaRetencao` e `retencaoNaAbertura`).
- `src/mid/persistencia/leitura_do_estado.h` e `.cpp` (novos, privados): o estado de antes e o plano, movidos de `migracao_banco.cpp` (decisão 6).
- `src/mid/persistencia/trava_da_migracao.h` e `.cpp` (novos, privados): as quatro funções de trava, movidas de `migracao_banco.cpp` (E1).
- `src/mid/persistencia/retencao_abertura.h` e `.cpp` (novos, privados).
- `src/mid/persistencia/migracao_banco.cpp` (só a remoção do que foi movido e os `#include`).
- `src/mid/persistencia/entrada_do_estado.h` e `.cpp` (só tirar `estadoDosCofres` e `cifradaSaiDaMarca` do namespace anônimo e declará-los no cabeçalho, sem mudar o corpo).
- `src/mid/persistencia/troca_do_banco.h` e `.cpp` (só tirar `conferenciaPosTroca` e `registrarResultadoPosTroca` do namespace anônimo e declará-los no cabeçalho, sem mudar o corpo).
- `src/mid/persistencia/adaptadores_copia.h`, `operacoes_copia_banco.cpp` (o adaptador `LimpezaSqlNoReal`, os átomos `dropConferido` e `erroDaLimpeza`, a espera limitada extraída) e `arquivos_da_copia.cpp` (o adaptador `ArquivosDaRetencaoEmDisco`).
- `src/mid/persistencia/CMakeLists.txt` (os `.cpp` novos).
- Testes: `falsa_copia.h`, `tst_retencao_abertura.cpp` (novo), `tst_migracao_banco.cpp` (só a mudança de `operacoesDe` e de `realEmK1` para a `falsa_copia.h`), `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`.
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `arquivo_copia.*` (fechado na 7a), `retencao.{h,cpp}`, `retencao_nome.cpp`, `estado_migracao.*`, `pre_troca.*`, `copia_seguranca.*`, `banco_temporario.*`, `registro_da_migracao.*`, `src/foundation/**`, `tools/**`, `.github/**`.

### 3.2 Contrato

**Frentes novas, em `migracao_banco.h`** (E15 a): métodos que devolvem `Resultado<...>`, sem `noexcept`; a falsa implementa com a mesma assinatura.
- `class LimpezaNoReal { virtual Resultado<void> apagarDoAnterior(const nl::foundation::sql::Ddl& apagar, nl::foundation::sql::LugarAnterior lugar, int versaoAnterior) = 0; };`
- `class ArquivosDaRetencao { virtual Resultado<std::vector<QByteArray>> listarCopias() = 0; virtual Resultado<void> conferirCopia(const QByteArray& nome) = 0; virtual Resultado<QByteArray> renomearComR(const QByteArray& nome, std::chrono::system_clock::time_point saida) = 0; virtual Resultado<void> removerCopia(const QByteArray& nome) = 0; };` (`conferirCopia`: S5; o adaptador real chama a função `conferirCopia` da 7a.)
- `OperacoesDaMigracao` ganha, por último, `LimpezaNoReal& limpeza;` e `ArquivosDaRetencao& retencao;`. O `operacoesDe` muda junto.
- `struct ResumoDaRetencao { int anterioresApagados = 0; int resultadosGravados = 0; int retidos = 0; int anterioresSemCopia = 0; int copiasRenomeadas = 0; int copiasRemovidas = 0; int copiasGuardadas = 0; int copiasIgnoradas = 0; };` (os três últimos ficam 0 até a 7c).
- `[[nodiscard]] std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, ObservadorDaMigracao& observador);` Quem a chama na abertura, antes de `migrarBanco`, é a composição do 8a.

**Extrações, sem mudar texto (decisão 6 e E1):**
- Para `leitura_do_estado.{h,cpp}`, no namespace `nl::mid::persistencia`: o alias `Passo`, `recusaDe`, `EstadoDeAntes`, `LeituraDoReal`, `MarcasDosLugares`, `restoNoTrabalho`, `lerMarcaDoLugar`, `lerVersaoETabelasDoReal`, `lerMarcasDosLugares`, `decidirEstadoDeAntes`, `lerEstadoDeAntes` (`migracao_banco.cpp:29-241`) e `planoDaMigracao` (`:309-342`).
- Para `trava_da_migracao.{h,cpp}`: `soltarTravaNaExcecao` (`:61`), `travarMigracao` (`:71`), `soltarTravas` (`:84`) e `soltarTravasNaExcecao` (`:101`).
- Os auxiliares públicos (`entradasDoCatalogo`, `nomesDasTabelas`) já vêm de `catalogo_copia_produto.h`. Os testes do 6a ao 6c provam que nada mudou.

**Átomos (NF-32, E5), em `retencao_abertura.cpp`, na ordem do fluxo:**
1. `retencaoNaAbertura`: `operacoes.conexao.travar(Trava::BaseDoMigrador)` (só a base; decisão 5); o corpo; a base sai em todo caminho, inclusive com exceção, **por** `soltarTravaNaExcecao` de `trava_da_migracao.h` (T3). O primeiro erro sai na hora.
2. Corpo, leitura: `bancoDaConexaoReal()` (o nome que `lerEstadoDeAntes` recebe); `lerEstadoDeAntes(operacoes, produto, banco, eventoLocal)`, com um `EventoDaMigracao` local que não vai a lugar nenhum; a recusa (`RecusaDaMigracao`) sai como o `Erro` dela (`.erro`). Com algum lugar ocupado, ou com alguma cópia a decidir (7c), `operacoes.estado.agoraDoServidor()` uma vez (já devolve os segundos UTC em `qint64`; o `instanteDaLinha` fica dentro do adaptador, emenda 3.6).
3. Corpo, **fase 1, pós-troca antes de tudo** (E4; plano, seção 2, P7): `refazerPosTroca` para cada lugar `AConferir`, primeiro e depois segundo.
4. Corpo, **fase 2, os lugares**: `cifradaDoLugar` = `cifradaSaiDaMarca(produto, marca do lugar, versaoDoReal)` para cada lugar (E14); `estadoDosCofres(operacoes.cofres, cifradaPrimeiro || cifradaSegundo)` uma vez, como em `conferirLugares`; nunca `EmDia` fixo. Depois, `decidirLugar` para o primeiro lugar e para o segundo, com a situação lida no passo 2.
5. `decidirLugar(...)`, por `switch` sem `default` sobre `SituacaoDoLugar`: `Livre` e `AConferir`, nada (a fase 1 já tratou); `Guardado`, `prazoDoAnterior(*marca.troca, marca.resultado, cifradaDoLugar, cofres, agora do servidor)` e, se `sai`, `limparAnterior` (a marca de um lugar `Guardado` sempre tem `troca`: `marcaCompleta`, `estado_migracao.cpp:39-42`); `Retido`, soma em `retidos`; `LimpezaInterrompida`, `limparAnterior` sem prazo (ele já venceu antes da morte, P8).
6. `refazerPosTroca(...)` (decisão 7): só se a versão do real é igual à `versaoNova` da marca e ao N do binário (a regra 3 de `estadoDoBanco` já garante a `versaoNova` menor ou igual à do real); senão, nada. Plano por `planoDaMigracao(produto, k, catalogoDeCopiaDaVersao(produto, k), lugar)`, `conferenciaPosTroca(operacoes.origem, plano, produto)` e `registrarResultadoPosTroca(operacoes.trocaNoReal, lugar, resultado)`; soma em `resultadosGravados` e, se `Retido`, em `retidos`.
7. `conferirAntesDoDrop(operacoes, dona) -> Resultado<void>` (S1, S2, E2): `possuiABase()` verdadeiro, senão `migracao.trava_perdida`; e `bancoDaConexaoIgualADona(operacoes, dona)`, átomo local deste arquivo (o banco da conexão igual à dona da marca), senão `migracao.banco_trocado` (emenda 3.6; não há função de `pre_troca.h` a chamar). Chamado **antes de cada DROP**, de dados e da marca, e **antes do R**.
8. `limparAnterior(...)`: só a sequência `preVooDaCopia`, `apagarDadosDoAnterior`, `renomearCopiaDoAnterior`, `apagarMarcaDoAnterior`; soma em `anterioresApagados` no fim.
9. `preVooDaCopia(...)` (S5, decisão 13): `listarCopias()`; acha o nome da marca, ou o mesmo nome com R (morte depois do R); `conferirCopia` nele. Sem nenhum dos dois, ou com `copia.arquivo_inseguro`: o lugar fica como está, sem DROP nem R, soma em `anterioresSemCopia`, e a abertura segue para o outro lugar (a retenção não para por um lugar). Outro erro sai na hora.
10. `apagarDadosDoAnterior(...)`: `literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar)`, todos menos o último; para cada um cuja tabela (`tabelaDoLiteral`) está entre as tabelas do real lidas no passo 2, `conferirAntesDoDrop` e `apagarDoAnterior(literal, lugar, k)`; depois do primeiro DROP, o observador recebe `P8` (o passo 9 mata ali).
11. `renomearCopiaDoAnterior(...)`: se o pré-voo achou o nome sem R, `conferirAntesDoDrop` e `renomearComR(nome, operacoes.tempo.agora())` (relógio **local**, só para o arquivo; ressalva d do Narciso), soma em `copiasRenomeadas`; se achou com R, nada.
12. `apagarMarcaDoAnterior(...)`: o último literal; `conferirAntesDoDrop` e `apagarDoAnterior`.
13. `tabelaDoLiteral(const sql::Ddl&) -> Resultado<QByteArray>` (cópia do texto, sem vista sobre temporário; emenda 3.7, T7): o texto depois de `DROP TABLE `. Vale pelo formato que `conferirLiteraisDoAnterior` já garante no passo 0 (6c1); texto fora dele é `copia.catalogo_invalido`.

**Adaptadores reais:**
- `LimpezaSqlNoReal final : public LimpezaNoReal`, em `operacoes_copia_banco.cpp`, sobre o executor da conexão do app e com o catálogo do produto: antes de qualquer ida ao servidor, o átomo puro `dropConferido(apagar, k, lugar, produto)` exige que o texto seja exatamente um dos literais de `literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar)`; senão `migracao.ddl_fora_da_lista`. Depois, o DROP pela espera limitada: o átomo `executarComEsperaLimitada(Executor&, const Ddl&, nl::base::Erro (*mapear)(const nl::base::Erro&)) -> Resultado<void>` (assinatura do G7b aceita, emenda 3.7, T4; `mapear` é `erroDaTroca` ou `erroDaLimpeza`) sai de `TrocaSqlNoReal` (`:406-425`) levando junto, sem mudar, o `SET SESSION lock_wait_timeout = 30`, o `semTextoDoServidor`, o `restaurarEsperaNaExcecao`, o `try/catch` T3 e o `SET SESSION lock_wait_timeout = DEFAULT` (E15 b); `TrocaSqlNoReal` e `LimpezaSqlNoReal` o usam (L-17). A expiração (`sql.espera_esgotada`) vira `migracao.limpeza_ocupada` ("outra conexão está usando o banco; a limpeza do original guardado fica para a próxima abertura") pelo átomo `erroDaLimpeza`, gêmeo de `erroDaTroca`. A composição real é do 8a.
- `ArquivosDaRetencaoEmDisco final : public ArquivosDaRetencao`, em `arquivos_da_copia.cpp`, sobre a `PastaCopias`: chama as funções da 7a, `conferirCopia` inclusive (a da 7a, como diz a frente acima), sem lógica própria.

### 3.3 Testes

**A falsa, só opt-in ou sem efeito nos testes de hoje:**
- `FalsaOperacoes` implementa `LimpezaNoReal`: grava `real:drop:<texto>`; falha `real:drop` para literal de dados e `real:drop_marca` para o da marca; sem falha, tira do real a tabela do texto e, se é a marca, zera `marcaPrimeiro` ou `marcaSegundo`.
- `FalsaOperacoes` implementa `ArquivosDaRetencao` sobre o mapa `arquivos`: `arquivo:listar` (os nomes do mapa, em ordem); `arquivo:conferir:<nome>` (ausente no mapa é `copia.ausente`); `arquivo:renomear:<de>:<para>` (o nome novo pela regra da 7a); `arquivo:remover:<nome>`; chaves de falha iguais aos prefixos; `std::set<QByteArray> removerInseguro` (devolve `copia.arquivo_inseguro` e não remove).
- Ganchos novos: `bool trocaGravaInstante` (a gravação dos dados da troca põe `agoraSegundosUtc` em `troca_em`, como o `UTC_TIMESTAMP()` do servidor; desligado, fica o nulo de hoje, e a marca sem `troca` é `migracao.estado_inconsistente` na leitura seguinte, por `marcaCompleta`; por isso o `anteriorGuardado` o liga); `std::optional<std::chrono::system_clock::time_point> agoraLocal` (quando presente, `agora()` o devolve no lugar de `instanteFixo()`); `bool posseCaiDepoisDoPrimeiroDrop` e `bool conexaoMudaDepoisDoPrimeiroDrop` (depois do primeiro `real:drop:` no diário, `possuiABase` devolve falso, ou `bancoDaConexaoReal` devolve `outro_banco`).
- `operacoesDe` e `realEmK1` mudam de `tst_migracao_banco.cpp` para `falsa_copia.h`, com o que eles usam, sem mudar texto.
- Ajudantes de teste em `falsa_copia.h`: `textoDoAnterior(const std::expected<ResumoDaRetencao, Erro>&)` dá `apagados=%1 gravados=%2 retidos=%3 semcopia=%4 renomeadas=%5` ou o código do erro; `anteriorGuardado(Mundo&)`: `realEmK1`, `trocaGravaInstante`, `agoraSegundosUtc` = T0 (os segundos de `instanteFixo()`), `migrarBanco` até `migrado` (anterior no lugar 1), e o diário limpo; `doisAnterioresGuardados(Mundo&)`: a montagem do `segundo_lugar` de `trocaUsaOLiteralDoPar` (`tst_migracao_banco.cpp:1605`), com `trocaGravaInstante`, o lugar 1 com troca em T0 e o lugar 2 com troca em T0 + 1 h (E7); `cifradaQueSai(produto)`: o mesmo produto com a coluna `nome` de `t_itens` marcada `cifrada` na versão 1 e ausente na versão 2 (se o catálogo de teste não permitir isso sem mudar o `catalogoDaVersao(1)` que o estado lê, a linha que o usa volta ao CTO).

**`tst_retencao_abertura` (novo, cada slot entrada nova de CTest). Em todas as linhas, a primeira asserção é o `QCOMPARE` de `textoDoAnterior(resultado)`. L1 = `instanteFixo()` + 48 h (E14).**

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `limpezaNaOrdemDadosArquivoMarca` (nome do plano) | `um_lugar` (`anteriorGuardado`); `dois_lugares` (`doisAnterioresGuardados`, servidor em T0 + 49 h); `trava_perdida_nao_apaga` (`posseDaBase` falso desde o início); `posse_cai_entre_drops` (`posseCaiDepoisDoPrimeiroDrop`); `banco_trocado_entre_drops` (`conexaoMudaDepoisDoPrimeiroDrop`) | servidor em T0 + 48 h (salvo `dois_lugares`); local L1 | `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1`; `apagados=2 gravados=0 retidos=0 semcopia=0 renomeadas=2`; `migracao.trava_perdida`; `migracao.trava_perdida`; `migracao.banco_trocado` | `um_lugar`: todo `real:drop:` de dados < `arquivo:renomear:` < `real:drop:DROP TABLE nl_ant_marca`; `dois_lugares`: a sequência inteira do lugar 1 antes da do lugar 2; o nome novo é o da marca com `-R` e L1; nenhuma tabela do lugar no real; `travas` vazio. `trava_perdida_nao_apaga`: nenhum `real:drop:` nem `arquivo:renomear:`; as duas de "entre drops": exatamente um `real:drop:` e nenhum `arquivo:renomear:` |
| `morteNaLimpezaRefazComRConservador` (nome do plano) | `morte_antes_do_r` (falha `arquivo:renomear` na primeira abertura), `morte_depois_do_r` (falha `real:drop_marca` na primeira) | `anteriorGuardado`; servidor em T0 + 48 h; primeira abertura com local L1; segunda, sem falhas, com local L1 + 1 h | o resumo da **segunda** abertura: `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1` e `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=0` | na segunda: nenhum `real:drop:` de dados, só o da marca; `morte_antes_do_r`: o R do nome é L1 + 1 h (mais tarde que o real, conservador); `morte_depois_do_r`: nenhum `arquivo:renomear:` |
| `posTrocaSemResultadoRefeitaNaAbertura` | `aprovada`; `divergente` (o teste muda, direto na falsa, o valor de uma linha de `nl_ant_t_itens` depois do `anteriorGuardado`); `binario_mais_novo_nao_confere` (E9: marca (1, 2) e real em 2 pelo `anteriorGuardado`; a abertura recebe o produto de três versões do `k2_de_n3`, `tst_migracao_banco.cpp:975-1000`, cujo N é 3) | `anteriorGuardado`; a coluna do resultado da marca volta a nulo; servidor em T0 + 1 h | `apagados=0 gravados=1 retidos=0 semcopia=0 renomeadas=0`; `apagados=0 gravados=1 retidos=1 semcopia=0 renomeadas=0`; `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0` | `real:resultado:primeiro:aprovada` e `real:resultado:primeiro:retido`, cada um antes de qualquer `arquivo:listar`; na terceira, nenhum `real:resultado:` e nenhum `origem:transacao:inicio` |
| `prazoDoAnteriorNaAbertura` | `anterior_47h59_fica` (servidor T0 + 48 h menos 1 s); `anterior_48h_sai` (T0 + 48 h); `pelo_servidor_nao_pelo_local` (servidor T0 + 1 h, local + 100 h); `retido_fica_e_conta` (resultado 2, servidor T0 + 100 h); `marca_alheia_nao_apaga` (a dona da marca vira `outro_banco`); `servidor_atras_nao_remove` (servidor T0 menos 1 h); `cofre_atrasado_nao_apaga` (E3: produto `cifradaQueSai`, `cofreAtrasadoResposta` verdadeiro, servidor T0 + 100 h); `citada_ausente_nao_apaga` (S5: o arquivo da marca sai do mapa da falsa, servidor T0 + 100 h) | `anteriorGuardado` | `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0`; `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1`; `apagados=0 ...` (zeros); `apagados=0 gravados=0 retidos=1 semcopia=0 renomeadas=0`; `migracao.anterior_alheio`; zeros; zeros; `apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0` | nas que ficam, nenhum `real:drop:` e nenhum `arquivo:renomear:`; `cofre_atrasado_nao_apaga`: `cofres:atrasado` no diário |

**`tst_adaptadores_copia`, dois slots novos, sem linhas, cada um com uma `QCOMPARE` só das respostas juntadas por espaço:**
- `dropDoAnteriorSoComOLiteralDaVersao`: `dropConferido` sobre `catalogoDeTeste()` (S12) com, na ordem, o primeiro DROP de `kApagarPrimeiro` com a chave (1, primeiro); o DROP da marca de `kApagarPrimeiro` com a mesma chave; o primeiro de `kApagarSegundo` com a chave (1, primeiro); o RENAME de S12 do lugar 1 e banco 1; `DROP TABLE t_itens`; o primeiro de `kApagarPrimeiro` com a chave (2, primeiro). Esperado: `sim sim nao nao nao nao`.
- `esperaDoDropViraLimpezaOcupada`: `erroDaLimpeza` sobre `sql.espera_esgotada` e sobre `sql.execucao`. Esperado: `migracao.limpeza_ocupada sql.execucao`.

### 3.4 R7b e G7b

- **R7b:** a falsa, os ajudantes e a mudança de `operacoesDe` e `realEmK1`; o executável novo e as entradas de CMake; as frentes, os membros e `ResumoDaRetencao` declarados; `retencaoNaAbertura` como esboço que devolve `migracao.nao_implementado` sem tocar frente; `dropConferido` como esboço que devolve sucesso; `erroDaLimpeza` como esboço que devolve o erro como veio; os adaptadores reais declarados com corpo que devolve `migracao.nao_implementado`. `migracao_banco.cpp` sem mudança. Esperado: **20 linhas vermelhas pela primeira asserção** (5 + 2 + 3 + 8 em `tst_retencao_abertura`, 1 + 1 em `tst_adaptadores_copia`), o resto verde, nenhuma nascida verde.
- **G7b:** as extrações, os átomos, os adaptadores e os cabeçalhos privados, sem mudar teste. Pisos na seção 8.

### 3.5 Emenda da 7b: a falsa e as fixtures (parada do executor do R7b, decisão do CTO, 08/12/2026)

O executor parou antes de escrever: a falsa e duas fixtures da 3.3 não montam o que a ordem pede. Decisão: **opção 1 do executor, com um ajuste na fixture dos dois lugares**. Este texto vale sobre a 3.3 onde divergir.

1. **A falsa lê a marca do real como o adaptador real a lê.** Hoje `aplicarTroca` leva ao real a linha de 8 colunas da `nl_restauro_marca` (id, valor, dona, versao_anterior, versao_nova, troca_em, nome_da_copia, resultado_pos_troca), e `lerMarca` a devolve assim; `marcaDaLinha` (`entrada_do_estado.cpp:167`) espera as 6 colunas do SELECT do adaptador (dona, versao_anterior, versao_nova, troca_em, nome_da_copia, resultado_pos_troca). No R7b, `lerMarca` da falsa passa a devolver **sempre** a projeção das 6 colunas, na ordem do SELECT, quando a linha guardada tem 8; linha guardada com 6 (as fixtures montadas à mão de hoje) sai como está. Medido pelo executor: as suítes de hoje seguem verdes com a conversão sempre ligada (137, 98, 40, 32, 36, 37). Não é opt-in porque é fidelidade ao adaptador, não comportamento novo.
2. **`trocaGravaInstante` fica como a 3.3 diz**: desligado por padrão, ligado pelo `anteriorGuardado` e pelo `doisAnterioresGuardados`. Sem ele, a marca sai com `troca_em` nulo e a leitura seguinte é `migracao.estado_inconsistente` por `marcaCompleta`, como o executor mediu; com ele, o ciclo fecha (migrado, depois nada a migrar).
3. **Pré-condição dos ajudantes, antes da primeira asserção:** `anteriorGuardado` e `doisAnterioresGuardados` conferem com `QVERIFY2` que `migrarBanco` deu `migrado` e que uma leitura do estado por `estadoDoBanco`, feita pelo próprio ajudante com as marcas da falsa, não é erro. No R7b, cada uma das 18 linhas de `tst_retencao_abertura` tem de falhar **no `QCOMPARE` do resumo**, e não no ajudante; o relatório do R mostra a linha e a asserção de cada uma.
4. **`doisAnterioresGuardados`, troca da descrição da 3.3:** produto de três versões com S23 (o do `segundo_lugar` de `trocaUsaOLiteralDoPar`), real em 2, e o lugar 1 ocupado por uma marca montada como em `umLugarOcupadoComN3`, com três mudanças: (a) a marca do lugar 1 fica **(k = 1, N = 2)**, que é o que a regra 4 de `estadoDoBanco` exige da marca mais antiga diante da troca (2, 3) que vem depois (k da recente maior ou igual ao N da antiga); (b) o nome da cópia da marca deixa de ser `copia_x`: é `nomeDaCopia(instanteFixo() - 24 h, 0x1111111111111111ULL).texto().toLatin1()`, e o arquivo com esse nome é posto no mapa `arquivos` da falsa; (c) `troca_em` do lugar 1 é T0 menos 1 h, e a migração (2, 3) grava o lugar 2 com T0 (`trocaGravaInstante`). A fixture `umLugarOcupadoComN3` de hoje não muda.
5. **Os DROP dos dois lugares na abertura de `dois_lugares`:** `literaisDoDropDoAnterior` casa a versão exata (`copia_troca.cpp:259`), e o produto de S23 só tem os DROP do par (2, 3). O produto que a linha passa a `retencaoNaAbertura` (só a ela; a migração do ajudante usa o de S23 como está) leva em `dropsDoAnterior` a união de `conjuntoDoPar({1, 2}, false).dropsDoAnterior` e `conjuntoDoPar({2, 3}, false).dropsDoAnterior`: k = 1 e k = 2, nos dois lugares. Na abertura não há validação de catálogo, então a união não passa pelo passo 0. Servidor em T0 + 49 h: os dois lugares vencem. Esperado da linha, sem mudança: `apagados=2 gravados=0 retidos=0 semcopia=0 renomeadas=2`, com a sequência inteira do lugar 1 (os DROP de `kApagarPrimeiro`, o R do arquivo da marca do lugar 1, o DROP de `nl_ant_marca`) antes da do lugar 2.
6. **`cifradaQueSai` é produto só da abertura.** A migração recusa um catálogo com coluna cifrada que sai (`copia.coluna_cifrada_removida`, validação do passo 1), então o `anteriorGuardado` da linha `cofre_atrasado_nao_apaga` migra com o produto de teste normal, e só `retencaoNaAbertura` recebe `cifradaQueSai(produto)`. **O esperado não muda:** `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0`, com `cofres:atrasado` no diário e nenhum `real:drop:` nem `arquivo:renomear:`.

Contagens, vermelhas e pisos da 7b não mudam (20 vermelhas; +32).

### 3.6 Emenda da 7b: a guarda antes do DROP (parada do executor do G7b, decisão do CTO, 08/12/2026)

O átomo 7 da 3.2 citava `conferirBancoDoReal` "de `pre_troca.h`", mas ela é do namespace anônimo de `pre_troca.cpp:77`, recebe `DadosDoPasso2`, e os textos dos dois erros (`pre_troca.cpp:23-29`) dizem "antes da troca; nada foi trocado", o que é falso na limpeza. A 3.1 segue proibindo `pre_troca.*`. Este texto vale sobre a 3.2 onde divergir.

1. **Guarda local, em `retencao_abertura.cpp`, três átomos:** `erroTravaPerdidaNaLimpeza()` = `Erro{"migracao.trava_perdida", nullopt, "a abertura perdeu a trava do banco durante a limpeza do original guardado; nada mais foi apagado"}`; `erroBancoTrocadoNaLimpeza()` = `Erro{"migracao.banco_trocado", nullopt, "a conexão mudou de banco durante a limpeza do original guardado; nada mais foi apagado"}`; `bancoDaConexaoIgualADona(OperacoesDaMigracao&, const QByteArray& dona) -> Resultado<void>`: `operacoes.conexao.bancoDaConexaoReal()`, erro de leitura sai como veio, diferente da `dona` dá `erroBancoTrocadoNaLimpeza()`. `conferirAntesDoDrop` chama `operacoes.posse.possuiABase()` (só a base: a abertura não segura o restauro, então `conferirPosseDasTravas` não serve), erro sai como veio, falso dá `erroTravaPerdidaNaLimpeza()`; depois `bancoDaConexaoIgualADona`. Os códigos são os que a 3.3 espera; nenhum esperado de teste muda.
2. **L-17:** a comparação de `bancoDaConexaoIgualADona` é gêmea da de `conferirBancoDoReal` (`pre_troca.cpp:77`). Comentário acima do átomo novo nomeia a gêmea, para que uma correção numa vá à outra. Não se extrai átomo comum agora: a parte comum é uma leitura e uma comparação, os textos diferem pelo momento, e extrair exigiria abrir `pre_troca.*`, fechado e verde desde o 6c2. Fica registrado como candidato da onda final de atomização (lei de atomizar), não deste G.
3. **Recusadas:** a opção 1 do executor (exportar de `pre_troca.h`: abriria arquivo fechado e levaria à limpeza o texto "nada foi trocado") e a 3 (`conferirRealComoNoPasso2`: relê a versão do real, pede o k e o catálogo, e não é o que S1/S2 conferem).
4. **As três divergências menores, confirmadas:** (a) `agoraDoServidor()` já devolve `qint64`; o átomo 2 da 3.2 foi corrigido, nada a aplicar; (b) o reler das marcas (E8) é da 7c (4.2); na 7b a fase 2 usa as situações lidas no passo 2, sem reler, e é isso que dá `retidos=1` em `divergente` (a fase 1 conta o `Retido` uma vez; relida, a marca contaria de novo); (c) `ArquivosDaRetencaoEmDisco::conferirCopia` chama a `conferirCopia` da 7a; a linha dos adaptadores reais da 3.2 foi corrigida.

### 3.7 Emenda da 7b: R7b3 e G7b2 (revisões do G7b `ceecdf3`, decisão do CTO, 08/12/2026)

O G7b não entra. Antes do G7b2 vem o R7b3 (só teste, commit novo, sem amend); o G7b2 não muda teste. A 3.1 vale para os dois, sem arquivo novo.

**R7b3, duas linhas novas em slots que já existem (cada uma conta 1), um gancho opt-in novo na falsa:**
- Gancho `bool copiaSomeDepoisDoPrimeiroDrop`: depois do primeiro `real:drop:` no diário, o nome citado pela marca (com ou sem R) sai do mapa `arquivos`. Desligado, nada muda.
- `limpezaNaOrdemDadosArquivoMarca`, linha `copia_some_entre_drops`: `anteriorGuardado`, servidor T0 + 48 h, local L1, o gancho ligado. Primeira asserção: `apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0`. Depois: exatamente um `real:drop:`, nenhum `arquivo:renomear:`, `travas` vazio. Vermelha sobre o G7b (`ceecdf3`, que segue apagando e chama o R sobre arquivo ausente).
- `morteNaLimpezaRefazComRConservador`, linha `interrompida_com_cofre_atrasado_fica`: `anteriorGuardado`; primeira abertura com o produto normal, servidor T0 + 48 h, local L1, falha `arquivo:renomear`; segunda abertura, sem falhas, com `cifradaQueSai(produto)` e `cofreAtrasadoResposta` verdadeiro. Primeira asserção, o resumo da segunda: `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0`. Depois, na segunda: nenhum `real:drop:` nem `arquivo:renomear:`, e `cofres:atrasado` no diário. Vermelha sobre o G7b (a `LimpezaInterrompida` vai direto a `limparAnterior`).
- Esperado do R7b3: **2 vermelhas pela primeira asserção**, o resto como no G7b. Quem roda: no contêiner do CI ou no build Flatpak, pela trava (o host não linka `operacoes_copia_banco.cpp` sem `mysql.h`), com o T1 ainda quebrado; se o T1 impedir o link, o R7b3 roda sobre `ceecdf3^` mais o G7b com só o T1 restaurado, e o relatório diz qual árvore.

**G7b2, escopo fechado:**
1. **T1 (bloqueante):** restaurar `TrocaSqlNoReal::TrocaSqlNoReal` e `TrocaSqlNoReal::executarTroca` de `ceecdf3^`, com uma única diferença: o trecho da espera vira `executarComEsperaLimitada(executor_, renomear, erroDaTroca)` depois de `renomearConferido`. Pronto quando o diff das duas funções contra `ceecdf3^` mostra só essa troca, e `operacoes_copia_banco.cpp` compila e linka num ambiente com `mysql.h` (contêiner do CI ou Flatpak, pela trava), com `tst_adaptadores_copia` e `tst_migracao_banco` verdes lá. O log dessa rodada vai anexo ao relatório (T10).
2. **S1, sem mudança de código, janela registrada:** a conexão é aberta sem reconexão (`opcoes_sessao.cpp:21`, `MYSQL_OPT_RECONNECT` desligado), então a perda da trava entre a guarda e o DDL só acontece com a sessão morta, e aí o DDL falha na mesma sessão; trocar de banco só pela própria conexão, que nada faz entre os dois. Mover a guarda para dentro de `executarComEsperaLimitada` mudaria a frente `LimpezaNoReal` e a falsa. Comentário acima de `LimpezaSqlNoReal::apagarDoAnterior` diz isso; a janela vai à ADR-0010 do passo 13 e ao aceite do Narciso.
3. **S2:** `conferirAntesDoDrop(operacoes, dona, nomeAtual)` confere posse, banco e, por último, `operacoes.retencao.conferirCopia(nomeAtual)` (o nome sem R antes do R, o com R depois). `copia.ausente` ou `copia.arquivo_inseguro` ali param o lugar: nenhum DROP nem R a mais, soma em `anterioresSemCopia`, e a abertura segue para o outro lugar. Outro erro sai na hora.
4. **S3 contra T5: vale S3.** `copia.ausente` do `conferirCopia` do pré-voo é o mesmo que o nome não achado: o lugar fica, soma em `anterioresSemCopia`, a abertura segue. É o que o átomo 9 já diz ("sem nenhum dos dois, o lugar fica"); abortar travaria o outro lugar por uma corrida no arquivo de um.
5. **S5 = T3:** em `dropConferido`, `if (!literais) return std::unexpected(literais.error());`.
6. **T2 e T9 (NF-32):** `corpoDaRetencao` só encadeia `lerAgoraSeOcupado`, `fase1PosTroca`, `fase2Cofres` (cifrada dos lugares e `estadoDosCofres`) e `decidirLugares`; `acharCopiaCitada(nomes, nomeDaMarca) -> std::optional<QByteArray>` sai de `preVooDaCopia`, pura.
7. **S6, conformidade com a DA-3.1d.10, não decisão nova:** `LimpezaInterrompida` passa pela mesma conferência de cofre do `Guardado` (cifrada do lugar e `cofres` diferente de `EmDia`: o lugar fica, nada a mais), sem o prazo, que já venceu (P8).
8. **T6:** não se mexe agora; `estado_migracao.*` segue fechado (3.1). Comentário acima da cópia em `retencao_abertura.cpp` nomeia as quatro gêmeas; o main registra a unificação como item da onda final de atomização.
9. **T8:** `adaptadores_copia.h:50` sem o espaço antes do ponto; `:40` revisado igual.

**S4 não é lei quebrada nem decisão do líder.** A forma T3 (ordem do 6a, linha 138) manda exatamente isto: a secundária engolida no `try` aninhado da volta, só ela, e a primária repropagada pelo `throw;` do chamador. `restaurarEsperaNaExcecao` e `soltarTravaNaExcecao` cumprem: os dois chamadores fazem `throw;`. A forma (b) da revisão é equivalente e não se aplica. Nada muda.

Pisos da 7b com o R7b3: +34, 22 vermelhas no total do par; seção 8.

### 3.8 Destino dos achados das revisões do G7b2 `adf0191` (decisão do CTO, 08/12/2026)

Nenhum achado reabre o G7b2: ele cumpriu o escopo fechado da 3.7. Este texto vale sobre a 4.1, a 4.4, a 5.1, a 5.2, a 5.3, a 5.4, a seção 7 e as linhas 7c e 7d da seção 8 onde divergir. Nenhum código de erro novo.

**S-1 (Média): conteúdo da cópia, na 7c. Bloqueia.** Hoje um arquivo truncado com nome, dono e vínculo certos passa a guarda, e o DROP apaga o anterior; os dados em N seguem vivos, mas some o ponto de volta que a Fase 5 da NF-17 promete ("a cópia de antes da migração fica 30 dias"). Portão: a NL-3.1d não fecha nem entra na `onda-3` sem o G7c com esta frente verde; por isso bloqueia também a liberação a terceiros (NF-17, a e b).
1. **Meio: o rodapé do próprio arquivo.** O SHA-256 do corpo contra o rodapé, por `nl::foundation::sql::conferirArquivoCopia` (`copia_leitura.cpp:84`), pega truncamento e corpo alterado sem mexer em schema nem na marca. Recusados: tamanho ou digest na marca (a marca não tem esses campos, e a DA-3.1c.20 proíbe gravar o SHA-256 da geração ao lado da cópia) e AEAD (muda o formato fechado na NL-3.1c e traz chave, território da NF-29).
2. **Onde.** O abridor de hoje só aceita `NomeDaCopia`, que não existe para um nome listado nem para o nome com R. A 7c reabre `arquivo_copia.{h,cpp}` só para uma função nova, `conferirIntegridadeDaCopia(const PastaCopias&, const QByteArray& nome) -> std::expected<void, Erro>`: nome do padrão por `lerNomeDaCopia` (com ou sem R), abertura sem seguir link pelo descritor da pasta, arquivo regular do dono com um vínculo conferido no descritor aberto, e `conferirArquivoCopia` sobre ele. A regra de segurança fica na camada de arquivo (decisão 2 da seção 11), sem cópia dela no adaptador. A função nova só lê e não repete as linhas da M3 (modo 0644) nem da M4 (`linkat`): as âncoras seguem com contagem 1, contadas pelo executor; se não ficarem, ele para e devolve (`tools/**` segue fechado). A M12 (`abrirConferidaNaPasta`) não se toca. O CI do G7c mostra de novo os 17 da cópia mortos (vale sobre a seção 7).
3. **Frente.** `ArquivosDaRetencao` ganha `virtual Resultado<void> conferirIntegridade(const QByteArray& nome) = 0;` (cinco métodos, no teto da DA-3.1c.36). `ArquivosDaRetencaoEmDisco::conferirIntegridade` só chama a função nova e passa o erro por `semTextoDoServidor`. A falsa ganha o conjunto opt-in `copiasCorrompidas` (devolve `copia.arquivo_corrompido`) e a falha `arquivo:integridade`.
4. **Quando e com que erro.** Uma vez por lugar, em `preVooDaCopia`, depois de `conferirCopia` e antes de qualquer DROP. Qualquer erro dessa conferência para o lugar: nada sai, soma em `anterioresSemCopia`, e a abertura segue para o outro lugar (mesma razão da S3 na 3.7: um arquivo não trava o outro lugar). Nenhuma conferência que falha chega a um DROP. A guarda antes de cada DROP e do R segue só com os metadados.
5. **Residual, para a ADR-0010 do passo 13 e o aceite do Narciso:** entre o pré-voo e o último DROP, só um processo do próprio usuário, na pasta 0700, pode truncar o arquivo (mesma classe da decisão 12); uma cópia válida de outra geração posta no lugar passa pelo rodapé, porque a identidade só se prova com o SHA-256 da memória, que não sobrevive à execução (DA-3.1c.20).
6. Candidato do 12b só com o líder (NF-12): tirar a chamada de `conferirIntegridade` do pré-voo.

**S-2 (Média): lugar parado no meio, na 7d e na NL-I.444.** Depois de um DROP, a parada deixa dados parciais e a marca viva; a próxima abertura refaz o pré-voo e, sem cópia, o lugar fica sem saída automática, até `migracao.lugares_ocupados`. O `ResumoDaRetencao` e o `textoDoAnterior` não mudam.
1. **7d:** `AcaoDaLimpeza` ganha `LugarParado`, texto `lugar_parado`, emitido toda vez que um lugar para por causa da cópia (pré-voo, integridade ou guarda), com o `lugar` e o `codigo` que parou (`copia.ausente` quando nenhum nome serve). Se veio depois de um `apagar_tabela_do_anterior` na mesma abertura, a trilha mostra que o lugar ficou parcial.
2. **Átomo (resolve também a segunda metade da T-5):** no G7c, as quatro saídas `anterioresSemCopia += 1; return {};` viram `pararLugar(ResumoDaRetencao&)`, só com a soma. No G7d, a resposta da guarda e a do pré-voo passam a levar o código que parou o lugar (o `Guarda::LugarParado` e o vazio do pré-voo dão lugar a um tipo com o `QByteArray` do código), e o átomo vira `pararLugar(operacoes, lugar, codigo, resumo)`, que soma e registra o evento.
3. **Se o líder recusar o ponto L3 da seção 16,** a 7d sai e a S-2 volta ao CTO, com a alternativa de um contador próprio no resumo em par novo.
4. **Texto para o main acrescentar à NL-I.444 no `TODO.md`:** "o aviso e o comando de apagar da opção (a) cobrem também o anterior parado no meio da limpeza por cópia ausente ou corrompida (dados parciais no servidor, marca viva); portão: o mesmo, antes da publicação a terceiros."

**T-4 (Baixa), no G7c, só comentário.** Rótulo de revisão em comentário só fica com a seção desta ordem que o define, porque a ordem é versionada; rótulo solto ganha a seção ou sai. Vale para todo comentário de `retencao_abertura.cpp` (por exemplo "(S5)" em `CopiaAchada` e em `limparAnterior`, "(S3 e S5)" no pré-voo, "T9" em `acharCopiaCitada`) e para os dois comentários da 7b em `operacoes_copia_banco.cpp` (`dropConferido`, onde "S5 e T3 da revisão do G7b" vira a razão, a causa do erro de `literaisDoDropDoAnterior` não se mascara, com "ordem 3.7, item 5"; e `apagarDoAnterior`, que já traz a seção).

**T-5 (Baixa-Média, L-17), primeira metade no G7c.** O par `copia.ausente` e `copia.arquivo_inseguro` de `retencao_abertura.cpp:93` e `:192` vira um átomo, `copiaImpedeOLugar(const Erro&) -> bool`, usado nos dois sítios. A segunda metade é o `pararLugar` da S-2.

**O que muda na 7c (vale sobre a 4.1 e a 4.4).** Pode tocar, além da 4.1: `src/mid/include/nl/mid/persistencia/arquivo_copia.h` e `src/mid/persistencia/arquivo_copia.cpp` (só a função nova), `src/mid/include/nl/mid/persistencia/migracao_banco.h` (só o método novo), `src/mid/persistencia/adaptadores_copia.h` e `arquivos_da_copia.cpp` (só `conferirIntegridade`), `src/mid/persistencia/operacoes_copia_banco.cpp` (só os comentários da T-4), `tests/unit/mid/persistencia/tst_arquivo_copia.cpp`, em `falsa_copia.h` também o método novo, `copiasCorrompidas` e a falha `arquivo:integridade`, e em `tests/unit/mid/persistencia/CMakeLists.txt` o slot novo e, se o escritor da cópia pedir, a ligação de `tst_arquivo_copia` a `nl_foundation_sql`. Linhas novas:
- `tst_retencao_abertura`, `limpezaNaOrdemDadosArquivoMarca`, linhas `copia_corrompida_fica` (`anteriorGuardado`, servidor T0 + 48 h, local L1, a citada em `copiasCorrompidas`) e `integridade_com_falha_fica` (igual, com falha `arquivo:integridade`). Primeira asserção das duas: `apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0`; depois, nenhum `real:drop:` nem `arquivo:renomear:`, e `travas` vazio. Cada uma conta 1.
- `tst_arquivo_copia`, slot novo `integridadeDaCopiaListadaPeloRodape`, com duas cópias válidas escritas na pasta temporária pelo escritor da Foundation (o dos testes de `tst_copia_formato` e `tst_prova_restauracao`), uma íntegra e uma estragada. Linhas `truncada` (a estragada perde o último byte), `byte_trocado` (um byte do corpo invertido) e `com_r_truncada` (as duas com nome de R, a estragada truncada). Primeira asserção de cada uma, os dois resultados juntos: `integra=ok alterada=copia.arquivo_corrompido`. Assim uma função que sempre aceita e uma que sempre recusa caem pela mesma asserção, e nenhuma linha nasce verde (NF-33). Conta 3 + 2 = 5. Se escrever a cópia válida exigir tocar arquivo fechado, o executor para e devolve.
- **R7c:** a função nova com corpo que devolve sucesso (único esboço novo) e o método declarado; nenhuma chamada no pré-voo. Esperado: **15 vermelhas pela primeira asserção** (10 da 4.4, mais as 2 da retenção e as 3 em disco), nenhuma nascida verde.
- **G7c:** o da 4.4, mais a função, o adaptador, a chamada no pré-voo, `copiaImpedeOLugar`, `pararLugar` só com a soma e os comentários da T-4.

**O que muda na 7d (vale sobre a 5.1, a 5.3 e a 5.4).** O enum ganha o quinto valor, e `registro_da_migracao.cpp` ganha o texto `lugar_parado` no `switch`. Linhas novas em `limpezaDeixaTrilhaNoLog`: `copia_some_entre_drops_registra` (montagem da `copia_some_entre_drops` da 3.7), primeira asserção com o texto exato `migracao.limpeza acao=apagar_tabela_do_anterior lugar=1 instanteServidor=<T0 + 48 h> codigo=|migracao.limpeza acao=lugar_parado lugar=1 instanteServidor=<T0 + 48 h> codigo=copia.ausente`; e `copia_corrompida_registra` (montagem da `copia_corrompida_fica`), um só evento `acao=lugar_parado lugar=1` com `codigo=copia.arquivo_corrompido`. Cada uma conta 1. **R7d:** esperado **6 vermelhas** (4 + 2).

**Pisos, no lugar das linhas 7c e 7d da seção 8 (ESTIMADOS; o executor recalcula por script e confirma que `tst_arquivo_copia` roda no Flatpak):**

| Parte | Conta | Vermelhas no R | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|---|
| 7c | 14 da 4.4; 2 linhas na retenção; `integridadeDaCopiaListadaPeloRodape` 3 + 2 = 5; total +21 | 15 | 2834 | 2552 | 569 |
| 7d | 8 da 5.4; 2 linhas na trilha; total +10 | 6 | 2844 | 2562 | 571 |

### 3.9 Emenda da 7c: as três dúvidas do executor do G7c (decisão do CTO, 08/12/2026)

Vale sobre a 4.1 e a 4.2 onde divergir. Nenhum teste muda; nenhum código de erro novo.

1. **Reler as marcas: nem a opção 1 como veio, nem a 2, nem a 3.** `lerMarcasDosLugares` lê só onde a tabela-marca está na lista que recebe; com a lista do início, o lugar limpo nesta abertura teria a tabela-marca já apagada, e o SELECT real (`EstadoDoRealSql::lerMarca`) falha no servidor, coisa que a falsa não mostra. A lista precisa ser relida também. Decisão: `leitura_do_estado.{h,cpp}` entram na lista permitida só para (a) levar `struct MarcasDosLugares` do namespace anônimo para o `.h`, sem mudar campo, e (b) exportar uma função nova, `relerMarcasDosLugares(OperacoesDaMigracao&, const CatalogoDeCopia&) -> Passo<MarcasDosLugares>`, que só chama `lerVersaoETabelasDoReal` e depois `lerMarcasDosLugares` com a lista nova. Os corpos de hoje não mudam; os dois continuam no namespace anônimo. Recusadas: a 2 (re-decide o estado e pode recusar com `inconsistente` no meio de uma limpeza parcial, o que muda o contrato da E8) e a 3 (cópia de `lerMarcaDoLugar`, L-17). `removerCopiasVencidas` chama `relerMarcasDosLugares` e devolve o erro dela como `.erro`, sem remover nada.
2. **Um átomo, três sítios, nome neutro.** O par `copia.ausente` e `copia.arquivo_inseguro` é o mesmo nos três sítios (guarda, `preVooDaCopia` e o erro de `removerCopia`; texto corrigido na 3.11, T5), então é um átomo só (L-17). Como no terceiro sítio nenhum lugar está em jogo, o nome da 3.8 passa a `copiaAusenteOuInsegura(const Erro&) -> bool`. Isto emenda a T-5 da 3.8; não é desvio a registrar.
3. **Agora do servidor: leitura preguiçosa, aprovada.** Se a abertura já leu o agora (algum lugar ocupado), `removerCopiasVencidas` usa esse valor, sem ler de novo (o instante mais antigo só pode guardar mais, nunca remover mais). Se não leu, lê `agoraDoServidor()` uma vez, depois de `listarCopias()` e só se algum nome listado está no padrão (`lerNomeDaCopia` não vazio); a falha devolve o erro e nada sai (4.2, `sem_servidor_nao_remove`). Sem nome no padrão, nenhuma leitura. Se algum slot da 7b mudar de cor com isso, o executor para e devolve.

### 3.10 Emenda da 7a2: `sem_permissao_de_leitura` também em root (decisão do CTO, 08/12/2026)

Fato medido (registro, 08/12 10:39, run 48067329639): o CI roda os testes como root, que tem `CAP_DAC_OVERRIDE` e ignora o modo 000; a linha passou em todos os jobs sobre o código velho (`O_RDONLY` do G7a). No portão, ela prova só a remoção, nunca o EACCES, e uma volta do `O_PATH` para `O_RDONLY` passaria verde. A prova do vermelho no host não tem saída medida. Esta seção substitui a frase "A prova do vermelho de `sem_permissao_de_leitura` fica a do R7a2, já gravada" da 2.5.

**Decisão: nem (a) sozinha, nem (b).** A (a) deixa a linha sem poder ficar vermelha no portão (NF-04: o CI decide). A (b) com `QSKIP` em root tira a linha do CI por inteiro, perde até a remoção, faz a contagem do host e do CI divergir e esbarra na regra de `ci.yml:1106` (o código de saída decide, nada de SKIP). Fica a forma que vale em qualquer usuário: tirar do processo de teste, só em volta da chamada, a capacidade que deixa root ignorar o modo.

1. **Arquivo:** só `tests/unit/mid/persistencia/tst_arquivo_copia.cpp`. Não toca código do produto, CMake, pisos, `ci.yml` nem outro teste.
2. **Comportamento:** no caso `sem_permissao_de_leitura`, depois do `chmod 000` e antes de `removerCopia`, um guarda RAII no namespace anônimo do teste lê o conjunto efetivo por `capget` e, se `CAP_DAC_OVERRIDE` ou `CAP_DAC_READ_SEARCH` estiver nele, tira as duas do efetivo por `capset` (syscall direta com `<linux/capability.h>`; sem libcap, NF-05); o destrutor devolve o efetivo de antes, porque `QCOMPARE` retorna cedo. A decisão é pela capacidade lida, não por `geteuid()`. Depois do guarda, a montagem exige que `::open(caminho, O_RDONLY)` falhe com `errno == EACCES` (`QVERIFY2` com o errno no texto; falha, nunca pula). Assim a condição que derrubaria o código velho existe em qualquer executor, root ou uid 1000. O esperado da linha continua `<ok>` e o arquivo some.
3. **Prova:** (i) vermelho do código velho no host, como uid 1000, pela trava (`~/.claude/bin/pesado --teto 30`): árvore de `fcc0ade` (teste do R7a2 sobre o código do G7a, ainda `O_RDONLY`) extraída fora da árvore em `/var/tmp/builds/claude-1000/nl3-1d-passo7-R/7a2c-velho/`, com o slot `remocaoSoDeArquivoRegularDoDono` trocado pelo da forma nova; roda só `tst_arquivo_copia remocaoSoDeArquivoRegularDoDono:sem_permissao_de_leitura` e grava a saída, com a linha FAIL e o código `copia.leitura` ou o que vier, no log `/var/tmp/builds/claude-1000/nl3-1d-passo7-R-7a2c.log`. Isto usa o vermelho que o código velho já tem, sem reverter o `O_PATH` no HEAD (não é sabotagem, L-27). Se a troca do slot não compilar sobre `fcc0ade`, o executor para e devolve. (ii) verde no HEAD, no host, a suíte `tst_arquivo_copia` inteira. (iii) no CI, a linha verde em nativo, asan e Flatpak, com a pré-condição do EACCES passando em root: é ela que prova que o guarda agiu.
4. **Pronto quando:** commit novo só de teste, `R7a2c`, sem amend; zero vermelhas esperadas no CI; nenhuma linha nem entrada nova, pisos da seção 8 iguais; log do item 3 (i) citado no relatório e o main grava o trecho FAIL no registro da fatia. Entra depois do commit do G7c, em commit próprio (pode ir no mesmo push), para não misturar a conta de vermelhas do G7c.
5. **Proibições:** sem `QSKIP`, `QEXPECT_FAIL` ou ramo que pule a linha; sem mexer em `setuid`, `setgid` ou no conjunto permitido (só o efetivo, devolvido no fim); sem biblioteca nova; sem `git` que escreve; sem travessão. Se `capget` ou `capset` falhar em algum job (por exemplo, no sandbox do Flatpak), a linha falha com o errno, e o executor ou o main para e devolve ao CTO, sem contornar.
6. **Relatório:** até 4 linhas (SHA, saída FAIL do item 3 (i) com o log, resultado no HEAD, desvios).

### 3.11 Emenda da 7c: R7c2 e o G7c refeito (revisões do G7c não commitado, `g.patch` sobre `242c59e`, decisão do CTO, 08/12/2026)

O G7c de `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/7c/g.patch` (SHA-256 `8aa2b360864615dc57b0e34cf385de635254dc5ded7465af6faf690046f09cff`; a pasta `7c/` fica só para leitura) não entra. O G7c refeito usa `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/7c2/`. Vêm dois commits novos, sem amend, sobre o HEAD `065b340`: primeiro o **R7c2** (só teste), depois o **G7c** refeito (o `g.patch` mais esta seção; não muda teste). O R7a2c da 3.10 entra depois do G7c, como a 3.10 item 4 já diz. Vale sobre a 4.1, a 4.2, a 4.4, a 3.8, a 3.9 e as linhas 7c e 7d da seção 8 onde divergir. Nenhum código de erro novo.

**Destino dos achados.**
- **S1 (Alta), no G7c, bloqueia.** A cópia com R da mesma geração da citada por marca viva nunca sai. Correção em `retencao_abertura.cpp`, nunca em `retencao.cpp` (fora da 4.1; D10 a D13 moram lá): o teste de "mesma geração com R" de `acharCopiaCitada` (prefixo sem `.nlcopia` mais `-R`, `saidaDoAnterior` presente, `geracao` igual) vira o átomo `mesmaGeracaoComR(const QByteArray& nome, const QByteArray& citado) -> bool`, usado por `acharCopiaCitada` e por um átomo novo, `protegidasPelasMarcas(std::span<const QByteArray> nomes, std::span<const QByteArray> citados) -> std::vector<QByteArray>` (os citados mais todo nome listado que é a mesma geração com R de um deles). `copiaVencida` recebe essa lista no lugar dos citados; `prazoDaCopia` não muda.
- **T1 e T3 (Média e Baixa, NF-32), no G7c.** `removerCopiasVencidas` só encadeia: `nomesCitadosAgora`, `listarCopias`, `protegidasPelasMarcas`, `separarForaDoPadrao(nomes, resumo) -> std::vector<QByteArray>` (soma em `copiasIgnoradas` e devolve os do padrão; lista vazia sai com sucesso, sem ler o servidor), `agoraDoServidorSePreciso(operacoes, std::optional<InstanteDoServidor>& lidoNaAbertura) -> Resultado<InstanteDoServidor>` (reusa ou lê uma vez e guarda; a 3.9 item 3 continua valendo) e `removerAsVencidas(operacoes, doPadrao, protegidas, local, servidor, resumo) -> Resultado<void>` com o instante sem `optional`. O `if (!agora)` do laço some.
- **T2 (Média, L-17), no G7c, em parte.** A conferência `fstat`, `S_ISREG`, dono e `st_nlink == 1` de `conferirEntradaRegularDoDono` (`arquivo_copia.cpp:226`) e da função da integridade vira o átomo `conferirRegularDoDonoComUmVinculo(int descritor) -> std::expected<void, Erro>`, usado nos dois. `conferirRegularDoDono` (`:293`, sem o vínculo) e `agoraLocal` (`retencao_abertura.cpp:474`, função nova do G7c, gêmea de `textoDoInstanteUtc` em `arquivo_copia.cpp:51`; texto corrigido na 3.12, T5) ganham comentário que nomeia a gêmea e o motivo de não unificar agora; a unificação vai à onda de atomização.
- **S3 (Baixa), no G7c, só código.** `conferirIntegridadeDaCopia` abre com `O_PATH | O_NOFOLLOW | O_CLOEXEC`, confere pelo átomo da T2 e só então abre para leitura por `/proc/self/fd/<n>` com `O_RDONLY | O_CLOEXEC`; a falha dessa abertura devolve `erroDeAberturaDaCopia(errno)`, como hoje, e os dois descritores fecham em toda saída. Sem linha nova: o FIFO já sai `copia.arquivo_inseguro` hoje (`O_NONBLOCK` mais `fstat`), então nenhuma linha poderia ficar vermelha (NF-33). As linhas da integridade provam a reabertura em nativo, asan e Flatpak; se ela falhar em algum job, o main para e devolve ao CTO, sem contornar. A M12 tem a mesma forma e segue fechada: entra no residual da ADR-0010 com a S4.
- **S2 (Média), na 7d.** Já ordenada pela S-2 da 3.8, itens 1 e 2: no G7d, o pré-voo devolve o código da integridade e o `lugar_parado` o leva. No G7c, nada além do `pararLugar` só com a soma. A 7d ganha a linha `integridade_com_falha_registra` em `limpezaDeixaTrilhaNoLog` (montagem da `integridade_com_falha_fica`), um só evento `acao=lugar_parado lugar=1` com `codigo=teste.falha.arquivo:integridade`: sem ela, um G7d que escreve sempre `copia.arquivo_corrompido` passaria.
- **S4 (Baixa):** só registro, residual da ADR-0010 (decisão 12), passo 13.
- **T4 (Baixa), no G7c:** o "E8" de `:483` passa a "(ordem 4.2; seção 15, E8)".
- **T5:** texto da 3.9 item 2 corrigido (`preVooDaCopia`).
- **T6, no relatório do G7c:** o executor grava em `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/7c2/prova/` a primeira linha de erro de cada um dos 9 arquivos de `src/foundation/sql` (hoje se vê `mysql_init` não declarado, sem a linha do `#include`) e a linha de link exata de cada binário. A licença de `--unresolved-symbols=ignore-all` da seção 9 passa a valer para os oito binários da seção 9, só no host, nunca no patch nem no CMake; o main copia as duas coisas ao registro da fatia.

**R7c2, só teste, uma linha nova em slot que já existe (conta 1).** Arquivo: só `tests/unit/mid/persistencia/tst_retencao_abertura.cpp`; nenhum arquivo de piso. `prazoDaCopiaNaAbertura`, linha `citada_com_r_fica_outra_sai`: `anteriorGuardado`, depois a montagem da `cofre_atrasado_nao_apaga` (`produtoComCifradaQueSai`, `cofreAtrasadoResposta` verdadeiro; o slot pode ganhar um `produto` local, igual a `m.catalogo` nas outras linhas), S = L = T0 + 100 dias. O arquivo citado sai do mapa; entram `nomeComREm(nomeDaMarcaPrimeira(m), localEm(70 * kDia))` e `nomeComREm(nomeDeCopiaEm(localEm(60 * kDia), 0x2222222222222222ULL), localEm(70 * kDia))`. Primeira asserção: `removidas=1 guardadas=1 ignoradas=0`; depois, o nome com R da citada segue em `arquivos` e o outro saiu. Uma função que protege todo R e uma que não protege nenhum caem pela mesma asserção.
- **Provas do vermelho, no host, pela trava, em `/var/tmp/builds/claude-1000/nl3-1d-passo7-R/7c2/`, log `/var/tmp/builds/claude-1000/nl3-1d-passo7-R-7c2.log`:** (i) sobre o HEAD com o R7c2, só `tst_retencao_abertura prazoDaCopiaNaAbertura:citada_com_r_fica_outra_sai`: vermelha com `removidas=0 guardadas=0 ignoradas=0`; (ii) sobre o HEAD com o R7c2 e o `g.patch` reprovado (conferido pelo SHA-256 acima) aplicado numa cópia fora da árvore, o binário `tst_retencao_abertura` inteiro: exatamente um FAIL, esta linha, com `removidas=2 guardadas=0 ignoradas=0`. A (ii) usa código reprovado que já existe, sem sabotagem (L-27); é ela que prova a S1. Qualquer outro texto, ou verde em (i) ou (ii): parar e devolver.
- O R7c passa a 16 vermelhas (15 da 3.8 mais 1).

**G7c, escopo fechado.** O `g.patch` mais S1, T1, T2, T3, S3, T4 e T6. Arquivos: os da 4.1, da 3.8 e da 3.9, com `arquivo_copia.cpp` também para o átomo da T2 em `conferirEntradaRegularDoDono` (nenhuma âncora de `tools/mutacao` cita as linhas que mudam, conferido pelo CTO; as âncoras M3 e M4 seguem com contagem 1, contadas pelo executor). Não toca `retencao.cpp`, teste, `tools/**`, `docs/adr/**` nem o plano. Se algum slot da 7a, 7b ou 7c mudar de cor, parar e devolver. Pronto quando: os oito binários da seção 9 verdes no host, `tst_copia_banco.cpp` por `-fsyntax-only`, pisos por script iguais à tabela abaixo, e o CI verde (o portão), com os 17 da cópia mortos.

**Pisos (ESTIMADOS; o executor recalcula por script):**

| Parte | Conta | Vermelhas no R | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|---|
| 7c | +21 da 3.8, mais 1 do R7c2; total +22 | 16 | 2835 | 2553 | 569 |
| 7d | +10 da 3.8, mais 1 (`integridade_com_falha_registra`); total +11 | 7 | 2846 | 2564 | 571 |

**Proibições:** as da seção 10 e da 3.10 item 5; sem amend, sem `git` que escreve (o main commita), sem travessão nem meia-risca. **Relatório:** R7c2 em até 4 linhas (SHA, as duas saídas FAIL com o log, desvios); G7c em até 6 (SHA, verdes, pisos, âncoras, T6 com o caminho, desvios).

### 3.12 Emenda da 7c: G7c ajustado (revisões do G7c refeito, `7c2/g.patch` sobre `6ad656f`, decisão do CTO, 08/12/2026)

Base: `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/7c2/g.patch` (SHA-256 `359e526f93d8ef658005735c39e3667f149e25b730387b945b41c8333748c0cf`; a pasta `7c2/` fica só para leitura). O executor trabalha em `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/7c3/`, log `/var/tmp/builds/claude-1000/nl3-1d-passo7-G-7c3.log`. Nenhum R novo, nenhum teste muda, nenhum código de erro novo, pisos iguais à tabela da 3.11. Vale sobre a 3.11 onde divergir.

**Termo fixado.** Geração de uma cópia é o arquivo que uma chamada de `geracaoNaTransacao` publicou, identificado pelo nome inteiro (instante mais hex de `aleatorio64`). O instante é um atributo do nome, não a identidade. Cópia com R da mesma geração é o nome da citada sem `.nlcopia`, mais `-R` e o instante de saída, ou seja, mesmo instante **e** mesmo hex. É o que a 3.11 S1 já escreve (prefixo e `geracao` igual); a frase "nenhuma cópia com ou sem R da geração citada" não está nesta ordem.

**S1 (Média): não é defeito. Fica como está, sem R.** Razão, para a ADR-0010 do passo 13: cada cópia nasce de uma chamada própria de `geracaoNaTransacao` (`copia_seguranca.cpp:245`), com seu `agora` e seu hex; a falha no meio não publica nome (o temporário some), então nenhuma execução deixa dois arquivos da mesma geração. `copia-<instante>-<outro hex>.nlcopia` é outra cópia, tão alheia à citada quanto uma gerada um segundo depois: se uma marca viva a cita, ela já fica pela regra 2 de `prazoDaCopia` (byte a byte); se nenhuma cita, vale para ela o prazo da 4.2 e das D10 a D13 (geração mais 48 h mais 30 dias, ou R mais 30 dias), como para qualquer cópia não citada. Proteger por instante faria a guarda depender de colisão de relógio, e não da marca. No G, o comentário de `mesmaGeracaoComR` passa a dizer "mesmo nome sem `.nlcopia` (instante e hex), mais `-R`" e cita esta seção.

**S2 (Baixa): aceito, vale sobre a 3.11 S3.** A reabertura por `/proc/self/fd/<n>` é do inode já preso pelo O_PATH; ENOENT ali é falta de `/proc`, não cópia ausente, e o código errado iria à trilha `lugar_parado` da 7d. A falha da reabertura devolve `copia.leitura` (átomo da T1). Sem linha nova: nenhuma fica vermelha sem sabotagem (NF-33, L-27), mesma razão da 3.11 S3.

**Técnica.**
- **T1 (Média, L-17):** átomo `erroDeLeituraDaCopia() -> nl::base::Erro` ("copia.leitura", "não foi possível abrir a cópia para leitura"), usado no fim de `erroDeAberturaDaCopia` (`:99`), em `ArquivoCopiaLeitura::abrir` (`:475`, só esta linha; fora da M12, que mora em `copia_seguranca.cpp`) e na integridade. `erroDeLeituraDaPasta` tem outro texto e não muda.
- **T2 (Média, NF-32):** átomo `reabrirParaLeitura(int descritorOPath) -> std::expected<int, nl::base::Erro>`: abre `/proc/self/fd/<n>` com `O_RDONLY | O_CLOEXEC` e, na falha, devolve `erroDeLeituraDaCopia()`; não fecha o descritor O_PATH (o chamador fecha, como hoje). `conferirIntegridadeDaCopia` só encadeia nome, O_PATH, átomo de vínculo, reabertura e hash; os dois descritores fecham em toda saída.
- **T3 (Baixa-Média), vale sobre a 3.11 T2:** `conferirRegularDoDonoComUmVinculo(int) -> std::expected<struct stat, nl::base::Erro>`. `conferirEntradaRegularDoDono` usa o `st_dev` e o `st_ino` devolvidos; o segundo `fstat` e o ramo `if (!lido)` saem. A integridade ignora o valor.
- **T4 (Baixa):** `acharCopiaCitada` perde a guarda `if (!lerNomeDaCopia(citado))` (`retencao_abertura.cpp:192`), que `mesmaGeracaoComR` já faz. Comportamento igual.
- **T5 (Baixa):** texto da 3.11 T2 corrigido no lugar (`agoraLocal` é função nova). O comentário no código fica.
- **T6 (Baixa), vale sobre a 3.11 T6:** a prova tem nove linhas de link com `--unresolved-symbols=ignore-all`; a nona, `tst_sql_validacao`, está fora da lista da seção 9 e caiu com EXIT=139 no host, efeito do ignore-all sobre os 9 arquivos de `src/foundation/sql` que não compilam no host, e não prova nada. No 7c3, ela não linka nem roda no host; a licença do ignore-all vale para os oito e "verdes no host" são os oito. O CI decide `tst_sql_validacao`. O main grava no registro da fatia as nove linhas de `7c2/prova/` com esta nota.

**Arquivos do G7c ajustado:** os da 3.11, com `arquivo_copia.cpp` também para T1 (`:99` e `:475`), T2 e T3. Não toca `retencao.cpp`, teste, `tools/**`, `docs/adr/**`, `copia_seguranca.cpp` nem o plano. O executor conta as âncoras M3 e M4 (contagem 1 cada); se não ficarem, para e devolve. Se algum slot da 7a, 7b ou 7c mudar de cor, para e devolve.

**Pronto quando:** os oito binários verdes no host pela trava (`~/.claude/bin/pesado --teto 30`), `tst_copia_banco.cpp` por `-fsyntax-only`, pisos por script iguais à 3.11, `g.patch` novo em `7c3/` com o SHA-256 no relatório, e o CI verde (o portão), com os 17 da cópia mortos. **Proibições:** as da 3.11; sem amend, sem `git` que escreve (o main commita), sem travessão nem meia-risca. **Relatório:** até 6 linhas (SHA-256 do patch, verdes, pisos, âncoras, desvios).

### 3.13 Destino dos achados das revisões do G7d que não entram nele (`7d/g.patch` sobre `a972cb9`, decisão do CTO, 08/12/2026)

Acrescenta à seção 12. Nenhum achado reabre o G7d, nenhum R novo, nenhum teste muda, nenhum código de erro novo, nenhum campo novo no evento (os quatro da DA-3.1d.15 foram aprovados pelo líder; campo novo seria ponto da seção 16).

**A (segurança, Média): trilha que diz falha quando a remoção aconteceu. Texto de ADR no passo 13; sem par R/G.**
1. **O que é.** O evento `migracao.limpeza` leva o `codigo` do resultado da chamada, não o estado do disco ou do servidor. Dois casos dão `codigo` cheio com o efeito feito: `removerCopia` com o `fsync` da pasta falho depois do `unlinkat` (contrato em `arquivo_copia.h`, comentário de `removerCopia`) e a queda da conexão entre o DDL do DROP, que se confirma sozinho, e o retorno. A abertura seguinte converge, conferido em `a972cb9`: `apagarDadosDoAnterior` pula, sem DROP e sem evento, a tabela que não está em `antes.tabelasDoReal`, relida do servidor a cada abertura, e a cópia removida não aparece mais na listagem da pasta. Nenhum dado sai a mais, nenhuma abertura trava, e nenhum evento corrige o anterior. É imprecisão da trilha, não perda de dado.
2. **Por que não vira par agora.** O `fsync` falho depois do `unlinkat` não fica vermelho em teste de unidade sem sabotagem (NF-33, L-27; mesma razão da 3.12, S2), e a queda depois do DDL não ganha linha no 8b nem no passo 9 por este achado: o que eles provam é o estado do servidor, que já converge, e não a trilha. Um código próprio de "efeito incerto" quebraria o "nenhum código novo" das emendas 3.8 a 3.12 e mexeria no contrato de `removerCopia` fechado na 7a.
3. **Texto para o passo 13.** ADR-0005, no evento `migracao.limpeza`: "`codigo` vazio quer dizer efeito confirmado; `codigo` cheio quer dizer efeito não confirmado, e não ausência de efeito: a remoção pode ter acontecido (fsync da pasta falho depois do unlinkat, ou queda entre o DDL e o retorno); a abertura seguinte relê o estado e não repete o evento." ADR-0010, residual: o mesmo caso, com o aceite do Narciso, como na 3.8, S-1, item 5.
4. **Portão.** Não bloqueia o commit do G7d nem o resto do passo 7. Bloqueia o fechamento da fatia: o passo 13 não fecha sem os dois textos e o aceite do Narciso. Como a NL-3.1d não entra na `onda-3` sem o passo 13, a publicação já fica coberta, sem portão próprio.

**B (técnica): código do `Erro` por parâmetro em `src/foundation/sql/validacao.cpp`.** Conferido em `a972cb9`: `erro(std::string codigo, ...)` é do namespace anônimo do arquivo e tem 8 chamadas, todas com literal. O `codigoParaOLog` (`registro_da_migracao.cpp`) só filtra o formato (`[a-z0-9._]`, até 64), não o vocabulário: um código montado com dado em dígitos passaria. Destino: passo 13, uma linha no `AUDITORIAS.md` com a conferência "todo código de `Erro` que chega ao `codigoParaOLog` nasce de literal no código", sobre os sítios que alimentam os eventos `migracao.fim`, `migracao.recusa` e `migracao.limpeza`, e reconfirmada no checklist de publicação do rito da NF-17 antes de cada versão que toque apagar dado ou schema. Portão: o rito da NF-17 que já existe; nenhum script novo, nenhum teste novo. Não bloqueia o G7d. Bloqueia o fechamento da fatia como o A (a linha do `AUDITORIAS.md` é do passo 13) e, depois, a publicação a terceiros se aparecer código não literal.

**C (técnica, L-17): gêmeos para a onda de atomização (W9A).** Não entram no passo 7: cada unificação cruza arquivos fechados por outras partes ou camadas. A conversão `codigoDoErro(const Erro&)` do G7d e o `codigoDoErro(const QByteArray& corpo)` de `leitor_erro_sefin.h` são homônimos, não gêmeos: o da SEFIN lê o JSON do corpo da resposta. Nos ajustes pequenos do G7d, o comentário do patch que o chama de gêmeo perde essa citação e fica só com `eventoDoDesfecho` de `migracao_banco.cpp`. Texto do item, verbatim, para o main pôr no `TODO.md` na W9A, com o ID que ele atribuir:

> Gêmeos da persistência da migração (revisões do G7d da NL-3.1d, ordem do passo 7, seção 3.13, C; L-17, NF-32). Cada unificação só acontece se os corpos forem iguais na leitura; com corpo diferente, ficam e o comentário de gêmeo diz por quê (L-33). FATO conferido em a972cb9, salvo onde dito: (1) a conversão do código do `Erro` em `QByteArray`, `codigoDoErro` de `retencao_abertura.cpp` (vem com o G7d) e a expressão em `eventoDoDesfecho` de `migracao_banco.cpp` (o `codigoDoErro` de `leitor_erro_sefin.h` é homônimo, lê o corpo JSON, e fica fora); (2) o literal "copia.ausente" em `arquivo_copia.cpp` (o erro da cópia ausente, linha 79) e em `retencao_abertura.cpp` (`copiaAusenteOuInsegura` e o pré-voo do G7d), candidato a átomo de código na camada de arquivo; (3) o erro `migracao.estado_inconsistente` montado em 5 arquivos: `estado_do_real_sql.cpp`, `estado_migracao.cpp`, `entrada_do_estado.cpp`, `retencao_abertura.cpp` e `migracao_banco.cpp`; (4) `bancoDaConexaoIgualADona` de `retencao_abertura.cpp`, gêmea de `conferirBancoDoReal` de `pre_troca.cpp`, com textos próprios; (5) `conferirRegularDoDono` de `arquivo_copia.cpp`, variante sem a regra de um vínculo de `conferirRegularDoDonoComUmVinculo`, ao lado de `conferirEntradaRegularDoDono` (ordem 3.11, T2: unificar muda o contrato da leitura da restauração, `ArquivoCopiaLeitura::abrir`); (6) o texto do instante UTC em segundos de `arquivo_copia.cpp` (linha 51) e `agoraLocal` de `retencao_abertura.cpp`, em camadas de arquivo diferentes (ordem 3.11, T2), o que se resolve antes de unificar. Portão: CI seletivo verde, nenhum teste muda. Fonte: `docs/pesquisa/onda3_NL-3.1d_ordem_passo7.md`, seção 3.13.

## 4. Parte 7c (Mid): as cópias vencidas e só na abertura

### 4.1 Arquivos

**Pode tocar (e só estes):** `src/mid/persistencia/retencao_abertura.cpp` (os átomos novos e a chamada no fim do corpo); testes: `falsa_copia.h` (o ajudante `textoDasCopias`), `tst_retencao_abertura.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`. No G, os dois arquivos de piso. Nada mais.

### 4.2 Contrato

`removerCopiasVencidas(...)`, chamado no corpo depois da fase 2:
- `nomesCitados`: as marcas são **relidas** por `lerMarcasDosLugares`, depois da limpeza dos dois lugares, sem reaproveitar a leitura do início (E8); os `nomeDaCopia` delas.
- `listarCopias()`; para cada nome, `copiaVencida(nome, nomesCitados, agora local, agora do servidor)`:
  - nome fora do padrão (`lerNomeDaCopia` vazio): soma em `copiasIgnoradas` e não é tocado;
  - **regra dos dois relógios** (S3; seção 16, ponto L2; recomendação do CTO aplicada na branch enquanto o líder não responde): sai só se `prazoDaCopia(nome, nomesCitados, agora local).sai` **e** `prazoDaCopia(nome, nomesCitados, comoInstanteLocal(agora do servidor)).sai`. `comoInstanteLocal(InstanteDoServidor) -> InstanteLocal` é o único ponto em que um instante do servidor entra na conta do arquivo, nomeado e comentado com esta regra (a separação de tipos do passo 3 continua valendo no resto). Sem o agora do servidor (a leitura falhou), a abertura devolve o erro e nada é removido.
  - `sai`: `removerCopia`; soma em `copiasRemovidas`; não `sai`: soma em `copiasGuardadas`.
- Erro de `removerCopia`: `copia.ausente` e `copia.arquivo_inseguro` somam em `copiasIgnoradas` e a lista segue; qualquer outro erro sai na hora (decisão 9). Nenhuma remoção fora de `retencaoNaAbertura`.

### 4.3 Testes

Ajudante `textoDasCopias(resultado)`: `removidas=%1 guardadas=%2 ignoradas=%3` ou o código do erro. L é o local da abertura e S o agora do servidor; nas linhas sem menção, S = L (em segundos UTC).

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `limpezaSoNaAbertura` (nome do plano) | sem linhas | mundo A: `anteriorGuardado`, servidor em T0 + 48 h, local L1, mais uma cópia sem anterior gerada em L1 menos 48 h menos 30 dias menos 1 s; mundo B, igual | no mundo A, `textoDoAnterior` e `textoDasCopias` juntados por ` | `: `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 | removidas=1 guardadas=1 ignoradas=0` | no mundo B, `migrarBanco` (nada a migrar): nenhum `real:drop:`, `arquivo:renomear:` nem `arquivo:remover:` no diário; as tabelas `nl_ant_` e os dois arquivos ficam |
| `prazoDaCopiaNaAbertura` | `sem_anterior_vencida_sai` (geração em L menos 48 h menos 30 dias); `sem_anterior_um_segundo_antes_fica` (mais 1 s); `com_r_vencida_sai` (R em L menos 30 dias); `citada_fica` (o nome da marca de `anteriorGuardado`, servidor em T0 + 1 h, L = `instanteFixo()` mais 100 dias); `fora_do_padrao_fica` (`notas.txt`); `relogio_local_atras_nao_remove` (geração em L mais 1 h); `insegura_ignorada` (duas vencidas, uma em `removerInseguro`); `salto_local_adiante_nao_remove` (S3: geração em S menos 1 h; L = S mais 100 dias); `sem_servidor_nao_remove` (S3: uma vencida; falha `estado:agora`) | `realEmK1` sem anterior, menos na `citada_fica`; os arquivos postos direto no mapa da falsa | `QCOMPARE` de `textoDasCopias`: `removidas=1 guardadas=0 ignoradas=0`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=1 guardadas=0 ignoradas=0`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=0 guardadas=0 ignoradas=1`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=1 guardadas=0 ignoradas=1`; `removidas=0 guardadas=1 ignoradas=0`; `teste.falha.estado:agora` | nas que ficam, nenhum `arquivo:remover:`; `fora_do_padrao_fica`, o arquivo existe; `sem_servidor_nao_remove`, nenhum `arquivo:remover:` |

### 4.4 R7c e G7c

- **R7c:** o ajudante e os dois slots; nenhum esboço novo (o corpo da 7b não remove cópia e deixa os três contadores em 0). Esperado: **10 linhas vermelhas pela primeira asserção** (1 + 9), o resto verde, nenhuma nascida verde. Os slots da 7b não mudam: usam só `textoDoAnterior`.
- **G7c:** `removerCopiasVencidas`, `copiaVencida`, `comoInstanteLocal` e a chamada. Pisos na seção 8.

## 5. Parte 7d (Mid): a trilha da remoção no log (S4; seção 16, ponto L3)

### 5.1 Arquivos

**Pode tocar (e só estes):** `src/mid/include/nl/mid/persistencia/migracao_banco.h` (o evento novo e o método novo da frente de registro); `src/mid/persistencia/registro_da_migracao.h` e `.cpp`; `src/mid/persistencia/retencao_abertura.cpp` (as chamadas); testes: `falsa_copia.h`, `tst_retencao_abertura.cpp`, `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`. No G, os dois arquivos de piso. **Não pode tocar:** `docs/adr/**` (o texto da ADR-0005 é do passo 13, depois do líder).

### 5.2 Contrato (recomendação do CTO aplicada na branch enquanto o líder não responde; reversível)

- `enum class AcaoDaLimpeza { ApagarTabelaDoAnterior, RenomearCopia, ApagarMarcaDoAnterior, RemoverCopia };` e `struct EventoDaLimpeza { AcaoDaLimpeza acao; int lugar = 0; qint64 instanteServidor = 0; QByteArray codigo; };` (`lugar` 1 ou 2, 0 para cópia sem anterior; `codigo` vazio no sucesso, o código do `Erro` na falha). Nenhum nome de tabela, nome de arquivo, caminho, nome de banco ou valor.
- `RegistroDaMigracao` ganha `virtual void registrarLimpeza(const EventoDaLimpeza& evento) noexcept = 0;` (dois métodos).
- Em `registro_da_migracao.cpp`: evento `migracao.limpeza` no `catalogoDeEventosDaMigracao()`; campos `acao` (texto fixo por `switch` sem `default`: `apagar_tabela_do_anterior`, `renomear_copia`, `apagar_marca_do_anterior`, `remover_copia`), `lugar`, `instanteServidor` e `codigo` (por `codigoParaOLog`); os três primeiros entram na allowlist com `Regra::Cru`. `RegistroEmLog::registrarLimpeza` engole o erro do `Log` dentro de `try/catch (...)`, como o `registrar` de hoje.
- Em `retencao_abertura.cpp`: um evento por chamada de `apagarDoAnterior`, `renomearComR` e `removerCopia`, depois dela, com o resultado; o instante é o agora do servidor lido no passo 2.

### 5.3 Testes

- **`tst_retencao_abertura`, slot novo `limpezaDeixaTrilhaNoLog`**, linhas `anterior_apagado` (montagem do `um_lugar`), `copia_removida` (montagem do `sem_anterior_vencida_sai`), `drop_falha` (montagem do `um_lugar` com falha `real:drop`). A falsa grava cada evento de limpeza em `eventos` como `migracao.limpeza acao=%1 lugar=%2 instanteServidor=%3 codigo=%4`. **Primeira asserção:** a lista dos eventos `migracao.limpeza`, juntada por `|`, com o texto exato: na primeira, dois `apagar_tabela_do_anterior`, um `renomear_copia` e um `apagar_marca_do_anterior`, todos com `lugar=1`, o instante T0 + 48 h e `codigo=` vazio; na segunda, um `remover_copia` com `lugar=0`; na terceira, um `apagar_tabela_do_anterior` com `codigo=teste.falha.real:drop`. Depois: nenhum evento contém `nl_ant`, `copia-`, `/` nem `notalivre_produto`.
- **`tst_adaptadores_copia`, slot novo `camposDaLimpezaSoDaAllowlist`** (sem linhas): um `Log` sobre `std::ostringstream` com a allowlist e o catálogo de eventos; um `EventoDaLimpeza` registrado pelo `RegistroEmLog`. **Primeira asserção:** a linha JSON tem os quatro nomes de campo, e só eles; depois, `descartados()` igual a 0.

### 5.4 R7d e G7d

- **R7d:** os dois slots, a falsa e o método declarado; `registrarLimpeza` do `RegistroEmLog` com corpo vazio; nenhuma chamada em `retencao_abertura.cpp`. Esperado: **4 linhas vermelhas pela primeira asserção** (3 + 1).
- **G7d:** o evento, os campos, a allowlist e as chamadas. Pisos na seção 8.

## 6. Para o 12b, em resumo

- D10 a D13 continuam sobre `retencao.cpp` (passo 3); a 7b e a 7c provam a ligação na abertura.
- D19: o sítio único de `renomearSemSobrescrever`, morto por `fallbackNuncaSobrescreve` e por `renomeacaoComRNuncaSobrescreve`.
- Candidatos, se o líder quiser estender a lista (NF-12): a guarda de `dropConferido`, a de `conferirEntradaRegularDoDono` e a regra dos dois relógios (`salto_local_adiante_nao_remove`). Fora de D1 a D21 não se cria mutante sem o líder (P2 e P8).

## 7. Slots de integração e âncoras

Nenhum slot de integração neste passo: a limpeza contra o servidor é do 8b, e a morte em P8 é do passo 9; as linhas `slots:` não mudam. Só a 7a toca um arquivo mutado (`arquivo_copia.cpp`): as âncoras M3 e M4 ficam com contagem 1; se não ficarem, o executor ajusta o script no mesmo commit do G7a, com a conta no comentário. O CI do G7a mostra os 17 mortos.

## 8. Pisos, no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada nova conta linhas mais 2; entrada sem linhas conta 3; linha nova em entrada existente conta 1. Os executáveis registram uma entrada de CTest por slot. **Base** (E16): o G6c4b, `374d0f9`, contado por script: nativo 2748 (nas quatro distros), Flatpak 2466, `piso_suite` 555 (`flatpak/piso_suite.txt`, que conta as entradas de CTest que rodam no Flatpak). Se o CI de um par do 6c corrigir a base, cada parte soma a partir do medido.

| Parte | Conta | Vermelhas no R | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|---|
| 7a | `listagemTrazOsNomesDaPasta` 3; `renomeacaoComRNuncaSobrescreve` 4 + 2 = 6; `conferenciaDaCopiaNaoMudaNada` 3 + 2 = 5; `remocaoNaoSegueLinkSimbolico` 3; `remocaoSoDeArquivoRegularDoDono` 6 + 2 = 8; total +25 | 15 | 2773 | 2491 | 560 |
| 7a2 | seis linhas novas em entradas existentes (a sétima saiu no R7a2b); total +6 | 1 (`sem_permissao_de_leitura`; mais 5 de cobertura provadas sobre o R7a) | 2779 | 2497 | 560 |
| 7b | `limpezaNaOrdemDadosArquivoMarca` 5 + 2 = 7; `morteNaLimpezaRefazComRConservador` 2 + 2 = 4; `posTrocaSemResultadoRefeitaNaAbertura` 3 + 2 = 5; `prazoDoAnteriorNaAbertura` 8 + 2 = 10; `dropDoAnteriorSoComOLiteralDaVersao` 3; `esperaDoDropViraLimpezaOcupada` 3; total +32 | 20 (5 + 2 + 3 + 8 + 1 + 1), mais 2 no R7b3 (3.7); total +34 | 2813 | 2531 | 566 |
| 7c | `limpezaSoNaAbertura` 3; `prazoDaCopiaNaAbertura` 9 + 2 = 11; total +14 | 10 | 2827 | 2545 | 568 |
| 7d | `limpezaDeixaTrilhaNoLog` 3 + 2 = 5; `camposDaLimpezaSoDaAllowlist` 3; total +8 | 4 | 2835 | 2553 | 570 |

Todos ESTIMADOS. O executor confirma por script, antes do G, que `tst_arquivo_copia`, `tst_retencao_abertura` e `tst_adaptadores_copia` rodam no Flatpak (nenhuma linha em `flatpak/testes_fora_do_flatpak.txt`) e recalcula; o run mede.

## 9. Compilação e execução (trabalho pesado)

Vale a seção 8 da ordem do 6a, com as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo7-<R|G>/<7a|7b|7c|7d>/` e os logs `/var/tmp/builds/claude-1000/nl3-1d-passo7-<R|G>-<parte>.log`. **Compilar e rodar no host antes de devolver, R e G**, sem janela, pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez: na 7a, `tst_arquivo_copia` e `tst_pasta_copias`; na 7b, na 7c e na 7d, `tst_retencao_abertura`, `tst_migracao_banco`, `tst_prova_restauracao`, `tst_adaptadores_copia`, `tst_estado_migracao` e `tst_retencao`; e, nas quatro, `tests/integracao/banco/tst_copia_banco.cpp` só por `-fsyntax-only` com as flags do build. O link do `tst_adaptadores_copia` no host pode usar `--unresolved-symbols=ignore-all` (só no host; nunca no patch nem no CMake). Não roda: build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 10. Proibições

- Sem apagar arquivo fora de `removerCopia`, e `removerCopia` só com nome do padrão e arquivo regular do dono com um vínculo, conferido de novo logo antes (L-53 no código do produto); sem seguir link; sem `rename` ou `renameat` sem `RENAME_NOREPLACE`; sem segundo sítio de `renameat2`.
- Sem DROP fora de `apagarDoAnterior`, e só com o literal do registro (`dropConferido`), depois de `conferirAntesDoDrop`; sem SQL montado ou concatenado (NF-34 c); sem DROP DATABASE.
- Sem DROP nem R de um lugar cuja cópia citada não foi achada e conferida.
- Sem limpeza dentro de `migrarBanco`; sem remover anterior `Retido`, `AConferir` ou de outra dona; sem usar o relógio local no prazo do anterior; sem remover cópia só pelo relógio local.
- Sem caminho, nome de arquivo, nome de banco ou valor em mensagem de erro (NF-18) nem em evento de log: os textos fixos desta ordem.
- Códigos novos permitidos: `copia.nome_fora_do_padrao`, `copia.destino_existe`, `migracao.limpeza_ocupada`. Os esboços do R, que não chegam ao G, não contam como códigos novos (E11).
- Sem mudar teste no G; sem mutação fora de D1 a D21 e dos 17 da cópia; sem travessão nem meia-risca em código, comentário, mensagem ou relatório.
- Sem `git` que escreve (o main commita); sem baixar nada (NF-05); sem tocar `docs/adr/**` nem o plano (o main aplica a seção 17).

## 11. Decisões do CTO nesta ordem

1. **Quatro partes.** A camada de arquivo (7a) fecha antes; a 7b e a 7c separam o anterior (banco) das cópias (disco); a 7d leva a trilha (S4) sem misturar o log com a regra de remoção. O plano previa 6 slots; a ordem tem 15, porque a ligação dos prazos na abertura, a pós-troca refeita, as guardas antes de cada DROP, o adaptador do DROP e a trilha precisam de prova própria.
2. **A regra de segurança mora na função de arquivo, não só na retenção.** Nome do padrão, arquivo regular do dono, um vínculo, e a mesma entrada logo antes.
3. **Um só `renameat2`**, coberto pelo D19; EINVAL é erro, nunca `rename` comum.
4. **Frentes novas, não métodos novos nas de hoje.** `ArquivosDaCopia` ficaria acima do teto de 5 (DA-3.1c.36), e `TrocaNoReal` só aceita o RENAME do par (ressalva 1 da segurança no 6c).
5. **Só a trava da base na abertura.** Posse e banco são conferidos antes de cada DROP e do R (S1, S2, E2): o literal sem nome de banco vale para o banco da conexão.
6. **Leitura do estado, plano e travas saem de `migracao_banco.cpp`** (L-17, E1): abertura e migração usam o mesmo código.
7. **Pós-troca sem resultado refeita antes de tudo** (P7, E4), só com o real na versão nova da marca e no N do binário.
8. **O DROP do anterior usa a espera limitada do RENAME**, extraída com o T3 inteiro (E15 b); a expiração tem código próprio.
9. **Remoção de cópia que não pode ser feita não para a abertura** (ausente ou insegura: contada e pulada; erro de sistema para).
10. **O retido é contado a cada abertura**, fonte do aviso da NL-I.444.
11. **NL-I.434, M3:** nada muda no teste; o Narciso confirma pela leitura na revisão da 7a.
12. **Residual declarado:** a janela entre o último `fstatat` e o `unlinkat` ou o `renameat2`, na pasta 0700 do dono; ADR-0010.
13. **Anterior sem a cópia citada não sai** (S5): a cópia é a segurança dos 30 dias depois da saída do anterior; sem ela, apagar o anterior apagaria a última forma de voltar. O lugar fica, conta em `anterioresSemCopia` (fonte de aviso, como o retido) e a próxima migração usa o outro lugar. Isso acrescenta uma condição ao prazo aprovado; vai ao líder junto com o ponto L2 (seção 16).

## 12. O que fica fora do passo 7

- A chamada de `retencaoNaAbertura` na abertura do app e a composição real das frentes: 8a.
- A limpeza contra o servidor nas duas famílias: 8b. A morte em P8: passo 9.
- O texto da ADR-0005 com o evento `migracao.limpeza`: passo 13, depois da resposta do líder (seção 16, ponto L3).
- Arquivo de outro dono: sem teste de unidade (exige root); a regra é a mesma de `conferirRegularDoDono`.
- `copia.relogio_suspeito` (S9: cópia com geração muito adiante do servidor; aviso, nunca remoção): declarado para o passo 13, com a regra dos dois relógios já impedindo a remoção errada.
- A saída do anterior retido e do anterior sem cópia (comando de apagar, aviso, documentação): NL-I.444, decisão do líder.

## 13. Pontos para o líder

Os da seção 16. Nenhum bloqueia a implementação na branch: cada um tem a recomendação do CTO, que a branch segue, reversível, e nenhum merge na `onda-3` acontece antes das respostas.

## 14. O que devolve

Por parte, em até 6 linhas: os arquivos tocados; as linhas vermelhas do R pela primeira asserção (nome e asserção que falhou) ou o verde do G, com os caminhos dos logs em `/var/tmp`; os pisos contados por script; a contagem das âncoras M3 e M4 (7a); e qualquer desvio, com o motivo. O detalhe vai num arquivo em `/var/tmp`, com o caminho no relatório.

## 15. Emendas da revisão da versão 1 (08/12/2026)

**Segurança:**

| Ressalva | Decisão | Onde e por quê |
|---|---|---|
| S1 (alta) posse antes de cada DROP e do R | aceita | `conferirAntesDoDrop` (3.2, átomo 7), na orquestração, porque o adaptador real não tem a frente de posse; linha `posse_cai_entre_drops` |
| S2 (alta) banco antes de cada DROP | aceita, com a E2 | o mesmo átomo, por `conferirBancoDoReal` contra a dona; vale para a `LimpezaInterrompida`; linha `banco_trocado_entre_drops` |
| S3 (alta) cópia só pelo relógio local | aceita como recomendação; **decisão do líder** (L2) | regra dos dois relógios na 7c (4.2), mais conservadora que a de hoje; linhas `salto_local_adiante_nao_remove` e `sem_servidor_nao_remove`; a DA-3.1d.9 só muda com o líder |
| S4 (alta) remoção sem trilha | aceita como recomendação; **decisão do líder** (L3) | parte 7d; o código vai na branch, o texto da ADR-0005 espera o líder. Recusado um ponto: o "identificador do banco" no evento; o log é local ao app de uma instalação, e o banco já é conferido antes de cada DROP; um identificador seria dado a mais sem uso |
| S5 (média-alta) cópia citada ausente | aceita | `preVooDaCopia` (átomo 9); o lugar fica e conta em `anterioresSemCopia`, sem parar a abertura (a retenção do outro lugar e das cópias segue); linha `citada_ausente_nao_apaga`; condição nova no prazo, junto do L2 |
| S6 (média) corrida | aceita | abertura com `O_NOFOLLOW`, `fstat` no descritor e `fstatat` com `st_dev` e `st_ino` logo antes; sem teste (a corrida não se monta em unidade); residual menor declarado |
| S7 (média-baixa) deslocamento da listagem | aceita | `openat(".")` próprio, sem `dup` nem `lseek` |
| S8 (média-baixa) `st_nlink` | aceita | em `conferirEntradaRegularDoDono`; linha `hardlink_nao_remove` |
| S9 (baixa) relógio local muito adiante | aceita como declaração | seção 12, para o passo 13; a regra dos dois relógios já impede a remoção errada |
| S10 (baixa) `arquivoNasceSoDoDono` com umask 077 | **recusada** | com umask 077, o mutante M3 (`0644`) cria 0600 e sobrevive; a linha nasceria verde e não mataria nada. O código fixa o modo pelo `open`, e o caso que mata o M3 é o umask 0 de hoje |
| NF-17 | aceita | seção 16, ponto L1 |

**Tech-lead:**

| Emenda | Decisão | Onde |
|---|---|---|
| E1 travas copiadas | aceita | `trava_da_migracao.{h,cpp}`, 3.1 e 3.2 |
| E2 banco antes do DROP | aceita | com a S2 |
| E3 cofre atrasado sem prova | aceita | linha `cofre_atrasado_nao_apaga` com o produto `cifradaQueSai`; se a fixture não couber, volta ao CTO |
| E4 P7 antes de tudo | aceita | fase 1 e fase 2 do corpo |
| E5 `limparAnterior` com três assuntos | aceita | átomos 8 a 12 |
| E6 `QString` contra `QByteArray` | aceita | `QByteArray` em toda a camada nova, conversão nomeada na fronteira |
| E7 `segundo_lugar` ambíguo | aceita | linha `dois_lugares` com `apagados=2` e a ordem por lugar |
| E8 marcas relidas | aceita | 4.2 |
| E9 fixture do binário mais novo | aceita | marca (1, 2), real em 2, produto de três versões do `k2_de_n3` |
| E10 errno do R | aceita | `erroDeGravacao(errno)` |
| E11 esboços | aceita | 2.4 e seção 10 |
| E12 âncora M4 | aceita | 2.2, linhas completas |
| E13 plano desatualizado | aceita | seção 17, texto pronto para o main |
| E14 valores indefinidos | aceita | L1 e `cifradaDoLugar` |
| E15 frentes e espera limitada | aceita | 3.2 |
| E16 fonte do `piso_suite` | aceita | seção 8 |

**Parada do executor do R7b (08/12/2026):** a falsa devolvia a marca com 8 colunas e as fixtures dos dois lugares não montavam. Aceita a opção 1 dele (conversão para 6 colunas sempre ligada, `trocaGravaInstante` desligado por padrão), com a marca do lugar 1 em (1, 2), o nome da cópia do padrão com arquivo no mapa, e a união dos DROP de k = 1 e k = 2 no produto da abertura; recusadas a opção 2 (conversão só com o gancho deixaria a falsa infiel ao adaptador nos testes de hoje), a 3 (versão nova inteira da ordem, sem necessidade) e a 4 (regravar a marca à mão esconderia o defeito da falsa). Texto na seção 3.5.

**Parada do executor do G7b (08/12/2026):** `conferirBancoDoReal` não é pública e seus textos falam da troca. Guarda local com textos próprios da limpeza e comentário da gêmea (L-17); recusadas a exportação de `pre_troca.h` e o uso de `conferirRealComoNoPasso2`; as três divergências menores confirmadas. Texto na seção 3.6.

**Revisões do G7b (08/12/2026):** T1 bloqueante restaurado no G7b2; R7b3 com duas linhas (S2 e S6) antes dele; S3 vence T5; S1 fica como janela registrada (sem reconexão); S4 já conforme ao T3; T6 à onda final; T4 e T7 aceitos no texto da 3.2. Texto na seção 3.7.

**Parada do executor do G7a2 (08/12/2026):** a linha `saida_fora_da_faixa` ficava vermelha por estouro de int64 no auxiliar do teste, e o nome produzido (ano 1816) é do padrão. Decidido R7a2b que retira a linha, sem linha nova (seção 2.5); itens 3 e 8 viram só código, a conferência de `nomeComR` fica como defesa. Recusadas a opção 1 (guarda antes de 1970: regra inventada, fora da 2.5, que só pegaria o valor do estouro por acaso) e a 2 (muda assinatura, contra a promessa da 2.5 de que o R7b, sobre `7accd78`, não é afetado). Pisos de nativo e Flatpak caem 1 da 7a2 em diante; `piso_suite` não muda.

## 16. Decisões só do líder (NF-17, DA-3.1d.9, ADR-0005, NL-I.444)

| Ponto | O que é | Recomendação do CTO | A branch pode seguir a recomendação antes da resposta? |
|---|---|---|---|
| L1, NF-17 "apagar dado" | o passo 7 escreve o código que apaga o original guardado e as cópias do usuário | seguir: o código nasce sem ligação ao app (a chamada é do 8a), e a primeira versão a terceiros com ele passa pelas 7 fases da L-70 adaptada (dupla validação em staging) | sim: implementar não apaga dado de ninguém; nada vai a terceiros sem o rito |
| L2, DA-3.1d.9 (prazo aprovado pelo líder) | (a) a cópia sai só quando o relógio local **e** o do servidor passam do prazo (S3); (b) o anterior só sai se a cópia citada existir e for conferida (S5) | aceitar os dois: só deixam a remoção mais tardia ou a impedem; nenhum dado sai mais cedo que pela regra de hoje | sim, nas partes 7b e 7c: é a direção conservadora; se o líder recusar, a volta é tirar uma condição, sem perda de dado. Sem merge antes da resposta |
| L3, ADR-0005 (lista de campos do log) | evento novo `migracao.limpeza`, com `acao`, `lugar`, `instanteServidor` e `codigo`, sem nome, caminho ou valor (S4) | aceitar: remover dado do usuário sem rastro deixa o usuário e o suporte sem como saber o que saiu e quando | sim, na parte 7d: um evento a mais no log local é reversível; o texto da ADR muda só depois do sim, no passo 13 |
| L4, NL-I.444 (anterior retido) | o que fazer com o original guardado que divergiu e, agora, com o que ficou sem a cópia | a opção (a) do CLO: aviso, comando de apagar sob a NF-17 e documentação, sem prazo automático | sim: o passo 7 só conta `retidos` e `anterioresSemCopia` e nunca os apaga, o que vale para (a) e (b); se o líder escolher (c), a ordem volta ao CTO |

Pergunta para o main levar ao líder por AskUserQuestion: L2 e L3 juntas (recomendação: aceitar as duas), e L4 se ainda não respondida.

## 17. Emenda do plano (E13), texto pronto para o main aplicar antes do R7a

Em `docs/pesquisa/onda3_NL-3.1d_plano.md`:

**Linha 214** (5.2, `tst_arquivo_copia`), troca inteira por:
"| `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` (existente) | `listagemTrazOsNomesDaPasta`, `renomeacaoComRNuncaSobrescreve`, `conferenciaDaCopiaNaoMudaNada`, `remocaoNaoSegueLinkSimbolico`, `remocaoSoDeArquivoRegularDoDono` (com o segundo vínculo); o umask do `arquivoNasceSoDoDono` já está fixado em 0 desde `5200561` (`tst_arquivo_copia.cpp:166`; NL-I.434, M3, confirmado pelo Narciso na revisão da 7a) | 7a |"

**Linha 215** (5.2, `tst_retencao_abertura`), troca inteira por:
"| `tests/unit/mid/persistencia/tst_retencao_abertura.cpp` (novo, operações falsas) | `limpezaNaOrdemDadosArquivoMarca`, `morteNaLimpezaRefazComRConservador`, `posTrocaSemResultadoRefeitaNaAbertura`, `prazoDoAnteriorNaAbertura` (7b); `limpezaSoNaAbertura`, `prazoDaCopiaNaAbertura` (7c); `limpezaDeixaTrilhaNoLog` (7d) | 7 |"
e, logo depois dela, a linha nova:
"| `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` (existente), passo 7 | `dropDoAnteriorSoComOLiteralDaVersao`, `esperaDoDropViraLimpezaOcupada` (7b); `camposDaLimpezaSoDaAllowlist` (7d) | 7 |"

**Linha 258** (seção 6, passo 7), troca inteira por:
"| 7 | Retenção na abertura, em quatro partes (ordem `docs/pesquisa/onda3_NL-3.1d_ordem_passo7.md`): 7a, em `arquivo_copia.h` e `.cpp`, a listagem, a renomeação com R por `renameat2` com `RENAME_NOREPLACE` (sítio único) e a remoção por `unlinkat`, só de arquivo regular do dono com um vínculo; 7b, `retencao_abertura.cpp` (novo), com a leitura do estado, o plano e as travas extraídos de `migracao_banco.cpp`, a pós-troca refeita antes de tudo, a limpeza do anterior com posse e banco conferidos antes de cada DROP e só com a cópia citada presente, e o adaptador do DROP; 7c, as cópias vencidas pelos dois relógios; 7d, o evento `migracao.limpeza`; `tst_arquivo_copia.cpp`, `tst_retencao_abertura.cpp`, `tst_adaptadores_copia.cpp`; as âncoras do `mutante_copia.sh` | backend-engineer (instância nova por parte) | security-engineer nas quatro partes; tech-lead na 7b e na 7d | os 15 slots, vermelhos no R e verdes no G, parte a parte; os 17 da cópia mortos no G7a | 6c |"

**DA-3.1d.9**, acréscimo ao fim do parágrafo:
"**Proposta do CTO de 08/12/2026, espera o líder (ressalvas S3 e S5 da segurança na ordem do passo 7):** a cópia sai só quando o relógio local e o instante do servidor lido na abertura passam do prazo, e sem o instante do servidor nada sai; o anterior só sai se a cópia citada pela marca existir e for arquivo regular do dono. As duas condições só atrasam ou impedem a remoção. A branch as implementa, reversíveis, sem merge antes da resposta."

**DA-3.1d.15**, acréscimo ao fim do parágrafo:
"**Proposta do CTO de 08/12/2026, espera o líder (ressalva S4 da segurança):** evento `migracao.limpeza` por DROP do anterior, renomeação com R e remoção de cópia, com `acao`, `lugar`, `instanteServidor` e `codigo`, sem nome, caminho ou valor. A branch o implementa (parte 7d); o texto da ADR-0005 muda no passo 13, depois do sim."
