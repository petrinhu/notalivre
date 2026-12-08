<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 2 da NL-3.1d, regra de preservação depois de migrar

Caetano (CTO), 01/12/2026, 05:05 UTC. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `0159d83`. Modelo de forma: a ordem do passo 1 e os adendos 1 e 2. Regime da noite de 30/11 para 01/12 (L-15): as decisões que tomei no lugar do líder estão no item 10, com o motivo, para a ratificação dele.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer`. **Revisor**, distinto do executor (L-12): `security-engineer` (plano, seção 6, linha do passo 2).

**Corre ao mesmo tempo que o passo 3**, por outro executor, na mesma worktree (`/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/nfse/worktrees/NL-3.1d`). Os arquivos dos dois são disjuntos (item 1). Arquivo modificado que não está no seu item 1 é do outro executor: não o leia para decidir, não o reverta, não o formate.

**Leia antes,** no plano: a seção 1 (passos 9 e 10 do fluxo); a DA-3.1d.6 inteira; a DA-3.1d.4 e a .10; a linha de `tst_copia_preservacao` na seção 5.2; a 5.4 (pisos); a 4.3 (os mutantes D3 e D4); a linha do passo 2 na seção 6. No código: `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h` (tipos `EntradaCatalogo`, `ColunaCatalogo`, `ParVersoes`, `catalogoDaVersao`, `entradaMigracoes`, `detalhe::erroCopia`), `parametro.h` (`Valor`, `Linha`, `Linhas`, `Nulo`), `migracao.h` (`Migracao`), `copia_migracoes.cpp:91-108` (colunas da `nl_migracao`) e `migracao_aplicacao.cpp:78-94` (o migrador grava a `descricao` do catálogo em UTF-8 e o `sucesso` 1). O detalhe do passo 1, com o caminho da compilação à mão, está em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md`. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/`.

**Leis que disparam:**
- NF-02: só `src/foundation/sql`; nenhum diretório novo, nenhum `#include` do Mid.
- NF-03: nomes em português e `std::expected` com o código de erro.
- NF-04: o CI do SHA empurrado é o portão.
- NF-07: um pesado por vez, na trava (item 7).
- NF-09: entrega com evidência.
- NF-10: SPDX em arquivo novo.
- NF-18: texto de erro fixo, sem nome de tabela, coluna ou valor.
- NF-19: a coluna de dinheiro é `qint64`, comparada como inteiro, nunca convertida para ponto flutuante.
- NF-32: uma função, um assunto; um arquivo por assunto, com os nomes do item 1.
- NF-33: o teste nasce vermelho.
- NF-34 (c): nenhum SQL nasce aqui; a regra só lê valores.
- L-35, L-36, L-45.

## 1. Arquivos

**Pode tocar (e só estes):**
- `src/foundation/sql/include/nl/foundation/sql/copia_preservacao.h` (novo): os tipos e as três funções do item 2.
- `src/foundation/sql/copia_preservacao.cpp` (novo): o plano por tabela e a conferência da página (assunto: preservar as tabelas do catálogo).
- `src/foundation/sql/copia_preservacao_nl_migracao.cpp` (novo): a regra própria da `nl_migracao` (assunto: preservar o histórico do schema).
- `src/foundation/sql/CMakeLists.txt`: só as duas linhas dos `.cpp` novos na lista do `nl_foundation_sql`.
- `tests/unit/foundation/sql/tst_copia_preservacao.cpp` (novo).
- `tests/unit/foundation/sql/CMakeLists.txt`: só o bloco do executável novo, no molde do `tst_copia_catalogo` (executável inteiro, um teste no CTest, com `FAIL_REGULAR_EXPRESSION "FAIL!"`).
- No G, e só no G: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt` (item 6). O passo 2 é o dono desses dois arquivos nesta rodada; o passo 3 não os toca.

**Não pode tocar:**
- `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h` e todo `.cpp` existente de `src/foundation/sql` (o passo 3 compila contra o `copia_catalogo.h` ao mesmo tempo, e `copia_catalogo.cpp`, `copia_migracoes.cpp` e `copia_estrutura.cpp` têm âncoras do `tools/mutacao/mutante_copia.sh`).
- `src/mid/**`, `src/mid/persistencia/CMakeLists.txt`, `tests/unit/mid/**`: são do passo 3 ou de passos seguintes.
- `tools/mutacao/mutante_copia.sh`: o passo não muda arquivo ancorado, então nenhuma âncora se move.
- `tools/conteiner/piso_testes.txt` (piso por baixo; a conciliação é do passo 12a), `tools/conteiner/**`, `tools/ci/**`: são do passo 11.
- `.github/workflows/ci.yml`, os `slots:` do job `banco`, `tests/integracao/**`.
- `TODO.md`, o plano, as ordens, `AUDITORIAS.md`.
- Os arquivos da lista "Proibido tocar" do plano, seção 6.

Arquivo fora desta lista que precise mudar volta ao CTO antes de ser tocado.

## 2. Comportamento

Tudo é função pura: recebe linhas já lidas e devolve a decisão. Quem lê o banco real numa transação nova, depois da migração do temporário (ressalva c do Narciso), é o passo 6b; aqui não há SQL, conexão nem leitura.

### 2.1 Tipos e assinaturas, em `copia_preservacao.h` (namespace `nl::foundation::sql`)

```cpp
/// Padrão de uma coluna que só existe na versão N (DA-3.1d.6). Quem tem o catálogo o declara: o teste agora, o Mid no 6b.
struct PadraoDaColunaNova {
    QByteArrayView tabela;
    QByteArrayView coluna;
    Valor padrao;
};

/// Como a tabela é conferida: nas duas versões, ou só em N (tem de estar vazia).
enum class ComparacaoDaTabela { EmKEEmN, SoEmN };

/// Regra de uma tabela de cat(N), já resolvida contra cat(k). A nl_migracao não entra aqui (regra própria).
struct PreservacaoDaTabela {
    QByteArray tabela;
    ComparacaoDaTabela comparacao = ComparacaoDaTabela::EmKEEmN;
    qsizetype colunasEmK = 0;                          // tamanho da linha lida do real
    std::vector<std::optional<qsizetype>> origem;      // por coluna de N, na ordem de cat(N): a posição em k, ou vazio se nova
    std::vector<Valor> padrao;                         // por coluna de N; vale só onde a origem é vazia
};

[[nodiscard]] std::expected<std::vector<PreservacaoDaTabela>, nl::base::Erro> planoDePreservacao(
    std::span<const EntradaCatalogo> catalogo, ParVersoes par, std::span<const PadraoDaColunaNova> padroes);

[[nodiscard]] std::expected<void, nl::base::Erro> conferirPaginaPreservada(
    const PreservacaoDaTabela& regra, const Linhas& real, const Linhas& temporario);

[[nodiscard]] std::expected<void, nl::base::Erro> conferirNlMigracaoPreservada(
    ParVersoes par, std::span<const Migracao> catalogo, const Linhas& real, const Linhas& temporario);
```

O executor pode acrescentar átomos privados nos `.cpp` (namespace anônimo). Não muda estas assinaturas sem voltar ao CTO.

**Por que página, e não tabela inteira:** a cópia lê e compara por página (DA-3.1c.33), e o 6b vai ler o real e o temporário em páginas do mesmo tamanho, pela chave primária. A mesma função serve à página e, no teste, à tabela inteira como uma página só. Uma linha a mais ou a menos aparece como páginas de tamanhos diferentes, inclusive na última, em que um lado volta vazio.

### 2.2 `planoDePreservacao`

1. Lê cat(k) e cat(N) por `catalogoDaVersao`; o erro dela volta como está.
2. Para cada tabela de cat(N), na ordem de cat(N), menos a `nl_migracao` (nome igual ao de `entradaMigracoes().tabela`):
   - se a tabela existe em cat(k): `EmKEEmN`. A chave primária (nomes, na ordem) tem de ser igual nas duas versões. Coluna de mesmo nome tem de ter o mesmo `TipoColunaCopia`. Senão, `migracao.mudanca_nao_suportada`. Coluna só em N exige exatamente um `PadraoDaColunaNova` daquela tabela e coluna; sem ele, `copia.catalogo_invalido` (`detalhe::catalogoInvalido()`). Coluna só em k não entra na regra: fica no anterior.
   - se não existe em cat(k): `SoEmN`, sem padrão.
3. Tabela só em cat(k) não entra no plano: fica nas `nl_ant_` pelo prazo da DA-3.1d.9.
4. Todo `PadraoDaColunaNova` tem de casar com uma coluna só em N de uma tabela `EmKEEmN`; padrão que sobra, ou repetido, recusa com `copia.catalogo_invalido` (lista fechada, como os literais do passo 1).

A coluna cifrada não é reconferida aqui: a `validarCatalogo` já recusa a migração que a remove (DA-3.1d.10), e o 6a a chama antes. O ramo "com o gancho dos cofres" da DA-3.1d.6 não tem como acontecer nesta fatia (item 10, decisão 3).

### 2.3 `conferirPaginaPreservada`

Na ordem, cada regra numa linha própria do código (o passo 12b ancora o D3 e o D4 por contagem exata de uma linha):
1. `SoEmN`: a página do temporário tem de estar vazia; senão, `migracao.preservacao_divergente`.
2. `real.size()` diferente de `temporario.size()`: `migracao.preservacao_divergente` (alvo do D4).
3. Para cada linha i do temporário: `real[i].size()` igual a `colunasEmK` e `temporario[i].size()` igual a `origem.size()`; senão, divergente.
4. Para cada coluna j de N: o esperado é `real[i][*origem[j]]` ou, se a origem é vazia, `padrao[j]`. Se o valor do temporário não for o mesmo valor que o esperado, `migracao.preservacao_divergente` (alvo do D3).

**Mesmo valor** é um átomo próprio: mesma alternativa do `Valor` e mesmo conteúdo. `Nulo` com `Nulo` é igual (o `Nulo` não tem `operator==`; não mexa em `parametro.h`, compare a alternativa). `qint64` por igualdade de inteiro; `QByteArray` byte a byte; `QDate` por igualdade. Nenhuma conversão para `double`, nem para texto (NF-19).

### 2.4 `conferirNlMigracaoPreservada` (DA-3.1d.6, regra própria)

As posições das cinco colunas (versao, descricao, checksum, aplicada_em, sucesso) saem de `entradaMigracoes().colunas`, pelo nome, nunca por índice escrito à mão.
1. `real.size()` igual a k e `temporario.size()` igual a N; senão, `migracao.preservacao_divergente`.
2. Linhas 1 a k: o temporário igual ao real, coluna a coluna, pelo mesmo átomo de valor, `aplicada_em` inclusive (byte a byte).
3. Linhas k+1 a N: `versao` igual ao índice da linha mais 1; `descricao` igual a `catalogo[i].descricao.toUtf8()`; `checksum` igual a `catalogo[i].checksum`; `sucesso` igual a 1; `aplicada_em` livre.
4. Divergência em qualquer ponto: `migracao.preservacao_divergente`.

O catálogo chega conferido por `catalogoDe` (sequência 1 a N, checksums); esta função não o reconfere.

### 2.5 Códigos

- `migracao.preservacao_divergente`: "a cópia migrada não preserva as linhas do banco".
- `migracao.mudanca_nao_suportada`: "a migração muda o tipo ou a chave de uma tabela, o que esta versão não suporta".
- Os dois por `detalhe::erroCopia`, com texto fixo (NF-18). Os demais códigos são os que já existem (`copia.catalogo_invalido`, `copia.versao_fora_do_catalogo`).

## 3. Testes, em `tst_copia_preservacao.cpp` (8 slots, os nomes da seção 5.2)

**Forma de cada linha (lições do passo 1):**
- Um auxiliar do teste junta o plano e a página e devolve um texto só: o código do primeiro erro, ou `<ok>`, ou `<sem regra>` se a tabela pedida não estiver no plano. Cada linha de dados termina em **uma única** `QCOMPARE` desse texto contra o esperado. Nada de `QVERIFY` antes dela: a linha FAIL! que o 12b espera é "Compared values are not the same".
- Nomes de linha em ASCII, sem acento nem vírgula (L-45).
- O esperado é sempre exato: o código inteiro, ou `<ok>`.

**Catálogo de teste, coerente com as linhas (lição vi), escrito no próprio teste com literais `Consulta::de` como o `tst_copia_catalogo` faz:**
- `tabela_a`, versão 1 a 1: `id` Inteiro (chave), `nome` Texto, `dados` Bytes, `valor_centavos` Inteiro, `emitida_em` Data, `antiga` Texto.
- `tabela_a`, versão 2 a 2: `id` (chave), `nome`, `dados`, `valor_centavos`, `emitida_em`, e as novas `obs` Texto, `nivel` Inteiro, `apelido` Texto.
- `tabela_c`, versão 1 a 1 (só em k).
- `tabela_n`, versão 2 a 2 (só em N): `id` (chave), `nome`.
- `entradaMigracoes()`.
- Par (1, 2). Padrões: (`tabela_a`, `obs`, texto vazio), (`tabela_a`, `nivel`, 0), (`tabela_a`, `apelido`, `Nulo`).

Toda linha `<ok>` roda com esse catálogo, que tem a `tabela_c` só em k e a coluna `antiga` só em k: um G que exigisse a tabela ou a coluna em N ficaria vermelho. É a prova da cláusula "coluna ou tabela só em k" da DA-3.1d.6.

**Slots e linhas** (real e temporário da `tabela_a`, salvo onde se diz outra):
- `linhasIguaisAprovam`: `uma_linha`, `varias_linhas`, `paginas_vazias`, `dinheiro_nos_extremos` (`valor_centavos` em `INT64_MIN` e `INT64_MAX`). Todas `<ok>`.
- `valorAlteradoPelaMigracaoReprova` (D3, linha `coluna_em_claro`, a primeira): `coluna_em_claro` ("Ana" para "Ana "), `coluna_de_bytes` (um byte trocado), `inteiro_de_dinheiro` (9007199254740993 no real, 9007199254740992 no temporário: iguais em `double`, diferentes em `int64`), `nulo_virou_valor` (`nome` nulo para texto vazio), `data` (um dia a mais). Todas `migracao.preservacao_divergente`.
- `linhaAMaisOuAMenosReprova` (D4, linha `linha_a_menos_no_temporario`, que vem primeiro): `linha_a_menos_no_temporario`, `linha_a_mais_no_temporario`, `chave_trocada` (mesma contagem, um `id` diferente). Todas divergentes.
- `colunaNovaComPadraoAprova`: `texto_inteiro_e_nulo` (uma linha com os três padrões), `varias_linhas`. `<ok>`.
- `colunaNovaForaDoPadraoReprova`: `texto_diferente_do_padrao` (`obs` "x"), `nulo_no_lugar_de_zero` (`nivel` nulo), `texto_no_lugar_de_nulo` (`apelido` vazio): divergente. `sem_padrao_declarado` (sem o padrão de `obs`) e `padrao_sem_coluna_nova` (mais um padrão para `tabela_a.nome`): `copia.catalogo_invalido`.
- `tabelaNovaComLinhaReprova` (`tabela_n`): `com_uma_linha`, divergente; `vazia_aprova`, `<ok>`.
- `mudancaDeTipoRecusada`, cada linha com o catálogo dela: `inteiro_para_texto` (`valor_centavos` Texto em N), `bytes_para_texto` (`dados` Texto em N), `chave_primaria_mudou` (chave `id, nome` em N). Todas `migracao.mudanca_nao_suportada`.
- `nlMigracaoGanhaSoAsLinhasDoCatalogo`, com par (1, 3) e um catálogo de três `Migracao` (descrições "a", "b" e "c"; checksums de 32 bytes distintos, que a regra só compara): `linhas_novas_do_catalogo` (`<ok>`, com `aplicada_em` diferente nas novas), `linha_antiga_mudada` (checksum da linha 1), `linha_antiga_com_aplicada_em_mudado`, `linha_nova_com_checksum_errado`, `linha_nova_com_sucesso_zero`, `linha_nova_com_descricao_errada`, `linha_a_mais_fora_do_catalogo` (versão 4 no temporário), `linha_nova_faltando` (temporário só até a 2). Todas, menos a primeira, `migracao.preservacao_divergente`.

São 32 linhas, nenhum slot sem dados.

## 4. Estados R e G

- **R:** o cabeçalho com os tipos e as assinaturas do item 2.1; os dois `.cpp` com esboços que devolvem `migracao.nao_implementado` (texto fixo); as linhas do CMake; o teste completo. Parâmetros sem uso por `static_cast<void>`, nada sem uso (`-Werror`).
  - **Esperado no CI do R:** as 32 linhas vermelhas pela `QCOMPARE` (nenhuma espera `migracao.nao_implementado`). Os portões de contagem também ficam vermelhos, porque os números só mudam no G: no job nativo, o `pulos_testes` mede funções a mais; no Flatpak, o `suite_flatpak` para antes de rodar, com um teste acima do piso. É o esperado e vai no relatório.
- **G:** o código; as 32 linhas verdes; os números do item 6.
- Se alguma linha nascer verde no R, liste-a: a prova de vermelho dela segue a P5 (item 9).

## 5. Ordem de commit e espera entre os passos 2 e 3

- O executor **não commita**. Deixa a worktree no G e as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo2-R/` e `/var/tmp/builds/claude-1000/nl3-1d-passo2-G/`, com a árvore espelhada só dos arquivos do item 1.
- O main commita e empurra nesta ordem: **R2, G2, R3, G3**. Motivo: o run de cada G tem de ficar verde, e um R3 já commitado deixaria vermelho o run do G2.
- O passo 3 escreve os números dele sobre os do G2, depois que o main commitar o G2 (ordem do passo 3, item 6). Por isso os dois arquivos de contagem são só deste passo nesta rodada.

## 6. Pisos (5.4), no G

- `tests/funcoes_esperadas_por_distro.txt`: o executável inteiro, sem guarda `NL_FLATPAK_BUILD`, soma funções sem linha mais linhas mais 2 (regra do cabeçalho do arquivo). Estimativa: 0 + 32 + 2 = 34. Nativo, nas quatro distros: 2268 para 2302. Flatpak: 1986 para 2020. Confira contando o arquivo do teste por script (Python, `texto.count` ou parse do `_data`), não à mão, e escreva o parágrafo no molde do passo 1, com "ESTIMADO; o próximo run mede".
- `flatpak/piso_suite.txt`: mais 1 entrada de CTest, 485 para 486, com a linha de comentário.
- Se o run divergir, o main manda corrigir pelo medido no commit seguinte.

## 7. Compilação e execução (trabalho pesado)

- Toda compilação e toda execução de teste no host rodam dentro de `~/.claude/bin/pesado --teto 30 -- <comando>`, esperando na trava (NF-07, L-11). Nunca fora dela, nem para um binário de 3 ms: no passo 1, a rodada fora da trava foi desvio.
- O configure do CMake não conclui no host (Connector/C ausente, NF-05: não instale nada). Use o caminho do passo 1: `g++ -std=c++23 -c` com `-O2` e de novo com `-O3`, `-Wall -Wextra -Wpedantic -Werror`, um arquivo por vez. O `-Wno-sfinae-incomplete` só para o aviso dos cabeçalhos do Qt do host, com a linha do aviso no relatório.
- Compile: os dois `.cpp` novos e o teste, em `-O2` e `-O3`.
- Linke e rode o `tst_copia_preservacao` no host (sem janela, NF-04), com o moc, numa pasta própria `/var/tmp/builds/claude-1000/nl3-1d-passo2-build/`, uma vez no R (todas vermelhas, cada uma pela `QCOMPARE`) e uma vez no G (todas verdes). Grave as duas saídas em `/var/tmp/builds/claude-1000/nl3-1d-passo2-R.log` e `-G.log`.
- **Não roda:** build completo, CTest, contêiner, mutante. O CI é o portão.

## 8. Pronto

- As duas pastas, R e G, e os dois logs do item 7.
- A conta do item 6, com o script que contou.
- Depois dos pushes do main: o vermelho do R2 e o verde do G2 conferidos linha a linha no log do CI.

## 9. Proibições

- Sem tocar arquivo fora do item 1, e sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` ou `commit`: a worktree é compartilhada com o executor do passo 3.
- Sem incluir cabeçalho do Mid nem do passo 3 (`retencao.h`, `estado_migracao.h`).
- Sem SQL, sem conexão, sem leitura de arquivo.
- Sem `float`, `double`, conversão para eles, nem comparação de inteiro por texto.
- Sem nome de tabela do teste no código de produção.
- Sem mexer em `parametro.h` para ganhar `operator==`.
- Sem rodar mutante. Sabotagem só nos termos da P5 (resposta do líder de 29/11/2026, "Branch descartável, já autorizada (Recomendado)"): numa branch descartável, nunca mergeada, uma por slot que nascer verde sem mutante que o mate, listada no relatório antes do push do main.
- Sem travessão nem meia-risca em código, comentário ou mensagem.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 10. Decisões do CTO nesta ordem (L-15, para ratificação)

1. **Códigos novos** `migracao.preservacao_divergente` e `migracao.mudanca_nao_suportada`. O plano nomeava só o segundo. Motivo: a divergência precisa de código estável próprio, distinto da C1 (`migracao.conferencia_ao_vivo_divergente`), para o 6b e o log separarem as duas conferências.
2. **O padrão da coluna nova mora em `copia_preservacao.h`, e não no `ColunaCatalogo`.** Motivo: mudar o `copia_catalogo.h` agora quebraria a disjunção com o passo 3, que compila contra ele, e o padrão só interessa à preservação.
3. **A preservação não consulta o gancho dos cofres.** Motivo: a `validarCatalogo` do passo 1 já recusa, no CI, toda migração que remove coluna cifrada, então o ramo "com o gancho" da DA-3.1d.6 só existe na limpeza adiada de fatia futura (DA-3.1d.10).
4. **A `descricao` das linhas novas da `nl_migracao` é conferida** contra a do catálogo em UTF-8. A DA-3.1d.6 não a citava. Motivo: o migrador grava exatamente esse valor (`migracao_aplicacao.cpp:78`), então qualquer outro é divergência.
5. **API por página**, pelo motivo do item 2.1.

Nenhuma delas reabre uma decisão do líder (P1 a P8).

## 11. O que devolve

Relatório em até 5 linhas: as duas pastas, os dois logs, os slots e as linhas, a conta dos pisos e os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo2.md`, com uma seção de desvios.
