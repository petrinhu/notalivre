<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 8 da NL-3.1d, a migração contra o servidor

Caetano (CTO), 08/12/2026, em modo autônomo do líder ("clevel decide duvidas"). Worktree `worktrees/NL-3.1d`, branch `fatia/NL-3.1d`, HEAD `f9c9a78` (passo 7 inteiro commitado, R7a a G7d). Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md` (seção 5.3, linhas do 8a, 8b e 8c; 5.4; linhas 8a, 8b e 8c da tabela da seção 6; DA-3.1d.9, .13 e .15; seção 11, itens (o) e (w)(4); respostas do líder P1, P3, P5 e P6). Contrato do harness: `onda3_NL-3.1d_ordem_passo11.md`, seção 2.2. Pendências herdadas: `onda3_NL-3.1d_ordem_passo1_adendo.md` seção 5; `ordem_passo4.md` decisão 6; `ordem_passo6a.md` seção 11; `ordem_passo6c.md` decisões 6 e 10, seção 4.6 (S1, S2, B1 e S5 do 8a) e E6; `ordem_passo7.md` seções 3.13 e 12. Modelo de forma: `onda3_NL-3.1d_ordem_passo7.md`.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` por parte (8a, 8b, 8c), instância nova a cada parte, modelo haiku; o R e o G da mesma parte podem ser instâncias diferentes. **Revisores**, distintos do executor (L-12): `security-engineer` (Narciso) nas três partes (a troca e a limpeza mexem em dado do usuário no servidor: NF-17 "apagar dado"); `qa-engineer` no 8a e no 8c (arnês novo, slot medido, rótulos do harness). O main, ao despachar, põe no prompt o caminho absoluto dos manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/` (em especial `TESTES.md` e `CONTRACT.md`).

**O passo sai em três partes, em série, cada uma com R e G próprios:**

| Parte | Camadas | Assunto |
|---|---|---|
| 8a | Mid (composição) e integração | a composição real `OperacoesReaisDaMigracao` (as 15 frentes, o relógio real, o log com a allowlist), e a migração inteira contra o servidor nas duas famílias: troca e conferência, conta de 8 privilégios, falha antes da troca, escrita alheia pega pela conferência ao vivo, chave estrangeira recusada sem DDL, troca ocupada sem efeito, marca apagada antes da troca |
| 8b | Mid (composição) e integração | as frentes da limpeza e da retenção ligadas ao real, e o anterior no servidor: guardado depois da troca, apagado na abertura pelo relógio do servidor (injetado por dado), e a segunda migração no `nl_ant2_` com cada lugar no próprio prazo |
| 8c | Foundation, Mid e integração | o código 3678 com nome próprio e o salto ao segundo nome reservado nas duas famílias (diretório preso), a soltura explícita da trava da base no migrador, e a medida da migração com a fixture realista nos 2 pares do ubuntu26.04 |

O executor faz **só a parte que o main mandar** e para. Cada parte começa depois do G da anterior commitado e com o CI verde (o R da parte seguinte não espera o CI do G anterior só se o main decidir; o padrão é esperar). O R8c espera também a resposta do Narciso à pergunta N1 da seção 13; sem resposta em tempo, vale a regra da seção 13 (R8c pela opção 1, G8c só depois da revisão dele).

**Sozinho na worktree:** nenhum outro passo corre junto. Sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` nem `commit`: o main commita e faz o push, R e G em pushes separados.

**Nada do passo 8 é ligado ao app:** a composição nasce pública na Mid, mas nenhum binário do produto (`apps/`, `src/mid/composicao`) a chama nesta fatia. A chamada na abertura e na tela é da NL-3.8, sob a NF-17 e a L-70 (seção 11). Nenhum dado de usuário real é tocado: os testes usam bancos `notalivre_teste_*` criados e apagados pelo próprio slot.

## 0. Leia antes, e pare se a ordem divergir do código

- **Todas as partes:** `src/mid/include/nl/mid/persistencia/migracao_banco.h` inteiro (as 15 referências de `OperacoesDaMigracao`, `migrarBanco`, `retencaoNaAbertura`, `ResumoDaRetencao`, `estadoDoRealSobre`, `cofresSemGancho`, `ConfirmacaoDaMigracao::doUsuario`, `ObservadorDaMigracao`); `src/mid/persistencia/migracao_banco.cpp:280-349` (`migrarBanco`, passos 0 a 3 e o fim); `src/mid/include/nl/mid/persistencia/operacoes_copia_banco.h` (`OperacoesReaisDaCopia`, `geracao()`, `restauracao()`, `conferencia()`); `src/mid/persistencia/operacoes_copia_banco.cpp:220-430` (o `Adaptadores`, `erroDaTroca`, `TrocaSqlNoReal`, `restaurarEsperaNaExcecao`); `src/mid/persistencia/adaptadores_copia.h` inteiro; `src/mid/persistencia/registro_da_migracao.h` e `.cpp` (`RegistroEmLog`, `allowlistDaMigracao`, `catalogoDeEventosDaMigracao`); `src/mid/persistencia/fonte_de_tempo.cpp`; `src/mid/include/nl/mid/persistencia/catalogo_copia_produto.h` (`validarCatalogoDoProduto`); `src/foundation/log/include/nl/foundation/log/log.h` e `log.cpp:136-170` (a linha JSON: `"evento":"<nome>"`); `tests/integracao/banco/tst_copia_banco.cpp:1-330` (ajudantes do namespace anônimo, `prepararBanco`, `cleanup()` em `:687`), `:1182-1214` (`restoVazioComOutraCollationRecusado`) e `copiaGrandeMedida`; `tests/integracao/banco/ambiente_banco.h` (`usuario` é a conta de administração do teste, `usuarioProduto` a do produto); `tests/integracao/banco/CMakeLists.txt` inteiro; `.github/workflows/ci.yml:880-910` (`slots:`); `tests/unit/mid/persistencia/falsa_copia.h` (`catalogoDeTeste`, `conjuntoDoPar`, os literais do par).
- **8a, mais:** `src/mid/persistencia/pre_troca.cpp` (onde `lerValorDaMarca` é lida, `:60`); `preservacao_do_temporario.cpp` (se a conferência da preservação, P5, lê a marca); `troca_do_banco.cpp:90-125` (P6 e P7, `depoisDoErroDaTroca`); `conferencia_ao_vivo.cpp`.
- **8b, mais:** `src/mid/persistencia/retencao_abertura.cpp` inteiro; `retencao.h` (`kGuardaDoAnteriorSegundos` = 48 h, `kGuardaDaCopiaSegundos` = 30 dias); `estado_do_real_sql.cpp` (o SELECT do `troca_em` e o `agoraDoServidor`); `banco_temporario.cpp:140-170` (a marca: `troca_em DATETIME`, gravada com `UTC_TIMESTAMP()`).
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

## 1. Pesquisa e leituras que sustentam as decisões (NF-25)

- **MySQL 8.4 Reference Manual, 15.1.20.5 FOREIGN KEY Constraints** (lido em 08/12/2026, https://dev.mysql.com/doc/refman/8.4/en/create-table-foreign-keys.html): criar a restrição exige o privilégio REFERENCES na tabela pai. Consequência: a conta do produto (8 privilégios, `tools/conteiner/banco/sql_root.sh:54`, sem REFERENCES) não cria a chave estrangeira do slot `chaveEstrangeiraRecusadaSemDdl`; o arnês a cria pela conta de administração do teste (`usuario`), e o produto só a encontra.
- **MySQL 8.4 Error Reference**, já citado verbatim na decisão 6 da `ordem_passo4.md`: "Error number: 3678; Symbol: ER_SCHEMA_DIR_EXISTS". No MariaDB 11.8 o comportamento com o diretório sem `db.opt` é INFERÊNCIA do plano (seção 11, item (o)): o diretório aparece como banco vazio, com o conjunto e a collation padrão do servidor, e `decidirResto` devolve `Recusar`. A linha `NL-BANCO-PRESO ... visivel_como_banco=<sim|nao>` do harness (passo 11) e o R8c medem.
- **Medidas do CI** (`NL-COPIA-MEDIDA`, runs do 7d): cópia de 8 MiB mais prova em 1,1 a 1,4 s, pico perto de 37 MB. Base da estimativa de tempo da fixture realista (seção 10, decisão 10).
- **`fcntl(2)`, `F_DUPFD_CLOEXEC`** (man7.org, https://man7.org/linux/man-pages/man2/fcntl.2.html): o descritor novo aponta para a mesma descrição de arquivo aberta, com `FD_CLOEXEC`. Consequência: a segunda posse da pasta de cópias (seção 2.2, regra 10) é o mesmo diretório já conferido, sem reabrir pelo caminho.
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

No R8a, a fábrica devolve `std::unexpected(Erro{"migracao.nao_implementado", nullopt, "a composição ainda não está pronta"})` e `RelogioDaMigracaoDoSistema::agoraMs()` devolve 0. Nada mais.

### 2.3 Arnês comum da integração (`arranjo_do_produto.h` e `catalogo_migracao_banco.h`)

- **`arranjo_do_produto.h`**, só para os executáveis novos: o `Arranjo`, `arranjoProduto()`, `dadosDe(...)` com a conta do produto, `dadosDeAdministracao(...)` com a conta `usuario`, `abrir(...)` que imprime as linhas `NL-TLS` e `NL-CONECTOR` uma vez por processo, e `situacao(...)` (texto do resultado: `ok` ou o código do erro). Os gêmeos já existentes em `tst_copia_banco.cpp` e `tst_travas_banco.cpp` ficam como estão e vão à W9A (seção 11, item W9A-1).
- **`catalogo_migracao_banco.h`**: banco real do teste `notalivre_teste_migracao` (utf8mb4, utf8mb4_bin), criado e apagado pela conta de administração. Três migrações embutidas com SQL real e checksum calculado pelo mesmo caminho do produto:
  - V0001: `CREATE TABLE nl_teste_mig_notas (id BIGINT NOT NULL PRIMARY KEY, valor_centavos BIGINT NOT NULL, texto VARCHAR(200) NOT NULL, bytes VARBINARY(64) NULL) ENGINE=InnoDB` (dinheiro em centavos inteiros: NF-19).
  - V0002: `CREATE TABLE nl_teste_mig_novos (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB`.
  - V0003: `CREATE TABLE nl_teste_mig_terceira (id BIGINT NOT NULL PRIMARY KEY) ENGINE=InnoDB`.
  - `catalogoDaVersao(int n)` devolve o `CatalogoDeCopia` do app na versão n (2 ou 3), com as tabelas, as entradas de cada tabela com `versaoInicial` e `versaoFinal`, os literais da troca para o par (1,2) e (2,3) nos dois lugares (`nl_ant_` e `nl_ant2_`), os DROPs do anterior para k = 1 e k = 2 nos dois lugares e as páginas do anterior, no molde de `falsa_copia.h` (`conjuntoDoPar`), mas com os nomes destas tabelas. Todo SQL é literal (NF-34 c).
  - V0002 alternativa para `falhaAntesDaTrocaDeixaOOriginal`: `ALTER TABLE nl_teste_mig_notas ADD COLUMN texto VARCHAR(10) NOT NULL` (coluna que já existe: falha no temporário, nunca no real), num catálogo próprio `catalogoQueFalhaNaVersao2()`.
- **Montagem de cada slot:** a conta de administração apaga `notalivre_teste_migracao`, `notalivre_restauro` e `notalivre_restauro2`; cria o banco real; o produto abre o executor do app nele e roda `sql::migrar` só com V0001; insere 3 linhas (`id` 1 a 3, `valor_centavos` 1050, 2099 e 0, texto `nota 1` a `nota 3`, `bytes` com um byte cada); cria a pasta de cópias num `QTemporaryDir` (0700) e chama a fábrica. Cada passo da montagem usa `QVERIFY2(..., situacao(...))`, que imprime o código do erro (lição do 6a3).
- **`cleanup()`** do executável apaga os três bancos pela conta de administração.
- **Instantâneo do banco:** `instantaneo(executor, banco)` devolve a lista ordenada dos nomes de tabela de `information_schema.TABLES` e, por tabela do catálogo, todas as linhas por `ORDER BY id`, em texto. Comparar instantâneos é a prova de "nada mudou".
- **Migrar pela composição:** `migrarPelaComposicao(...)` monta as operações pela fábrica e roda `migrarBanco(ops->operacoes(), ops->produto(), ConfirmacaoDaMigracao::doUsuario(), observador)`; devolve `situacao` do primeiro erro (da fábrica ou da migração) ou o texto do resultado. No R8a o texto é `migracao.nao_implementado`: é isso que deixa cada slot vermelho na primeira asserção de comportamento, sem `QVERIFY` sobre a fábrica.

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

**Pode tocar:** `src/mid/persistencia/operacoes_migracao_banco.cpp` (só as frentes `limpeza` e `retencao`, e a remoção do adaptador "ainda não ligado"); `tests/integracao/banco/tst_migracao_sql_banco.cpp`, `catalogo_migracao_banco.h` e `CMakeLists.txt` da integração; as quatro linhas `slots:`.

**Não pode tocar:** o resto da lista do 8a; `retencao_abertura.cpp`, `retencao.cpp`, `retencao.h`, `estado_do_real_sql.cpp`; os pisos de unidade (nenhuma função de unidade nova).

### 3.2 Contrato

- No G8b, `limpeza` liga a `LimpezaSqlNoReal(executorDoApp, catálogo guardado)` e `retencao` a `ArquivosDaRetencaoEmDisco` sobre a segunda posse da pasta, criada no G8a (seção 2.2, regra 10). A assinatura da fábrica não muda; os slots do 8a não mudam.
- Nenhuma regra da retenção muda: prazo do anterior pelo relógio do servidor (48 h, DA-3.1d.9), cópia pelos dois relógios (30 dias depois do R), trilha `migracao.limpeza` (DA-3.1d.15).
- **Relógio injetado por dado:** o slot não mexe em relógio nenhum. Ele envelhece a marca, pela conta de administração, com o literal `UPDATE nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR` (ou `nl_ant2_marca`). 49 h e não 48 h: folga de uma hora sobre o limite, sem depender de `>` ou `>=`.

### 3.3 Testes (3 slots novos, mesmo executável, mesmas propriedades do 8a, `TIMEOUT 120`)

O texto do resumo da retenção, montado pelo arnês: `apagados=%1 gravados=%2 retidos=%3 semcopia=%4 renomeadas=%5 removidas=%6` (os campos de `ResumoDaRetencao` na ordem do cabeçalho; `copiasGuardadas` e `copiasIgnoradas` ficam fora da primeira asserção e não são conferidos neste passo). Se a retenção devolver erro, o texto é o código.

| Slot | Montagem | Primeira asserção | Depois |
|---|---|---|---|
| `anteriorNoBancoRealDepoisDaTroca` | a comum; `migrarPelaComposicao` com a versão 2 dá `migrado` (montagem); a retenção pela mesma composição, logo depois | `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` | `nl_ant_nl_teste_mig_notas` com as 3 linhas de antes; `nl_ant_marca` presente; o arquivo de cópia com o nome de antes (sem R) |
| `limpezaDoAnteriorNaAberturaComRelogioInjetado` | a mesma, mais o `UPDATE` de 49 h em `nl_ant_marca` | `apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0` | nenhuma tabela `nl_ant_` nem `nl_ant_marca`; o arquivo de cópia renomeado com R (mesmo prefixo, padrão do 7a); as tabelas do real iguais ao instantâneo depois da troca; o texto do log tem `"evento":"migracao.limpeza"` e não tem `notalivre_`, `nl_ant`, `copia-` nem `/`; uma segunda retenção dá `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` (a cópia renomeada ainda está nos 30 dias) |
| `segundaMigracaoComAnteriorGuardado` | a comum; migra 1 para 2 (catálogo da versão 2), retenção imediata; migra 2 para 3 (catálogo da versão 3, composição nova sobre o mesmo executor e a mesma pasta) e dá `migrado` (montagem) | a retenção logo depois: `apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0` | `nl_ant_` (k = 1) e `nl_ant2_` (k = 2) presentes, cada um com a própria marca; `UPDATE` de 49 h só em `nl_ant_marca`; retenção: `apagados=1 ... renomeadas=1 removidas=0` e o `nl_ant2_` intacto; `UPDATE` de 49 h em `nl_ant2_marca`; retenção: `apagados=1 ... renomeadas=1 removidas=0`; no fim, nenhuma tabela de anterior (P1: a segunda troca vai ao `nl_ant2_`, e cada lugar sai pelo próprio prazo) |

### 3.4 R8b e G8b

- **R8b:** os 3 slots e as linhas `slots:` de 85 para 88. A composição do G8a ainda tem a limpeza "ainda não ligada": a retenção devolve `migracao.nao_implementado`, mesmo sem nada vencido, porque `removerCopiasVencidas` sempre chama `operacoes.retencao.listarCopias()` (`retencao_abertura.cpp:649`). Esperado: **3 vermelhos em cada um dos 16 pares, na primeira asserção**, com esse texto. Nenhum vermelho de unidade.
- **G8b:** as duas frentes reais e a remoção do adaptador provisório. Prova extra no relatório: `grep -rn "migracao.nao_implementado" src` vazio. Pisos: os do G8a (nenhuma função de unidade nova).

## 4. Parte 8c: diretório preso, soltura da trava da base e a medida

### 4.1 Arquivos

**Pode tocar:**

- `src/foundation/sql/erros.cpp` (o 3678).
- Novo `src/foundation/sql/include/nl/foundation/sql/codigos_do_servidor.h`, com uma só constante pública: `inline constexpr std::string_view kCodigoDoDiretorioDoBancoExistente = "sql.diretorio_do_banco_existe";` (NF-03). `executor.h` fica intocado (proibido pela seção 6 do plano).
- `src/mid/persistencia/banco_temporario.h` (`kCodigoDoDiretorioPreso` passa a ser a constante da Foundation: fonte única, plano 11 (o)) e `banco_temporario.cpp` (só `decidirResto` e `prepararTemporario`, se a decisão N1 da seção 13 for a opção 1).
- `src/foundation/sql/privado/nl/foundation/sql/trava_da_base.h` e `src/foundation/sql/migracao_aplicacao.cpp` (soltura explícita, plano 11 (w)(4)).
- `tests/unit/foundation/sql/tst_sql_validacao.cpp`; `tests/unit/mid/persistencia/tst_adaptadores_copia.cpp` (só o vetor de códigos de `semTextoDoServidorEmTodoCodigoDoBanco`); `tests/unit/mid/persistencia/tst_prova_restauracao.cpp` (só a divisão de `restoVazioComOpcaoDiferenteRecusado`, com N1 = opção 1) e o `CMakeLists.txt` dele (entrada nova).
- `tests/integracao/banco/tst_copia_banco.cpp` (2 slots presos, a preparação deles, o `cleanup()`, e a mudança de `restoVazioComOutraCollationRecusado` se N1 for a opção 1); `tests/integracao/banco/tst_migrador_banco.cpp` (1 slot); novo `tests/integracao/banco/tst_migracao_medida.cpp`; `tests/integracao/banco/CMakeLists.txt`.
- As quatro linhas `slots:`; os pisos.

**Não pode tocar:** `executor.h`, `executor.cpp`, `conexao.cpp`, `leitura.cpp`, `opcoes_sessao.cpp`; `tools/**` (o harness do passo 11 já faz as rodadas); `src/mid/composicao/**`, `apps/**`; `operacoes_migracao_banco.*` (fechados no 8b).

### 4.2 Contrato

1. **3678:** `erroDeExecucao(3678, ...)` devolve o código `sql.diretorio_do_banco_existe`, sem o texto do servidor, pela mesma forma do 1205. A constante pública é a única fonte do texto; o Mid usa `nl::foundation::sql::kCodigoDoDiretorioDoBancoExistente` em `kCodigoDoDiretorioPreso` (ou a troca direta, apagando a constante do Mid, se nenhum outro uso a pedir).
2. **MariaDB (decisão N1, seção 13, opção 1 recomendada). A linha-âncora dos mutantes M9 e M17, `if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {`, fica idêntica e única em `banco_temporario.cpp`:** em `decidirResto`, banco reservado **sem tabela** e com conjunto ou collation diferente dos da criação deixa de ser `Recusar` e passa a ser um novo `DecisaoDoResto::Pular`, que `prepararTemporario` trata como o diretório preso: o primeiro salta ao segundo; o segundo dá `copia.banco_de_trabalho_preso`. O banco pulado nunca é usado, alterado nem apagado. Banco reservado **com tabela** e outras opções continua `Recusar`. Uma função, um assunto (NF-32): a regra nova fica em `decidirResto`, o salto em `nomeDoBancoDeTrabalho` ou numa irmã dele, sem misturar.
3. **Soltura explícita da trava da base (plano 11 (w)(4)):** `TravaDaBase` ganha `[[nodiscard]] std::expected<void, nl::base::Erro> soltar()`, que solta, marca a trava como não tomada e devolve a resposta de `respostaDaSoltura` (`migracao.trava_falhou` quando o servidor não soltou). `migrar` chama `soltar()` no fim do caminho de sucesso e devolve o erro dela se houver; no caminho de erro, o primeiro erro sai e a soltura do destrutor fica (ela não pode trocar o erro). O destrutor só solta se ainda tomada: serve ao caminho de exceção e de erro.
4. **Medida:** `tst_migracao_medida.cpp`, slot `migracaoComFixtureRealistaMedida`, imprime uma linha `NL-MIGRACAO-MEDIDA tempo_ms=<n> bytes=<n> pico_kib=<n>`, exatamente no formato da seção 2.2 do passo 11, com `tempo_ms` do `migrarBanco` inteiro, `bytes` do arquivo de cópia e `pico_kib` de `VmHWM` em `/proc/self/status`. Sem limite (L-43): o slot passa se a migração dá `migrado` e a linha sai uma vez.

### 4.3 Testes

| Slot | Onde, rótulos | Montagem | Primeira asserção | Depois |
|---|---|---|---|---|
| `diretorioDoBancoExistenteTemCodigoProprio` | `tst_sql_validacao` (função nova, sem linhas) | nenhuma | `erroDeExecucao(3678, "diretorio").codigo()` igual a `sql.diretorio_do_banco_existe` | `erroDeExecucao(1007, "x").codigo()` igual a `sql.execucao` (o 1007 não é preso) |
| (linha no vetor) | `semTextoDoServidorEmTodoCodigoDoBanco` | o código novo entra no vetor | cobertura, sem contar como vermelho | nenhuma |
| `diretorioPresoPassaAoSegundoNome` | `tst_copia_banco`, `LABELS "banco;banco_preso_primeiro"`, `RESOURCE_LOCK notalivre_restauro` | preparação própria `prepararBancoSemReservados`: apaga e cria só `notalivre_teste_copia`, nunca os reservados; 2 linhas; gera a cópia | a prova da restauração (`provar`) igual a `ok` | `notalivre_restauro2` foi usado e está sem tabela no fim; no MySQL, `notalivre_restauro` não aparece em `information_schema.SCHEMATA`; no MariaDB, aparece sem tabela e com a collation de antes; o real igual |
| `osDoisPresosRecusamSemTocar` | `tst_copia_banco`, `LABELS "banco;banco_preso_os_dois"`, `RESOURCE_LOCK notalivre_restauro` | a mesma | `provar` igual a `copia.banco_de_trabalho_preso` | os dois reservados como estavam (mesma leitura do slot anterior); o real igual |
| `restoVazioComOutraCollationRecusado` passa a `restoVazioComOutraCollationPulado` (só com N1 = opção 1) | `tst_copia_banco`, rodada normal | a de hoje | `provar` igual a `ok` | o primeiro reservado com `utf8mb4_general_ci` e sem tabela; o segundo usado e sem tabela no fim; os dois apagados no fim do slot |
| `restoVazioComOpcaoDiferentePulaAoSegundo` (só com N1 = opção 1) | `tst_prova_restauracao`, entrada nova, 2 linhas: `charset_diferente` e `collation_diferente`, que saem de `restoVazioComOpcaoDiferenteRecusado` (esta fica com as 2 linhas `resto_com_*`, que continuam recusa) | a falsa com o primeiro reservado vazio e com a opção diferente, o segundo ausente | `QVERIFY(mundo.ops.diario.contains("temp2:ler"))` (hoje a recusa vem antes de ler o segundo) | a restauração sem erro; nenhum `ddl:` sobre o primeiro (só o CREATE e o resto do segundo); `mundo.ops.temp` com o charset e a collation de antes |
| `travaDaBaseSoltaNoFimComResposta` | `tst_migrador_banco`, `LABELS banco` | banco próprio do executável; migração embutida de teste `DO RELEASE_ALL_LOCKS()` (solta a trava da base no meio do `migrar`, na mesma sessão) | `sql::migrar` igual a `migracao.trava_falhou` | outra sessão vê a trava da base livre (`IS_FREE_LOCK` igual a 1). Se o `DO` não puder ser preparado numa família (NÃO MEDIDO), seção 10, decisão 9 |
| `migracaoComFixtureRealistaMedida` | `tst_migracao_medida`, `LABELS "banco;banco_fixture_realista"`, `RESOURCE_LOCK notalivre_restauro`, `TIMEOUT 900` | banco `notalivre_teste_medida`, com catálogo próprio `catalogoDaMedida()` em `catalogo_migracao_banco.h`: V0001 `CREATE TABLE nl_teste_mig_carga (id BIGINT NOT NULL PRIMARY KEY, carga VARBINARY(16384) NOT NULL) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_bin`, V0002 a `nl_teste_mig_novos` do 8a, literais do par (1,2) no molde do 8a (o `nl_teste_mig_notas`, de `VARCHAR(200)` e `VARBINARY(64)`, não cabe 16 KiB); 30 000 linhas de 16 KiB (perfil da pequena empresa, DA-3.1d.13, INFERÊNCIA; o teto por valor da cópia é 64 MiB, `kTetoValorCopia`), inseridas por `inserirPagina` em páginas de 500 | `migrarPelaComposicao` igual a `migrado` | uma linha `NL-MIGRACAO-MEDIDA` no formato; contagem de linhas do real igual a 30 000 |

**`cleanup()` do `tst_copia_banco`:** apaga também `notalivre_restauro2`; nos dois slots presos não apaga nenhum reservado (o slot sabe o próprio nome por `QTest::currentTestFunction()`), para não desfazer o diretório que o harness criou.

**Linhas `slots:` no fim do 8c:** fedora45, manjaro e mint22.3 em 91 (88 + 2 presos + 1 trava); ubuntu26.04 em 92 (mais a fixture, que só roda nos dois pares dele: passo 11, decisão 1). O harness soma as rodadas.

### 4.4 R8c e G8c

- **Antes do R8c:** a resposta do Narciso à N1 (seção 13). A regra é uma só: com a opção 1 (a recomendada, e a que vale se ele não responder a tempo), o R8c sai como abaixo e o G8c só começa depois da revisão do Narciso sobre o R8c. Com a opção 2 ou 3, o CTO emenda esta seção antes do R8c.
- **R8c:** os slots, as linhas no vetor, a constante pública declarada, `TravaDaBase::soltar()` declarada com corpo que devolve `{}` sem soltar (esboço que não chega ao G), as linhas `slots:` e os rótulos. Esperado:
  - unidade, só no CI (no host, `tst_sql_validacao` só passa por `-fsyntax-only`; `tst_prova_restauracao` roda no host): **3 vermelhos**, `diretorioDoBancoExistenteTemCodigoProprio` (recebe `sql.execucao`) e as 2 linhas de `restoVazioComOpcaoDiferentePulaAoSegundo` (sem `temp2:ler`); no host, só as 2 linhas;
  - nos 16 pares: `restoVazioComOutraCollationPulado` vermelho com `copia.banco_temporario_ocupado`;
  - MySQL (11 pares): `diretorioPresoPassaAoSegundoNome` e `osDoisPresosRecusamSemTocar` vermelhos com `sql.execucao`;
  - MariaDB (5 pares): os dois presos vermelhos com `copia.banco_temporario_ocupado` (se a medida mostrar `visivel_como_banco=sim`; com `nao`, o MariaDB se comporta como o MySQL e o CTO revê a N1 pelo dado);
  - `travaDaBaseSoltaNoFimComResposta` vermelho com `ok` nos 16 pares (hoje o destrutor engole a resposta);
  - `migracaoComFixtureRealistaMedida`: nasce verde por natureza (mede). Pela resposta P5 do líder, uma sabotagem numa branch descartável (por exemplo, a linha de medida fora do formato) prova que o harness o reprova; o main a lista antes do push e a branch some depois.
- **G8c:** o mapeamento, a constante única, a decisão N1, a soltura explícita. Nenhum teste muda. A conta do 3678 em `mysql80` e `mysql97` sai do mesmo run (os 11 pares MySQL).

## 5. Integração: slots, rótulos e o que o harness já faz

| Fim de | fedora45 (7) | ubuntu26.04 (2) | manjaro (3) | mint22.3 (4) | Conta no comentário |
|---|---|---|---|---|---|
| base (7d) | 78 | 78 | 78 | 78 | 4 TLS + 30 executor + 12 migrador + 4 cópia sql + 20 cópia + 8 travas |
| 8a | 85 | 85 | 85 | 85 | + 7 de `tst_migracao_sql_banco` |
| 8b | 88 | 88 | 88 | 88 | + 3 do anterior |
| 8c | 91 | 92 | 91 | 91 | + 2 presos (rodadas próprias) + 1 trava; + 1 fixture só no ubuntu26.04 |

O `NL-BANCO-ROTULOS` do 8c fica `fixture=1 preso_primeiro=1 preso_os_dois=1` nos pares do ubuntu26.04 e `fixture=1` contado mas excluído nos outros (o harness exclui `^banco_fixture_realista$` fora da lista). Os slots de integração não mexem nos pisos de unidade.

## 6. Pisos, no fim de cada G, contados por script

Regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`: entrada nova conta linhas mais 2; entrada sem linhas conta 3; linha nova em entrada existente conta 1. `tst_adaptadores_copia` registra uma entrada de CTest por slot; `tst_sql_validacao` é uma entrada só, e cada função nova soma 1. **Base:** G7d, nativo 2846 (nas quatro distros), Flatpak 2564, `piso_suite` 571.

| Parte | Conta | Vermelhos de unidade no R | Nativo | Flatpak | `piso_suite` |
|---|---|---|---|---|---|
| 8a | `relogioDaMigracaoDoSistemaAnda` entrada nova sem linhas, 3 | 1 | 2849 | 2567 | 572 |
| 8b | nada de unidade | 0 | 2849 | 2567 | 572 |
| 8c | `diretorioDoBancoExistenteTemCodigoProprio` +1 (entrada existente); `restoVazioComOpcaoDiferenteRecusado` perde 2 linhas (-2); `restoVazioComOpcaoDiferentePulaAoSegundo` entrada nova com 2 linhas, 2 + 2 = 4; a linha do vetor não conta; total +3 | 3 | 2852 | 2570 | 573 |

Todos ESTIMADOS. O executor confirma por script, antes do G, que `tst_adaptadores_copia` e `tst_sql_validacao` rodam no Flatpak (nenhuma linha em `flatpak/testes_fora_do_flatpak.txt`) e recalcula; o run mede. Integração: só as linhas `slots:` da seção 5.

## 7. Compilação e prova no host (trabalho pesado)

Pastas `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>/<8a|8b|8c>/`; logs `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>-<parte>.log`. Tudo pela trava `~/.claude/bin/pesado --teto 30 -- <comando>`, um pesado por vez, sem janela, sem `nice`, `taskset` nem `systemd-run` por cima (a trava já os aplica).

- **Não há `mysql.h` no host:** os 9 arquivos de `src/foundation/sql` que o pedem (`conexao`, `executor`, `leitura`, `modo_aberto`, `modo_fixado`, `opcoes_sessao`, `preparado`, `transacao_mysql`, `vinculos`) só compilam no CI. `erros.cpp` e `migracao_aplicacao.cpp` compilam no host.
- **Kit:** copiar, nunca editar no lugar, `/var/tmp/builds/claude-1000/nl3-1d-passo6c-R/6c4/compila.sh` e `job.sh` (compilação de cada fonte da Mid e da Foundation com `-Werror`, link com `--unresolved-symbols=ignore-all` só no host e só para o binário de unidade) e o rascunho de `6c3/rascunho/mysql.h` com `shim_costura.cpp`; o molde do `-fsyntax-only` está em `/var/tmp/builds/claude-1000/nl3-1d-passo7-G/syn.sh`. Se o rascunho de `mysql.h` precisar de mais declarações, estende-se a cópia, fora da árvore.
- **8a e 8b:** compilar todas as fontes da Mid (inclusive `operacoes_migracao_banco.cpp`) com `-Werror`; esperado `FALHARAM=9`, só os 9 nomes acima; linkar e rodar `tst_adaptadores_copia` (R: 1 vermelho, `relogioDaMigracaoDoSistemaAnda`; G: verde), `tst_migracao_banco`, `tst_retencao_abertura`, `tst_prova_restauracao` (verdes); `-fsyntax-only` de `tst_migracao_sql_banco.cpp`, `tst_copia_banco.cpp` e `tst_travas_banco.cpp` com as flags do `syn.sh`.
- **8c:** o mesmo, mais `erros.cpp` e `migracao_aplicacao.cpp` compilados; `-fsyntax-only` de `tst_sql_validacao.cpp`, `tst_migrador_banco.cpp`, `tst_migracao_medida.cpp`; `tst_adaptadores_copia` rodado (verde no R e no G: a linha do vetor é cobertura); `tst_prova_restauracao` rodado (R: 2 vermelhos; G: verde).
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

Por parte, em até 6 linhas: os arquivos tocados; no R, a lista dos vermelhos esperados (nome e texto da primeira asserção) e o resultado do host (o vermelho de unidade que roda no host: `relogioDaMigracaoDoSistemaAnda` no R8a, nenhum no R8b, as 2 linhas de `tst_prova_restauracao` no R8c; `FALHARAM=9`; `-fsyntax-only` limpo); no G, o verde do host; os pisos contados por script; as linhas `slots:`; e qualquer parada da seção 0, com o motivo. O detalhe vai num arquivo em `/var/tmp/builds/claude-1000/nl3-1d-passo8-<R|G>-<parte>.relatorio.txt`, com o caminho no relatório.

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
- **W9A-1:** os gêmeos `arranjoProduto` e `dadosDe` de `tst_copia_banco.cpp` e `tst_travas_banco.cpp` passam a usar `arranjo_do_produto.h` (L-17), na Onda 9A.
- **W9A-2:** o literal `sql.espera_esgotada` em `operacoes_copia_banco.cpp` passa a vir de `codigos_do_servidor.h`, com o 1205 entrando no cabeçalho.
- Os itens A e B da seção 3.13 da ordem do passo 7 seguem bloqueados até o passo 13; o item C fica com a W9A.

## 12. Pontos para o líder

Nenhum ponto exige o líder neste passo: nada é ligado ao app, nada muda schema do usuário, nada vai a terceiros. Informativo, para o resumo do main: a decisão N1 (seção 13) muda um comportamento já aprovado do 3.1c (reservado vazio com outra collation passa de recusa a salto), dentro da intenção da P6 ("o app passa sozinho ao segundo nome"); é reversível na branch e nenhum merge na `onda-3` acontece sem o resumo ao líder.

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
