// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptadores puros da cópia (NL-3.1c, passo 5): mensagem do servidor, DDL aceito, migrações da sessão de escrita.

#include "adaptadores_copia.h"

#include "banco_temporario.h"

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

} // namespace nl::mid::persistencia
