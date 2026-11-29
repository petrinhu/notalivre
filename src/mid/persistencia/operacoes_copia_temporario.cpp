// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptadores puros da cópia (NL-3.1c, passo 5): mensagem do servidor, DDL aceito, migrações da sessão de escrita.

#include "adaptadores_copia.h"

#include "banco_temporario.h"

#include <nl/base/erro.h>

#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <utility>

#include <QByteArray>
#include <QByteArrayView>

#include <optional>
#include <string>
#include <string_view>

namespace nl::mid::persistencia {
namespace {

// Mensagem fixa por grupo de código do servidor. Nenhum texto do servidor entra aqui.
std::string_view mensagemDoGrupo(std::string_view codigo)
{
    if (codigo.starts_with("sql.conexao_") || codigo == "sql.host_fora_do_loopback" || codigo == "sql.porta_invalida") {
        return "não foi possível abrir a conexão com o banco";
    }
    if (codigo == "sql.tls_recusado" || codigo == "sql.impressao_invalida") {
        return "a conexão segura com o banco foi recusada";
    }
    if (codigo == "sql.transacao" || codigo == "sql.transacao_aninhada" || codigo == "sql.ddl_em_transacao") {
        return "a transação do banco falhou";
    }
    if (codigo.starts_with("sql.")) {
        return "o banco recusou a operação";
    }
    if (codigo.starts_with("migracao.trava_")) {
        return "a trava da migração não foi dada";
    }
    if (codigo.starts_with("migracao.")) {
        return "a migração do banco não pôde seguir";
    }
    return "falha interna da cópia";
}

} // namespace

nl::base::Erro semTextoDoServidor(const nl::base::Erro& erro)
{
    const std::string& codigo = erro.codigo();
    if (codigo.starts_with("copia.")) {
        return erro;
    }
    return nl::base::Erro{codigo, std::nullopt, std::string(mensagemDoGrupo(codigo))};
}

bool ehDdlDoTemporario(const nl::foundation::sql::Ddl& ddl)
{
    const QByteArrayView texto = ddl.texto();
    return texto == ddlCriarTemporario().texto() || texto == ddlApagarTemporario().texto();
}

std::expected<std::span<const nl::foundation::sql::MigracaoEmbutida>, nl::base::Erro>
primeirasEmbutidas(std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas, std::size_t quantidade)
{
    if (quantidade > embutidas.size()) {
        return std::unexpected(nl::base::Erro{"copia.schema_mais_novo", std::nullopt,
                                              "schema do banco mais novo que o catálogo deste app"});
    }
    return embutidas.first(quantidade);
}



namespace {

nl::base::Erro naoImplementado()
{
    return nl::base::Erro{"copia.nao_implementado", std::nullopt, "passo 5b3 em esboço"};
}


} // namespace


ConsultaSqlDoTemporario::ConsultaSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir)
    : executor_(executor), abrir_(std::move(abrir))
{
}

Resultado<std::optional<TemporarioLido>> ConsultaSqlDoTemporario::lerTemporario()
{
    return std::unexpected(naoImplementado());
}

Resultado<std::unique_ptr<SessaoDeLeitura>> ConsultaSqlDoTemporario::abrirSessaoDeLeitura()
{
    return std::unexpected(naoImplementado());
}

SessaoSqlDeLeitura::SessaoSqlDeLeitura(nl::foundation::sql::Executor&& executor) : executor_(std::move(executor)) {}

Resultado<QByteArray> SessaoSqlDeLeitura::bancoDaSessao()
{
    return std::unexpected(naoImplementado());
}

Resultado<nl::foundation::sql::Linhas> SessaoSqlDeLeitura::lerPagina(
    const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave)
{
    static_cast<void>(entrada);
    static_cast<void>(aposChave);
    return std::unexpected(naoImplementado());
}

DdlSqlDoTemporario::DdlSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir,
                                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas)
    : executor_(executor), abrir_(std::move(abrir)), embutidas_(embutidas)
{
}

Resultado<void> DdlSqlDoTemporario::executarDdl(const nl::foundation::sql::Ddl& ddl)
{
    static_cast<void>(ddl);
    return std::unexpected(naoImplementado());
}

Resultado<std::unique_ptr<SessaoDeEscrita>> DdlSqlDoTemporario::abrirSessaoDeEscrita()
{
    return std::unexpected(naoImplementado());
}

SessaoSqlDeEscrita::SessaoSqlDeEscrita(nl::foundation::sql::Executor&& executor,
                                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas)
    : executor_(std::move(executor)), embutidas_(embutidas)
{
}

Resultado<QByteArray> SessaoSqlDeEscrita::bancoDaSessao()
{
    return std::unexpected(naoImplementado());
}

Resultado<void> SessaoSqlDeEscrita::criarMarca(const QByteArray& valor)
{
    static_cast<void>(valor);
    return std::unexpected(naoImplementado());
}

Resultado<void> SessaoSqlDeEscrita::migrarAsPrimeiras(std::size_t quantidade)
{
    static_cast<void>(quantidade);
    return std::unexpected(naoImplementado());
}

Resultado<void> SessaoSqlDeEscrita::inserirPagina(const EntradaDeCopia& entrada,
                                                  const nl::foundation::sql::Linhas& pagina)
{
    static_cast<void>(entrada);
    static_cast<void>(pagina);
    return std::unexpected(naoImplementado());
}

Resultado<qint64> SessaoSqlDeEscrita::atualizarMigracao(const nl::foundation::sql::Linha& linhaDaCopia)
{
    static_cast<void>(linhaDaCopia);
    return std::unexpected(naoImplementado());
}


} // namespace nl::mid::persistencia
