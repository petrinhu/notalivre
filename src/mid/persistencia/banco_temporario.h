// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Banco temporário da restauração (NL-3.1c, passo 4, plano 2.1 e DA-3.1c.18, .43 e .44): privado do Mid. Nome reservado,
// literais de DDL, a tabela-marca, a decisão pura sobre o resto e a função única que prepara o banco. Nenhum SQL aqui
// roda fora dos objetos de operação que a restauração recebe.

#ifndef NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
#define NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H

#include <nl/mid/persistencia/copia_seguranca.h>

#include <QByteArray>
#include <QByteArrayView>

#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// Literais de SQL: o CREATE, o DROP, o DDL da marca e a conferência usam estas macros, juntadas por concatenação de
// literais na compilação (DA-3.1c.18). Constante `constexpr` não se junta a um literal, por isso macro.
#define NL_NOME_DO_TEMPORARIO "notalivre_restauro"
#define NL_NOME_DO_TEMPORARIO2 "notalivre_restauro2"
#define NL_CHARSET_DO_TEMPORARIO "utf8mb4"
#define NL_COLLATION_DO_TEMPORARIO "utf8mb4_bin"
#define NL_TABELA_DA_MARCA "nl_restauro_marca"
// Tamanho do valor da marca (DA-3.1c.25): o mesmo número vai ao BINARY do DDL e ao static_assert (DA-3.1c.44).
#define NL_TAMANHO_DA_MARCA 16
#define NL_TEXTO_AUX(valor) #valor
#define NL_TEXTO(valor) NL_TEXTO_AUX(valor)

namespace nl::mid::persistencia {

inline constexpr QByteArrayView kNomeDoTemporario = NL_NOME_DO_TEMPORARIO;
inline constexpr QByteArrayView kNomeDoTemporario2 = NL_NOME_DO_TEMPORARIO2;
inline constexpr QByteArrayView kCharsetDoTemporario = NL_CHARSET_DO_TEMPORARIO;
inline constexpr QByteArrayView kCollationDoTemporario = NL_COLLATION_DO_TEMPORARIO;
inline constexpr QByteArrayView kTabelaDaMarca = NL_TABELA_DA_MARCA;
inline constexpr int kTamanhoDaMarca = NL_TAMANHO_DA_MARCA;

enum class DecisaoDoResto : unsigned char {
    CriarNovo,          // não existe: criar
    ReaproveitarVazio,  // existe, sem tabela, com as opções da criação: usar sem DROP nem CREATE
    ApagarTabelas,      // com as opções da criação, a tabela-marca e só tabelas da cópia: DROP de cada uma, marca por último
    Recusar,            // qualquer outro caso: não apagar nada
};

/// Alvo do descarte: o banco reservado e as entradas do catálogo, com o DROP literal de cada tabela (DA-3.1d.8).
/// Pré-condição (emenda e do main, 01/12/2026): `tabelas` é um span sobre o catálogo da restauração, que tem de viver
/// até o fim do escopo comBancoDeTrabalho. O alvo só é usado dentro desse escopo; levá-lo para fora é erro.
struct AlvoDoDescarte {
    BancoReservado banco = BancoReservado::Primeiro;
    std::span<const EntradaDeCopia> tabelas;
};

/// Nome do banco reservado escolhido (P6). Os literais de SQL ficam nas macros, não aqui.
[[nodiscard]] QByteArrayView nomeDoBanco(BancoReservado banco);

/// Nome igual a um dos dois reservados, sem diferenciar maiúsculas de minúsculas (DA-3.1c.21, P6).
[[nodiscard]] bool ehNomeReservado(QByteArrayView nome);

/// Regra única do resto (DA-3.1c.18, DA-3.1d.8). `tabelasDaCopia` são os nomes do catálogo deste binário, com a nl_migracao.
[[nodiscard]] DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido,
                                          const std::vector<QByteArray>& tabelasDaCopia);

/// DDL do temporário, todos literais (D4, NF-34 (c)).
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarMarca(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlTabelaDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarMarca();
/// Leitura do valor da marca e gravação dos dados da troca (NL-3.1d, 6c2). O instante é o UTC_TIMESTAMP() do servidor, dentro
/// do comando (ressalva 13 do CISO; emenda (f) do G4a): nenhum NOW() e nenhum relógio do app.
[[nodiscard]] const nl::foundation::sql::Consulta& consultaLerValorDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarDadosDaTroca();

/// Literais de descarte do catálogo: cada tabela tem o DROP TABLE do próprio nome, no banco de cada nome reservado.
/// Erro: copia.catalogo_invalido, antes de qualquer DDL.
[[nodiscard]] Resultado<void> conferirLiteraisDoDescarte(std::span<const EntradaDeCopia> tabelas);

/// DROP de cada tabela presente no resto, na ordem do catálogo, e a marca por último. Erro: copia.descarte_incompleto
/// quando uma tabela do resto não tem entrada no catálogo; nada sai antes da decisão.
[[nodiscard]] Resultado<std::vector<nl::foundation::sql::Ddl>> dropsDoResto(const TemporarioLido& lido,
                                                                           const AlvoDoDescarte& alvo);

/// Banco escolhido e se foi criado agora.
struct TrabalhoPreparado {
    BancoReservado banco = BancoReservado::Primeiro;
    bool criado = false;
};

/// Prepara o banco reservado: confere os literais, decide o resto e cria o banco quando for o caso. Começa no primeiro
/// nome e salta ao segundo só com o diretório preso (P6); nunca há terceiro. `criado` true: o banco é nosso agora.
/// `criado` false: reaproveitado ou esvaziado, nosso só depois da marca (DA-3.1c.44). Erro: copia.banco_temporario_ocupado
/// para resto alheio; copia.descarte_incompleto quando o resto a apagar não some; copia.banco_de_trabalho_preso.
[[nodiscard]] Resultado<TrabalhoPreparado> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                              const std::vector<QByteArray>& tabelasDaCopia,
                                                              std::span<const EntradaDeCopia> tabelas);

/// DROP de cada tabela do resto pelo literal do alvo, com a marca por último, e conferência de que o banco ficou vazio.
/// Qualquer falha: copia.descarte_incompleto.
[[nodiscard]] Resultado<void> apagarTabelasConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                     const AlvoDoDescarte& alvo);

/// Recolha do segundo nome, quando a restauração escolheu o primeiro (NL-I.437, T4): lê o segundo e decide o resto pela mesma
/// regra. Só ApagarTabelas apaga (pelo caminho do descarte, com a marca por último); CriarNovo, ReaproveitarVazio e Recusar
/// não fazem DDL. Erro da leitura ou da recolha sai como veio: copia.descarte_incompleto na recolha.
[[nodiscard]] Resultado<void> recolherOutroNome(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                const std::vector<QByteArray>& tabelasDaCopia,
                                                std::span<const EntradaDeCopia> tabelas);

/// Erro da abertura do banco reservado fora dele: copia.sessao_fora_do_temporario (NL-3.1d, 6b2, movido de copia_seguranca.cpp).
nl::base::Erro erroSessaoFora();

/// Marca do temporário que não confere com a memória: migracao.marca_divergente. Único texto do código, para a pré-troca e
/// para o adaptador real da troca (NL-3.1d, 6c2).
nl::base::Erro erroMarcaDivergente();

/// Abre a sessão de leitura presa ao reservado e confere o nome dela; fora dele dá copia.sessao_fora_do_temporario. É a única
/// abertura de leitura conferida da migração: preservação e C1 (NL-3.1d, 6b2, decisão 7).
[[nodiscard]] Resultado<std::unique_ptr<SessaoDeLeitura>> abrirLeituraDoReservado(BancoDeTrabalho& banco,
                                                                                  ConsultaDoTemporario& consulta);

/// Código que a Foundation dará ao ER_SCHEMA_DIR_EXISTS (MySQL, erro 3678) a partir do passo 8c (decisão 6).
inline constexpr std::string_view kCodigoDoDiretorioPreso = "sql.diretorio_do_banco_existe";

/// Depois de um CREATE que falhou no banco `tentado`: devolve o segundo nome só se o erro for o do diretório preso e o
/// tentado for o primeiro. Com o segundo também preso: copia.banco_de_trabalho_preso. Qualquer outro erro sai como veio.
[[nodiscard]] std::expected<BancoReservado, nl::base::Erro> nomeDoBancoDeTrabalho(BancoReservado tentado,
                                                                                  const nl::base::Erro& erroDoCreate);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
