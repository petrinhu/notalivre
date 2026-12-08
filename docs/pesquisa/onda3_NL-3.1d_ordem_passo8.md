<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 8 da NL-3.1d, a migração contra o servidor

Caetano (CTO), 08/12/2026, em modo autônomo do líder ("clevel decide duvidas"). Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, HEAD `f9c9a78` (passo 7 inteiro commitado, R7a a G7d). **Emendada** sobre `fbf97f8`, depois das revisões de segurança e do tech-lead e da decisão 13.1 do Narciso: o texto das seções 0 a 12 já está emendado no lugar, e a seção 14 diz o que mudou, o que foi rejeitado e por quê. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 5.3, linhas do 8a, 8b e 8c; 5.4; linhas 8a, 8b e 8c da tabela da seção 6; DA-3.1d.9, .13 e .15; seção 11, itens (o) e (w)(4); respostas do líder P1, P3, P5 e P6). Contrato do harness: `onda3_NL-3.1d_ordem_passo11.md`, seção 2.2. Pendências herdadas: `onda3_NL-3.1d_ordem_passo1_adendo.md` seção 5; `ordem_passo4.md` decisão 6; `ordem_passo6a.md` seção 11; `ordem_passo6c.md` decisões 6 e 10, seção 4.6 (S1, S2, B1 e S5 do 8a) e E6; `ordem_passo7.md` seções 3.13 e 12. Modelo de forma: `onda3_NL-3.1d_ordem_passo7.md`.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte (8a, 8b, 8c), instância nova a cada parte, modelo haiku; o R e o G da mesma parte podem ser instâncias diferentes. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas três partes (a troca e a limpeza mexem em dado do usuário no servidor: NF-17 "apagar dado"); `qa-engineer` no 8a e no 8c (arnês novo, slot medido, rótulos do harness). O main, ao despachar, põe no prompt o caminho absoluto dos manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (em especial `TESTES.md` e `CONTRACT.md`).

**O passo sai em três partes, em série, cada uma com R e G próprios:**

| Parte | Camadas | Assunto |
|---|---|---|
| 8a | Mid (composição) e integração | a composição real `OperacoesReaisDaMigracao` (as 15 frentes, o relógio real, o log com a allowlist), e a migração inteira contra o servidor nas duas famílias: troca e conferência, conta de 8 privilégios, falha antes da troca, escrita alheia pega pela conferência ao vivo, chave estrangeira recusada sem DDL, troca ocupada sem efeito, marca apagada antes da troca |
| 8b | Mid (composição) e integração | as frentes da limpeza e da retenção ligadas ao real, e o anterior no servidor: guardado depois da troca, apagado na abertura pelo relógio do servidor (injetado por dado), e a segunda migração no `nl_ant2_` com cada lugar no próprio prazo |
| 8c | Foundation, Mid e integração | o código 3678 com nome próprio e o salto ao segundo nome reservado nas duas famílias (diretório preso), a soltura explícita da trava da base no migrador, e a medida da migração com a fixture realista nos 2 pares do ubuntu26.04 |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e com o CI verde (o R da parte seguinte não espera o CI do G anterior só se o main decidir; o padrão é esperar). A N1 está decidida (seção 13.1: opção 1, com cinco condições); o G8c só começa depois da revisão do Narciso sobre o R8c.

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita e faz o push, R e G em pushes separados.

**Nada do passo 8 é ligado ao app:** a composição nasce pública na Mid, mas nenhum binário do produto (`apps/`, `src/mid/composicao`) a chama nesta fatia. A chamada na abertura e na tela é da NL-3.8, sob a NF-17 e a L-70 (seção 11). Nenhum dado de usuário real é tocado: os testes usam bancos `notalivre_teste_*` criados e apagados pelo próprio slot.

## 0. Leia antes, e pare se a ordem divergir do código

- **Todas as partes:** `src/mid/include/nl/mid/persistencia/migracao_banco.h` inteiro (as 15 referências de `OperacoesDaMigracao`, `migrarBanco`, `retencaoNaAbertura`, `ResumoDaRetencao`, `estadoDoRealSobre`, `cofresSemGancho`, `ConfirmacaoDaMigracao::doUsuario`, `ObservadorDaMigracao`); `src/mid/persistencia/migracao_banco.cpp:280-349` (`migrarBanco`, passos 0 a 3 e o fim); `src/mid/include/nl/mid/persistencia/operacoes_copia_banco.h` (`OperacoesReaisDaCopia`, `geracao()`, `restauracao()`, `conferencia()`); `src/mid/persistencia/operacoes_copia_banco.cpp:220-430` (o `Adaptadores`, `erroDaTroca`, `TrocaSqlNoReal`, `restaurarEsperaNaExcecao`); `src/mid/persistencia/adaptadores_copia.h` inteiro; `src/mid/persistencia/registro_da_migracao.h` e `.cpp` (`RegistroEmLog`, `allowlistDaMigracao`, `catalogoDeEventosDaMigracao`); `src/mid/persistencia/fonte_de_tempo.cpp`; `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` (`validarCatalogoDoProduto`); `src/foundation/log/include/nl/foundation/log/log.h` e `log.cpp:136-170` (a linha JSON: `"evento":"<nome>"`); `tests/integracao/banco/tst_copia_banco.cpp:1-330` (ajudantes do namespace anônimo, `prepararBanco`, `cleanup()` em `:687`), `:1182-1214` (`restoVazioComOutraCollationRecusado`) e `copiaGrandeMedida`; `tests/integracao/banco/ambiente_banco.h` (`usuario` é a conta de administração do teste, `usuarioProduto` a do produto); `tests/integracao/banco/CMakeLists.txt` inteiro; `.github/workflows/ci.yml:880-910` (`slots:`); `tests/unit/mid/persistencia/falsa_copia.h` (`catalogoDeTeste`, `conjuntoDoPar`, os literais do par).
- **8a, mais:** `src/mid/persistencia/pre_troca.cpp` (onde `lerValorDaMarca` é lida, `:60`); `preservacao_do_temporario.cpp` (se a conferência da preservação, P5, lê a marca); `troca_do_banco.cpp:90-125` (P6 e P7, `depoisDoErroDaTroca`); `conferencia_ao_vivo.cpp`.
- **8b, mais:** `src/mid/persistencia/retencao_abertura.cpp` inteiro; `tests/unit/mid/persistencia/tst_retencao_abertura.cpp` (`prazoDaCopiaNaAbertura`) e `falsa_copia.h` (`possuiABase`, `bancoDaConexaoReal`, os ganchos opt-in); `src/foundation/sql/trava_da_base.cpp` e `trava_migracao.cpp` (`respostaDaPosse`: NULL é `false`); `retencao.h` (`kGuardaDoAnteriorSegundos` = 48 h, `kGuardaDaCopiaSegundos` = 30 dias); `estado_do_real_sql.cpp` (o SELECT do `troca_em` e o `agoraDoServidor`); `banco_temporario.cpp:140-170` (a marca: `troca_em DATETIME`, gravada com `UTC_TIMESTAMP()`).
- **8c, mais:** `src/foundation/sql/erros.cpp` (`erroDeExecucao`); `src/foundation/sql/privado/nl/foundation/sql/trava_da_base.h` inteiro; `src/foundation/sql/migracao_aplicacao.cpp:100-150` (`migrar`); `src/mid/persistencia/banco_temporario.h:120-130` (`kCodigoDoDiretorioPreso`) e `banco_temporario.cpp:100-125` e `:218-270` (`decidirResto`, `nomeDoBancoDeTrabalho`, `prepararTemporario`); `tests/unit/foundation/sql/tst_sql_validacao.cpp:141-147`; `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` (`semTextoDoServidorEmTodoCodigoDoBanco`); `tests/integracao/banco/tst_migrador_banco.cpp` (slots de `:245-260`); `tools/conteiner/integracao_banco.sh:110-230` e `ctest_banco_no_conteiner.sh:35-45` (rodadas e rótulos); `onda3_NL-3.1d_ordem_passo11.md` seção 2.2 inteira.

Pare e devolva ao CTO, sem contornar, se:

1. `migrarBanco` ou o caminho da migração usar `operacoes.limpeza` ou `operacoes.retencao` (a decisão 4 da seção 10 supõe que não).
2. A conferência da preservação (P5) ou outra etapa entre P5 e a pré-troca ler a marca do temporário antes de `pre_troca.cpp:60` (muda o código esperado de `marcaApagadaAntesDaTrocaNaoTroca`).
3. `retencaoNaAbertura` recusar a marca cujo `troca_em` foi mudado por `UPDATE` (por exemplo, por soma de conferência), o que invalida a injeção do relógio por dado do 8b.
4. O catálogo de migrações do Foundation (`catalogoDe`) recusar o texto `DO RELEASE_ALL_LOCKS()` como migração embutida (slot do 8c, seção 4.3).
5. `OperacoesReaisDaCopia` não expuser, por `geracao()` e `restauracao()`, as frentes `tempo`, `conexao`, `origem`, `consulta`, `ddl` e `arquivos` que `OperacoesDaMigracao` pede.
6. Alguma fixture desta ordem não puder ser montada como descrita, ou o `Executor` não puder ser aberto numa segunda thread (slot `trocaOcupadaNaoDeixaEfeito`).
7. `migrarBanco` embrulhar o erro do DDL do temporário em outro código que não `sql.execucao` (slot `falhaAntesDaTrocaDeixaOOriginal`).
8. `migrarBanco` ou a retenção consultarem `operacoes.cofres` sem coluna cifrada no catálogo (hoje `estadoDosCofres`, `entrada_do_estado.cpp:133`, só lê o gancho quando uma cifrada sai; os catálogos desta ordem não têm cifrada, e `cofresSemGancho()` basta).
9. `SELECT RELEASE_ALL_LOCKS()` não rodar pela sessão do app numa família, ou o `Executor` não aceitar a chamada de dentro do observador em P8 (slot `posseCaiNaLimpezaNaoApagaMais`, emenda 14).

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

- **MySQL 8.4 Reference Manual, 15.1.20.5 FOREIGN KEY Constraints** (lido em 08/12/2026, https://dev.mysql.com/doc/refman/8.4/en/create-table-foreign-keys.html): criar a restrição exige o privilégio REFERENCES na tabela pai. Consequência: a conta do produto (8 privilégios, `tools/conteiner/banco/sql_root.sh:54`, sem REFERENCES) não cria a chave estrangeira do slot `chaveEstrangeiraRecusadaSemDdl`; o arnês a cria pela conta de administração do teste (`usuario`), e o produto só a encontra.
- **MySQL 8.4 Error Reference**, já citado verbatim na decisão 6 da `ordem_passo4.md`: "Error number: 3678; Symbol: ER_SCHEMA_DIR_EXISTS". No MariaDB 11.8 o comportamento com o diretório sem `db.opt` é INFERÊNCIA do plano (seção 11, item (o)): o diretório aparece como banco vazio, com o conjunto e a collation padrão do servidor, e `decidirResto` devolve `Recusar`. A linha `NL-BANCO-PRESO ... visivel_como_banco=<sim|nao>` do harness (passo 11) e o R8c medem.
- **Medidas do CI** (`NL-COPIA-MEDIDA`, runs do 7d): cópia de 8 MiB mais prova em 1,1 a 1,4 s, pico perto de 37 MB. Base da estimativa de tempo da fixture realista (seção 10, decisão 10).
- **`fcntl(2)`, `F_DUPFD_CLOEXEC`** (man7.org, https://man7.org/linux/man-pages/man2/fcntl.2.html): o descritor novo aponta para a mesma descrição de arquivo aberta, com `FD_CLOEXEC`. Consequência: a segunda posse da pasta de cópias (seção 2.2, regra 10) é o mesmo diretório já conferido, sem reabrir pelo caminho.
- **MySQL 8.4 Reference Manual, 15.5 Prepared Statements, "SQL Syntax Permitted in Prepared Statements"** (lido em 08/12/2026, https://dev.mysql.com/doc/refman/8.4/en/sql-prepared-statements.html): `DO` e `SELECT` constam da lista; `USE` não ("Other statements are not supported"). O executor só prepara (`src/foundation/sql/preparado.cpp:22`, sem `mysql_select_db`). Consequências: no MySQL, o `DO RELEASE_ALL_LOCKS()` do 8c é preparável (o MariaDB segue NÃO MEDIDO, decisão 9); o slot de posse do 8b usa `SELECT RELEASE_ALL_LOCKS()`; e a troca de banco da sessão no meio da limpeza não é alcançável pela integração nos 7 pares MySQL (emenda 14, segurança 2).
- **Contrato do harness:** seção 2.2 da ordem do passo 11. O preset `banco` filtra `^banco$`; por isso todo slot com rótulo próprio leva também `banco` (`LABELS "banco;banco_preso_primeiro"`).

## 2. Parte 8a: a composição real e a migração contra o servidor

### 2.1 Arquivos

**Pode tocar:**

- Novo `src/mid/include/nl/mid/persistencia/operacoes_migracao_banco.h` e novo `src/mid/persistencia/operacoes_migracao_banco.cpp` (composição; NF-02: Mid, inclui Foundation `sql` e `log`, nunca o contrário).
- `src/mid/persistencia/adaptadores_copia.h` (declaração de `RelogioDaMigracaoDoSistema`) e `src/mid/persistencia/fonte_de_tempo.cpp` (definição).
- `src/mid/CMakeLists.txt` ou o `CMakeLists.txt` da persistência (o `.cpp` novo na `nl_mid_persistencia`).
- `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` e o `CMakeLists.txt` dele (slot novo).
- Novos `tests/integracao/banco/tst_migracao_sql_banco.cpp`, `tests/integracao/banco/arranjo_do_produto.h`, `tests/integracao/banco/catalogo_migracao_banco.h`; `tests/integracao/banco/CMakeLists.txt`.
- `.github/workflows/ci.yml`: só as quatro linhas `slots:` do job `banco`, com a conta no comentário (plano 5.4).
- `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`, no G, com a conta no comentário.

**Não pode tocar:** `src/mid/composicao/**`, `apps/**`, `src/foundation/sql/**` (inteiro no 8a), `operacoes_copia_banco.cpp` e `.h`, `migracao_banco.cpp`, `retencao_abertura.cpp`, `tst_copia_banco.cpp`, `tst_travas_banco.cpp`, `tools/**`, `docs/adr/**`, o plano.

O nome do executável é `tst_migracao_sql_banco`, nunca `tst_migracao_banco` (alvo de unidade já existente; `ordem_passo6a.md` seção 11).

### 2.2 Contrato

```cpp
namespace nl::mid::persistencia {
/// Dona das frentes reais da migração e da retenção. Não copia nem move: as frentes guardam referências umas às outras.
class OperacoesReaisDaMigracao {
public:
    OperacoesDaMigracao& operacoes() noexcept;
    const CatalogoDeCopia& produto() const noexcept;   // a cópia do catálogo que as frentes usam
    // privado: o catálogo (cópia própria), OperacoesReaisDaCopia, o Log, o RegistroEmLog, os adaptadores e o struct montado
};

/// Valida o catálogo (validarCatalogoDoProduto) antes de ligar qualquer frente; o primeiro erro sai sem nada aberto.
[[nodiscard]] std::expected<std::unique_ptr<OperacoesReaisDaMigracao>, nl::base::Erro> operacoesReaisDaMigracao(
    nl::foundation::sql::Executor& executorDoApp, PastaCopias pasta, AbrirConexaoPeloNome abrirPeloNome,
    std::span<const nl::foundation::sql::MigracaoEmbutida> migracoes, CatalogoDeCopia produto,
    std::ostream& destinoDoLog, std::unique_ptr<VersoesDosCofres> cofres);
}
```

Regras da composição (G8a):

1. **Catálogo:** a fábrica recebe o catálogo por valor e guarda a cópia; `TrocaSqlNoReal` e `LimpezaSqlNoReal` guardam referência a essa cópia, que vive enquanto o objeto vive. `validarCatalogoDoProduto(produto)` roda antes de qualquer outra coisa, e o erro dele sai como veio. Isso cobre também a retenção, que não valida o catálogo.
2. **Reuso, sem gêmeo (L-17):** a composição é dona de um `OperacoesReaisDaCopia` e liga `tempo`, `conexao`, `origem`, `consulta`, `ddl` e `arquivos` pelas referências de `geracao()` e `restauracao()`. Nenhuma frente da cópia é escrita de novo.
3. **Mesmo executor (S2 do 8a, `ordem_passo6c.md` 4.6):** `PosseSqlDasTravas` e `TrocaSqlNoReal` recebem o mesmo `executorDoApp`; `EstadoDoRealSql` (`estadoDoRealSobre`) também. A composição não fecha a sessão no fim: a sessão é do app, e quem a abriu a fecha.
4. **Log (S5 do 8a):** a composição monta o `nl::foundation::log::Log` sobre `destinoDoLog`, com o serviço `"migracao"` (texto fixo, sem nome de banco), `allowlistDaMigracao()` e `catalogoDeEventosDaMigracao()` e mais nada, e o `RegistroEmLog` sobre ele. Abrir o arquivo de destino (0600) é de quem chama, na NL-3.8 (seção 11).
5. **Relógio:** `RelogioDaMigracaoDoSistema`, sobre `std::chrono::steady_clock`, em milissegundos, declarado em `adaptadores_copia.h` e definido em `fonte_de_tempo.cpp` (uma função, um assunto: NF-32).
6. **Cofres:** o `unique_ptr<VersoesDosCofres>` recebido; quem chama hoje passa `cofresSemGancho()`.
7. **Limpeza e retenção no G8a:** as frentes `limpeza` e `retencao` ficam ligadas a um adaptador "ainda não ligado", privado do `.cpp` novo, que devolve `Erro{"migracao.nao_implementado", nullopt, "a limpeza ainda não está ligada nesta versão"}` em todo método. O código existe só entre o G8a e o G8b; o G8b o apaga e prova a ausência por `grep -rn migracao.nao_implementado src` vazio.
8. **B1 do 8a:** exceção do descarte depois do resultado gravado continua exceção; a composição não a engole.
9. **S1 do 8a:** a composição não mexe em `lock_wait_timeout`; o slot `trocaOcupadaNaoDeixaEfeito` prova que a sessão volta ao valor de antes depois da troca recusada.
10. **Duas posses da pasta de cópias:** `PastaCopias` só se move, e `OperacoesReaisDaCopia` (cópia) e `ArquivosDaRetencaoEmDisco` (retenção) recebem cada um a sua. A fábrica, antes de mover a recebida para `OperacoesReaisDaCopia`, cria a segunda por `PastaCopias(::fcntl(pasta.descritor(), F_DUPFD_CLOEXEC, 0))` e a guarda; com `-1`, devolve `Erro{"copia.pasta_indisponivel", nullopt, "a pasta de cópias não pôde ser aberta de novo"}` (código novo, seção 8). No G8a a segunda posse fica guardada sem uso; o G8b a entrega a `ArquivosDaRetencaoEmDisco`. A assinatura da fábrica não muda entre o 8a e o 8b.
11. **Fábrica atomizada (NF-32, emenda 14, tech-lead 2):** `operacoesReaisDaMigracao` só encadeia átomos próprios, privados do `.cpp` novo, cada um com um assunto: (a) `validarCatalogoDoProduto` (já existe, regra 1); (b) `segundaPosseDaPasta(const PastaCopias&)`, que só faz o `F_DUPFD_CLOEXEC` e devolve a posse nova ou `copia.pasta_indisponivel` (regra 10); (c) `logDaMigracao(std::ostream&)`, que só monta o `Log` da regra 4 (serviço, allowlist e catálogo de eventos); (d) `frentesDaMigracao(...)`, que só monta o `OperacoesDaMigracao` a partir das referências já construídas (regras 2, 3, 5, 6 e 7). O construtor privado de `OperacoesReaisDaMigracao` só inicializa membros na ordem da declaração, chamando (c) e (d); a fábrica faz (a), (b) e o `make_unique`, e mais nada. Nenhum átomo ganha slot próprio: são fiação privada, exercida inteira pelos 7 slots do 8a (piso de testes do `TESTES.md`: só lógica de produto).
12. **Pasta exclusiva do banco real (emenda 14, segurança 1):** o comentário de documentação da fábrica, no cabeçalho, diz que a `PastaCopias` recebida tem de ser exclusiva do banco real do `executorDoApp`, porque a retenção só protege as cópias citadas pelas marcas desse banco. Como cumprir isso (pasta por banco, identidade do banco na cópia ou um banco por instalação) é da NL-3.8 (seção 11). Nada no 8a muda de comportamento por esta regra.

No R8a, a fábrica devolve `std::unexpected(Erro{"migracao.nao_implementado", nullopt, "a composição ainda não está pronta"})` e `RelogioDaMigracaoDoSistema::agoraMs()` devolve 0. Nada mais.

### 2.3 Arnês comum da integração (`arranjo_do_produto.h` e `catalogo_migracao_banco.h`)

- **`arranjo_do_produto.h`**, só para os executáveis novos: o `Arranjo`, `arranjoProduto()`, `dadosDe(...)` com a conta do produto, `dadosDeAdministracao(...)` com a conta `usuario`, `abrir(...)` que imprime as linhas `NL-TLS` e `NL-CONECTOR` uma vez por processo, e `situacao(...)` (texto do resultado: `ok` ou o código do erro). Os gêmeos já existentes em `tst_copia_banco.cpp` e `tst_travas_banco.cpp` ficam como estão e vão à W9A (seção 11, item W9A-1).
- **`catalogo_migracao_banco.h`**: banco real do teste `notalivre_teste_migracao` (utf8mb4, utf8mb4_bin), criado e apagado pela conta de administração. Três migrações embutidas com SQL real e checksum calculado pelo mesmo caminho do produto:
  - V0001: `CREATE TABLE nl_teste_mig_notas (id BIGINT NOT NULL PRIMARY KEY, valor_centavos BIGINT NOT NULL, texto VARCHAR(200) NOT NULL, bytes VARBINARY(64) NULL) ENGINE=InnoDB` (dinheiro em centavos inteiros: NF-19).
  - V0002: `CREATE TABLE nl_teste_mig_novos (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB`.
  - V0003: `CREATE TABLE nl_teste_mig_terceira (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB`.
  - `catalogoDaVersao(int n)` devolve o `CatalogoDeCopia` do app na versão n (2 ou 3), com as tabelas, as entradas de cada tabela com `versaoInicial` e `versaoFinal`, os literais da troca para o par (1,2) e (2,3) nos dois lugares (`nl_ant_` e `nl_ant2_`), os DROPs do anterior para k = 1 e k = 2 nos dois lugares e as páginas do anterior, no molde de `falsa_copia.h` (`conjuntoDoPar`), mas com os nomes destas tabelas. Todo SQL é literal (NF-34 c).
  - V0002 alternativa para `falhaAntesDaTrocaDeixaOOriginal`: `ALTER TABLE nl_teste_mig_notas ADD COLUMN texto VARCHAR(10) NOT NULL` (coluna que já existe: falha no temporário, nunca no real), num catálogo próprio `catalogoQueFalhaNaVersao2()`.
- **Montagem de cada slot:** a conta de administração apaga `notalivre_teste_migracao`, `notalivre_restauro` e `notalivre_restauro2`; cria o banco real; o produto abre o executor do app nele e roda `sql::migrar` só com V0001; insere 3 linhas (`id` 1 a 3, `valor_centavos` 1050, 2099 e 0, texto `nota 1` a `nota 3`, `bytes` com um byte cada); cria a pasta de cópias num `QTemporaryDir` (0700) e abre a `PastaCopias` dela. **A montagem não chama a fábrica:** quem a chama é `migrarPelaComposicao` (abaixo), e o erro dela vira texto da primeira asserção, nunca `QVERIFY2` de montagem. Cada passo da montagem usa `QVERIFY2(..., situacao(...))`, que imprime o código do erro (lição do 6a3).
- **`cleanup()`** do executável apaga os três bancos pela conta de administração.
- **Instantâneo do banco:** `instantaneo(executor, banco)` devolve a lista ordenada dos nomes de tabela de `information_schema.TABLES` e, por tabela do catálogo, todas as linhas por `ORDER BY id`, em texto. Comparar instantâneos é a prova de "nada mudou".
- **Migrar pela composição:** `migrarPelaComposicao(...)` monta as operações pela fábrica (sobre uma `PastaCopias` aberta de novo no mesmo `QTemporaryDir`, porque a posse só se move), guarda a composição num membro do slot (a retenção do 8b usa essa mesma) e roda `migrarBanco(ops->operacoes(), ops->produto(), ConfirmacaoDaMigracao::doUsuario(), observador)`; devolve `situacao` do primeiro erro (da fábrica ou da migração) ou o texto do resultado. No R8a o texto é `migracao.nao_implementado`: é isso que deixa cada slot vermelho na primeira asserção de comportamento, sem `QVERIFY` sobre a fábrica.

### 2.4 Testes

**Unidade, `tst_adaptadores_copia`, slot novo `relogioDaMigracaoDoSistemaAnda`** (sem linhas): duas leituras com `QThread::msleep(20)` entre elas. **Primeira asserção:** `QVERIFY(segunda - primeira >= 15)`. Depois: `primeira > 0`.

**Integração, `tst_migracao_sql_banco`, 7 slots, todos com `LABELS banco`, `RESOURCE_LOCK notalivre_restauro` e `TIMEOUT 120` (o `trocaOcupadaNaoDeixaEfeito` com `TIMEOUT 180`):**

| Slot | Montagem | Primeira asserção | Depois |
|---|---|---|---|
| `migracaoTrocaEConfere` | a comum; catálogo da versão 2 | `migrarPelaComposicao` igual a `migrado` | instantâneo das tabelas da V0001 igual ao de antes; `nl_teste_mig_novos` existe e vazia; `nl_ant_nl_teste_mig_notas` e `nl_ant_marca` existem, com `resultado_pos_troca` 1; `notalivre_restauro` existe e não tem tabela; um arquivo de cópia na pasta; o texto do log tem `"evento":"migracao.fim"` e não tem `notalivre_`, `nl_ant`, `copia-` nem `/`; uma segunda conexão do produto no mesmo banco roda `sql::migrar` com V0001 e V0002 e devolve sucesso sem aplicar nada (as travas foram soltas, e nenhuma sessão ficou aberta na troca) |
| `trocaComAContaDe8Privilegios` | a comum | `migrado` | `SELECT PRIVILEGE_TYPE FROM information_schema.SCHEMA_PRIVILEGES WHERE GRANTEE LIKE ?` com a conta do produto, ordenado e juntado por espaço, igual a `ALTER CREATE DELETE DROP INDEX INSERT SELECT UPDATE` (MySQL e MariaDB escrevem o GRANTEE de forma diferente: o parâmetro é `'<conta>'@%`, e o executor confere que a consulta trouxe 8 linhas) |
| `falhaAntesDaTrocaDeixaOOriginal` | a comum; `catalogoQueFalhaNaVersao2()` | `sql.execucao` (coluna duplicada: 1060 no MySQL e no MariaDB, que `erroDeExecucao` leva a `sql.execucao`; `migrar` devolve o erro do DDL como veio, `migracao_aplicacao.cpp:90`, e `migrarAsPrimeiras` só tira o texto do servidor; parada 7 se o caminho embrulhar) | instantâneo do real igual ao de antes; nenhuma tabela `nl_ant_`; o arquivo de cópia continua na pasta; uma segunda conexão toma e solta a trava da base (as travas foram soltas) |
| `conferenciaAoVivoPegaEscritaAlheia` | a comum; observador que, só em P3, insere pela conta de administração a linha `id` 99 em `nl_teste_mig_notas` e guarda o resultado num membro | `migracao.conferencia_ao_vivo_divergente` | o observador gravou (membro `true`); o real tem as 4 linhas e o resto do instantâneo igual; nenhuma tabela `nl_ant_` |
| `chaveEstrangeiraRecusadaSemDdl` | a comum, mais, pela conta de administração (REFERENCES, seção 1), `CREATE TABLE nl_teste_mig_filha (id BIGINT NOT NULL PRIMARY KEY, nota BIGINT NOT NULL, FOREIGN KEY (nota) REFERENCES nl_teste_mig_notas (id)) ENGINE=InnoDB`; instantâneos do real e do `notalivre_restauro` (ausente) antes | `copia.objeto_nao_suportado` | instantâneo do real igual (a filha também); `notalivre_restauro` igual ao de antes (ausente ou como estava); nenhuma tabela `nl_ant_`; nenhum arquivo de cópia na pasta. É o slot da seção 5 do adendo do passo 1, nos 16 pares |
| `trocaOcupadaNaoDeixaEfeito` | a comum; observador que, só em P6, abre numa `std::thread` uma conexão de administração e, dentro de `Executor::transacao`, faz `SELECT COUNT(*) FROM nl_teste_mig_notas` e espera um sinal (trava de metadados presa); o observador volta só depois do SELECT feito | `migracao.troca_ocupada` | o slot solta o sinal e faz o `join`; instantâneo do real igual ao de antes; nenhuma tabela `nl_ant_`; `SELECT @@SESSION.lock_wait_timeout` na sessão do app igual ao lido antes da migração (S1 do 8a); medida, nas duas famílias, de que o 1205 chega (E6 do 6c) |
| `marcaApagadaAntesDaTrocaNaoTroca` | a comum; observador que, só em P5, apaga pela conta de administração a linha da marca em `notalivre_restauro.nl_restauro_marca` | `migracao.marca_divergente` (sujeito à parada 2 da seção 0) | instantâneo do real igual ao de antes; nenhuma tabela `nl_ant_` |

Cada slot é um processo, com uma `NL-TLS` e uma `NL-CONECTOR` (a da conexão do app, pelo `abrir` do arranjo; as conexões de administração usam a versão que não imprime). Sem `_data`.

### 2.5 R8a e G8a

- **R8a:** o cabeçalho com a assinatura final, o `.cpp` com a fábrica que devolve `migracao.nao_implementado`, o relógio que devolve 0, o arnês, os 8 slots e as quatro linhas `slots:` de 78 para 85. Esperado: **1 vermelho de unidade no host e no CI** (`relogioDaMigracaoDoSistemaAnda`, primeira asserção) e **7 vermelhos de integração em cada um dos 16 pares**, todos na primeira asserção com o texto `migracao.nao_implementado`. Nenhum vermelho pode vir de montagem: se um `QVERIFY2` de montagem cair no CI, o R volta ao executor.
- **G8a:** a composição e o relógio, pelo contrato. Nenhum teste muda. Pisos na seção 6.

## 3. Parte 8b: o anterior no servidor e a limpeza na abertura

### 3.1 Arquivos

**Pode tocar:** `src/mid/persistencia/operacoes_migracao_banco.cpp` (só as frentes `limpeza` e `retencao`, e a remoção do adaptador "ainda não ligado"); `src/mid/persistencia/retencao_abertura.cpp` (só a guarda antes da remoção de cópia, seção 3.2, e os dois textos de erro dela); `tests/unit/mid/persistencia/tst_retencao_abertura.cpp` (só 2 linhas novas em `prazoDaCopiaNaAbertura_data` e o caso delas) e `tests/unit/mid/persistencia/falsa_copia.h` (só um gancho opt-in novo, desligado por padrão); `tests/integracao/banco/tst_migracao_sql_banco.cpp`, `catalogo_migracao_banco.h` e `CMakeLists.txt` da integração; as quatro linhas `slots:`; no G, `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`, com a conta no comentário.

**Não pode tocar:** o resto da lista do 8a; `retencao.cpp`, `retencao.h`, `estado_do_real_sql.cpp`, `arquivo_copia.cpp`, `pasta_copias.*`; em `retencao_abertura.cpp`, nada fora da guarda da remoção (a ordem das fases, o pré-voo e a guarda dos DROPs ficam como estão, salvo a extração do átomo comum descrita na seção 3.2).

### 3.2 Contrato

- No G8b, `limpeza` liga a `LimpezaSqlNoReal(executorDoApp, catálogo guardado)` e `retencao` a `ArquivosDaRetencaoEmDisco` sobre a segunda posse da pasta, criada no G8a (seção 2.2, regra 10). A assinatura da fábrica não muda; os slots do 8a não mudam.
- Nenhum prazo nem trilha da retenção muda (a única mudança é a guarda antes da remoção, logo abaixo): prazo do anterior pelo relógio do servidor (48 h, DA-3.1d.9), cópia pelos dois relógios (30 dias depois do R), trilha `migracao.limpeza` (DA-3.1d.15).
- **Guarda antes da remoção de cópia (emenda 14, segurança 1):** hoje `removerAsVencidas` (`retencao_abertura.cpp:617-638`) chama `removerCopia` sem conferir posse nem banco, ao contrário dos DROPs e do R (`conferirAntesDoDrop`, `:138-158`). A lista de protegidas vem das marcas relidas na conexão (`nomesCitadosAgora`, `:563-577`): se a posse caiu ou a conexão mudou de banco, a lista pode ser de outro banco. Correção: (a) extrair de `conferirAntesDoDrop` o átomo `conferirPosseEBanco(operacoes, banco)` (posse da base e `bancoDaConexaoIgualADona`), que `conferirAntesDoDrop` passa a chamar com a dona, sem mudar o comportamento dele; (b) `removerCopiasVencidas` recebe o banco lido em `corpoDaRetencao` (`:671`) e `removerAsVencidas` chama `conferirPosseEBanco` com ele antes de cada `removerCopia`; erro sai na hora, sem trilha e sem remover mais nada; (c) os textos de `erroTravaPerdidaNaLimpeza` e `erroBancoTrocadoNaLimpeza` passam a "a abertura perdeu a trava do banco durante a limpeza; nada mais foi apagado" e "a conexão mudou de banco durante a limpeza; nada mais foi apagado" (os de hoje falam só do original guardado; nenhum teste confere o texto, conferido por grep em HEAD). Os códigos não mudam. Uma função, um assunto (NF-32); sem gêmeo (L-17).
- **Relógio injetado por dado:** o slot não mexe em relógio nenhum. Ele envelhece a marca, pela conta de administração, com o literal `UPDATE nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR` (ou `nl_ant2_marca`). 49 h e não 48 h: folga de uma hora sobre o limite, sem depender de `>` ou `>=`.

### 3.3 Testes (6 slots novos de integração, mesmo executável, mesmas propriedades do 8a, `TIMEOUT 120`; 2 linhas de unidade)

O texto do resumo da retenção, montado pelo arnês: `apagados=%1 gravados=%2 retidos=%3 semcopia=%4 renomeadas=%5 removidas=%6` (os campos de `ResumoDaRetencao` na ordem do cabeçalho; `copiasGuardadas` e `copiasIgnoradas` ficam fora da primeira asserção e não são conferidos neste passo). Se a retenção devolver erro, o texto é o código.

| Slot | Montagem | Primeira asserção | Depois |
|---|---|---|---|
| `anteriorNoBancoRealDepoisDaTroca` | a comum; `migrarPelaComposicao` com a versão 2 dá `migrado` (montagem); a retenção pela mesma composição, logo depois | `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` | `nl_ant_nl_teste_mig_notas` com as 3 linhas de antes; `nl_ant_marca` presente; o arquivo de cópia com o nome de antes (sem R) |
| `limpezaDoAnteriorNaAberturaComRelogioInjetado` | a mesma, mais o `UPDATE` de 49 h em `nl_ant_marca` | `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0` | nenhuma tabela `nl_ant_` nem `nl_ant_marca`; o arquivo de cópia renomeado com R (mesmo prefixo, padrão do 7a); as tabelas do real iguais ao instantâneo depois da troca; o texto do log tem `"evento":"migracao.limpeza"` e não tem `notalivre_`, `nl_ant`, `copia-` nem `/`; uma segunda retenção dá `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` (a cópia renomeada ainda está nos 30 dias) |
| `segundaMigracaoComAnteriorGuardado` | a comum; migra 1 para 2 (catálogo da versão 2), retenção imediata; migra 2 para 3 (catálogo da versão 3, composição nova sobre o mesmo executor e a mesma pasta) e dá `migrado` (montagem) | a retenção logo depois: `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` | `nl_ant_` (k = 1) e `nl_ant2_` (k = 2) presentes, cada um com a própria marca; `UPDATE` de 49 h só em `nl_ant_marca`; retenção: `apagados=1 ... renomeadas=1 removidas=0` e o `nl_ant2_` intacto; `UPDATE` de 49 h em `nl_ant2_marca`; retenção: `apagados=1 ... renomeadas=1 removidas=0`; no fim, nenhuma tabela de anterior (P1: a segunda troca vai ao `nl_ant2_`, e cada lugar sai pelo próprio prazo) |
| `posseCaiNaLimpezaNaoApagaMais` (emenda 14, segurança 2) | a de `limpezaDoAnteriorNaAberturaComRelogioInjetado` (migra, `UPDATE` de 49 h); observador da retenção que, só em P8 (depois do primeiro DROP, `retencao_abertura.cpp:329-332`), roda pela sessão do app, no mesmo `executorDoApp`, `SELECT RELEASE_ALL_LOCKS()` e guarda o resultado num membro | `migracao.trava_perdida` (a guarda antes do R, `:345`, vê a posse caída) | o observador rodou (membro com 1 ou mais); `nl_ant_nl_teste_mig_notas` ausente (o único DROP feito antes de P8, esperado) e `nl_ant_marca` presente; o arquivo de cópia com o nome de antes, sem R; nenhum DROP nem arquivo mexido depois de P8; uma segunda retenção, com a trava tomada de novo, dá `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0` (marca aprovada com subconjunto: `LimpezaInterrompida`, `estado_migracao.cpp:116-118`). Prova também a S2 do 8a: a posse lida é a da sessão do app. Se `RELEASE_ALL_LOCKS()` não existir numa família, parada 9 da seção 0 |
| `copiaAusenteParaOLugarSemApagar` (emenda 14, segurança 2) | a mesma, mais o arnês apaga o arquivo de cópia da pasta (só o arquivo que o próprio slot gerou, no `QTemporaryDir`); instantâneo do banco depois disso | `apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0 removidas=0` | instantâneo igual ao de antes da retenção (as tabelas `nl_ant_` e `nl_ant_marca` inclusive); pasta vazia; o log tem `"acao":"lugar_parado"` e `"codigo":"copia.ausente"` (pré-voo, `:277-280`) |
| `copiaInseguraParaOLugarSemApagar` (emenda 14, segurança 2) | a mesma, mais o arnês renomeia a cópia para `guardada.bin` (fora do padrão) e cria, com o nome da cópia, um link simbólico para ela; instantâneo do banco depois disso | `apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0 removidas=0` | instantâneo igual; o link e `guardada.bin` intactos (mesmo alvo do link, mesmo SHA-256 do arquivo); o log tem `"acao":"lugar_parado"` e `"codigo":"copia.arquivo_inseguro"` (o link aberto com `O_PATH` e `O_NOFOLLOW` não é regular, `arquivo_copia.cpp:225-249`) |

O formato exato do par `"campo":"valor"` no log é o de `log.cpp:136-170`; se divergir, o executor para (parada 6). O banco trocado durante a limpeza fica só na unidade (seção 14, segurança 2).

**Unidade, `tst_retencao_abertura`, 2 linhas novas em `prazoDaCopiaNaAbertura_data`** (entrada existente; sem anterior guardado, só uma cópia sem anterior vencida, como na linha `sem_anterior_vencida_sai`):

- `posse_caida_nao_remove`: `m.ops.posseDaBase = false`. Esperado `migracao.trava_perdida`; depois, nenhum `arquivo:remover` no diário e a cópia continua no mapa. Hoje sai `removidas=1 ...` (vermelho natural).
- `banco_trocado_nao_remove`: gancho novo opt-in na falsa, `conexaoMudaDepoisDaListagem` (depois da primeira listagem de cópias no diário, `bancoDaConexaoReal` devolve outro nome). Esperado `migracao.banco_trocado`; depois, nenhum `arquivo:remover` no diário. Hoje sai `removidas=1 ...`.

Os nomes das entradas do diário (`arquivo:remover`, a da listagem) são os da falsa em HEAD; o executor usa os nomes reais e diz quais no relatório.

### 3.4 R8b e G8b

- **R8b:** os 6 slots, as 2 linhas de unidade, o gancho da falsa e as linhas `slots:` de 85 para 91. A composição do G8a ainda tem a limpeza "ainda não ligada": a retenção devolve `migracao.nao_implementado`, mesmo sem nada vencido, porque `removerCopiasVencidas` sempre chama `operacoes.retencao.listarCopias()` (`retencao_abertura.cpp:649`), e nos três slots negativos o pré-voo a chama antes (`:273`). Esperado: **6 vermelhos de integração em cada um dos 16 pares, na primeira asserção**, com esse texto; **2 vermelhos de unidade, no host e no CI** (`prazoDaCopiaNaAbertura`, linhas `posse_caida_nao_remove` e `banco_trocado_nao_remove`, com `removidas=1 ...` no lugar do código).
- **G8b:** as duas frentes reais, a remoção do adaptador provisório e a guarda da remoção (seção 3.2). Prova extra no relatório: `grep -rn "migracao.nao_implementado" src` vazio. Pisos na seção 6.

## 4. Parte 8c: diretório preso, soltura da trava da base e a medida

### 4.1 Arquivos

**Pode tocar:**

- `src/foundation/sql/erros.cpp` (o 3678).
- Novo `src/foundation/sql/include/nl/foundation/sql/codigos_do_servidor.h`, com uma só constante pública: `inline constexpr std::string_view kCodigoDoDiretorioDoBancoExistente = "sql.diretorio_do_banco_existe";` (NF-03). `executor.h` fica intocado (proibido pela seção 6 do plano).
- `src/mid/persistencia/banco_temporario.h` (`kCodigoDoDiretorioPreso` passa a ser a constante da Foundation: fonte única, plano 11 (o)) e `banco_temporario.cpp` (só `decidirResto`, `prepararTemporario` e o salto ao lado de `nomeDoBancoDeTrabalho`, pela decisão 13.1).
- `src/foundation/sql/privado/nl/foundation/sql/trava_da_base.h` e `src/foundation/sql/migracao_aplicacao.cpp` (soltura explícita, plano 11 (w)(4)).
- `tests/unit/foundation/sql/tst_sql_validacao.cpp`; `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` (só o vetor de códigos de `semTextoDoServidorEmTodoCodigoDoBanco`); `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` (só a divisão de `restoVazioComOpcaoDiferenteRecusado` e a entrada nova `restoVazioComOpcaoDiferentePulaAoSegundo`, com as 3 linhas da 4.3) e o `CMakeLists.txt` dele (entrada nova); `tests/unit/mid/persistencia/falsa_copia.h` só se a montagem da terceira linha pedir (o `temp2` já é um `TemporarioFalso`, `falsa_copia.h:652`, e deve bastar).
- `tests/integracao/banco/tst_copia_banco.cpp` (2 slots presos, a preparação deles, o `cleanup()`, e a mudança de `restoVazioComOutraCollationRecusado`, pela decisão 13.1); `tests/integracao/banco/tst_migrador_banco.cpp` (1 slot); novo `tests/integracao/banco/tst_migracao_medida.cpp`; `tests/integracao/banco/CMakeLists.txt`.
- As quatro linhas `slots:`; os pisos.

**Não pode tocar:** `executor.h`, `executor.cpp`, `conexao.cpp`, `leitura.cpp`, `opcoes_sessao.cpp`; `tools/**` (o harness do passo 11 já faz as rodadas); `src/mid/composicao/**`, `apps/**`; `operacoes_migracao_banco.*` e `retencao_abertura.cpp` (fechados no 8b); `leitura_do_estado.cpp` (condição 3 da 13.1).

### 4.2 Contrato

1. **3678:** `erroDeExecucao(3678, ...)` devolve o código `sql.diretorio_do_banco_existe`, sem o texto do servidor, pela mesma forma do 1205. A constante pública é a única fonte do texto; o Mid usa `nl::foundation::sql::kCodigoDoDiretorioDoBancoExistente` em `kCodigoDoDiretorioPreso` (ou a troca direta, apagando a constante do Mid, se nenhum outro uso a pedir).
2. **MariaDB (decisão N1: opção 1, seção 13.1; as cinco condições de lá são parte deste contrato e o revisor do G8c confere cada uma). A linha-âncora dos mutantes M9 e M17, `if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {`, fica idêntica e única em `banco_temporario.cpp`:** em `decidirResto`, banco reservado **sem tabela** e com conjunto ou collation diferente dos da criação deixa de ser `Recusar` e passa a ser um novo `DecisaoDoResto::Pular`, que `prepararTemporario` trata como o diretório preso: o primeiro salta ao segundo; o segundo dá `copia.banco_de_trabalho_preso`. O banco pulado nunca é usado, alterado nem apagado. Banco reservado **com tabela** e outras opções continua `Recusar`. Uma função, um assunto (NF-32): a regra nova fica em `decidirResto`, o salto em `nomeDoBancoDeTrabalho` ou numa irmã dele, sem misturar.
3. **Soltura explícita da trava da base (plano 11 (w)(4)):** `TravaDaBase` ganha `[[nodiscard]] std::expected<void, nl::base::Erro> soltar()`, que solta, marca a trava como não tomada e devolve a resposta de `respostaDaSoltura` (`migracao.trava_falhou` quando o servidor não soltou). `migrar` chama `soltar()` no fim do caminho de sucesso e devolve o erro dela se houver; no caminho de erro, o primeiro erro sai e a soltura do destrutor fica (ela não pode trocar o erro). O destrutor só solta se ainda tomada: serve ao caminho de exceção e de erro.
4. **Medida:** `tst_migracao_medida.cpp`, slot `migracaoComFixtureRealistaMedida`, imprime uma linha `NL-MIGRACAO-MEDIDA tempo_ms=<n> bytes=<n> pico_kib=<n>`, exatamente no formato da seção 2.2 do passo 11, com `tempo_ms` do `migrarBanco` inteiro, `bytes` do arquivo de cópia e `pico_kib` de `VmHWM` em `/proc/self/status`. Sem limite (L-43): o slot passa se a migração dá `migrado` e a linha sai uma vez.

### 4.3 Testes

| Slot | Onde, rótulos | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `diretorioDoBancoExistenteTemCodigoProprio` | `tst_sql_validacao` (função nova, sem linhas) | nenhuma | `erroDeExecucao(3678, "diretorio").codigo()` igual a `sql.diretorio_do_banco_existe` | `erroDeExecucao(1007, "x").codigo()` igual a `sql.execucao` (o 1007 não é preso) |
| (linha no vetor) | `semTextoDoServidorEmTodoCodigoDoBanco` | o código novo entra no vetor | cobertura, sem contar como vermelho | nenhuma |
| `diretorioPresoPassaAoSegundoNome` | `tst_copia_banco`, `LABELS "banco;banco_preso_primeiro"`, `RESOURCE_LOCK notalivre_restauro` | preparação própria `prepararBancoSemReservados`: apaga e cria só `notalivre_teste_copia`, nunca os reservados; 2 linhas; gera a cópia | a prova da restauração (`provar`) igual a `ok` | `notalivre_restauro2` foi usado e está sem tabela no fim; no MySQL, `notalivre_restauro` não aparece em `information_schema.SCHEMATA`; no MariaDB, aparece sem tabela e com a collation de antes; o real igual |
| `osDoisPresosRecusamSemTocar` | `tst_copia_banco`, `LABELS "banco;banco_preso_os_dois"`, `RESOURCE_LOCK notalivre_restauro` | a mesma | `provar` igual a `copia.banco_de_trabalho_preso` | os dois reservados como estavam (mesma leitura do slot anterior); o real igual |
| `restoVazioComOutraCollationRecusado` passa a `restoVazioComOutraCollationPulado` (decisão 13.1) | `tst_copia_banco`, rodada normal | a de hoje | `provar` igual a `ok` | o primeiro reservado com `utf8mb4_general_ci` e sem tabela; o segundo usado e sem tabela no fim; os dois apagados no fim do slot |
| `restoVazioComOpcaoDiferentePulaAoSegundo` (N1 = opção 1, decisão 13.1) | `tst_prova_restauracao`, entrada nova, 3 linhas: `charset diferente` e `collation diferente` (nomes de hoje, com espaço, `tst_prova_restauracao.cpp:187-188`), que saem de `restoVazioComOpcaoDiferenteRecusado` (esta fica com as 2 linhas `resto_com_*`, que continuam recusa), e `os_dois_com_opcao_diferente` (13.1) | nas 2 primeiras, a falsa com o primeiro reservado vazio e com a opção diferente, o segundo ausente; na terceira, os dois reservados vazios e com a opção diferente | nas 2 primeiras, `QVERIFY(mundo.ops.diario.contains("temp2:ler"))` (hoje a recusa vem antes de ler o segundo); na terceira, o resultado igual a `copia.banco_de_trabalho_preso` (hoje sai `copia.banco_temporario_ocupado`) | nas 2 primeiras, a restauração sem erro, nenhum `ddl:` sobre o primeiro (só o CREATE e o resto do segundo), `mundo.ops.temp` com o charset e a collation de antes; na terceira, nenhum `ddl:` no diário e as duas leituras intactas (condição 2 da 13.1) |
| `travaDaBaseSoltaNoFimComResposta` | `tst_migrador_banco`, `LABELS banco` | banco próprio do executável; migração embutida de teste `DO RELEASE_ALL_LOCKS()` (solta a trava da base no meio do `migrar`, na mesma sessão) | `sql::migrar` igual a `migracao.trava_falhou` | outra sessão vê a trava da base livre (`IS_FREE_LOCK` igual a 1). Se o `DO` não puder ser preparado numa família (NÃO MEDIDO), seção 10, decisão 9 |
| `migracaoComFixtureRealistaMedida` | `tst_migracao_medida`, `LABELS "banco;banco_fixture_realista"`, `RESOURCE_LOCK notalivre_restauro`, `TIMEOUT 900` | banco `notalivre_teste_medida`, com catálogo próprio `catalogoDaMedida()` em `catalogo_migracao_banco.h`: V0001 `CREATE TABLE nl_teste_mig_carga (id BIGINT NOT NULL PRIMARY KEY, carga VARBINARY(16384) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin`, V0002 a `nl_teste_mig_novos` do 8a, literais do par (1,2) no molde do 8a (o `nl_teste_mig_notas`, de `VARCHAR(200)` e `VARBINARY(64)`, não cabe 16 KiB); 30 000 linhas de 16 KiB (perfil da pequena empresa, DA-3.1d.13, INFERÊNCIA; o teto por valor da cópia é 64 MiB, `kTetoValorCopia`), inseridas por `inserirPagina` em páginas de 500 | `migrarPelaComposicao` igual a `migrado` | uma linha `NL-MIGRACAO-MEDIDA` no formato; contagem de linhas do real igual a 30 000 |

**`cleanup()` do `tst_copia_banco`:** apaga também `notalivre_restauro2`; nos dois slots presos não apaga nenhum reservado (o slot sabe o próprio nome por `QTest::currentTestFunction()`), para não desfazer o diretório que o harness criou.

**Linhas `slots:` no fim do 8c:** fedora45, manjaro e mint22.3 em 94 (91 + 2 presos + 1 trava); ubuntu26.04 em 95 (mais a fixture, que só roda nos dois pares dele: passo 11, decisão 1). O harness soma as rodadas.

### 4.4 R8c e G8c

- **N1 decidida:** opção 1, seção 13.1. O R8c sai como abaixo, e o G8c só começa depois da revisão do Narciso sobre o R8c.
- **R8c:** os slots, as linhas no vetor, a constante pública declarada, `TravaDaBase::soltar()` declarada com corpo que devolve `{}` sem soltar (esboço que não chega ao G), as linhas `slots:` e os rótulos. Esperado:
  - unidade: **4 vermelhos no CI**, `diretorioDoBancoExistenteTemCodigoProprio` (recebe `sql.execucao`) e as 3 linhas de `restoVazioComOpcaoDiferentePulaAoSegundo` (as 2 primeiras sem `temp2:ler`, a terceira com `copia.banco_temporario_ocupado`); **no host, 3**, só as 3 linhas (`tst_sql_validacao` só passa por `-fsyntax-only` no host; `tst_prova_restauracao` roda);
  - nos 16 pares: `restoVazioComOutraCollationPulado` vermelho com `copia.banco_temporario_ocupado`;
  - MySQL (7 pares, `tools/conteiner/matriz_banco.txt`: fedora45 3, ubuntu26.04 1, mint22.3 2, manjaro 1): `diretorioPresoPassaAoSegundoNome` e `osDoisPresosRecusamSemTocar` vermelhos com `sql.execucao`;
  - MariaDB (9 pares: fedora45 4, ubuntu26.04 1, mint22.3 2, manjaro 2): os dois presos vermelhos com `copia.banco_temporario_ocupado` (se a medida mostrar `visivel_como_banco=sim`; com `nao`, o MariaDB se comporta como o MySQL e só muda este vermelho esperado, não a decisão: condição 5 da 13.1);
  - `travaDaBaseSoltaNoFimComResposta` vermelho com `ok` nos 16 pares (hoje o destrutor engole a resposta);
  - `migracaoComFixtureRealistaMedida`: nasce verde por natureza (mede). Pela resposta P5 do líder, uma sabotagem numa branch descartável (por exemplo, a linha de medida fora do formato) prova que o harness o reprova; o main a lista antes do push e a branch some depois.
- **G8c:** o mapeamento, a constante única, a decisão N1 com as cinco condições da 13.1, a soltura explícita. Nenhum teste muda. A conta do 3678 em `mysql80` e `mysql97` sai do mesmo run (os 7 pares MySQL; `mysql97` só no fedora45, `mysql80` no fedora45 e no mint22.3).

## 5. Integração: slots, rótulos e o que o harness já faz

| Fim de | fedora45 (7) | ubuntu26.04 (2) | manjaro (3) | mint22.3 (4) | Conta no comentário |
|---|---|---|---|---|---|
| base (7d) | 78 | 78 | 78 | 78 | 4 TLS + 30 executor + 12 migrador + 4 cópia sql + 20 cópia + 8 travas |
| 8a | 85 | 85 | 85 | 85 | + 7 de `tst_migracao_sql_banco` |
| 8b | 91 | 91 | 91 | 91 | + 3 do anterior + 3 negativos da limpeza (emenda 14) |
| 8c | 94 | 95 | 94 | 94 | + 2 presos (rodadas próprias) + 1 trava; + 1 fixture só no ubuntu26.04 |

O `NL-BANCO-ROTULOS` do 8c fica `fixture=1 preso_primeiro=1 preso_os_dois=1` **nos 16 pares**: a contagem é do `ctest -N -L` sobre o build, que registra os mesmos testes em todo par (`tools/conteiner/ctest_banco_no_conteiner.sh:29-42`). A fixture só roda nos 2 pares da lista (`pares_fixture_realista.txt`); nos outros 14 o harness a exclui da rodada normal (`integracao_banco.sh:175-178`) e reprova qualquer `NL-MIGRACAO-MEDIDA` (`:220-221`). Por isso o `slots:` do ubuntu26.04 tem 1 a mais. Os slots de integração não mexem nos pisos de unidade.

## 6. Pisos, no fim de cada G (emendados, seção 14)

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada nova conta linhas mais 2; entrada sem linhas conta 3; linha nova em entrada existente conta 1. `tst_adaptadores_copia`, `tst_retencao_abertura` e `tst_prova_restauracao` registram uma entrada de CTest por slot (`foreach` em `tests/unit/mid/persistencia/CMakeLists.txt`); `tst_sql_validacao` é uma entrada só (`tests/unit/foundation/sql/CMakeLists.txt:11`), e cada função nova soma 1. O `piso_suite` conta entradas de CTest que rodam no Flatpak, não linhas. Nenhum dos quatro está em `flatpak/testes_fora_do_flatpak.txt` (grep em HEAD: 0). **Base:** G7d, nativo 2846 (nas quatro distros), Flatpak 2564, `piso_suite` 571.

| Parte | Conta | Vermelhos de unidade no R | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|---|
| 8a | `relogioDaMigracaoDoSistemaAnda` entrada nova sem linhas, +3; entrada nova de CTest, +1 no `piso_suite` | 1 | 2849 | 2567 | 572 |
| 8b | 2 linhas novas em `prazoDaCopiaNaAbertura` (entrada existente), +2; nenhuma entrada nova | 2 | 2851 | 2569 | 572 |
| 8c | `diretorioDoBancoExistenteTemCodigoProprio` +1 (função nova na entrada única); `restoVazioComOpcaoDiferenteRecusado` perde 2 linhas, -2; `restoVazioComOpcaoDiferentePulaAoSegundo` entrada nova com 3 linhas, 3 + 2 = +5; a linha do vetor não conta; total +4; uma entrada nova de CTest, +1 no `piso_suite` | 4 (no host, 3) | 2855 | 2573 | 573 |

**Todos ESTIMADOS**, contados à mão pela regra acima. O `conta.py` (`/var/tmp/builds/claude-1000/nl3-1d-passo6c-R/6c3d/conta.py`) compara duas árvores e só se aplica depois do código: o executor o roda em cada G, contra a base do G anterior, e põe a conta no comentário; o run mede. Os números da 13.1 (2853 e 2571) ficam substituídos por estes, porque o 8b agora soma 2. Integração: só as linhas `slots:` da seção 5.

## 7. Compilação e prova no host (trabalho pesado)

Pastas `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>/<8a|8b|8c>/`; logs `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>-<parte>.log`. Tudo pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez, sem janela, sem `nice`, `taskset` nem `systemd-run` por cima (a trava já os aplica).

- **Não há `mysql.h` no host:** os 9 arquivos de `src/foundation/sql` que o pedem (`conexao`, `executor`, `leitura`, `modo_aberto`, `modo_fixado`, `opcoes_sessao`, `preparado`, `transacao_mysql`, `vinculos`) só compilam no CI. `erros.cpp` e `migracao_aplicacao.cpp` compilam no host.
- **Kit:** copiar, nunca editar no lugar, `/var/tmp/builds/claude-1000/nl3-1d-passo6c-R/6c4/compila.sh` e `job.sh` (compilação de cada fonte da Mid e da Foundation com `-Werror`, link com `--unresolved-symbols=ignore-all` só no host e só para o binário de unidade) e o rascunho de `6c3/rascunho/mysql.h` com `shim_costura.cpp`; o molde do `-fsyntax-only` está em `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/syn.sh`. Se o rascunho de `mysql.h` precisar de mais declarações, estende-se a cópia, fora da árvore.
- **8a e 8b:** compilar todas as fontes da Mid (inclusive `operacoes_migracao_banco.cpp`) com `-Werror`; esperado `FALHARAM=9`, só os 9 nomes acima; linkar e rodar `tst_adaptadores_copia` (R8a: 1 vermelho, `relogioDaMigracaoDoSistemaAnda`; R8b, G8a e G8b: verde), `tst_migracao_banco`, `tst_retencao_abertura` (R8b: 2 vermelhos, as linhas da seção 3.3; no resto, verde), `tst_prova_restauracao` (verdes); `-fsyntax-only` de `tst_migracao_sql_banco.cpp`, `tst_copia_banco.cpp` e `tst_travas_banco.cpp` com as flags do `syn.sh`.
- **8c:** o mesmo, mais `erros.cpp` e `migracao_aplicacao.cpp` compilados; `-fsyntax-only` de `tst_sql_validacao.cpp`, `tst_migrador_banco.cpp`, `tst_migracao_medida.cpp`; `tst_adaptadores_copia` rodado (verde no R e no G: a linha do vetor é cobertura); `tst_prova_restauracao` rodado (R: 3 vermelhos; G: verde).
- **Não roda no host:** build completo, CTest, contêiner, `mutante_copia.sh`, o harness. **O CI é o portão** (NF-04): o vermelho de integração do R só existe no CI, e o main confere, por família, o texto de cada vermelho contra a seção 2.5, 3.4 ou 4.4 antes do G.
- **Mutantes da cópia:** o 8c toca `banco_temporario.cpp`, que está no filtro de `ci.yml:666`: os 17 mutantes rodam no CI do G8c. As âncoras de `tools/mutacao/mutante_copia.sh` em `banco_temporario.cpp` (2) ficam com contagem 1 cada; se mudarem, o executor para e devolve ao CTO (o script é NF-12).

## 8. Proibições

- Sem ligar a composição a binário do produto (`apps/`, `src/mid/composicao`), sem abrir o arquivo do log, sem tela: NL-3.8 (NF-15, NF-17).
- Sem SQL montado ou concatenado no produto (NF-34 c); no arnês, nomes só literais do arnês, valores por parâmetro.
- Sem DROP DATABASE no produto; no arnês, só dos três bancos `notalivre_teste_*` e dos dois reservados, pela conta de administração, e nunca nos slots presos.
- Sem usar, alterar ou apagar o banco reservado pulado (N1).
- Sem texto do servidor, nome de banco, caminho ou valor em mensagem de erro (NF-18) nem no log.
- Códigos novos permitidos: `sql.diretorio_do_banco_existe` e `copia.pasta_indisponivel`. `migracao.nao_implementado` é provisório (G8a a G8b) e não sai da fatia.
- Sem mudar teste no G; sem mutação nova (NF-12, NF-33, L-27); a única sabotagem é a da medida no R8c, já autorizada pela P5, em branch descartável e listada antes do push.
- Sem `git` que escreve; sem baixar nada (NF-05); sem tocar `docs/adr/**` nem o plano.
- Sem travessão nem meia-risca em código, comentário, mensagem ou relatório.

## 9. O que o executor devolve

Por parte, em até 6 linhas: os arquivos tocados; no R, a lista dos vermelhos esperados (nome e texto da primeira asserção) e o resultado do host (o vermelho de unidade que roda no host: `relogioDaMigracaoDoSistemaAnda` no R8a, as 2 linhas de `tst_retencao_abertura` no R8b, as 3 linhas de `tst_prova_restauracao` no R8c; `FALHARAM=9`; `-fsyntax-only` limpo); no G, o verde do host; os pisos contados por script; as linhas `slots:`; e qualquer parada da seção 0, com o motivo. O detalhe vai num arquivo em `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>-<parte>.relatorio.txt`, com o caminho no relatório.

## 10. Decisões do CTO nesta ordem

1. **Três partes, como o plano.** 8a fecha a composição e a migração; 8b liga a retenção ao real; 8c fecha o que depende do passo 11 (rótulos) e da Foundation.
2. **A composição é pública na Mid e não é ligada ao app.** O plano a pede no 8a (decisão 10 do 6c); a ligação é da NL-3.8, sob NF-17.
3. **Catálogo por valor dentro da composição.** As frentes `TrocaSqlNoReal` e `LimpezaSqlNoReal` guardam referência; a cópia própria tira o risco de referência solta. A validação do catálogo na fábrica protege a retenção, que não o valida.
4. **Limpeza e retenção "ainda não ligadas" entre o G8a e o G8b.** Dá ao R8b um vermelho natural, sem sabotagem. O custo é um código provisório por um ciclo, com a prova da remoção no G8b.
5. **Dois slots a mais no 8a** (`trocaOcupadaNaoDeixaEfeito`, `marcaApagadaAntesDaTrocaNaoTroca`): o E6 do 6c (1205 e espera expirada sem efeito, nas duas famílias) e a linha 262 do 6c (marca ausente só alcançável na integração) não tinham dono.
6. **A FK do teste nasce pela conta de administração** (REFERENCES, seção 1). O produto só a encontra.
7. **Relógio do 8b por dado** (`UPDATE ... INTERVAL 49 HOUR`): nenhuma costura de relógio no produto; o prazo do anterior já é do servidor (DA-3.1d.9).
8. **Constante pública num cabeçalho novo** (`codigos_do_servidor.h`), porque `executor.h` está proibido pela seção 6 do plano. O literal `sql.espera_esgotada` repetido em `operacoes_copia_banco.cpp` vai à W9A (item W9A-2), sem mudar neste passo.
9. **Prova da soltura pelo `DO RELEASE_ALL_LOCKS()`**, vermelho natural. Se o `DO` não for preparável numa família (NÃO MEDIDO, o R8c mostra), o slot continua nos 16 pares, com um desvio por família dentro dele: na família que não o aceita, a migração de teste vira `SELECT RELEASE_ALL_LOCKS()` pela mesma via, e, se nem essa for aceita, o slot confere só que a trava está livre depois do `migrar` (sem pular: o harness reprova slot pulado), e a resposta da soltura nessa família fica provada pela leitura do Narciso. As linhas `slots:` não mudam. Nada de sabotagem.
10. **Fixture de 30 000 linhas de 16 KiB** (cerca de 470 MiB de dado): o perfil maior da DA-3.1d.13. Pela medida da cópia (8 MiB em 1,1 a 1,4 s), a estimativa é de alguns minutos por par: `TIMEOUT 900` e o teto de 120 min do job comportam. Se o run do R8c passar de 900 s, o CTO reduz ao perfil MEI (3 000 linhas) por emenda, e o líder é informado (a P3 fixou "fixture grande").

## 11. O que fica fora do passo 8

- Ligar a composição na abertura do app, abrir o arquivo do log em 0600 e provar o modo: NL-3.8 (INBOX nova, texto pronto para o main: "NL-3.8: abrir o log da migração em 0600 e ligar `operacoesReaisDaMigracao` e `retencaoNaAbertura` na abertura; prova do modo do arquivo").
- A morte em P8 e a refeitura: passo 9. A concorrência entre duas aberturas: passo 10.
- **Cópia de outro banco nunca sai (NL-3.8, emenda 14, segurança 1):** INBOX nova, texto pronto para o main: "NL-3.8: requisito, a retenção de um banco nunca remove a cópia citada pela marca de outro banco, com slot que o prova. Opções, a decidir pelo CTO com o Narciso na NL-3.8: (a) uma pasta por banco real, subpasta de `notalivre/copias` derivada da identidade do servidor e do banco, sem nome legível (muda o lugar da DA-3.1c.7); (b) a identidade do banco no cabeçalho da cópia, e a remoção só da cópia do banco aberto (muda o formato da 3.1c); (c) fixar que uma instalação só usa um banco, se a NL-3.6 o garantir. Até lá, nenhum binário chama a composição."
- **W9A-1:** os gêmeos `arranjoProduto` e `dadosDe` de `tst_copia_banco.cpp` e `tst_travas_banco.cpp` passam a usar `arranjo_do_produto.h` (L-17), na Onda 9A.
- **W9A-2:** o literal `sql.espera_esgotada` em `operacoes_copia_banco.cpp` passa a vir de `codigos_do_servidor.h`, com o 1205 entrando no cabeçalho.
- Os itens A e B da seção 3.13 da ordem do passo 7 seguem bloqueados até o passo 13; o item C fica com a W9A.

## 12. Pontos para o líder

Nenhum ponto exige o líder neste passo: nada é ligado ao app, nada muda schema do usuário, nada vai a terceiros. Informativo, para o resumo do main: a decisão N1 (seção 13) muda um comportamento já aprovado do 3.1c (reservado vazio com outra collation passa de recusa a salto), dentro da intenção da P6 ("o app passa sozinho ao segundo nome"); é reversível na branch e nenhum merge na `onda-3` acontece sem o resumo ao líder. Também informativo (emenda 14): a pasta de cópias de hoje é uma por usuário (`pasta_copias.h:17`, DA-3.1c.7), e a retenção só protege as cópias citadas pelas marcas do banco aberto. Se uma instalação puder apontar para mais de um banco ao longo do tempo (nem a spec nem o plano da 3.1c fecham isso), a abertura de um removeria, depois do prazo, a cópia que protege o anterior do outro. Nada disso roda antes da NL-3.8, que leva o requisito (seção 11).

## 13. Perguntas abertas (modo autônomo: decide o C-level indicado)

**N1, ao Narciso (CISO), antes do R8c.** No MariaDB, o diretório preso aparece (INFERÊNCIA, medida no R8c) como banco reservado vazio com a collation padrão do servidor; hoje isso dá `copia.banco_temporario_ocupado`, e a P6 do líder não se cumpre nessa família.

1. **Reservado vazio com opções diferentes das da criação é tratado como preso: salta ao segundo nome, sem usar, alterar nem apagar o primeiro (Recomendado).** Cumpre a P6 nas duas famílias, não toca banco que o app não criou, e muda o slot `restoVazioComOutraCollationRecusado` (R8c).
2. **`ALTER DATABASE` literal para as opções da criação e reaproveitar.** Conserta o diretório, mas altera um banco que o app não sabe se criou.
3. **Manter a recusa e depender da linha de reparo do script de instalação (NL-3.6).** Contraria a P6 no MariaDB; nesse caso vai ao líder.

Se o Narciso não responder, o R8c sai pela opção 1, e o G8c espera a revisão dele.

### 13.1 Decisão do Narciso (CISO) sobre a N1, 08/12/2026

**Decisão: opção 1, com as condições abaixo.** Emenda, por nome, a ressalva b do passo 0 (30/11/2026), que punha o salto só no `ER_SCHEMA_DIR_EXISTS`: o salto passa a ter dois gatilhos, o 3678 no CREATE e o `Pular` lido. A restrição era ressalva minha, não texto do líder; a resposta dele à P6 ("Script cria, app usa 2º nome (Recomendado)") fala do banco de trabalho preso, e o diretório preso do MariaDB é esse caso. A opção 2 fica rejeitada: `ALTER DATABASE` em banco que o app não sabe se criou.

**Salto forçado.** Quem cria `notalivre_restauro` vazio com outras opções precisa de CREATE nesse nome: a conta do app (que já lê e escreve o banco real), a de administração ou o dono do diretório de dados. Nenhum deles ganha poder com o salto. Hoje esse ator nega a prova da restauração com um nome; depois, precisa ocupar os dois, e o segundo passa pela mesma regra do primeiro. Um resto de instalação ou de versão anterior com outras opções cai no mesmo caso, e o salto é o comportamento certo.

**Banco que não é do app e dado órfão.** O pulado não tem tabela visível, então o app não usa dado alheio nem deixa dado do usuário sem dono: o banco real nunca entra nesta decisão, e a cópia continua no arquivo. Um resto morto no segundo nome é recolhido na rodada seguinte (o primeiro pula de novo e o segundo dá `ApagarTabelas`), ou pelo `recolherOutroNome` quando o primeiro voltar a ser usado. Arquivo órfão no diretório preso do servidor existe com a recusa ou com o salto; a saída é a linha de reparo do script (NL-3.6).

**Condições (o revisor confere todas no G8c):**

1. `Pular` só com leitura bem sucedida, banco existente, **zero tabela** e charset ou collation diferente dos literais da criação. Erro de leitura sai como erro, nunca como `Pular`. Com qualquer tabela, continua `Recusar`; a linha-âncora de M9 e M17 fica idêntica.
2. O segundo nome não tem folga: mesma `decidirResto`; `Pular` no segundo dá `copia.banco_de_trabalho_preso`. Sem terceiro nome, sem laço.
3. Zero DDL e zero sessão sobre o pulado, inclusive pelo `recolherOutroNome`, que segue só com `ApagarTabelas`. `leitura_do_estado.cpp` não muda.
4. O salto pelo CREATE continua só com o 3678: o D20 segue morto no G8c.
5. Regra sem ramo por família. Ela vale para qualquer banco reservado vazio com outras opções, e fica de pé se a medida do R8c der `visivel_como_banco=nao`; nesse caso só muda o vermelho esperado dos presos no MariaDB (seção 4.4), não esta decisão.

**Muda no 8c (o CTO emenda a 4.3, a 4.4 e a seção 6 antes do R8c):** `restoVazioComOpcaoDiferentePulaAoSegundo` ganha a linha `os_dois_com_opcao_diferente` (os dois reservados vazios com a opção diferente): `copia.banco_de_trabalho_preso`, nenhum `ddl:` no diário, as duas leituras intactas. Prova a condição 2 na unidade, sem depender da medida do MariaDB. Conta: 3 linhas, entrada nova vale 3 + 2 = 5; total do 8c +4; vermelhos de unidade no R: 4 (no host, 3); pisos ESTIMADOS 2853 nativo e 2571 Flatpak, `piso_suite` 573 como está. Os slots de integração ficam como estão.

## 14. Emendas das revisões de 08/12/2026 (sobre `fbf97f8`)

Revisões: `security-engineer` e `tech-lead`, ambos REPROVA. Cada achado foi conferido contra o código de `fbf97f8`. O texto das seções 0 a 12 já está emendado no lugar; esta seção diz o que foi aceito, o que foi rejeitado e por quê. A seção 13.1 fica como o Narciso a escreveu; os números dela (pisos 2853 e 2571) ficam substituídos pela seção 6.

**Segurança 1 (remoção de cópia sem posse e sem banco): aceito em parte, com decisão do CTO.**
- Confirmado: `removerAsVencidas` (`retencao_abertura.cpp:617-638`) chama `removerCopia` (`:626`) sem a guarda que os DROPs e o R têm (`conferirAntesDoDrop`, `:138-158`); `removerCopia` (`arquivo_copia.cpp:587-607`) só confere nome, arquivo regular do dono, identidade e faz o `unlinkat`.
- Rejeitado o "banco da dona, vindo da marca da cópia": a cópia não tem dona. O nome só traz o instante e o R (`retencao.h:58-61`), e o cabeçalho, só instante, versão do app, família e versão do servidor e migrações (`src/foundation/sql/include/nl/foundation/sql/copia_formato.h:58-64`). Não há o que comparar por cópia.
- Decisão, entre as duas opções pedidas: **a guarda de posse e banco antes de cada remoção**, contra o banco da conexão lido no início do corpo (`:671`), pelo átomo `conferirPosseEBanco` extraído de `conferirAntesDoDrop` (seção 3.2), com 2 linhas de unidade (seção 3.3). Ela fecha o caso real dentro de uma abertura: a lista de protegidas vem das marcas relidas na conexão (`:563-577`, `:653`), e com a posse caída ou o banco trocado essa lista pode ser de outro banco.
- **O slot "cópia de outro banco nunca sai" não entra agora:** com a pasta única por usuário (`pasta_copias.h:17`), ele nasceria vermelho e só ficaria verde com uma pasta por banco ou com a identidade do banco no nome ou no cabeçalho da cópia (mudança de formato da 3.1c). O requisito vai à NL-3.8 (seção 11, INBOX nova, com as opções pasta por banco, identidade do banco na cópia ou um banco por instalação), que leva o slot. Até lá, nenhum binário chama a composição (seção 0), e a regra 12 da seção 2.2 deixa a exigência escrita no contrato. Não é corte por uso: o risco vale para qualquer usuário cuja instalação aponte para mais de um banco, e por isso o requisito vira item com dono. Esta parte não é nenhuma das duas opções pedidas por inteiro: o main a leva ao Narciso na revisão do 8b e ao resumo do líder.

**Segurança 2 (negativos da limpeza no 8b): aceitos 3 de 4.**
- Aceitos como slots de integração: posse perdida (`posseCaiNaLimpezaNaoApagaMais`), cópia ausente (`copiaAusenteParaOLugarSemApagar`) e cópia insegura (`copiaInseguraParaOLugarSemApagar`), com resultado exato e instantâneo igual (seção 3.3).
- Ressalva no de posse: o único ponto do observador na limpeza é P8, depois do primeiro DROP (`retencao_abertura.cpp:329-332`; a primeira guarda é em `:317`). Por isso a prova é "nada mais apagado depois da perda" (marca presente, cópia sem R), e não "nenhum DROP". Injetar antes exigiria um ponto novo no produto, fora do escopo.
- Rejeitado na integração o banco trocado: o executor só prepara (`preparado.cpp:22`), e `USE` não é preparável no MySQL 8.4 (seção 1). A troca de banco da sessão não é alcançável nos 7 pares MySQL sem superfície nova na Foundation, proibida no 8b. Ela fica provada na unidade, pela linha `banco_trocado_entre_drops` (`tst_retencao_abertura.cpp:150`) e pela linha nova `banco_trocado_nao_remove`. A fiação real do banco fica provada pelo caminho positivo: `limpezaDoAnteriorNaAberturaComRelogioInjetado` só passa se o banco lido pela frente real for igual à dona.

**Segurança 3 (teste de unidade que falha se `migracao.nao_implementado` aparecer em `src`): rejeitado.** Um teste que varre o texto do código é um portão sobre texto, não lógica de produto, e o piso de testes não admite portão novo nem script de verificação extra (`TESTES.md`; NF-33). E seria vermelho por natureza entre o G8a e o G8b, quando o código existe de propósito. A prova da remoção já é de comportamento: com o adaptador provisório, toda retenção devolve `migracao.nao_implementado` (`retencao_abertura.cpp:649`), e toda limpeza também. Os 6 slots do 8b só ficam verdes no G8b se as duas frentes reais estiverem ligadas. O `grep` do G8b fica como prova extra no relatório, e o revisor do G8b o confere.

**Tech-lead 1 (contagem de pares): aceito.** `tools/conteiner/matriz_banco.txt` tem 7 pares MySQL (fedora45 3, ubuntu26.04 1, mint22.3 2, manjaro 1) e 9 MariaDB (fedora45 4, ubuntu26.04 1, mint22.3 2, manjaro 2). Os 11 e 5 da 4.4 estavam errados; corrigidos na 4.4.

**Tech-lead 2 (fábrica atomizada, NF-32): aceito em parte.** A fábrica passa a só encadear átomos (regra 11 da seção 2.2). Rejeitada a "linha de teste por átomo": são fiação privada do `.cpp`, exercida inteira pelos 7 slots do 8a, e o piso de testes manda testar só lógica de produto. O único ramo sem slot é `copia.pasta_indisponivel` (o `F_DUPFD_CLOEXEC` devolvendo -1), que só se provoca esgotando descritores do processo do teste. Fica coberto pela leitura do revisor, e o custo de um slot assim passaria do que ele verifica.

**Tech-lead 3 (a montagem chama a fábrica): aceito.** A seção 2.3 diz agora que a montagem não chama a fábrica; quem chama é `migrarPelaComposicao`, que guarda a composição para a retenção do 8b.

**Tech-lead 4 (linhas da 13.1): aceito.** A 4.3, a 4.4, a seção 6 e a seção 7 levam as 3 linhas (+5 na entrada nova, +4 no 8c) e os 4 vermelhos de unidade (3 no host). Os nomes das 2 linhas que saem são os de hoje, com espaço: `charset diferente` e `collation diferente` (`tst_prova_restauracao.cpp:187-188`).

**Tech-lead 5 (`fixture=1` contraditório): rejeitado no mérito, texto esclarecido.** A contagem do `NL-BANCO-ROTULOS` é do `ctest -N -L` sobre o build, sem filtro por par (`tools/conteiner/ctest_banco_no_conteiner.sh:29-42`): ela dá `fixture=1` nos 16 pares, como a ordem dizia. A exclusão é só da rodada (`integracao_banco.sh:175-178`). A seção 5 diz agora isso sem ambiguidade.

**Tech-lead 6 (`piso_suite` 573 não recalculado): rejeitado no número, método esclarecido.** O `piso_suite` conta entradas de CTest (`flatpak/piso_suite.txt`, comentários do 7b ao 7d), não linhas: 571 + 1 (8a) + 0 (8b, só linhas) + 1 (8c, entrada nova em `tst_prova_restauracao`; a função nova de `tst_sql_validacao` não é entrada) = 573. A seção 6 escreve essa regra. O `conta.py` não se aplica antes do código (compara duas árvores): todos os pisos estão ESTIMADOS, e o executor os confirma por script em cada G.

**Pisos e slots depois das emendas (ESTIMADOS):**
- Nativo: 2849 no G8a, 2851 no G8b, 2855 no G8c.
- Flatpak: 2567, 2569 e 2573.
- `piso_suite`: 572, 572 e 573.
- `slots:`: 85 no 8a e 91 no 8b; no 8c, 94 (95 no ubuntu26.04).

### 14.1 Decisão do Narciso (CISO) sobre a emenda de segurança, 08/12/2026

**Segurança 1, guarda antes da remoção: ratificada, com a ressalva do alcance.** `conferirPosseEBanco` contra o banco lido em `:671` fecha o caso dentro de uma abertura (posse caída ou conexão trocada no meio). Ela não fecha o caso de dois bancos, e a regra 12 é comentário, não controle. Conferido que a cópia não tem dona (`retencao.h:58-61`, `copia_formato.h:58-64`): não há banco por cópia a comparar.

**Risco de dois bancos do mesmo usuário (FATO lido, não executado).** A pasta é uma por usuário (`pasta_copias.h:17`); a retenção do banco A protege só as cópias citadas pelas marcas de A (`retencao_abertura.cpp:563-577`); a cópia que protege o anterior de B não é citada ali e sai em geração mais 48 h mais 30 dias (`retencao.cpp:47-59`), pela remoção de `:617-638`. Efeito em B: o original não é apagado (o pré-voo de B dá `copia.ausente` e o lugar para), mas B perde o arquivo de proteção, inclusive o do anterior retido sem prazo da NL-I.444. Isso quebra a invariante "cópia citada nunca sai por prazo". Vale para qualquer instalação que aponte para mais de um banco; não é corte por uso (L-21).

**O que bloqueia o quê.**
- Não bloqueia o 8b nem o fecho da fatia: nenhum binário chama a composição (grep em HEAD: `retencaoNaAbertura` só em `migracao_banco.h` e `retencao_abertura.cpp`; proibição da seção 8).
- Bloqueia a ligação da composição na NL-3.8, que é a primeira vez que a retenção roda numa pasta real (uso do próprio líder e Produção Restrita incluídos). Portanto vem antes da publicação da NF-17, e não só antes dela: o slot "cópia de outro banco nunca sai" tem de estar verde antes de qualquer binário chamar `retencaoNaAbertura`.
- Condição para despachar o R8b: a INBOX da seção 11 existe no `TODO.md`. Hoje não existe (grep na worktree em `0eb6b8a` e no checkout principal), nem a do log em 0600. O main as põe antes do R8b.
- Acréscimos do CISO à INBOX: o portão é a ligação na NL-3.8, não a publicação; a opção (c) só vale se garantida por código (a identidade do banco gravada e conferida na abertura), nunca só por documentação ou pelo script da NL-3.6; o slot cobre também a cópia de um anterior retido sem prazo (NL-I.444).

**Segurança 2, banco trocado só na unidade: ratificada.** `USE` fora da lista do MySQL 8.4 (seção 1, lido) e o executor só prepara; `banco_trocado_entre_drops` existe em `tst_retencao_abertura.cpp:150`, e a linha nova `banco_trocado_nao_remove` cobre a remoção. A fiação real fica provada pelo positivo, como diz a seção 14.

**Segurança 3, teste que varre o código: rejeição ratificada.** A prova é de comportamento (os 6 slots só ficam verdes com as frentes reais); o `grep` vazio fica no relatório do G8b, e o revisor confere.

### 14.2 Decisões do CTO sobre as ressalvas do G8a (c) e (d), 08/12/2026

Sobre o patch do G8a (`/var/tmp/builds/claude-1000/nl3-1d-passo8-G/8a/g.patch`), aprovado por segurança e tech-lead com ressalvas. Modo autônomo do líder ("clevel decide duvidas").

**(c) `cofres` nulo na fábrica: recusa com código já existente, `cofre.indisponivel`.**
- Confirmado: o `Interno` desreferencia `*cofres_` ao montar as frentes, e a fábrica aceita o `unique_ptr` sem conferir; nulo é UB.
- Rejeitado o não nulo no tipo: o teste chama a fábrica com `mid::cofresSemGancho()` (`tst_migracao_sql_banco.cpp:345-346`), um `unique_ptr`; trocar o tipo muda o teste, e o G não muda teste (seção 8). Rejeitado código novo: a seção 8 autoriza só dois, e um terceiro não se paga.
- Escolhido `cofre.indisponivel` com o mesmo texto, "a versão dos cofres não está disponível" (`estado_do_real_sql.cpp:92`): o sentido é o mesmo (não há gancho de versão dos cofres), sem texto do servidor, nome nem caminho (NF-18), e quem chama na NL-3.8 lê um código que já conhece. Na fábrica ele sai como erro, sem passar pelo orquestrador, e nada é aberto.
- **Emenda da regra 11 da seção 2.2, por nome:** a fábrica faz (a), depois a recusa de `cofres` nulo, depois (b) e o `make_unique`, e mais nada. A recusa é uma linha condicional em linha, não um átomo novo. **Emenda da regra 6:** `cofres` nulo é recusado assim; quem chama hoje passa `cofresSemGancho()`.
- O cabeçalho ganha só uma linha de comentário na fábrica; a assinatura não muda. Prova: leitura do revisor, como o `copia.pasta_indisponivel` (seção 14, tech-lead 2). Nenhum slot novo, nenhum teste muda, pisos iguais.

**(d) `lock_wait_timeout` volta por `DEFAULT`: registrado como W9A-3, sem correção no passo 8.**
- Vale o contrato da `ordem_passo6c.md:298`: a espera volta ao padrão do servidor (`DEFAULT`) em todo caminho. A leitura de "valor de antes" na regra 9 da seção 2.2 e no slot `trocaOcupadaNaoDeixaEfeito` passa a ser "o padrão do servidor, que é o valor de antes enquanto o app não fixar `lock_wait_timeout` na sessão" (`opcoes_sessao.cpp:25-27` não o fixa). O slot não muda.
- Justificativa de desenho, não de uso: o app não é dono dessa espera; ela é política do servidor. Se o administrador muda o global com a sessão aberta, a volta ao `DEFAULT` leva a sessão à política nova, que é a que toda sessão nova já recebe; nenhum dado nem estado do produto depende do valor. A divergência só vira defeito se o app passar a fixar o valor na sessão, e é esse o gatilho do item.
- Corrigir agora também não cabe: `operacoes_copia_banco.cpp` está fora das listas do 8a, do 8b e do 8c; o átomo é o mesmo da limpeza; e um `SET SESSION lock_wait_timeout = ?` preparado é NÃO MEDIDO nas duas famílias.
- **W9A-3, texto verbatim para o `TODO.md`:** "W9A-3 (NL-3.1d, 14.2 d): a espera limitada de `operacoes_copia_banco.cpp` (`executarComEsperaLimitada` e `restaurarEsperaNaExcecao`) volta `lock_wait_timeout` por `DEFAULT`, o padrão do servidor, e não pelo valor lido antes. Escrever esse contrato no comentário dos dois átomos. Gatilho obrigatório: quem fizer o app fixar `lock_wait_timeout` na sessão (em `opcoes_sessao.cpp` ou em outro caminho) troca, na mesma fatia, a volta pelo valor lido antes do SET, com um R que fixa na sessão um valor diferente do padrão antes da troca e da limpeza e compara depois, nas duas famílias, e mede antes se `SET SESSION lock_wait_timeout = ?` é preparável em cada uma."
