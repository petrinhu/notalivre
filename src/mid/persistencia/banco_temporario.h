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
/// Atalho do primeiro nome: as faixas de teste que comparam o CREATE usam este.
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario();
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarMarca(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlTabelaDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarMarca();

/// Literais de descarte do catálogo: cada tabela tem o DROP TABLE do próprio nome, no banco de cada nome reservado.
/// Erro: copia.catalogo_invalido, antes de qualquer DDL.
[[nodiscard]] Resultado<void> conferirLiteraisDoDescarte(std::span<const EntradaDeCopia> tabelas);

/// DROP de cada tabela presente no resto, na ordem do catálogo, e a marca por último. Erro: copia.descarte_incompleto
/// quando uma tabela do resto não tem entrada no catálogo; nada sai antes da decisão.
[[nodiscard]] Resultado<std::vector<nl::foundation::sql::Ddl>> dropsDoResto(const TemporarioLido& lido,
                                                                           const AlvoDoDescarte& alvo);

/// Prepara o banco reservado: confere os literais, decide o resto e emite o CREATE quando for o caso. Devolve true quando
/// o banco foi criado agora (já é nosso) e false quando reaproveitou o vazio ou esvaziou as tabelas do resto (ainda não é
/// nosso até a marca passar, DA-3.1c.44). Erro: copia.banco_temporario_ocupado para resto alheio;
/// copia.descarte_incompleto quando o resto a apagar não some.
[[nodiscard]] Resultado<bool> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                 const std::vector<QByteArray>& tabelasDaCopia, const AlvoDoDescarte& alvo);

/// DROP de cada tabela do resto pelo literal do alvo, com a marca por último, e conferência de que o banco ficou vazio.
/// Qualquer falha: copia.descarte_incompleto.
[[nodiscard]] Resultado<void> apagarTabelasConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                     const AlvoDoDescarte& alvo);

/// Código que a Foundation dará ao ER_SCHEMA_DIR_EXISTS (MySQL, erro 3678) a partir do passo 8c (decisão 6).
inline constexpr std::string_view kCodigoDoDiretorioPreso = "sql.diretorio_do_banco_existe";

/// Salto ao segundo nome (P6). Esboço do passo 4b: ainda não decide; devolve copia.nao_implementado.
[[nodiscard]] std::expected<BancoReservado, nl::base::Erro> nomeDoBancoDeTrabalho(BancoReservado tentado,
                                                                                  const nl::base::Erro& erroDoCreate);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
