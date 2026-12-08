<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Plano da fatia NL-3.1d: migrar a cópia, conferir 100%, trocar, e guardar o original 48 h mais 30 dias

Autor: Caetano (CTO), 29/11/2026, 20:51 UTC. Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, saída da `onda-3` em `669ccdd` (merge da NL-3.1c), lida sem editar código, sem commit, sem build, sem CTest e sem contêiner (NF-04: o CI é o portão).

Frase-guarda (L-21), verbatim:

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

Item da fatia (`TODO.md`, linha da NL-3.1d), verbatim: "Migrar a cópia, conferir 100% das linhas sem chave, trocar; falha deixa o original; guarda de 48 h mais 30 dias, com relógio injetado. [PORTA] P4." No plano do projeto (`docs/superpowers/plans/2026-10-25-notalivre-plano.md:698`), verbatim: "NL-3.1d troca: migra a cópia, confere 100% das linhas sem chave, troca; falha deixa o original; guarda de 48 h mais 30 dias, com relógio injetado e remoção na abertura; coluna cifrada não sai com cofre atrasado." Fechamento da Onda 3, item 4 (`:724`), verbatim: "Migração: recusa de formato mais novo (schema e cofre), trava, cópia provada por restauração, conferência de 100%, troca sobrevivendo a morte em cada ponto, retenção de 48 h mais 30 dias, com relógio injetado, nas duas famílias." Depende da NL-3.1b e da NL-3.1c, as duas em "Pendente verificação" e mergeadas na `onda-3` (FATO: `git log` em `669ccdd`). A NL-3.8 vem depois desta, em série (NF-22).

**Leis que disparam.** NF-02 (código novo em `src/foundation/sql` e `src/mid/persistencia`, diretórios que a lei já lista; nenhum diretório novo); NF-03 (nomes e `std::expected`); NF-04 (CI seletivo; a fatia muda `CMakeLists`, então roda tudo); NF-05 (nada novo a baixar); NF-07 (um pesado por vez, até 4 agentes); NF-08, NF-09 e NF-10; NF-12 (deploy irreversível, apagar dado e schema: a mutação vale, e o líder fixou D1 a D21 mais os 17 da cópia, P2 de 29/11/2026 e P8 de 30/11/2026); NF-17 (seção 3); NF-18; NF-19 (a migração move colunas de dinheiro: a conferência compara inteiro como `int64`, byte a byte, e nunca converte para ponto flutuante); NF-20 e NF-21; NF-22; NF-25 (pesquisa na seção 0.3); NF-28 (o cofre removido fica no anterior e na cópia até o prazo deles: NL-I.411, ao CLO no passo 0); NF-32 (átomos); NF-33; NF-34 (c) (todo SQL literal; o RENAME e os DROP TABLE desta fatia são literais juntados na compilação, nenhum identificador vem de dado).

**Leis que não disparam, conferidas.** NF-06; NF-27; NF-29 (nenhum segredo, chave ou código de recuperação passa pela migração); NF-30 (a fatia recebe as conexões prontas, pela política da DA-3.1c.2, e não lê a senha do banco).

Legenda: **FATO** (lido ou medido, com fonte), **INFERÊNCIA** (conclusão minha, com a base), **NÃO MEDIDO**, **DECISÃO DO CTO** (técnica, reversível até o marco da Fase 0, DA-3.1d.N na seção 7), **REDAÇÃO DO CISO** (texto de registro, não verbatim do líder, L-07). Verbatim do líder é só o que está entre aspas e marcado como resposta dele.

**Objetivo.** Entregar o mecanismo que cada versão do app depois do marco usará para mudar o banco do usuário sem perder nada: copiar, provar a cópia, conferir 100% ao vivo, migrar a cópia, conferir de novo, trocar num comando atômico, guardar o original 48 h no servidor e a cópia 30 dias depois dele, e voltar ao estado certo depois de uma morte do processo em qualquer ponto, nas duas famílias de servidor e sem passo manual. Fecha as heranças da NL-3.1c (NL-I.422 a NL-I.430), a ressalva R1 do CISO (NL-I.433) e nomeia a dona da NL-I.418 (R4, seção 9).

Para a thread principal: em todo despacho desta fatia, ponha no prompt o caminho dos manuais do plugin bigtech (`/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/`, com CONTRACT.md, TESTES.md, DEPLOY_CHECKLIST.md e AUDITORIAS.md), o caminho deste plano, o da ADR-0009 e a frase-guarda verbatim (L-18). Os registros de 04/11/2026 citados aqui estão em `~/.local/share/notalivre/registros-onda3/` (NF-07).

---

## 0. O que foi lido, medido e pesquisado

### 0.1 Código e canon

Lidos: `CLAUDE.md` e `GODS_LAWS.md` da worktree (NF-01 a NF-34); o plano da NL-3.1c (seções 0 a 6 e 8 a 10 inteiras; da seção 7, só as DA-3.1c.25, .39, .40, .41, .46 e o título da .54) e a "Herança da NL-3.1d" (`docs/pesquisa/onda3_NL-3.1c_plano.md:940-951`); a ADR-0009; `AUDITORIAS.md`, aceite "Cópia do banco sem chave própria (NL-3.1c)", com C1 a C3; `docs/seguranca/modelo-de-ameacas.md`, C3.9 a C3.12 e a linha da NL-3.1d na seção 8; a INBOX do `TODO.md` (NL-I.381 e NL-I.406 a NL-I.436); o plano do projeto (P4 em `:156`, NL-3.1 em `:698`, fechamento da Onda 3 em `:716-735`, NL-11.1 em `:874`); `~/.claude/GODS_LAWS.md` (L-18, L-27, L-35, L-36, L-43, L-70) e `~/.claude/docs/deploy-irreversivel.md`; o `DEPLOY_CHECKLIST.md` do plugin (Fases 3 e 5); `copia_seguranca.h`, `copia_seguranca.cpp:560-716`, `banco_temporario.h`, `banco_temporario.cpp:60-150`, `migrador.h`, `privado/nl/foundation/sql/trava_da_base.h`, `consulta.h`; o log do job `nativo (ubuntu26.04)` do run 46299035584 e `aprovas-passo8.txt`, em `~/.local/share/notalivre/registros-onda3/NL-3.1c/`.

Medições por leitura em `669ccdd` (FATO):

1. **Nenhuma migração do produto existe, e nenhum binário do produto conecta ao banco.** O catálogo de cópia do produto só tem a `nl_migracao` (ADR-0009, decisão 3, "Catálogo do produto hoje"). Tudo o que esta fatia prova roda sobre catálogos de teste; a primeira migração do produto nasce na NL-3.3.
2. **O marco da Fase 0 não aconteceu:** `docs/auditoria/deploys/` não tem registro (AUDITORIAS.md, C3, medido no passo 7b da NL-3.1c). O plano do projeto diz da Onda 3, verbatim: "Pela Fase 0, sem dado real, o rito da L-70 não roda aqui; o modelo do checklist, sim." (`:735`).
3. **A trava da base é solta entre a geração e a restauração.** `gerarCopia` toma e solta (`copia_seguranca.cpp:570`, `:582`); `restaurar` toma e solta antes da conferência (`:607`, `:612`). É a NL-I.428.
4. **O descarte do temporário é um `DROP DATABASE`** (`banco_temporario.cpp`, `ddlApagarTemporario`, e `apagarTemporarioConferido`), e a regra do resto recusa o resto sem a tabela-marca (`decidirResto`, `:67-81`). É a base da NL-I.433.
5. **`Ddl::de` e `Consulta::de` só aceitam array de `char` conferido na compilação** (`consulta.h:19-27`, `:42`); o projeto junta literais por macro (`banco_temporario.h:19-28`). O nome do banco real não é conhecido na compilação.
6. **O catálogo de cópia é de uma versão só:** um banco numa versão mais velha que a do binário é recusado na geração (DA-3.1c.46). Sem o catálogo por versão (NL-I.429), o binário N não copia um banco em k menor que N, que é o caso normal da migração. A NL-I.429 é, então, pré-requisito do fluxo principal e do ensaio da NL-I.381, e não herança adiável.
7. **CI medido, run 46299035584** (log em `~/.local/share/notalivre/registros-onda3/NL-3.1c/nativo-ubuntu-46299035584.log`): o passo "Mutantes da cópia do banco" foi de 19:22:30 a 19:25:57, 3 min 27 s para 19 pares, perto de 11 s por par; o job `nativo (ubuntu26.04)` inteiro, de 19:08:37 a 19:26:05. Os jobs `banco` do run 46252445438 levaram de 12 min 46 s a 17 min 51 s, contra o teto de 120 min (NL-I.421). O job `banco` exige 64 slots por par (`.github/workflows/ci.yml:897`, `:900`, `:903`, `:906`); a matriz tem 16 pares (`tools/conteiner/matriz_banco.txt`).

### 0.2 Registros de 04/11/2026 (transcrição do que sustenta decisão)

- Fase 5, texto da pergunta `Descarte` (REDAÇÃO DO CISO e do CTO, `onda3-pacote-final-v4.md:371`), respondida com "Cópia e série nova (Recomendado)": "o original fica guardado no banco pelo menos 48 horas e, depois, uma cópia desligada por mais 30 dias, sumindo na primeira abertura após o prazo. Um botão volta à cópia. [...] Dado de emissor que não abre o app nunca é limpo, e mudança de dados guarda o valor antigo pelo mesmo prazo."
- Fase 5, parecer do CISO (`onda3-preparo-L11-ciso.md:164-168`): "original no servidor até a primeira abertura depois de 48 h; o arquivo (o estado offline) até 30 dias depois disso"; "nenhuma coluna cifrada sai enquanto houver cofre em versão de dados anterior. Teste `limpezaBloqueadaComCofreAtrasado`"; "Remoção 'automática' só ao abrir"; "Relógio da máquina decide o prazo: relógio adiantado apaga antes (INFERÊNCIA; residual baixo)".
- Fase 3, parecer do CISO (`:129-133`): "trava no servidor durante toda a migração; quem chega sai com o código 10. Teste `emissaoDuranteMigracaoRecusada`"; "campo cifrado é copiado sem alterar; mudança de conteúdo roda por cofre, no login dele"; "INFERÊNCIA, NÃO MEDIDO: renomear tabelas no servidor é atômico nas duas famílias. Teste de queda em cada ponto da troca".
- Fase 3, texto da pergunta (`:137`), respondida com "Copiar, conferir, trocar (Recomendado)": "o app copia o banco, muda a cópia, confere todas as linhas com o original e só então troca. Durante isso, nenhuma nota pode ser emitida, nem por script. Se algo falhar, o banco fica como estava".
- Plano do CTO de 04/11 (`onda3-plano-cto.md:518-522`): testes `migracaoComFalhaVoltaACopia`, `conferenciaDeTodasAsLinhasReprova`, `trocaInterrompidaEmCadaPonto`, `colunaCifradaNaoSaiComCofreAtrasado`, `limpezaBloqueadaComCofreAtrasado`, `originalGuardado48hComRelogioInjetado`, `copiaRemovida30DiasDepoisNaAbertura`, `relogioAtrasadoNaoRemove`, `migracaoPreservaIdDeLinha`; mutantes "trocar sem conferir; não guardar o original; remover antes do prazo; reutilizar id".
- **Dois "48 h" diferentes (FATO, NF-17, Fase 5).** O de 04/11 é o original guardado no servidor, e é código desta fatia. O de 25/11 ("Somar as duas (Recomendado)") é a versão 48 h no canal beta antes do estável, com o líder assinando o checklist pelo nome: é processo de publicação, da NL-12 e de cada versão depois do marco, e não código.
- `~/.claude/docs/deploy-irreversivel.md`, sub-fase 5.3, verbatim: "mínimo de **48 h** após o cutover antes de qualquer destruição, **assinatura nominal** registrada [...] e o estado descontinuado fica **offline por 30 dias adicionais** antes do descarte definitivo".

### 0.3 Pesquisa (NF-25; L-22: aprender a técnica, reescrever, citar)

- MySQL 8.4, "Atomic Data Definition Statement Support" (https://dev.mysql.com/doc/refman/8.4/en/atomic-ddl.html), lida em 29/11/2026: "RENAME TABLE operations are atomic only if all named tables use a storage engine which supports atomic DDL"; "either fully committed or rolled back if the server halts during their operation"; "DROP TABLE operations are fully atomic if all named tables use a storage engine which supports atomic DDL"; e, verbatim, "removal of the database directory from the file system occurs last and is not part of the atomic operation; thus, if removal of the database directory fails due to a file system error or server halt, the DROP DATABASE transaction is not rolled back." Só o InnoDB tem DDL atômico.
- MySQL 8.4, "RENAME TABLE" (https://dev.mysql.com/doc/refman/8.4/en/rename-table.html): "You must have ALTER and DROP privileges for the original table, and CREATE and INSERT privileges for the new table"; "If any errors occur during a RENAME TABLE, the statement fails and no changes are made"; mover entre bancos é permitido; com gatilho, mover para outro banco falha (`ER_TRG_IN_WRONG_SCHEMA`); "Renaming operations are performed left to right". Os quatro privilégios estão entre os 8 da conta do produto (lista citada pelo plano da NL-3.1c, 5.3, a partir de `onda3_nl-i182.md:68`, que não reli): nenhum 9º privilégio é preciso. NÃO MEDIDO com a conta de 8 privilégios: o passo 8a mede nos pares.
- MySQL 8.4, "Prepared Statements" (https://dev.mysql.com/doc/refman/8.4/en/sql-prepared-statements.html): a lista de preparáveis tem `{CREATE | DROP | RENAME} TABLE`; não fala de `FOR SHARE`.
- MariaDB, "Atomic DDL" (https://mariadb.com/docs/server/reference/sql-statements/data-definition/atomic-ddl): "RENAME TABLE and RENAME TABLES" estão entre as operações atômicas; "DROP TABLE over multiple tables is treated as if every DROP is a separate, atomic operation"; DROP DATABASE é um laço de DROP TABLE, e "in case of a crash, things will work the same way as DROP TABLE with multiple tables". Antes da 10.6, "During a multi-table rename, only some of the tables were renamed"; a matriz do projeto começa na 10.11.
- MariaDB, "RENAME TABLE" (https://mariadb.com/docs/server/reference/sql-statements/data-definition/rename-table): mover entre bancos "as long as they are on the same filesystem"; "moving a table to another database is not possible if it has triggers"; "all renames executed by the same statement are rolled back"; e, em queda, "all tables revert to their original names".
- MySQL, bug 98083 (https://bugs.mysql.com/bug.php?id=98083), pela busca: depois de um DROP DATABASE interrompido, o CREATE do mesmo nome falha com `ER_SCHEMA_DIR_EXISTS`, cujo texto manda resolver à mão; a correção do bug 86282 diz que o CREATE SCHEMA sempre falha se o diretório existe, mesmo com IF NOT EXISTS. É a base da NL-I.433 no MySQL. INFERÊNCIA: no MariaDB, que olha o sistema de arquivos para saber se um banco existe, o diretório que sobra aparece como banco vazio; o passo 8c mede.
- MySQL 8.4, "Locking Functions" (https://dev.mysql.com/doc/refman/8.4/en/locking-functions.html): "It is even possible for a given session to acquire multiple locks for the same name. Other sessions cannot acquire a lock with that name until the acquiring session releases all its locks for the name"; "Locks obtained with GET_LOCK() are not released when transactions commit or roll back"; `IS_USED_LOCK` devolve o identificador da conexão que segura a trava. MariaDB, GET_LOCK (https://mariadb.com/docs/server/reference/sql-functions/secondary-functions/miscellaneous-functions/get_lock): "If a lock with the same name is set n times, it needs to be released n times as well"; "Locks obtained with GET_LOCK() do not interact with transactions". FATO pela documentação: a trava da base é reentrante por contador nas duas famílias e atravessa o commit implícito do DDL. NÃO MEDIDO nos 16 pares.
- MySQL 8.4, "Locking Reads" (https://dev.mysql.com/doc/refman/8.4/en/innodb-locking-reads.html): `FOR SHARE` e `LOCK IN SHARE MODE` são equivalentes, e as travas de linha saem no commit. Técnica recusada para excluir quem escreve: o DDL da troca confirma a transação e soltaria a trava de linha no meio do fluxo (DA-3.1d.3).
- Percona, pt-online-schema-change (https://docs.percona.com/percona-toolkit/pt-online-schema-change.html), pela busca: a troca da cópia nova pela original é um só `RENAME TABLE` das duas tabelas. Técnica aprendida: troca por um RENAME atômico de várias tabelas. Técnica recusada: cópia ao vivo com gatilhos (o app não usa gatilho, e a conta não o cria) e corte por trava de tabela (o gh-ost faz assim, com `LOCK TABLES`, que não é preparável no MySQL 8.4).
- Duplistatus, SQLite (https://wsj-br.github.io/duplistatus/migration/version_upgrade), e a orientação do MySQL de copiar antes de atualizar (https://dev.mysql.com/doc/refman/8.4/en/upgrade-before-you-begin.html): cópia automática antes de migrar e volta pela cópia, nunca por "descer" a versão. Projetos de nota fiscal em Git: duas buscas de 29/11/2026 (emissores de NFS-e e NF-e com MySQL e migração; e `site:github.com` com nfse, mysql, migrations e backup) devolveram páginas do gov.br e do Sebrae, ferramentas genéricas de migração (por exemplo https://github.com/ktopagi/migration, que restaura de um script base e migra para a frente) e o módulo WHMCS da NFE.io (https://nfe.io/docs/plugins/whmcs/atualizacao/), que pede ao usuário um backup manual antes de atualizar a tabela do módulo. Nenhum migra por cópia, conferência e troca. NÃO PESQUISADO a fundo: a leitura dos repositórios de GitHub e GitLab um a um.

---

## 1. O fluxo da migração (DA-3.1d.1)

Uma chamada só, `migrarBanco`, numa execução só (condição C2: o SHA-256 da geração nunca sai da memória). Cada passo só depois do anterior; qualquer falha antes do passo 11 descarta o temporário e deixa o banco real como estava, e a cópia em arquivo fica (Fase 5).

1. **Confirmação.** Sem o objeto de confirmação que a interface constrói, recusa sem nada fazer (`migracao.sem_confirmacao`; DA-3.1d.12). O modo sem tela sai com o código 10 pela NL-3.8.
2. **Nome.** `SELECT DATABASE()` da conexão real, diferente do reservado (regra da 3.1c) e sem o prefixo `nl_ant_` (DA-3.1d.7).
3. **Trava da base tomada pela orquestração**, segura até o fim (DA-3.1d.2). Com ela, toda escrita do app no banco real espera e sai com `migracao.em_curso` (DA-3.1d.3).
4. **Estado de antes.** A função pura de estado (DA-3.1d.11) lê a versão k do banco real, a presença de anterior (`nl_ant_marca`) e o resto do `notalivre_restauro`. Estado inconsistente recusa sem apagar. k igual a N: nada a migrar. k maior que N: `copia.schema_mais_novo`, sem escrita (NL-3.1b).
5. **Catálogo da versão k** (DA-3.1d.4).
6. **Cópia:** `gerarCopia(k)`, que toma e solta a trava por dentro (contador), deixa de fora o anterior conhecido (DA-3.1d.16) e devolve o `CopiaGerada` com o SHA-256 na memória.
7. **Restauração e prova** no `notalivre_restauro` (as três conferências da NL-3.1c, ADR-0009, decisão 6), com a `nl_restauro` por dentro da trava da base (A-1).
8. **C1, conferência ao vivo:** o temporário, em k, contra o banco real, em k, linha a linha e na estrutura, numa leitura consistente do real com o isolamento conferido (M-4; DA-3.1d.5). Como quem escreve está excluído desde o passo 3, o real é o mesmo da cópia.
9. **Migração do temporário** de k para N, pelo migrador da NL-3.1b sobre a sessão de escrita do temporário (`migrarAsPrimeiras(N)`), nunca SQL do arquivo.
10. **Conferência de preservação:** o temporário, em N, contra o banco real, em k, lido numa transação nova, aberta depois da migração, e nunca no snapshot da C1 (ressalva c do Narciso, passo 0, 30/11/2026), linha a linha, pela regra da DA-3.1d.6; e a estrutura do temporário igual à que o catálogo N declara.
11. **Pré-troca** (B-2, M-2): o arquivo da cópia existe e tem o SHA-256 da memória (`copia.ausente` ou `copia.arquivo_trocado`); `IS_USED_LOCK(?) = CONNECTION_ID()` para a trava da base e para a `nl_restauro`; o valor da marca relido igual ao da memória; `SELECT DATABASE()` da conexão real igual ao do passo 2; a versão do real ainda k. Depois, a marca recebe os dados da troca (a dona, que é o `SELECT DATABASE()` da conexão real; k; N; o instante, pelo `UTC_TIMESTAMP()` do servidor, dentro do próprio comando literal (ressalva d do Narciso, passo 0, 30/11/2026); e o nome da cópia), em colunas que a tabela-marca ganha no passo 4, por uma frente nova do temporário (DA-3.1d.17).
12. **Troca:** um `RENAME TABLE` literal do par (k, N), pela conexão real (DA-3.1d.7). Ele leva as tabelas de k para `nl_ant_<tabela>`, as de N do temporário para o real e a marca para `nl_ant_marca`, tudo num comando atômico.
13. **Pós-troca:** a versão do real é N e `nl_ant_marca` existe; senão, `migracao.troca_divergente`, sem apagar nada. Depois, a conferência pós-troca (pergunta P7, DA-3.1d.18): as `nl_ant_` (k) contra o banco em uso (N), pela regra da DA-3.1d.6, numa transação nova; divergiu, a marca do anterior recebe o estado retido, o anterior fica sem prazo e o app avisa com `migracao.anterior_divergente`: a migração termina com sucesso e aviso (`MigradoComAnteriorRetido`, decisão 9 da ordem do 6c), porque a troca já aconteceu.
14. **Descarte do resto** do temporário, sem DROP DATABASE (DA-3.1d.8), e as travas saem.

O temporário só existe dentro de `comBancoDeTrabalho` (DA-3.1c.41): o corpo dele leva os passos 8 a 13, e o descarte roda em todo caminho.

---

## 2. Morte em cada ponto (fechamento da Onda 3, item 4)

O processo do app pode morrer em qualquer ponto. A abertura seguinte decide pela função pura de estado (DA-3.1d.11), com a trava da base tomada (a trava morre com a sessão, então ninguém mais migra).

| Ponto | O que a abertura seguinte acha | O que faz |
|---|---|---|
| P1 antes da cópia publicada | real em k; nenhum arquivo, ou arquivo publicado sem referência (DA-3.1c.39) | migra de novo, do zero, com cópia nova; o arquivo sem referência fica pela regra de prazo (DA-3.1d.9) |
| P2 durante a restauração ou a prova | real em k; resto com a marca e parte do catálogo | regra única do resto, sem DROP DATABASE (DA-3.1d.8); migra do zero |
| P3 durante a C1 | real em k; temporário completo em k | idem |
| P4 durante a migração do temporário | real em k; temporário com `nl_migracao` em sucesso 0 | idem: o resto tem a marca e só tabelas de algum catálogo do binário |
| P5 durante a preservação ou a pré-troca | real em k; temporário em N; marca com ou sem a linha da troca | idem |
| P6 durante o RENAME | antes ou depois, nunca no meio (FATO pela documentação, 0.3; NÃO MEDIDO com morte do servidor) | pela versão do real e pela `nl_ant_marca` |
| P7 depois do RENAME, antes do descarte | real em N com `nl_ant_marca`, com ou sem o resultado da conferência pós-troca; temporário vazio | sem resultado, a abertura refaz a conferência pós-troca antes de tudo (pergunta P7); depois, estado AnteriorGuardado ou retido; o temporário vazio é reaproveitado |
| P8 durante a limpeza do anterior | `nl_ant_marca` com parte das tabelas `nl_ant_` | refaz a limpeza na ordem da DA-3.1d.9, com R conservador |

Pela C2, toda morte antes do RENAME recomeça do zero: o SHA-256 da memória morreu com o processo, e a cópia de antes não serve de prova para outra execução. O teste é `trocaInterrompidaEmCadaPonto` (passo 9): um executável de teste roda o fluxo contra o servidor do harness e se mata com SIGKILL no ponto pedido, por uma interface de observação injetada (no produto, vazia); o slot abre de novo, confere o estado e migra até o fim. FATO: a NL-3.7, que tem os testes de morte de processo do plano, está "Pendente"; não há precedente no código, e o executável é trabalho novo do passo 9. A morte do servidor no meio do RENAME fica NÃO MEDIDA: depende da recuperação do DDL atômico de cada família (0.3), que o CI não provoca de forma determinística.

---

## 3. L-70 e NF-17 nesta fatia

### 3.1 A entrega desta fatia passa pelas 7 fases?

Não. A situação (b) da NF-17 conta do marco da Fase 0 ("Primeiro dado real (Recomendado)"), e o registro não existe (0.1, medição 2). A fatia constrói o mecanismo que as versões depois do marco usarão em cada máquina. Classificação, para registro: schema de banco, sim (é o mecanismo de migração); apagar dado, sim (a troca e a limpeza do anterior); login, permissão, token, segredo e rotação de chave, não.

### 3.2 O que a fatia entrega a cada fase

| Fase | Decisão do líder (verbatim) | Entrega desta fatia | Fica para |
|---|---|---|---|
| 0 | "Primeiro dado real (Recomendado)" | O congelamento por teste: a lista de schemas publicados, a cópia de referência do formato 1 e o teste que exige o schema publicado quando houver registro do marco (DA-3.1d.14) | O registro do marco: NL-11.1 (seção 9, R4) |
| 1 | "Confirmar, script para (Recomendado)" | Confirmação obrigatória na API (DA-3.1d.12); cópia e prova de restauração antes de migrar (NL-3.1c) | A tela de confirmação (Onda 8, com mocks, NF-23) e o código 10 (NL-3.8) |
| 2 | Troca do CLAUDE.md: dupla validação manual em staging | Não se aplica: a fatia não emite | NL-12 |
| 3 | "Copiar, conferir, trocar (Recomendado)"; "04/11 + ensaio no CI (Recomendado)" | C1 ao vivo, preservação de 100% depois de migrar, troca atômica e o ensaio a partir de cada schema publicado, nos pares da P3: morte nos 16, fixture grande no MySQL 8.4 e no MariaDB 11.8 (DA-3.1d.5, .6, .7 e .14) | A primeira linha da lista de schemas publicados, no marco |
| 4 | "com segundo passo opcional, opt-in, nas configuracoes"; "Guardar no Bitwarden (Recomendado)" | Nada muda | NL-3.3 |
| 5 | "Cópia e série nova (Recomendado)"; "Somar as duas (Recomendado)" | Original guardado no servidor 48 h, cópia 30 dias depois dele, remoção só na abertura, relógio injetado, cofre atrasado bloqueia (DA-3.1d.9 e .10) | A série nova e o "Voltar à cópia", na fatia própria depois da NL-3.7 (P4, resposta de 29/11); as 48 h de beta e a assinatura nominal (processo de publicação, NL-12) |
| 6 | "Sem envio automático (Recomendado)" | Nada sai da máquina; eventos de log só com a lista da ADR-0005 (DA-3.1d.15) | Sem pendência |

### 3.3 O que é irreversível e o que isso exige

1. **A troca no banco real** (RENAME). Exige C1, preservação, pré-troca, mutantes e o teste de morte.
2. **A limpeza do anterior** (DROP TABLE no banco real, depois de 48 h). É o DDL mais perigoso do app: roda no banco do usuário. Exige a lista fechada de literais (DA-3.1d.7), a função pura de prazo, o bloqueio por cofre atrasado e mutantes.
3. **A remoção da cópia em arquivo** (30 dias depois do anterior). Exige o prazo puro, o relógio injetado, a recusa com relógio atrás e a remoção só de nome do padrão, pelo descritor da pasta (L-53 no código do produto).
4. **O formato 1 e os schemas publicados** congelam no marco (porta P4).

---

## 4. Segurança e privacidade

### 4.1 Modelo de ameaça curto

| Ameaça | Controle | Residual |
|---|---|---|
| Escrita no banco real durante a migração, que sumiria na troca (parecer do CISO, Fase 3) | Toda escrita do app passa pela porta `comEscritaNoBanco`, que toma a trava da base e confere a versão do schema; a trava atravessa o commit implícito do DDL (FATO pela documentação, 0.3) | Quem escreve fora da porta (programa externo, cliente do servidor) não é excluído. A C1 pega o que ele escrever antes do fim dela; o que ele escrever entre a C1 e a troca fica nas tabelas `nl_ant_`, guardadas 48 h, mas some do banco em uso. Ao Narciso no passo 0 |
| App aberto em versão antiga durante a atualização (GUI aberta e CLI nova) | A porta de escrita confere a versão do schema contra a do binário e recusa (`migracao.schema_diferente`) | Binário de antes desta fatia não tem a porta; antes do marco, não há instalação com dado real |
| Troca sem conferir (C1) | C1 e preservação obrigatórias, com mutantes | Sem chave, a conferência é de bytes; o conteúdo cifrado não é aberto (aceite da P1) |
| Cópia apagada ou trocada antes da troca (B-2, C3.11) | Pré-troca confere existência e SHA-256 da memória | Nenhum no fluxo |
| Trava perdida ou temporário trocado por outra sessão antes da troca (M-2) | `IS_USED_LOCK(?) = CONNECTION_ID()` das duas travas e a marca relida | Nenhum no fluxo |
| Troca pela metade | Um RENAME atômico (FATO pela documentação nas duas famílias) | Morte do servidor no meio: NÃO MEDIDO |
| Limpeza apaga tabela do usuário no banco real | Só literais `DROP TABLE nl_ant_<tabela>` do catálogo, conferidos por função pura; a marca sai por último; o anterior só sai se a marca for desta instalação e o prazo vencer | Tabela criada à mão com o prefixo `nl_ant_` e um nome do catálogo seria apagada (prefixo documentado como reservado) |
| Limpeza antes do prazo | Prazo puro com relógio injetado; relógio atrás não remove | Relógio adiantado remove antes (residual BAIXO, CISO 04/11) |
| Coluna cifrada perdida com cofre atrasado | O catálogo recusa migração que remova coluna cifrada (no CI, não no usuário); a limpeza do anterior consulta o gancho dos cofres (DA-3.1d.10) | O gancho real é da NL-3.3; até lá, o catálogo não declara coluna cifrada. O anterior pode ficar além das 48 h |
| Cópia ou comparação que leva ou estranha o anterior guardado no banco real | Conjunto `nl_ant_` conhecido pela marca, pela dona e pelo catálogo da versão k (DA-3.1d.16) | Nenhum |
| Duas instalações no mesmo servidor | O anterior mora no próprio banco real, com prefixo, então é de cada instalação; a `nl_restauro` serializa as restaurações | O `notalivre_restauro` é do servidor inteiro: duas migrações ao mesmo tempo, uma espera (`copia.restauracao_ocupada`) |
| DROP DATABASE interrompido (R1, NL-I.433) | O produto nunca faz DROP DATABASE (DA-3.1d.8) | CREATE DATABASE interrompido no MySQL, na primeira criação: o script da NL-3.6 cria o banco de trabalho, e o app passa sozinho ao segundo nome reservado (P6, DA-3.1d.8) |
| Dado pessoal no log | Eventos só com códigos, contagens, versões, tamanho, duração e instante; nenhum SHA-256, nome, caminho ou valor | Nenhum |

### 4.2 Condições do aceite da P1 nesta fatia

- **C1:** passo 8 do fluxo (seção 1), com teste vermelho e verde (`conferenciaAoVivoDivergenteNaoTroca`, unidade, e `conferenciaAoVivoPegaEscritaAlheia`, integração) e mutante. O corte da C1 derruba o aceite (AUDITORIAS.md).
- **C2:** o SHA-256 só chega à prova, à conferência e à pré-troca como valor da `CopiaGerada` da mesma chamada; a API de `migrarBanco` não recebe SHA-256 nem lê de arquivo (revisão do diff pelo Narciso, e o mutante da pré-troca).
- **C3:** nenhum dos três gatilhos acontece nesta fatia: pela resposta da P4 (29/11/2026), o "Salvar em outro lugar" e o "Voltar à cópia" vão a uma fatia própria depois da NL-3.7, que reabre o aceite lá.

### 4.3 Mutação (NF-12)

A fatia toca deploy irreversível, apagar dado e schema: a mutação vale (NF-12, L-27), no molde de `tools/mutacao/mutante_copia.sh` (cópia do SHA fora do workspace, troca de uma linha com contagem exata, morte só pela asserção exata do slot, seletor por caminho, fail-secure sem base). Toda decisão mora em função pura ou em orquestração com operações falsas, para o mutante morrer em teste de unidade no job nativo ubuntu26.04. Decisão do líder: os 21 abaixo, D1 a D21, mais os 17 da cópia (P2, 29/11/2026; P8, 30/11/2026, que acrescentou o D20 e o D21).

| Mutante | O que faz | Slot que o mata |
|---|---|---|
| D1 TROCA_SEM_C1 | a conferência ao vivo sempre aprova | `tst_migracao_banco` `conferenciaAoVivoDivergenteNaoTroca` |
| D2 C1_SEM_ISOLAMENTO | a C1 não confere o isolamento (M-4) | `tst_migracao_banco` `conferenciaAoVivoForaDoRepeatableReadRecusada` |
| D3 PRESERVACAO_SEMPRE_APROVA | a regra de preservação sempre aprova | `tst_copia_preservacao` `valorAlteradoPelaMigracaoReprova` |
| D4 PRESERVACAO_SEM_CHAVE | a preservação não confere o conjunto de chaves primárias | `tst_copia_preservacao` `linhaAMaisOuAMenosReprova` |
| D5 PRETROCA_SEM_ARQUIVO | a pré-troca não confere existência e SHA-256 (B-2) | `tst_migracao_banco` `copiaTrocadaAntesDaTrocaNaoTroca` |
| D6 PRETROCA_SEM_POSSE | a pré-troca não confere `IS_USED_LOCK` (M-2) | `tst_migracao_banco` `travaPerdidaAntesDaTrocaNaoTroca` |
| D7 PRETROCA_SEM_MARCA | a pré-troca não relê a marca (M-2) | `tst_migracao_banco` `marcaDiferenteAntesDaTrocaNaoTroca` |
| D8 ESCRITA_SEM_TRAVA | a porta de escrita não toma a trava da base | `tst_escrita_no_banco` `escritaDuranteMigracaoRecusada` |
| D9 ESCRITA_SEM_VERSAO | a porta de escrita não confere a versão do schema | `tst_escrita_no_banco` `escritaComSchemaDiferenteRecusada` |
| D10 ANTERIOR_ANTES_DE_48H | o prazo do anterior usa `>` 47 h | `tst_retencao` `anteriorGuardado48hComRelogioInjetado` (linhas 47:59:59 fica e 48:00:00 sai) |
| D11 COPIA_ANTES_DE_30_DIAS | o prazo da cópia conta da troca, não da saída do anterior | `tst_retencao` `copiaGuardada30DiasDepoisDoAnterior` |
| D12 RELOGIO_ATRASADO_REMOVE | o prazo usa a diferença sem sinal | `tst_retencao` `relogioAtrasadoNaoRemove` |
| D13 LIMPEZA_COM_COFRE_ATRASADO | a limpeza não consulta o gancho dos cofres | `tst_retencao` `limpezaBloqueadaComCofreAtrasado` |
| D14 COLUNA_CIFRADA_SAI | a validação do catálogo aceita migração que remove coluna cifrada | `tst_copia_catalogo` `colunaCifradaNaoSaiComCofreAtrasado` |
| D15 DDL_FORA_DA_LISTA | a lista fechada de DDL do banco real aceita qualquer `DROP TABLE` | `tst_adaptadores_copia` `ehDdlDoRealAceitaSoOsLiterais` |
| D16 ANTERIOR_ALHEIO_APAGADO | a regra do anterior apaga marca de outro banco ou tabela fora do catálogo | `tst_estado_migracao` `anteriorAlheioRecusadoSemApagar` |
| D17 MARCA_ANTES_DAS_TABELAS | o descarte apaga a marca antes das tabelas | `tst_prova_restauracao` `descarteApagaAMarcaPorUltimo` |
| D18 ESTADO_PELA_MARCA_SO | o estado ignora a versão do real | `tst_estado_migracao` `estadoPelaVersaoEPelaMarca` |
| D19 RENAME_COM_R_SOBRESCREVE | a renomeação com R troca o destino (o ramo do `renameat2`, NL-I.420) | `tst_arquivo_copia` `renomeacaoComRNuncaSobrescreve` |
| D20 SEGUNDO_NOME_COM_QUALQUER_ERRO | o salto ao segundo nome reservado acontece com qualquer erro do CREATE, não só com `ER_SCHEMA_DIR_EXISTS` (P8) | `tst_prova_restauracao` `segundoNomeSoComOPrimeiroPreso` (linha: outro erro não salta) |
| D21 SEGUNDA_TROCA_SOBRESCREVE | a segunda troca usa o `nl_ant_` ocupado em vez do `nl_ant2_` (P8) | `tst_estado_migracao` `segundoAnteriorNoSegundoLugar` (linha: um lugar ocupado) |

Os 17 mutantes da cópia (M1 a M17, em 19 pares) rodam de novo, porque a fatia toca os caminhos do filtro da cópia (`.github/workflows/ci.yml:667`, citado pela ADR-0009, decisão 8, e não relido). Como o `mutante_copia.sh` acha cada linha mutada por contagem exata, todo passo que muda um arquivo mutado por ele (passos 1, 4 e 7) ajusta as âncoras do script no mesmo commit (seção 6). Sem mutante, declarados: o `fsync` da renomeação com R (revisão do diff); a recuperação do DDL atômico na morte do servidor (NÃO MEDIDO).

---

## 5. Testes e pisos

### 5.1 Regras

- Cada teste nasce vermelho antes do código (L-35, NF-33): o R traz o teste e o esboço que devolve `migracao.nao_implementado` ou `copia.nao_implementado`; o G traz o código. O executor grava a saída real do vermelho e do verde (log do CI do SHA) num arquivo em `/var/tmp` e cita o caminho (NF-09).
- O CI do SHA empurrado é o portão (NF-04), com base no último SHA verde da branch; como a fatia muda `CMakeLists`, roda tudo.
- Todo slot de integração conecta com a conta de 8 privilégios (`notalivre_produto`, DA-3.1c.15) e leva `RESOURCE_LOCK` sobre `notalivre_restauro`.

### 5.2 Unidade (sem servidor: 4 distros, asan e Flatpak)

| Executável | Slots | Passo |
|---|---|---|
| `tests/unit/foundation/sql/tst_copia_catalogo.cpp` (existente) | `catalogoDaVersaoEscolheAFaixa`, `versaoForaDaFaixaRecusada`, `faixasSobrepostasDaMesmaTabelaRecusadas`, `literalDaTrocaDoParCobreAsDuasVersoes`, `colunaCifradaNaoSaiComCofreAtrasado` (DA-3.1d.10), `anteriorConhecidoForaDaCompletude` (linhas: conhecido passa e fica fora; outra dona recusa; tabela `nl_ant_` a mais recusa; DA-3.1d.16), `chaveEstrangeiraRecusadaNaMigracao` (DA-3.1d.19: toda chave estrangeira, com ou sem nome); e o código esperado do `tabelaForaDoCatalogoRecusada` acertado para `copia.tabela_fora_do_catalogo` (NL-I.434, M13) | 1 |
| `tests/unit/foundation/sql/tst_copia_preservacao.cpp` (novo) | `linhasIguaisAprovam`, `valorAlteradoPelaMigracaoReprova` (linhas: coluna em claro, coluna de bytes, inteiro de dinheiro), `linhaAMaisOuAMenosReprova`, `colunaNovaComPadraoAprova`, `colunaNovaForaDoPadraoReprova`, `tabelaNovaComLinhaReprova`, `mudancaDeTipoRecusada`, `nlMigracaoGanhaSoAsLinhasDoCatalogo` (linhas: k+1 a N do catálogo passam; linha 1 a k mudada reprova; linha a mais fora do catálogo reprova) | 2 |
| `tests/unit/mid/persistencia/tst_retencao.cpp` (novo) | `anteriorGuardado48hComRelogioInjetado` (os dois instantes vêm do servidor e são injetados como valores, DA-3.1d.9), `copiaGuardada30DiasDepoisDoAnterior`, `anteriorRetidoNuncaSai` (DA-3.1d.18), `copiaSemAnteriorGuardada48hMais30Dias`, `relogioAtrasadoNaoRemove`, `limpezaBloqueadaComCofreAtrasado`, `copiaCitadaPelaMarcaNuncaSai`, `nomeForaDoPadraoNuncaSai` | 3 |
| `tests/unit/mid/persistencia/tst_estado_migracao.cpp` (novo) | `estadoPelaVersaoEPelaMarca` (uma linha por estado da seção 2), `anteriorAlheioRecusadoSemApagar` (linhas: marca de outro banco; tabela `nl_ant_` fora do catálogo da versão da marca), `estadoInconsistenteRecusadoSemApagar`, `segundoAnteriorNoSegundoLugar` (P1; linhas: um lugar ocupado e a troca usa o `nl_ant2_`; os dois ocupados e a terceira migração espera, com `migracao.lugares_ocupados` e o instante em que o primeiro lugar vence, ou sem instante se o cofre atrasado segura o anterior) | 3 |
| `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` (existente) | `descarteSemDropDatabase`, `descarteApagaAMarcaPorUltimo`, `restoComMarcaEParteDoCatalogoApagadoPorTabela`, `segundoNomeSoComOPrimeiroPreso` (linhas: `ER_SCHEMA_DIR_EXISTS` salta; outro erro não salta; os dois presos devolvem `copia.banco_de_trabalho_preso`, sem terceiro nome), `segundoNomeNasGuardasDoReservado` (linhas: `ehNomeReservado`, guarda M8, `decidirResto`); e os slots de hoje que esperam o DROP DATABASE, ajustados | 4 |
| `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` (existente) | `ehDdlDoTemporarioAceitaSoOsLiterais` com as linhas novas do DROP TABLE qualificado; `ehDdlDoRealAceitaSoOsLiterais` (o RENAME do par e os DROP TABLE `nl_ant_` passam; DROP de tabela sem o prefixo, DROP DATABASE, RENAME de outro par e outro DDL recusam) | 4 e 6 |
| `tests/unit/mid/persistencia/tst_escrita_no_banco.cpp` (novo) | `escritaDuranteMigracaoRecusada`, `escritaComSchemaDiferenteRecusada`, `escritaSoltaATravaEmTodoCaminho` | 5 |
| `tests/unit/mid/persistencia/tst_migracao_banco.cpp` (novo, operações falsas) | 6a: `semConfirmacaoNaoMigra`, `geracaoUsaOCatalogoDoNDoBanco`, `conferenciaAoVivoDivergenteNaoTroca`, `conferenciaAoVivoForaDoRepeatableReadRecusada`, `anteriorConhecidoForaDaCopia`, e `falhaEmCadaPassoDeixaOOriginal` com as linhas dos passos 1 a 8 da seção 1. 6b: `migracaoPreservaIdDeLinha`, `preservacaoDivergenteNaoTroca`, `preservacaoLeORealNumaTransacaoNova` e as linhas dos passos 9 e 10. 6c: `copiaApagadaAntesDaTrocaNaoTroca`, `copiaTrocadaAntesDaTrocaNaoTroca`, `travaPerdidaAntesDaTrocaNaoTroca` (linhas: trava da base; `nl_restauro`), `marcaDiferenteAntesDaTrocaNaoTroca`, `bancoRealTrocadoAntesDaTrocaNaoTroca`, `trocaUsaOLiteralDoPar`, `conferenciaPosTrocaDivergenteRetemOAnterior`, `eventosSemCaminhoNomeOuValor` e as linhas dos passos 11 a 14 | 6a, 6b e 6c |
| `tests/unit/mid/persistencia/tst_arquivo_copia.cpp` (existente) | `renomeacaoComRNuncaSobrescreve`, `remocaoNaoSegueLinkSimbolico`, `remocaoSoDeArquivoRegularDoDono`; e o umask fixado no `arquivoNasceSoDoDono` (NL-I.434, M3) | 7 |
| `tests/unit/mid/persistencia/tst_retencao_abertura.cpp` (novo, operações falsas) | `limpezaNaOrdemDadosArquivoMarca`, `morteNaLimpezaRefazComRConservador`, `limpezaSoNaAbertura` | 7 |
| `tests/unit/foundation/sql/tst_schemas_publicados.cpp` (novo) | `schemasPublicadosNaoMudam`, `marcoExigeSchemaPublicado` (com pastas de teste: sem registro passa; com registro e lista vazia reprova; com registro e a versão na lista passa), `copiaDeReferenciaDoFormato1Lida` | 10 |

### 5.3 Integração com o banco (rótulo `banco`; pela P3, a morte em cada ponto e os demais slots nos 16 pares, a fixture realista só no MySQL 8.4 e no MariaDB 11.8)

| Executável e slot | O que prova | Passo |
|---|---|---|
| `tst_copia_banco.cpp`: `restoSemDropDatabase` | depois da prova, o reservado fica vazio, sem DROP DATABASE; `bancoRealIntactoDepoisDaProva` passa a esperar "vazio no fim" | 4 |
| `tst_copia_banco.cpp`: `diretorioPresoPassaAoSegundoNome` | o harness cria o diretório do reservado no servidor, fora do dicionário; no MySQL, o CREATE falha com `ER_SCHEMA_DIR_EXISTS` e o app passa sozinho ao segundo nome reservado e conclui a prova (P6); com os dois presos, devolve `copia.banco_de_trabalho_preso`; no MariaDB, mede se vira banco vazio reaproveitado (R1, medida pedida pelo CISO) | 8c |
| `tst_travas_banco.cpp` (novo): `travaDaBaseReentranteNasDuasFamilias`, `posseDaTravaConferidaPeloServidor`, `travaAtravessaOCommitDoDdl`, `travaDaMigracaoEmCursoVistaPorOutraSessao` (5a), `escritaAlheiaEsperaATrava` (5b) | a documentação da 0.3 medida nos pares | 5 |
| `tst_migracao_banco.cpp` (novo), 8a: `migracaoTrocaEConfere`, `trocaComAContaDe8Privilegios`, `falhaAntesDaTrocaDeixaOOriginal`, `conferenciaAoVivoPegaEscritaAlheia` (outra sessão escreve sem a porta: C1 reprova, nada troca), `chaveEstrangeiraRecusadaSemDdl` (o harness cria, no banco real do slot, uma tabela com chave estrangeira; `migrarBanco` recusa com `copia.objeto_nao_suportado`, e o real e o banco de trabalho ficam iguais aos de antes, estrutura e linhas, sem tabela `nl_ant_`; DA-3.1d.19) | o fluxo inteiro contra o servidor | 8a |
| `tst_migracao_banco.cpp`, 8b: `anteriorNoBancoRealDepoisDaTroca`, `limpezaDoAnteriorNaAberturaComRelogioInjetado`, `segundaMigracaoComAnteriorGuardado` (P1: a segunda troca vai ao `nl_ant2_`, e cada lugar sai pelo próprio prazo) | o anterior e a limpeza | 8b |
| `tst_migracao_medida.cpp` (novo, 8c): `migracaoComFixtureRealistaMedida` (linha `NL-MIGRACAO-MEDIDA` com tempo, tamanho e pico de memória, sem limite: L-43), só no MySQL 8.4 e no MariaDB 11.8 (P3) | a medida | 8c |
| `tst_morte_migracao.cpp` (novo) e o executável auxiliar `nl_morte_migracao`: `trocaInterrompidaEmCadaPonto` (uma linha por ponto da seção 2) | morte do processo em cada ponto, e a abertura seguinte | 9 |
| `tst_ensaio_migracao.cpp` (novo): `ensaioDeCadaSchemaPublicado` | migra de cada schema publicado, com a fixture dele, até o N do binário; hoje a lista do produto é vazia, e o slot roda as versões publicadas de mentira do catálogo de teste, imprimindo "schemas publicados do produto: 0" (NL-I.381) | 10 |

### 5.4 Pisos

Três registros são contagem exata e deixariam vermelho o push intermediário se só o passo 12 os mexesse: as quatro linhas `slots:` do job `banco`, as âncoras por contagem do `tools/mutacao/mutante_copia.sh` e as funções por distro (`tests/funcoes_esperadas_por_distro.txt`). Regra desta fatia, no molde das DA-3.1c.54 e .58:

- **`slots:`:** o R de cada passo que cria slot de integração (4, 5, 8a, 8b, 8c, 9 e 10) muda as quatro linhas no mesmo commit, com a conta no comentário.
- **Âncoras do `mutante_copia.sh`:** o passo que muda um arquivo mutado por ele (1, 4 e 7) ajusta as âncoras no mesmo commit, e o run do G mostra os 17 mortos.
- **Funções por distro, piso de testes e piso da suíte Flatpak:** o G de cada passo traz a conta estimada; se o run divergir, o commit seguinte corrige pelo medido. O passo 12a só concilia o fim.

Estimativa, INFERÊNCIA: +6 executáveis de unidade, +5 de integração e o auxiliar; os `slots:` do `banco` passam de 64 a perto de 84 nos 2 pares com a fixture realista e perto de 83 nos outros 14 (P3).

---

## 6. Passos

Executor e revisor distintos (L-12); o main orquestra e não executa (L-10). Até 4 agentes, no máximo 2 executores ao mesmo tempo, nunca dois no mesmo arquivo; um pesado por vez na trava `~/.claude/bin/pesado` (NF-07). Cada passo tem R (testes e esboços, vermelhos pela asserção) e G (código, verde) em commits próprios, com o log do CI citado. Commits em Conventional Commits citando `NL-3.1d`; PR da `fatia/NL-3.1d` para a `onda-3`.

| Passo | O que e onde | Executor | Revisor | R e G: o slot que prova | Espera |
|---|---|---|---|---|---|
| 0 | Parecer sobre as seções 1, 2, 4 e 7 (em especial DA-3.1d.3, .7, .8 e .9) e sobre as respostas do líder às P1, P2 e P6 (29/11/2026; objeção volta ao líder, seção 8); parecer do CLO sobre a NL-I.411 | Narciso (CISO); Cláudio (CLO) | o main confere contra este plano | sem código; concluído em 30/11/2026: Narciso APROVA com as ressalvas (a) a (f), condição dos passos 1, 3, 4, 6b e 8a; Cláudio PODE GUARDAR com C1 a C5 (seção 11, item m) | nada |
| 1 | Catálogo por versão (NL-I.429), o literal da troca por par, a validação que recusa migração que remova coluna cifrada (DA-3.1d.10) e o conjunto `nl_ant_` conhecido como parâmetro da completude e da `compararEstrutura` (DA-3.1d.16), só Foundation: `copia_catalogo.h`, `copia_catalogo.cpp`, `copia_estrutura.cpp`, `copia_migracoes.cpp`; `tst_copia_catalogo.cpp`, com o acerto do M13 (NL-I.434); a validação do catálogo de migrações que recusa toda chave estrangeira, com ou sem nome (ressalva e do Narciso, opção 1, 30/11/2026; adendo `docs/pesquisa/onda3_NL-3.1d_ordem_passo1_adendo.md`); as âncoras do `mutante_copia.sh` que esses arquivos movem | backend-engineer | security-engineer | os 7 slots novos e a linha do M13 vermelhos no R e verdes no G; os 17 da cópia mortos no G | 0 |
| 2 | Regra de preservação, com a da `nl_migracao`, só Foundation: `copia_preservacao.h` e `.cpp` (novos), o `CMakeLists.txt` do motor; `tst_copia_preservacao.cpp` e o registro | backend-engineer | security-engineer | os 8 slots | 1 (mesmo `CMakeLists`) |
| 3 | Funções puras de prazo e de estado, só Mid: `retencao.h` e `.cpp`, `estado_migracao.h` e `.cpp` (novos), o `CMakeLists.txt` de `src/mid/persistencia`; `tst_retencao.cpp`, `tst_estado_migracao.cpp` e o registro; o prazo do anterior conta pelo instante do servidor, nunca pelo relógio local, que serve só ao arquivo (ressalva d do Narciso, passo 0, 30/11/2026) | backend-engineer (segunda instância) | security-engineer | os 12 slots | 0; corre ao lado do 1 |
| 4 | Descarte sem DROP DATABASE (DA-3.1d.8) e as colunas da troca na tabela-marca (DA-3.1d.17), só Mid: `banco_temporario.h` e `.cpp`, `operacoes_copia_temporario.cpp`, `adaptadores_copia.h`; `tst_prova_restauracao.cpp`, `tst_adaptadores_copia.cpp`; o segundo nome reservado e a escolha pura do nome (`segundoNomeSoComOPrimeiroPreso` e `segundoNomeNasGuardasDoReservado`, no `tst_prova_restauracao.cpp`; P6), com o segundo nome em `ehNomeReservado`, na guarda M8, no `decidirResto` e no prefixo do GRANT, o salto só com `ER_SCHEMA_DIR_EXISTS` e código estável com os dois presos, sem terceiro (ressalva b do Narciso, passo 0, 30/11/2026); o CREATE do segundo nome com o charset e o collation literais de `banco_temporario.cpp` (ressalva a do Narciso, passo 0, 30/11/2026); a coluna do resultado da conferência pós-troca na marca (DA-3.1d.17 e .18); em `tst_copia_banco.cpp`, `restoSemDropDatabase` e o ajuste do `bancoRealIntactoDepoisDaProva`; os `slots:` e as âncoras do `mutante_copia.sh` | backend-engineer (segunda instância) | security-engineer (Narciso: o único caminho de DROP) | os slots novos e os ajustados vermelhos no R e verdes no G, nos pares; os 17 da cópia mortos no G | 3; corre ao lado do 2 |
| 5 | Travas e porta de escrita: posse da trava, a segunda trava `nl_migrando_` e a porta `comEscritaNoBanco` na API pública das travas (`copia_banco.h` e o `.cpp` dela) e no Mid (`escrita_no_banco.h` e `.cpp`, `escrita_no_banco_sql.cpp`, novos); na Foundation: `trava_da_base.h` e `.cpp`, `trava_migracao.h` e `.cpp`, `copia_geracao_banco.cpp`, `copia_restauracao_banco.cpp`; `tst_escrita_no_banco.cpp`, `tst_travas_banco.cpp`, os registros e os `slots:` | backend-engineer | security-engineer; tech-lead (trava) | os 3 de unidade e os 5 de integração | 2 e 4 |
| 6a | Orquestração até a C1 (passos 1 a 8 da seção 1), só Mid: `migracao_banco.h` (público, com a interface de observação vazia) e `migracao_banco.cpp`, `catalogo_copia_produto.h` e `.cpp` (catálogo por versão do produto, hoje só a `nl_migracao`); `tst_migracao_banco.cpp` com os slots de 6a e o registro | backend-engineer | security-engineer; qa-engineer | os 6 slots de 6a | 1, 2, 3 e 5 |
| 6b | Migração do temporário e preservação (passos 9 e 10), só Mid: `migracao_banco.cpp` e um átomo novo para a preservação no Mid, se o executor o separar (NF-32); `tst_migracao_banco.cpp` com os slots de 6b | backend-engineer (o do 6a) | security-engineer | os 3 slots e as linhas de 6b; a preservação lê o real numa transação nova (ressalva c do Narciso, passo 0, 30/11/2026) | 6a |
| 6c | Pré-troca, troca e pós-troca (passos 11 a 14): a frente `TrocaNoTemporario` e a lista do real `ehDdlDoReal` em `adaptadores_copia.h` e `operacoes_copia_temporario.cpp`, os adaptadores da troca em `operacoes_copia_banco.cpp`, `migracao_banco.cpp`; a conferência pós-troca da pergunta P7 (DA-3.1d.18); `tst_migracao_banco.cpp` com os slots de 6c e `tst_adaptadores_copia.cpp` com `ehDdlDoRealAceitaSoOsLiterais` | backend-engineer (o do 6a) | security-engineer (Narciso: a troca e o DDL do real); qa-engineer | os 9 slots e as linhas de 6c | 6b |
| 7 | Retenção na abertura: `retencao_abertura.cpp` (novo) e, em `arquivo_copia.h` e `.cpp`, a listagem, a renomeação com R por `renameat2` com `RENAME_NOREPLACE` e a remoção por `unlinkat`; `tst_retencao_abertura.cpp`, `tst_arquivo_copia.cpp` (com o umask, NL-I.434); as âncoras do `mutante_copia.sh` | backend-engineer (segunda instância) | security-engineer | os 6 slots e o umask; os 17 da cópia mortos no G | 6c |
| 8a | Integração do fluxo: `tst_migracao_banco.cpp` de integração (slots de 8a, com a recusa de chave estrangeira sem DDL nas duas famílias, nos 16 pares (ressalva e do Narciso, opção 1, 30/11/2026)) e o registro; os `slots:` | backend-engineer, instância nova | security-engineer; qa-engineer | os 5 slots, nos pares | 7 |
| 8b | Integração do anterior e da limpeza: slots de 8b no mesmo executável; os `slots:` | backend-engineer (o do 8a) | security-engineer | os 3 slots, nos pares | 8a |
| 8c | Medida e diretório preso: `tst_migracao_medida.cpp` e `diretorioPresoPassaAoSegundoNome` em `tst_copia_banco.cpp`; os `slots:` e a contagem própria da fixture, que roda só no MySQL 8.4 e no MariaDB 11.8 (P3), pelo mecanismo do passo 11 | backend-engineer (o do 8a) | security-engineer; qa-engineer | a medida nos 2 pares e o diretório preso nos 16 | 8b e 11 |
| 9 | Morte em cada ponto: `nl_morte_migracao` e `tst_morte_migracao.cpp`; a interface de observação no produto já nasceu no 6a | backend-engineer (o do 8a) | qa-engineer (injeção de falha); security-engineer | `trocaInterrompidaEmCadaPonto`, uma linha por ponto, nos 16 pares (P3) | 8c |
| 10 | Ensaio e congelamento (NL-I.381, DA-3.1d.14): `tests/integracao/banco/schemas_publicados.txt` (vazio), as fixtures de teste, `tst_ensaio_migracao.cpp`, `tst_schemas_publicados.cpp` e a cópia de referência do formato 1 em `tests/unit/foundation/sql/dados/`; os `slots:` | backend-engineer (o do 8a) | qa-engineer | os 4 slots | 9 |
| 11 | Harness: as linhas `NL-COPIA-MEDIDA` e `NL-MIGRACAO-MEDIDA` no log do CI (NL-I.421), em `tools/ci/banco/` ou `tools/conteiner/`; a criação do diretório preso no servidor do par, como root do contêiner do servidor, só para o slot do 8c; e, pela P3, o rótulo de CTest e a contagem própria da fixture realista, que roda só no MySQL 8.4 e no MariaDB 11.8 | devops-sre | security-engineer | a linha medida aparece no log do run; o diretório preso só existe no slot dele; a contagem por par bate nos dois grupos | 0; corre ao lado do 1 a 7 |
| 12 | 12a: conciliação final dos pisos de 5.4, pelo medido. 12b: `tools/mutacao/mutante_migracao.sh` com os D1 a D21 (P2, 29/11/2026; P8, 30/11/2026), o seletor dele no job nativo, e os 17 da cópia de novo | qa-engineer (12a); devops-sre (12b) | tech-lead (12a); security-engineer (12b) | CI verde com as contagens exatas; `encontradas = aplicadas = mortas`, zero sobrevivente; as sabotagens no log da branch descartável, já autorizadas pela P5 (29/11/2026), cada uma listada no relatório antes do push | 10 |
| 13 | Documentos: ADR-0010 (migração, troca e retenção), emenda da ADR-0009 (descarte sem DROP DATABASE e trava reentrante), linhas novas no modelo de ameaças, verificação de C1 e C2 no aceite de `AUDITORIAS.md`, os residuais da C5 do CLO e o da dispensa do advogado humano (decisão do líder de 30/11/2026, "Dispensar") em `AUDITORIAS.md` (seção 11, item m), `TODO.md` (Status e INBOX da seção 10) | software-architect (ADR); technical-writer (o resto) | security-engineer; qa-engineer (texto) | os documentos no diff | 12 |
| 14 | Revisões finais e merge: APROVA do qa-engineer e do Narciso no SHA final; CI lido pelo MCP do GitHub, com spot-check (NF-09); merge na `onda-3` só com APROVA e SHA igual ao `<merge>^2` (NF-20) | merge por agente operacional | qa-engineer | critério de pronto, abaixo | 13 |

**Ordem:** o líder respondeu a P1 a P6 em 29/11/2026; o passo 0 corre agora, e os passos de código esperam o parecer dele; depois as ondas 1 com 3 e com 11; 2 com 4; 5; 5c; 6a; 6b; 6c; 7; 8a; 8b; 8c; 9; 10; 12a com 12b; 13a com 13b; 14. As respostas já fixam o prefixo `nl_ant2_` (P1, passos 1 e 3), o segundo nome reservado (P6, passo 4) e os pares (P3, passos 8c, 9 e 11).

**Critério de pronto da fatia (L-43, escrito antes dela):**

- `migrarBanco` migra de k para N com a conta de 8 privilégios, nos 16 pares (P3), e só troca depois da C1, da preservação e da pré-troca; toda falha antes da troca deixa o banco real igual, byte a byte, e a cópia em arquivo.
- A troca é um RENAME só; a abertura depois de uma morte em cada ponto da seção 2 acha um estado da função pura e segue sem passo manual.
- O anterior fica no banco real até a primeira abertura depois de 48 h, e a cópia até a primeira abertura 30 dias depois da saída do anterior; relógio atrás não remove; cofre atrasado bloqueia.
- O produto não tem DROP DATABASE; a lista fechada de DDL do banco real só aceita os literais do catálogo.
- Toda escrita do app no banco real passa pela porta de escrita, que recusa durante a migração e com schema diferente.
- Toda recusa tem código estável e mensagem fixa, sem caminho, nome ou valor.
- Os testes de 5.2 e 5.3 foram vistos vermelhos e depois verdes; os mutantes aprovados estão mortos; os pisos estão no diff; APROVA do Narciso e do qa-engineer no SHA final; `Status` em "Pendente verificação" (NF-21).

**Ordem de serviço de cada executor (L-18):**

- **Arquivos:** os da linha dele, e só eles. Arquivo fora da linha que precise mudar volta ao CTO antes de ser tocado.
- **Proibido tocar:** `src/foundation/cripto`, `src/mid/cofre`, `src/foundation/pkcs12`, `src/mid/composicao`, `apps/`, `opcoes_sessao.cpp`, `conexao.cpp`, `executor.cpp`, `executor.h`, `leitura.cpp`; os pisos, os `slots:` e as âncoras do `mutante_copia.sh` que o próprio passo não muda (regra de 5.4).
- **Comportamento:** a coluna "O que e onde" e as seções 1, 2 e 7. **Teste:** os de 5.2 e 5.3, com o vermelho e o verde gravados. **Pronto:** a coluna "R e G".
- **Proibições:** sem SQL concatenado nem SQL de arquivo (NF-34 (c)); sem DROP DATABASE; sem chave, senha ou SHA-256 em parâmetro público da migração; sem valor, caminho ou nome em mensagem ou log; sem travessão nem meia-risca; sem apagar arquivo sem caminho conferido (L-53); sem baixar nada (NF-05); sem mutação fora de D1 a D21 e dos 17 da cópia (P2 e P8); sabotagem só na branch descartável nunca mergeada, uma por slot que nascer verde, listada antes do push (P5).
- **Relatório** em até 6 linhas, com o detalhe num arquivo em `/var/tmp` e o caminho no relatório. A frase-guarda vai verbatim em cada ordem.

### 6.1 Custo de CI

- **FATO** (0.1, medição 7): o job nativo ubuntu26.04 leva perto de 17 min 30 s, dos quais 3 min 27 s são os 19 pares da cópia (perto de 11 s por par); os quatro jobs `banco` levam de 12 min 46 s a 17 min 51 s, em paralelo, com 64 slots por par.
- **INFERÊNCIA:** 21 mutantes novos mais os 19 pares da cópia somam perto de 40 pares, cerca de 7 min 20 s no job nativo (o D20 e o D21 somam perto de 22 s, P8), em cada push que toca os caminhos da migração ou da cópia, ou o build (filtros de `ci.yml:581`, `:623` e `:667`, pela ADR-0009, decisão 8, não relidos).
- **NÃO MEDIDO:** o tempo de `trocaInterrompidaEmCadaPonto` (8 pontos, um processo por ponto, por par) e o da fixture realista; os slots novos do `banco`, perto de 20 por par. Pela P3, a morte em cada ponto roda nos 16 pares e a fixture realista só em 2.
- **INFERÊNCIA:** a fatia muda `CMakeLists` em quase todo passo, então cada push roda tudo, perto de 20 min de relógio por push, em 18 passos de código com R e G, perto de 36 pushes, mais os de correção de piso pelo medido (5.4).

---

## 7. Decisões técnicas do CTO (reversíveis até o marco da Fase 0)

- **DA-3.1d.1** Fluxo único da seção 1, numa chamada e numa execução (C2); o temporário vive no corpo de `comBancoDeTrabalho`.
- **DA-3.1d.2** Trava da base reentrante, não ficha (NL-I.428). A orquestração toma a trava antes da geração, e a geração e a restauração tomam e soltam por dentro, pelo contador que as duas famílias documentam (0.3). A ficha mudaria a API pública da NL-3.1c, com os 17 mutantes dela, sem ganho de garantia. Contra o risco de um solta a mais derrubar a de fora, a posse das duas travas é conferida pelo servidor antes de cada fase e da troca (M-2). Medida nos pares por `travaDaBaseReentranteNasDuasFamilias`.
- **DA-3.1d.3** A exclusão de quem escreve é a própria trava da base, tomada por toda escrita do app pela porta `comEscritaNoBanco` (espera do migrador, 5 s), que confere também a versão do schema. A trava de linha (`FOR SHARE`) foi recusada porque o DDL da troca confirma a transação e soltaria a exclusão no meio. Para quem escreve distinguir a migração de outro escritor ocupado, a migração segura também uma segunda trava nomeada, `nl_migrando_` mais 52 dígitos do hash da base (SHA-256 de `DATABASE()`; 52 mais 12 dão 64 caracteres, o limite do `GET_LOCK` no MySQL 8.4; no MariaDB o limite fica NÃO MEDIDO, medido pelo slot `travaDaMigracaoEmCursoVistaPorOutraSessao` do passo 5a), só durante o fluxo: a porta que esperou 5 s em vão confere essa segunda trava e devolve `migracao.em_curso` (código 10 na NL-3.8) se ela estiver em uso, ou `escrita.ocupada` se não (outro escritor do app). A porta solta a trava ao fim de cada transação e nunca a segura durante entrada e saída de rede: o protocolo da NL-3.7 (reservar, assinar, enviar, registrar) toma a porta em cada transação curta, e não ao redor do envio (INBOX, item a). Custo: duas idas ao servidor por transação de escrita, e a espera de até 5 s quando dois escritores se cruzam. A NL-3.5 e a NL-3.7 escrevem só por essa porta. Ao Narciso no passo 0.
- **DA-3.1d.4** Catálogo de cópia por versão (NL-I.429): cada entrada com a faixa de versões, as colunas e os literais da versão; `catalogoDaVersao(k)` é função pura; a geração lê k pela `nl_migracao` do real; os fragmentos de nomes por versão vêm de macros, para o literal da troca do par (k, N) e os DROP TABLE do anterior.
- **DA-3.1d.5** A C1 é a comparação linha a linha da NL-3.1c, com o real ao vivo no lugar do arquivo, mais a estrutura (`compararEstrutura`) e o isolamento conferido antes (M-4). Falha: `migracao.conferencia_ao_vivo_divergente`.
- **DA-3.1d.6** Preservação depois de migrar, contra o real ao vivo em k: mesmo conjunto de chaves, na mesma ordem; coluna de mesmo nome e tipo, bytes iguais; coluna só em N, igual ao padrão declarado; tabela só em N, vazia; coluna ou tabela só em k, só sem a marca de cifrada ou com o gancho dos cofres; mudança de tipo e migração que muda conteúdo são recusadas nesta fatia (`migracao.mudanca_nao_suportada`), o que cumpre a regra do CISO de que a migração estrutural trabalha só com bytes cifrados. A estrutura do temporário em N é conferida contra o catálogo N. **A `nl_migracao` tem regra própria:** a migração acrescenta as linhas de k+1 a N, então as linhas 1 a k têm de ser iguais às do real, byte a byte, e as linhas k+1 a N têm de ter a versão, o checksum e o sucesso 1 do catálogo embutido, com o `aplicada_em` livre (slot `nlMigracaoGanhaSoAsLinhasDoCatalogo`, passo 2). O real é lido numa transação nova, aberta depois da migração do temporário, nunca no snapshot da C1 (ressalva c do Narciso, passo 0, 30/11/2026).
- **DA-3.1d.7** A troca é um RENAME literal do par (k, N), pela conexão real, com os nomes do real sem qualificação (o banco da conexão, conferido logo antes) e o anterior no próprio banco real, com o prefixo `nl_ant_`, mais a marca levada no mesmo comando para `nl_ant_marca`. Por que no próprio banco, e não num reservado `notalivre_anterior`: o reservado é do servidor inteiro, e duas instalações no mesmo servidor disputariam o anterior por 48 h (a frase-guarda não deixa descartar esse caso pelo uso); o prefixo não precisa de CREATE nem de DROP DATABASE (R1); e a presença da `nl_ant_marca` diz, num fato só, se a troca aconteceu. Custo: a limpeza do anterior é DDL no banco do usuário, guardada pela lista fechada `ehDdlDoReal` e pelo mutante D15. **Segundo lugar (P1, resposta de 29/11/2026):** se o `nl_ant_` estiver ocupado, a troca usa o segundo lugar, prefixo `nl_ant2_` e marca `nl_ant2_marca`, com o mesmo literal por par e a mesma lista fechada; com os dois ocupados, a migração não começa e devolve `migracao.lugares_ocupados` com o instante em que o lugar mais antigo vence (troca mais 48 h), ou sem instante se o cofre atrasado o segura (DA-3.1d.10). Um lugar liberado volta a ser usado, sempre o de prefixo menor.
- **DA-3.1d.8** O produto não faz DROP DATABASE (R1, NL-I.433). O `notalivre_restauro` é criado uma vez e reaproveitado vazio; o descarte é um DROP TABLE qualificado por tabela, as do catálogo primeiro e a marca por último, e confere o banco vazio. Assim o caso do MySQL (diretório que sobra, CREATE que falha para sempre) não nasce, e o laço do MariaDB nunca deixa tabela do catálogo sem a marca. Muda a NL-3.1c: `ddlApagarTemporario`, `apagarTemporarioConferido`, a regra do resto (o caso "ApagarECriar" vira "apagar as tabelas") e os slots que esperam o banco ausente. O script e o app criam o banco de trabalho com o charset e o collation literais de `banco_temporario.cpp` (ressalva a do Narciso, passo 0, 30/11/2026). **Segundo nome (P6, resposta de 29/11/2026):** o script da NL-3.6 cria o `notalivre_restauro` e dá os 8 privilégios a ele e a um segundo nome reservado, `notalivre_restauro2` (nome proposto, INFERÊNCIA); se o CREATE do primeiro falhar por diretório preso, o app usa o segundo sozinho, pela escolha pura `nomeDoBancoDeTrabalho`; com os dois presos, `copia.banco_de_trabalho_preso`, código estável, sem terceiro nome, e a linha de reparo do script vira a saída manual. O segundo nome entra em `ehNomeReservado`, na guarda M8, no `decidirResto` e no prefixo do GRANT, e o salto acontece só com `ER_SCHEMA_DIR_EXISTS` (ressalva b do Narciso, passo 0, 30/11/2026); mutante D20 (P8).
- **DA-3.1d.9** Prazos: o anterior sai na primeira abertura com agora maior ou igual ao instante da troca mais 48 h; a cópia ligada a ele sai na primeira abertura com agora maior ou igual a R mais 30 dias, R sendo o instante em que o anterior saiu; a cópia sem anterior sai com agora maior ou igual ao instante do nome mais 48 h mais 30 dias; agora menor que o instante de referência não remove nada; a remoção é só na abertura. **Relógio (ressalva d do Narciso, passo 0, 30/11/2026):** o instante da troca é gravado pelo `UTC_TIMESTAMP()` do servidor, e o prazo do anterior se compara com o `UTC_TIMESTAMP()` lido do servidor na abertura; o relógio local vale só para o arquivo (R e o prazo da cópia). A função pura recebe os dois instantes como valores, e o teste injeta os dois. R fica no próprio nome do arquivo, por renomeação com `renameat2` e `RENAME_NOREPLACE` (`copia-<geração>-<aleatório>-R<AAAAMMDDTHHMMSSZ>.nlcopia`), sem arquivo de registro à parte. Ordem da limpeza: tabelas de dados do anterior, renomeação com R, marca por último; morte no meio refaz com R igual a agora, que é mais tarde que o real (conservador).
- **DA-3.1d.10** Cofre atrasado, pela regra do CISO de 04/11 ("nenhuma coluna cifrada sai enquanto houver cofre em versão de dados anterior"). O catálogo marca a coluna cifrada, e duas guardas a aplicam:
  - **Na migração, na compilação do catálogo, não no usuário.** Nenhuma migração estrutural remove coluna ou tabela marcada cifrada: a validação pura do catálogo de migrações recusa essa migração (`colunaCifradaNaoSaiComCofreAtrasado`, no `tst_copia_catalogo`, passo 1, que roda sobre o catálogo do produto em todo CI). Assim, um cofre atrasado nunca trava a migração de todo mundo: o erro aparece no CI de quem escreveu a migração. A remoção da coluna cifrada é uma limpeza adiada, de fatia futura, que só roda quando o gancho `VersoesDosCofres` disser que todo cofre está na versão nova.
  - **Na limpeza do anterior.** Se a versão k do anterior tiver coluna cifrada que a versão em uso não tem, a limpeza consulta o gancho e, com cofre atrasado, deixa o anterior onde está (`limpezaBloqueadaComCofreAtrasado`). O usuário não vê nada além do espaço ocupado; o anterior pode ficar além das 48 h, sem prazo, enquanto o cofre não for aberto; nesse tempo, a próxima migração usa o segundo lugar (P1, DA-3.1d.7).
  - **Cofre removido não é cofre atrasado** (C1 do CLO, passo 0, 30/11/2026): o cofre eliminado pela NF-28 nunca conta como atrasado para o gancho; esta fatia escreve a regra no contrato da interface `VersoesDosCofres`, e a NL-3.3 a cumpre na implementação.
  - A implementação real do gancho é da NL-3.3; a de hoje recusa (`cofre.indisponivel`), o que não bloqueia nada enquanto o catálogo do produto não marca coluna cifrada.
- **DA-3.1d.11** Estado por função pura sobre a versão do real, a `nl_ant_marca` e a `nl_ant2_marca` (dona, k, N, instante, nome da cópia) e o resto do temporário: Normal, AnteriorGuardado (um ou os dois lugares, P1), RestoDoTemporario ou Inconsistente; Inconsistente recusa sem apagar (`migracao.estado_inconsistente`). A marca do anterior só é desta instalação se a dona for o `SELECT DATABASE()` da conexão real.
- **DA-3.1d.12** Confirmação na API: `migrarBanco` recebe um objeto de confirmação; sem ele, `migracao.sem_confirmacao`. A tela é da Onda 8 (NF-23) e o código 10 da NL-3.8.
- **DA-3.1d.13** Medida: o harness leva as linhas de medida ao log (NL-I.421), e a fixture realista é só medida, sem limite (L-43). Tamanho da fixture, INFERÊNCIA: MEI, 3 mil notas de 16 KiB; pequena empresa, 30 mil notas de 16 KiB. A decisão de otimizar as cinco leituras da prova (DA-3.1c.39, ponto 8) espera a medida.
- **DA-3.1d.14** Ensaio e congelamento: `schemas_publicados.txt` com a versão e os checksums de cada schema publicado, vazio até o marco; a fixture de cada versão; a cópia de referência do formato 1, que todo app futuro tem de ler; e o teste que exige a lista não vazia quando houver registro do marco em `docs/auditoria/deploys/` (o registro tem nome próprio, distinto do modelo do checklist que o fechamento da Onda 3 põe na mesma pasta).
- **DA-3.1d.15** Eventos de log da migração, pela lista da ADR-0005: código, versões k e N, contagens, tamanho, duração e instante; nunca o SHA-256 (C2: nada ao lado da cópia que pareça prova), nome, caminho ou valor.
- **DA-3.1d.16** O anterior no banco real fica fora da cópia e da comparação, só quando é conhecido. Enquanto existir `nl_ant_marca`, as tabelas `nl_ant_` mais a marca são um conjunto conhecido se a dona da marca for o banco da conexão e se as tabelas forem exatamente as do catálogo da versão k da marca, com o prefixo. Conhecido: a completude da geração, a `compararEstrutura` da prova e a da C1 o ignoram, e a cópia não o leva. Desconhecido (outra dona, tabela a mais ou a menos): a geração recusa (`copia.estrutura_divergente`), como hoje. Muda a API da completude e da comparação de estrutura na Foundation (parâmetro com o conjunto a ignorar, nunca deduzido do nome sozinho), no passo 1, e o uso na orquestração, no passo 6a. Pela resposta da P1 (29/11/2026), o segundo anterior usa o prefixo `nl_ant2_` e a marca `nl_ant2_marca`, com a mesma regra.
- **DA-3.1d.17** Os dados da troca moram na própria tabela-marca, que ganha colunas anuláveis (dona, k, N, instante e nome da cópia) no DDL literal do passo 4; a NL-3.1c só grava o valor. A gravação é uma frente nova, `TrocaNoTemporario` (gravar os dados da troca e reler o valor da marca), porque a `SessaoDeEscrita` já tem cinco métodos (DA-3.1c.36). A regra do resto não muda: a marca continua sendo uma tabela só. A marca ganha também a coluna anulável do resultado da conferência pós-troca (sem resultado, aprovada ou retida; DA-3.1d.18).
- **DA-3.1d.18** Conferência pós-troca (pergunta P7, resposta de 30/11/2026). Depois do RENAME, as `nl_ant_` (k) são conferidas contra o banco em uso (N), pela regra da DA-3.1d.6, numa transação nova. Aprovada: a marca guarda o resultado, e os prazos da DA-3.1d.9 correm. Divergiu: a marca guarda retido, o anterior fica sem prazo (a limpeza nunca o remove, `anteriorRetidoNuncaSai`) e o app avisa com `migracao.anterior_divergente`; a saída de um anterior retido é decisão de fatia futura com o líder. Morte antes do resultado: a abertura refaz a conferência (seção 2, ponto P7). Custo: mais uma leitura completa do banco por migração. Vale para o `nl_ant2_` da P1.
- **DA-3.1d.19** Chave estrangeira (ressalva e do Narciso, passo 0; opção 1 escolhida por ele em 30/11/2026). Fica a recusa da NL-3.1c: a completude recusa toda tabela com chave estrangeira com `copia.objeto_nao_suportado`, antes de qualquer DDL (DA-3.1c.4; FATO: `src/foundation/sql/copia_catalogo.cpp:160`, citado pelo Narciso). Condições dele: (i) a validação pura do catálogo de migrações, no passo 1, recusa toda chave estrangeira, com ou sem nome, para o erro aparecer no CI de quem escreve a migração: toda migração cujo SQL tenha a palavra `REFERENCES` ou a palavra `FOREIGN`, sem distinguir maiúsculas de minúsculas, é recusada com `copia.chave_estrangeira_na_migracao` (slot `chaveEstrangeiraRecusadaNaMigracao`, que substitui o `nomeExplicitoDeChaveEstrangeiraRecusado`); a busca por palavra erra para o lado seguro (um comentário com a palavra também recusa), e toda forma de criar chave estrangeira no MySQL e no MariaDB passa por `REFERENCES` (FATO pela gramática de chave estrangeira do CREATE TABLE e do ALTER TABLE do MySQL 8.4 e 9.5 e do MariaDB, relida pelo CTO em 30/11/2026, fontes no item 7 do adendo 2 da ordem do passo 1; o `CREATE TABLE ... LIKE` não foi lido); (ii) o slot do 8a (`chaveEstrangeiraRecusadaSemDdl`, que substitui o `trocaComChaveEstrangeiraEntreBancos`) prova, nos 16 pares, que depois da recusa o banco real e o banco de trabalho ficam intactos, sem DDL. Como na coluna cifrada, o catálogo de migrações do produto passa pela validação no passo 6a, no Mid. Se a NL-3.3 quiser chave estrangeira no schema, esta DA reabre e volta ao Narciso antes da primeira tabela com chave estrangeira (INBOX, item d).

---

## 8. Perguntas ao líder

O líder respondeu as seis em 29/11/2026, por AskUserQuestion, antes do parecer do passo 0; as respostas estão verbatim abaixo de cada pergunta, e as seções 4 a 7, 9 e 11 já as aplicam. Se o parecer do Narciso ou do Cláudio contrariar uma resposta, o ponto volta ao líder como pergunta nova; o plano não muda a resposta sozinho.

**P1. Segunda migração com o original anterior ainda guardado.** Se o senhor, ou um usuário, instalar duas versões que mudam o banco em menos de 48 h, o original da primeira ainda está guardado quando a segunda chega. O mesmo acontece por mais tempo, sem prazo, se um cofre que ninguém abre segurar o original (DA-3.1d.10).

1. **Um segundo lugar para o original (Recomendado).** A segunda migração guarda o original dela num segundo lugar; com os dois ocupados, a terceira espera e o app diz até quando. Custo: mais um conjunto de dados no servidor por até 48 h, e mais código e teste na troca e na limpeza.
2. **A versão nova espera as 48 h.** Custo: até 48 h sem emitir pelo app depois de duas atualizações seguidas.
3. **O original mais antigo sai antes, só a cópia em arquivo fica.** Custo: quebra o "pelo menos 48 horas" de 04/11 e a sub-fase 5.3. Não recomendo.

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "Segundo lugar para o original (Recomendado)". Aplicada na DA-3.1d.7, .9, .11 e .16.

**P2. Mutação desta fatia (NF-12).**

1. **Os 19 mutantes D1 a D19, mais os 17 da cópia de novo (Recomendado).** O D19 cobre o ramo do `renameat2`, que esta fatia passa a usar (NL-I.420). Custo: perto de 7 min no job nativo em cada push que toca a migração, a cópia ou o build (INFERÊNCIA, 6.1).
2. **Os 18 sem o D19.** O ramo do `renameat2` fica só com teste. Custo: igual, menos 11 s.
3. **Só os 9 do fluxo e da porta de escrita (D1 a D9).** Custo: menor, mas prazos, limpeza e DDL do banco real ficam sem mutante, justo onde o app apaga dado.

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "D1 a D19, e os 17 da cópia (Recomendado)". Aplicada na 4.3 e no passo 12b.

**P3. Em quantos pares rodam os testes pesados** (morte em cada ponto e fixture realista). A NF-17 nomeia o MySQL 8.4 e o MariaDB 11.8; a decisão de 27/11/2026 é "16 pares em todo push (Recomendado)".

Hoje o job `banco` exige um número só de slots por par, e o harness não pula slot: rodar um slot só em parte dos pares pede um mecanismo novo no harness (rótulo próprio e contagem própria, passo 11).

1. **Morte em cada ponto nos 16 pares, fixture realista só no MySQL 8.4 e no MariaDB 11.8 (Recomendado).** Custo: o tempo da morte em cada ponto em 16 pares, NÃO MEDIDO; a fixture grande só em 2; e o mecanismo novo do harness para os 2 pares.
2. **Tudo nos 16 pares.** Custo: o maior tempo de CI, com a fixture grande em todos os jobs `banco`; sem mecanismo novo.
3. **Tudo só nos 2 pares da NF-17.** Custo: menor tempo; o mecanismo novo do harness; e as outras 14 versões de servidor ficam sem a prova de morte.

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "Morte nos 16, fixture grande em 2 (Recomendado)". Aplicada na 5.3, nos passos 8c, 9 e 11 e na 6.1.

**P4. "Salvar cópia em outro lugar" e "Voltar à cópia"** (NL-I.406 e NL-I.407; os dois reabrem o aceite da P1).

1. **Fatia própria depois da NL-3.7, com as telas na Onda 8 por mocks (Recomendado).** O "Voltar" precisa da série nova da Fase 5, que depende da numeração da NL-3.7. Custo: os dois botões chegam mais tarde; o aceite da P1 reabre lá.
2. **Núcleo e CLI dentro desta fatia.** Custo: sem a numeração, o "Voltar" sairia sem a série nova, incompleto; a fatia cresce e o aceite reabre agora.
3. **Depois da 1.0.** Custo: a 1.0 sai sem o botão de voltar, que estava no texto da pergunta de 04/11.

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "Fatia própria após a NL-3.7 (Recomendado)". Aplicada na 3.2, na 4.2 (C3) e na seção 11: a NL-I.406 e a NL-I.407 saem desta fatia.

**P5. Prova de vermelho dos slots que nascerem verdes, sem mutante que os mate** (precedente da NL-3.1c).

1. **Autorizar desde já, numa branch descartável nunca mergeada, uma sabotagem por slot que nascer verde, cada uma listada antes do push (Recomendado).** Custo: um push a mais, sem pergunta a cada caso.
2. **Perguntar a cada caso, como na NL-3.1c.** Custo: uma rodada com o senhor por caso.
3. **Sem prova de vermelho, regressão declarada.** Custo: esses slots contam sem nunca terem reprovado (L-36).

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "Branch descartável, já autorizada (Recomendado)". Aplicada no passo 12 e nas proibições da ordem de serviço.

**P6. O único caso em que o servidor ainda pode pedir um passo manual** (R1). Sem DROP DATABASE, só sobra o CREATE DATABASE do banco de trabalho interrompido no MySQL, na primeira vez: o diretório fica e o MySQL recusa criá-lo de novo até alguém mexer na pasta do servidor.

1. **O script de instalação já cria o banco de trabalho, e, se ele ficar preso, o app passa a um segundo nome reservado sozinho (Recomendado).** Custo: mais uma linha no script da NL-3.6 e um segundo nome na lista fechada, com teste e mutante.
2. **O script cria o banco de trabalho, e o caso preso pede a linha de reparo do script.** Custo: um passo manual raro, para iniciante.
3. **O app cria sozinho, sem linha no script.** Custo: o mesmo caso raro, sem saída automática.

**Resposta do líder (29/11/2026, por AskUserQuestion, verbatim, registrada na mensagem do commit `baa0b15`):** "Script cria, app usa 2º nome (Recomendado)". Aplicada na DA-3.1d.8, na 4.1, na 5.3, nos passos 4 e 8c e na seção 11 (c). O mutante que o custo desta opção citou entrou como D20 pela P8 (30/11/2026).

**P7. O que fazer se o original guardado não bater com o banco em uso depois da troca** (pergunta levada pelo main depois do parecer do passo 0). A opção escolhida: depois do RENAME, conferir as `nl_ant_` contra o banco em uso; se divergir, o anterior fica guardado sem prazo e o app avisa com código próprio. Custo: mais uma leitura completa.

**Resposta do líder (30/11/2026, por AskUserQuestion, verbatim):** "Conferir após a troca e segurar (Recomendado)". Aplicada na seção 1 (passo 13 do fluxo), na seção 2 (ponto P7), na DA-3.1d.17 e .18 e nos passos 3, 4 e 6c.

**P8. Mutantes do segundo nome e do segundo lugar.** D20: o salto ao segundo nome com qualquer erro; D21: a segunda troca sobrescreve o `nl_ant_` ocupado. Custo: perto de 22 s no job nativo.

**Resposta do líder (30/11/2026, por AskUserQuestion, verbatim):** "Acrescentar D20 e D21 (Recomendado)". Aplicada na 4.3, na 6.1, no passo 12b e nas proibições; fecha o item (k) da seção 11.

O parecer do CLO sobre a NL-I.411 (passo 0, 30/11/2026) foi PODE GUARDAR, com as condições C1 a C5; não houve choque com a Fase 5, e nenhuma pergunta nova ao líder saiu dele. Onde cada condição entra: seção 11, item (m).

**Revisão por advogado humano antes da NL-12, pedida pelo CLO.** **Resposta do líder (30/11/2026, por AskUserQuestion, verbatim):** "Dispensar". Segue só com o parecer do CLO; o risco vai ao `AUDITORIAS.md` no passo 13, como na licença do Connector/C. Aplicada no passo 13 e na seção 11, itens (g) e (m).

---

## 9. R4: a dona da NL-I.418 (marco da Fase 0 e congelamento do formato)

**Dona: a NL-11.1 (primeira emissão real, Onda 11).** Por quê:

1. **É a primeira instalação com dado real do plano** (INFERÊNCIA, pela linha a seguir). FATO, plano do projeto, `:874`: "quem opera é o líder, com o bundle da Onda 9 instalado por ele, por escolha dele, e com o A1 dele". Nenhuma fatia anterior do plano instala o app para uso com dado real (INFERÊNCIA pela lista de ondas, não lida fatia a fatia). O marco é "a primeira instalação com dado real, registrada em `docs/auditoria/deploys/`" (NF-17, Fase 0).
2. **O schema v1 só para de crescer depois.** FATO, `:698`: "O schema v1 cresce a cada fatia, em arquivo, e congela na primeira instalação com dado real"; as Ondas 4 a 9A ainda criam tabelas. Congelar antes amarraria o schema.
3. **A NL-3.1d não passa no teste de dona:** não instala nada e não cria dado real (FATO, `:735`: "Pela Fase 0, sem dado real, o rito da L-70 não roda aqui").

A NL-3.1d entrega à NL-11.1 o mecanismo: a lista de schemas publicados, a cópia de referência do formato 1 e o teste que exige a lista quando o registro existir (DA-3.1d.14). A NL-11.1 faz o registro, põe a primeira linha na lista e leva ao Narciso a reabertura do aceite da P1 (C3). Se o líder instalar o app com dado real antes da Onda 11, por escolha dele, o marco vem para aquele dia: o main confere isso antes de entregar qualquer build para uso real (INBOX).

---

## 10. O que não consegui medir

- Morte do servidor no meio do RENAME e do DROP TABLE, nas duas famílias: a documentação diz atômico (0.3); o CI não provoca de forma determinística.
- O RENAME entre bancos com a conta de 8 privilégios: o passo 8a mede.
- A reentrância da trava e o `IS_USED_LOCK` nos 16 pares: o passo 5 mede.
- O diretório preso no MariaDB: o passo 8c mede.
- O tempo da migração com fixture realista e o da morte em cada ponto: os passos 8c, 9 e 11 medem.
- Quantas vezes um usuário recebe duas migrações em menos de 48 h, e com que frequência os dois lugares da P1 ficam ocupados.
- Se há projeto de nota fiscal em Git que migre MySQL por cópia, conferência e troca: as duas buscas não acharam, e os repositórios não foram lidos um a um (0.3).

---

## 11. Fora desta fatia, e o que vai à INBOX

Cada um ganha linha no `TODO.md` no passo 13, com o destino:

- (a) **NL-3.5 e NL-3.7:** toda escrita no banco real só pela porta `comEscritaNoBanco` (DA-3.1d.3); a recusa `migracao.em_curso` na emissão é o `emissaoDuranteMigracaoRecusada` do CISO.
- (b) **NL-3.8:** código 10 para `migracao.em_curso`, `migracao.sem_confirmacao` e banco em versão antiga no modo sem tela; `notalivre banco migrar` com confirmação no terminal (paridade).
- (c) **NL-3.6:** o script cria o `notalivre_restauro` com o charset e o collation literais de `banco_temporario.cpp` (ressalva a do Narciso, passo 0, 30/11/2026), dá os 8 privilégios a ele e ao `notalivre_restauro2` (P6) e declara reservados os prefixos `nl_ant_` e `nl_ant2_` (P1); os 8 privilégios cobrem o RENAME (medido no passo 8a).
- (d) **NL-3.3 e NL-3.4:** a implementação real do gancho `VersoesDosCofres` e a marca de coluna cifrada no catálogo; o aviso de cópia antiga (NL-I.412) usa a listagem de cópias do passo 7. Se a NL-3.3 quiser chave estrangeira no schema, a DA-3.1d.19 reabre e volta ao Narciso antes da primeira tabela com chave estrangeira. Registro (ressalva f do Narciso, passo 0, 30/11/2026): com a P1 e um cofre atrasado segurando os dois lugares, a terceira migração recebe `migracao.lugares_ocupados` sem "até quando"; a NL-3.3 trata o aviso desse caso.
- (e) **Onda 8:** a tela de confirmação da migração, com mocks antes (NF-23).
- (f) **NL-11.1:** o registro do marco, a primeira linha de `schemas_publicados.txt` e a reabertura do aceite da P1 (seção 9); e a conferência do main antes de qualquer build para uso real.
- (g) **NL-12:** as 48 h de beta e a assinatura nominal de cada versão que mude o schema, no checklist de publicação. A revisão por advogado humano que o CLO pediu (NL-I.411, item m) foi dispensada pelo líder em 30/11/2026, por AskUserQuestion, verbatim: "Dispensar"; segue só com o parecer do CLO, e o risco vai ao `AUDITORIAS.md` no passo 13, como na licença do Connector/C.
- (h) **NL-I.410:** onde mora o schema do produto, com o software-architect, antes da primeira tabela de domínio da NL-3.3.
- (i) **NL-I.416:** triagem do CTO: o gêmeo do XDG em `src/mid/composicao/emissao_cli.cpp:247-248` vai à próxima fatia que mexer nesse arquivo ou à Onda 9A, porque esta fatia não pode tocar `src/mid/composicao`.
- (j) **Fechamento da Onda 3:** o modelo do checklist da L-70 em `docs/auditoria/deploys/` com nome distinto do registro do marco (DA-3.1d.14).
- (k) **Fechado pela P8 (30/11/2026):** o mutante do segundo nome é o D20, e o do segundo lugar é o D21, os dois nesta fatia.
- (l) **Fatia própria depois da NL-3.7 (P4, 29/11/2026):** NL-I.406 ("Salvar cópia em outro lugar") e NL-I.407 ("Voltar à cópia"), núcleo e CLI, com as telas na Onda 8 por mocks (NF-23) e a reabertura do aceite da P1 do CISO lá.
- (m) **Condições do CLO sobre a NL-I.411** (passo 0, 30/11/2026, PODE GUARDAR):
  - **C1** (cofre removido pela NF-28 nunca conta como atrasado): nesta fatia, no contrato da interface `VersoesDosCofres` (DA-3.1d.10); a NL-3.3 cumpre na implementação do gancho.
  - **C2** (original e cópia fora de uso: o app não lê, não busca e não exporta deles): nesta fatia, as únicas leituras do anterior são a conferência pós-troca e a limpeza, e o anterior fica fora da cópia (DA-3.1d.16 e .18); na NL-I.407, o "Voltar à cópia" reaplica ou lista as eliminações posteriores.
  - **C3** (aviso com o prazo real; pior caso do cofre 30 dias + 48 h + 30 dias; texto do ADR-0003, regra 13, e de apagar tomador): nesta fatia, a função pura de prazo do passo 3 devolve o instante de vencimento do anterior e da cópia, que é a fonte do aviso; o texto vai à NL-3.3 e à fatia que apaga tomador (INFERÊNCIA: NL-3.4, não conferido), com a tela na Onda 8.
  - **C4** (auditoria local guarda o ato e a data de vencimento do resíduo; modelo de ROPA ao usuário): o registro na auditoria local, à NL-3.3; o modelo de ROPA, à NL-12.
  - **C5** (sem cifra nova; residual do tomador em claro na cópia e do cofre abrível com fatores antigos): nesta fatia, nenhuma cifra nova, e o residual vai ao `AUDITORIAS.md` no passo 13.
  - **Advogado humano:** dispensado pelo líder em 30/11/2026 ("Dispensar", por AskUserQuestion); o residual de seguir só com o parecer do CLO vai ao `AUDITORIAS.md` no passo 13, junto da C5.
- (n) **Recolha do resto no `notalivre_restauro2` (ressalva 2 do CISO, 01/12/2026):** o resto deixado no `notalivre_restauro2` é cópia de dado do usuário no servidor dele. Vai ao passo 6a, que lê os dois nomes de trabalho e apaga o resto pela mesma regra; a fatia não fecha sem isso (decisão 7 da ordem do passo 4). Registrado aqui e no `TODO.md` (NL-I.437) antes do G4b.
- (o) **Passo 8c (decisões do CISO, 01/12/2026):** (a) o código 3678 no MariaDB segue NÃO MEDIDO, e o 8c mede na 11.8 antes de mapear pelo número; (b) `kCodigoDoDiretorioPreso` do Mid passa a usar a constante da Foundation, como fonte única.
- (p) **R2 da revisão do CISO (01/12/2026), passo 6a:** `travar` e `destravar` de `ConexaoSqlDoApp` (`src/mid/persistencia/operacoes_copia_banco.cpp:82-112`) trocam o `if` por `switch` sem `default`, antes de existir valor novo no enum `Trava` (ordem do passo 5, seção 12, decisão 7).
- (q) **Contrato das travas para o 6a:** base, depois `nl_migrando_`, depois `nl_restauro`, sempre a mais de dentro; solta-se na ordem inversa. Ninguém toma a `nl_migrando_` sem segurar a base (ordem do passo 5, item 2.4).
- (r) **Decisão do 6c:** por qual frente a pré-troca lê a posse das travas (ordem do passo 5, seção 12, decisão 7).
- (s) **R5 da revisão do CISO (01/12/2026), NL-3.5 e NL-3.7:** teste-guarda estrutural: `INSERT`, `UPDATE`, `DELETE` e `REPLACE` em `Consulta::de` só nos arquivos listados, porque a porta `comEscritaNoBanco` hoje é só convenção.
- (t) **Pendência do passo 6a, decisão do CISO (Narciso, 01/12/2026, revisão de segurança do G5a):** as três solturas de trava, `soltarTravaDaBase` e `soltarTravaDaMigracaoEmCurso` (`src/foundation/sql/trava_da_base.cpp`) e `soltarTravaNomeada` (`src/foundation/sql/copia_restauracao_banco.cpp`), hoje ignoram o valor do `RELEASE_LOCK`. No 6a, as três passam a recusar juntas o `0` (trava de outra sessão) e o nulo (trava inexistente) com `migracao.trava_falhou`, que na porta `comEscritaNoBanco` vira `escrita.trava_nao_solta` (fecha a conexão e não repete o corpo), mantendo o erro primário quando houver. Corrigir as três juntas pela L-17. O 6a acerta também as frases da ordem do passo 5 que dizem "só o erro de SQL conta" e o comentário de `copia_restauracao_banco.cpp` junto da soltura.
- (u) **Prova de vermelho por sabotagem (L-27), para a manhã com o líder:** as linhas que nasceram verdes, `resto_com_collation_diferente` (passo 4b) e a posse pelo nome literal `nl_migrando_` no slot `travaDaMigracaoEmCursoVistaPorOutraSessao` (passo 5a). Feita em 01/12/2026, vermelha no CI 46633005960; fechada no `TODO.md` (NL-I.441). **Desvio do R6a1:** o R `df03487` já trazia a implementação real de `respostaDaSoltura` (`src/foundation/sql/trava_migracao.cpp:80-86`, no `df03487`), e não o esboço que devolve `migracao.nao_implementado`, pedido na seção 2.4 de `docs/pesquisa/onda3_NL-3.1d_ordem_passo6a.md`. Por isso o slot de unidade `respostaDaSolturaPorForma` (7 linhas) nasceu verde no CI 46645508544 (FATO: `tst_migracao_trava` passou no job nativo ubuntu26.04 desse run), e a mensagem do commit, que diz "vermelhas por asserção", está errada. A mensagem não será corrigida, porque isso exigiria force push (L-25). Decisão do CTO, pela P5 deste plano (seção 8): prova por sabotagem na branch descartável `sabotagem/NL-3.1d-6a1`, com um esboço de `respostaDaSoltura` que devolve `migracao.nao_implementado`; esperadas as 7 linhas vermelhas na primeira `QCOMPARE`. Feita em 07/12/2026: commit `c29c1ea` na branch descartável, PR #14 em rascunho, CI 47933103760; as 7 linhas de `respostaDaSolturaPorForma` ficaram vermelhas na primeira `QCOMPARE` (código `migracao.nao_implementado` contra o esperado) nos 8 jobs que rodam a suíte (nativo nas quatro distros, asan nas três e Flatpak), nenhuma verde (FATO, lido nos logs do run em 07/12/2026). O PR foi fechado sem merge e a branch apagada. APROVA do Narciso no `b1fbc71` em 07/12/2026.
- (v) **Passo 5c, antes do 6a (decisão do CTO, 01/12/2026, a ratificar pelo líder, L-15):** a transação da Foundation (`src/foundation/sql/transacao.cpp:23-33`) não se desfaz quando o corpo lança, ignora a falha do rollback e a do religar do autocommit, e não desfaz o commit que falhou; religar o autocommit com transação aberta faz COMMIT implícito no MySQL e no MariaDB. Par R5c e G5c, só Foundation: rollback em todo caminho, exceção repropagada, estado zerado e, se o rollback ou o religar falhar, a sessão é fechada e as entradas do `Executor` devolvem `sql.conexao_perdida`. O 6a espera o G5c verde; a tabela e a linha "Ordem" da seção 6 ficam para o main acertar. As três travas tomadas à mão em `src/mid/persistencia/copia_seguranca.cpp` (345-355, 575-587 e 612-617), gêmeas pela L-17, vão ao 6a com guarda RAII. Ordem: `docs/pesquisa/onda3_NL-3.1d_ordem_transacao.md`; `TODO.md`, NL-I.442.
- (w) **Ressalvas 4 e 13 do CISO na revisão da ordem do passo 6a (Narciso, 01/12/2026):** (4) o `TravaDaBase` do migrador (`src/foundation/sql/migracao_aplicacao.cpp:116`) ainda descarta o 0 e o nulo do `RELEASE_LOCK` depois do 6a1; dono, o passo 8c (decisão do CTO): soltura explícita no fim do caminho, conferida pela regra da `respostaDaSoltura`, e o destrutor só para a exceção. (13) No 6c, a frente `TrocaNoTemporario` grava `troca_em` só com `UTC_TIMESTAMP()` no próprio comando literal, nunca com `NOW()`. Ordem: `docs/pesquisa/onda3_NL-3.1d_ordem_passo6a.md`, seções 11 e 13.
- **Resolvidas nesta fatia, se o plano for aprovado:** NL-I.381 (mecanismo), NL-I.414, NL-I.415, NL-I.421, NL-I.422 a NL-I.430, NL-I.433, NL-I.434 e NL-I.436; NL-I.420 pelo D19 (P2); NL-I.411, pelo parecer do CLO de 30/11/2026, com as condições do item (m). A NL-I.406 e a NL-I.407 não se resolvem aqui (item l).
