// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Banco temporário da restauração (NL-3.1c, passo 4): decisão pura sobre o resto (DA-3.1c.18) e os literais de DDL. O
// CREATE e a conferência do caso vazio usam as mesmas macros do cabeçalho, juntadas por concatenação de literais.

#include "nl/mid/persistencia/banco_temporario.h"

#include "nl/mid/persistencia/copia_seguranca.h"

#include <algorithm>

namespace nl::mid::persistencia {
namespace {

using nl::foundation::sql::Consulta;
using nl::foundation::sql::Ddl;

// A tabela da nl_migracao é a única da cópia que não é só do catálogo: o migrador a cria antes de qualquer tabela da cópia.
constexpr QByteArrayView kNomeDaMigracao = "nl_migracao";

bool ehTabelaDaCopia(const QByteArray& nome, const std::vector<QByteArray>& tabelasDaCopia)
{
    return std::any_of(tabelasDaCopia.begin(), tabelasDaCopia.end(),
                       [&nome](const QByteArray& tabela) { return QByteArrayView(tabela) == QByteArrayView(nome); });
}

bool temTabelaDaMarca(const TemporarioLido& lido)
{
    return std::any_of(lido.tabelas.begin(), lido.tabelas.end(), [](const nl::foundation::sql::TabelaBanco& tabela) {
        return QByteArrayView(tabela.nome) == kTabelaDaMarca;
    });
}

// Só tabelas da cópia deste binário ou a nl_migracao, além da marca: o resto que a restauração pode apagar.
bool soTabelasDaCopiaMaisAMarca(const TemporarioLido& lido, const std::vector<QByteArray>& tabelasDaCopia)
{
    return std::all_of(lido.tabelas.begin(), lido.tabelas.end(), [&tabelasDaCopia](const nl::foundation::sql::TabelaBanco& tabela) {
        if (QByteArrayView(tabela.nome) == kTabelaDaMarca) {
            return true;
        }
        return QByteArrayView(tabela.nome) == kNomeDaMigracao || ehTabelaDaCopia(tabela.nome, tabelasDaCopia);
    });
}


nl::base::Erro erroBancoOcupado()
{
    return nl::base::Erro{"copia.banco_temporario_ocupado", std::nullopt,
                          "o banco reservado da restauração existe e não é resto deste app"};
}

nl::base::Erro erroDescarteIncompleto()
{
    return nl::base::Erro{"copia.banco_temporario_ocupado", std::nullopt,
                          "o banco reservado da restauração continua existindo depois do descarte"};
}

} // namespace

static_assert(kTamanhoDaMarca == 16, "a tabela-marca tem BINARY(16): o literal do DDL e este valor andam juntos");

bool ehNomeReservado(QByteArrayView nome)
{
    const QByteArray minusculo = QByteArray(nome).toLower();
    return QByteArrayView(minusculo) == kNomeDoTemporario;
}

DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido, const std::vector<QByteArray>& tabelasDaCopia)
{
    if (!lido) {
        return DecisaoDoResto::CriarNovo;
    }
    if (lido->tabelas.empty()) {
        const bool opcoesDaCriacao = QByteArrayView(lido->charset) == kCharsetDoTemporario
                                  && QByteArrayView(lido->collation) == kCollationDoTemporario;
        return opcoesDaCriacao ? DecisaoDoResto::ReaproveitarVazio : DecisaoDoResto::Recusar;
    }
    if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {
        return DecisaoDoResto::Recusar;
    }
    return DecisaoDoResto::ApagarECriar;
}

const Ddl& ddlCriarTemporario()
{
    static const Ddl ddl = Ddl::de("CREATE DATABASE " NL_NOME_DO_TEMPORARIO " CHARACTER SET " NL_CHARSET_DO_TEMPORARIO
                                   " COLLATE " NL_COLLATION_DO_TEMPORARIO);
    return ddl;
}

const Ddl& ddlApagarTemporario()
{
    static const Ddl ddl = Ddl::de("DROP DATABASE " NL_NOME_DO_TEMPORARIO);
    return ddl;
}

const Ddl& ddlTabelaDaMarca()
{
    static const Ddl ddl = Ddl::de("CREATE TABLE " NL_TABELA_DA_MARCA
                                   " (id INT NOT NULL PRIMARY KEY, valor BINARY(16) NOT NULL) ENGINE=InnoDB");
    return ddl;
}

const Consulta& consultaGravarMarca()
{
    static const Consulta consulta = Consulta::de("INSERT INTO " NL_TABELA_DA_MARCA " (id, valor) VALUES (1, ?)");
    return consulta;
}

std::expected<void, nl::base::Erro> apagarTemporarioConferido(OperacoesCopia& operacoes)
{
    if (auto apagado = operacoes.executarDdl(ddlApagarTemporario()); !apagado) {
        return std::unexpected(apagado.error());
    }
    auto lido = operacoes.lerTemporario();
    if (!lido) {
        return std::unexpected(lido.error());
    }
    if (lido->has_value()) {
        return std::unexpected(erroDescarteIncompleto());
    }
    return {};
}

std::expected<void, nl::base::Erro> prepararTemporario(OperacoesCopia& operacoes,
                                                       const std::vector<QByteArray>& tabelasDaCopia)
{
    auto lido = operacoes.lerTemporario();
    if (!lido) {
        return std::unexpected(lido.error());
    }
    switch (decidirResto(*lido, tabelasDaCopia)) {
    case DecisaoDoResto::Recusar:
        return std::unexpected(erroBancoOcupado());
    case DecisaoDoResto::ReaproveitarVazio:
        return {};
    case DecisaoDoResto::CriarNovo:
        return operacoes.executarDdl(ddlCriarTemporario());
    case DecisaoDoResto::ApagarECriar:
        if (auto apagado = apagarTemporarioConferido(operacoes); !apagado) {
            return std::unexpected(apagado.error());
        }
        return operacoes.executarDdl(ddlCriarTemporario());
    }
    return std::unexpected(erroBancoOcupado());
}

} // namespace nl::mid::persistencia
