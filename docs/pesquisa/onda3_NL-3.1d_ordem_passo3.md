<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa -->

# Ordem de serviço do CTO (L-18): passo 3 da NL-3.1d, funções puras de prazo e de estado

Caetano (CTO), 01/12/2026, 05:05 UTC. Plano: `docs/pesquisa/onda3_NL-3.1d_plano.md`, no `0159d83`. Modelo de forma: a ordem do passo 1 e os adendos 1 e 2. Regime da noite de 30/11 para 01/12 (L-15): as decisões que tomei no lugar do líder estão no item 11, com o motivo, para a ratificação dele.

> Uso ou contagem de uso no repositório de um consumidor identificado nunca corta escopo, desenho ou qualidade de um produto feito para distribuição.

**Executor:** um `bigtech:backend-engineer` (segunda instância). **Revisor**, distinto do executor (L-12): `security-engineer` (plano, seção 6, linha do passo 3).

**Corre ao mesmo tempo que o passo 2**, por outro executor, na mesma worktree (`/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/nfse/worktrees/NL-3.1d`). Os arquivos dos dois são disjuntos (item 1). Arquivo modificado que não está no seu item 1 é do outro executor: não o leia para decidir, não o reverta, não o formate.

**Leia antes,** no plano: a seção 1 (passos 4, 11 e 13 do fluxo); a seção 2 inteira (os pontos P1 a P8); as DA-3.1d.7, .9, .10, .11, .16, .17 e .18; as respostas do líder P1 e P7 (seção 8); as linhas de `tst_retencao` e `tst_estado_migracao` na seção 5.2; a 4.3 (os mutantes D10 a D13, D16, D18 e D21); a 5.4; a linha do passo 3 na seção 6; e, na seção 11, o item (m), condições C1 e C3 do CLO. No código: `src/foundation/sql/include/nl/foundation/sql/copia_catalogo.h` (`EntradaCatalogo`, `catalogoDaVersao`, `LugarAnterior`, as macros `NL_PREFIXO_DO_ANTERIOR` e `NL_PREFIXO_DO_ANTERIOR2`), `src/mid/include/nl/mid/persistencia/arquivo_copia.h` (o formato do nome da cópia, `copia-AAAAMMDDTHHMMSSZ-<16 hexadecimais minúsculos>.nlcopia`), `src/mid/persistencia/fonte_de_tempo.h` (molde de cabeçalho privado do Mid) e o bloco do `tst_prova_restauracao` em `tests/unit/mid/persistencia/CMakeLists.txt` (molde de registro por slot). O detalhe do passo 1, com o caminho da compilação à mão, está em `/var/tmp/builds/claude-1000/nl3-1d-passo1.md`. Manuais: `/home/petrus/IDrive/Documentos/projetos_claudebrain/Projects/plugin_bigtech/docs/house/`.

**Ressalva d do Narciso (passo 0, 30/11/2026), que este passo cumpre no tipo:** o prazo do anterior conta pelo instante do servidor (`UTC_TIMESTAMP()` gravado na troca e lido na abertura), nunca pelo relógio local; o relógio local vale só para o arquivo (R e o prazo da cópia). Os dois relógios têm tipos distintos (item 2.1): uma função que misturasse os dois não compila.

**Leis que disparam:**
- NF-02: só `src/mid/persistencia`; o Mid inclui a Foundation (para baixo); nenhum diretório novo.
- NF-03: nomes em português e `std::expected` com o código de erro.
- NF-04, NF-07, NF-09, NF-10, NF-18 (texto de erro fixo, sem nome, caminho, instante ou valor), NF-32 (um arquivo por assunto, com os nomes do item 1), NF-33.
- NF-28: o anterior e a cópia guardam o cofre removido até o prazo deles; este passo só calcula o prazo.
- NF-34 (c): nenhum SQL nasce aqui.
- L-35, L-36, L-45, L-53 (este passo não apaga nada; só decide).

## 1. Arquivos

**Pode tocar (e só estes):**
- `src/mid/persistencia/retencao.h` (novo, privado do Mid, como o `fonte_de_tempo.h`): os instantes, os prazos e a leitura do nome.
- `src/mid/persistencia/retencao.cpp` (novo): prazo do anterior e da cópia (assunto: prazo).
- `src/mid/persistencia/retencao_nome.cpp` (novo): leitura do nome do arquivo da cópia (assunto: nome; o `arquivo_copia.h` é do passo 7 e não muda aqui).
- `src/mid/persistencia/estado_migracao.h` (novo, privado do Mid): a marca lida, a entrada, o estado e o lugar.
- `src/mid/persistencia/estado_migracao.cpp` (novo): o estado do banco (assunto: estado).
- `src/mid/persistencia/lugar_da_troca.cpp` (novo): o lugar da próxima troca (assunto: lugar, P1).
- `src/mid/persistencia/CMakeLists.txt`: só as quatro linhas dos `.cpp` novos na lista do `nl_mid_persistencia`.
- `tests/unit/mid/persistencia/tst_retencao.cpp` e `tests/unit/mid/persistencia/tst_estado_migracao.cpp` (novos).
- `tests/unit/mid/persistencia/CMakeLists.txt`: só os dois blocos novos, no molde do `tst_prova_restauracao`: `target_include_directories(... PRIVATE ${CMAKE_SOURCE_DIR}/src/mid/persistencia)`, um teste no CTest por slot (`mid.persistencia.retencao.<slot>` e `mid.persistencia.estado.<slot>`), com `FAIL_REGULAR_EXPRESSION "FAIL!"`. Todos os 12 slots na lista do `foreach` (o portão `funcoes_no_ctest` confere).
- Na parte final (item 6), e só nela: `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt`.

**Não pode tocar:**
- `src/foundation/**`, inclusive o `src/foundation/sql/CMakeLists.txt` e o `copia_catalogo.h`: são do passo 2 ou do passo 1, que fechou. Não inclua o `copia_preservacao.h` do passo 2.
- `src/mid/persistencia/` fora dos seis arquivos novos e da linha do CMake: `banco_temporario.h` e `.cpp`, `operacoes_copia_*`, `adaptadores_copia.h`, `copia_seguranca.cpp` (passos 4 e 6, e âncoras do `mutante_copia.sh`), `arquivo_copia.cpp` e `src/mid/include/nl/mid/persistencia/arquivo_copia.h` (passo 7).
- `tests/unit/foundation/**`, `tests/integracao/**`, os outros testes do Mid.
- `tests/funcoes_esperadas_por_distro.txt` e `flatpak/piso_suite.txt` **antes** da parte final do item 6: até lá, são do passo 2.
- `tools/mutacao/mutante_copia.sh`, `tools/conteiner/**` (inclusive `piso_testes.txt`), `tools/ci/**`, `.github/workflows/ci.yml`.
- `TODO.md`, o plano, as ordens, `AUDITORIAS.md`, e a lista "Proibido tocar" do plano, seção 6.

Arquivo fora desta lista que precise mudar volta ao CTO antes de ser tocado.

## 2. Comportamento

Tudo é função pura. Quem lê a marca, as tabelas, o `UTC_TIMESTAMP()` do servidor, a pasta e o gancho dos cofres é o 6a, o 6c e o 7.

### 2.1 `retencao.h` (namespace `nl::mid::persistencia`)

```cpp
/// Instante lido do servidor (UTC_TIMESTAMP()), em segundos UTC. Só o prazo do anterior o usa (ressalva d do Narciso).
struct InstanteDoServidor {
    qint64 segundosUtc = 0;
    friend auto operator<=>(const InstanteDoServidor&, const InstanteDoServidor&) = default;
};

/// Instante do relógio local, em segundos UTC. Só o arquivo da cópia o usa (geração e R, no nome).
struct InstanteLocal {
    qint64 segundosUtc = 0;
    friend auto operator<=>(const InstanteLocal&, const InstanteLocal&) = default;
};

inline constexpr qint64 kGuardaDoAnteriorSegundos = qint64{48} * 3600;        // DA-3.1d.9
inline constexpr qint64 kGuardaDaCopiaSegundos = qint64{30} * 24 * 3600;      // DA-3.1d.9

enum class ResultadoPosTroca { SemResultado, Aprovada, Retido };              // DA-3.1d.18, P7

/// Valor que o gancho VersoesDosCofres entrega (DA-3.1d.10). Cofre removido pela NF-28 nunca conta como atrasado
/// (C1 do CLO): quem monta este valor já o deixa de fora.
enum class EstadoDosCofres { EmDia, Atrasado, Indisponivel };

/// Prazo e vencimento (C3 do CLO: o vencimento é a fonte do aviso). Sem vencimento: não há prazo que corra.
struct PrazoDoAnterior { bool sai = false; std::optional<InstanteDoServidor> vencimento; };
struct PrazoDaCopia { bool sai = false; std::optional<InstanteLocal> vencimento; };

[[nodiscard]] PrazoDoAnterior prazoDoAnterior(InstanteDoServidor troca, ResultadoPosTroca resultado,
                                              bool cifradaSaiNoAnterior, EstadoDosCofres cofres, InstanteDoServidor agora);

/// Nome da cópia lido: o instante da geração e, se houver, o R (saída do anterior).
struct NomeDaCopiaLido { InstanteLocal geracao; std::optional<InstanteLocal> saidaDoAnterior; };
[[nodiscard]] std::optional<NomeDaCopiaLido> lerNomeDaCopia(QByteArrayView nome);

[[nodiscard]] PrazoDaCopia prazoDaCopia(QByteArrayView nomeDoArquivo, std::span<const QByteArray> nomesCitados,
                                        InstanteLocal agora);
```

### 2.2 Regras do prazo (DA-3.1d.9, .10 e .18)

**Átomo único do vencimento,** numa linha, usado pelo anterior e pela cópia: decorrido é `agora - referencia` em `qint64` com sinal, e o prazo venceu só com decorrido maior ou igual ao prazo. Relógio atrás dá decorrido negativo, e nada sai. Esta linha é o alvo do D12 (diferença sem sinal), e a constante `kGuardaDoAnteriorSegundos` é o alvo do D10 (47 h): as duas ficam numa linha cada, sem repetição no arquivo.

**`prazoDoAnterior`, na ordem:**
1. `Retido` ou `SemResultado`: fica, sem vencimento. O retido nunca sai (P7); o sem resultado espera a conferência pós-troca da abertura (seção 2, ponto P7).
2. `Aprovada`: o vencimento é `troca` mais 48 h.
3. Se `cifradaSaiNoAnterior` e `cofres` não for `EmDia`: fica, sem vencimento (o anterior fica sem prazo, DA-3.1d.10). Esta consulta é uma linha só, alvo do D13. `Indisponivel` bloqueia como `Atrasado` (lado seguro: o gancho de hoje recusa, e nada marca coluna cifrada ainda).
4. Senão: sai se o átomo disser vencido, com o vencimento do passo 2.

**`lerNomeDaCopia`:** aceita só, e exatamente, `copia-` + `AAAAMMDDTHHMMSSZ` + `-` + 16 hexadecimais minúsculos + (opcional) `-R` + `AAAAMMDDTHHMMSSZ` + `.nlcopia`. Cada instante tem de ser data e hora válidas em UTC: leia com `QDateTime` no formato fixo e confira que, escrito de volta no mesmo formato, dá o mesmo texto. Qualquer outra coisa: vazio.

**`prazoDaCopia`, na ordem:**
1. Nome fora do padrão (`lerNomeDaCopia` vazio): fica, sem vencimento. Nunca sai (L-53 no código do produto).
2. Nome igual, byte a byte, a um dos `nomesCitados` (o nome da cópia gravado numa marca de anterior): fica, sem vencimento.
3. Com R: o vencimento é R mais 30 dias. Esta escolha da referência é uma linha só, alvo do D11 (contar da geração em vez de R).
4. Sem R: o vencimento é a geração mais 48 h mais 30 dias.
5. Sai se o átomo disser vencido.

### 2.3 `estado_migracao.h` (namespace `nl::mid::persistencia`)

```cpp
/// Linha da nl_ant_marca ou da nl_ant2_marca, como o Mid a lê; as colunas da troca são anuláveis (DA-3.1d.17).
struct MarcaDoAnterior {
    std::optional<QByteArray> dona;
    std::optional<int> versaoAnterior;          // k
    std::optional<int> versaoNova;              // N
    std::optional<InstanteDoServidor> troca;
    std::optional<QByteArray> nomeDaCopia;
    ResultadoPosTroca resultado = ResultadoPosTroca::SemResultado;
};

struct EntradaDoEstado {
    QByteArrayView bancoDaConexao;                                   // SELECT DATABASE() da conexão real
    int versaoDoReal = 0;                                            // da nl_migracao do real
    int versaoDoBinario = 0;                                         // N do binário
    std::span<const QByteArray> tabelasDoReal;                       // todas as tabelas do banco real
    std::optional<MarcaDoAnterior> marcaPrimeiro;                    // linha lida da nl_ant_marca; vazio se a tabela não tem linha
    std::optional<MarcaDoAnterior> marcaSegundo;                     // idem, nl_ant2_marca
    bool restoNoTrabalho = false;                                    // o banco de trabalho tem resto nosso (com a marca)
    std::span<const nl::foundation::sql::EntradaCatalogo> catalogo;  // catálogo de cópia por versão do binário
};

enum class SituacaoDoLugar { Livre, AConferir, Guardado, Retido, LimpezaInterrompida };

struct EstadoDoBanco {
    bool precisaMigrar = false;
    bool restoNoTrabalho = false;
    SituacaoDoLugar primeiro = SituacaoDoLugar::Livre;
    SituacaoDoLugar segundo = SituacaoDoLugar::Livre;
};

[[nodiscard]] std::expected<EstadoDoBanco, nl::base::Erro> estadoDoBanco(const EntradaDoEstado& entrada);

struct LugarOcupado { SituacaoDoLugar situacao = SituacaoDoLugar::Livre; std::optional<InstanteDoServidor> vencimento; };

/// Recusa com o instante, que não cabe no Erro (código, campo e mensagem fixa): a terceira migração espera até ele (P1).
struct LugaresOcupados { nl::base::Erro erro; std::optional<InstanteDoServidor> venceEm; };

[[nodiscard]] std::expected<nl::foundation::sql::LugarAnterior, LugaresOcupados> lugarDaProximaTroca(
    const LugarOcupado& primeiro, const LugarOcupado& segundo);
```

### 2.4 Regras do estado (DA-3.1d.11 e .16, seção 2 do plano)

Para cada lugar L, com o prefixo P (`NL_PREFIXO_DO_ANTERIOR` ou `NL_PREFIXO_DO_ANTERIOR2`) e a marca `P` + `marca`. "Tabelas de L" são as de `tabelasDoReal` que começam por P, menos a marca. (O `nl_ant2_` não começa por `nl_ant_`: os dois conjuntos são disjuntos.)

1. `versaoDoReal` maior que `versaoDoBinario`: `copia.schema_mais_novo`, sem olhar mais nada.
2. Para cada lugar, na ordem:
   - sem a tabela-marca no banco, nesta ordem: a marca lida sem a tabela, `migracao.estado_inconsistente`; com tabelas de L, `migracao.anterior_alheio`; sem, `Livre`.
   - com a tabela-marca: sem linha lida, ou com `dona`, k, N, `troca` ou `nomeDaCopia` vazios: `migracao.estado_inconsistente`.
   - `dona` diferente de `bancoDaConexao`: `migracao.anterior_alheio` (alvo do D16, numa linha só).
   - k menor que 1, k maior ou igual a N, ou `catalogoDaVersao(catalogo, k)` com erro: `migracao.estado_inconsistente`. Esta regra vem antes da comparação das tabelas de L.
   - o esperado é P + cada tabela de cat(k). Tabela de L fora do esperado: `migracao.anterior_alheio`. Tabelas de L iguais ao esperado: `AConferir`, `Guardado` ou `Retido`, pelo resultado. Subconjunto próprio do esperado (a limpeza morreu no meio, a marca sai por último): `LimpezaInterrompida` se o resultado for `Aprovada`; senão, `migracao.estado_inconsistente`.
3. **Versão do real contra as marcas** (alvo do D18, numa linha só): todo N de marca tem de ser menor ou igual a `versaoDoReal`. Senão, `migracao.estado_inconsistente`. Motivo: o real nunca volta para antes de uma troca feita (o "Voltar à cópia" é de fatia própria, P4). A igualdade não é exigida: um anterior retido ou preso pelo cofre sobrevive às trocas seguintes (DA-3.1d.10 e .18), e o real segue adiante dele.
4. Duas marcas: as `troca` são diferentes, e o k da mais recente é maior ou igual ao N da mais antiga. Senão, `migracao.estado_inconsistente`. O k maior cobre o lugar que foi limpo e reusado entre as duas.
5. `precisaMigrar` é `versaoDoReal` menor que `versaoDoBinario`; `restoNoTrabalho` passa como veio.

Nenhuma regra apaga nada: a recusa não carrega ação, e quem apaga (passos 4, 6c e 7) só age sobre um estado sem erro. Códigos e textos fixos: `migracao.estado_inconsistente` ("o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"), `migracao.anterior_alheio` ("há tabelas com o prefixo reservado do anterior que não são desta instalação; nada foi apagado"), `migracao.lugares_ocupados` ("os dois lugares do original anterior estão ocupados") e `copia.schema_mais_novo` (o texto de hoje, `copia_migracoes.cpp:33`).

### 2.5 Regras do lugar (P1, DA-3.1d.7)

1. Primeiro `Livre`: `Primeiro`, sempre o de prefixo menor.
2. Primeiro ocupado e segundo `Livre`: `Segundo` (alvo do D21, numa linha só).
3. Os dois ocupados: `migracao.lugares_ocupados`, com `venceEm` igual ao menor vencimento entre os dois que têm vencimento; sem nenhum, vazio (ressalva f do Narciso).

## 3. Testes

**Forma de cada linha (lições do passo 1):**
- A primeira asserção de toda linha é a `QCOMPARE` da decisão: `sai`, para o prazo; o código (`<ok>` ou o código inteiro), para o estado e o lugar. Depois, uma `QCOMPARE` por campo do resultado: o vencimento como texto (`<sem>` ou o número de segundos), cada situação de lugar e o lugar escolhido pelo nome. Nada de `QVERIFY` antes. A linha FAIL! que o 12b espera é "Compared values are not the same".
- O conteúdo devolvido é comparado inteiro e exato, nunca só "sem erro".
- Instantes esperados saem do `QDateTime` do teste a partir do mesmo texto do nome, nunca de conta à mão. Nomes de linha em ASCII, sem acento nem vírgula (L-45).

### 3.1 `tst_retencao.cpp` (8 slots)

Constantes do teste: T, um instante do servidor; G, a geração `20270115T080000Z`; R, `20270125T080000Z` (dez dias depois). Nome sem R: `copia-20270115T080000Z-0123456789abcdef.nlcopia`; com R: o mesmo com `-R20270125T080000Z` antes de `.nlcopia`. Onde não se diz outra coisa, o anterior está `Aprovada`, sem cifrada que sai, com cofres `EmDia`, e a cópia não está citada.

- `anteriorGuardado48hComRelogioInjetado` (D10, linha `quarenta_e_sete_59_59_fica`): `quarenta_e_sete_59_59_fica` (agora T mais 47:59:59: fica, vence T mais 48 h); `quarenta_e_oito_sai` (T mais 48 h: sai, mesmo vencimento); `um_ano_depois_sai`; `sem_conferencia_pos_troca_fica` (`SemResultado`, um ano depois: fica, sem vencimento).
- `copiaGuardada30DiasDepoisDoAnterior` (D11, linha `trinta_dias_da_geracao_ainda_fica`), com o nome com R: `trinta_dias_da_geracao_ainda_fica` (agora G mais 30 dias mais 1 s, antes de R mais 30 dias: fica, vence R mais 30 dias); `um_segundo_antes_fica` (R mais 30 dias menos 1 s); `no_prazo_sai` (R mais 30 dias).
- `anteriorRetidoNuncaSai`: `retido_um_ano_depois`; `retido_com_cofres_em_dia_e_cifrada`. Os dois ficam, sem vencimento.
- `copiaSemAnteriorGuardada48hMais30Dias`, com o nome sem R: `um_segundo_antes_fica` (vence G mais 48 h mais 30 dias); `no_prazo_sai`.
- `relogioAtrasadoNaoRemove` (D12, linha `anterior_um_segundo_antes_da_troca`): `anterior_um_segundo_antes_da_troca` (agora T menos 1 s: fica, vence T mais 48 h); `copia_com_r_um_segundo_antes_de_r` (fica, vence R mais 30 dias); `copia_sem_r_um_ano_antes_da_geracao` (fica, vence G mais 48 h mais 30 dias).
- `limpezaBloqueadaComCofreAtrasado` (D13, linha `cifrada_sai_cofre_atrasado`), agora T mais 49 h: `cifrada_sai_cofre_atrasado` (fica, sem vencimento); `cifrada_sai_gancho_indisponivel` (idem); `cifrada_sai_cofres_em_dia` (sai, vence T mais 48 h); `sem_cifrada_que_sai_cofre_atrasado` (sai, vence T mais 48 h).
- `copiaCitadaPelaMarcaNuncaSai`, agora G mais um ano: `citada_sem_r` e `citada_com_r` (ficam, sem vencimento); `mesmo_nome_sem_citacao_sai` (sai, vence G mais 48 h mais 30 dias).
- `nomeForaDoPadraoNuncaSai`, agora G mais dez anos, todos ficam, sem vencimento: `temporario_da_gravacao` (`.nl-copia-tmp-0123456789abcdef`), `sufixo_a_mais` (o nome certo mais `.bak`), `hex_maiusculo`, `hex_curto` (15 dígitos), `mes_treze`, `r_duplo`, `sem_extensao`, `outro_arquivo` (`notas.txt`), `com_barra` (`x/` antes do nome certo).

São 30 linhas.

### 3.2 `tst_estado_migracao.cpp` (4 slots)

**Catálogo de teste, coerente com as linhas (lição vi),** escrito no próprio teste, no molde do `catalogoDeTresVersoes()` do `tst_copia_catalogo`, com uma quarta versão: `tabela_a` de 1 a 4; `tabela_b` de 2 a 4; `tabela_c` de 1 a 2; `tabela_d` de 4 a 4. Cat(1) é a e c; cat(2) é a, b e c; cat(3) é a e b; cat(4) é a, b e d. Binário em N igual a 3, salvo na linha que diz outro. Banco da conexão `notalivre`. T1 e T2 instantes do servidor, T2 uma hora depois de T1. A marca "aprovada de 1 a 3" é: dona `notalivre`, k 1, N 3, troca T1, o nome sem R do item 3.1, `Aprovada`. Em cada linha, as tabelas do real são as da versão dele, mais as do anterior que a linha diz: o que a linha pede existe no cenário.

- `estadoPelaVersaoEPelaMarca` (D18, linha `real_atras_da_marca`), com o esperado completo (código, `precisaMigrar`, `restoNoTrabalho`, primeiro, segundo):
  - `normal_em_n`: real 3, sem anterior. `<ok>`, não, não, Livre, Livre.
  - `p1_real_em_k`: real 1. `<ok>`, sim, não, Livre, Livre.
  - `p2_a_p6_antes_resto_no_trabalho`: real 1, resto. `<ok>`, sim, sim, Livre, Livre. (P2 a P5 e o P6 antes do RENAME dão a mesma entrada à função; uma linha cobre os cinco.)
  - `p6_depois_e_p7_sem_resultado`: real 3, `nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca`, a marca de 1 a 3 com `SemResultado`. `<ok>`, não, não, AConferir, Livre.
  - `p7_aprovada`: idem, `Aprovada`. Guardado.
  - `p7_retido`: idem, `Retido`. Retido.
  - `p8_limpeza_interrompida`: sem `nl_ant_tabela_a`, `Aprovada`. LimpezaInterrompida.
  - `p8_so_a_marca`: só `nl_ant_marca`, `Aprovada`. LimpezaInterrompida.
  - `dois_lugares_guardados`: real 3; no primeiro lugar, a troca de 1 a 2 em T1 (`nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca`); no segundo, a de 2 a 3 em T2 (`nl_ant2_tabela_a`, `nl_ant2_tabela_b`, `nl_ant2_tabela_c`, `nl_ant2_marca`); as duas `Aprovada`. `<ok>`, não, não, Guardado, Guardado.
  - `retido_com_o_real_adiante`: real 3; no primeiro lugar, a troca de 1 a 2 em T1, `Retido` (`nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca`). `<ok>`, não, não, Retido, Livre.
  - `dois_lugares_com_intervalo`: binário e real em 4; no primeiro lugar, a troca de 1 a 2 em T1, `Retido`; no segundo, a de 3 a 4 em T2, `Aprovada` (`nl_ant2_tabela_a`, `nl_ant2_tabela_b`, `nl_ant2_marca`). `<ok>`, não, não, Retido, Guardado.
  - `real_atras_da_marca`: real 2 (tabela_a, tabela_b, tabela_c), com o anterior da marca de 1 a 3. `migracao.estado_inconsistente`.
  - `schema_mais_novo`: real 4. `copia.schema_mais_novo`.
- `anteriorAlheioRecusadoSemApagar` (D16, linha `marca_de_outro_banco`), todas `migracao.anterior_alheio`: `marca_de_outro_banco` (o `p7_aprovada` com dona `outro`); `tabela_fora_do_catalogo_da_versao` (o `p7_aprovada` mais `nl_ant_tabela_b`, que não está em cat(1)); `tabelas_sem_marca` (real 3 mais `nl_ant_tabela_a`, sem marca).
- `estadoInconsistenteRecusadoSemApagar`, todas `migracao.estado_inconsistente`: `marca_sem_avanco` (k 3 e N 3, com `nl_ant_tabela_a`, `nl_ant_tabela_b`, `nl_ant_marca`); `versao_da_marca_fora_do_catalogo` (k 0, com `nl_ant_tabela_a`, `nl_ant_tabela_c`, `nl_ant_marca`); `marca_sem_dados_da_troca` (dona vazia); `marca_sem_linha` (a tabela `nl_ant_marca` sem linha lida); `marca_lida_sem_tabela` (real 3 só com tabela_a e tabela_b, nenhuma tabela `nl_ant_`, e a linha da marca lida); `subconjunto_sem_aprovacao` (o `p8_limpeza_interrompida` com `SemResultado`); `duas_marcas_fora_de_cadeia` (o `dois_lugares_guardados` com a marca do segundo lugar de 1 a 3, com `nl_ant2_tabela_a`, `nl_ant2_tabela_c`, `nl_ant2_marca`).
- `segundoAnteriorNoSegundoLugar` (D21, linha `primeiro_ocupado`), com V1 igual a T1 mais 48 h e V2 igual a T2 mais 48 h; esperado (código, lugar, `venceEm`):
  - `os_dois_livres`: `<ok>`, primeiro.
  - `primeiro_ocupado` (Guardado com V1; Livre): `<ok>`, segundo.
  - `so_o_segundo_ocupado` (Livre; Guardado com V2): `<ok>`, primeiro.
  - `os_dois_ocupados_com_prazo` (V1; V2): `migracao.lugares_ocupados`, V1.
  - `mais_antigo_sem_prazo` (Guardado sem vencimento, pelo cofre; Guardado com V2): `migracao.lugares_ocupados`, V2.
  - `os_dois_sem_prazo` (Retido; Guardado sem vencimento): `migracao.lugares_ocupados`, `<sem>`.

São 29 linhas.

## 4. Estados R e G

- **R:** os dois cabeçalhos com os tipos e as assinaturas do item 2; os quatro `.cpp` com esboços: `prazoDoAnterior` e `prazoDaCopia` devolvem `sai` verdadeiro sem vencimento; `lerNomeDaCopia` devolve vazio; `estadoDoBanco` devolve `migracao.nao_implementado`; `lugarDaProximaTroca` devolve `LugaresOcupados` com `migracao.nao_implementado` e sem instante. As linhas do CMake; os dois testes completos. Parâmetros sem uso por `static_cast<void>`, nada sem uso (`-Werror`).
  - Os esboços foram escolhidos para que nenhuma linha nasça verde: as linhas que esperam "fica" caem no `sai`, e as que esperam "sai" caem no vencimento.
  - **Esperado no CI do R:** as 59 linhas vermelhas pela primeira `QCOMPARE` que diverge. Os portões de contagem também ficam vermelhos (os números só mudam na parte final do item 6). É o esperado e vai no relatório.
- **G:** o código, com as 59 linhas verdes.
- Se alguma linha nascer verde no R, liste-a: a prova de vermelho dela segue a P5 (item 10).

## 5. Ordem de commit

- O executor **não commita**. Deixa a worktree no G e as pastas `/var/tmp/builds/claude-1000/nl3-1d-passo3-R/` e `/var/tmp/builds/claude-1000/nl3-1d-passo3-G/`, com a árvore espelhada só dos arquivos do item 1.
- O main commita e empurra nesta ordem: **R2, G2, R3, G3** (o run de cada G tem de ficar verde, e um R3 já commitado deixaria vermelho o run do G2). Se este passo terminar antes do 2, as pastas esperam.

## 6. Pisos (5.4): parte final, só depois do G2 commitado

Os dois arquivos de contagem são do passo 2 nesta rodada. Este executor:
1. no fim do G, calcula a conta dele e a escreve no detalhe (`/var/tmp/builds/claude-1000/nl3-1d-passo3.md`), sem tocar os arquivos. Pela regra do cabeçalho de `tests/funcoes_esperadas_por_distro.txt`, cada entrada de CTest que roda um slot soma as linhas dele (ou 1) mais 2. Estimativa: `tst_retencao` 46 (8 entradas, 30 linhas mais 16) e `tst_estado_migracao` 37 (4 entradas, 29 linhas mais 8), soma 83 nas quatro distros e no Flatpak (nenhuma guarda `NL_FLATPAK_BUILD`); `flatpak/piso_suite.txt` mais 12. Conte por script (Python, `texto.count` ou parse dos `_data`), não à mão;
2. devolve o relatório e para. O main o retoma (ou despacha outra instância com este item) **depois de commitar o G2**;
3. na retomada, soma a conta aos valores que o G2 deixou nos dois arquivos, escreve o parágrafo no molde do passo 1 ("ESTIMADO; o próximo run mede") e copia os dois arquivos para a pasta do G3.

Não há espera em laço: a vez deste item é a mensagem do main. Se o run divergir, o main manda corrigir pelo medido no commit seguinte.

## 7. Compilação e execução (trabalho pesado)

- Toda compilação e toda execução de teste no host rodam dentro de `~/.claude/bin/pesado --teto 30 -- <comando>`, esperando na trava (NF-07, L-11). Nunca fora dela, nem para um binário de 3 ms. Os dois executores dividem a trava: um por vez.
- O configure do CMake não conclui no host (Connector/C ausente, NF-05: não instale nada). Use o caminho do passo 1: `g++ -std=c++23 -c` com `-O2` e de novo com `-O3`, `-Wall -Wextra -Wpedantic -Werror`, um arquivo por vez; o `-Wno-sfinae-incomplete` só para o aviso dos cabeçalhos do Qt do host, com a linha do aviso no relatório.
- Compile os quatro `.cpp` novos e os dois testes, em `-O2` e `-O3`.
- Linke e rode os dois testes no host (sem janela, NF-04), com o moc, numa pasta própria `/var/tmp/builds/claude-1000/nl3-1d-passo3-build/`, uma vez no R e uma vez no G. Grave as saídas em `/var/tmp/builds/claude-1000/nl3-1d-passo3-R.log` e `-G.log`.
- **Não roda:** build completo, CTest, contêiner, mutante. O CI é o portão.

## 8. Pronto

- As duas pastas, R e G, e os dois logs do item 7.
- A conta do item 6 no detalhe, com o script que contou; os dois arquivos de contagem na pasta do G3 depois da retomada.
- Depois dos pushes do main: o vermelho do R3 e o verde do G3 conferidos slot a slot no log do CI.

## 9. O que não é deste passo

- A leitura do `UTC_TIMESTAMP()`, da marca e das tabelas: 6a e 6c.
- A gravação das colunas da marca (dona, k, N, instante, nome da cópia, resultado): passo 4 (DDL) e 6c (valor).
- A interface `VersoesDosCofres` e o contrato dela com o texto da C1 do CLO: nasce com o passo que primeiro consulta o gancho (o 7, retenção na abertura). Aqui, só o `EstadoDosCofres`, com o comentário da C1.
- A listagem da pasta, a renomeação com R e a remoção: passo 7.

## 10. Proibições

- Sem tocar arquivo fora do item 1, e sem `git stash`, `checkout`, `restore`, `clean`, `reset`, `add` ou `commit`: a worktree é compartilhada com o executor do passo 2.
- Sem incluir o `copia_preservacao.h`.
- Sem usar o relógio local no prazo do anterior, nem o do servidor no prazo da cópia (ressalva d): os tipos do item 2.1 não se convertem um no outro, e nenhum construtor de conversão entre eles é criado.
- Sem ler relógio, arquivo ou banco dentro das funções: os instantes chegam como valores.
- Sem deduzir o anterior só pelo prefixo: o esperado vem do catálogo da versão k da marca.
- Sem nome de tabela do teste no código de produção.
- Sem rodar mutante. Sabotagem só nos termos da P5 (resposta do líder de 29/11/2026, "Branch descartável, já autorizada (Recomendado)"): numa branch descartável, nunca mergeada, uma por slot que nascer verde sem mutante que o mate, listada no relatório antes do push do main.
- Sem travessão nem meia-risca em código, comentário ou mensagem.
- Desvio sempre declarado, com o motivo; nunca "nenhum desvio" quando houve.

## 11. Decisões do CTO nesta ordem (L-15, para ratificação)

1. **Dois tipos de instante** (`InstanteDoServidor` e `InstanteLocal`). Motivo: a ressalva d do Narciso vira erro de compilação em vez de regra de revisão.
2. **`lugares_ocupados` informa o menor vencimento entre os dois lugares**, e não o do lugar mais antigo, como a DA-3.1d.7 escrevia. Motivo: o que o app tem de dizer é "até quando" a próxima migração espera (texto da opção que o líder escolheu na P1); se o mais antigo estiver preso pelo cofre e o mais novo tiver prazo, o lugar livre chega pelo mais novo. Com os dois sem prazo, não há instante, como a ressalva f pede. A troca é de texto meu, da DA-3.1d.7, e não muda a resposta da P1.
3. **D11 passa a ser descrito como "contar da geração, no nome, em vez de R".** A tabela 4.3 diz "conta da troca". A função da cópia só vê instantes locais, e o instante local da troca, no nome, é a geração. O nome do mutante e o slot que o mata não mudam (P2).
4. **Regras da versão do real e da cadeia** (item 2.4, regras 3 e 4): todo N de marca menor ou igual à versão do real, e o k da troca mais recente maior ou igual ao N da mais antiga. Motivo: é o mais forte que não recusa o caso que a P1 e a P7 existem para guardar (o anterior retido ou preso pelo cofre que sobrevive às trocas seguintes), e ainda dá ao D18 a linha que o mata. O "Voltar à cópia", que poderia pôr o real atrás de uma marca, é de fatia própria (P4) e reabre a regra lá.
5. **`Indisponivel` bloqueia como `Atrasado`.** Motivo: lado seguro, porque o gancho de hoje recusa sempre, e nenhum catálogo marca coluna cifrada ainda.
6. **Códigos novos** `migracao.estado_inconsistente` (já na DA-3.1d.11), `migracao.anterior_alheio` e `migracao.lugares_ocupados` (já na DA-3.1d.7). Motivo do segundo: o aviso ao usuário de "tabela alheia com o prefixo reservado" é diferente do de "estado quebrado".

Nenhuma delas reabre uma decisão do líder (P1 a P8).

## 12. O que devolve

Relatório em até 6 linhas: as duas pastas, os dois logs, os slots e as linhas, a conta da parte final (ainda não aplicada) e os desvios. O detalhe vai em `/var/tmp/builds/claude-1000/nl3-1d-passo3.md`, com uma seção de desvios. Na retomada do item 6, um relatório de até 3 linhas: os valores lidos do G2, os novos e a pasta do G3.
