<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 11 da NL-3.1d, harness do banco (medidas, rótulos e diretório preso)

Caetano (CTO), 01/12/2026, 05:05 UTC. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `0159d83`. Modelo de forma: a ordem do passo 1 e os adendos 1 e 2. Regime da noite de 30/11 para 01/12 (L-15): as decisões que tomei no lugar do líder estão no item 10, com o motivo, para a ratificação dele.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:devops-sre`. **Revisor**, distinto do executor (L-12): `security-engineer` (plano, seção 6, linha do passo 11), com foco no `docker exec` como root no servidor do par e no que sai para o log público do CI.

**Quando começa:** o plano (seção 6) admite no máximo 2 executores ao mesmo tempo, e os passos 2 e 3 estão rodando. Este passo começa quando um deles entregar, salvo ordem diferente do main. Os arquivos dele são disjuntos dos dois (item 1), na mesma worktree (`/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/nfse/worktrees/NL-3.1d`). Arquivo modificado que não está no seu item 1 é de outro executor: não o leia para decidir, não o reverta, não o formate.

**Leia antes,** no plano: a seção 5.3 inteira; a 5.4; a resposta do líder à P3 (seção 8); as DA-3.1d.8 e .13; a 4.1 (linha do DROP DATABASE interrompido) e a seção 10; a linha do passo 11 na seção 6, e as do 8c, 9 e 10, que vão usar o que este passo entrega. No `TODO.md`, a NL-I.421 e a NL-I.433. No código: `tools/conteiner/integracao_banco.sh`, `tools/conteiner/ctest_banco_no_conteiner.sh`, `tools/conteiner/banco/*.sh` (cada um), `tools/conteiner/autoteste_integracao_banco.sh` (molde de caso e o docker de mentira), `tools/conteiner/matriz_banco.txt`, `tools/ci/banco/resumo.sh` e o job `banco` em `.github/workflows/ci.yml` (matriz com `pares:` e `slots:` por distro; harness, fim dos logs e resumo). `tests/integracao/banco/tst_copia_banco.cpp:1214` imprime a `NL-COPIA-MEDIDA`. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (em especial `DEPLOY_CHECKLIST.md` e `TESTES.md`).

**O que este passo resolve:**
- **NL-I.421:** a linha `NL-COPIA-MEDIDA` (e, a partir do 8c, a `NL-MIGRACAO-MEDIDA`) não chega ao log do CI: o harness só leva o resumo e as linhas de falha.
- **P3, resposta do líder de 29/11/2026, verbatim:** "Morte nos 16, fixture grande em 2 (Recomendado)". A fixture realista roda só em 2 pares, e o job `banco` exige hoje um número só de slots por distro, sem pular slot (pulado é vermelho).
- **R1 do CISO (NL-I.433) e P6:** o slot `diretorioPresoPassaAoSegundoNome` do 8c precisa do diretório do banco de trabalho criado no servidor, fora do dicionário, como root do contêiner do servidor. Só o host alcança o servidor como root: o executor roda como 1000:1000, na rede do servidor, e não vê a pasta de dados dele. Com o diretório presente durante a rodada normal, todo slot que usa o banco de trabalho cairia.

**Leis que disparam:** NF-04 (o CI é o portão); NF-05 (nada a baixar); NF-07 (um pesado por vez, na trava); NF-09; NF-10 (SPDX em arquivo novo); NF-18 (texto das linhas e das PARADAs); NF-32 (um arquivo por assunto, com os nomes do item 1); NF-33; L-35; L-36 e L-40 (portão novo só conta depois de visto vermelho); L-43 (a medida não tem limite); L-45 (sem `tail` nem `grep -c` em conferência); L-53. **Não disparam, conferidas:** NF-12 (nada de mutação muda); NF-14 (nenhum workflow de PR muda); NF-26 (nenhum portão de sanitizer muda).

## 1. Arquivos

**Pode tocar (e só estes):**
- `tools/conteiner/integracao_banco.sh`: orquestra as rodadas por par (item 2.3) e as conferências.
- `tools/conteiner/ctest_banco_no_conteiner.sh`: recebe o filtro de rótulo e imprime a linha de rótulos (item 2.2).
- `tools/conteiner/banco/executor.sh`: passa o filtro ao contêiner do executor.
- `tools/conteiner/banco/pids.sh`: uma linha `NL-PIDS` por rodada do executor, e não mais uma por par.
- `tools/conteiner/banco/listas.sh`: a leitura da lista de pares da fixture.
- `tools/conteiner/banco/linhas.sh`: as linhas novas do harness (só imprimem).
- `tools/conteiner/banco/medida.sh` (novo, assunto: linhas de medida): extrai, confere o formato e conta.
- `tools/conteiner/banco/preso.sh` (novo, assunto: diretório preso): cria o diretório no servidor do par.
- `tools/conteiner/pares_fixture_realista.txt` (novo): a lista do item 2.1.
- `tools/conteiner/autoteste_integracao_banco.sh`: os casos novos do item 3, com o docker de mentira estendido.

Os dois `.sh` novos seguem o molde de `banco/`: cabeçalho SPDX, recusa de execução direta ("carregado por ponto"), funções `nl_banco_*`.

**Não pode tocar:**
- `.github/workflows/ci.yml`, inclusive os `slots:` e os `pares:` do job `banco`: os passos 4 e 5 mudam os `slots:` no mesmo arquivo. Se este passo precisar do `ci.yml`, volta ao CTO antes.
- `tools/ci/banco/resumo.sh` e os outros de `tools/ci/**` (com a lista do item 2.1, o `n_por_par` continua igual dentro de cada distro, e o resumo não muda).
- `tests/**`, inclusive `tests/integracao/banco/CMakeLists.txt`: os rótulos entram nos testes pelos passos 8c, 9 e 10, pelo contrato do item 2.2.
- `src/**`, os `CMakeLists.txt`, `CMakePresets.json`.
- `tests/funcoes_esperadas_por_distro.txt`, `flatpak/piso_suite.txt`, `tools/conteiner/piso_testes.txt`, `tools/conteiner/piso_portoes.txt`, `tools/conteiner/lista_portoes.txt`, `tools/mutacao/**`.
- `tools/conteiner/matriz_banco.txt` e `servidores_banco.txt`.
- `TODO.md`, o plano, as ordens, `AUDITORIAS.md`, e a lista "Proibido tocar" do plano, seção 6.

Arquivo fora desta lista que precise mudar volta ao CTO antes de ser tocado.

## 2. Comportamento

### 2.1 Os 2 pares da fixture realista

`tools/conteiner/pares_fixture_realista.txt`, no formato de `matriz_banco.txt` (distro e nome, comentário com `#`), com:

```
ubuntu26.04 mysql84
ubuntu26.04 mariadb118
```

Conferências do harness, antes do primeiro par, com PARADA e `NL-RC=2`:
- toda linha da lista é um par de `matriz_banco.txt`;
- em cada distro, ou todos os pares estão na lista, ou nenhum. Motivo: o `slots:` do `ci.yml` é um número por distro, e o `n_por_par` tem de ser o mesmo em todos os pares da distro.

### 2.2 Contrato dos rótulos e das linhas (os passos 8c, 9 e 10 o seguem; esta ordem é a fonte)

**Rótulos de CTest:**
- `banco_fixture_realista`: roda só nos pares da lista.
- `banco_preso_primeiro`: roda só na rodada em que o harness deixou preso o diretório do `notalivre_restauro`.
- `banco_preso_os_dois`: roda só na rodada em que o harness deixou presos os dois, `notalivre_restauro` e `notalivre_restauro2`.

**Linha de rótulos,** impressa pelo `ctest_banco_no_conteiner.sh` na primeira rodada, antes do ctest, contada por `ctest --preset <preset> -N -L <regex>` dentro do contêiner:

```
NL-BANCO-ROTULOS fixture=<n> preso_primeiro=<n> preso_os_dois=<n>
```

**Linhas de medida que os testes imprimem por `qInfo`** (só números, nenhum nome, caminho, SHA-256 ou valor; DA-3.1d.15):

```
NL-COPIA-MEDIDA tempo_ms=<inteiro> bytes=<inteiro> pico_kib=<inteiro>
NL-MIGRACAO-MEDIDA tempo_ms=<inteiro> bytes=<inteiro> pico_kib=<inteiro>
```

### 2.3 Rodadas por par

O ctest aceita `-L` e `-LE` com expressão regular sobre os rótulos, e `-N` lista sem rodar (documentação do CTest, `ctest(1)`, lida em 01/12/2026: https://cmake.org/cmake/help/latest/manual/ctest.1.html).

1. **Rodada normal**, como hoje, com `--no-tests=error`, excluindo `^banco_preso_` e, se o par não está na lista, também `^banco_fixture_realista$`. Ela imprime a linha de rótulos.
2. **Rodada do primeiro preso**, só se `preso_primeiro` for maior que 0. O harness, no servidor do par, pela conta root que já usa (`nl_banco_cliente`): `DROP DATABASE IF EXISTS notalivre_restauro`; lê `SELECT @@datadir`; cria, com `docker exec -u 0`, o diretório `<datadir>/notalivre_restauro`, dono `mysql:mysql`. O nome é literal do script, nunca vem de teste nem de log. Depois imprime `NL-BANCO-PRESO par=<d>/<s> fase=primeiro visivel_como_banco=<sim|nao>`, lido de `SHOW DATABASES` como root. É a medida do MariaDB que o CISO pediu na R1: o diretório aparece ou não como banco vazio. Então roda o ctest com `-L '^banco_preso_primeiro$'`.
3. **Rodada dos dois presos**, só se `preso_os_dois` for maior que 0: o mesmo para o `notalivre_restauro2`, com o primeiro ainda preso, `fase=os_dois`, e o ctest com `-L '^banco_preso_os_dois$'`.
4. Rodada com zero testes não sobe contêiner nem cria diretório. Ela imprime `NL-BANCO-FASE par=<d>/<s> fase=<primeiro|os_dois> testes=0`.

O servidor sobe com `--rm` e sem volume de dados (`tools/conteiner/banco/servidor.sh:20`, FATO): o diretório morre com o contêiner, no `nl_banco_parar` do fim do par. **Nenhum `rm` é preciso nem permitido** (L-53). Se o executor achar volume de dados em algum servidor, para e volta ao CTO.

### 2.4 Contagens e conferências do par, somadas sobre as rodadas

- `encontrados` é a soma dos "out of N" de cada rodada. Hoje é o último do log do par, e só serve para uma rodada.
- `NL-TLS` e `NL-CONECTOR`: a soma tem de ser igual a `encontrados`, como hoje por rodada.
- `NL-PIDS`: exatamente uma por rodada que subiu o executor.
- O junitxml (`integracao.banco.*.xml`, um por teste) se acumula entre as rodadas do mesmo par. A limpeza continua só antes do par, e `analisados` igual a `encontrados`.
- **Medida:**
  - todo par tem pelo menos uma `NL-COPIA-MEDIDA`, senão `PARADA: medida da cópia ausente (par <d>/<s>)`;
  - par fora da lista tem zero `NL-MIGRACAO-MEDIDA`, senão PARADA;
  - par da lista tem tantas `NL-MIGRACAO-MEDIDA` quanto o `fixture=` da linha de rótulos, senão PARADA.
- **Âncora das linhas de medida:** o prefixo do ctest `--verbose` e do QTest, como na `NL-TLS`, aceitando também o slot com linha de dados: `Classe::slot()` ou `Classe::slot(linha)`. A reimpressão sem número do `--output-on-failure` não conta.
- **Ao log do CI, que é público,** vai uma linha por medida, `NL-BANCO-MEDIDA par=<d>/<s> <linha>`, só se a linha casar inteira com o formato do item 2.2 (lista branca de campos e só dígitos). Linha que não casa não vai ao log e dá `PARADA: linha de medida fora do formato (par <d>/<s>)`.
- A conferência de senha no log do par (`nl_banco_conferir_senha_fora`) continua como está, sobre o log inteiro.

## 3. Teste: casos novos no `autoteste_integracao_banco.sh`

O harness é ferramenta do CI, e o autoteste dele já existe (30 casos, docker de mentira, sem contêiner). As regras novas entram como casos nele, no molde dos de hoje (`executar_caso` e `executar_verde`), sem script novo de verificação. Cada caso exige o trecho exato da saída ou do `docker.log` do de mentira, e o rc:

1. `medida da cópia ausente reprova`: o par sem `NL-COPIA-MEDIDA` dá a PARADA do item 2.4.
2. `medida de slot com linha de dados chega ao log`: `Classe::slot(linha) NL-COPIA-MEDIDA ...` vira `NL-BANCO-MEDIDA`.
3. `medida fora do formato reprova e não vai ao log`: um campo a mais (por exemplo `caminho=/x`) dá PARADA, e o texto do campo não aparece na saída.
4. `par fora da lista exclui a fixture`: no `docker.log`, o ctest do fedora45 leva a exclusão de `banco_fixture_realista`, e o do ubuntu26.04 não.
5. `migração medida fora da lista reprova`: par fora da lista com uma `NL-MIGRACAO-MEDIDA` dá PARADA.
6. `lista com par fora da matriz reprova` e 7. `lista que divide uma distro reprova`: a lista é passada por uma variável só do autoteste, sem tocar o arquivo versionado.
8. `fase sem testes não cria diretório`: `preso_primeiro=0`, sem `docker exec -u 0` no log, e a linha `testes=0`.
9. `fase do preso roda depois da normal`: `preso_primeiro=1`. No `docker.log`, nesta ordem: o ctest da rodada normal, o `DROP DATABASE IF EXISTS notalivre_restauro`, o `mkdir` por `docker exec -u 0` e o ctest com `-L '^banco_preso_primeiro$'`. Na saída: `encontrados` somado, duas `NL-PIDS` aceitas e a linha `NL-BANCO-PRESO`.
10. `os dois presos depois do primeiro`: o mesmo para `os_dois`, com o primeiro diretório criado antes do segundo.

Os 30 casos de hoje continuam verdes; o cabeçalho do autoteste ganha a lista nova e a conta.

## 4. Estados R e G

- **R:** os 10 casos novos e o docker de mentira estendido, sem mudar o harness. **Esperado no CI do R:** no passo do autoteste do harness, os 10 vermelhos (cada um pelo trecho que falta) e os 30 de hoje verdes. Os jobs `banco` ficam como hoje.
- **G:** o harness. **Esperado no CI do G:** os 40 casos verdes; nos 16 pares, a `NL-BANCO-MEDIDA` com a `NL-COPIA-MEDIDA` de cada par; a `NL-BANCO-ROTULOS` com `fixture=0 preso_primeiro=0 preso_os_dois=0`; as duas `NL-BANCO-FASE ... testes=0` por par; o resumo verde com os `slots:` de hoje (64), sem mudança no `ci.yml`.
- **Prova que fica para o 8c (NÃO MEDIDO neste passo):** não existe ainda teste com os três rótulos. A criação real do diretório, a linha `visivel_como_banco` nas duas famílias e a contagem própria do ubuntu26.04 aparecem no run do 8c, que muda o `slots:` desse job. Este passo prova o mecanismo pelos casos do item 3.

## 5. Ordem de commit

- O executor **não commita**. Deixa a worktree no G e as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo11-R/` e `/var/tmp/builds/claude-1000/nl3-1d-passo11-G/`, com a árvore espelhada só dos arquivos do item 1.
- O main commita o R11 e o G11 em seguida um do outro, nunca no meio do par R e G de outro passo: um R11 vermelho entre o R2 e o G2, por exemplo, deixaria vermelho o run do G2.

## 6. Execução (trabalho pesado)

- O autoteste roda no host, sem contêiner (o docker é de mentira), dentro de `~/.claude/bin/pesado --teto 30 -- bash tools/conteiner/autoteste_integracao_banco.sh`, esperando na trava (NF-07, L-11): uma vez no R (os 10 vermelhos) e uma vez no G (os 40 verdes). As saídas vão em `/var/tmp/builds/claude-1000/nl3-1d-passo11-R.log` e `-G.log`.
- `bash -n` e o `shellcheck` que o projeto já usa, se estiver no host, em cada script mudado, também dentro da trava.
- **Não roda:** o harness de verdade, contêiner de servidor, build, CTest nem mutante. O CI é o portão.

## 7. Pronto

- As duas pastas, R e G, e os dois logs do item 6.
- Depois dos pushes do main: o vermelho do R11 e o verde do G11 no log do CI, com as linhas do item 4 em cada um dos 16 pares, citadas por par.

## 8. Proibições

- Sem tocar arquivo fora do item 1, e sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` ou `commit`: a worktree é compartilhada com outros executores.
- Sem `rm`, `rm -rf`, `find -delete` ou `docker volume rm` no servidor ou no host para o diretório preso (L-53): ele morre com o contêiner.
- Sem `docker exec -u 0` fora da criação do item 2.3, e sem nome de banco que não seja um dos dois literais do script.
- Sem pular teste (`pulados` maior que 0 é vermelho): a seleção é por rótulo, nunca por skip.
- Sem levar ao log do CI linha de teste que não case com o formato do item 2.2.
- Sem limite de tempo ou memória na medida (L-43): o harness só leva a linha.
- Sem `tail` nem `grep -c` em conferência (L-45): conte com `awk` ou com `grep` e `wc -l`, como o harness já faz.
- Sem baixar nada (NF-05).
- Sem travessão nem meia-risca em script, comentário ou mensagem.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 9. Fontes conferidas (NF-25)

- CTest, `-L` e `-LE` por expressão regular, `-N` e `--no-tests=error`: https://cmake.org/cmake/help/latest/manual/ctest.1.html (lida em 01/12/2026). O `-L` repetido é E lógico.
- MySQL, CREATE do banco com o diretório já presente (`ER_SCHEMA_DIR_EXISTS`): bug 98083 e a correção do bug 86282, citados no plano, seção 0.3. No MariaDB, o diretório que sobra aparece como banco vazio (INFERÊNCIA do plano; a linha `visivel_como_banco` mede).
- Servidor sem volume de dados: `tools/conteiner/banco/servidor.sh:20` (FATO, `docker run ... --rm` sem `-v` de dados).

## 10. Decisões do CTO nesta ordem (L-15, para ratificação)

1. **Os "2" da resposta do líder à P3 ("fixture grande em 2") são os dois pares do job ubuntu26.04: `ubuntu26.04 mysql84` e `ubuntu26.04 mariadb118`.** Motivo: são os dois servidores da NF-17 (MySQL 8.4 e MariaDB 11.8), e o ubuntu26.04 é a única distro cuja matriz tem exatamente esses dois. Assim, o `slots:` por distro do `ci.yml` continua valendo sem contagem por par, e só o job do ubuntu26.04 muda de número no 8c. A outra leitura possível, os 8 pares com esses dois servidores nas quatro distros, quebraria a contagem por distro (fedora45, mint22.3 e manjaro misturam pares) e levaria a fixture grande a 8 pares, não a 2. Se o líder quiser outros dois pares, muda só a lista.
2. **Seleção por rótulo e rodadas separadas para o diretório preso,** em vez de um teste que cria o diretório. Motivo: o executor não alcança a pasta de dados do servidor nem é root nela, e o diretório presente na rodada normal derrubaria os outros slots.
3. **Lista branca de formato para o que sai ao log público.** Motivo: a linha de medida vem de código de teste, e o log do CI é público.
4. **O contrato dos rótulos e das linhas (item 2.2) nasce aqui** e as ordens do 8c, 9 e 10 o citam. Motivo: o passo 11 vem antes deles, e o harness precisa dos nomes fixos.

A decisão 1 aplica a resposta da P3 sem mudar o que ela diz. Nenhuma decisão reabre P1 a P8.

## 11. O que devolve

Relatório em até 5 linhas: as duas pastas, os dois logs, os casos (vermelhos no R e verdes no G), os arquivos tocados e os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo11.md`, com uma seção de desvios.
