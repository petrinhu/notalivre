# Auditorias do Projeto

> Auditorias aplicáveis a este projeto (stack: C++23, Qt 6.12 com QML, MySQL e MariaDB, API HTTPS com mTLS, XMLDSIG, SMTP e OAuth, Flatpak, CI no GitHub Actions em contêineres). Cada auditoria aplicável é coberta por um item do plano ou por um item AUD-* injetado na tabela de pendências (TODO.md), nas ondas finais, depois dos testes (TST-*) e do código.
>
> Política - ferramenta ausente (agnóstica de SO): ao rodar um AUD-* cuja ferramenta falta, NÃO falhar em silêncio nem instalar sozinho: detectar conforme o SO (`command -v` no Unix/WSL; `Get-Command` ou `where` no Windows), OFERECER instalar via AskUserQuestion com o comando adequado ao SO e ao gerenciador disponível (apt, dnf, brew, winget, choco, scoop), preferindo gerenciadores cross-platform (pip ou uv, cargo, npm) quando a ferramenta os suporta e, sem confirmação, deixar o item pendente com nota.

## Cobertas pelo plano (sem item AUD-* próprio)

- **AUD-DISC Descoberta e modelagem**: STRIDE sobre custódia do A1, senha-mestra, cofre, mTLS, XMLDSIG, SMTP, OAuth, logs e Flatpak em NL-1.9 (decisões de Narciso, N1 a N6).
- **AUD-ARCH Arquitetura e camadas**: portão A2 de camadas em NL-0.3, vermelho por sabotagem de estreia; revisão de camadas pelo internal-auditor em cada fechamento de onda.
- **AUD-SEC Segurança**: NL-10.1 (AppSec: OWASP, CWE, cripto, custódia, rede, SQL, com SAST, segredos e CVE); NL-2.7 (PII em log); NL-9.3 (SBOM).
- **AUD-UI UI/UX e acessibilidade**: NL-8.11 (A3, WCAG 2.2 AA, pela árvore de acessibilidade em contêiner); captura de tela conferida pelo qa-engineer (L-13) em NL-1.8, NL-4.5 e Onda 8.
- **AUD-API Contratos de API**: o app é cliente da API oficial, não expõe API. Contrato coberto pelo servidor falso (NL-2.6) e pela Sefin real na Onda 11 (NL-11.2).
- **AUD-REPORT Relatório final**: NL-10.3 (dossiê de auditoria do internal-auditor, com achados por severidade).

## Injetados na tabela (o plano não cobre)

## AUD-DB Banco de dados
Schema, EXPLAIN das consultas críticas, índices, migrations versionadas (NL-3.1), sqlfluff como lint de SQL, e LGPD no que é gravado (dados cifrados, índice cego). Pré-requisito: TST-T3 e TST-T7, NL-10.1 e as fatias de persistência NL-3.1, NL-3.4 e NL-3.7.
**Ferramentas:** EXPLAIN e EXPLAIN ANALYZE no MySQL 8.4 e no MariaDB 11.8, sqlfluff, revisão manual de migrations e índices.

## AUD-DEPS Dependências e acoplamento
Grafo de dependências entre bibliotecas e entre camadas, ciclos e acoplamento. O SBOM de NL-9.3 cobre licença e CVE, mas não o grafo. Pré-requisito: TST-T3 e TST-T7, NL-10.1 e NL-9.3.
**Ferramentas:** `cmake --graphviz` e revisão do grafo de dependências.

## AUD-FRAMEWORK Padrões Qt
Connect com ponteiro de função tipado, QPointer em objetos de vida curta, sinais e slots, model e view, uso correto da fachada QML. Pré-requisito: TST-T3 e TST-T7, NL-10.1 e NL-8.11.
**Ferramentas:** clazy (checks de Qt), revisão de padrões do framework.

## AUD-LANG Idiomas modernos da linguagem (prioridade baixa, do catálogo)
Uso de std::expected para erro, RAII, ausência de ponteiro cru em posse, idioms do C++23 que o GCC 13 do Mint compila (decisão D0.4b). Pré-requisito: TST-T3 e TST-T7, NL-10.1 e NL-0.4.
**Ferramentas:** clang-tidy (modernize, cppcoreguidelines), revisão de idioms.

## AUD-QUALITY Qualidade de código
Complexidade ciclomática, god classes, código morto, duplicação (regra de três, L-33). Pré-requisito: TST-T3 e TST-T7, NL-10.1 e NL-8.11.
**Ferramentas:** clang-tidy, lizard (complexidade), revisão de duplicação.

## Não aplicadas

- **AUD-COV Cobertura de testes**: não aplicada como meta. A L-35 proíbe meta numérica de cobertura; cobertura é consequência de TDD. O 70% do TESTES T1 foi registrado como desvio na NF-34 (b) do `GODS_LAWS.md`.

## Riscos aceitos

Aceites de risco de segurança e privacidade, com o controle compensatório e o jeito de verificá-lo. Cada aceite nomeia quem aceitou, quando e sobre qual commit. O arquivo não tinha seção de aceite; esta é a primeira.

### Cadeia do XSD de Produção Restrita de 24/11/2026

- **Aceite:** Narciso (CISO), 27/11/2026, 14:50, sobre o commit 04cbc91 da NL-3.L. Achado da revisão de segurança da Onda 3; a NL-3.L e o achado ficam em `TODO.md`.
- **Objeto:** o ZIP do XSD de Produção Restrita de 24/11/2026, SHA-256 `1ca83c1a7929f6d5684c9a17700fe3d3a375e4ea12b7ccb832bfc369768902c0`.
- **Risco:** o hash foi medido pelo próprio projeto. O gov.br não publicou um hash independente para conferir. O espelho do ZIP é a branch órfã `espelho-xsd`, commit `4e2ced7`, com o link raw fixado por esse SHA. O espelho mora no mesmo repositório que guarda o hash.
- **Por que o aceite:** quem troca o hash no repositório também troca o código que o confere, então o espelho não abre um domínio de confiança novo. Dois downloads do próprio gov.br, nos jobs `asan (fedora45)` e `nativo (mint22.3)` do run 46014900162, deram o mesmo hash. Isso mostra que o gov.br serve os mesmos bytes a dois runners; não prova que esse é o hash que o gov.br publica.
- **Controles compensatórios:**
  - o SHA-256 do ZIP é conferido em todo caminho de download: `tools/ci/baixar_zip_xsd.cmake`, `.github/workflows/ci.yml` e `flatpak/io.github.petrinhu.notalivre.yml`;
  - cada `.xsd` é conferido contra o `SHA256SUMS` versionado em `third_party/nfse-xsd/prodrest-20261124/`, pelo CMake desse diretório;
  - o SHA-256 desse `SHA256SUMS` é embutido na Mid (`NL_XSD_PRODREST_MANIFESTO_SHA256`, `third_party/nfse-xsd/prodrest-20261124/CMakeLists.txt:151`), e a validação recusa outro hash;
  - o parse é com NONET (`src/foundation/xml/parse_seguro.cpp:57`).
- **Pior caso:** um XSD adulterado afrouxa a validação local. A Sefin valida a emissão de novo.
- **O que a emissão de teste prova:** a emissão de teste aceita (DPS nº 10, HTTP 201, 27/11/2026, 14:31) corrobora o esquema, não os bytes do ZIP.
- **Não provado:** que o hash confere com o que o gov.br publicou. Não há fonte independente publicada pelo gov.br para o SHA-256 deste ZIP.
- **Como verificar:** baixar o ZIP direto do gov.br, numa pasta vazia fora do CI, e rodar `sha256sum` sobre ele; comparar cada `.xsd` com o `SHA256SUMS`. Se o gov.br passar a publicar um hash ou um manifesto assinado, conferir contra ele e reabrir este aceite.
- **Relação com outros itens:** o parecer K2 (licença CC BY-ND do gov.br sobre o XSD redistribuído) segue aberto em `TODO.md`, NL-I.393. Este aceite não o substitui.

### Cadeia do Anexo A v1.00 de 10/12/2025 (tabelas de municípios, países e localidades)

- **Aceite:** Narciso (CISO), 28/11/2026, 13:06, sobre o commit 46f61db da NL-3.M. Pedido da revisão de segurança da NL-3.M (security-engineer, 28/11/2026, 13:01, APROVA condicionado, achados M-1 e M-2); a NL-3.M fica em `TODO.md`.
- **Objeto:** o XLSX do Anexo A v1.00, 218140 bytes, SHA-256 `238b715ab2dcc2c9e0857c44d69048e0af806b45ec8499568342de4a37f4419d` (âncora em `tools/tabelas/fontes.json`), e os três JSON derivados dele no configure (`municipios.json`, `paises.json`, `localidades.json`), fixados em `third_party/nfse-tabelas/anexo-a-20251210/SHA256SUMS`.
- **Risco:** o mesmo modelo de confiança do XSD. O hash do XLSX foi medido pelo próprio projeto, e o gov.br não publica hash para conferir. O espelho é a branch `espelho-xsd`, commit `bde0e13`, com o link raw fixado por esse SHA, no mesmo repositório que guarda o hash. Há dois riscos que o XSD não tem:
  - os JSON são derivados, então o conversor (`tools/tabelas/converter.py`) entra na cadeia de confiança. O `SHA256SUMS` prova que o build gerou os mesmos bytes da conversão de 28/11/2026, não que a conversão esteja certa;
  - o conversor parseia o XML de dentro do XLSX no configure, uma superfície nova no build.
- **Por que o aceite:** como no XSD, quem troca o hash no repositório também troca o código que o confere, então o espelho não abre um domínio de confiança novo. O parse do XLSX só acontece depois que os bytes batem com a âncora, então a superfície do parser só é alcançada por quem já pode alterar o repositório.
- **Fatos e quem os mediu:**
  - medido pelo CISO em 28/11/2026: o blob do XLSX no commit `bde0e13` tem 218140 bytes e o SHA-256 da âncora, e `refs/heads/espelho-xsd` no origin aponta para `bde0e13`;
  - medido pelo projeto e relatado pelo revisor: o SHA-256 gravado em `fontes.json` (download de 25/10/2026) e o medido pelo main em 28/11/2026, na URL nova do gov.br, são iguais. São duas medições do projeto, não uma fonte independente;
  - relatado no `TODO.md` (NL-3.M): o run 46158328529, sobre o commit d68b78e, ficou verde nas 4 distros e no asan, com a conversão conferida contra o `SHA256SUMS`. O CISO não abriu o log desse run.
- **Controles compensatórios:**
  - o SHA-256 do XLSX é conferido em todo caminho de download: `tools/ci/baixar_zip_xsd.cmake`, chamado por `third_party/nfse-tabelas/anexo-a-20251210/CMakeLists.txt:65`; `.github/workflows/ci.yml` (que confere também que o hash do `env` é o de `fontes.json`); e `flatpak/io.github.petrinhu.notalivre.yml`, com `sha256` na fonte;
  - o conversor confere tamanho e SHA-256 dos bytes antes de abrir o ZIP e lê só esses bytes (`tools/tabelas/fontes.py:20-30`), recusa DOCTYPE e ENTITY pelo próprio expat antes do parse (`tools/tabelas/xlsx_leitor.py:50-69`), tem teto de 16 MiB por parte e de 256 entradas (`xlsx_leitor.py:20-21` e `:37-47`) e não extrai arquivo para o disco;
  - o conversor confere as contagens fixadas (5570 municípios, 250 países, 1 localidade) e a consistência linha a linha, e qualquer divergência sai com status 1 sem gravar nada; o CMake trata status diferente de zero como erro fatal;
  - os três JSON são comparados com o `SHA256SUMS` versionado, e qualquer divergência aborta o configure (`CMakeLists.txt:88-107` do mesmo diretório);
  - o SHA-256 desse `SHA256SUMS` é embutido na Mid (`NL_TABELAS_MANIFESTO_SHA256`, `src/mid/composicao/dps_validar.cpp:52`, com `static_assert` de 64 caracteres), e a carga (`src/mid/tabelas/carregar_catalogo.cpp:211`) confere o pino, depois o hash de cada JSON e só então faz o parse, com os códigos validados pelo domínio;
  - o `dps validar` e o `emitir` (antes da senha e de novo na fachada) passam pela mesma carga com o pino embutido (`apps/cli/comando_dps_validar.cpp:75`, `apps/cli/comando_emitir.cpp:103`, `src/mid/composicao/emissao_cli.cpp:193`), e falha de carga para a operação: no `dps validar`, como erro de ambiente; no `emitir`, com a linha de DPS reprovada, que é enganosa para ambiente (NL-I.400), mas a emissão para;
  - a chave `[tabelas]` só pode ser definida em Homologação (`apps/cli/configuracao_cli.cpp:53-55`), e mesmo lá o pino vale.
- **Lacuna aceita (BAIXA):** algumas exceções do leitor (por exemplo índice ou número inválido numa célula, ou entrada cifrada no ZIP) não são capturadas pelo conversor (`converter.py:142`) e saem com traceback e status 1. A falha é fechada (o configure para), e só é alcançada depois de o SHA-256 bater. O conserto, capturar essas exceções e sair pelo mesmo caminho de parada, vai à INBOX.
- **Pior caso:** uma tabela adulterada afrouxa E0238, E0246 e E0302 na conferência local, e a Sefin aplica as mesmas regras de novo. Ou a tabela bloqueia DPS válida: o emitente não emite pelo app até sair uma versão nova, porque o pino embutido não tem contorno pelo usuário. Esse é um risco de disponibilidade, que o XSD também tem, mas aqui ele vem de dado. O mesmo efeito vem de tabela vencida: a v1.00 fica fixada até uma fatia trocar a âncora.
- **Não provado:**
  - que o SHA-256 do XLSX confere com o que o gov.br publicou. O gov.br não publica hash para este arquivo;
  - que a conversão está correta além das contagens e da consistência que o conversor confere;
  - que um mutante na ordem ou na presença das conferências da carga morre nos testes. A mutação dos passos 2 e 5 roda pela NF-12 e vai à decisão do líder, pela decisão dele de 21/11/2026 sobre mutação e sabotagem em segurança. **Provado depois, em 28/11/2026:** no run 46166336001 (commit 06de792), os mutantes do catálogo (pino sem conferência, hash por arquivo sem conferência, guarda de [tabelas] desligada e parse antes do hash) deram encontradas=4 aplicadas=4 mortas=4 sobreviventes=0, cada morte pela asserção exata do slot; conferido pelo Narciso às 14:00.
- **Como verificar:**
  - baixar o XLSX direto do gov.br, numa pasta vazia fora do CI, e rodar `sha256sum` sobre ele; comparar com a âncora;
  - comparar os códigos de `municipios.json` com a lista de municípios do IBGE e os de `paises.json` com a ISO 3166-1 alfa-2, que são fontes independentes do gov.br/nfse, e explicar cada diferença de contagem (a tabela tem 250 países; o número de códigos atribuídos da ISO 3166-1 não foi conferido para este registro);
  - se o gov.br passar a publicar hash ou manifesto assinado, conferir contra ele e reabrir este aceite.
- **Relação com outros itens:** o parecer K2 segue aberto em `TODO.md` (NL-I.077 e NL-I.393). Os JSON são derivados de dado sob CC BY-ND, o que torna o K2 mais relevante para esta cadeia do que para o XSD intacto. Este aceite não o substitui.

### Cópia do banco sem chave própria (NL-3.1c)

- **Aceite:** Narciso (CISO), pelo parecer de 28/11/2026, 16:01, sobre a decisão do líder de 28/11/2026, por AskUserQuestion, verbatim: "Sem chave, risco registrado (Recomendado)" (pergunta P1 do plano da fatia, `docs/pesquisa/onda3_NL-3.1c_plano.md`, seção 8; nas marcas deste registro, `plano:N` é a linha N desse arquivo no commit `632e7ea`, e as outras linhas citadas também são desse commit; FATO: `plano:22` e `plano:871`), e sobre o commit do passo 7b da NL-3.1c. A NL-3.1c e as pendências deste aceite ficam em `TODO.md` (FATO: `TODO.md:303` e `TODO.md:182-207`).
- **Objeto:** a cópia do banco que o app vai gerar antes de cada migração, cujo chamador é da NL-3.1d, e provar num banco temporário (FATO: `plano:84`, `plano:216` e `plano:861`). O arquivo, no formato 1, fica em `$XDG_DATA_HOME/notalivre/copias/`, sem chave própria, e o que estiver cifrado no banco vai nele byte a byte (FATO: `plano:131`, `plano:137` e `plano:170`). O banco reservado `notalivre_restauro` recebe a restauração, é conferido linha a linha e é apagado no fim (plano da fatia, seções 1 e 2; ADR-0009, `docs/adr/0009-copia-do-banco-e-prova-de-restauracao.md`; FATO: `plano:184`, `plano:203` e `plano:209`).
- **Risco:** sem chave própria, a cópia prova que não estragou por acidente (SHA-256 do arquivo) e, durante a migração, que é a mesma que acabou de ser feita (SHA-256 da memória, condição C2; FATO: `plano:277` e `plano:861`). Ela não prova que ninguém com acesso à pasta do usuário, ou a um backup dela, a trocou por outra mais antiga fora da migração, alterou uma coluna em claro (datas e números ficam legíveis), removeu uma linha ou voltou um campo cifrado ao valor antigo da mesma linha, que tem a mesma AAD (achado M-5 do CISO; FATO: `plano:264`, `plano:278` e `plano:861`). A tag GCM de cada campo, quando a NL-3.3 e a NL-3.4 existirem, acusa só valor alterado e valor trocado entre linhas ou colunas (plano da fatia, seção 4.2; FATO: `plano:277`); pela medição do plano em `46e38eb` (seção 0.1), nenhuma chave de dados existe no código (FATO: `plano:82`). O arquivo também não tem a cifra do InnoDB (C3.4; FATO: `plano:139`).
- **Por que o aceite:** redação do CTO na P1 (plano da fatia, seção 8; FATO: `plano:867`), não verbatim do líder. Quem altera a cópia na pasta, ou num backup dela, já tem o acesso que altera o banco, ou leva o segredo junto (FATO: `plano:867`). O selo com o segredo deste computador (opção 2) só protegeria a cópia levada sozinha para fora, sem o segredo, caso que ainda não existe (FATO: `plano:864` e `plano:867`). A senha própria da cópia (opção 3) mudaria a decisão de 04/11/2026 e poria uma senha que, esquecida, perde a cópia justo quando ela é necessária (FATO: `plano:865` e `plano:867`). Quem tem escrita na pasta do usuário, ou num backup dela, está no mesmo domínio que já permite escrever no banco: a senha do banco fica em arquivo só do dono (NF-30), e valem os residuais C3.1 e C3.8 (plano da fatia, seção 4.2; FATO: `plano:278`).
- **Condições do aceite** (parecer do Narciso, 28/11/2026, 16:01; plano da fatia, seção 4.2; FATO: `plano:279-282`):
  - **C1:** a NL-3.1d mantém a conferência de 100% entre o temporário e o banco real ao vivo, com quem escreve excluído, antes de migrar. Se ela for cortada, o aceite cai (FATO: `plano:280`). **Como verificar:** na revisão de segurança da NL-3.1d, conferir no plano e no diff dela que a conferência ao vivo roda antes da migração, com quem escreve excluído, e que o teste dela foi visto vermelho e depois verde (L-35; INFERÊNCIA deste registro, com base em `plano:280`). Itens na INBOX: NL-I.422 e NL-I.414 (FATO: `TODO.md:198` e `TODO.md:190`). Em 29/11/2026, a NL-3.1d segue pendente no `TODO.md` (FATO: `TODO.md:304`).
  - **C2:** o SHA-256 da geração vive só na memória do processo, com geração e restauração na mesma execução, e nunca é gravado ao lado da cópia como prova (FATO: `plano:281`). **Como verificar:** nesta fatia, a prova recebe o `CopiaGerada` que a geração devolveu, com o SHA-256 (FATO: `src/mid/include/nl/mid/persistencia/copia_seguranca.h:58-62` e `:207-209`), e recusa arquivo trocado antes do temporário e entre as passadas (slots `arquivoTrocadoRecusadoAntesDoTemporario` e `arquivoTrocadoEntrePassadasRecusado`, FATO: `tests/unit/mid/persistencia/tst_prova_restauracao.cpp:856` e `:869`); o mutante M12 morreu no run 46252445438 (relato do main, plano da fatia, DA-3.1c.66; FATO: `plano:818`). Na NL-3.1d, conferir no diff que o SHA-256 esperado só chega à prova, à migração e à troca como valor da memória, e nunca é lido de arquivo (NL-I.423 e NL-I.427, FATO: `TODO.md:199` e `TODO.md:203`; o procedimento é INFERÊNCIA deste registro, com base em `plano:943` e `plano:947`).
  - **C3:** o aceite se reabre no primeiro destes três: o botão "Salvar cópia em outro lugar", o "Voltar à cópia" ou o marco da Fase 0, em que o formato congela (FATO: `plano:147` e `plano:282`). **Como verificar:** cada gatilho tem linha na INBOX que nomeia a reabertura (NL-I.406, NL-I.407 e NL-I.418; FATO: `TODO.md:182`, `TODO.md:183` e `TODO.md:194`); o marco da Fase 0 é o primeiro registro em `docs/auditoria/deploys/` (FATO: `GODS_LAWS.md:161`), e em 29/11/2026 `git ls-files docs/auditoria/deploys` não lista nada (FATO, medido no passo 7b).
- **Controles compensatórios:**
  - pasta 0700, aberta sem seguir link simbólico, e arquivo que nasce 0600, sem nome, e nunca sobrescreve outra cópia (mutantes M1 a M4; FATO: `plano:171-172` e `plano:296-299`);
  - SHA-256 do arquivo conferido antes de qualquer parse (M5 e M6), e leitor estrito, que recusa comprimento além do arquivo (M7), sem SQL vindo do arquivo e com a estrutura só do binário (FATO: `plano:201`, `plano:264` e `plano:300-302`);
  - SHA-256 da memória contra a troca da cópia no fluxo da migração (C2 e M12; FATO: `plano:201`, `plano:265` e `plano:307`);
  - completude na geração e recusa de schema mais novo (M13 e M14), e a prova em três conferências: arquivo íntegro e o mesmo, estrutura igual (M16) e linhas iguais, linha a linha (M11) (plano da fatia, seção 2.2; FATO: `plano:154`, `plano:189`, `plano:201-203`, `plano:306`, `plano:308-309` e `plano:311`);
  - guardas do único DROP do app: nome reservado, trava própria, regra única do resto, descarte em toda falha e sessão do temporário conferida (M8, M9, M10, M15 e M17; linha C3.10; FATO: `plano:186-191`, `plano:209`, `plano:303-305`, `plano:310` e `plano:312`);
  - os 17 mutantes da cópia, aprovados pelo líder, mortos no run 46252445438, sem sobrevivente (relato do main, plano da fatia, DA-3.1c.66; FATO: `plano:291` e `plano:818`), pelo passo da mutação da cópia no job nativo ubuntu26.04 (FATO: `.github/workflows/ci.yml:617-623`).
- **Residuais aceitos:**
  - **BAIXO do caso vazio** (Narciso, 28/11/2026, 16:46; plano da fatia, seção 2.1, passo e; FATO: `plano:190`): a conta do produto não enxerga gatilho nem rotina (FATO pelo manual do MySQL 8.4, `plano:155`; INFERÊNCIA do plano, na mesma linha: nem evento, e o mesmo no MariaDB), então um banco reservado "vazio" para ela pode ter objeto criado por um administrador do servidor, que é reaproveitado e apagado junto no descarte (linha C3.10; FATO: `plano:190`).
  - **Objeto criado por um administrador do servidor, fora do app** (plano da fatia, seções 1.4 e 4.1; linha C3.10): gatilho, rotina ou evento criado assim não entra na cópia nem volta na restauração (FATO: `plano:155` e `plano:271`). É o mesmo domínio de risco do BAIXO do caso vazio, acima (FATO: `plano:190`).
  - **BAIXO da decisão do resto e do DROP fora de uma operação atômica** (revisão de segurança do passo 4; plano da fatia, seção 4.1, que o registra para este aceite; FATO: `plano:269`): um ator fora do app que crie tabela no banco reservado entre a leitura e o DROP perde essa tabela (FATO: `plano:269`). A trava `nl_restauro` impede outro restauro do app nesse intervalo (linha C3.10; FATO: `plano:269`).
  - **Cópia apagada ou trocada antes da troca** (achado B-2 do CISO; linha C3.11): nesta fatia não há troca, e a conferência logo antes da troca é requisito da NL-3.1d (NL-I.427; FATO: `plano:272`, `plano:947` e `TODO.md:203`).
  - **Log binário do servidor** (achado M-6 do CISO; linha C3.12): cada prova regrava o banco inteiro no log binário, quando ele está ligado, com os campos cifrados e os metadados em claro (FATO: `plano:273`). Os padrões de cada família vêm do parecer do CISO e não foram relidos (NÃO MEDIDO: `plano:913`). Vai à NL-3.6 e ao CLO (NL-I.417; FATO: `plano:933` e `TODO.md:193`).
  - **Ressalvas da segurança na mutação do 6b** (plano da fatia, DA-3.1c.66; FATO: `plano:820-827`), sem mudar o código:
    - M3: depende do umask 0022 do runner; com umask 077, o 0644 vira 0600 e o mutante sobrevive (FATO: `plano:821`);
    - M4: morre pelo caminho do `O_TMPFILE`; o ramo do `renameat2` (FATO: `src/mid/persistencia/arquivo_copia.cpp:286-287`) não é mutado e tem só o teste `fallbackNuncaSobrescreve` (NL-I.420; FATO: `plano:818`, `plano:822`, `plano:936` e `TODO.md:196`);
    - M6: é a aproximação de um byte do corpo interpretado antes do SHA-256, porque o tipo impede o parse do cabeçalho antes da conferência (DA-3.1c.65; FATO: `plano:805-808` e `plano:823`);
    - M12: tira só a comparação da abertura; o fechamento continua comparando, e a morte vem pela ordem do diário (FATO: `plano:824`);
    - M13: morre pelo código errado (`copia.estrutura_divergente` no lugar de `copia.tabela_fora_do_catalogo`), e não pelo caminho desenhado (FATO: `plano:801`, `plano:825` e `tests/unit/foundation/sql/tst_copia_catalogo.cpp:174`).
  - **Texto do servidor no `Erro` da Foundation, fora da cópia** (plano da fatia, seção 10, item n; NL-I.419; FATO: `plano:935` e `TODO.md:195`): a cópia troca, na borda dela, a mensagem de todo erro que não é `copia.*` por uma mensagem fixa por código (DA-3.1c.54; FATO: `plano:673`), e o resto do app continua levando o texto do servidor na mensagem do `Erro` (FATO: `plano:935`).
  - **A linha NL-COPIA-MEDIDA fora do log do CI** (plano da fatia, seção 10, item p; NL-I.421; FATO: `plano:937` e `TODO.md:197`): o tempo, o tamanho e o pico de memória da cópia grande seguem NÃO MEDIDOS (`plano:937`). A medida não é portão: o slot `copiaGrandeMedida` confere só a igualdade (plano da fatia, seção 5.3; L-43; FATO: `plano:371` e `plano:828`).
- **Pior caso** (leitura do plano da fatia, seções 4.1 e 4.2; INFERÊNCIA deste registro, com base em `plano:265` e `plano:278`): quem escreve na pasta do usuário, ou num backup dela, põe no lugar uma cópia mais antiga, ou muda nela uma data, um número ou uma linha, e o usuário a restaura fora do fluxo da migração. Esse fluxo ainda não existe, e o "Voltar à cópia" reabre este aceite (C3; FATO: `plano:86` e `plano:282`). No fluxo da migração, a cópia trocada é recusada pelo SHA-256 da memória (C2; FATO: `plano:201` e `plano:265`).
- **Não provado:**
  - a conferência de 100% ao vivo e a troca, que são da NL-3.1d (C1 e C2; FATO: `plano:205` e `plano:216`);
  - os padrões do log binário em cada família (NÃO MEDIDO: `plano:913`);
  - o tempo, o tamanho e o pico de memória da cópia grande (NÃO MEDIDO: `plano:902` e `plano:937`; NL-I.421);
  - o DROP DATABASE interrompido no MySQL 8.0 e 8.4, que pode exigir limpeza manual (NÃO MEDIDO: `plano:211` e `plano:904`; plano da fatia, seção 2.3);
  - o `fsync` do arquivo e da pasta, que não é observável em teste de unidade e fica na revisão do diff pelo security-engineer, sem mutante (plano da fatia, seção 4.4; FATO: `plano:314`).
- **Como verificar:**
  - no run de cada fechamento (desde a NL-I.369, 28/12/2026; antes, de cada mudança que tocasse os caminhos da cópia), o passo da mutação da cópia, no job nativo ubuntu26.04, imprime `mutantes copia (17 mutantes em 19 pares): encontradas=19 aplicadas=19 mortas=19 sobreviventes=0`, os mesmos 17 mutantes em 19 pares (formato da linha em `tools/mutacao/mutante_copia.sh:237-238`; FATO: a condição do passo em `.github/workflows/ci.yml:619`, o resultado do run 46299035584, sobre o `632e7ea`, lido por `gh` em 29/11/2026, e o de antes, com 17 pares, do run 46252445438 em `plano:818`), e cada job `banco` e `banco-fechamento` confere 64 slots por par (FATO: `.github/workflows/ci.yml:859`, `:1005`, `:1008` e `:1011`);
  - cada condição, pelo jeito escrito nela, acima.
- **Relação com outros itens:** a ADR-0009 (`docs/adr/0009-copia-do-banco-e-prova-de-restauracao.md`); as linhas C3.9 a C3.12 de `docs/seguranca/modelo-de-ameacas.md` e a linha da NL-3.1d na seção 8 dele (FATO: `docs/seguranca/modelo-de-ameacas.md:97-100` e `:197`); os itens NL-I.406 a NL-I.431 da INBOX do `TODO.md` (FATO: `TODO.md:182-207`), com as heranças da NL-3.1d (NL-I.414 e NL-I.422 a NL-I.430) e da NL-3.6 (NL-I.408, NL-I.417 e NL-I.431). Este aceite não substitui a conferência de 100% ao vivo da NL-3.1d (C1; FATO: `plano:280`).
