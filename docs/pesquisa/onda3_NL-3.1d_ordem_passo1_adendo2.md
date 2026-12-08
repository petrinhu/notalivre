<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Adendo 2 à ordem do passo 1 da NL-3.1d: correção do R recusado na revisão

Caetano (CTO), 30/11/2026. Emenda `docs/pesquisa/onda3_NL-3.1d_ordem_passo1.md` e o adendo 1 (`..._adendo.md`). Onde divergirem, este adendo vale. Base: a revisão do main (L-12) do R `9993cca`, que o recusou por cinco pontos, conferidos por mim no diff.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer`. **Revisores:** os mesmos, `security-engineer` e `qa-engineer` (L-12), distintos do executor. **Leis:** as da ordem e as do adendo 1. **Não reabre** a DA-3.1d.7 nem a .8: a troca continua um RENAME literal por par, no banco real, com o prefixo do lugar e a marca no mesmo comando, e os DROP TABLE do anterior continuam literais, as tabelas primeiro e a marca por último.

## 1. Os cinco pontos, conferidos no diff

1. **`anteriorConhecidoForaDaCompletude`, linha `conhecido`.** Pede a versão 1 do `catalogoDeTresVersoes()` (tabela_a e tabela_c), mas o banco da linha não tem `nl_ant_tabela_c`. Um G certo recusaria; a linha espera `<ok>`. Procede.
2. **`colunaCifradaNaoSaiComCofreAtrasado`, casos 1 e 3.** Os dois têm coluna cifrada até a versão 2, num catálogo cujo topo é 2; um espera recusa e o outro `<ok>`. Nenhuma regra pura os separa. Procede.
3. **Assinaturas de `literalDaTroca` e `literaisDoDropDoAnterior`.** A primeira recebe só números de versão, e o teste exige `tabela_a` e `tabela_b` no texto: a Foundation teria de conhecer nomes de teste. A segunda monta `Consulta` em execução, e `Consulta::de` é `consteval` (`consulta.h:32`). Procede. Mais um achado meu: RENAME e DROP TABLE são DDL, e `executarDdl` só aceita `Ddl` (`consulta.h:39`, `executor.h:31`). O tipo certo é `Ddl`, não `Consulta`.
4. **Asserções fracas no slot dos literais.** Uma tabela por versão, por `contains`, que aceita `tabela_a` dentro de `nl_ant_tabela_a`; drops só com `size() >= 2` e "marca". Procede.
5. **`compararEstrutura` sem exercício no R** (desvio 5 do executor). Procede: a ordem a põe no R.

## 2. Decisão do ponto 3: onde moram os literais e o que prova a cobertura

**Os literais são dado do catálogo, juntados na compilação por macros, como a `EntradaCatalogo` já carrega os seus.** Quem tem o catálogo escreve os literais: o teste agora, o Mid no passo 6a (`catalogo_copia_produto.cpp`). A Foundation só busca e confere; ela não conhece nome de tabela nenhum.

**Tipos novos em `copia_catalogo.h`:**
- `LiteralDaTroca`: `ParVersoes par`, `LugarAnterior lugar`, `BancoDeTrabalho banco`, `Ddl renomear`.
- `LiteraisDoAnterior`: `int versao`, `LugarAnterior lugar`, `std::span<const Ddl> apagar` (os DROP TABLE do anterior da versão k naquele lugar).
- `NomesDoTrabalho`: `QByteArrayView primeiro`, `QByteArrayView segundo` e `QByteArrayView marca`. São os nomes do banco de trabalho e da tabela-marca dele, que moram no Mid (`banco_temporario.h`) e a Foundation não inclui (NF-02). O Mid passa as constantes dele no passo 6a; o teste passa `notalivre_restauro`, `notalivre_restauro2` e `nl_restauro_marca`.
- Macros dos prefixos do anterior, na Foundation, para o Mid juntar nos literais: `NL_PREFIXO_DO_ANTERIOR "nl_ant_"` e `NL_PREFIXO_DO_ANTERIOR2 "nl_ant2_"`. A marca do lugar é o prefixo mais `marca` (DA-3.1d.7). `conjuntoDoAnteriorConhecido` usa os mesmos prefixos.

**Assinaturas, que substituem as do R:**
- `literalDaTroca(std::span<const LiteralDaTroca> literais, ParVersoes par, LugarAnterior lugar, BancoDeTrabalho banco)` devolve `std::expected<Ddl, Erro>`. Sem o registro da combinação: `copia.par_fora_do_catalogo`.
- `literaisDoDropDoAnterior(std::span<const LiteraisDoAnterior> literais, int versao, LugarAnterior lugar)` devolve `std::expected<std::span<const Ddl>, Erro>`. Sem o registro: `copia.versao_fora_do_catalogo`.
- **Função pura nova, a prova da cobertura:** `conferirLiteraisDaTroca(std::span<const EntradaCatalogo> catalogo, std::span<const LiteralDaTroca> trocas, std::span<const LiteraisDoAnterior> drops, const NomesDoTrabalho& nomes)` devolve `std::expected<void, Erro>`, e recusa com `copia.catalogo_invalido`. Fica fora da `validarCatalogo` (NF-32: um assunto cada uma). O catálogo do produto passa por ela no passo 6a, ao lado da `validarCatalogo`.

**Regras da `conferirLiteraisDaTroca`.** P é o prefixo do lugar, B é o nome do banco de trabalho do registro, M é `nomes.marca`, e cat(v) é o `catalogoDaVersao(catalogo, v)`.
1. Todo par tem k maior ou igual a 1, k menor que N, e cat(k) e cat(N) sem erro.
2. Todo par declarado tem exatamente quatro registros em `trocas`, um por combinação de lugar e banco.
3. Cada `renomear` começa por `RENAME TABLE `; o resto, separado por `, `, dá pedaços da forma `origem TO destino`, com um único ` TO ` por pedaço. A sequência de pedaços é exatamente, nesta ordem:
   - para cada tabela t de cat(k), na ordem do catálogo: `t TO Pt`;
   - para cada tabela u de cat(N), na ordem do catálogo: `B.u TO u`;
   - por último: `B.M TO Pmarca`.
   A ordem é regra, e não estilo: o RENAME do MySQL e do MariaDB roda da esquerda para a direita (fontes no item 7), e uma tabela que está em k e em N tem de sair para o anterior antes de a nova chegar com o mesmo nome.
4. Para cada par declarado e cada lugar, há exatamente um registro em `drops` com a versão k. O `apagar` dele é exatamente, nesta ordem: `DROP TABLE Pt` para cada t de cat(k), na ordem do catálogo, e por último `DROP TABLE Pmarca`. Registro de `drops` cuja versão não é o k de nenhum par declarado recusa: a lista é fechada, sem literal morto.
5. A comparação é por pedaço, contra os nomes do catálogo e de `nomes`, igualdade exata. Nenhum texto de SQL é montado (NF-34 (c)): a função só lê o literal do binário.

**O executor pode pôr** as três funções num `.cpp` novo, `src/foundation/sql/copia_troca.cpp`, com a linha no `CMakeLists.txt` da pasta (item 1 da ordem).

## 3. Correção dos slots, em `tst_copia_catalogo.cpp`

Continuam 7 slots; nenhum nasce. Linhas em ASCII, sem acento nem vírgula (L-45).

**Catálogo base, `catalogoDeTresVersoes()`, que passa a ser válido:** `tabela_a` com `id` de 1 a 3; `tabela_b` com `id` e `segredo` cifrada, de 2 a 3; `tabela_c` com `id` e `nome`, de 1 a 2. Cat(1) é a e c; cat(2) é a, b e c; cat(3) é a e b. O `catalogoDaVersaoEscolheAFaixa` e o `versaoForaDaFaixaRecusada` não mudam de linha.

### 3.1 `colunaCifradaNaoSaiComCofreAtrasado` (ponto 2)

**Regra pura da `validarCatalogo`, por escrito:** o topo do catálogo é a maior `versaoFinal` entre as entradas. Uma entrada E com coluna cifrada C e `versaoFinal` menor que o topo exige uma entrada F da mesma tabela com `versaoInicial` igual à `versaoFinal` de E mais 1, e com a coluna C, pelo nome, ainda marcada cifrada. Sem isso, `copia.coluna_cifrada_removida`. A marca entra na regra porque uma coluna que perde a marca sai da guarda da DA-3.1d.10 na migração seguinte. A sobreposição (`copia.catalogo_invalido`) é conferida antes.

Cada linha tem o catálogo dela, com três versões, e uma `tabela_ancora` só com `id`, de 1 a 3, que fixa o topo em 3:
- `cifradaRemovida`: x cifrada de 1 a 1, x sem a coluna de 2 a 3. Recusa.
- `tabelaCifradaTermina`: y cifrada de 1 a 2. Recusa.
- `cifradaPerdeAMarca`: u cifrada de 1 a 1, u com a coluna `segredo` sem a marca de 2 a 3. Recusa.
- `naoCifradaRemovida`: w com `nome` de 1 a 1, w sem `nome` de 2 a 3. `<ok>`.
- `cifradaFica`: v cifrada de 1 a 1 e cifrada de 2 a 3. `<ok>`.
- `cifradaAteOTopo`: y cifrada de 1 a 3. `<ok>`.
- `catalogoBaseValido`: o `catalogoDeTresVersoes()`. `<ok>`.

### 3.2 `literalDaTrocaDoParCobreAsDuasVersoes` (pontos 3 e 4)

Catálogo base, par declarado (1, 3): a tabela_a fica nas duas versões, a tabela_c só existe em k e a tabela_b só em N. Os quatro literais certos, escritos no teste como literais (com macros por versão, se o executor quiser, como o Mid fará). O de lugar primeiro e banco primeiro é:

```
RENAME TABLE tabela_a TO nl_ant_tabela_a, tabela_c TO nl_ant_tabela_c, notalivre_restauro.tabela_a TO tabela_a, notalivre_restauro.tabela_b TO tabela_b, notalivre_restauro.nl_restauro_marca TO nl_ant_marca
```

Os outros três trocam `nl_ant_` por `nl_ant2_` (lugar segundo) e `notalivre_restauro.` por `notalivre_restauro2.` (banco segundo). Os drops certos de k igual a 1: `DROP TABLE nl_ant_tabela_a`, `DROP TABLE nl_ant_tabela_c`, `DROP TABLE nl_ant_marca`, e o mesmo com `nl_ant2_`.

**Linhas da busca:**
- `busca_primeiro_restauro`, `busca_primeiro_restauro2`, `busca_segundo_restauro` e `busca_segundo_restauro2`: o `texto()` devolvido é igual, por `QCOMPARE`, ao literal esperado daquela combinação.
- `busca_par_nao_declarado`: par (2, 3). `copia.par_fora_do_catalogo`.
- `drop_primeiro` e `drop_segundo`: a lista devolvida tem exatamente três elementos, cada `texto()` igual ao esperado, na ordem.
- `drop_versao_nao_declarada`: k igual a 2. `copia.versao_fora_do_catalogo`.

**Linhas da conferência:** `conferencia_completa` dá `<ok>`. As demais dão `copia.catalogo_invalido`, cada uma com um defeito só, no literal de lugar primeiro e banco primeiro, salvo onde se diz outro:
- `falta_tabela_de_k`: sem `tabela_c TO nl_ant_tabela_c`.
- `falta_tabela_de_n`: sem `notalivre_restauro.tabela_b TO tabela_b`.
- `falta_marca`: sem o último pedaço.
- `tabela_a_mais`: com `tabela_z TO nl_ant_tabela_z` depois das de k.
- `prefixo_trocado`: `nl_ant2_` no lugar de `nl_ant_`.
- `banco_trocado`: `notalivre_restauro2.` no lugar de `notalivre_restauro.`.
- `n_antes_de_k`: os pedaços de N antes dos de k.
- `falta_combinacao`: o registro de lugar segundo e banco segundo trocado por uma segunda cópia do de lugar segundo e banco primeiro.
- `par_sem_avanco`: os quatro registros da troca com o par (3, 1), e os drops de k igual a 3, nos dois lugares, certos para cat(3).
- `drop_marca_antes`: a marca primeiro, no drop de lugar primeiro.
- `drop_falta_tabela`: sem `DROP TABLE nl_ant_tabela_c`.
- `drop_prefixo_trocado`: `nl_ant2_` no drop de lugar primeiro.
- `drop_falta_lugar`: sem o registro de drop do lugar segundo.

São 22 linhas: 8 da busca e 14 da conferência. Cada uma separa um caso; a forma das colunas (um `caso` inteiro e o `esperado`, ou outra) é do executor.

### 3.3 `anteriorConhecidoForaDaCompletude` (pontos 1 e 5)

**Cenário:** o banco real está na versão 3 (tabela_a e tabela_b, descritas com as colunas do catálogo, como o `tabelaABanco` faz), a marca diz versão 1, e o banco da conexão é `notalivre`. A completude recebe as entradas da versão 3 escritas no próprio teste, sem passar pela `catalogoDaVersao`. A `compararEstrutura` recebe no `real` as tabelas do banco da linha e, no `temporario`, tabela_a, tabela_b e `nl_restauro_marca`, com `tabelaMarca` igual a `nl_restauro_marca`.

**Regra do G para o conjunto:** os nomes do conjunto saem da conferência de catálogo e de colunas da completude, e do lado `real` da `compararEstrutura` (DA-3.1d.16). A conferência de objeto da completude (visão, chave estrangeira, AUTO_INCREMENT, chave primária) continua valendo para eles: é o lado seguro, e o anterior, que já passou por ela antes da troca, sempre a cumpre. A função do conjunto devolve os nomes na ordem de cat(k) com o prefixo, e a marca por último.

**Linhas:** o "conhecido" é o banco real mais `nl_ant_tabela_a`, `nl_ant_tabela_c` e `nl_ant_marca`, com dona `notalivre`, versão 1 e lugar primeiro.
- `conhecido`: o conjunto é exatamente `nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca`, nessa ordem; completude `<ok>`; comparação `<ok>`.
- `conhecido_segundo_lugar`: o mesmo com `nl_ant2_` e lugar segundo; o conjunto com `nl_ant2_`; completude e comparação `<ok>`.
- `outra_dona`: o conhecido inteiro, dona `outro`. `copia.estrutura_divergente` na função.
- `tabela_a_mais`: o conhecido mais `nl_ant_extra`. Idem.
- `tabela_a_menos`: o conhecido sem `nl_ant_tabela_c`. Idem.
- `sem_marca`: o conhecido sem `nl_ant_marca`. Idem.
- `versao_fora_do_catalogo`: o conhecido com a versão 4. Idem.
- `sem_conjunto`: o banco real mais `nl_ant_x`, sem a função e com o conjunto vazio. Completude `copia.tabela_fora_do_catalogo`; comparação `copia.estrutura_divergente`.
- `fora_do_conjunto`: o conhecido mais `nl_ant_x`, sem a função e com o conjunto `nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca` dado direto. Completude `copia.tabela_fora_do_catalogo`; comparação `copia.estrutura_divergente`. Esta linha prova que o G não deduz o anterior pelo prefixo.

São 9 linhas.

## 4. R e G

**R, em dois commits (desvio declarado da ordem, que pedia o R num commit só).** O primeiro é o `9993cca`, já feito. O segundo é um commit local novo, no topo da `fatia/NL-3.1d` (depois do `d38bc68`), sem amend, sem rebase e sem push; o push é do main. Este adendo levanta, só para esse commit, a proibição da ordem "sem commit": o executor faz o commit local; o arquivo deste adendo não entra nele (é do main). Motivo: o `9993cca` já está no histórico local e foi revisado; reescrevê-lo apagaria o que a revisão leu.

O commit novo traz:
- os tipos, as macros e as assinaturas do item 2, com esboços que devolvem `copia.nao_implementado` (inclusive a `conferirLiteraisDaTroca`), e os parâmetros sem uso por `static_cast<void>`;
- os literais de teste em `Ddl::de`;
- os três slots corrigidos do item 3 e o catálogo base novo.

**Esperado no CI do R2:**
- vermelhas por asserção: as 7 linhas da cifrada, as 22 dos literais, e 7 das 9 do anterior;
- verdes no R, o que é esperado: `sem_conjunto` e `fora_do_conjunto`, porque o esboço ignora o conjunto e o código de hoje já recusa;
- os outros slots como no `9993cca`: as 8 do adendo 1 vermelhas, o M13 verde;
- o job `banco` e os 17 mutantes da cópia como hoje. Para isso, antes de entregar o R2, confira por contagem (Python, `texto.count`) que o trecho antigo do M13, do M14 e do M16, e de qualquer mutante cujo arquivo o R2 mude, aparece exatamente uma vez; se não, acerte o trecho no `mutante_copia.sh` e diga qual.

**G, um commit,** nos termos da ordem e do adendo 1, com a regra do item 2 e a do item 3.1. A conta do `tst_copia_catalogo` em `funcoes_esperadas_por_distro.txt` sai das linhas novas: 3 e 3 (versão), 1 função sem dados (sobreposição), 22 (literais), 7 (cifrada), 9 (anterior) e 8 (adendo 1), pela fórmula da ordem.

**Pastas:** o R2 vai em `/var/tmp/builds/claude-1000/nl3-1d-passo1-R2/`, com a árvore espelhada; o G na pasta da ordem.

**Compilação:** a da ordem, item 6, um arquivo por vez na trava `~/.claude/bin/pesado`, o `.cpp` novo inclusive, se houver.

## 5. Arquivos

Os do item 1 da ordem, com o `src/foundation/sql/copia_troca.cpp` novo e a linha dele no `CMakeLists.txt` da pasta, se o executor separar. O `TODO.md` não muda no R2. O plano não muda: continuam 7 slots, como a linha do passo 1 diz.

## 6. Proibições

As da ordem e as do adendo 1, mais estas:
- sem amend, rebase nem push (o commit local do R2 é a única exceção à ordem, item 4);
- sem nome de tabela de teste no código de produção;
- sem `contains` para provar a cobertura de um literal: comparação exata por pedaço;
- sem montar texto de SQL para comparar;
- sem travessão nem meia-risca.

Desvio sempre declarado, com o motivo.

## 7. Fontes conferidas

**RENAME TABLE com várias tabelas e bancos.** As duas famílias movem tabela entre bancos no mesmo servidor, e várias tabelas num comando só, atômico, na ordem escrita:
- MySQL 8.4: "Renaming operations are performed left to right", e "RENAME TABLE current_db.tbl_name TO other_db.tbl_name". Fonte: https://dev.mysql.com/doc/refman/8.4/en/rename-table.html
- MariaDB: "Renames are always executed in the specified order", e o mover entre bancos "as long as they are on the same filesystem". Fonte: https://mariadb.com/kb/en/rename-table/
- Nas duas, tabela com gatilho não muda de banco. Isso cabe ao passo que prepara o banco de trabalho, não a este passo.

**Toda chave estrangeira passa pela palavra REFERENCES** (a inferência do adendo 1 e da DA-3.1d.19 agora é FATO, no alcance da gramática de chave estrangeira do CREATE TABLE e do ALTER TABLE; o `CREATE TABLE ... LIKE` não foi lido):
- MySQL 8.4: a `reference_definition` começa por `REFERENCES`, na forma da tabela (`FOREIGN KEY ... reference_definition`) e na da coluna; o CREATE inline é aceito na sintaxe e ignorado nessa versão. Fontes: https://dev.mysql.com/doc/refman/8.4/en/create-table.html e https://dev.mysql.com/doc/refman/8.4/en/create-table-foreign-keys.html
- MySQL 9.x: o `REFERENCES` inline passa a valer, inclusive sem a lista de colunas (a chave primária do pai fica implícita), e a palavra continua lá. Fonte: https://dev.mysql.com/doc/refman/9.5/en/create-table-foreign-keys.html. As fontes divergem sobre a versão 9 exata que trouxe isso; não importa à regra.
- MariaDB: "Foreign keys are created with CREATE TABLE or ALTER TABLE", com `REFERENCES` na forma da tabela, e a forma inline aplicada. Fonte: https://mariadb.com/kb/en/foreign-keys/

## 8. O que devolve

Relatório em até 5 linhas: a pasta do R2, o SHA do commit novo, as linhas verdes no R2, onde as funções ficaram e os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md`, numa seção nova "R2".
