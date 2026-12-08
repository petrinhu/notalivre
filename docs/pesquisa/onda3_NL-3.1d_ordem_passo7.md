<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 7 da NL-3.1d, retenção na abertura

Caetano (CTO), 08/12/2026, em modo autônomo do líder. Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, topo `374d0f9` (G6c4b commitado; os pares do 6c vão ao CI um a um). Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 1, passos 13 e 14; seção 2, P7 e P8; DA-3.1d.7, .9, .10, .11, .16 e .18; 4.3, D10 a D13 e D19; linha 7 da tabela da seção 6; 5.2, linhas de `tst_arquivo_copia` e `tst_retencao_abertura`). Modelo de forma: `docs/pesquisa/onda3_NL-3.1d_ordem_passo6c.md`.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte, instância nova a cada parte. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas três partes (é a remoção de dado do usuário, no banco e no disco: L-53 dentro do produto, NF-17 "apagar dado"); `tech-lead` na 7b (frentes novas, extração da leitura do estado, orquestração da abertura).

**O passo sai em três partes, em série, cada uma com R e G próprios** (decisão 1 da seção 11):

| Parte | Camada | Assunto |
|---|---|---|
| 7a | Mid (arquivo) | a listagem da pasta de cópias, a renomeação com R por `renameat2` com `RENAME_NOREPLACE` e a remoção por `unlinkat`, só de nome do padrão e só de arquivo regular do dono; um único sítio de `renameat2` para a publicação e para o R |
| 7b | Mid (orquestração) | `retencaoNaAbertura`: trava da base, leitura do estado (extraída do `migrarBanco`, L-17), conferência pós-troca refeita para o lugar sem resultado (P7), limpeza do anterior vencido na ordem dados, R, marca, e a refeitura conservadora depois de morte (P8); as frentes `LimpezaNoReal` e `ArquivosDaRetencao` e o adaptador real do DROP do anterior |
| 7c | Mid (orquestração) | a remoção das cópias vencidas na abertura, pelo `prazoDaCopia` do passo 3, e a prova de que só a abertura limpa |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e verde no host; a 7a espera o CI verde do G6c4b.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita.

## 0. Leia antes, e pare se a ordem divergir do código

- 7a: `src/mid/include/nl/mid/persistencia/arquivo_copia.h` e `pasta_copias.h` inteiros; `src/mid/persistencia/arquivo_copia.cpp` inteiro (em especial `nomeDaCopia`, `publicar` e o `renameat2` de `:285-287`, `conferirRegularDoDono` de `:158-166`); `src/mid/persistencia/retencao.h` e `retencao_nome.cpp` (`lerNomeDaCopia`, o formato do nome com e sem R); `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` inteiro (`UmaskZero` em `:41-48`, `arquivoNasceSoDoDono` em `:162-180`, `fallbackNuncaSobrescreve`, os ajudantes `gravaTudo`, `caminhoDaPasta`, `modoDe`, `instanteUtc`); `tests/unit/mid/persistencia/CMakeLists.txt:24-46`; `tools/mutacao/mutante_copia.sh:75-150` (as âncoras M3 e M4 em `arquivo_copia.cpp`).
- 7b: `src/mid/include/nl/mid/persistencia/migracao_banco.h` inteiro; `src/mid/persistencia/migracao_banco.cpp:32-341` (estado de antes, lugares, plano); `estado_migracao.h` e `.cpp:90-125` (`SituacaoDoLugar`, a `LimpezaInterrompida` só com aprovação); `entrada_do_estado.h` e `.cpp` (`marcaDaLinha`, `cifradaSaiDoAnterior`, `estadoDosCofres`, `lugaresOcupados`); `retencao.h` e `retencao.cpp` (`prazoDoAnterior`); `troca_do_banco.h` e `.cpp:139-200` (`conferenciaPosTroca`, `registrarResultadoPosTroca`); `adaptadores_copia.h` e `operacoes_copia_banco.cpp:319-430` (`renomearConferido`, `erroDaTroca`, `TrocaSqlNoReal` com a espera limitada); `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h:130-160` (`LiteraisDoAnterior`, `literaisDoDropDoAnterior`: tabelas primeiro, marca por último); `tests/unit/mid/persistencia/falsa_copia.h` (`FalsaOperacoes`, `marcaPrimeiro`, `agoraSegundosUtc`, `arquivos`, `instanteFixo`, `kApagarPrimeiro`, `conjuntoDoPar`, `Mundo`, `ObservadorFalso`); `tst_migracao_banco.cpp:85-100` (`operacoesDe`) e `:240` (`realEmK1`), e o `segundo_lugar` de `trocaUsaOLiteralDoPar` (modelo do anterior no segundo lugar).
- 7c: o mesmo da 7b, mais `retencao.cpp:41-62` (`prazoDaCopia`).

Pare e devolva ao CTO se: `literaisDoDropDoAnterior` não devolver a marca como último literal; `conferenciaPosTroca` precisar de algo além do plano, da origem e do produto; `OperacoesDaMigracao{` for montado em outro lugar além de `operacoesDe` e da composição; ou uma âncora do `mutante_copia.sh` mudar de contagem.

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

- `renameat2(2)`, man7.org (lido em 08/12/2026, https://man7.org/linux/man-pages/man2/rename.2.html): "RENAME_NOREPLACE: Don't overwrite newpath of the rename. Return an error if newpath already exists."; EEXIST: "flags contains RENAME_NOREPLACE and newpath already exists."; EINVAL: "The filesystem does not support one of the flags in flags."; "If oldpath refers to a symbolic link, the link is renamed."; wrapper desde o glibc 2.28. Consequência: a renomeação confere antes, por `fstatat` sem seguir link, que o nome é arquivo regular do dono; EINVAL nunca cai num `rename` sem a flag (que sobrescreveria), vira `copia.gravacao`.
- `unlink(2)` e `unlinkat(2)`, man7.org (https://man7.org/linux/man-pages/man2/unlink.2.html): "If the name referred to a symbolic link, the link is removed."; sem `AT_REMOVEDIR`, diretório dá EISDIR. Consequência: o `unlinkat` não segue link, mas a regra do produto é mais estreita: link, diretório, FIFO ou arquivo de outro dono não são removidos (recusa antes, por `fstatat`).
- `fdopendir(3p)`, man7.org (https://man7.org/linux/man-pages/man3/fdopendir.3p.html): depois do `fdopendir`, "the file descriptor is under the control of the system", e o `closedir` o fecha; o deslocamento do descritor no momento da chamada decide as entradas lidas. Consequência: a listagem usa uma cópia do descritor da pasta por `fcntl(F_DUPFD_CLOEXEC)` (o `fdopendir` não garante o `FD_CLOEXEC`), volta o deslocamento ao início (`lseek` a 0) antes do `fdopendir`, e fecha com `closedir`; o `PastaCopias` continua dono do descritor original.
- Corrida entre o `fstatat` e o `unlinkat`: a pasta é 0700 e do dono (`pasta_copias.h`); só um processo do próprio usuário troca o nome entre as duas chamadas. Residual BAIXO, declarado (decisão 12), para a ADR-0010 do passo 13.
- MySQL e MariaDB: o DROP TABLE espera o metadata lock como o RENAME (mesmas fontes da ordem do 6c, seção 1); por isso o DROP do anterior usa a mesma espera limitada do `TrocaSqlNoReal` (decisão 8).
- NL-I.434, M3: FATO, `tst_arquivo_copia.cpp:166` fixa o umask em 0 (`UmaskZero`) desde `5200561` (NL-3.1c, passo 3), antes do parecer do CISO de 29/11/2026; com umask 0, o mutante `0644` cria o arquivo com 0644 e o `QCOMPARE(modoDe(arquivo), 0600)` o mata, qualquer que seja o umask do runner. INFERÊNCIA: a observação do plano da NL-3.1c (`:821`) foi escrita sem ver o `UmaskZero`. A 7a não muda o slot. A prova é a leitura do código (o run do CI roda com o umask do runner, 022, e não exercita o caso 077); o Narciso confirma essa leitura na revisão da 7a (decisão 11).

## 2. Parte 7a (Mid): listagem, renomeação com R e remoção

### 2.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/arquivo_copia.h` (as três funções novas e o comentário do topo, que hoje diz "Esta fatia não apaga nem sobrescreve cópia").
- `src/mid/persistencia/arquivo_copia.cpp`.
- Testes: `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` e `tests/unit/mid/persistencia/CMakeLists.txt` (os quatro nomes no `foreach` de `:27-41`).
- `tools/mutacao/mutante_copia.sh`, só se uma âncora de `arquivo_copia.cpp` mudar de contagem (não deve: seção 2.2).
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `pasta_copias.*`, `retencao*.{h,cpp}`, `copia_seguranca.*`, `migracao_banco.*`, `src/foundation/**`, `.github/**`.

### 2.2 Contrato

Três funções públicas novas em `arquivo_copia.h`, implementadas em `arquivo_copia.cpp` (que pode incluir o cabeçalho privado `retencao.h`, como `.cpp` do mesmo alvo; o cabeçalho público não o inclui, NF-02):

- `[[nodiscard]] std::expected<std::vector<QString>, nl::base::Erro> listarCopias(const PastaCopias& pasta);` Todos os nomes da pasta, menos `.` e `..`, em ordem crescente de bytes, sem `stat` e sem filtro (o filtro é da retenção). `fcntl(descritor, F_DUPFD_CLOEXEC, 0)`, `lseek` a 0, `fdopendir`, `readdir`, `closedir`. Falha: `copia.leitura` ("não foi possível ler a pasta das cópias"), sem caminho.
- `[[nodiscard]] std::expected<QString, nl::base::Erro> renomearCopiaComR(const PastaCopias& pasta, const QString& nome, std::chrono::system_clock::time_point saida);` Na ordem: (1) `lerNomeDaCopia(nome)` válido e sem R; senão `copia.nome_fora_do_padrao` ("o nome não é de uma cópia do app; nada foi mudado"). (2) `fstatat(pasta, nome, AT_SYMLINK_NOFOLLOW)`: ENOENT é `copia.ausente`; não regular ou de outro dono é `copia.arquivo_inseguro`. (3) Nome novo: o nome sem `.nlcopia`, mais `-R`, mais o instante `AAAAMMDDTHHMMSSZ` de `saida`, mais `.nlcopia`. (4) `renameat2(..., RENAME_NOREPLACE)` pelo átomo único da decisão 3: EEXIST é `copia.destino_existe` ("já existe uma cópia com esse nome; nada foi mudado"); EINVAL e qualquer outro errno são `copia.gravacao`. (5) `fsync` da pasta; falha depois do nome trocado é `copia.gravacao` e o nome novo fica. Devolve o nome novo.
- `[[nodiscard]] std::expected<void, nl::base::Erro> removerCopia(const PastaCopias& pasta, const QString& nome);` Na ordem: (1) `lerNomeDaCopia(nome)` válido, com ou sem R; senão `copia.nome_fora_do_padrao`. (2) `fstatat` sem seguir link: ENOENT é `copia.ausente`; não regular (link, diretório, FIFO) ou de outro dono é `copia.arquivo_inseguro`, e nada é removido. (3) `unlinkat(pasta, nome, 0)`; falha é `copia.gravacao`. (4) `fsync` da pasta; falha é `copia.gravacao` (o nome já saiu).

**Átomos (NF-32, L-17), em `arquivo_copia.cpp`:**
- `renomearSemSobrescrever(int descritorDaPasta, const std::string& de, const std::string& para) -> int` (0 ou o errno): o **único** `renameat2` do arquivo, usado pelo caminho alternativo de `publicar` (`:285-287` hoje) e por `renomearCopiaComR`. Assim o D19 do 12b muta um sítio só e morre por `fallbackNuncaSobrescreve` e por `renomeacaoComRNuncaSobrescreve`.
- `textoDoInstanteUtc(std::chrono::system_clock::time_point) -> QString` (`AAAAMMDDTHHMMSSZ`): usado por `nomeDaCopia` e pelo nome com R.
- `conferirEntradaRegularDoDono(int descritorDaPasta, const std::string& nome) -> std::expected<void, Erro>` (`fstatat` sem seguir link; os códigos do passo (2) acima): usado pelas duas funções novas.

As linhas âncora do `mutante_copia.sh` em `arquivo_copia.cpp` (M3, `constexpr mode_t modoArquivoPrivado = 0600;`, e M4, a linha do `linkat`) não mudam de texto nem aparecem de novo: o executor confere com `grep -c -F` que cada uma dá 1, antes e depois.

### 2.3 Testes (`tst_arquivo_copia`, quatro slots novos, cada um entrada nova de CTest)

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `listagemTrazOsNomesDaPasta` | sem linhas | pasta com duas cópias gravadas (`gravaTudo`), uma subpasta `sub` e um link `lnk` para uma delas | `QCOMPARE` da lista juntada por `|` com os quatro nomes em ordem de bytes | nenhum `.` nem `..` |
| `renomeacaoComRNuncaSobrescreve` (nome do plano) | `renomeia_com_r`; `destino_existe` (arquivo regular com o nome de destino e conteúdo `outro`); `ja_tem_r` (o nome já tem R); `link_simbolico` (link com nome do padrão para uma cópia) | cópia `nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL)`; `saida` = 2026-12-01 00:00:00 UTC | `QCOMPARE` do nome devolvido ou do código: `copia-20261128T183900Z-0001020304050607-R20261201T000000Z.nlcopia`, `copia.destino_existe`, `copia.nome_fora_do_padrao`, `copia.arquivo_inseguro` | `renomeia_com_r`: o nome antigo não existe, o novo tem o conteúdo e o modo 0600; `destino_existe`: os dois arquivos com o conteúdo de antes; `link_simbolico`: o link e o alvo intactos |
| `remocaoNaoSegueLinkSimbolico` (nome do plano) | sem linhas | arquivo regular `alvo.txt` fora da pasta; na pasta, um link com nome do padrão para ele | `QCOMPARE` do código: `copia.arquivo_inseguro` | o link e o alvo existem, o alvo com o conteúdo de antes |
| `remocaoSoDeArquivoRegularDoDono` (nome do plano) | `regular_do_dono`; `diretorio` (subpasta com nome do padrão); `fifo` (`mkfifo` com nome do padrão); `fora_do_padrao` (arquivo regular `notas.txt`); `ausente` | pasta das cópias | `QCOMPARE` de `<ok>` ou do código: `<ok>`, `copia.arquivo_inseguro`, `copia.arquivo_inseguro`, `copia.nome_fora_do_padrao`, `copia.ausente` | `regular_do_dono`: o arquivo sumiu; as outras: a entrada existe como antes |

Arquivo de outro dono não se monta sem root: fica pela leitura do diff, e o `conferirRegularDoDono` de hoje já tem o mesmo teste de dono (declarado, seção 12).

### 2.4 R7a e G7a

- **R7a:** os quatro slots e as quatro entradas de CMake; as três funções declaradas, com esboço que devolve `copia.nao_implementado` (a listagem, vetor vazio). Esperado: **11 linhas vermelhas pela primeira asserção** (1 + 4 + 1 + 5), o resto verde, nenhuma nascida verde.
- **G7a:** o código e os átomos da 2.2, sem mudar teste; o CI do G mostra os 17 mutantes da cópia mortos (M3 e M4 inclusive). Pisos na seção 8.

## 3. Parte 7b (Mid): a abertura, o anterior e a pós-troca refeita

### 3.1 Arquivos

**Pode tocar (e só estes):**
- `src/mid/include/nl/mid/persistencia/migracao_banco.h` (as duas frentes, os dois membros de `OperacoesDaMigracao`, `ResumoDaRetencao` e `retencaoNaAbertura`).
- `src/mid/persistencia/leitura_do_estado.h` e `.cpp` (novos, privados): o estado de antes e o plano, movidos de `migracao_banco.cpp` sem mudar comportamento (decisão 6).
- `src/mid/persistencia/entrada_do_estado.h` e `.cpp` (só tirar `estadoDosCofres` do namespace anônimo e declará-lo no cabeçalho, sem mudar o corpo).
- `src/mid/persistencia/retencao_abertura.h` e `.cpp` (novos, privados).
- `src/mid/persistencia/migracao_banco.cpp` (só a remoção do que foi movido e o `#include`).
- `src/mid/persistencia/troca_do_banco.h` e `.cpp` (só expor `conferenciaPosTroca` e `registrarResultadoPosTroca` no cabeçalho privado, sem mudar o corpo).
- `src/mid/persistencia/adaptadores_copia.h`, `operacoes_copia_banco.cpp` (o adaptador `LimpezaSqlNoReal`, o átomo `dropConferido`, a espera limitada extraída) e `arquivos_da_copia.cpp` (o adaptador `ArquivosDaRetencaoEmDisco`).
- `src/mid/persistencia/CMakeLists.txt` (os dois `.cpp` novos).
- Testes: `falsa_copia.h`, `tst_retencao_abertura.cpp` (novo), `tst_migracao_banco.cpp` (só a mudança de `operacoesDe` e de `realEmK1` para a `falsa_copia.h`), `tst_adaptadores_copia.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`.
- No G, e só no G: os dois arquivos de piso.

**Não pode tocar:** `arquivo_copia.*` (fechado na 7a), `retencao.{h,cpp}`, `retencao_nome.cpp`, `estado_migracao.*`, `copia_seguranca.*`, `banco_temporario.*`, `src/foundation/**`, `tools/**`, `.github/**`.

### 3.2 Contrato

**Frentes novas, em `migracao_banco.h`:**
- `class LimpezaNoReal { virtual Resultado<void> apagarDoAnterior(const nl::foundation::sql::Ddl& apagar, nl::foundation::sql::LugarAnterior lugar, int versaoAnterior) = 0; };`
- `class ArquivosDaRetencao { virtual Resultado<std::vector<QString>> listarCopias() = 0; virtual Resultado<QString> renomearComR(const QString& nome, std::chrono::system_clock::time_point saida) = 0; virtual Resultado<void> removerCopia(const QString& nome) = 0; };`
- `OperacoesDaMigracao` ganha, por último, `LimpezaNoReal& limpeza;` e `ArquivosDaRetencao& retencao;`. O `operacoesDe` muda junto.
- `struct ResumoDaRetencao { int anterioresApagados = 0; int resultadosGravados = 0; int retidos = 0; int copiasRenomeadas = 0; int copiasRemovidas = 0; int copiasGuardadas = 0; int copiasIgnoradas = 0; };` (os três últimos ficam 0 até a 7c).
- `[[nodiscard]] std::expected<ResumoDaRetencao, nl::base::Erro> retencaoNaAbertura(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto, ObservadorDaMigracao& observador);` Quem a chama na abertura, antes de `migrarBanco`, é a composição do 8a.

**Leitura do estado e plano (decisão 6):** o alias `Passo`, `recusaDe`, `EstadoDeAntes`, `LeituraDoReal`, `MarcasDosLugares`, `restoNoTrabalho`, `lerMarcaDoLugar`, `lerVersaoETabelasDoReal`, `lerMarcasDosLugares`, `decidirEstadoDeAntes`, `lerEstadoDeAntes` (`migracao_banco.cpp:29-241`) e `planoDaMigracao` (`:309-342`) saem do namespace anônimo de `migracao_banco.cpp` para `leitura_do_estado.{h,cpp}`, com o mesmo texto, no namespace `nl::mid::persistencia`; `migracao_banco.cpp` passa a incluí-los. O que eles usam e ainda está no namespace anônimo (o executor confere por compilação) vai junto; os auxiliares públicos (`entradasDoCatalogo`, `nomesDasTabelas`) já vêm de `catalogo_copia_produto.h`. Os testes do 6a ao 6c provam que nada mudou. Se o bloco arrastar mais que isso, o executor para e devolve ao CTO.

**Átomos (NF-32), em `retencao_abertura.cpp`, na ordem do fluxo:**
1. `retencaoNaAbertura`: `travar(BaseDoMigrador)` (só a base; decisão 5); o corpo; soltura da base em todo caminho, inclusive com exceção (T3, molde de `soltarTravaNaExcecao`). O primeiro erro sai na hora.
2. Corpo: `bancoDaConexaoReal()` (o nome que `lerEstadoDeAntes` recebe; sem a recusa de nome do passo 2 da migração, que é dela); `lerEstadoDeAntes(operacoes, produto, banco, eventoLocal)`, com um `EventoDaMigracao` local que não vai a lugar nenhum; a recusa (`RecusaDaMigracao`) sai como o `Erro` dela (`.erro`). Com algum lugar ocupado, `agoraDoServidor` uma vez (por `instanteDaLinha`, como em `conferirLugares`) e `estadoDosCofres(operacoes.cofres, cifrada)` uma vez, com `cifrada` = `cifradaSaiDoAnterior(produto, k, versaoDoReal)` de algum lugar ocupado; nunca `EmDia` fixo (o revisor confere pela leitura, seção 12). Depois, `decidirLugar` para o primeiro lugar e, em seguida, para o segundo.
3. `decidirLugar(...)`, por `switch` sem `default` sobre `SituacaoDoLugar`: `Livre`, nada; `AConferir`, `refazerPosTroca`; `Guardado`, `prazoDoAnterior(*marca.troca, marca.resultado, cifradaDoLugar, cofres, agora do servidor)` e, se `sai`, `limparAnterior` (a marca de um lugar `Guardado` sempre tem `troca`: `marcaCompleta`, `estado_migracao.cpp:39-42`, recusa antes a marca sem ela); `Retido`, soma em `retidos` e nada mais; `LimpezaInterrompida`, `limparAnterior` sem prazo (ele já venceu antes da morte, P8).
4. `refazerPosTroca(...)` (P7, decisão 7): só se a versão do real é igual à `versaoNova` da marca e ao N do binário (a regra 3 de `estadoDoBanco` já garante a `versaoNova` menor ou igual à do real); senão, nada (o lugar segue `AConferir`). Monta o plano por `planoDaMigracao(produto, k, catalogoDeCopiaDaVersao(produto, k), lugar)`, chama `conferenciaPosTroca(operacoes.origem, plano, produto)` e `registrarResultadoPosTroca(operacoes.trocaNoReal, lugar, resultado)`; soma em `resultadosGravados` e, se `Retido`, em `retidos`. Nada é apagado nesta abertura para esse lugar.
5. `limparAnterior(...)` (DA-3.1d.9, ordem dados, R, marca):
   - `possuiABase()` verdadeiro, senão `migracao.trava_perdida`;
   - `literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar)`: todos menos o último são de dados, o último é o da marca;
   - para cada literal de dados cuja tabela (`tabelaDoLiteral`, abaixo) está entre as tabelas do real lidas no passo 2, `apagarDoAnterior(literal, lugar, k)`; depois do primeiro DROP de dados, o observador recebe `P8` (o passo 9 mata ali);
   - `renomearCopiaDoAnterior(...)`: `listarCopias()`; se um nome é igual, byte a byte, ao `nomeDaCopia` da marca, `renomearComR(nome, operacoes.tempo.agora())` (relógio **local**, só para o arquivo; ressalva d do Narciso) e soma em `copiasRenomeadas`; se só existe o mesmo nome com R (morte depois do R), nada; se não existe, nada;
   - `possuiABase()` de novo, e `apagarDoAnterior(literalDaMarca, lugar, k)`; soma em `anterioresApagados`.
6. `tabelaDoLiteral(const sql::Ddl&) -> QByteArrayView`: o texto depois de `DROP TABLE `. Vale pelo formato que `conferirLiteraisDoAnterior` já garante no passo 0 (6c1); texto fora dele é `copia.catalogo_invalido`.

**Adaptadores reais:**
- `LimpezaSqlNoReal final : public LimpezaNoReal`, em `operacoes_copia_banco.cpp`, sobre o executor da conexão do app e com o catálogo do produto: antes de qualquer ida ao servidor, o átomo puro `dropConferido(apagar, k, lugar, produto)` exige que o texto seja exatamente um dos literais de `literaisDoDropDoAnterior(produto.dropsDoAnterior, k, lugar)`; senão `migracao.ddl_fora_da_lista`. Depois, o DROP pela mesma espera limitada do RENAME: a sequência `SET SESSION lock_wait_timeout = 30`, DDL, `SET SESSION lock_wait_timeout = DEFAULT` (T3) sai de `TrocaSqlNoReal` para o átomo `executarComEsperaLimitada(Executor&, const Ddl&)`, usado pelos dois (L-17). A expiração (`sql.espera_esgotada`) vira `migracao.limpeza_ocupada` ("outra conexão está usando o banco; a limpeza do original guardado fica para a próxima abertura") pelo átomo `erroDaLimpeza`, gêmeo de `erroDaTroca`. A composição real é do 8a.
- `ArquivosDaRetencaoEmDisco final : public ArquivosDaRetencao`, em `arquivos_da_copia.cpp`, sobre a `PastaCopias`: chama as três funções da 7a, sem lógica própria.

### 3.3 Testes

**A falsa, só opt-in ou sem efeito nos testes de hoje:**
- `FalsaOperacoes` implementa `LimpezaNoReal`: grava `real:drop:<texto>`; falha `real:drop` para literal de dados e `real:drop_marca` para o da marca; sem falha, tira do real a tabela do texto e, se é a marca, zera `marcaPrimeiro` ou `marcaSegundo`.
- `FalsaOperacoes` implementa `ArquivosDaRetencao` sobre o mapa `arquivos`: `arquivo:listar` (os nomes do mapa, em ordem); `arquivo:renomear:<de>:<para>` (o nome novo pela mesma regra da 7a); `arquivo:remover:<nome>`; chaves de falha iguais aos prefixos; `std::set<QString> removerInseguro` (devolve `copia.arquivo_inseguro` e não remove).
- Ganchos novos: `bool trocaGravaInstante` (a gravação dos dados da troca põe `agoraSegundosUtc` em `troca_em`, como o `UTC_TIMESTAMP()` do servidor; desligado, fica o nulo de hoje, e a marca sem `troca` é `migracao.estado_inconsistente` na leitura seguinte, por `marcaCompleta`; por isso o `anteriorGuardado` o liga) e `std::optional<std::chrono::system_clock::time_point> agoraLocal` (quando presente, `agora()` o devolve no lugar de `instanteFixo()`).
- `operacoesDe` e `realEmK1` mudam de `tst_migracao_banco.cpp` para `falsa_copia.h`, com o que eles usam, sem mudar texto.
- Ajudantes de teste em `falsa_copia.h`: `textoDoAnterior(const std::expected<ResumoDaRetencao, Erro>&)` dá `apagados=%1 gravados=%2 retidos=%3 renomeadas=%4` ou o código do erro; `anteriorGuardado(Mundo&, LugarAnterior)`: `realEmK1`, `trocaGravaInstante`, `agoraSegundosUtc` = T0 (os segundos de `instanteFixo()`), `migrarBanco` até `migrado` (o segundo lugar como no `segundo_lugar` de `trocaUsaOLiteralDoPar`), e o diário limpo.

**`tst_retencao_abertura` (novo, cada slot entrada nova de CTest). Em todas as linhas, a primeira asserção é o `QCOMPARE` de `textoDoAnterior(resultado)`:**

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `limpezaNaOrdemDadosArquivoMarca` (nome do plano) | `primeiro_lugar`, `segundo_lugar`, `trava_perdida_nao_apaga` (`posseDaBase` falso) | `anteriorGuardado`; servidor em T0 + 48 h; local em `instanteFixo()` + 48 h | `apagados=1 gravados=0 retidos=0 renomeadas=1` nas duas primeiras; `migracao.trava_perdida` na terceira | todo `real:drop:` de dados < `arquivo:renomear:` < `real:drop:DROP TABLE nl_ant_marca` (ou `nl_ant2_marca`); o nome novo é o da marca com `-R` e o instante local; nenhuma tabela do lugar no real; `travas` vazio. Na terceira: nenhum `real:drop:` e nenhum `arquivo:renomear:` |
| `morteNaLimpezaRefazComRConservador` (nome do plano) | `morte_antes_do_r` (falha `arquivo:renomear` na primeira abertura), `morte_depois_do_r` (falha `real:drop_marca` na primeira) | `anteriorGuardado`; servidor em T0 + 48 h; primeira abertura com local L1; segunda, sem falhas, com local L1 + 1 h | o resumo da **segunda** abertura: `apagados=1 gravados=0 retidos=0 renomeadas=1` e `apagados=1 gravados=0 retidos=0 renomeadas=0` | na segunda: nenhum `real:drop:` de dados, só o da marca; `morte_antes_do_r`: o R do nome é L1 + 1 h (mais tarde que o real, conservador); `morte_depois_do_r`: nenhum `arquivo:renomear:` |
| `posTrocaSemResultadoRefeitaNaAbertura` | `aprovada`, `divergente` (o teste muda o valor de uma linha de `nl_ant_t_itens` na falsa, direto, depois do `anteriorGuardado`; não pelo mecanismo da 6c3, que faria a própria migração sair `migrado_retido`), `binario_mais_novo_nao_confere` (a abertura recebe o produto de três versões do `k2_de_n3` de `geracaoUsaOCatalogoDoNDoBanco`: o real fica em 2, abaixo do N 3 do binário; se esse catálogo não cobrir k = 1, a linha volta ao CTO) | `anteriorGuardado`; a coluna do resultado da marca volta a nulo; servidor em T0 + 1 h | `apagados=0 gravados=1 retidos=0 renomeadas=0`; `apagados=0 gravados=1 retidos=1 renomeadas=0`; `apagados=0 gravados=0 retidos=0 renomeadas=0` | `real:resultado:primeiro:aprovada`, `real:resultado:primeiro:retido`; na terceira, nenhum `real:resultado:` e nenhum `origem:transacao:inicio` |
| `prazoDoAnteriorNaAbertura` | `anterior_47h59_fica` (servidor T0 + 48 h menos 1 s), `anterior_48h_sai` (T0 + 48 h), `pelo_servidor_nao_pelo_local` (servidor T0 + 1 h, local + 100 h), `retido_fica_e_conta` (resultado 2, servidor T0 + 100 h), `marca_alheia_nao_apaga` (a dona da marca vira `outro_banco`), `servidor_atras_nao_remove` (servidor T0 menos 1 h) | `anteriorGuardado` | `apagados=0 gravados=0 retidos=0 renomeadas=0`; `apagados=1 gravados=0 retidos=0 renomeadas=1`; `apagados=0 ...`; `apagados=0 gravados=0 retidos=1 renomeadas=0`; `migracao.anterior_alheio`; `apagados=0 ...` | nas que ficam, nenhum `real:drop:` e nenhum `arquivo:renomear:` |

**`tst_adaptadores_copia`, dois slots novos, sem linhas, cada um com uma `QCOMPARE` só das respostas juntadas por espaço:**
- `dropDoAnteriorSoComOLiteralDaVersao`: `dropConferido` sobre `catalogoDeTeste()` (S12) com, na ordem, o primeiro DROP de `kApagarPrimeiro` com a chave (1, primeiro); o DROP da marca de `kApagarPrimeiro` com a mesma chave; o primeiro de `kApagarSegundo` com a chave (1, primeiro); o RENAME de S12 do lugar 1 e banco 1; `DROP TABLE t_itens`; o primeiro de `kApagarPrimeiro` com a chave (2, primeiro). Esperado: `sim sim nao nao nao nao`.
- `esperaDoDropViraLimpezaOcupada`: `erroDaLimpeza` sobre `sql.espera_esgotada` e sobre `sql.execucao`. Esperado: `migracao.limpeza_ocupada sql.execucao`.

### 3.4 R7b e G7b

- **R7b:** a falsa, os ajudantes e a mudança de `operacoesDe` e `realEmK1`; o executável novo e as entradas de CMake; as frentes, os membros e `ResumoDaRetencao` declarados; `retencaoNaAbertura` como esboço que devolve `migracao.nao_implementado` sem tocar frente; `dropConferido` como esboço que devolve sucesso; `erroDaLimpeza` como esboço que devolve o erro como veio; os adaptadores reais declarados com corpo que devolve `migracao.nao_implementado`. `migracao_banco.cpp` sem mudança. Esperado: **16 linhas vermelhas pela primeira asserção** (3 + 2 + 3 + 6 + 1 + 1), o resto verde, nenhuma nascida verde.
- **G7b:** a extração da leitura do estado, os átomos, os adaptadores e `troca_do_banco.h`, sem mudar teste. Pisos na seção 8.

## 4. Parte 7c (Mid): as cópias vencidas e só na abertura

### 4.1 Arquivos

**Pode tocar (e só estes):** `src/mid/persistencia/retencao_abertura.cpp` (o átomo novo e a chamada no fim do corpo); testes: `falsa_copia.h` (o ajudante `textoDasCopias`), `tst_retencao_abertura.cpp`, `tests/unit/mid/persistencia/CMakeLists.txt`. No G, os dois arquivos de piso. Nada mais.

### 4.2 Contrato

`removerCopiasVencidas(...)`, chamado no corpo depois dos dois lugares: `listarCopias()`; `nomesCitados` = os `nomeDaCopia` das marcas que **continuam** no real depois desta abertura (um lugar limpo agora não cita mais); para cada nome, `prazoDaCopia(nome, nomesCitados, agora local)`: nome fora do padrão soma em `copiasIgnoradas` e não é tocado; `sai` chama `removerCopia` e soma em `copiasRemovidas`; não `sai` soma em `copiasGuardadas`. Erro de `removerCopia`: `copia.ausente` e `copia.arquivo_inseguro` somam em `copiasIgnoradas` e a lista segue; qualquer outro erro sai na hora (decisão 9). Nenhuma remoção fora de `retencaoNaAbertura`.

### 4.3 Testes

Ajudante `textoDasCopias(resultado)`: `removidas=%1 guardadas=%2 ignoradas=%3` ou o código do erro. L é o local da abertura.

| Slot | Linhas | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `limpezaSoNaAbertura` (nome do plano) | sem linhas | mundo A: `anteriorGuardado`, servidor em T0 + 48 h, mais uma cópia sem anterior gerada em L menos 48 h menos 30 dias menos 1 s; mundo B, igual | no mundo A, `textoDoAnterior` e `textoDasCopias` juntados por ` | `: `apagados=1 gravados=0 retidos=0 renomeadas=1 | removidas=1 guardadas=1 ignoradas=0` | no mundo B, `migrarBanco` (nada a migrar): nenhum `real:drop:`, `arquivo:renomear:` nem `arquivo:remover:` no diário; as tabelas `nl_ant_` e os dois arquivos ficam |
| `prazoDaCopiaNaAbertura` | `sem_anterior_vencida_sai` (geração em L menos 48 h menos 30 dias); `sem_anterior_um_segundo_antes_fica` (mais 1 s); `com_r_vencida_sai` (R em L menos 30 dias); `citada_fica` (o nome da marca de `anteriorGuardado`, servidor em T0 + 1 h, L = `instanteFixo()` mais 100 dias, que venceria a cópia se ela não fosse citada); `fora_do_padrao_fica` (`notas.txt`); `relogio_local_atras_nao_remove` (geração em L mais 1 h); `insegura_ignorada` (duas vencidas, uma em `removerInseguro`) | `realEmK1` sem anterior, menos na `citada_fica`; os arquivos postos direto no mapa da falsa | `QCOMPARE` de `textoDasCopias`: `removidas=1 guardadas=0 ignoradas=0`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=1 guardadas=0 ignoradas=0`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=0 guardadas=0 ignoradas=1`; `removidas=0 guardadas=1 ignoradas=0`; `removidas=1 guardadas=0 ignoradas=1` | nas que ficam, nenhum `arquivo:remover:`; `fora_do_padrao_fica`, o arquivo existe |

### 4.4 R7c e G7c

- **R7c:** o ajudante e os dois slots; nenhum esboço novo (o corpo da 7b não remove cópia e deixa os três contadores em 0). Esperado: **8 linhas vermelhas pela primeira asserção** (1 + 7), o resto verde, nenhuma nascida verde. Os slots da 7b não mudam: usam só `textoDoAnterior`.
- **G7c:** `removerCopiasVencidas` e a chamada. Pisos na seção 8.

## 5. Para o 12b, em resumo

- D10 a D13 continuam sobre `retencao.cpp` (passo 3); a 7b e a 7c provam a ligação na abertura.
- D19: o sítio único de `renomearSemSobrescrever`, morto por `fallbackNuncaSobrescreve` e por `renomeacaoComRNuncaSobrescreve`.
- Candidatos do 12b, se o líder quiser estender a lista (NF-12): a guarda de `dropConferido` (`dropDoAnteriorSoComOLiteralDaVersao`) e a de `conferirEntradaRegularDoDono` (`remocaoSoDeArquivoRegularDoDono`). Fora de D1 a D21 não se cria mutante sem o líder (P2 e P8).

## 6. Slots de integração

Nenhum neste passo. A limpeza contra o servidor é do 8b (`limpezaDoAnteriorNaAberturaComRelogioInjetado`, `segundaMigracaoComAnteriorGuardado`), e a morte em P8 é do passo 9. As linhas `slots:` não mudam.

## 7. As âncoras do `mutante_copia.sh`

Só a 7a toca um arquivo mutado (`arquivo_copia.cpp`). As âncoras M3 e M4 ficam com contagem 1; se não ficarem, o executor ajusta o script no mesmo commit do G7a, com a conta no comentário. O CI do G7a mostra os 17 mortos; a 7b e a 7c não tocam arquivo mutado.

## 8. Pisos, no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada nova conta linhas mais 2; entrada sem linhas conta 3; linha nova em entrada existente conta 1. Os três executáveis registram uma entrada de CTest por slot. **Base:** 2748 nativo (nas quatro distros), 2466 Flatpak, `piso_suite` 555, depois do G6c4b (contados por script). Se o CI de um par do 6c corrigir a base, cada parte soma a partir do medido.

| Parte | Conta | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|
| 7a | `listagemTrazOsNomesDaPasta` 3; `renomeacaoComRNuncaSobrescreve` 4 + 2 = 6; `remocaoNaoSegueLinkSimbolico` 3; `remocaoSoDeArquivoRegularDoDono` 5 + 2 = 7; total +19 | 2767 | 2485 | 559 |
| 7b | `limpezaNaOrdemDadosArquivoMarca` 3 + 2 = 5; `morteNaLimpezaRefazComRConservador` 2 + 2 = 4; `posTrocaSemResultadoRefeitaNaAbertura` 3 + 2 = 5; `prazoDoAnteriorNaAbertura` 6 + 2 = 8; `dropDoAnteriorSoComOLiteralDaVersao` 3; `esperaDoDropViraLimpezaOcupada` 3; total +28 | 2795 | 2513 | 565 |
| 7c | `limpezaSoNaAbertura` 3; `prazoDaCopiaNaAbertura` 7 + 2 = 9; total +12 | 2807 | 2525 | 567 |

Todos ESTIMADOS. O executor confirma por script, antes do G, que `tst_arquivo_copia`, `tst_retencao_abertura` e `tst_adaptadores_copia` rodam no Flatpak (nenhuma linha em `flatpak/testes_fora_do_flatpak.txt`) e recalcula; o run mede.

## 9. Compilação e execução (trabalho pesado)

Vale a seção 8 da ordem do 6a, com as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo7-<R|G>/<7a|7b|7c>/` e os logs `/var/tmp/builds/claude-1000/nl3-1d-passo7-<R|G>-<parte>.log`. **Compilar e rodar no host antes de devolver, R e G**, sem janela, pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez: na 7a, `tst_arquivo_copia` e `tst_pasta_copias`; na 7b e na 7c, `tst_retencao_abertura`, `tst_migracao_banco`, `tst_prova_restauracao`, `tst_adaptadores_copia`, `tst_estado_migracao` e `tst_retencao`; e, nas três, `tests/integracao/banco/tst_copia_banco.cpp` só por `-fsyntax-only` com as flags do build. O link do `tst_adaptadores_copia` no host pode usar `--unresolved-symbols=ignore-all` (só no host; nunca no patch nem no CMake). Não roda: build completo, CTest, contêiner, `mutante_copia.sh`. O CI é o portão.

## 10. Proibições

- Sem apagar arquivo fora de `removerCopia`, e `removerCopia` só com nome do padrão e arquivo regular do dono (L-53 no código do produto); sem seguir link; sem `rename` ou `renameat` sem `RENAME_NOREPLACE`; sem segundo sítio de `renameat2`.
- Sem DROP fora de `apagarDoAnterior`, e só com o literal do registro (`dropConferido`); sem SQL montado ou concatenado (NF-34 c); sem DROP DATABASE.
- Sem limpeza dentro de `migrarBanco`; sem remover anterior `Retido`, `AConferir` ou de outra dona; sem usar o relógio local no prazo do anterior nem o do servidor no da cópia.
- Sem caminho, nome de arquivo, nome de banco ou valor em mensagem de erro (NF-18): os textos fixos desta ordem.
- Códigos novos permitidos: `copia.nome_fora_do_padrao`, `copia.destino_existe`, `migracao.limpeza_ocupada`. Nenhum outro.
- Sem mudar teste no G; sem mutação fora de D1 a D21 e dos 17 da cópia; sem travessão nem meia-risca em código, comentário, mensagem ou relatório.
- Sem `git` que escreve (o main commita); sem baixar nada (NF-05).

## 11. Decisões do CTO nesta ordem

1. **Três partes.** A camada de arquivo (7a) não depende da orquestração e fecha antes; a 7b e a 7c separam o anterior (banco) das cópias (disco), cada uma com R vermelho próprio. O plano previa 6 slots; a ordem tem 12, porque a ligação dos prazos na abertura (servidor para o anterior, local para a cópia), a pós-troca refeita (P7) e o adaptador do DROP precisam de prova própria.
2. **A regra de segurança mora na função de arquivo, não só na retenção.** `renomearCopiaComR` e `removerCopia` recusam nome fora do padrão e entrada que não seja arquivo regular do dono, mesmo que a retenção já filtre: a guarda fica no último ponto antes do sistema.
3. **Um só `renameat2`.** A publicação e o R passam por `renomearSemSobrescrever`; o D19 cobre os dois. EINVAL (sistema de arquivos sem a flag) é erro, nunca `rename` comum.
4. **Frentes novas, não métodos novos nas de hoje.** `ArquivosDaCopia` ficaria com cinco métodos, o teto (DA-3.1c.36), e `TrocaNoReal` só aceita o RENAME do par (ressalva 1 da segurança no 6c). `LimpezaNoReal` tem o próprio conferidor de literal.
5. **Só a trava da base na abertura.** Ela exclui quem escreve e a migração de outra instância; a posse é conferida antes da limpeza de cada lugar e antes do DROP da marca. A trava do restauro não entra: a limpeza não toca o banco de trabalho.
6. **A leitura do estado sai de `migracao_banco.cpp`** para `leitura_do_estado.{h,cpp}` (L-17): a abertura e a migração leem o estado pelo mesmo código.
7. **A pós-troca sem resultado é refeita na abertura** (seção 2, P7 do plano), só quando o real está na versão nova da marca e no N do binário; senão o lugar segue `AConferir`, nada é apagado e a próxima migração usa o outro lugar.
8. **O DROP do anterior usa a espera limitada do RENAME** (L-17 da ressalva 3 da segurança no 6c), extraída para um átomo; a expiração tem código próprio, `migracao.limpeza_ocupada`.
9. **Remoção de cópia que não pode ser feita não para a abertura.** Arquivo que sumiu ou inseguro é contado e pulado; erro de sistema para. Assim um link com nome do padrão não bloqueia para sempre a limpeza das outras cópias.
10. **O retido é contado a cada abertura** (`retidos` no resumo), para ser a fonte do aviso que a NL-I.444 pede à interface e à CLI. A forma do aviso e o que fazer com o retido seguem com o líder (seção 13).
11. **NL-I.434, M3:** nada muda no teste (FATO da seção 1). Como isso encerra uma ressalva do CISO pela leitura do código, e não por um teste novo, o Narciso confirma na revisão da 7a; com a confirmação, o main registra no `TODO.md`.
12. **Residual declarado:** a corrida entre `fstatat` e `unlinkat` ou `renameat2`, dentro da pasta 0700 do dono; vai à ADR-0010 do passo 13.

## 12. O que fica fora do passo 7

- A chamada de `retencaoNaAbertura` na abertura do app e a composição real das frentes: 8a.
- A limpeza contra o servidor nas duas famílias: 8b. A morte em P8: passo 9.
- O evento de log da limpeza (apagar dado do usuário deixa rastro? quais campos, pela ADR-0005): decisão do passo 13 (ADR-0010), com o Narciso; esta ordem não cria tipo de evento novo.
- Arquivo de outro dono: sem teste de unidade (exige root); a regra é a mesma de `conferirRegularDoDono`.
- Cofre atrasado na abertura: sem linha de teste. A validação do catálogo (passo 1, `colunaCifradaNaoSaiComCofreAtrasado`) recusa toda migração que remova coluna cifrada, então nenhum produto válido monta um anterior com cifrada que sai, e o `anteriorGuardado` passa por `migrarBanco`, que valida o catálogo. A regra é provada pura em `tst_retencao` (`limpezaBloqueadaComCofreAtrasado`, D13); a ligação, `estadoDosCofres` com a `cifrada` do lugar e nunca `EmDia` fixo, é conferida pelo Narciso e pelo tech-lead na leitura do G7b. Um anterior montado à mão com coluna cifrada fica para quando a NL-3.3 marcar coluna cifrada no catálogo.
- A saída do anterior retido (comando de apagar, aviso, documentação): NL-I.444, decisão do líder.

## 13. Pontos para o líder

Nenhum novo nesta ordem. Fica em aberto o que já está com o líder: a retenção do anterior retido (NL-I.444; opções (a) aviso, comando e documentação, recomendada pelo CLO; (b) igual, com lembrete; (c) remoção automática depois de N dias). A ordem segue (a) e (b), que não mudam o passo 7: o retido nunca sai na abertura. Se o líder escolher (c), o `prazoDoAnterior` do passo 3 e uma linha da 7b mudam, e a ordem volta ao CTO.

## 14. O que devolve

Por parte, em até 6 linhas: os arquivos tocados; as linhas vermelhas do R pela primeira asserção (nome e asserção que falhou) ou o verde do G, com os caminhos dos logs em `/var/tmp`; os pisos contados por script; a contagem das âncoras M3 e M4 (7a); e qualquer desvio, com o motivo. O detalhe vai num arquivo em `/var/tmp`, com o caminho no relatório.
