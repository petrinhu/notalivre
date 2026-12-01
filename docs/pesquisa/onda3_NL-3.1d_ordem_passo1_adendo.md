<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Adendo 1 à ordem do passo 1 da NL-3.1d: toda chave estrangeira recusada na migração

Caetano (CTO), 30/11/2026. Emenda `docs/pesquisa/onda3_NL-3.1d_ordem_passo1.md`. Onde as duas divergem, este adendo vale. Base: a DA-3.1d.19 do plano, com a opção 1 escolhida pelo Narciso em 30/11/2026.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** o mesmo `bigtech:backend-engineer` do passo 1. **Revisores:** os mesmos, `security-engineer` e `qa-engineer` (L-12). **Leis:** as da ordem, mais NF-34 (c) (a busca é sobre o texto do SQL do catálogo, que é literal do binário).

## 1. O que muda na ordem

- **Item 2 da ordem, "Fica fora deste passo":** sai. A regra de chave estrangeira entra agora, pelo item 2 abaixo.
- **Item 3 da ordem:** passa a ter 7 slots novos, com o do item 3 abaixo.
- **Proibição "sem a regra de chave estrangeira antes do adendo":** cumprida por este adendo.

## 2. Comportamento

- **Função pura nova, ao lado da validação do catálogo** (no mesmo arquivo dela ou no `.cpp` novo da NF-32, já permitido pelo item 1 da ordem).
  - Recebe o catálogo de migrações (`std::vector<Migracao>`, campo `sql`).
  - Recusa com `copia.chave_estrangeira_na_migracao` a primeira migração cujo SQL tenha a palavra `REFERENCES` ou a palavra `FOREIGN`.
  - A busca não distingue maiúsculas de minúsculas e é por palavra inteira: a palavra não pode ter letra, dígito nem `_` colado antes ou depois.
  - O texto de erro não leva o SQL nem a versão como valor livre (NF-18).
- **Toda chave estrangeira, com ou sem nome**, inclusive a referência inline na coluna e a do `ALTER TABLE`: todas passam pela palavra `REFERENCES`.
- **Comentário com a palavra também recusa:** é o lado seguro, e fica declarado no comentário da função.
- **O catálogo de migrações do produto** passa por esta função no passo 6a, no Mid. Aqui, só os catálogos de teste. A completude da NL-3.1c (`copia_catalogo.cpp:160`) não muda.

## 3. Teste, em `tst_copia_catalogo.cpp`

`chaveEstrangeiraRecusadaNaMigracao`, com linhas em ASCII, sem acento nem vírgula (L-45).

**Recusam com `copia.chave_estrangeira_na_migracao`:**
- `com_nome`: `CONSTRAINT fk_a FOREIGN KEY (b) REFERENCES t (id)`;
- `sem_nome`: `FOREIGN KEY (b) REFERENCES t (id)`;
- `inline`: `b INT REFERENCES t (id)`;
- `alter_table`: `ALTER TABLE x ADD FOREIGN KEY (b) REFERENCES t (id)`;
- `minusculas`: a mesma do `sem_nome`, em minúsculas;
- `na_segunda_migracao`: a primeira limpa, a segunda com chave estrangeira.

**Passam:**
- `sem_chave_estrangeira`: um CREATE TABLE com chave primária;
- `palavra_colada`: coluna `referencesx` ou `foreign_id`, que mostra a busca por palavra inteira.

O nome `nomeExplicitoDeChaveEstrangeiraRecusado`, citado antes no plano, não é usado: ele diria só "nome explícito".

## 4. R e G

- **R:** o slot completo e a função com esboço que devolve `copia.nao_implementado`. Esperado no CI: as linhas que recusam ficam vermelhas pela asserção do código, e as que passam também, porque o esboço recusa tudo.
- **G:** a busca de verdade, com as 8 linhas verdes.
- **Se o R ou o G da ordem já estiverem prontos nas pastas,** acrescente este slot a eles: no R das pastas, se o main ainda não o empurrou; senão, num par R e G próprio, `/var/tmp/builds/claude-1000/nl3-1d-passo1-adendo-R/` e `-G/`.
- **Conta do `tst_copia_catalogo` em `funcoes_esperadas_por_distro.txt`:** mais 1 função e 8 linhas, na estimativa do G.

## 5. O que fica com o passo 8a, e não com este executor

O slot de integração `chaveEstrangeiraRecusadaSemDdl` é do passo 8a.
- O harness cria, no banco real do slot, uma tabela com chave estrangeira, e `migrarBanco` recusa com `copia.objeto_nao_suportado`.
- Nos 16 pares, o slot prova que o banco real e o banco de trabalho ficam iguais aos de antes, na estrutura e nas linhas, sem tabela `nl_ant_` e sem DDL.

Nada disso entra no passo 1.

## 6. Proibições

As da ordem, mais estas:
- sem tocar a completude nem a `conferirCompletude` além do que a ordem já pede;
- sem busca por expressão regular que aceite variação de palavra fora da regra do item 2;
- sem travessão nem meia-risca.

Desvio sempre declarado, com o motivo.

## 7. O que devolve

O mesmo relatório da ordem, em até 5 linhas, com uma linha a mais: onde o slot do adendo entrou (no R e G da ordem, ou no par próprio) e as 8 linhas. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md`.

Se a NL-3.3 quiser chave estrangeira no schema, a DA-3.1d.19 reabre e volta ao Narciso antes da primeira tabela com chave estrangeira; o executor não decide isso.
