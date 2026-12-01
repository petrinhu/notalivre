// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Banco temporário da restauração (NL-3.1c, passo 4): decisão pura sobre o resto (DA-3.1c.18), a função única que cria
// o banco e os literais de DDL. O CREATE e a conferência do caso vazio usam as mesmas macros do cabeçalho.

#include "banco_temporario.h"

#include <algorithm>

namespace nl::mid::persistencia {
namespace {

using nl::foundation::sql::Consulta;
using nl::foundation::sql::Ddl;

// A nl_migracao é a única tabela da cópia que o migrador cria antes das demais (DA-3.1c.18, regra do resto).
constexpr QByteArrayView kNomeDaMigracao = "nl_migracao";

nl::base::Erro erroBancoOcupado()
{
    return nl::base::Erro{"copia.banco_temporario_ocupado", std::nullopt,
                          "o banco reservado da restauração existe e não é resto deste app"};
}

nl::base::Erro erroDescarteIncompleto()
{
    return nl::base::Erro{"copia.descarte_incompleto", std::nullopt,
                          "o banco reservado da restauração não foi apagado; a próxima restauração o recolhe"};
}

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
    return std::all_of(lido.tabelas.begin(), lido.tabelas.end(),
                       [&tabelasDaCopia](const nl::foundation::sql::TabelaBanco& tabela) {
                           if (QByteArrayView(tabela.nome) == kTabelaDaMarca) {
                               return true;
                           }
                           return QByteArrayView(tabela.nome) == kNomeDaMigracao
                               || ehTabelaDaCopia(tabela.nome, tabelasDaCopia);
                       });
}

} // namespace

static_assert(kTamanhoDaMarca == 16, "a tabela-marca tem BINARY(16): o DDL e o valor andam com este número");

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
    static const Ddl ddl = Ddl::de("CREATE TABLE " NL_TABELA_DA_MARCA " (id INT NOT NULL PRIMARY KEY, valor BINARY("
                                   NL_TEXTO(NL_TAMANHO_DA_MARCA) ") NOT NULL) ENGINE=InnoDB");
    return ddl;
}

const Consulta& consultaGravarMarca()
{
    static const Consulta consulta = Consulta::de("INSERT INTO " NL_TABELA_DA_MARCA " (id, valor) VALUES (1, ?)");
    return consulta;
}

Resultado<bool> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                   const std::vector<QByteArray>& tabelasDaCopia)
{
    auto lido = consulta.lerTemporario();
    if (!lido) {
        return std::unexpected(lido.error());
    }
    switch (decidirResto(*lido, tabelasDaCopia)) {
    case DecisaoDoResto::Recusar:
        return std::unexpected(erroBancoOcupado());
    case DecisaoDoResto::ReaproveitarVazio:
        return false;
    case DecisaoDoResto::CriarNovo:
        if (auto criado = ddl.executarDdl(ddlCriarTemporario()); !criado) {
            return std::unexpected(criado.error());
        }
        return true;
    case DecisaoDoResto::ApagarECriar:
        if (auto apagado = apagarTemporarioConferido(consulta, ddl); !apagado) {
            return std::unexpected(apagado.error());
        }
        if (auto criado = ddl.executarDdl(ddlCriarTemporario()); !criado) {
            return std::unexpected(criado.error());
        }
        return true;
    }
    return std::unexpected(erroBancoOcupado());
}

Resultado<void> apagarTemporarioConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl)
{
    if (auto apagado = ddl.executarDdl(ddlApagarTemporario()); !apagado) {
        return std::unexpected(erroDescarteIncompleto());
    }
    auto lido = consulta.lerTemporario();
    if (!lido || lido->has_value()) {
        return std::unexpected(erroDescarteIncompleto());
    }
    return {};
}

const Ddl& ddlCriarTemporario(BancoReservado banco)
{
    static const Ddl primeiro = Ddl::de("CREATE DATABASE " NL_NOME_DO_TEMPORARIO " CHARACTER SET " NL_CHARSET_DO_TEMPORARIO
                                        " COLLATE " NL_COLLATION_DO_TEMPORARIO);
    static_cast<void>(banco);
    return primeiro;
}

const Ddl& ddlApagarMarca(BancoReservado banco)
{
    static const Ddl ddl = Ddl::de("DROP TABLE nao_implementado");
    static_cast<void>(banco);
    return ddl;
}

} // namespace nl::mid::persistencia
