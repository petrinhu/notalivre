// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Banco temporário da restauração (NL-3.1c, passo 4, plano 2.1): nome reservado, literais de DDL, a tabela-marca e a
// decisão pura sobre o que existe antes de criar (DA-3.1c.18). Nenhum SQL aqui roda; quem executa é o adaptador do
// passo 5, com os Ddl e as Consulta daqui.

#ifndef NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
#define NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"

#include <QByteArray>
#include <QByteArrayView>

#include <expected>
#include <optional>
#include <vector>

// Literais de SQL: o CREATE e a conferência do caso vazio usam estas mesmas macros, juntadas por concatenação de
// literais na compilação (DA-3.1c.18). Constante `constexpr char[]` não se junta a um literal, por isso macro.
#define NL_NOME_DO_TEMPORARIO "notalivre_restauro"
#define NL_CHARSET_DO_TEMPORARIO "utf8mb4"
#define NL_COLLATION_DO_TEMPORARIO "utf8mb4_bin"
#define NL_TABELA_DA_MARCA "nl_restauro_marca"

namespace nl::mid::persistencia {

class OperacoesCopia;

inline constexpr QByteArrayView kNomeDoTemporario = NL_NOME_DO_TEMPORARIO;
inline constexpr QByteArrayView kCharsetDoTemporario = NL_CHARSET_DO_TEMPORARIO;
inline constexpr QByteArrayView kCollationDoTemporario = NL_COLLATION_DO_TEMPORARIO;
inline constexpr QByteArrayView kTabelaDaMarca = NL_TABELA_DA_MARCA;

/// Tamanho do valor aleatório da tabela-marca (DA-3.1c.25).
inline constexpr int kTamanhoDaMarca = 16;

/// Estado do banco reservado como o servidor o devolve: opções do SCHEMATA e as tabelas do information_schema.
struct TemporarioLido {
    QByteArray charset;
    QByteArray collation;
    std::vector<nl::foundation::sql::TabelaBanco> tabelas;
};

enum class DecisaoDoResto : unsigned char {
    CriarNovo,           // não existe: criar
    ReaproveitarVazio,   // existe, sem tabela, com as opções da criação: usar sem DROP nem CREATE
    ApagarECriar,        // com a tabela-marca e só tabelas da cópia: apagar e criar de novo
    Recusar,             // qualquer outro caso: não apagar nada
};

/// Nome igual ao reservado, sem diferenciar maiúsculas de minúsculas (DA-3.1c.21).
[[nodiscard]] bool ehNomeReservado(QByteArrayView nome);

/// Regra única do resto (DA-3.1c.18). `tabelasDaCopia` são os nomes do catálogo deste binário, com a nl_migracao.
[[nodiscard]] DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido,
                                          const std::vector<QByteArray>& tabelasDaCopia);

/// DDL e DML do temporário, todos literais (D4, NF-34 (c)).
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario();
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarTemporario();
[[nodiscard]] const nl::foundation::sql::Ddl& ddlTabelaDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarMarca();

/// Prepara o banco reservado (plano 2.1, e). Esta função é a única que decide o resto e emite o CREATE: a conferência do
/// caso vazio (charset e collation) e o CREATE usam as mesmas constantes na mesma unidade (DA-3.1c.18). Erro, sem nada
/// criado por esta chamada: copia.banco_temporario_ocupado, ou o da operação. Sucesso: o banco é nosso.
[[nodiscard]] std::expected<void, nl::base::Erro> prepararTemporario(OperacoesCopia& operacoes,
                                                                     const std::vector<QByteArray>& tabelasDaCopia);

/// DROP DATABASE do reservado, seguido da conferência no SCHEMATA de que ele sumiu. Só para o banco que é nosso.
[[nodiscard]] std::expected<void, nl::base::Erro> apagarTemporarioConferido(OperacoesCopia& operacoes);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
