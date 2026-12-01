<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 1 da NL-3.1d, catálogo de cópia por versão

Caetano (CTO), 30/11/2026. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `bd696dc`, mais as emendas de 30/11/2026 que vão no commit deste passo.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer`. **Revisores**, distintos do executor (L-12): `security-engineer` (a regra da coluna cifrada, o conjunto do anterior e os literais da troca) e `qa-engineer` (os slots, o R e o G, a linha do M13).

**Leia antes,** no plano: a seção 1 (passos 2, 5, 6 e 12 do fluxo); as DA-3.1d.4, .7, .8, .10, .16 e .19; a linha de `tst_copia_catalogo` na seção 5.2; a 5.4 (pisos); a linha do passo 1 na seção 6; e a NL-I.434 no `TODO.md`. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/`.

**Leis que disparam:**
- NF-02: só `src/foundation/sql`; nenhum diretório novo, nenhum `#include` do Mid.
- NF-03: nomes em português e `std::expected` com o código de erro.
- NF-04: o CI do SHA empurrado é o portão.
- NF-07: um pesado por vez.
- NF-09: entrega com evidência.
- NF-10: SPDX em arquivo novo.
- NF-12: o passo move as âncoras do `mutante_copia.sh`.
- NF-18: texto de erro.
- NF-32: uma função, um assunto.
- NF-33: o teste nasce vermelho.
- NF-34 (c): todo SQL é literal juntado na compilação, e nenhum identificador vem de dado.
- L-35, L-36, L-45 e L-53.

## 1. Arquivos

**Pode tocar:**
- `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h`
- `src/foundation/sql/copia_catalogo.cpp`
- `src/foundation/sql/copia_estrutura.cpp`
- `src/foundation/sql/copia_migracoes.cpp`
- um `.cpp` novo em `src/foundation/sql/`, se a NF-32 pedir separar a validação do catálogo ou os literais da troca, com a linha dele no `src/foundation/sql/CMakeLists.txt`
- `tests/unit/foundation/sql/tst_copia_catalogo.cpp`
- `tools/mutacao/mutante_copia.sh`, só nas âncoras que o passo move
- `tests/funcoes_esperadas_por_distro.txt`, só a conta do `tst_copia_catalogo`
- `TODO.md`, só as três linhas da seção 6

**Não pode tocar:**
- `src/mid/**`, inclusive o `catalogo_copia_produto.cpp`, que é do passo 6a
- `.github/workflows/ci.yml`
- os `slots:` do job `banco`
- os outros testes
- o portão de camadas
- o plano
- `AUDITORIAS.md`

Nenhum chamador do Mid muda de comportamento neste passo. Se uma assinatura que o Mid usa mudar, o parâmetro novo tem valor padrão que mantém o comportamento de hoje, e o Mid compila sem edição.

## 2. Comportamento

1. **Faixa de versões por entrada (DA-3.1d.4).**
   - Cada `EntradaCatalogo` ganha a faixa de versões do schema em que a tabela existe, com o início e o fim inclusivos.
   - Cada `ColunaCatalogo` ganha a marca de coluna cifrada, falsa por padrão.
   - O `entradaMigracoes()` vale da versão 1 em diante.
2. **`catalogoDaVersao`, função pura.** Recebe o catálogo e a versão k e devolve as entradas cuja faixa contém k, na ordem do catálogo.
   - Versão sem nenhuma entrada, ou menor que 1: recusa com `copia.versao_fora_do_catalogo`.
3. **`validarCatalogo`, função pura.** Recusa com `copia.catalogo_invalido` duas faixas da mesma tabela que se sobrepõem.
   - Recusa com `copia.coluna_cifrada_removida` quando uma coluna marcada cifrada existe na versão k e não existe na k+1, para qualquer k dentro das faixas. Isso inclui a tabela inteira que termina na versão k com coluna cifrada (DA-3.1d.10: o erro aparece no CI de quem escreveu a migração, nunca no usuário).
   - O catálogo do produto passa por ela no passo 6a, no Mid. Aqui, só os catálogos de teste.
4. **Literais da troca do par (k, N) (DA-3.1d.7 e .8, P1 e P6).** Para cada par que o catálogo declara, o catálogo dá:
   - um `RENAME TABLE` literal por combinação de lugar do anterior (`nl_ant_` e `nl_ant2_`) e de nome do banco de trabalho (`notalivre_restauro` e `notalivre_restauro2`): quatro literais por par;
   - por versão k e por lugar, os `DROP TABLE` literais do anterior, as tabelas primeiro e a marca por último.
   - Cada `RENAME`, num comando só:
     - leva cada tabela da versão k do banco real, sem qualificação, para o lugar com o prefixo;
     - leva cada tabela da versão N do banco de trabalho, qualificado, para o real sem qualificação;
     - leva a tabela-marca do banco de trabalho para a marca do lugar (`nl_ant_marca` ou `nl_ant2_marca`).
   - Os nomes vêm de macros por versão juntadas na compilação dentro de `Consulta::de`. Nenhum texto de SQL é montado em tempo de execução. O `RENAME` de um par que o catálogo não declara não existe: a busca devolve `copia.par_fora_do_catalogo`.
5. **Conjunto do anterior conhecido (DA-3.1d.16).**
   - Uma função pura recebe a dona da marca, o banco da conexão, a versão k da marca, o lugar e as tabelas do banco.
   - Ela devolve o conjunto explícito de nomes do anterior: as tabelas do catálogo da versão k com o prefixo do lugar, mais a marca.
   - Recusa com `copia.estrutura_divergente` se a dona não for o banco da conexão, se faltar ou sobrar tabela com o prefixo, ou se a versão k estiver fora do catálogo.
   - `conferirCompletude` e `compararEstrutura` ganham o parâmetro com esse conjunto. Ele é vazio por padrão, que é o comportamento de hoje. Os nomes do conjunto ficam fora da conferência, e nunca se deduz o conjunto só pelo prefixo: uma tabela `nl_ant_x` fora do conjunto continua recusada como hoje.
6. **Códigos novos:** `copia.versao_fora_do_catalogo`, `copia.catalogo_invalido`, `copia.coluna_cifrada_removida` e `copia.par_fora_do_catalogo`, pelo mesmo `detalhe::erroCopia` de hoje, com o texto em português, sem nome de tabela nem valor (NF-18).

**Fica fora deste passo:** a regra de chave estrangeira da ressalva (e) do Narciso e o slot `nomeExplicitoDeChaveEstrangeiraRecusado`. Esse ponto choca com a DA-3.1c.4 (a completude já recusa toda chave estrangeira) e espera a resposta do Narciso (plano, DA-3.1d.19). Entra por adendo a esta ordem, não por iniciativa do executor.

## 3. Testes, em `tst_copia_catalogo.cpp` (6 slots novos e um acerto)

Os nomes de linha são em ASCII, sem acento nem vírgula (L-45). Cada slot usa um catálogo de teste com três versões e pelo menos uma tabela que nasce, uma que termina e uma coluna marcada cifrada.

- `catalogoDaVersaoEscolheAFaixa`, com linhas para k igual a 1, 2 e 3: as entradas certas, na ordem do catálogo.
- `versaoForaDaFaixaRecusada`, com linhas para 0, negativa e maior que a última: `copia.versao_fora_do_catalogo`.
- `faixasSobrepostasDaMesmaTabelaRecusadas`: `copia.catalogo_invalido`, e faixas contíguas sem sobreposição passam.
- `literalDaTrocaDoParCobreAsDuasVersoes`. Para o par declarado e para cada um dos quatro literais, o texto contém:
  - cada tabela da versão k com o prefixo do lugar;
  - cada tabela da versão N vinda do banco de trabalho certo;
  - a marca do lugar.
  Tem ainda uma linha para o par não declarado (`copia.par_fora_do_catalogo`) e uma para os `DROP TABLE` do anterior, com a marca por último.
- `colunaCifradaNaoSaiComCofreAtrasado`, com linhas:
  - coluna cifrada removida: recusa com `copia.coluna_cifrada_removida`;
  - tabela com coluna cifrada que termina: recusa;
  - coluna não cifrada removida: passa;
  - coluna cifrada que fica: passa.
- `anteriorConhecidoForaDaCompletude`, com linhas:
  - conhecido: passa, e as tabelas ficam fora da completude e da `compararEstrutura`;
  - outra dona: recusa;
  - tabela `nl_ant_` a mais: recusa;
  - tabela `nl_ant_` a menos: recusa;
  - `nl_ant_x` sem conjunto: recusa como hoje.
- **Acerto do M13 (NL-I.434):** em `tabelaForaDoCatalogoRecusada`, o banco do teste leva todas as entradas do catálogo mais a `tabela_z`. Assim a única saída é `copia.tabela_fora_do_catalogo`, e o M13 passa a morrer pelo caminho desenhado. O código esperado não muda.

## 4. Estados R e G

- **R, um commit:**
  - os 6 slots completos e o acerto do M13;
  - os tipos e as assinaturas novos, com esboços que devolvem `copia.nao_implementado`: `catalogoDaVersao`, `validarCatalogo`, a busca dos literais do par, a função do conjunto do anterior, e o parâmetro do conjunto ignorado ainda sem efeito;
  - os parâmetros ainda sem uso, por `static_cast<void>`, nenhuma função nem variável sem uso (`-Werror`);
  - a atualização do `TODO.md` da seção 6.
  - **Esperado no CI:** os 6 slots vermelhos por asserção; dentro deles, ficam verdes as linhas cuja resposta certa coincide com a do esboço, o que é esperado e vai listado. O acerto do M13 fica verde, porque o código de hoje já recusa pelo caminho certo. O job `banco` e os 17 mutantes da cópia ficam como hoje.
- **G, um commit:** o código, com os 6 slots verdes, as âncoras do `mutante_copia.sh` acertadas, se alguma se moveu, e a conta do `tst_copia_catalogo` em `funcoes_esperadas_por_distro.txt`. No run do G, os 17 mutantes da cópia têm de sair com `encontradas=19 aplicadas=19 mortas=19 sobreviventes=0`, com o M13 morto pela linha `copia.tabela_fora_do_catalogo`.
- **Âncoras.** Antes de entregar o G, confira por contagem (Python, `texto.count`) que o trecho antigo de cada mutante cujo arquivo este passo muda (M13, M14 e M16, mais qualquer outro cujo arquivo esteja no item 1) aparece exatamente uma vez no G. Se não aparecer, ajuste o trecho no script e diga qual. Isso é leitura de texto, não é rodar mutante.
- **Pisos (5.4).** O G traz a conta estimada do `tst_copia_catalogo` (funções mais linhas mais 2) e a do piso da suíte Flatpak. Se o run divergir, o main manda corrigir pelo medido no commit seguinte.
- **Entrega.**
  - Pastas `/var/tmp/builds/claude-1000/nl3-1d-passo1-R/` e `/var/tmp/builds/claude-1000/nl3-1d-passo1-G/`, com a árvore espelhada dos arquivos tocados.
  - A worktree fica deixada no G.
  - O main commita e empurra o R e depois o G.

## 5. `TODO.md`, no commit do R

- Linha da tabela `NL-3.1d`: o Status passa de `⏳ Pendente` a `🔄 Em andamento`; nada mais na linha muda.
- `NL-I.435`: o `reason=needs-measure` passa a `reason=missing-info` (ressalva do QA e do CISO).
- `NL-I.436`: o `reason=needs-owner` passa a `reason=needs-design` (ressalva do QA e do CISO).
- Só essas três trocas, por edição exata; sem reordenar nem rodar ferramenta que reescreva a tabela.

## 6. Compilação (trabalho pesado)

**Roda pesado:**
- Cada `.cpp` mudado, inclusive o teste e o novo, se houver, é compilado com `-c -O2 -Werror` e de novo com `-O3`, com as flags reais do projeto.
- Um arquivo por vez, sempre dentro de `~/.claude/bin/pesado` (NF-07: um pesado por vez na máquina, `nice`, teto de memória e de processos). A espera é na trava, nunca em `sleep` repetido.
- A sessão de configs tem prioridade na máquina: se a trava estiver ocupada, espere nela.

**Não roda:** build completo, CTest, contêiner nem mutante. O CI é o portão (NF-04).

**Aviso de compilação:** o aviso que vier dos cabeçalhos do Qt do host pode ser silenciado só na compilação do host, com a linha do aviso no relatório. Aviso no nosso código se conserta. O relatório traz o comando exato.

## 7. Pronto

- As duas pastas, R e G.
- O log da compilação.
- A contagem das âncoras.
- A lista das linhas que ficam verdes no R.
- Depois dos pushes do main, o vermelho do R e o verde do G conferidos slot a slot no log do CI, com os 17 mutantes da cópia mortos no G.

## 8. Proibições

- Sem tocar arquivo fora do item 1.
- Sem SQL montado em tempo de execução nem identificador vindo de dado (NF-34 (c)).
- Sem DROP DATABASE em literal novo.
- Sem deduzir o anterior pelo prefixo.
- Sem mudar o comportamento de hoje no Mid.
- Sem commit, push ou PR: quem faz é o main.
- Sem rodar mutante.
- Sabotagem só nos termos da P5 (resposta do líder de 29/11/2026, "Branch descartável, já autorizada (Recomendado)"):
  - numa branch descartável, nunca mergeada;
  - uma sabotagem por slot que nascer verde sem mutante que o mate;
  - cada uma listada no relatório antes do push, que é do main.
- Sem a regra de chave estrangeira antes do adendo.
- Sem travessão nem meia-risca em código, comentário ou mensagem.
- Desvio desta ordem sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 9. O que devolve

Relatório em até 5 linhas, com:
- as duas pastas;
- os slots;
- as âncoras ajustadas;
- a conta dos pisos;
- os desvios.

O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md`, com uma seção de desvios.
