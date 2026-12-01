// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Banco temporário da restauração (NL-3.1c, passo 4): decisão pura sobre o resto (DA-3.1c.18), a função única que cria
// o banco e os literais de DDL. O CREATE e a conferência do caso vazio usam as mesmas macros do cabeçalho.

#include "banco_temporario.h"

#include <algorithm>
#include <span>
#include <string_view>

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

QByteArrayView nomeDoBanco(BancoReservado banco)
{
    return banco == BancoReservado::Segundo ? kNomeDoTemporario2 : kNomeDoTemporario;
}

bool ehNomeReservado(QByteArrayView nome)
{
    const QByteArray minusculo = QByteArray(nome).toLower();
    return QByteArrayView(minusculo) == kNomeDoTemporario || QByteArrayView(minusculo) == kNomeDoTemporario2;
}

DecisaoDoResto decidirResto(const std::optional<TemporarioLido>& lido, const std::vector<QByteArray>& tabelasDaCopia)
{
    if (!lido) {
        return DecisaoDoResto::CriarNovo;
    }
    const bool opcoesDaCriacao = QByteArrayView(lido->charset) == kCharsetDoTemporario
                              && QByteArrayView(lido->collation) == kCollationDoTemporario;
    if (lido->tabelas.empty()) {
        return opcoesDaCriacao ? DecisaoDoResto::ReaproveitarVazio : DecisaoDoResto::Recusar;
    }
    if (!opcoesDaCriacao) {
        return DecisaoDoResto::Recusar;
    }
    if (!temTabelaDaMarca(*lido) || !soTabelasDaCopiaMaisAMarca(*lido, tabelasDaCopia)) {
        return DecisaoDoResto::Recusar;
    }
    return DecisaoDoResto::ApagarTabelas;
}

const Ddl& ddlCriarTemporario(BancoReservado banco)
{
    static const Ddl primeiro = Ddl::de("CREATE DATABASE " NL_NOME_DO_TEMPORARIO " CHARACTER SET " NL_CHARSET_DO_TEMPORARIO
                                        " COLLATE " NL_COLLATION_DO_TEMPORARIO);
    static const Ddl segundo = Ddl::de("CREATE DATABASE " NL_NOME_DO_TEMPORARIO2 " CHARACTER SET " NL_CHARSET_DO_TEMPORARIO
                                       " COLLATE " NL_COLLATION_DO_TEMPORARIO);
    return banco == BancoReservado::Segundo ? segundo : primeiro;
}

const Ddl& ddlCriarTemporario()
{
    return ddlCriarTemporario(BancoReservado::Primeiro);
}

const Ddl& ddlApagarMarca(BancoReservado banco)
{
    static const Ddl primeiro = Ddl::de("DROP TABLE " NL_NOME_DO_TEMPORARIO "." NL_TABELA_DA_MARCA);
    static const Ddl segundo = Ddl::de("DROP TABLE " NL_NOME_DO_TEMPORARIO2 "." NL_TABELA_DA_MARCA);
    return banco == BancoReservado::Segundo ? segundo : primeiro;
}

const Ddl& ddlTabelaDaMarca()
{
    static const Ddl ddl = Ddl::de("CREATE TABLE " NL_TABELA_DA_MARCA " (id INT NOT NULL PRIMARY KEY, valor BINARY("
                                   NL_TEXTO(NL_TAMANHO_DA_MARCA) ") NOT NULL, dona VARBINARY(256) NULL, versao_anterior INT NULL,"
                                   " versao_nova INT NULL, troca_em DATETIME NULL, nome_da_copia VARBINARY(128) NULL,"
                                   " resultado_pos_troca TINYINT NULL) ENGINE=InnoDB");
    return ddl;
}

const Consulta& consultaGravarMarca()
{
    static const Consulta consulta = Consulta::de("INSERT INTO " NL_TABELA_DA_MARCA " (id, valor) VALUES (1, ?)");
    return consulta;
}

Resultado<void> conferirLiteraisDoDescarte(std::span<const EntradaDeCopia> tabelas)
{
    static constexpr std::string_view kPrefixoPrimeiro = "DROP TABLE " NL_NOME_DO_TEMPORARIO ".";
    static constexpr std::string_view kPrefixoSegundo = "DROP TABLE " NL_NOME_DO_TEMPORARIO2 ".";
    for (const EntradaDeCopia& entrada : tabelas) {
        const std::string_view nome = nl::foundation::sql::detalhe::vista(entrada.catalogo.tabela);
        const auto primeiro = nl::foundation::sql::detalhe::depoisDe(
            nl::foundation::sql::detalhe::vista(entrada.apagarNoPrimeiro.texto()), kPrefixoPrimeiro);
        const auto segundo = nl::foundation::sql::detalhe::depoisDe(
            nl::foundation::sql::detalhe::vista(entrada.apagarNoSegundo.texto()), kPrefixoSegundo);
        if (!primeiro || *primeiro != nome || !segundo || *segundo != nome) {
            return std::unexpected(nl::foundation::sql::detalhe::catalogoInvalido());
        }
    }
    return {};
}

Resultado<std::vector<Ddl>> dropsDoResto(const TemporarioLido& lido, const AlvoDoDescarte& alvo)
{
    // A decisão inteira vem antes de qualquer DDL: uma tabela do resto sem entrada recusa a lista toda.
    bool temMarca = false;
    for (const nl::foundation::sql::TabelaBanco& tabela : lido.tabelas) {
        if (QByteArrayView(tabela.nome) == kTabelaDaMarca) {
            temMarca = true;
            continue;
        }
        const bool noCatalogo = std::any_of(alvo.tabelas.begin(), alvo.tabelas.end(), [&tabela](const EntradaDeCopia& entrada) {
            return QByteArrayView(entrada.catalogo.tabela) == QByteArrayView(tabela.nome);
        });
        if (!noCatalogo) {
            return std::unexpected(erroDescarteIncompleto());
        }
    }
    std::vector<Ddl> drops;
    for (const EntradaDeCopia& entrada : alvo.tabelas) {
        const bool presente = std::any_of(lido.tabelas.begin(), lido.tabelas.end(), [&entrada](const nl::foundation::sql::TabelaBanco& tabela) {
            return QByteArrayView(tabela.nome) == QByteArrayView(entrada.catalogo.tabela);
        });
        if (presente) {
            drops.push_back(alvo.banco == BancoReservado::Segundo ? entrada.apagarNoSegundo : entrada.apagarNoPrimeiro);
        }
    }
    if (temMarca) {
        drops.push_back(ddlApagarMarca(alvo.banco));
    }
    return drops;
}

std::expected<BancoReservado, nl::base::Erro> nomeDoBancoDeTrabalho(BancoReservado tentado,
                                                                  const nl::base::Erro& erroDoCreate)
{
    static_cast<void>(tentado);
    static_cast<void>(erroDoCreate);
    return std::unexpected(nl::base::Erro{"copia.nao_implementado", std::nullopt,
                                          "o salto ao segundo nome ainda não está implementado"});
}

Resultado<bool> prepararTemporario(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl,
                                   const std::vector<QByteArray>& tabelasDaCopia, const AlvoDoDescarte& alvo)
{
    if (auto conferidos = conferirLiteraisDoDescarte(alvo.tabelas); !conferidos) {
        return std::unexpected(conferidos.error());
    }
    auto lido = consulta.lerTemporario(alvo.banco);
    if (!lido) {
        return std::unexpected(lido.error());
    }
    switch (decidirResto(*lido, tabelasDaCopia)) {
    case DecisaoDoResto::Recusar:
        return std::unexpected(erroBancoOcupado());
    case DecisaoDoResto::ReaproveitarVazio:
        return false;
    case DecisaoDoResto::CriarNovo:
        if (auto criado = ddl.executarDdl(ddlCriarTemporario(alvo.banco)); !criado) {
            return std::unexpected(nomeDoBancoDeTrabalho(alvo.banco, criado.error()).error());
        }
        return true;
    case DecisaoDoResto::ApagarTabelas:
        if (auto apagado = apagarTabelasConferido(consulta, ddl, alvo); !apagado) {
            return std::unexpected(apagado.error());
        }
        return false;
    }
    return std::unexpected(erroBancoOcupado());
}

Resultado<void> apagarTabelasConferido(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl, const AlvoDoDescarte& alvo)
{
    auto lido = consulta.lerTemporario(alvo.banco);
    if (!lido || !lido->has_value()) {
        return std::unexpected(erroDescarteIncompleto());
    }
    auto drops = dropsDoResto(lido->value(), alvo);
    if (!drops) {
        return std::unexpected(drops.error());
    }
    for (const Ddl& drop : *drops) {
        if (auto apagado = ddl.executarDdl(drop); !apagado) {
            return std::unexpected(erroDescarteIncompleto());
        }
    }
    auto depois = consulta.lerTemporario(alvo.banco);
    if (!depois || !depois->has_value() || !depois->value().tabelas.empty()) {
        return std::unexpected(erroDescarteIncompleto());
    }
    return {};
}

} // namespace nl::mid::persistencia
