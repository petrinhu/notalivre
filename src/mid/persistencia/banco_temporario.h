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
    ApagarECriar,       // com a tabela-marca e só tabelas da cópia: apagar e criar de novo
    Recusar,            // qualquer outro caso: não apagar nada
};

/// Nome igual ao reservado, sem diferenciar maiúsculas de minúsculas (DA-3.1c.21).
[[nodiscard]] bool ehNomeReservado(QByteArrayView nome);

/// Regra única do resto (DA-3.1c.18). `tabelasDaCopia` são os nomes do catálogo deste binário, com a nl_migracao.
[[nodiscard]] DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido,
                                          const std::vector<QByteArray>& tabelasDaCopia);

/// DDL do temporário, todos literais (D4, NF-34 (c)).
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario();
// Esboço do R (passo 4a): devolve o literal do primeiro para os dois nomes; o literal do segundo entra no G.
[[nodiscard]] const nl::foundation::sql::Ddl& ddlCriarTemporario(BancoReservado banco);
// Esboço do R (passo 4a): o DROP TABLE da marca ainda não existe.
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarMarca(BancoReservado banco);
[[nodiscard]] const nl::foundation::sql::Ddl& ddlApagarTemporario();
[[nodiscard]] const nl::foundation::sql::Ddl& ddlTabelaDaMarca();
[[nodiscard]] const nl::foundation::sql::Consulta& consultaGravarMarca();

/// Prepara o banco reservado: a única função que decide o resto e emite o CREATE, com as mesmas constantes da
/// conferência do caso vazio (DA-3.1c.18). Devolve true quando o banco foi criado agora (já é nosso) e false quando
/// reaproveitou o vazio (ainda não é nosso até a marca passar, DA-3.1c.44). Erro: copia.banco_temporario_ocupado para
/// resto alheio; copia.descarte_incompleto quando o resto a apagar não some.
[[nodiscard]] Resultado<bool> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                                 const std::vector<QByteArray>& tabelasDaCopia);

/// DROP do reservado e conferência no SCHEMATA de que ele sumiu. Qualquer falha: copia.descarte_incompleto.
[[nodiscard]] Resultado<void> apagarTemporarioConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_BANCO_TEMPORARIO_H
