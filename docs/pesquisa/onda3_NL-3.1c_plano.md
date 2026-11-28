<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Plano da fatia NL-3.1c: cópia do banco e prova de restauração num banco temporário

Autor: Caetano (CTO), 28/11/2026, 18:39 UTC. Worktree `worktrees/NL-3.1c`, branch `fatia/NL-3.1c`, saída da `onda-3` em `46e38eb`, lida sem editar código, sem commit, sem build, sem CTest, sem contêiner e sem o `emitir_teste.sh` (NF-04: o CI é o portão).

Frase-guarda (L-21), verbatim:

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

Item da fatia (`TODO.md:277`), verbatim: "Cópia e restauração: arquivo cifrado por campo, gerado pelo próprio app, sem chave nova, em pasta privada, restaurado num banco temporário. [PORTA] P4." No plano do projeto (`docs/superpowers/plans/2026-10-25-notalivre-plano.md:698`): "NL-3.1c cópia: arquivo cifrado por campo, gerado pelo próprio app, sem chave nova, em pasta privada, restaurado num banco temporário, o que prova a restauração." Depende da NL-3.1a; a NL-3.1d depende desta (`TODO.md:278`); o fechamento da Onda 3 pede "cópia provada por restauração" nas duas famílias (plano, `:724`).

**Leis que disparam.** NF-02 (código novo em `src/foundation/sql` e `src/mid/persistencia`, que a lei já lista; nenhum motor da Foundation inclui outro, NL-I.093), NF-03 (nomes e `std::expected`), NF-04 (CI seletivo; a fatia muda `CMakeLists`, então roda tudo), NF-05 (nada novo a baixar: o CBOR é do QtCore), NF-07 (um pesado por vez, até 4 agentes; e os registros de 04/11 que esta fatia cita estão em `/var/tmp`, seção 0.2), NF-08 e NF-09 (commit, push e conferência), NF-10 (SPDX e autoria), NF-12 (a fatia toca segurança e privacidade: o líder decidiu 17 mutantes, P2 e o aval do M16 e do M17), NF-17 (seção 3), NF-18 (texto), NF-20 (merge só com APROVA), NF-21 (Status), NF-22 (a NL-3.8 continua depois da NL-3.1d), NF-25 (pesquisa na seção 0.3), NF-29 (a cópia mora na pasta de dados do app, onde a ADR-0003 põe o arquivo S; o código de recuperação nunca vai lá), NF-32 (átomos), NF-33 (executor, revisor e orquestrador distintos; TDD), NF-34 (c) (todo SQL literal, com parâmetro vinculado; nenhum SQL vem do arquivo).

**Leis que não disparam, conferidas.** NF-06 (nenhuma validação de certificado nem revogação); NF-27 (cadastro, admin e quiz não mudam); NF-28 (a remoção de cofre não muda, mas um cofre removido continua nas cópias até elas vencerem, como o tomador apagado: item (f) da seção 10); NF-30 (a fatia recebe a conexão pronta, não lê a senha do banco e não muda a conferência do servidor).

Legenda: **FATO** (lido ou medido, com fonte), **INFERÊNCIA** (conclusão minha, com a base), **NÃO MEDIDO**, **DECISÃO DO CTO** (técnica e reversível, DA-3.1c.N na seção 7), **REDAÇÃO DO CISO** e **REDAÇÃO DO CTO** (texto de registro, não verbatim do líder, L-07).

Para a thread principal: em todo despacho desta fatia, ponha no prompt o caminho dos manuais do plugin bigtech (CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md e AUDITORIAS.md), o caminho deste plano e a frase-guarda verbatim; o subagente não herda o contexto da sessão. Os cinco registros de 04/11/2026 da seção 0.2 estavam em `/var/tmp/notalivre-logs/`; o main os copiou para `~/.local/share/notalivre/registros-onda3` (NF-07; corpo do commit `2fd3526`).

**Emenda de 28/11/2026 (CTO), sobre o commit `2fd3526`.** Incorpora as respostas do líder às duas perguntas (seção 8) e o parecer do Narciso (CISO) de 28/11/2026, 16:01, que é o passo 0: as condições C1 a C3 do aceite da P1, o mutante M15, o achado A-1 e os achados M-2 a M-6 e B-1 a B-5. Muda as seções 1.3, 1.5, 1.6, 2.1, 2.2, 2.3, 3.2, 3.3, 4.1, 4.2, 4.4, 5.2, 5.3, 5.4, 6, 7, 8, 9 e 10; as decisões novas são as DA-3.1c.18 a DA-3.1c.25.

**Segunda emenda de 28/11/2026 (CTO), sobre o commit `e66c3fa`.** Registra o aval do líder ao M16 e ao M17 (17 mutantes) e a confirmação do Narciso da DA-3.1c.18, de 28/11/2026, 16:46, com a condição da conferência do caso vazio e o residual BAIXO. Muda as seções 2.1, 3.3, 4.1, 4.4, 5.2, 5.3, 5.4, 6, 7, 8 e 10.

**Terceira emenda de 28/11/2026 (CTO), sobre a entrega do passo 2 (commit `5304943`, PR #9).** Decide os oito desvios que o executor levantou, com a pesquisa da documentação do Qt 6.12.1, nas DA-3.1c.26 a DA-3.1c.33, e abre os passos 2b e 3b (escrita e leitura incrementais) antes do passo 4. Muda as seções 1.1, 1.3, 1.4, 1.5, 2.2, 5.2, 5.4, 6, 7 e 9.

**Quarta emenda de 28/11/2026 (CTO), sobre os passos 2b (`0bd710d`) e 3b (`04f5a96`).** Decide a guarda dupla que deixava o M7 vivo (DA-3.1c.34) e os códigos da abertura de leitura da cópia (DA-3.1c.35), e abre o passo 2c, que corre ao lado do passo 4. Muda as seções 4.4, 5.2, 5.4, 6, 7 e 10.

**Quinta emenda de 28/11/2026 (CTO), sobre o passo 4 (R em `593fda5`, G na worktree).** Decide as interfaces por frente (DA-3.1c.36), os dois códigos que o passo 4 reaproveitava (DA-3.1c.37), a ordem da guarda do nome diante da trava (DA-3.1c.38) e os pontos 5, 6, 8 e 9 do relatório do executor (DA-3.1c.39). Muda as seções 2.1, 6, 7, 9 e 10.

**Sexta emenda de 28/11/2026 (CTO), sobre as revisões do G do passo 4 (`/var/tmp/builds/claude-1000/nl3-1c-passo4-revisoes.md`).** Decide os achados das revisões de segurança e de QA nas DA-3.1c.40 a DA-3.1c.45, abre o passo 2d na Foundation e junta tudo do passo 4 numa ordem única. Muda as seções 4.1, 4.4, 5.2, 5.4, 6, 7 e 10.

---

## 0. O que foi lido, medido e pesquisado

### 0.1 Código e canon

Lidos: `CLAUDE.md` e `GODS_LAWS.md` do worktree; o plano do projeto (P4 em `:156`, NL-3.1 em `:698`, NL-3.6 em `:703`, fechamento da Onda 3 em `:716-733`, tabela 6.2 com L3 em `:982`, P4 em `:1004` e L11 em `:1005-1011`); a spec (4.4, 4.15 e 4.16); `docs/adr/0003-envelope-e-hierarquia-de-chaves.md`, `0005-logs-sem-pii.md` e `0008`; `docs/seguranca/modelo-de-ameacas.md`; `docs/pesquisa/onda3_banco_cripto.md` e `onda3_nl-i182.md`; o modelo de forma `docs/pesquisa/onda3_NL-3.M_plano.md`; `TESTES.md` e `AUDITORIAS.md`; em `src/foundation/sql`, os cabeçalhos públicos e `executor.cpp`, `leitura.cpp`, `transacao.cpp`, `opcoes_sessao.cpp`, `migracao_aplicacao.cpp`, `migracao_catalogo.cpp` e `trava_migracao.cpp`; `src/foundation/cripto/include/nl/foundation/cripto/aead.h`; `src/mid/persistencia` e o cabeçalho público dela; `src/mid/composicao/resposta_crua.cpp` e `emissao_cli.cpp`; os testes `tests/integracao/banco/*` e `tests/unit/foundation/sql/*`; `tools/conteiner/banco/sql_root.sh`, `credencial.sh`, `tools/conteiner/integracao_banco.sh` e `matriz_banco.txt`; `tools/portoes/sql_seguro.py` e `camadas.py`; o job `banco` do `.github/workflows/ci.yml`; os pisos.

Medições por `git grep` e `ls` no worktree em `46e38eb` (FATO):

1. **Nenhuma chave de dados existe no código.** A busca por `dek`, `k_campo` e "segredo da instalação" em `src/` e `apps/` não acha implementação; a primitiva AES-256-GCM (`src/foundation/cripto/include/nl/foundation/cripto/aead.h:27-34`) não tem chamador fora do motor `cripto`. O cofre (NL-3.3, `TODO.md:299`) e o cofre de campos (NL-3.4, `TODO.md:300`) estão "Pendente"; o arquivo S da ADR-0003 (regra 12, `:95`) não existe.
2. **Nenhuma migração do produto existe.** `MigracaoEmbutida` só é declarada (`src/foundation/sql/include/nl/foundation/sql/migrador.h:22-25`) e usada nos catálogos de teste (`tests/integracao/banco/tst_migrador_banco.cpp:41-57`). O único objeto que o app cria no banco é a `nl_migracao` (`src/foundation/sql/migracao_aplicacao.cpp:161-164`).
3. **Nenhum binário do produto conecta ao banco.** `nl_mid_persistencia` só é ligada pelo próprio teste (`src/mid/persistencia/CMakeLists.txt:5-8`; `tests/unit/mid/persistencia/CMakeLists.txt:5`).
4. **O marco da Fase 0 não aconteceu.** `docs/auditoria/` só tem `onda-0.md` a `onda-2.md`; não há `docs/auditoria/deploys/`.
5. **"Salvar cópia em outro lugar" e "Voltar à cópia" não estão no repositório.** A busca no plano, na spec e no `TODO.md` dá zero; os dois só existem no texto das perguntas de 04/11 (seção 0.2). Vão à INBOX (seção 10), para não virarem corte herdado (L-18).

Fatos de código que moldam o desenho:

- O executor só aceita texto literal, conferido na compilação, sem aspas, ponto e vírgula nem comentário (`src/foundation/sql/include/nl/foundation/sql/consulta.h:19-27`, `:32`, `:42`); `executarDdl` recusa dentro de transação (`executor.h:31`).
- `consultar` carrega o resultado inteiro na memória (`mysql_stmt_store_result`, `src/foundation/sql/leitura.cpp:61`).
- O leitor converte só inteiro com sinal (`leitura.cpp:22-26`) e DATE (`:28-31`); o resto volta como os bytes do buffer ligado com o tipo da coluna (`:34-47` e `:83`). INFERÊNCIA pela leitura: DATETIME volta com os bytes da estrutura `MYSQL_TIME` do conector, e BIGINT UNSIGNED acima de 2^63-1 não cabe no `qint64`. NÃO MEDIDO o que o conector escreve.
- A `nl_migracao` tem `aplicada_em DATETIME(6)` (`migracao_aplicacao.cpp:162-163`), gravada por `UTC_TIMESTAMP(6)` (`:124`, `:135`); o migrador nunca a lê (`aplicadasDe`, `:80`).
- A transação desliga o autocommit e não fixa nível de isolamento (`src/foundation/sql/transacao.cpp:20`, `:26`, `:30`, `:33`). As opções de sessão moram só em `opcoes_sessao.cpp`, com o comando inicial de `:25` (fuso `+00:00`), e o portão as conta "cada uma exatamente uma vez e só em opcoes_sessao.cpp" (`tools/portoes/sql_seguro.py:16`).
- A trava do migrador é `GET_LOCK` com o nome `nl_mig_` mais 56 dígitos do SHA-256 de `DATABASE()` (`migracao_aplicacao.cpp:26-28`, `:61-63`), numa classe interna (`:44`).
- A conexão vem da política do Mid, com o banco no `ServidorDeclarado` (`src/mid/include/nl/mid/persistencia/politica_conexao.h:21-32`, campo `banco` em `:27`; senha por `SenhaSegura::comoC()`, `src/mid/persistencia/politica_conexao.cpp:29`).
- A conta de teste tem 9 privilégios, com `CREATE TEMPORARY TABLES`, no prefixo `notalivre\_%` (`tools/conteiner/banco/sql_root.sh:34`), e a base de teste é `notalivre_teste` (`tools/conteiner/integracao_banco.sh:103`). Os testes do executor usam tabela temporária (`tests/integracao/banco/tst_executor_banco.cpp:476`).
- O job `banco` fixa 43 slots por par nas quatro linhas da matriz (`.github/workflows/ci.yml:843`, `:846`, `:849`, `:852`), com teto de 120 minutos (`:832`). O Flatpak nunca registra teste de banco (`tests/CMakeLists.txt:22-29`).
- Precedente de pasta 0700 e arquivo 0600: `src/mid/composicao/resposta_crua.cpp:198-216`. Precedente de pasta XDG com padrão: `src/mid/composicao/emissao_cli.cpp:247-248`. Precedente de relógio injetado: parâmetro `std::chrono::system_clock::time_point agora` (`src/mid/include/nl/mid/cofre/raizes_producao.h:24`).

### 0.2 Registros de 04/11/2026 fora do repositório (transcrição)

Fonte: `/var/tmp/notalivre-logs/`, sujeita à limpeza de 30 dias (NF-07). Transcrevo só o que sustenta decisão. Verbatim do líder são só as respostas entre aspas da última linha.

- `onda3-preparo-L11-ciso.md:28` (REDAÇÃO DO CISO, A1): "quem migra na abertura não pode decifrar nada. A migração estrutural trabalha só com bytes cifrados."
- `:34-36` (REDAÇÃO DO CISO, A2): local "arquivo em `$XDG_DATA_HOME/notalivre/copias/`, pasta 0700 e arquivo 0600, gerado pelo próprio app pela conexão com o banco"; cifra: "campo pessoal já cifrado por AES-256-GCM sob a chave de cada cofre, copiado byte a byte, sem chave nova. O arquivo perde a camada de cifra do próprio banco [...]: numeração, cadeia de auditoria e metadados ficam legíveis a quem lê o arquivo, sem dado pessoal e protegidos só pela permissão 0600"; verificação `copiaSemTextoClaroDaFixture`, "varrendo os bytes do arquivo pelas fixtures". O que fica desprotegido (itens 1 a 5): a cópia abre com as chaves da época; cópia levada para fora perto do `.pfx`; disco único; tomador apagado fica na cópia até ela vencer (LGPD, para o CLO); tamanho e espaço livre não medidos.
- `:103` (REDAÇÃO DO CISO, Fase 1): "contagem e hash não provam isso. Proposta: a migração trabalha sobre a cópia restaurada num banco temporário." `:111`: "o banco temporário exige permissão já concedida no script de instalação".
- `onda3-pacote-final-v4.md`, rodada 3, título `Antes` (REDAÇÃO DO CISO e do CTO; texto da pergunta): "Antes, faz uma cópia e testa se ela volta. Na cópia, os dados pessoais seguem cifrados, mas ela não tem a segunda proteção do banco: numeração e datas ficam legíveis, e ela abre com a senha da época. Fica em pasta privada do app, e um botão salva outra em outro lugar." Opções da tabela: "Confirmar, script para (Recomendado)", "Confirmar, script migra", "Cópia com senha própria" ("Cobre numeração e datas. Mais uma senha a guardar; esquecida, a cópia morre.") e "Migrar e avisar depois". Título `Descarte`: "Um botão volta à cópia." INFERÊNCIA forte de que este foi o texto respondido: o pacote v5 (posterior) dá `Antes`, `Migração` e `Descarte` por respondidas com a recomendada (`onda3-pacote-final-v5.md:270`) e cita "a resposta 'Antes' (v4)" (`:463`).
- `onda3-plano-cto.md:500-510` (REDAÇÃO DO CTO, anterior ao piso de testes de 20/11): testes previstos `copiaEIdaEVoltaIgualEmCadaByte`, `copiaAnteriorPreservadaAposMigrar`, `copiaSemTextoClaroDaFixture`, `permissaoDoArquivoE0600`, `semEspacoNaoMigra`, `caminhoNaoApareceEmLog`, `falhaNaCopiaNaoTocaOriginal`; "Fora: botão, e levar a numeração na restauração, que depende da NL-3.5. A função de restauração recebe um gancho para isso."; mutantes "arquivo 0644; copiar sem conferir o hash; apagar o original". `onda3-plano-cto-emenda.md:346`: `permissoesDoScriptBastamParaCopiar` ("com exatamente os 8 privilégios"), `copiaUsaBinarioNaCollation`, e "Cifra de arquivos no banco temporário: gancho; a sintaxe por família [...] vem com a NL-3.6".
- Respostas do líder, 04/11/2026, verbatim (NF-17, `GODS_LAWS.md:161-166`): Fase 0 "Primeiro dado real (Recomendado)"; Fase 1 "Confirmar, script para (Recomendado)"; Fase 3 "Copiar, conferir, trocar (Recomendado)"; Fase 5 "Cópia e série nova (Recomendado)"; em 25/11/2026, Fase 3 "04/11 + ensaio no CI (Recomendado)" e Fase 5 "Somar as duas (Recomendado)".

### 0.3 Pesquisa (NF-25; L-22: aprender a técnica, reescrever, citar)

- MySQL 8.4, "Prepared Statements" (https://dev.mysql.com/doc/refman/8.4/en/sql-prepared-statements.html), lida em 28/11/2026: a lista de comandos preparáveis tem "{CREATE | DROP | RENAME} DATABASE" e só "SET ROLE" entre os SET; START TRANSACTION e LOCK TABLES não estão; "Placeholders can be used for the arguments of the LIMIT clause"; o exemplo de tabela escolhida em tempo de execução monta o texto por `CONCAT`, ou seja, identificador não é vinculável.
- MariaDB, "PREPARE Statement" (https://mariadb.com/docs/server/reference/sql-statements/prepared-statements/prepare-statement), pela busca: desde a 10.6.2 todo comando é preparável, salvo PREPARE, EXECUTE e DEALLOCATE. Toda a matriz MariaDB do projeto (10.11 a 13.0) está acima. O suporte a `LIMIT ?` no MariaDB não achei em página oficial: por isso o LIMIT vai escrito no literal (DA-3.1c.4).
- MySQL 8.4, "Consistent Nonlocking Reads" (https://dev.mysql.com/doc/refman/8.4/en/innodb-consistent-read.html): "If the transaction isolation level is REPEATABLE READ (the default level), all consistent reads within the same transaction read the snapshot established by the first such read in that transaction"; "With READ COMMITTED isolation level, each consistent read within a transaction sets and reads its own fresh snapshot"; a leitura consistente não atravessa DROP TABLE nem ALTER TABLE que copia a tabela.
- MariaDB, `mariadb-dump` (https://mariadb.com/docs/server/clients-and-utilities/backup-restore-and-import-clients/mariadb-dump): `--single-transaction` "dumps the consistent state of the database at the time when BEGIN was issued, without blocking any applications", só para InnoDB, e "no other connection should use the following statements: ALTER TABLE, CREATE TABLE, DROP TABLE, RENAME TABLE, or TRUNCATE TABLE"; a saída "contains SQL statements". Técnica aprendida: uma transação de leitura e nenhum DDL concorrente, garantido aqui pela trava do migrador. Técnica recusada: restaurar executando SQL vindo de arquivo (contra a D4 do líder, plano `:698`, e a NF-34 (c)).
- Linux, open(2) (https://man7.org/linux/man-pages/man2/open.2.html): `O_TMPFILE` cria arquivo sem nome, "not subject to symlink attacks", ligado depois por `linkat` com `/proc/self/fd/N` e `AT_SYMLINK_FOLLOW`; suportado em ext2 a ext4, tmpfs, XFS (3.15), Btrfs (3.16), F2FS e ubifs. rename(2) (https://man7.org/linux/man-pages/man2/rename.2.html): `RENAME_NOREPLACE` "Return an error if newpath already exists" (EEXIST); EINVAL se o sistema de arquivos não suporta; glibc 2.28. fsync(2) (https://man7.org/linux/man-pages/man2/fsync.2.html): "Calling fsync() does not necessarily ensure that the entry in the directory containing the file has also reached disk. For that an explicit fsync() on a file descriptor for the directory is also needed."
- Qt 6, `QSaveFile` (https://doc.qt.io/qt-6/qsavefile.html): `commit()` "renames it to the final fileName"; "While being written via QSaveFile the file may have more restrictive permissions"; a página não fala de fsync. `QCborStreamReader` (https://doc.qt.io/qt-6/qcborstreamreader.html): "capable of detecting corrupt input on its own", "Most errors [...] are not recoverable", `readStringChunk` não confere UTF-8, e o exemplo de leitura "does not validate that the length is a sensible value": o teto de comprimento é do chamador.
- RFC 8949, seção 4.2.1 (https://www.rfc-editor.org/rfc/rfc8949.html): "Preferred serialization MUST be used", argumentos "as short as possible", "Indefinite-length items MUST NOT appear".
- Flatpak, "Conventions" (https://docs.flatpak.org/en/latest/conventions.html): `XDG_DATA_HOME` é `~/.var/app/<app-id>/data`, e essas variáveis "are always set by Flatpak and override any host values". Referência de comandos (https://docs.flatpak.org/en/latest/flatpak-command-reference.html): `flatpak uninstall --delete-data` "Remove app data in ~/.var/app and in the permission store".
- Não refiz o que já estava medido: DDL confirma a transação anterior (`docs/pesquisa/onda3_banco_cripto.md:77-79`); o runtime KDE 6.11 não traz cliente MySQL nem MariaDB (`:47`), então nenhum `mysqldump` está ao alcance do app; o GRANT mínimo `m2` com CREATE e DROP no prefixo cobre CREATE e DROP DATABASE no prefixo, medido por `PREPARE` de SQL e não pelo conector (`docs/pesquisa/onda3_nl-i182.md:68-74`, `:109`); um banco vazio pode sobrar de CREATE DATABASE interrompido (`:123`).

---

## 1. O que a cópia contém, como é cifrada e onde fica (pergunta 1)

### 1.1 Conteúdo (DA-3.1c.1)

- Todas as tabelas do banco do app, cada linha e cada coluna, em ordem de chave primária, pelo catálogo de cópia (1.4). Hoje só existe a `nl_migracao` (0.1, medição 2); cada fatia que criar tabela acrescenta a entrada dela, e a conferência de completude (1.4) impede esquecer.
- **Cabeçalho:** marca do formato e versão 1; instante UTC da geração, do relógio injetado (`agora`, como no precedente de 0.1); versão do app; família e versão do servidor (`VERSION()`); versão do schema N (maior versão da `nl_migracao`) e os pares (versão, checksum) de 1 a N.
- **Por tabela:** o nome e as colunas (nome e tipo da cópia) no começo da seção (DA-3.1c.27), as linhas e um rodapé com a contagem e o SHA-256 da seção. **Rodapé final:** SHA-256 de todos os bytes anteriores.
- **Fora da cópia:** o arquivo S (fora do banco, ADR-0003 regra 12, `:95`), a senha do banco (arquivo próprio, NF-30), a configuração (spec 4.16) e os logs; nenhum nome de banco, caminho, usuário ou máquina.

### 1.2 "Cifrado por campo" e "sem chave nova"

- **FATO:** nenhuma chave existe hoje (0.1, medição 1). A fatia não cifra, não decifra e não recebe chave. O que estiver cifrado no banco vai byte a byte, como bytes opacos: no futuro, os campos da NL-3.4 sob a K_campo do cofre (ADR-0003 `:41` e regra 1, `:79`), as cópias da DEK e o contêiner do A1.
- **Qual chave protege, de onde vem, como o app a obtém:** a K_campo de cada cofre, derivada da DEK daquele cofre, protege os campos pessoais. O app não precisa dela para copiar nem para restaurar, então não a obtém e não pede nada ao usuário: a cópia roda antes do login, sem cofre aberto (REDAÇÃO DO CISO, A1, seção 0.2). Quem abre os dados da cópia é um fator do cofre da época (ADR-0003 regra 4, `:82`).
- **O que fica em claro** no arquivo é o que já fica em claro no banco: ids, versões, numeração, datas, MACs. O arquivo não tem a cifra do InnoDB (C3.4, `docs/seguranca/modelo-de-ameacas.md:92`). O líder leu isso na pergunta `Antes`: "numeração e datas ficam legíveis, e ela abre com a senha da época" (seção 0.2).
- **API (DA-3.1c.2):** as funções recebem um `Executor&` já conectado ao banco real e uma fábrica de conexão para o banco temporário; nenhuma recebe senha, chave ou segredo. A fábrica usa a mesma política (`dadosDeConexao`, `politica_conexao.h:31-32`), com o mesmo `ServidorDeclarado` e só o `banco` trocado. Por isso a NF-30 não dispara: a senha do banco fica com quem monta a conexão, e a conferência do servidor vale igual nas duas conexões.

### 1.3 Formato (DA-3.1c.3)

- **CBOR** (RFC 8949) com codificação determinística (seção 4.2.1), com escritor e leitor próprios do perfil, incrementais sobre `QIODevice` (DA-3.1c.26 e DA-3.1c.33); o QtCore entra só nos testes, como oráculo independente. Nenhuma dependência nova (NF-05). Perfil estrito: só listas de tamanho definido, só os itens do perfil, sem número de ponto flutuante, sem item de tamanho indefinido; item fora do perfil recusa. O leitor também recusa inteiro e comprimento fora da forma mais curta (serialização preferida, RFC 8949, 4.2.1), conferindo os bytes de cada item contra a codificação mais curta do mesmo valor (DA-3.1c.22, achado B-3 do CISO); assim um arquivo só tem uma forma válida para as mesmas linhas.
- **Valor por tipo da coluna** (lista de 1.4): inteiro (int64), texto (UTF-8 conferido), bytes, data (texto `AAAA-MM-DD`), instante (texto `AAAA-MM-DD HH:MM:SS.ffffff`) e nulo.
- **Tetos:** nenhum comprimento declarado maior que o resto do arquivo, conferido antes de alocar, e teto de 64 MiB por valor (DA-3.1c.3, reversível; o executor confere contra o maior valor que o schema admitir).
- **Versão:** versão de formato mais nova que a do app recusa antes de qualquer DDL, sem escrita no servidor (regra da A3, ADR-0003 regra 14, `:111`). Versões futuras do app seguem lendo a versão 1, porque a cópia fica 48 h mais 30 dias (NF-17, Fase 5). O formato congela no marco da Fase 0, como o schema v1 (P4, plano `:156`); o marco também reabre o aceite da P1 (condição C3, 4.2).
- **Por que não os outros:** dump em SQL (restaurar executaria SQL vindo de arquivo, contra a D4 e a NF-34 (c)); ferramenta externa (ausente no runtime, 0.3, e contra "gerado pelo próprio app"); JSON (`QJsonDocument` não é incremental e bytes iriam em base64); formato binário próprio, fora do CBOR (sem padrão nem oráculo externo para testar). O leitor e o escritor do Qt ficaram de fora da produção pela DA-3.1c.26.

### 1.4 Catálogo de cópia e tipos (DA-3.1c.4 e DA-3.1c.5)

- **Por que um catálogo literal:** o executor só aceita literal (0.1), identificador não é vinculável (manual do MySQL 8.4, 0.3), a NF-34 (c) proíbe concatenar SQL e a D4 diz que o SQL só vem do binário. Então cada tabela tem uma entrada no binário: o nome literal; as colunas (nome e tipo da cópia); o SELECT da primeira página e o das páginas seguintes, ordenados pela chave primária, com o `LIMIT` escrito no literal (500 linhas no produto; o catálogo de teste usa 3, para cruzar páginas com poucas linhas); e o INSERT com um `?` por coluna. A ordem das entradas é a ordem da restauração.
- **Fim da leitura:** página vazia, nunca a contagem de linhas da página, para não depender de constante que discorde do literal. Cada tabela tem `COUNT(*)` no mesmo snapshot, igual ao lido, senão recusa (`copia.contagem_divergente`).
- **Completude, conferida na geração, antes de gravar o arquivo:** o app lê o `information_schema` do banco real e recusa, sem gerar arquivo, se houver tabela fora do catálogo, coluna fora do catálogo ou noutra ordem ou tipo, ou objeto que a cópia não sabe levar (visão, gatilho, rotina, evento, chave estrangeira, AUTO_INCREMENT, tabela sem chave primária). A cópia só leva o que sabe copiar e nunca sai pela metade. A função que decide é pura e testada sem banco (5.2).
- **O que a conta do produto enxerga:** com os 8 privilégios, ela vê visão (pelo tipo da tabela), chave estrangeira, AUTO_INCREMENT e chave primária, e a recusa vale para esses no banco real. Gatilho e rotina ela não vê. FATO, manual do MySQL 8.4: "To see information about a table's triggers, you must have the TRIGGER privilege for the table" (https://dev.mysql.com/doc/refman/8.4/en/information-schema-triggers-table.html); a rotina só aparece a quem é o DEFINER ou tem SHOW_ROUTINE, SELECT global, CREATE ROUTINE, ALTER ROUTINE ou EXECUTE (https://dev.mysql.com/doc/refman/8.4/en/information-schema-routines-table.html). INFERÊNCIA: o mesmo vale para evento e para o MariaDB. A conta também não consegue criá-los, por não ter esses privilégios. Residual declarado: gatilho, rotina ou evento criado por um administrador do servidor, fora do app, não entra na cópia nem volta na restauração. A função pura recusa os seis tipos quando os recebe; a promessa no banco real é só para o que a conta vê.
- **Banco sem schema:** banco sem `nl_migracao`, ou sem linha nela, recusa (`copia.banco_sem_schema`), sem arquivo e sem temporário, porque não há estrutura a recriar, e o `catalogoDe` recusa catálogo vazio (`src/foundation/sql/include/nl/foundation/sql/migracao.h:40`). Como o produto ainda não tem migração (0.1, medição 2), nenhum banco de produto tem o que copiar até a primeira migração, que entra a partir da NL-3.3.
- **Lista fechada de tipos:** inteiro com sinal (TINYINT, SMALLINT, MEDIUMINT, INT e BIGINT, sem UNSIGNED; DA-3.1c.30); texto (VARCHAR e TEXT, utf8mb4 com `utf8mb4_bin`, o que cumpre o `copiaUsaBinarioNaCollation` da emenda: paginação e igualdade byte a byte); bytes (BINARY, VARBINARY, BLOB); DATE; DATETIME(6). Motivo: o leitor do executor não converte os outros (0.1). DATETIME(6) é lido por `CAST(coluna AS CHAR(26))` e gravado por `CAST(? AS DATETIME(6))`; a sessão tem fuso fixo `+00:00` (`opcoes_sessao.cpp:25`), e DATETIME não muda com o fuso (`docs/pesquisa/onda3_banco_cripto.md`, seção 4, item f). Dinheiro já é BIGINT em centavos (NF-19). Tipo novo no schema exige estender a cópia na fatia que o cria.
- **Catálogo do produto hoje:** só a `nl_migracao`, com restauração especial (2.1, passo h). A entrada dela mora em `src/foundation/sql`, ao lado do DDL dela; a lista do produto mora em `src/mid/persistencia`. Onde mora o schema do produto, com migrações e entradas de cópia, antes da primeira tabela de domínio, é do software-architect (INBOX, seção 10).

### 1.5 Leitura consistente (DA-3.1c.6)

- **Ordem:** a trava da base, com o mesmo nome do migrador (0.1), para cópia e migração nunca rodarem juntas; depois uma única transação de leitura (`Executor::transacao`), com todas as páginas e os `COUNT(*)`; depois a gravação do arquivo; a trava sai em todo caminho de volta.
- **FATO (manual do MySQL 8.4, 0.3):** em REPEATABLE READ, o padrão do InnoDB, toda leitura da transação vê o snapshot da primeira. O `mariadb-dump` depende do mesmo.
- **O nível de isolamento é conferido, não fixado (DA-3.1c.19, achado M-4 do CISO):** antes da primeira leitura, um SELECT literal lê o isolamento da sessão: `SELECT @@SESSION.transaction_isolation` e, se ela falhar no preparo ou na execução (`sql.preparo` ou `sql.execucao`, `src/foundation/sql/erros.cpp:34-42`; NÃO MEDIDO em qual dos dois a variável desconhecida falha), `SELECT @@SESSION.tx_isolation`. Só `REPEATABLE-READ` e `SERIALIZABLE` passam; o resto recusa sem arquivo (`copia.isolamento_inadequado`). A decisão sobre o texto lido é função pura, testada sem banco. Fixar o nível por SQL continua fora: o SET geral não está na lista de preparáveis do MySQL 8.4, e as opções de sessão só moram em `opcoes_sessao.cpp` (portão S2). INFERÊNCIA: o MySQL 8 em diante e o MariaDB 11.1 em diante respondem `transaction_isolation`, e o MariaDB 10.11 responde `tx_isolation`. NÃO MEDIDO: qual nome cada versão do MariaDB da matriz responde; os 16 pares medem, porque todo slot da cópia passa pela conferência. A exclusão de quem escreve durante a migração ("Durante isso, nenhuma nota pode ser emitida, nem por script", texto da pergunta `Migração`, REDAÇÃO DO CISO) é requisito da NL-3.1d.
- **Memória:** a paginação limita a memória à página, porque `consultar` carrega o resultado inteiro (0.1). A escrita e a leitura do arquivo são incrementais, uma linha por vez (DA-3.1c.33): o teto do processo é uma página, mais um bloco de leitura de 64 KiB e um valor, até 64 MiB. O `LIMIT` literal de cada entrada faz a página caber em 32 MiB pelo maior tamanho de linha que o schema admite. A quantidade de linhas de cada seção vem do `COUNT(*)` do mesmo snapshot, tirado antes das páginas, porque as listas do perfil têm tamanho definido.
- **A geração nunca escreve no banco real:** só SELECT, GET_LOCK e RELEASE_LOCK.

### 1.6 Pasta privada e arquivo (DA-3.1c.7)

- **Caminho:** `$XDG_DATA_HOME/notalivre/copias/`; sem `XDG_DATA_HOME`, com ele vazio ou com caminho relativo, `$HOME/.local/share/notalivre/copias/` (DA-3.1c.23, achado B-4 do CISO). FATO, especificação XDG (https://specifications.freedesktop.org/basedir/latest/): "If an implementation encounters a relative path in any of these variables it should consider the path invalid and ignore it" e "If $XDG_DATA_HOME is either not set or empty, a default equal to $HOME/.local/share should be used". O precedente de `emissao_cli.cpp:247-248` só confere o vazio (INBOX, seção 10, item k). No Flatpak, o `XDG_DATA_HOME` é sempre `~/.var/app/io.github.petrinhu.notalivre/data` (0.3). É a pasta de dados do app, fora da pasta de configuração, então nunca entra na exportação de configurações (spec 4.16, `docs/superpowers/specs/2026-10-25-notalivre-design.md:395`).
- **Pasta:** criada 0700; aberta como diretório sem seguir link simbólico; tem de ser do próprio usuário; permissão mais larga é reduzida a 0700; link simbólico ou dono diferente recusa (`copia.pasta_insegura`). Mais estrita que o precedente da resposta crua (`resposta_crua.cpp:198-216`), porque a cópia leva o banco inteiro.
- **Arquivo:** nasce 0600 sem nome (`O_TMPFILE` na pasta), é escrito, recebe `fsync`, é ligado ao nome final por `linkat` (EEXIST se o nome existe: nunca sobrescreve) e a pasta recebe `fsync` (fsync(2), 0.3). Onde o sistema de arquivos não suporta `O_TMPFILE`: arquivo temporário com `O_CREAT | O_EXCL | O_NOFOLLOW`, modo 0600, e `renameat2` com `RENAME_NOREPLACE`; na falha, o app apaga só o temporário que ele criou, pelo descritor da pasta e pelo nome que ele gerou (L-53 no código do produto). O `QSaveFile` fica de fora: a documentação não fala de fsync, a permissão final é a dele e ele substitui o destino (0.3).
- **Nome:** `copia-AAAAMMDDTHHMMSSZ-<16 hexadecimais aleatórios>.nlcopia`, sem dado pessoal.
- **Esta fatia nunca apaga nem sobrescreve cópia.** Fase 5: "a cópia de antes da migração fica 30 dias na máquina do usuário, sem que o app a apague antes disso" (`GODS_LAWS.md:165`). A remoção depois do prazo é da NL-3.1d.
- **Residual:** `flatpak uninstall --delete-data` remove `~/.var/app` (0.3) e as cópias junto; o banco no servidor fica. É ato do usuário; a NL-I.195 já acompanha o mesmo efeito sobre o arquivo S e a senha do banco.

---

## 2. Restauração no banco temporário (pergunta 2)

### 2.1 Como se cria (DA-3.1c.8 e DA-3.1c.9)

- **É um banco InnoDB de verdade, no mesmo servidor,** e não tabela temporária de sessão: é ele que a NL-3.1d vai migrar e trocar (REDAÇÃO DO CISO, Fase 1, seção 0.2), e fica no mesmo sistema de arquivos (`docs/pesquisa/onda3_nl-i182.md:124`).
- **Nome reservado e literal:** `notalivre_restauro`, dentro do prefixo `notalivre\_%` do GRANT.
- **Ordem, cada passo só depois do anterior:**
  - (a) o banco da conexão real, lido por `SELECT DATABASE()` e não pelo nome configurado, tem de ser diferente do reservado, comparado sem diferenciar maiúsculas de minúsculas, porque `lower_case_table_names` pode dobrar o nome no servidor; tudo antes de qualquer DDL (`copia.nome_reservado`; DA-3.1c.21, achado B-1 do CISO);
  - (b) trava de servidor própria, `GET_LOCK` com nome fixo `nl_restauro`, pela conexão do banco real, da criação ao descarte (`copia.restauracao_ocupada`); com a trava da base, a de fora vem primeiro, sempre na mesma ordem. A trava sai quando a sessão termina, e a reconexão automática está desligada (`src/foundation/sql/opcoes_sessao.cpp:21`): nesta fatia, a conexão perdida só faz a prova falhar, porque o comando seguinte pela mesma conexão falha. A NL-3.1d herda a conferência da posse da trava antes de cada fase e da troca (DA-3.1c.25, achado M-2 do CISO; seção 10);
  - (c) conferência do arquivo (2.2, item 1), antes de qualquer comando que mude o estado do servidor além das travas. A leitura do `SELECT DATABASE()` do passo (a) não muda nada e vem antes das travas (DA-3.1c.38);
  - (d) versão de formato conhecida; versão N do schema da cópia de 1 até o tamanho do catálogo do app: N igual a 0 é `copia.banco_sem_schema` (1.4), N maior que o catálogo é `copia.schema_mais_novo`; checksums 1 a N da cópia iguais aos do catálogo (`copia.catalogo_divergente`); linha da `nl_migracao` com sucesso 0 recusa já na geração (`copia.migracao_interrompida`). A cópia leva a versão e os checksums do schema, não o DDL, então só restaura num binário cujo catálogo tenha essas N migrações;
  - (e) resto de tentativa anterior, pela regra única do único caminho de DROP do app (DA-3.1c.18, achado A-1 do CISO). Se `notalivre_restauro` existe: (1) sem tabela nenhuma para a conta do produto, e com toda opção que a função de criação define igual no `information_schema.SCHEMATA`, é reaproveitado sem DROP; qualquer opção diferente recusa. Hoje as opções são o charset utf8mb4 e a collation `utf8mb4_bin`; na NL-3.6 entra também a cifra padrão do banco (coluna `DEFAULT_ENCRYPTION` do `SCHEMATA` no MySQL 8). A conferência mora na mesma função que cria o banco, e o literal do CREATE e a conferência usam as mesmas constantes, juntadas por concatenação de literais na compilação, para as duas nunca se separarem (condição do Narciso ao confirmar a DA-3.1c.18, 28/11/2026, 16:46). Residual BAIXO, registrado pelo Narciso: a conta não enxerga rotina nem evento (1.4), então um banco "vazio" para ela pode ter objeto criado por um administrador do servidor, que é reaproveitado e apagado junto no descarte; é o mesmo domínio de risco do residual de 1.4; (2) com a tabela-marca, e todas as outras tabelas no catálogo de cópia deste binário ou a `nl_migracao`, é apagado e criado de novo; (3) em qualquer outro caso, recusa e nunca apaga (`copia.banco_temporario_ocupado`). O outro caso é tabela sem a marca, inclusive só tabelas do catálogo sem a marca, que é o jeito de um banco real de outra instalação no mesmo servidor, ou a marca com uma tabela fora do catálogo. A regra cobre o CREATE DATABASE que a recuperação de queda não protege (`onda3_nl-i182.md:123`) e o descarte que falhou (2.3);
  - (f) `CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin` (Ddl literal) pela conexão real, salvo no caso (1) do passo e, em que o banco vazio já existe e é reaproveitado; segunda conexão pela fábrica, que confere `SELECT DATABASE()` igual ao reservado antes de qualquer escrita; tabela-marca `nl_restauro_marca` como primeiro objeto, com um valor aleatório de 16 bytes que esta fatia só grava e que a NL-3.1d relê antes da troca (DA-3.1c.25);
  - (g) estrutura por `migrar(temporário, as N primeiras migrações embutidas)` (`migrador.h:42-43`), nunca por SQL do arquivo;
  - (h) linhas pelos INSERT literais, uma transação por página; na `nl_migracao`, que o migrador já criou, a restauração confere versão e checksum e grava `descricao` e `aplicada_em` da cópia;
  - (i) gancho da numeração (NL-3.5, REDAÇÃO DO CTO de 04/11, seção 0.2), vazio nesta fatia.
- **Cifra do InnoDB no temporário:** gancho para a NL-3.6 (emenda do CTO, seção 0.2). A criação mora numa função só, e a comparação de estrutura não olha `CREATE_OPTIONS`, para a cifra não divergir antes de existir (DA-3.1c.16).

### 2.2 Como se confere: o que prova que a cópia é íntegra e completa (DA-3.1c.10)

A prova são três conferências, todas obrigatórias:

1. **Arquivo íntegro e o mesmo.** SHA-256 do arquivo inteiro igual ao rodapé e igual ao SHA-256 devolvido na geração; arquivo diferente é `copia.arquivo_trocado`. O chamador guarda esse SHA-256 só na memória do processo: geração e restauração rodam na mesma execução, e o valor nunca é gravado ao lado da cópia como prova (DA-3.1c.20; achado M-3 e condição C2 do aceite da P1, 4.2). O "Hash SHA-256 do backup registrado" da Fase 1 do DEPLOY_CHECKLIST é evidência que a NL-3.1d anota no checklist, não prova de identidade: a identidade se prova pelo valor da memória. A restauração lê o arquivo em três passadas (item 3). Na primeira, o SHA-256 vem antes de qualquer parse (precedente da NL-3.M, mutante `ORDEM_PARSE_ANTES_DO_HASH`), e o leitor só abre a partir do resultado dessa conferência (DA-3.1c.33). Toda passada, ao fechar, devolve o SHA-256 do arquivo inteiro, que a orquestração compara com o valor da memória. Isso prova identidade, e não só integridade: uma cópia válida trocada entre duas passadas tem o rodapé certo, mas não o SHA-256 da memória (`copia.arquivo_trocado`).
2. **Estrutura igual.** O `information_schema` do banco real e o do temporário são iguais, menos a tabela-marca: tabelas e tipo, colunas com tipo, nulidade, padrão, charset, collation e ordem, índices com colunas e unicidade. Diferença é `copia.estrutura_divergente`; ela pega deriva do banco real feita fora das migrações. A comparação é função pura sobre as duas leituras, com teste de unidade (5.2) e o mutante M16 (DA-3.1c.24, achado B-5 do CISO; aprovado pelo líder, seção 8).
3. **Linhas iguais, linha a linha.** Cada tabela do temporário é relida com o mesmo SELECT paginado, em ordem de chave, e comparada valor a valor, com o tipo, às linhas do arquivo, que são as lidas do original na geração. Entram as colunas em claro e as cifradas. A contagem tem de ser igual ao rodapé, e o rodapé ao `COUNT(*)` da geração. A primeira divergência para, e o erro diz a tabela pela posição no catálogo e o tipo de divergência, nunca o valor (`copia.restauracao_divergente`). Contagem e hash sozinhos não provam a restauração (REDAÇÃO DO CISO, seção 0.2); a comparação linha a linha prova. A restauração lê o arquivo em três passadas incrementais (DA-3.1c.33): o SHA-256; a inserção, uma transação por página; e esta comparação, página a página. Cada passada recalcula o SHA-256 do corpo e o confere com o rodapé no fim.

O produto não compara ao vivo com o banco real nesta fatia: sem a exclusão de quem escreve (NL-3.1d), o real pode ter mudado depois da cópia. O teste de integração faz essa comparação ao vivo como oráculo independente (5.3). Na NL-3.1d, a comparação de 100% ao vivo, com quem escreve excluído, antes de migrar, é a condição C1 do aceite da P1: se ela for cortada, o aceite cai (4.2).

### 2.3 Como se apaga o temporário

- `restaurar` devolve um objeto de banco de trabalho que só a restauração constrói e que só nomeia o banco reservado; `descartar` recebe só esse objeto, faz `DROP DATABASE notalivre_restauro` (Ddl literal) pela conexão real e confere no `information_schema.SCHEMATA` que ele sumiu. Falha dentro de `restaurar` descarta o que ela criou antes de devolver o erro. `provarRestauracao` é restaurar, conferir e descartar. Na NL-3.1d o objeto segue vivo, para migrar.
- DROP que falha, por exemplo com a conexão caída, deixa um resto com a tabela-marca e as tabelas do catálogo, apagado na restauração seguinte pela regra (2) do passo e de 2.1.
- NÃO MEDIDO: DROP DATABASE interrompido no MySQL 8.0 e 8.4, cujo diretório fica fora da transação (`onda3_nl-i182.md`, seção 2), pode exigir limpeza manual. Residual, com mensagem sem caminho.

### 2.4 O que nunca acontece com o banco real nesta fatia

- Nenhum INSERT, UPDATE ou DELETE; nenhum DDL (CREATE, ALTER, DROP, RENAME, TRUNCATE) sobre ele; nenhuma migração; nenhuma troca. Só SELECT numa transação de leitura, GET_LOCK e RELEASE_LOCK, e o DDL do temporário, emitido pela conexão real nomeando só o literal reservado.
- A troca, a migração da cópia, a conferência de 100% com o original e a guarda de 48 h mais 30 dias são da NL-3.1d (plano `:698`; a NF-22 mantém a NL-3.8 depois dela).
- Prova: o slot `bancoRealIntactoDepoisDaProva` (5.3), com resumo de todas as linhas e a estrutura do banco real iguais antes e depois.

---

## 3. L-70 e NF-17 nesta fatia (pergunta 3)

### 3.1 A entrega desta fatia passa pelas 7 fases?

Não. A situação (b) da NF-17 conta do marco da Fase 0: "A L-70 passa a contar da primeira instalação com dado real, registrada em `docs/auditoria/deploys/`; antes dela, a estrutura se ajusta direto" (`GODS_LAWS.md:161`). FATO: o registro não existe (0.1, medição 4), e nenhum binário do produto conecta ao banco (medição 3). Até o marco, formato e catálogo de cópia mudam direto.

Classificação pela Fase 0, para registro:

- **Schema de banco:** não; o schema do produto não muda.
- **Apagar dado:** o único DROP é o do temporário, cujo conteúdo tem o arquivo e o original intactos, então o rollback é trivial. Mesmo assim é o caminho de código mais perigoso da fatia, e por isso tem guardas (2.1, passos a e e, e o objeto de 2.3) e mutantes (4.4).
- **Segredo, token, login, permissão e rotação de chave:** não.

A fatia é de segurança e privacidade pelo conteúdo (copia todo o dado do usuário), não por uma das sete operações.

### 3.2 O que a fatia entrega a cada fase já decidida

| Fase | Decisão do líder (verbatim) | Entrega desta fatia | Fica para |
|---|---|---|---|
| 0 | "Primeiro dado real (Recomendado)" | Versão de formato no cabeçalho; formato e catálogo congelam no marco, como o schema v1 (P4) | ADR-0009 no passo 7 |
| 1 | "Confirmar, script para (Recomendado)" | Os três itens da Fase 1 do DEPLOY_CHECKLIST (cópia de dados e schema; SHA-256 registrado; restauração testada em ambiente isolado) como funções que devolvem a evidência. O schema vai como versão e checksums das migrações, não como DDL: a estrutura volta do catálogo embutido no binário, que precisa ter as N migrações (2.1, passo d). A evidência: instante, SHA-256, tamanho, versão do schema, contagens e resultado da prova. O instante permite à NL-3.1d conferir as "últimas 2 horas" | Confirmação na abertura e script que para com o código 10: NL-3.1d, NL-3.6 e NL-3.8 |
| 2 | Troca do CLAUDE.md: dupla validação manual em staging | Não se aplica: a fatia não emite | NL-12 |
| 3 | "Copiar, conferir, trocar (Recomendado)" e "04/11 + ensaio no CI (Recomendado)" | O "copiar", já provado por restauração | Conferir 100% ao vivo, com quem escreve excluído (condição C1 do aceite da P1), e trocar: NL-3.1d; ensaio a partir de cada schema publicado (NL-I.381): NL-3.1d |
| 4 | "com segundo passo opcional, opt-in, nas configuracoes"; "Guardar no Bitwarden (Recomendado)" | Nada muda; bibliotecas só do projeto (QtCore e Connector/C) | NL-3.3 |
| 5 | "Cópia e série nova (Recomendado)" e "Somar as duas (Recomendado)" | A cópia que fica 30 dias, nunca apagada nem sobrescrita por esta fatia | Remoção no prazo, as 48 h do original, "Voltar à cópia" e série nova ao restaurar sem o banco atual: NL-3.1d e INBOX |
| 6 | "Sem envio automático (Recomendado)" | A cópia nunca sai da máquina; nenhuma rede | Sem pendência |

### 3.3 O que é irreversível ou toca chave e dado, e o que isso exige no plano

1. **Formato 1 da cópia (porta P4).** Exige versão no cabeçalho, recusa de versão mais nova, congelamento no marco e a ADR-0009 (passo 7).
2. **Todo o dado do usuário num segundo lugar:** campos pessoais cifrados, metadados em claro e, no futuro, as cópias da DEK e o contêiner do A1. Exige o modelo de ameaça (4.1), a revisão do Narciso, a mutação (P2) e o teste sem texto claro da fixture (5.3).
3. **DROP DATABASE no servidor do usuário.** Exige as guardas de 2.1, cada uma em função testada sem servidor, e os mutantes M8 a M10, M15 e M17.
4. **Privilégio para o script da NL-3.6.** Exige integração com uma conta de 8 privilégios (5.3) e a lista à NL-3.6 (INBOX). O CISO avisou: "o banco temporário exige permissão já concedida no script de instalação" (seção 0.2).

---

## 4. Segurança e privacidade (pergunta 4)

### 4.1 Modelo de ameaça curto

| Ameaça | Controle nesta fatia | Residual |
|---|---|---|
| Quem lê a pasta | Pasta 0700 e arquivo 0600: outro usuário do sistema não lê. Os campos pessoais seguem cifrados pela K_campo do cofre | O próprio usuário, ou programa dele fora do sandbox, lê, como lê a senha do banco e o arquivo S. Metadados legíveis e arquivo sem a cifra do InnoDB, residual que o líder leu na pergunta `Antes` |
| Cópia roubada (levada da máquina, backup do home) | Os dados pessoais só abrem com um fator do cofre da época | A cópia abre com a senha antiga, o código antigo e o A1 com a senha dele (C1.2 vale também para o arquivo). O aviso de cópia antiga ao trocar senha, recuperar, trocar o A1 ou revogar o headless vai à INBOX |
| Cópia adulterada | Leitor robusto: nenhum comprimento além do arquivo, perfil estrito, UTF-8 conferido, nenhum SQL do arquivo, estrutura só do binário, escrita só no temporário por parâmetro vinculado. Campo cifrado herda a tag GCM com AAD por tabela, coluna, linha e key_id (ADR-0003 regra 1): valor alterado e valor trocado entre linhas ou colunas falham ao abrir o cofre. A tag não pega linha removida nem a volta de um campo ao valor cifrado antigo da mesma linha, que tem a mesma AAD (achado M-5 do CISO). Linhas com MAC da regra 12, quando a NL-3.3 existir, seguem a mesma lógica | Sem chave, o hash só pega acidente: coluna em claro alterada, linha removida e valor antigo da mesma linha passam. Aceito pelo líder na P1, com as condições C1 a C3 (4.2) |
| Troca de cópia | No fluxo da migração, a prova exige o SHA-256 devolvido na geração (`copia.arquivo_trocado`) | Fora desse fluxo ("Voltar à cópia", futuro), a escolha é do usuário; "Cópia e série nova" impede reusar número |
| Cópia antiga | Nesta fatia a cópia só vai ao temporário | Restaurar como produção é de fatia futura, com a série nova da Fase 5 |
| Apagar o banco errado | Nome literal reservado, nome real diferente antes de qualquer DDL, trava própria, resto alheio nunca apagado, descarte só do objeto que a restauração construiu | Banco criado à mão com o nome reservado, vazio ou com a marca e só tabelas do catálogo, seria reaproveitado ou apagado (nome documentado como reservado; regra única de 2.1, passo e) |
| Escrever no banco real | Nenhuma escrita por construção; a conexão do temporário confere `DATABASE()`; teste de banco intacto | Nenhum |
| Decisão do resto e DROP fora de uma operação atômica (revisão de segurança do passo 4) | A `nl_restauro` impede outro restauro entre a leitura do resto e o DROP | Residual BAIXO, registrado no aceite do passo 7: um ator fora do app que crie tabela no banco reservado entre a leitura e o DROP perde essa tabela |
| Disco cheio | Geração falha sem arquivo pela metade com nome (`copia.sem_espaco`); temporário que enche o servidor falha e é descartado | Disco único leva banco e cópia (REDAÇÃO DO CISO, A2.3) |
| Objeto do servidor criado fora do app (gatilho, rotina, evento) | A conta do produto não os cria; a conferência recusa visão, chave estrangeira e AUTO_INCREMENT, que ela vê (1.4) | O que um administrador criar fora do app não entra na cópia nem volta na restauração (1.4). Num banco temporário que parece vazio, esse objeto é reaproveitado e apagado junto no descarte (residual BAIXO, Narciso, 28/11/2026, 16:46; 2.1, passo e) |
| Cópia apagada ou trocada depois da prova (achado B-2 do CISO) | Nesta fatia não há troca, então não há o que proteger depois da prova | Requisito da NL-3.1d: logo antes da troca, conferir que o arquivo existe e que o SHA-256 dele é o da memória (C2); sem isso, a troca não roda (seção 10) |
| Log binário do servidor (achado M-6 do CISO) | Nenhum: a conta do produto não desliga o log binário da sessão | Pelo parecer do CISO (não reli a fonte), o MySQL 8.4 liga o log binário por padrão, em formato ROW, por 30 dias, e o MariaDB o deixa desligado. Cada prova regrava o banco inteiro no log do servidor, com os campos cifrados e os metadados em claro. Vai à INBOX, para a NL-3.6 e para o CLO (seção 10, item l) |

### 4.2 Autenticação da cópia

- **O que existe:** SHA-256 contra acidente; vínculo pelo SHA-256 que o chamador guarda na memória (C2); tag GCM dos campos cifrados, que acusa valor alterado e troca entre linhas ou colunas, mas não linha removida nem a volta ao valor antigo da mesma linha (M-5); MAC da regra 12 quando a NL-3.3 existir.
- **O que fica aberto sem chave:** troca por cópia mais antiga fora do fluxo da migração, linha removida, valor antigo da mesma linha e coluna em claro alterada. Quem consegue isso tem acesso de escrita à pasta do usuário, ou a um backup dela, o mesmo domínio que já permite escrever no banco (senha do banco em arquivo só do dono, NF-30; residuais C3.1 e C3.8, `docs/seguranca/modelo-de-ameacas.md:89` e `:96`).
- **Decisão do líder, 28/11/2026, por AskUserQuestion, verbatim:** "Sem chave, risco registrado (Recomendado)" (P1, seção 8). O aceite do risco vale com as três condições do parecer do Narciso, que entram no registro em `AUDITORIAS.md` no passo 7:
  - **C1:** a NL-3.1d mantém a conferência de 100% entre o temporário e o banco real ao vivo, com quem escreve excluído, antes de migrar (3.2, linha da Fase 3); se ela for cortada, o aceite cai.
  - **C2:** o SHA-256 da geração vive só na memória do processo, com geração e restauração na mesma execução, e nunca é gravado ao lado da cópia como prova (2.2, item 1).
  - **C3:** o aceite se reabre no primeiro destes três: o botão "Salvar cópia em outro lugar", o "Voltar à cópia" ou o marco da Fase 0, em que o formato congela (1.3).
- Com a opção 1, nada muda nos passos 2 a 5, que podem começar.

### 4.3 O que entra em log

Nada. A fatia não chama o `Log`. Devolve resultado estruturado e erro com código estável e mensagem fixa, sem caminho, nome de banco, de tabela ou de coluna e sem valor. A ADR-0005 proíbe "nome e caminho de arquivo" (`docs/adr/0005-logs-sem-pii.md:24`). O evento de log e de auditoria da cópia é da NL-3.1d, pela allowlist da ADR-0005: códigos, contagens, versão do schema, tamanho, duração e instante.

### 4.4 Mutação (NF-12)

- A fatia toca segurança e privacidade (4.1), então a mutação vale (NF-12, L-27). Decisão do líder, 28/11/2026, por AskUserQuestion, verbatim: "Os 15 mutantes (Recomendado)" (P2, seção 8): os 14 da primeira versão deste plano e o M15 do parecer do Narciso. O M16 (achado B-5) e o M17 (metade do catálogo na regra do resto, achado A-1) vieram depois. Decisão do líder, 28/11/2026, por AskUserQuestion, verbatim: "Incluir os 2, total de 17 (Recomendado)". São 17 mutantes, M1 a M17.
- **Desenho para a mutação morrer em teste de unidade (DA-3.1c.12):** toda decisão de segurança mora em função testável sem servidor, e a orquestração da prova recebe as operações (servidor, arquivo) por interface, com operações falsas no teste. Assim os mutantes rodam no job nativo ubuntu26.04, no molde de `tools/mutacao/mutante_catalogo.sh`: cópia do SHA fora do workspace, troca de uma linha com contagem exata, executável com sha diferente, morte só pela asserção exata do slot, seletor por caminho no `ci.yml`, fail-secure sem base.

| Mutante | O que o mutante faz | Slot que o mata |
|---|---|---|
| M1 PASTA_LARGA | não reduz a pasta a 0700 | `tst_pasta_copias` `pastaLargaFicaSoDoDono` |
| M2 PASTA_SEGUE_LINK | abre a pasta seguindo link simbólico | `tst_pasta_copias` `pastaQueELinkSimbolicoRecusada` |
| M3 ARQUIVO_0644 | cria o arquivo com 0644 | `tst_arquivo_copia` `arquivoNasceSoDoDono` |
| M4 SOBRESCREVE_COPIA | liga o arquivo trocando o destino | `tst_arquivo_copia` `copiaAnteriorNuncaSobrescrita` |
| M5 SEM_CONFERENCIA_DO_HASH | `conferirArquivoCopia` não confere o SHA-256 | `tst_copia_formato` `hashErradoRecusadoAntesDoParse` |
| M6 PARSE_ANTES_DO_HASH | `conferirArquivoCopia` faz o parse do cabeçalho antes de conferir o SHA-256 | `tst_copia_formato` `hashErradoEMalformadoRecusadoPeloHash` |
| M7 COMPRIMENTO_SEM_LIMITE | `lerBytes`, a única guarda do fim do corpo (DA-3.1c.34), aceita quantidade além do resto do corpo | `tst_copia_formato` `comprimentoMaiorQueOArquivoRecusado` (linha que mata: comprimento declarado que passa do arquivo inteiro; com o mutante, a leitura chega ao fim do arquivo e sai `arquivo_corrompido`, não `formato_invalido`) |
| M8 SEM_GUARDA_DO_NOME | tira a guarda do nome reservado | `tst_prova_restauracao` `nomeReservadoRecusadoAntesDeQualquerDdl` (linhas: nome igual; nome em maiúsculas) |
| M9 APAGA_RESTO_ALHEIO | apaga resto sem olhar a tabela-marca, como foi aprovado | `tst_prova_restauracao` `restoAlheioRecusadoSemApagar` (linha: sem a marca, só tabelas do catálogo) |
| M10 SEM_DESCARTE_NA_FALHA | o caminho de falha não descarta | `tst_prova_restauracao` `falhaEmCadaPassoDescartaOTemporario` |
| M11 SEM_CONFERENCIA_LINHA_A_LINHA | a comparação de linhas sempre aprova | `tst_prova_restauracao` `linhaDivergenteReprova` |
| M12 SEM_SHA_ESPERADO | ignora o SHA-256 da geração | `tst_prova_restauracao` `arquivoTrocadoRecusadoAntesDoTemporario` (nome novo, DA-3.1c.45) |
| M13 SEM_COMPLETUDE | a conferência de completude sempre aprova | `tst_copia_catalogo` `tabelaForaDoCatalogoRecusada` |
| M14 SCHEMA_MAIS_NOVO_ACEITO | aceita N maior que o catálogo | `tst_copia_catalogo` `schemaMaisNovoQueOCatalogoRecusado` |
| M15 SEM_CONFERENCIA_DO_BANCO_DA_SESSAO | a segunda conexão deixa de conferir `SELECT DATABASE()` igual ao reservado (2.1, passo f) | `tst_prova_restauracao` `sessaoForaDoTemporarioNaoEscreve` |
| M16 SEM_CONFERENCIA_DE_ESTRUTURA | a comparação de estrutura sempre aprova | `tst_copia_catalogo` `estruturaDivergenteRecusada` |
| M17 RESTO_COM_TABELA_ALHEIA_APAGADO | a regra do resto aceita a marca com uma tabela fora do catálogo | `tst_prova_restauracao` `restoAlheioRecusadoSemApagar` (linha: marca com tabela fora do catálogo) |

- O `fsync` do arquivo e da pasta não é observável em teste de unidade: um mutante que o tirasse sobreviveria. Fica na revisão do diff pelo security-engineer, declarado, sem mutante.
- Também sem mutante próprio, declarados e com teste (DA-3.1c.33): a comparação, em cada passada, do SHA-256 do arquivo com o valor da memória (o slot `arquivoTrocadoEntrePassadasRecusado` a prova; o M12 cobre a função de comparação, não a chamada em cada passada) e as guardas do `abrirCopiaParaLeitura` (provadas por `aberturaDeLeituraRecusaLinkSimbolico`, `aberturaDeLeituraRecusaArquivoNaoRegular` e `aberturaDeLeituraDeCopiaAusente`, DA-3.1c.35). Os 17 mutantes aprovados pelo líder não mudam de número.

---

## 5. Testes e pisos (pergunta 5)

### 5.1 Regras

- Cada teste nasce vermelho antes do código (L-35, NF-33). O commit R traz os testes e esboços que devolvem `copia.nao_implementado` (precedente: "No R, migrar é esboço e cada slot falha por sql.nao_implementado", `tests/integracao/banco/tst_migrador_banco.cpp:5`). O commit G traz o código. O executor grava a saída real do vermelho e do verde (log do CI do SHA, ou contêiner local opcional) num arquivo em `/var/tmp` e cita o caminho (NF-09).
- O CI do SHA empurrado é o portão (NF-04), com base no último SHA verde da branch; como a fatia muda `CMakeLists`, roda tudo.
- Sem e2e: a fatia não tem comando de CLI (DA-3.1c.13).

### 5.2 Unidade (sem servidor: 4 distros, asan e Flatpak)

| Executável novo | Slots | Vermelho de estreia |
|---|---|---|
| `tests/unit/foundation/sql/tst_copia_formato.cpp` | `idaEVoltaDeCadaTipo` (inteiro mínimo, máximo, zero e negativo; texto com caractere de 4 bytes e maior que 256 bytes; bytes com os 256 valores; data; instante com microssegundos; nulo), `codificacaoDeterministica`, `sha256DoArquivoInteiroDevolvido`, `hashErradoRecusadoAntesDoParse`, `hashErradoEMalformadoRecusadoPeloHash`, `qualquerByteTrocadoOuCorteRecusado` (todo byte e todo corte de um arquivo pequeno), `formatoDesconhecidoRecusado` (linhas: marca errada; versão 0), `versaoDeFormatoMaisNovaRecusada` (`copia.formato_mais_novo`), `comprimentoMaiorQueOArquivoRecusado` (`copia.formato_invalido`), `itemForaDoPerfilRecusado` (7 linhas: tamanho indefinido, tag fora do perfil, ponto flutuante, simples fora do nulo, mapa, inteiro fora da forma mais curta, comprimento fora da forma mais curta), `textoComUtf8InvalidoRecusado`, `rodapeDaTabelaDivergenteRecusado`; e, do passo 2b, `escritorEntregaCadaLinhaAoDispositivo`, `leitorNaoAdiantaMaisQueUmBloco`, `qtDecodificaAMesmaCopia` e `codificacaoIgualADoQt`; e, do passo 2d, `fecharDevolveOHashDoQueFoiLido` (DA-3.1c.40) | esboço devolve `copia.nao_implementado`; os 12 do passo 2 reprovaram pela asserção, e os 4 do 2b nascem vermelhos sobre a API incremental ainda vazia; o do 2d nasce vermelho contra o `fechar` de hoje; 17 slots |
| `tests/unit/foundation/sql/tst_copia_catalogo.cpp` | `catalogoQueCobreOBancoAceito`, `tabelaForaDoCatalogoRecusada`, `colunaForaDoCatalogoRecusada`, `tipoForaDaListaRecusado` (linhas: DECIMAL, FLOAT, DOUBLE, TIMESTAMP, DATETIME sem 6, JSON, BIT, ENUM, BIGINT UNSIGNED, texto latin1, texto com collation sem `_bin`), `objetoNaoSuportadoRecusado` (linhas: visão, gatilho, rotina, evento, chave estrangeira, AUTO_INCREMENT), `tabelaSemChavePrimariaRecusada`, `migracaoInterrompidaRecusada`, `bancoSemSchemaRecusado`, `schemaMaisNovoQueOCatalogoRecusado`, `checksumDaCopiaDiferenteDoCatalogoRecusado`, `prefixoDoCatalogoPelaVersaoDaCopia`, `isolamentoForaDoRepeatableReadRecusado` (linhas: READ-COMMITTED, READ-UNCOMMITTED e vazio recusam; REPEATABLE-READ e SERIALIZABLE passam), `estruturaIgualAceita`, `estruturaDivergenteRecusada` (linhas: tipo, collation, nulidade, padrão, ordem de coluna, índice a mais, índice sem unicidade), `tabelaMarcaForaDaComparacao` | idem; 15 slots |
| `tests/unit/mid/persistencia/tst_pasta_copias.cpp` | `pastaPeloXdgDataHome`, `pastaPadraoSemXdg`, `xdgDataHomeRelativoIgnorado`, `pastaNasceSoDoDono` (com umask 000), `pastaLargaFicaSoDoDono`, `pastaQueELinkSimbolicoRecusada` | idem |
| `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` | `arquivoNasceSoDoDono` (0600 com umask 000), `copiaAnteriorNuncaSobrescrita`, `falhaNaGravacaoNaoDeixaArquivo` (no 3b, falha no meio das partes), `semEspacoDevolveCodigoProprio` (escrita falsa que falha com ENOSPC; no 3b, numa parte do meio), `nomeSemDadoPessoal`, `erroSemCaminho`; e, do passo 3b, `arquivoRecebeCadaParteNaHora` e `aberturaDeLeituraRecusaLinkSimbolico` (`copia.arquivo_inseguro`); e, do passo 2c, `aberturaDeLeituraRecusaArquivoNaoRegular` (linhas: diretório; FIFO, que não pode travar a abertura) e `aberturaDeLeituraDeCopiaAusente` (`copia.ausente`) | idem; 10 slots |
| `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` (operações falsas, que registram cada chamada) | `nomeReservadoRecusadoAntesDeQualquerDdl` (linhas: nome igual; nome em maiúsculas; o nome vem do `SELECT DATABASE()` da conexão real, não da configuração), `arquivoTrocadoRecusadoAntesDoServidor`, `restoVazioReaproveitado` (vazio com as opções da criação: reaproveitado sem DROP e sem CREATE), `restoVazioComOpcaoDiferenteRecusado` (linhas: charset diferente; collation diferente; recusa sem DDL), `restoComMarcaApagado` (marca e só tabelas do catálogo), `restoAlheioRecusadoSemApagar` (linhas: tabela alheia sem a marca; só tabelas do catálogo sem a marca; marca com tabela fora do catálogo), `sessaoForaDoTemporarioNaoEscreve`, `linhaDivergenteReprova`, `falhaEmCadaPassoDescartaOTemporario` (uma linha por passo de 2.1), `geracaoEntregaCadaPaginaAntesDaSeguinte` (a falsa registra o `COUNT(*)` de cada tabela antes da primeira página dela), `restauracaoInserePorPaginaSemGuardarAsAnteriores`, `arquivoTrocadoEntrePassadasRecusado` (DA-3.1c.33), `colunasDaSecaoDivergentesRecusadasAntesDeInserir` (`copia.coluna_divergente` e nenhuma inserção, DA-3.1c.27) | idem; 13 slots do passo 4, com `arquivoTrocadoRecusadoAntesDoServidor` renomeado para `arquivoTrocadoRecusadoAntesDoTemporario`, mais os 9 da correção (DA-3.1c.45): `escopoDoBancoDeTrabalhoSempreDescarta`, `secoesDiferentesDoCatalogoRecusadas`, `limpezaQueFalhaDevolveOErroPrimario`, `literaisDoTemporarioSaoOsDaConferencia`, `arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade`, `sessaoDeLeituraForaDoTemporarioRecusada`, `mensagensSemCaminhoNomeOuValor`, `conferenciaComLinhaAMaisOuAMenosReprova` e `marcaQueFalhaNoReaproveitamentoNaoApaga`; 22 slots |

### 5.3 Integração com o banco (rótulo `banco`, os 16 pares)

- Arquivo novo `tests/integracao/banco/tst_copia_banco.cpp`, registrado como os do migrador (`tests/integracao/banco/CMakeLists.txt:46-61`), com catálogos de teste literais: duas tabelas com todos os tipos da lista e `LIMIT 3` no literal, mais a `nl_migracao`, no molde dos catálogos de `tst_migrador_banco.cpp:41-57`. O teste pode ligar o motor `cripto` para a fixture cifrada; o código da fatia nunca o liga.
- **Conta de 8 privilégios (DA-3.1c.15):** o harness cria também `notalivre_produto`, com exatamente `SELECT, INSERT, UPDATE, DELETE, CREATE, DROP, ALTER, INDEX` no prefixo (o m2 de `onda3_nl-i182.md:68`), e todos os 16 slots da cópia conectam com ela, inclusive no arranjo de cada slot. A `notalivre_teste`, com 9 privilégios, fica para os slots de hoje. Isso prova que os 8 bastam para copiar e restaurar, o que a NL-3.6 precisa ("Permissões do script conforme a NL-3.P, provadas contra a NL-3.1", plano `:703`).
- **Banco próprio e execução em série:** cada slot da cópia usa como banco real o `notalivre_teste_copia`, criado e apagado pelo próprio slot, porque a conferência de completude recusa tabela alheia, e as tabelas dos slots do migrador ficam em `notalivre_teste`. FATO: o preset `banco` não fixa paralelismo (`CMakePresets.json`, sem `execution`), então o ctest roda em série (INFERÊNCIA: sem `CTEST_PARALLEL_LEVEL` no ambiente do harness). Mesmo assim, os 16 slots levam a propriedade `RESOURCE_LOCK` do CTest sobre `notalivre_restauro`, porque dividem o nome reservado e a trava de servidor, e em paralelo um derrubaria o outro.
- **Isolamento em todo slot:** toda geração passa pela conferência do isolamento (1.5), então os 16 slots medem nos 16 pares qual nome de variável cada versão responde, sem slot próprio.

| Slot | O que prova | Vermelho de estreia |
|---|---|---|
| `copiaERestauracaoIgualLinhaALinha` | gera, restaura, compara o temporário ao vivo com o original linha a linha (oráculo independente do formato), cruza páginas, confere `COUNT(*)` e descarta | esboço |
| `restauradoDecifraComAChaveDeSempre` | coluna com texto cifrado por `cifrarAes256Gcm` (`aead.h:27-28`) com chave e AAD da fixture; depois de restaurar, decifra com a mesma chave e a mesma AAD, sem chave alguma passada à cópia | esboço |
| `copiaSemTextoClaroDaFixture` | os bytes do arquivo não têm o CPF nem o nome da fixture cifrada; controle no mesmo slot: a variante com o mesmo texto numa coluna em claro faz a varredura achar, o que prova que ela enxerga | esboço |
| `bancoRealIntactoDepoisDaProva` | resumo de todas as linhas e estrutura do banco real iguais antes e depois; `notalivre_restauro` ausente no fim | esboço |
| `tabelaForaDoCatalogoNaoGeraArquivo` | tabela a mais no real: recusa, pasta sem arquivo novo | esboço |
| `estruturaDivergenteRecusada` | índice a mais no real, feito fora das migrações: `copia.estrutura_divergente`, temporário descartado | esboço |
| `restauracaoDivergenteReprova` | catálogo de teste com INSERT defeituoso (duas colunas do mesmo tipo trocadas): `copia.restauracao_divergente`, temporário descartado | esboço |
| `restoAlheioNaoEApagado` | linhas: `notalivre_restauro` criado antes com uma tabela alheia e sem a marca; só com tabelas do catálogo e sem a marca; com a marca e uma tabela fora do catálogo. Nas três, recusa, e o banco e as tabelas seguem lá | esboço |
| `restoDeTentativaAnteriorEApagado` | resto com a marca e as tabelas do catálogo (prova anterior que não descartou): apagado, e a prova passa | esboço |
| `restoVazioReaproveitado` | resto vazio com as opções da criação: reaproveitado sem DROP e sem CREATE, e a prova passa | esboço |
| `restoVazioComOutraCollationRecusado` | resto vazio criado com outra collation (o slot que o Narciso pediu ao confirmar a DA-3.1c.18): recusa, banco intacto, sem DDL | esboço |
| `bancoRealComNomeReservadoRecusado` | conexão real num banco chamado `notalivre_restauro`: recusa antes de qualquer DDL, banco intacto | esboço |
| `copiaEsperaATravaDaBase` | outra sessão com a trava do migrador: recusa sem arquivo | esboço |
| `provaEsperaATravaDoTemporario` | outra sessão com `nl_restauro`: recusa sem DDL | esboço |
| `copiaDeSchemaMaisNovoRecusadaSemEscrita` | cópia com versão acima do catálogo: recusa sem criar o temporário | esboço |
| `copiaGrandeMedida` | 2.000 linhas de 4 KiB: imprime uma linha `NL-COPIA-MEDIDA` com tempo, tamanho e pico de memória residente (`getrusage`), só como medida; confere só a igualdade, sem limite de tempo (L-43: o critério por medição não é fixado aqui) | esboço |

### 5.4 Pisos e como medir

| Registro | Hoje | Efeito estimado |
|---|---|---|
| `tools/conteiner/piso_testes.txt` | 564 | +5 entradas (os 5 executáveis de unidade) |
| `flatpak/piso_suite.txt` | 432 | +5, se nenhum tiver guarda `NL_FLATPAK_BUILD`; o executor confere que `O_TMPFILE` funciona no build Flatpak e, se não, registra a exceção em `flatpak/testes_fora_do_flatpak.txt` com o motivo |
| `tests/funcoes_esperadas_por_distro.txt` | 1934 nas 4 distros, 1652 no Flatpak | 70 slots, contadas as linhas de dados no lugar dos slots com dados, e mais 2 por executável: perto de +150, medido pelo run; os números que o QA pôs na worktree (+189 funções e +36 entradas) são estimativa anterior a esta correção e se refazem no passo 6 |
| `slots:` do job `banco` (`ci.yml:843`, `:846`, `:849`, `:852`) | 43 por par | +16, nas quatro linhas, no mesmo diff |

O número medido entra no mesmo diff, com a conta no comentário, como em `tests/funcoes_esperadas_por_distro.txt`. Se o primeiro run divergir, o commit seguinte corrige com o número medido. O executor do passo 6 mede o tempo do harness por par no primeiro run verde; se o teto de 120 minutos do job ficar a menos de 15 minutos, volta ao CTO antes de cortar slot.

---

## 6. Passos (pergunta 6)

Executor e revisor distintos (L-12); o main orquestra e não executa (L-10). Até 4 agentes, no máximo 2 executores ao mesmo tempo, sem dois no mesmo arquivo; um pesado por vez na trava `~/.claude/bin/pesado` (NF-07). Commits em Conventional Commits citando `NL-3.1c`; autor e SPDX da NF-10; PR da `fatia/NL-3.1c` para a `onda-3`.

| Passo | O que e onde | Executor | Revisor | Pronto quando | Espera |
|---|---|---|---|---|---|
| 0 | Parecer sobre as seções 4 e 7 deste plano e sobre a P1 e a P2, antes de irem ao líder | Narciso (CISO) | o main confere contra este plano | feito: parecer de 28/11/2026, 16:01, incorporado nesta emenda | nada |
| 1 | Conta do produto no harness: função nova em `tools/conteiner/banco/sql_root.sh` (conta `notalivre_produto`, 8 privilégios), senha nova em `tools/conteiner/banco/credencial.sh` no molde das outras e conferida fora dos logs por `nl_banco_conferir_senha_fora`, as variáveis `NL_BANCO_USUARIO_PRODUTO` e `NL_BANCO_SENHA_ARQUIVO_PRODUTO` no `executor.env` de `tools/conteiner/integracao_banco.sh`, a leitura delas em `tests/integracao/banco/ambiente_banco.h`, e o autoteste do harness se ele contar contas ou arquivos | devops-sre | security-engineer | job `banco` verde nos 16 pares com os 43 slots de hoje; a terceira senha fora de todo log | nada |
| 2 | Formato e catálogo, só Foundation: `src/foundation/sql/include/nl/foundation/sql/copia_formato.h` e `copia_catalogo.h`; `copia_escrita.cpp`, `copia_leitura.cpp`, `copia_catalogo.cpp`, `copia_migracoes.cpp` (a entrada da `nl_migracao`), `copia_isolamento.cpp` (decisão pura do isolamento) e `copia_estrutura.cpp` (comparação pura de estrutura); o `CMakeLists.txt` do motor; os dois executáveis de 5.2 e o `CMakeLists.txt` deles | backend-engineer | security-engineer (leitor de entrada não confiável) | os 27 slots vistos vermelhos no R e verdes no G; asan verde; portão de camadas verde | nada (P1 respondida) |
| 3 | Pasta e arquivo, só Mid: `src/mid/persistencia/pasta_copias.cpp` e `arquivo_copia.cpp`, os cabeçalhos em `src/mid/include/nl/mid/persistencia/`, o `CMakeLists.txt`; os dois executáveis de 5.2 e o `CMakeLists.txt` de `tests/unit/mid/persistencia` | backend-engineer (segunda instância) | security-engineer | os 12 slots R e G; asan verde | nada; corre ao lado do 2 |
| 2b | Escrita e leitura incrementais e ajustes da entrega do passo 2 (DA-3.1c.26 a DA-3.1c.33), só Foundation: `copia_formato.h`, `copia_escrita.cpp` e `copia_leitura.cpp` passam a `EscritorCopia`, `conferirArquivoCopia` e `LeitorCopia` sobre `QIODevice`, e `escreverCopia` e `lerCopia` saem do cabeçalho público; códigos da DA-3.1c.28 (`sequencia()` com `formato_invalido`, `copia.formato_mais_novo` novo); MEDIUMINT em `copia_catalogo.cpp:126`; `tst_copia_formato.cpp` reescrito sobre `QBuffer`, com os 4 slots novos, e a linha do MEDIUMINT em `tst_copia_catalogo.cpp`; o `CMakeLists.txt` do motor e o dos testes, se mudar a lista de arquivos | backend-engineer | security-engineer (leitor de entrada não confiável) | os 4 slots novos vistos vermelhos no R e verdes no G; os 27 de antes verdes sobre a API nova; asan verde | nada |
| 3b | Arquivo por partes (DA-3.1c.33), só Mid: `arquivo_copia.h` e `arquivo_copia.cpp` trocam o `gravarCopiaNova` de conteúdo inteiro por `ArquivoCopiaNovo` (abre sem nome, recebe as partes por um `QIODevice` próprio sobre o descritor, que escreve pela costura `EscritaDescritor`, publica com fsync, linkat e fsync da pasta, e descarta se não publicar) e ganham `abrirCopiaParaLeitura` (openat com `O_RDONLY`, `O_NOFOLLOW` e `O_CLOEXEC` pelo descritor da pasta, arquivo regular do próprio usuário); `tst_arquivo_copia.cpp` com as falhas no meio das partes e os 2 slots novos; o `CMakeLists.txt`, se mudar a lista de arquivos | backend-engineer (segunda instância) | security-engineer | os 2 slots novos R e G; os 6 de antes verdes; asan verde | nada; corre ao lado do 2b |
| 2c | Guarda única do fim do corpo e códigos da leitura (DA-3.1c.34 e DA-3.1c.35): em `src/foundation/sql/copia_leitura.cpp`, `sequencia()` perde a conferência do comprimento contra o resto do corpo, que fica só em `lerBytes()`; em `tst_copia_formato.cpp`, a linha do comprimento que passa do arquivo inteiro em `comprimentoMaiorQueOArquivoRecusado`; em `src/mid/include/nl/mid/persistencia/arquivo_copia.h` e `src/mid/persistencia/arquivo_copia.cpp`, a abertura de leitura com `O_NONBLOCK` e os códigos `copia.ausente`, `copia.arquivo_inseguro` e `copia.leitura`; em `tst_arquivo_copia.cpp`, os 2 slots novos e o código novo no slot do link simbólico | backend-engineer (segunda instância) | security-engineer | os 2 slots novos e a linha nova vistos vermelhos no R e verdes no G; os de antes verdes; asan verde | nada; corre ao lado do 4 |
| 2d | O `fechar` do `LeitorCopia` devolve o SHA-256 dos bytes lidos de fato na passada, corpo e rodapé (DA-3.1c.40), só Foundation: `src/foundation/sql/copia_leitura.cpp`, o comentário de `copia_formato.h` e `tests/unit/foundation/sql/tst_copia_formato.cpp` (slot `fecharDevolveOHashDoQueFoiLido`) | backend-engineer (segunda instância) | security-engineer | o slot novo visto vermelho no R e verde no G; os 16 de antes verdes; asan verde | nada; corre ao lado da correção do passo 4 |
| 4 | Orquestração com operações por interfaces de cada frente (DA-3.1c.36), só Mid: `banco_temporario.cpp` (guarda do nome pela sessão, regra única do resto da DA-3.1c.18, marca com valor aleatório, objeto de banco de trabalho), `copia_seguranca.cpp` (`gerarCopia`, `restaurar`, `conferir`, `descartar`, `provarRestauracao`), `catalogo_copia_produto.cpp`, os cabeçalhos deles em `src/mid/include/nl/mid/persistencia/` e o `CMakeLists.txt` de `src/mid/persistencia`; `tst_prova_restauracao.cpp` e o `CMakeLists.txt` de `tests/unit/mid/persistencia`; a geração com `COUNT(*)` antes das páginas, as colunas de cada seção conferidas antes da primeira linha (DA-3.1c.27) e as três passadas da restauração (DA-3.1c.33), sobre as APIs do 2b e do 3b | backend-engineer | security-engineer (Narciso: guardas do DROP) e qa-engineer | os 22 slots: no R2, os 13 de antes verdes sobre a API nova e os 9 novos vermelhos, ou com o vermelho provado como diz a DA-3.1c.45; no G2, os 22 verdes; nenhum include de `src/foundation/cripto` em `src/` | 2b e 3b |
| 5 | Adaptadores no banco: em `src/foundation/sql`, conferência do isolamento por SELECT literal, leitura paginada com `COUNT(*)`, `information_schema`, inserção e releitura (`copia_banco.h`, `copia_geracao_banco.cpp`, `copia_restauracao_banco.cpp`), e a extração da trava de `migracao_aplicacao.cpp:44-77` para `privado/.../trava_da_base.h` e `trava_da_base.cpp`, sem mudar o comportamento; em `src/mid/persistencia`, o adaptador real das operações do passo 4 (`operacoes_copia_banco.cpp` e o cabeçalho dele); os `CMakeLists.txt` de `src/foundation/sql` e de `src/mid/persistencia`; `tests/integracao/banco/tst_copia_banco.cpp` e o registro em `tests/integracao/banco/CMakeLists.txt`, com `RESOURCE_LOCK` | backend-engineer | qa-engineer; tech-lead na extração da trava | os 16 slots vistos vermelhos no R e verdes no G nos 16 pares; os 12 slots do migrador verdes | 4 (o 1 está feito) |
| 6 | 6a: pisos de 5.4 fora do `ci.yml` (`tools/conteiner/piso_testes.txt`, `flatpak/piso_suite.txt`, `tests/funcoes_esperadas_por_distro.txt` e, se preciso, `flatpak/testes_fora_do_flatpak.txt`), com a conta. 6b: `tools/mutacao/mutante_copia.sh`, com os 17 mutantes aprovados (M1 a M17), o seletor dele no job nativo do `ci.yml` e as quatro linhas `slots:` do job `banco`; o `ci.yml` inteiro fica com o 6b | qa-engineer (6a); devops-sre (6b) | tech-lead (6a); security-engineer (6b) | CI verde com as contagens exatas; mutação com `encontradas = aplicadas = mortas`, zero sobrevivente | 5 |
| 7 | Documentos: ADR-0009 (`docs/adr/0009-copia-do-banco-e-prova-de-restauracao.md`), com o formato 1 como implementado, o catálogo, os tipos, a pasta, o banco reservado, o que a prova prova e não prova, e a resposta da P1; o que o leitor recusa fora da forma mais curta (B-3); linhas C3.9 (cópia em arquivo), C3.10 (banco temporário), C3.11 (cópia apagada antes da troca, B-2) e C3.12 (log binário do servidor, M-6) em `docs/seguranca/modelo-de-ameacas.md`; aceite de risco do Narciso em `AUDITORIAS.md`, com as condições C1 a C3 (4.2) e o residual BAIXO do caso vazio (2.1, passo e); `TODO.md` (NL-3.1c em "Pendente verificação", a INBOX e as heranças da NL-3.1d e da NL-3.6 da seção 10); ponteiro para este arquivo no plano, em `:698` e `:724` | software-architect (ADR); technical-writer (o resto) | security-engineer (ADR, ameaças e aceite); qa-engineer (texto, sem travessão nem meia-risca) | os documentos no diff | 5 |
| 8 | Revisões finais e merge: APROVA do qa-engineer e do Narciso no SHA final; CI do SHA lido pelo MCP do GitHub, com spot-check arquivo:linha no blob (NF-09); merge na `onda-3` só com o APROVA registrado e o SHA igual ao `<merge>^2` (NF-20) | merge por agente operacional; o main orquestra | qa-engineer | critério de pronto da fatia, abaixo | 6 e 7 |

**Ordem:** o passo 0 está feito e todas as perguntas estão respondidas. Despacho, com no máximo 2 executores ao mesmo tempo e nunca dois agentes no mesmo arquivo:

- **Ondas A e B (feitas):** passo 1 (commit `12b6210`), passo 2 (`5304943`) e passo 3 (`5200561`).
- **Onda A2:** passos 2b e 3b juntos. Os arquivos são disjuntos: o 2b fica em `src/foundation/sql` e `tests/unit/foundation/sql`; o 3b, em `src/mid/persistencia`, `src/mid/include/nl/mid/persistencia` e `tests/unit/mid/persistencia`.
- **Onda C:** o passo 4 e o passo 2c juntos. Os arquivos são disjuntos: o 4 cria `banco_temporario`, `copia_seguranca` e `catalogo_copia_produto` e mexe nos `CMakeLists.txt` de `src/mid/persistencia` e de `tests/unit/mid/persistencia`; o 2c mexe só em `copia_leitura.cpp`, `tst_copia_formato.cpp`, `arquivo_copia.h`, `arquivo_copia.cpp` e `tst_arquivo_copia.cpp`, sem tocar `CMakeLists.txt`.
- **Onda C2:** a correção do passo 4, numa ordem única com as DA-3.1c.36, .37 e .41 a .45, e o passo 2d juntos. Os arquivos são disjuntos: a correção fica em `src/mid/persistencia`, `src/mid/include/nl/mid/persistencia` e `tests/unit/mid/persistencia`; o 2d, em `src/foundation/sql` e `tests/unit/foundation/sql`. Os pisos da worktree são do QA e nenhum dos dois os toca.
- **Onda D:** o passo 5, quando a correção do 4, o 2c e o 2d terminarem, porque reabre os `CMakeLists.txt` do 2b e do 4 e usa os códigos do 2c.
- **Onda E:** 6a e 6b juntos, com arquivos disjuntos.
- **Onda F:** 7a (ADR, software-architect) e 7b (o resto dos documentos, technical-writer) juntos, com arquivos disjuntos.
- **Onda G:** o passo 8.

Cada revisor entra logo que o executor dele entrega, dentro do teto de 4 agentes (NF-07). Cada executor confere o vermelho e o verde dos testes dele pelo log do ctest do CI, e nenhum executor dos passos 1 a 5 toca arquivo de piso. FATO: o piso do nativo é mínimo e roda antes do build (`.github/workflows/ci.yml:430-432`), então teste a mais não o reprova; o de funções é conferido depois do ctest (`:524`), e o de slots do banco, no resumo do job `banco`, depois do harness. NÃO MEDIDO: em que ponto o job flatpak confere o piso exato da suíte. Se algum piso parar um job antes dos testes, o executor avisa e o passo 6 ajusta, sozinho.

**Critério de pronto da fatia (L-43, escrito antes dela):**

- `gerarCopia` e `provarRestauracao` funcionam nos 16 pares com a conta de 8 privilégios.
- O arquivo é 0600, numa pasta 0700 em `$XDG_DATA_HOME/notalivre/copias/`, nunca sobrescrito, com `fsync` do arquivo e da pasta, sem o texto claro da fixture cifrada. Os campos cifrados saem iguais byte a byte e decifram com a chave de sempre.
- A geração confere o isolamento da sessão antes de ler. A escrita e a leitura do arquivo são incrementais, provadas pelos cinco testes do teto da DA-3.1c.33. A prova faz as três conferências de 2.2, linha a linha. O banco real fica intacto, e o temporário some no fim e em toda falha; o resto só é apagado pela regra única de 2.1, passo e.
- Toda recusa tem código estável e mensagem fixa, sem caminho, nome ou valor, e nenhum evento de log é novo.
- Os testes de 5.2 e 5.3 foram vistos vermelhos e depois verdes, e os testes de hoje seguem verdes em todos os jobs. Os pisos estão no mesmo diff. Os 17 mutantes aprovados estão todos mortos.
- O Narciso e o qa-engineer deram APROVA no SHA final, e o `Status` está em "Pendente verificação".

**Ordem de serviço de cada executor (L-18):**

- **Arquivos:** os da linha dele, e só eles. Arquivo fora da linha que precise mudar para o build ou um teste passar volta ao CTO antes de ser tocado.
- **Proibido tocar:** `src/foundation/cripto` (só o teste da 5.3 pode ligá-lo); `src/mid/cofre`; `src/foundation/pkcs12`; `src/mid/composicao` e `apps/` (sem fachada nem comando); `src/foundation/sql/opcoes_sessao.cpp`, `conexao.cpp`, `modo_aberto.cpp`, `modo_fixado.cpp`, `executor.cpp`, `executor.h` e `leitura.cpp` (sem mudar a API nem o leitor do executor; o DATETIME vai à INBOX); `src/mid/composicao/registro_cli.cpp`; os pisos fora do passo 6.
- **Comportamento:** a coluna "O que e onde" e as seções 1 e 2. **Teste:** o de 5.2 e 5.3, com o vermelho e o verde gravados. **Pronto:** a coluna "Pronto quando".
- **Proibições:** sem portão novo (L-36); sem SQL concatenado nem SQL vindo de arquivo (NF-34 (c)); sem chave, senha ou segredo em parâmetro de função da cópia; sem log novo; sem valor, caminho ou nome em mensagem; sem travessão nem meia-risca; sem apagar arquivo sem caminho conferido (L-53); sem `flatpak run` fora do Builder (NF-20); sem baixar nada (NF-05); sem mutação fora dos 17 mutantes aprovados.
- **Relatório** em até 6 linhas, com o detalhe num arquivo em `/var/tmp` e o caminho no relatório. A frase-guarda vai verbatim em cada ordem.

---

## 7. Decisões técnicas do CTO (reversíveis até o marco da Fase 0)

- **DA-3.1c.1** Conteúdo: todas as tabelas do catálogo, linha a linha, em ordem de chave; campos cifrados byte a byte; nenhum cofre aberto, nenhuma chave lida ou criada; cabeçalho e rodapés de 1.1.
- **DA-3.1c.2** API sem segredo: `Executor&` do banco real e fábrica de conexão para o temporário, pela mesma política; nenhuma função recebe senha, chave ou segredo.
- **DA-3.1c.3** Formato CBOR determinístico (RFC 8949, 4.2.1), com escritor e leitor próprios (DA-3.1c.26), perfil estrito, versão 1, com o leitor recusando a forma que não é a mais curta (DA-3.1c.22); seções por tabela com rodapé de contagem e SHA-256; rodapé final com o SHA-256 do arquivo; nenhum comprimento além do resto do arquivo; 64 MiB por valor.
- **DA-3.1c.4** Catálogo literal por tabela: SELECT da primeira página e das seguintes, com `LIMIT` no literal (500 no produto), INSERT com parâmetros, ordem de restauração; fim pela página vazia; `COUNT(*)` cruzado; completude conferida na geração, recusando o que a cópia não sabe levar.
- **DA-3.1c.5** Tipos: inteiro com sinal, texto utf8mb4 com `utf8mb4_bin`, bytes, DATE e DATETIME(6) por `CAST`; o resto recusa.
- **DA-3.1c.6** Leitura numa transação, sob a trava do migrador; isolamento conferido antes de ler (DA-3.1c.19), nunca fixado por SQL; a exclusão de quem escreve é da NL-3.1d.
- **DA-3.1c.7** Pasta `$XDG_DATA_HOME/notalivre/copias` 0700 (com `XDG_DATA_HOME` relativo ignorado, DA-3.1c.23), conferida por descritor; arquivo 0600 por `O_TMPFILE` e `linkat`, com a alternativa `O_EXCL` e `RENAME_NOREPLACE`; `fsync` do arquivo e da pasta; nunca sobrescreve; sem `QSaveFile`; nome sem dado pessoal; a fatia nunca apaga cópia.
- **DA-3.1c.8** Banco temporário com nome reservado `notalivre_restauro`, utf8mb4 e `utf8mb4_bin`; nome real diferente antes de qualquer DDL (DA-3.1c.21); trava `nl_restauro`, depois da trava da base; tabela-marca com valor aleatório (DA-3.1c.25); resto pela regra única da DA-3.1c.18; `restaurar` e `descartar` separados, com objeto que só nomeia o reservado.
- **DA-3.1c.9** Estrutura pelas N primeiras migrações embutidas, nunca por SQL do arquivo; `nl_migracao` com `descricao` e `aplicada_em` da cópia.
- **DA-3.1c.10** Prova em três conferências: arquivo (duas passadas e SHA-256 da geração, só em memória, DA-3.1c.20), estrutura (função pura, DA-3.1c.24) e linhas, linha a linha; sem comparação ao vivo com o real no produto nesta fatia.
- **DA-3.1c.11** Sem log; códigos estáveis: `copia.pasta_insegura` (só da pasta), `copia.ausente`, `copia.arquivo_inseguro`, `copia.leitura` (os três da DA-3.1c.35), `copia.gravacao`, `copia.sem_espaco`, `copia.banco_sem_schema`, `copia.isolamento_inadequado`, `copia.migracao_interrompida`, `copia.tabela_fora_do_catalogo`, `copia.coluna_divergente`, `copia.tipo_nao_suportado`, `copia.objeto_nao_suportado`, `copia.contagem_divergente`, `copia.arquivo_corrompido`, `copia.formato_desconhecido`, `copia.formato_mais_novo`, `copia.formato_invalido`, `copia.arquivo_trocado`, `copia.schema_mais_novo`, `copia.catalogo_divergente`, `copia.nome_reservado`, `copia.restauracao_ocupada`, `copia.banco_temporario_ocupado`, `copia.sessao_fora_do_temporario`, `copia.descarte_incompleto` (os dois da DA-3.1c.37), `copia.secoes_divergentes` (DA-3.1c.42), `copia.estrutura_divergente`, `copia.restauracao_divergente`, mais `migracao.trava_ocupada` e `migracao.trava_falhou`, que já existem. O mapa para código de saída da CLI vem com o comando (NL-3.1d, NL-3.6 e NL-3.8).
- **DA-3.1c.12** Toda decisão de segurança em função testável sem servidor; orquestração por interface, com operações falsas no teste de unidade; o banco prova o adaptador.
- **DA-3.1c.13** Sem comando de CLI nem fachada em `src/mid/composicao`: a operação ainda não é função da GUI, e o portão de paridade da NL-3.8 pega a fachada quando ela nascer.
- **DA-3.1c.14** Código em `src/foundation/sql` (formato, catálogo, operações no banco, trava extraída) e em `src/mid/persistencia` (pasta, arquivo, banco temporário, catálogo do produto, orquestração); nenhum dos dois inclui `cripto`.
- **DA-3.1c.15** Conta de 8 privilégios no harness para os slots da cópia.
- **DA-3.1c.16** Ganchos: cifra do InnoDB no temporário (NL-3.6), com `CREATE_OPTIONS` fora da comparação de estrutura e com a cifra padrão do banco na função de criação e na conferência do caso vazio (herança da NL-3.6, seção 10); e numeração na restauração (NL-3.5).
- **DA-3.1c.17** Página de 500 linhas no produto; o tempo real fica medido pelo `copiaGrandeMedida`.
- **DA-3.1c.18** Regra única do resto (achado A-1 do CISO): sem tabela, reaproveita sem DROP; com a marca e só tabelas do catálogo de cópia deste binário ou a `nl_migracao`, apaga e cria de novo; qualquer outro caso recusa e nunca apaga. Acrescentei ao texto do CISO o caso sem tabela, com charset e collation conferidos no `SCHEMATA` e sem DROP nem CREATE, pela recomendação 4 da NL-I.182 (`onda3_nl-i182.md:123`): sem ele, um CREATE DATABASE interrompido antes da marca travaria toda restauração seguinte. O Narciso confirmou o acréscimo em 28/11/2026, 16:46, com a condição de 2.1, passo e: o caso vazio confere no `SCHEMATA` toda opção que a criação define, na mesma função e com as mesmas constantes, com o slot que recusa o banco vazio de outra collation e o residual BAIXO de 2.1. A metade da marca tem o M9; a do catálogo, o M17; os dois aprovados.
- **DA-3.1c.19** Isolamento conferido por SELECT literal, `transaction_isolation` e, se ela falhar no preparo ou na execução, `tx_isolation`; só REPEATABLE READ e SERIALIZABLE passam (achado M-4).
- **DA-3.1c.20** O SHA-256 da geração fica só na memória do processo; geração e restauração na mesma execução; nunca gravado ao lado da cópia (achado M-3 e condição C2).
- **DA-3.1c.21** A guarda do nome usa o `SELECT DATABASE()` da conexão real e compara sem diferenciar maiúsculas de minúsculas (achado B-1).
- **DA-3.1c.22** O leitor recusa CBOR fora da serialização preferida, inteiro e comprimento na forma mais curta, conferindo os bytes de cada item; a ADR-0009 registra (achado B-3).
- **DA-3.1c.23** `XDG_DATA_HOME` vazio ou relativo é ignorado, pela especificação XDG (achado B-4).
- **DA-3.1c.24** A comparação de estrutura é função pura, com teste de unidade e o mutante M16, aprovado (achado B-5).
- **DA-3.1c.25** A trava `nl_restauro` morre com a sessão, e a reconexão é desligada: nesta fatia, a sessão perdida só faz a prova falhar; a marca nasce com valor aleatório de 16 bytes, para a NL-3.1d conferir a posse da trava e reler a marca antes da troca (achado M-2).
- **DA-3.1c.26** CBOR com escritor e leitor próprios do perfil, a opção (a) do executor, no lugar do `QCborStreamWriter` e do `QCborStreamReader` de produção (troca a DA-3.1c.3 nesse ponto). FATO, documentação do Qt 6.12.1, lida em 28/11/2026 (https://doc.qt.io/qt-6/qcborstreamwriter.html e https://doc.qt.io/qt-6/qcborstreamreader.html):
  - o escritor grava o inteiro na forma mais curta ("it is not possible to write overlong integers") e não tem buffer, mas "performs no validation" do canônico;
  - o leitor não diz que recusa forma fora da mais curta e deixa ao chamador o comprimento ("does not validate that the length is a sensible value");
  - o `currentOffset()` é a contagem de bytes decodificados "only if the source data is a QByteArray or it is a QIODevice that was positioned at its beginning when decoding started" (frase inteira, conferida em 28/11/2026). Ele serve, então, também lendo de um arquivo aberto no começo.

  A opção (c) é viável, mas não reduz o nosso código. Ela troca só o decodificador pelo do Qt e ainda pede as nossas conferências: o perfil, a forma mais curta pelo deslocamento de cada item, o comprimento antes de alocar e o SHA-256 de cada seção. Esse SHA-256 é sobre os bytes exatos da seção, que o leitor do Qt não entrega e que teríamos de reler pelos deslocamentos. O leitor de produção passaria a ser o do Qt do runtime Flatpak (INFERÊNCIA: o 6.11 do `org.kde.Sdk//6.11`, NF-05), que não é o 6.12 do CI. A (b) põe a forma de produção nesse mesmo Qt do runtime: um escritor do Qt que mudasse faria o nosso leitor recusar toda cópia. A (a) deixa a forma mais curta, o limite antes de alocar e o SHA-256 exato de cada seção num lugar só, no nosso código, sobre um perfil de seis tipos maiores. O QtCore entra só nos testes, como oráculo independente: em `qtDecodificaAMesmaCopia`, o `QCborValue` decodifica o arquivo do nosso escritor e acha os mesmos valores; em `codificacaoIgualADoQt`, os bytes do nosso escritor são iguais aos do `QCborStreamWriter` no perfil. O teste roda no Qt 6.12 dos jobs nativos e no Qt do build Flatpak (INFERÊNCIA: 6.11, até o teste medir). O leitor próprio segue com o fuzz do TST-T3 (seção 10, item h) e os mutantes M5 a M7.
- **DA-3.1c.27** A lista de colunas fica no começo de cada seção, como o passo 2 fez, e não no cabeçalho (troca a seção 1.1). Cada seção se descreve sozinha, e o escritor incremental conhece as colunas ao abrir a tabela. A restauração confere as colunas de cada seção contra a entrada do catálogo antes de inserir a primeira linha dela. O cabeçalho continua com a versão e os checksums do schema, que são o que se confere antes de criar o temporário.
- **DA-3.1c.28** Códigos do formato:
  - `copia.arquivo_corrompido` fica só para falha de integridade: SHA-256 do arquivo, ou SHA-256 ou contagem do rodapé de uma seção.
  - `copia.formato_invalido` cobre toda falha de estrutura ou de perfil depois que o SHA-256 confere: comprimento ou quantidade além do resto do corpo, teto de 64 MiB, UTF-8 inválido, tipo errado e data ou instante fora da forma. Isso corrige a divergência entre `lista()` e `sequencia()`, que passam as duas a `formato_invalido`.
  - `copia.formato_desconhecido` é marca errada ou versão abaixo de 1.
  - O código novo `copia.formato_mais_novo` é versão de formato acima da do app, como o `copia.schema_mais_novo` do schema (regra da A3). Com ele, a NL-3.1d pode dizer ao usuário que atualize o app.
  - Tabela sem chave primária fica em `copia.objeto_nao_suportado`, como o passo 2 fez.
  - O M7 passa a morrer pela asserção de `formato_invalido`.
  - **Invariante do envelope, para o `copia.formato_mais_novo` ser alcançável:** toda versão futura do formato mantém o corpo como lista CBOR de tamanho definido que começa pela marca e pela versão, e mantém o rodapé de 32 bytes com o SHA-256 do corpo. O leitor confere a marca e a versão antes da quantidade de itens do corpo, que pode mudar numa versão futura. Sem isso, uma cópia de versão mais nova cairia em `arquivo_corrompido` ou `formato_invalido`. A ADR-0009 registra a invariante (passo 7), e o 2b muda a ordem em `lerCorpo` e ganha a linha de teste com um corpo de 5 itens e versão 2.
- **DA-3.1c.29** `itemForaDoPerfilRecusado` tem 7 linhas: as 5 do plano, mais item simples fora do nulo e mapa (tipo maior 5), que o perfil também não admite. Aceito como o passo 2 fez.
- **DA-3.1c.30** O MEDIUMINT entra na lista fechada. "TINYINT a BIGINT" quer dizer os cinco inteiros com sinal, e o leitor do executor já converte o MEDIUMINT (`MYSQL_TYPE_INT24`, `src/foundation/sql/leitura.cpp:22-26`). Muda uma linha (`copia_catalogo.cpp:126`), que ganha linha de teste; a coluna MEDIUMINT entra na fixture de todos os tipos do passo 5.
- **DA-3.1c.31** `padrao` como `std::optional<QByteArray>`, para distinguir a coluna sem padrão (`COLUMN_DEFAULT` nulo) do padrão de texto vazio. Aceito como o passo 2 fez.
- **DA-3.1c.32** Os dois SELECT literais do isolamento moram no passo 2, em `copia_isolamento.cpp`, ao lado da decisão pura; o passo 5 só os executa. Aceito como o passo 2 fez.
- **DA-3.1c.33** Escrita e leitura incrementais, feitas agora nos passos 2b e 3b, antes do passo 4. O passo 2 entregou `escreverCopia` e `lerCopia` sobre o arquivo inteiro na memória, com o `CopiaBanco` carregando todas as linhas (FATO, `src/foundation/sql/copia_escrita.cpp:199-223`). O passo 3 grava o conteúdo inteiro de uma vez (`gravarCopiaNova`, com `std::span<const std::byte>`, em `src/mid/include/nl/mid/persistencia/arquivo_copia.h`). Os dois vão contra a seção 1.5. Fazer o incremental no passo 4 poria o teto de memória na camada errada, porque o passo 4 só orquestra.
  - **Escritor:** `EscritorCopia` sobre `QIODevice`, com `iniciar` (cabeçalho e quantidade de seções), `abrirSecao` (nome, colunas e quantidade de linhas, do `COUNT(*)`), `escreverLinha`, `fecharSecao` e `terminar`. O `fecharSecao` grava o rodapé, e linha a mais ou a menos é `copia.contagem_divergente`. O `terminar` grava o rodapé final e devolve o tamanho e o SHA-256 do arquivo, que fica na memória (C2). Cada item vai ao dispositivo na hora, e os SHA-256 do corpo e da seção são calculados por partes.
  - **Leitor:** `conferirArquivoCopia(QIODevice&)` faz a passada do SHA-256 por blocos de 64 KiB e devolve um `ArquivoConferido`, tipo que só ela constrói, com o SHA-256 do arquivo inteiro. O `LeitorCopia` só abre a partir de um `ArquivoConferido`, então o hash vem antes do parse por construção, e não pela disciplina do chamador. O M5 e o M6 seguem morrendo em `tst_copia_formato`. O leitor oferece `cabecalho`, `proximaSecao`, `proximaLinha` e o fechamento. O fechamento confere o rodapé da seção e, no fim, recalcula o SHA-256 do corpo contra o rodapé e devolve o SHA-256 do arquivo inteiro, que a orquestração compara com o valor da memória em toda passada (2.2, item 1; `copia.arquivo_trocado`). Ele lê com um bloco de 64 KiB e um valor por vez.
  - **Arquivo, no Mid:** o `ArquivoCopiaNovo` e o `abrirCopiaParaLeitura` do passo 3b.
  - **Restauração:** três passadas incrementais (2.2).
  - **Teto:** uma página, mais um bloco de 64 KiB e um valor de até 64 MiB. O `LIMIT` literal de cada entrada faz a página caber em 32 MiB pelo maior tamanho de linha que o schema admite, com `LIMIT 1` se uma linha passar disso. Hoje só existe a `nl_migracao`, de linhas pequenas.
  - **Prova do teto:** é a ordem de entrega, não a memória do processo. A memória residente varia com o alocador e, no job asan, com a quarentena do ASan, então uma medida dela não serve de portão. Os cinco testes:
    - `escritorEntregaCadaLinhaAoDispositivo`: depois de cada `escreverLinha`, o dispositivo recebeu os bytes daquela linha, nem mais nem menos;
    - `leitorNaoAdiantaMaisQueUmBloco`: depois de cada `proximaLinha`, a posição do dispositivo não passa de um bloco além do fim da linha devolvida;
    - `arquivoRecebeCadaParteNaHora`: o tamanho no disco acompanha cada parte;
    - `geracaoEntregaCadaPaginaAntesDaSeguinte` e `restauracaoInserePorPaginaSemGuardarAsAnteriores`, com operações falsas.

    O `copiaGrandeMedida` imprime também o pico de memória residente (`getrusage`), só como medida, sem limite (L-43).
- **DA-3.1c.34** Guarda única do fim do corpo. No 2b, a recusa do comprimento além do corpo ficou em dois lugares de `src/foundation/sql/copia_leitura.cpp`: em `sequencia()` e em `lerBytes()`. Por isso o M7 sobreviveria. Escolho a opção (c), mudar o código: a guarda fica só em `lerBytes()`, por onde passa toda leitura do corpo (o argumento do cabeçalho de cada item, o byte solto e os bytes de texto e de bytes). `sequencia()` perde a conferência repetida e mantém a do tipo e a do teto de 64 MiB.
  - **Defesa em profundidade:** pede camadas independentes, e elas continuam: o SHA-256 antes do parse, o teto por valor, o limite de quantidade das listas e a guarda do fim do corpo. Duas cópias da mesma conferência, em funções vizinhas do mesmo arquivo, não são duas camadas; deixam um mutante vivo e um lugar a mais para divergir na manutenção.
  - **A opção (a) cai** porque mutante vivo reprova a fatia (seção 2 do plano do projeto, convenções).
  - **A (b) cai** porque tiraria a guarda do ponto que protege todos os chamadores e a deixaria só em um.
  - **O `lerBytes()` não aloca antes de ler:** junta os bytes por blocos de 64 KiB, então a memória só cresce com o que existe no arquivo.
  - **O M7 passa a mirar a guarda do `lerBytes()`.** Ele morre na linha do comprimento que passa do arquivo inteiro, porque com o mutante a leitura chega ao fim do arquivo e sai `arquivo_corrompido`, e o slot exige `formato_invalido`.
- **DA-3.1c.35** Códigos da abertura de leitura da cópia, que o passo 3b mandou todos para `copia.pasta_insegura`.
  - **`copia.ausente`:** o `openat` falha com ENOENT. A NL-3.1d usa este código na conferência de existência antes da troca (B-2) e no "Voltar à cópia". Assim ela diz ao usuário que a cópia não está mais na pasta e que nada foi trocado, em vez de falar de pasta insegura.
  - **`copia.arquivo_inseguro`:** o `openat` falha com ELOOP, porque o `O_NOFOLLOW` recusa link simbólico no nome (open(2), seção 0.3), ou o arquivo não é regular, ou é de outro dono.
  - **`copia.leitura`:** qualquer outra falha de abertura, como EACCES, EIO, EMFILE ou o `QFile` que não abre o descritor. É o par do `copia.gravacao`.
  - **`copia.pasta_insegura`:** fica só para a pasta.
  - **`O_NONBLOCK` na abertura de leitura.** FATO, fifo(7) (https://man7.org/linux/man-pages/man7/fifo.7.html): "Normally, opening the FIFO blocks until the other end is opened also", e em modo não bloqueante "opening for read-only succeeds even if no one has opened on the write side yet". Sem a opção, uma FIFO com o nome da cópia travaria o app na abertura, antes da conferência de tipo. Em arquivo regular, a opção não muda a leitura.
  - **Testes:** `aberturaDeLeituraRecusaArquivoNaoRegular` (linhas: diretório; FIFO, que tem de voltar sem travar, sob o teto de tempo do CTest) e `aberturaDeLeituraDeCopiaAusente`. O slot do link simbólico passa a exigir `copia.arquivo_inseguro`. Arquivo de outro dono não se testa sem root, como na pasta, e fica declarado.
  - **Não vai ao líder.** O texto que o usuário verá é da NL-3.1d, com o ux-writer.
- **DA-3.1c.36** Interfaces por frente, no lugar da `OperacoesCopia` de 18 métodos que o passo 4 entregou. O CONTRACT pede, no princípio da segregação de interfaces, "Split fat interfaces into role-specific ones" e "Each interface SHOULD have ≤ 5 methods". Aqui a divisão também é privilégio mínimo pelo tipo: a geração nunca recebe a interface que faz DDL, e a conferência nunca recebe a que escreve no temporário. Isso torna a regra da seção 2.4, de que a geração não escreve no banco real, uma propriedade do compilador, e não só da revisão. As seis interfaces:
  - `FonteDeTempo`: `agora`, `aleatorio64` e `aleatorio16`;
  - `ConexaoDoBancoReal`: `bancoDaConexaoReal`, `identidadeDoServidor`, `lerIsolamento`, `travar` e `destravar`;
  - `LeituraDaOrigem`: `leituraConsistente`, `descreverOrigem`, `lerMigracoesOrigem`, `contarLinhas` e `lerPaginaOrigem`;
  - `ConsultaDoTemporario`: `lerTemporario` e `abrirSessaoDeLeitura`, que devolve uma `SessaoDeLeitura` com `bancoDaSessao` e `lerPagina`;
  - `DdlDoTemporario`: `executarDdl` e `abrirSessaoDeEscrita`, que devolve uma `SessaoDeEscrita` com `bancoDaSessao`, `criarMarca`, `migrarAsPrimeiras`, `inserirPagina` e `atualizarMigracao`;
  - `ArquivosDaCopia`: `abrirArquivoNovo` e `abrirArquivoParaLeitura`.

  Cada função recebe só o que usa, por um objeto de parâmetros com referências:
  - `OperacoesDaGeracao`: tempo, conexão real, leitura da origem e arquivos, sem DDL;
  - `OperacoesDaRestauracao`: tempo, conexão real, consulta e DDL do temporário, e arquivos;
  - `OperacoesDaConferencia`: leitura da origem, consulta do temporário e arquivos, sem DDL nem escrita.

  O `BancoDeTrabalho` guarda só o que o descarte usa (DDL do temporário, consulta do temporário e conexão real, para soltar a `nl_restauro`); pela DA-3.1c.41, ele só existe dentro do escopo `comBancoDeTrabalho`. O adaptador do passo 5 pode ser uma classe só que implementa as seis interfaces. A falsa do teste implementa as seis; a DA-3.1c.45 soma 9 slots aos 13.
- **DA-3.1c.37** Códigos próprios para os dois casos que o passo 4 reaproveitava. A segunda conexão fora do banco reservado (passo f de 2.1, e a sessão de leitura da conferência) passa a sair com `copia.sessao_fora_do_temporario`, e não com `copia.nome_reservado`, que fica só para o banco real com o nome reservado. O descarte que não some do `SCHEMATA` passa a sair com `copia.descarte_incompleto`, e não com `copia.banco_temporario_ocupado`, que fica só para o resto alheio do passo e. Cada código diz uma causa só, e a NL-3.1d pode dizer ao usuário o que houve sem confundir os casos. O M15 passa a morrer pela asserção de `copia.sessao_fora_do_temporario`.
- **DA-3.1c.38** A guarda do nome (passo a de 2.1) vem antes das travas, como o executor fez. A leitura do `SELECT DATABASE()` não muda o estado do servidor, e assim uma configuração errada não chega a tomar trava nenhuma. O texto do passo c foi corrigido para dizer que a conferência do arquivo vem antes de todo comando que mude o estado do servidor, além das travas.
- **DA-3.1c.39** Os pontos 5, 6, 8 e 9 do relatório do executor (`/var/tmp/builds/claude-1000/nl3-1c-passo4.md`, seção "Desvios e pontos para o main"), aceitos como estão:
  - **Ponto 5, a causa primária prevalece.** A falha da limpeza depois de uma falha primária devolve o erro primário. O resto que sobrar tem a tabela-marca e é apagado pela regra única na restauração seguinte, e a trava sai com a sessão.
  - **Ponto 6, publicação depois do destravar.** O arquivo só ganha nome depois da transação de leitura e da trava solta. A leitura já terminou, então soltar a trava antes de publicar não muda o que a cópia contém. Se o fsync da pasta falhar depois de publicar, o arquivo fica, sem referência na memória, pela regra de não apagar cópia; a NL-3.1d o recolhe pela data (herança, seção 10).
  - **Ponto 8, reabrir o arquivo a cada passada.** Cada passada reabre o arquivo, confere o SHA-256 contra a memória antes do parse e de novo ao fechar. São cinco leituras inteiras e uma parcial, no lugar das três da DA-3.1c.33. Aceito o custo pela garantia de que nenhuma passada interpreta byte não conferido; o `copiaGrandeMedida` mede o tempo, e a NL-3.1d decide se otimiza.
  - **Ponto 9, schema vazio.** Com o schema do binário vazio, a restauração recusa cópia com N de 1 em diante (`copia.schema_mais_novo`), e a geração recusa banco sem schema (`copia.banco_sem_schema`). É o que a seção 1.4 pede até a primeira migração do produto, a partir da NL-3.3.
  - **Ponto 3, o `NomeDaCopia` na interface.** Aceito também.
- **DA-3.1c.40** O `fechar` do `LeitorCopia` devolve o SHA-256 de todos os bytes lidos de fato na passada, o corpo que o parse consumiu e os 32 bytes do rodapé lidos pelo mesmo caminho, e confere o SHA-256 do corpo contra esse rodapé (MÉDIO-1 da revisão de segurança). Hoje ele devolve o SHA-256 da conferência de abertura (`src/foundation/sql/copia_leitura.cpp`, perto de `:546-561`). Isso deixa passar o arquivo reescrito, com rodapé recalculado, entre a conferência e o parse, e contraria a DA-3.1c.33. Vira o passo 2d, na Foundation, em paralelo com a correção do passo 4, porque os arquivos são disjuntos e a correção do 4 fica toda no Mid. O teste é da Foundation: um dispositivo que troca os bytes do corpo depois do segundo `seek(0)`, com rodapé recalculado, e o `fechar` tem de devolver um SHA-256 diferente do da conferência. A comparação com a memória, que já existe na orquestração (`fecharComIdentidade`), passa então a cobrir o conteúdo consumido. FATO: a passada parcial do cabeçalho na restauração não chama `fechar` (`src/mid/persistencia/copia_seguranca.cpp`, perto de `:382`, só lê o cabeçalho e confere o schema). As duas passadas inteiras chamam (perto de `:449` e `:681`). Por isso a mudança do 2d não cria `arquivo_trocado` falso.
- **DA-3.1c.41** O descarte vira escopo explícito, não destrutor (MÉDIO-4).
  - Um DROP no destrutor faria entrada e saída no servidor dentro de um `noexcept`, com o erro engolido, porque a regra não deixa log, e dependeria de a conexão ainda estar viva no fim do escopo. Um descarte que falha ficaria invisível.
  - A API pública passa a ser `comBancoDeTrabalho(operações, catálogo, cópia, corpo)`: restaura, roda o corpo e descarta em todo caminho, devolvendo o erro do corpo primeiro e o do descarte depois (como o ponto 5 da DA-3.1c.39).
  - `restaurar` e `descartar` saem da interface pública, e o `BancoDeTrabalho` só existe dentro do escopo. `provarRestauracao` é o escopo com o corpo `conferir`.
  - A NL-3.1d põe no corpo a migração, a conferência ao vivo e a troca; o descarte do banco vazio depois da troca continua no escopo.
  - O destrutor do `BancoDeTrabalho` não faz entrada e saída. O resto que sobrar numa queda do processo cai pela regra única na restauração seguinte.
- **DA-3.1c.42** As seções do arquivo têm de ser exatamente as entradas do catálogo, na ordem do catálogo (MÉDIO-2). A seção da posição i tem de ser a entrada i: seção a mais, repetida ou fora de ordem é recusada na própria seção, antes de qualquer linha dela entrar. Seção que falta no fim é recusada quando o arquivo acaba antes do catálogo, com o temporário descartado. O `LeitorCopia` não expõe a quantidade de seções antes da primeira (`src/foundation/sql/include/nl/foundation/sql/copia_formato.h`, `secoesRestantes_` é privado), e o temporário é descartável, então não peço API nova à Foundation para isso. O código é novo, `copia.secoes_divergentes`, na restauração e na conferência, porque um código diz uma causa só (DA-3.1c.37). O `copia.catalogo_divergente` fica para o checksum das migrações, e o `copia.tabela_fora_do_catalogo` fica só para a conferência de completude da geração; na restauração, o nome desconhecido passa a ser `copia.secoes_divergentes`.
- **DA-3.1c.43** `prepararTemporario` e `apagarTemporarioConferido` saem do cabeçalho público (MÉDIO-3). O `banco_temporario.h` sai de `src/mid/include/nl/mid/persistencia/` e vai para `src/mid/persistencia/banco_temporario.h`, ao lado do `.cpp`, e `restaurar` e `descartar` vão para um cabeçalho privado novo, `src/mid/persistencia/restauracao.h`. É o molde dos cabeçalhos privados do Mid que já passam no portão de camadas: `src/mid/composicao/leitores_comuns.h`, incluído com aspas pelo `.cpp` vizinho. O teste os alcança por `target_include_directories(tst_prova_restauracao PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)`, como `tests/unit/mid/composicao/CMakeLists.txt:108`. Só o caminho da restauração chega a elas, e a guarda do nome (passo a de 2.1) segue só em `restaurar`, sem cópia: uma guarda repetida não é camada nova (DA-3.1c.34).
- **DA-3.1c.44** BAIXO-1 e BAIXO-2 entram.
  - No reaproveitamento do banco vazio, o temporário só passa a ser nosso depois que a tabela-marca é criada. Uma marca que falha não deixa DROP.
  - O 16 do `BINARY(16)` da marca vem de uma macro, juntada ao DDL e usada no `static_assert` e na conferência do valor aleatório.
  - O residual BAIXO de que a decisão do resto e o DROP não são uma operação atômica entra na seção 4.1 e no aceite do passo 7.
  - As três notas da revisão de segurança para o passo 5 entram na ordem dele: mensagem do servidor nunca vai ao `Erro`; `SELECT DATABASE()` nulo recusa; a sessão do temporário conecta no reservado e confere antes de escrever.
- **DA-3.1c.45** Testes da correção do passo 4.
  - **Nove slots novos** (5.2), que cobrem:
    - o escopo do descarte e a chamada de `provarRestauracao` (BAIXO-3 b);
    - as seções contra o catálogo;
    - a limpeza que falha, com o erro primário de volta e a trava solta (BAIXO-3 a e M-1 do QA);
    - os literais exatos do CREATE e do DROP, com a falsa recusando DDL desconhecido (BAIXO-3 c e B-5);
    - a identidade antes do parse com cabeçalho ruim (BAIXO-3 d);
    - a sessão de leitura fora do temporário na conferência e as mensagens sem caminho, nome ou valor (BAIXO-3 e);
    - linha a mais ou a menos na conferência (M-2);
    - a marca que falha no reaproveitamento (BAIXO-1).
  - **Mais:**
    - `arquivoTrocadoRecusadoAntesDoServidor` passa a `arquivoTrocadoRecusadoAntesDoTemporario`, porque o diário tem o banco da conexão e as travas antes dele (B-3);
    - todo `QVERIFY` de resultado vira `QVERIFY2` com o código do erro (M-3 e B-6), inclusive o que hoje descarta o código da geração;
    - a sequência exata dos nomes de tabela no lugar da contagem (B-1);
    - o controle positivo antes da recusa (B-2) e a asserção de ordem onde o comentário diz "antes" (B-4).
  - **Três estados, nesta ordem, que o main commita e empurra um por vez:**
    - **G1:** o G revisado, como está na worktree.
    - **R2:** a refatoração das interfaces (DA-3.1c.36), os cabeçalhos privados (DA-3.1c.43), a API nova (`comBancoDeTrabalho`) declarada com esboço que devolve `copia.nao_implementado`, e as asserções e os slots novos. Os 13 slots de antes ficam verdes; os novos saem vermelhos por asserção, nunca por erro de compilação. O main empurra o R2 sozinho, para o CI mostrar o vermelho.
    - **G2:** o código das DA-3.1c.37 e .41 a .44.
  - **Slots que nascem verdes no R2,** porque o G já tem o comportamento, e como cada um é visto vermelho:
    - `limpezaQueFalhaDevolveOErroPrimario`: pelo M10, já aprovado, desde que o slot exija a tentativa de DROP no diário;
    - `arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade`: pelo M12, já aprovado, porque sem a conferência da memória o leitor chega ao cabeçalho ruim e sai `formato_invalido`;
    - `literaisDoTemporarioSaoOsDaConferencia`, `mensagensSemCaminhoNomeOuValor` e `conferenciaComLinhaAMaisOuAMenosReprova`: por uma sabotagem por slot, num push só numa branch descartável com PR, nunca mergeada, como a prova vermelha da NL-3.1v.
      - Para o primeiro, trocar a collation do literal do CREATE.
      - Para o segundo, pôr o nome da tabela numa mensagem.
      - Para o terceiro, tirar a conferência da contagem na conferência.
      - O executor do passo 6 faz o push, e o main lê o vermelho de cada slot no log.

    Isso segue a regra de um teste de sabotagem por teste novo em fatia de segurança. Dispensar alguma dessas provas não é decisão minha: vai ao main com o Narciso.

---

## 8. Perguntas ao líder: todas respondidas

As duas foram ao líder depois do parecer do Narciso (passo 0). Fica o registro, com o texto do plano corrigido onde o parecer apontou exagero (achado M-5).

**P1. Proteção da cópia contra alteração.** Texto do plano, corrigido pelo M-5:

> A cópia do banco feita antes de cada migração não tem chave própria, como o senhor decidiu em 04/11. Ela prova que não estragou por acidente e, durante a migração, que é a mesma que acabou de ser feita. Nos campos pessoais, a cifra de cada campo acusa valor alterado e valor trocado entre linhas ou colunas, mas não acusa linha removida nem a volta de um campo ao valor antigo da mesma linha. Sem chave, a cópia também não prova que ninguém com acesso à sua pasta, ou a um backup dela, a trocou por outra mais antiga fora da migração, ou mudou uma data ou um número, que ficam legíveis. Quem consegue isso na pasta já consegue mexer direto no banco.

1. **Sem chave, com o risco registrado (Recomendado).** Fica como está, e o Narciso registra o aceite do risco em `AUDITORIAS.md`, com as condições C1 a C3 (4.2).
2. **Selo com o segredo deste computador.** Uma chave tirada do segredo que o app guarda no computador (o arquivo S da NL-3.3) sela cada cópia. Protege a cópia levada sozinha para pendrive ou nuvem, enquanto este computador existir; não protege quando o segredo vai junto, como num backup da pasta do usuário inteira. Com o disco perdido, a cópia levada a outro computador não confere e só volta com aviso. Entraria na NL-3.3, com versão nova do formato, antes do primeiro dado real.
3. **Senha própria da cópia.** Cobre também a leitura de números e datas. Mais uma senha a guardar, pedida a cada migração; esquecida, a cópia não abre. Era uma das opções da pergunta "Antes", de 04/11, em que o senhor escolheu a recomendada.

Por que a 1: quem altera a cópia na pasta, ou num backup dela, já tem o acesso que altera o banco, ou leva o segredo junto. A 2 só protegeria a cópia levada sozinha para fora, sem o segredo, caso que ainda não existe. A 3 muda a decisão de 04/11 e põe uma senha que, esquecida, perde a cópia justo quando ela é necessária.

**Correção do registro (M-5).** A primeira versão deste plano (commit `2fd3526`) dizia que a cifra de cada campo "acusa qualquer troca", que "a cópia não sai da pasta do app nesta fatia nem na NL-3.1d" e, na opção 2, que o selo protegeria a cópia levada para fora, sem ressalva. Os três exageravam: a tag GCM não pega linha removida nem a volta ao valor antigo da mesma linha; a cópia sai da pasta pelo backup do home (4.1); e o selo não protege quando o arquivo S vai junto.

**Resposta do líder, 28/11/2026, por AskUserQuestion, verbatim:** "Sem chave, risco registrado (Recomendado)". O aceite vale com as condições C1 a C3 do parecer do Narciso de 28/11/2026, 16:01 (4.2).

**P2. Mutação desta fatia (NF-12).** A pergunta foi quantos mutantes de segurança a fatia roda. **Resposta do líder, 28/11/2026, por AskUserQuestion, verbatim:** "Os 15 mutantes (Recomendado)": os 14 da primeira versão deste plano e o M15 do parecer do Narciso, `SEM_CONFERENCIA_DO_BANCO_DA_SESSAO` (4.4).

**M16 e M17 (achados B-5 e A-1).** O parecer pediu que a comparação de estrutura (2.2, item 2) vire função pura, com teste de unidade e mutante: é o M16. A regra do resto (A-1) tem duas metades: a da marca segue no M9; a do catálogo ganhou teste e o mutante M17. Os dois ficavam fora dos 15 aprovados, e o main levou o pedido de aval ao líder.

**Resposta do líder, 28/11/2026, por AskUserQuestion, verbatim:** "Incluir os 2, total de 17 (Recomendado)". A fatia roda os 17 mutantes da seção 4.4.

**Não sobra pergunta ao líder nesta fatia.**

---

## 9. O que não consegui medir

- Se o servidor MySQL 8.4 recusa SET em comando preparado: li só a lista do manual, e a fatia não depende disso.
- `LIMIT ?` no MariaDB: não achei página oficial, e a fatia não o usa.
- O que o leitor do executor devolve para DATETIME: INFERÊNCIA pela leitura do código.
- CREATE e DROP DATABASE pelo `mysql_stmt_prepare` do conector: a NL-I.182 mediu `PREPARE` de SQL. O primeiro run dos 16 pares mede.
- `O_TMPFILE` nos runners e no `flatpak-builder`: os testes de unidade medem.
- O tempo da cópia e da prova: o `copiaGrandeMedida` imprime, sem limite fixado.
- O servidor configurado em READ COMMITTED: a geração agora recusa (1.5), então esse usuário não migra até o nível mudar. Quantos servidores reais estão assim: NÃO MEDIDO. O assistente da NL-3.6 lê o nível e avisa (seção 10, item c).
- DROP DATABASE interrompido no MySQL 8.0 e 8.4.
- O efeito de `--delete-data` além da frase da documentação.
- Se a conta de 8 privilégios enxerga evento no MySQL e gatilho, rotina e evento no MariaDB: li só as páginas do MySQL 8.4 sobre gatilho e rotina (1.4).
- Se o ambiente do harness define `CTEST_PARALLEL_LEVEL`: o `RESOURCE_LOCK` dos slots novos cobre os dois casos.
- Se o líder viu exatamente o texto do pacote v4: INFERÊNCIA forte, pelo v5 (`:270` e `:463`).
- Se o `QCborStreamWriter` do Qt 6.11 do runtime grava, no perfil, os mesmos bytes que o do Qt 6.12: o `codificacaoIgualADoQt` mede, porque roda nos jobs nativos e no build Flatpak.
- O tempo das passadas da restauração num arquivo grande, com as cinco leituras inteiras e a parcial da DA-3.1c.39: o `copiaGrandeMedida` imprime.
- Que o build Flatpak usa o Qt 6.11 do `org.kde.Sdk//6.11`: INFERÊNCIA pela NF-05, até o `codificacaoIgualADoQt` rodar lá.
- Qual nome de variável de isolamento cada versão do MariaDB da matriz responde (M-4): os 16 pares medem.
- Os padrões do log binário (M-6): vieram do parecer do CISO; não reli a fonte.
- Se o `QCborStreamReader` expõe o tamanho codificado de cada item, para conferir a forma mais curta (B-3): o executor do passo 2 mede e escolhe a técnica, e a ADR-0009 a registra.

---

## 10. Fora desta fatia, e o que vai à INBOX

Itens que o líder leu nas perguntas de 04/11 ou que esta fatia cria. Cada um precisa de linha no `TODO.md` (passo 7), com o destino proposto:

- (a) **Botão "Salvar cópia em outro lugar"**, pelo portal de arquivos, com o aviso do A1 longe da cópia, e o comando de CLI equivalente (paridade). Fonte: texto da pergunta `Antes`, sem registro no repositório (0.1, medição 5). Destino: NL-3.1d ou fatia própria. Reabre o aceite da P1 (condição C3).
- (b) **"Voltar à cópia"**: botão e passo a passo para iniciante, com os efeitos (senha da época, série nova, notas pelo ADN, headless revogado) e a CLI equivalente. Fonte: texto da pergunta `Descarte`. Destino: NL-3.1d ou fatia própria. Reabre o aceite da P1 (condição C3).
- (c) **NL-3.6:** o script concede exatamente os 8 privilégios, provados pela conta do passo 1; cria o banco real com utf8mb4 e `utf8mb4_bin`; nunca usa o nome reservado `notalivre_restauro`; a cifra do InnoDB cobre também o temporário; e o assistente lê o nível de isolamento do servidor e avisa se não for REPEATABLE READ ou SERIALIZABLE, como já faz com o `innodb_flush_log_at_trx_commit` (plano `:703`).
- (d) **Leitor do executor:** não converte DATETIME, TIMESTAMP nem UNSIGNED (`src/foundation/sql/leitura.cpp:22-47` e `:83`). O CTO decide se o leitor ganha esses tipos; até lá, o schema fica na lista fechada de DA-3.1c.5.
- (e) **Onde mora o schema do produto** (migrações e entradas de cópia), antes da primeira tabela de domínio da NL-3.3: software-architect.
- (f) **LGPD:** o tomador apagado continua na cópia até ela vencer (REDAÇÃO DO CISO, A2.4), e o cofre removido pela NF-28 também, por até 48 h mais 30 dias depois da remoção: Cláudio (CLO), com a NL-3.1d, que confere a coerência com o prazo da NF-28.
- (g) **Aviso de cópia antiga** ao trocar a senha, recuperar o cofre, trocar o A1 ou revogar o headless (REDAÇÃO DO CISO, A2.1): NL-3.3 e NL-3.9, com a NL-3.1d.
- (h) **Fuzz do leitor da cópia:** entra no TST-T3.
- (i) **Exclusão de quem escreve durante a migração**, com a emissão recusada com o código 10: NL-3.1d, com a NL-3.5 e a NL-3.7.
- (j) **Tempo da cópia e da prova com fixture realista** antes do primeiro dado real (a pergunta `Migração` avisou que "a abertura demora mais naquela versão"): NL-3.1d.
- (k) **Gêmeo do B-4:** o precedente de `src/mid/composicao/emissao_cli.cpp:247-248` só confere o `XDG_STATE_HOME` vazio e aceita caminho relativo, que a especificação XDG manda ignorar: triagem do CTO (L-17).
- (l) **Log binário do servidor (M-6):** cada prova regrava o banco inteiro no log binário, quando ele está ligado (pelo parecer do CISO, ligado por padrão no MySQL 8.4, em formato ROW, por 30 dias, e desligado no MariaDB). Para a NL-3.6: o script e a orientação do servidor, porque a conta do produto não desliga o log da sessão. Para o CLO: dado cifrado e metadado em claro no log do servidor por até 30 dias.
- (m) **Marco da Fase 0:** o registro da primeira instalação com dado real em `docs/auditoria/deploys/` reabre o aceite da P1 (condição C3), junto com o congelamento do formato (1.3).

**Herança da NL-3.1d (lista para a INBOX do passo 7).** O plano da NL-3.1d começa por estes itens, todos do parecer do Narciso de 28/11/2026:

- **C1:** conferência de 100% ao vivo entre o temporário e o banco real, com quem escreve excluído, antes de migrar; se ela for cortada, o aceite da P1 cai.
- **C2 e M-3:** o SHA-256 da geração só na memória do processo, com geração, prova, migração e troca na mesma execução; nunca gravado ao lado da cópia como prova.
- **M-2:** antes de cada fase e da troca, conferir `SELECT IS_USED_LOCK(?) = CONNECTION_ID()`, com o nome `nl_restauro` como parâmetro, e reler o valor aleatório da tabela-marca antes da troca.
- **M-4:** a mesma conferência do isolamento (DA-3.1c.19) na leitura da conferência ao vivo.
- **A-1:** a regra única do resto (DA-3.1c.18) vale também para o banco de trabalho da migração, com a mesma ordem das travas: a da base por fora, a `nl_restauro` por dentro.
- **B-2:** logo antes da troca, o arquivo da cópia existe e tem o SHA-256 da memória; sem isso, a troca não roda, com `copia.ausente` ou `copia.arquivo_trocado` (DA-3.1c.35).
- **Exclusão de quem escreve** durante a migração, com a emissão recusada com o código 10 (item i).
- **Escopo da trava da base entre as fases (DA-3.1c.39):** a geração e a restauração tomam e soltam a trava da base cada uma. A migração precisa dela sem intervalo, da cópia à troca. A NL-3.1d escolhe entre duas saídas: trava reentrante na mesma sessão, com a reentrância medida nas duas famílias (NÃO MEDIDO aqui), ou uma ficha de trava tomada pelo chamador e passada às funções.
- **Arquivo publicado sem referência (DA-3.1c.39):** quando o fsync da pasta falha depois de publicar, o arquivo fica na pasta; a limpeza da NL-3.1d o recolhe pela data, como as cópias vencidas.

**Herança da NL-3.6 (lista para a INBOX do passo 7).** Além dos itens (c) e (l):

- **Cifra padrão do banco temporário:** a função de criação do `notalivre_restauro` ganha a cifra padrão do banco (no MySQL 8, a opção `DEFAULT ENCRYPTION` e a coluna `DEFAULT_ENCRYPTION` do `SCHEMATA`; no MariaDB, o caminho da configuração do servidor, a medir na NL-3.6). A conferência do caso vazio passa a conferir essa opção na mesma função, com as mesmas constantes, e entra um slot que recusa o banco vazio sem a cifra (condição do Narciso, 28/11/2026, 16:46).
