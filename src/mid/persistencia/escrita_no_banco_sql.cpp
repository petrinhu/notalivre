// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

// Adaptador real da porta de escrita sobre a conexão do app (NL-3.1d, passo 5b, DA-3.1d.3). Os erros do servidor saem sem
// texto do servidor (semTextoDoServidor, como em ConexaoSqlDoApp). O erro do corpo sai com a mensagem dele.

#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/executor.h>
#include <nl/mid/persistencia/escrita_no_banco.h>

#include "adaptadores_copia.h"

#include <string_view>

namespace nl::mid::persistencia {

namespace {

namespace sql = nl::foundation::sql;

class ConexaoSqlDaEscrita final : public ConexaoDaEscrita {
public:
    explicit ConexaoSqlDaEscrita(sql::Executor& executor) : executor_(executor) {}

    std::expected<void, nl::base::Erro> tomarTravaDaBase() override
    {
        const auto tomada = sql::tomarTravaDaBase(executor_);
        if (!tomada) {
            return std::unexpected(semTextoDoServidor(tomada.error()));
        }
        return {};
    }

    std::expected<void, nl::base::Erro> soltarTravaDaBase() override
    {
        const auto soltada = sql::soltarTravaDaBase(executor_);
        if (!soltada) {
            return std::unexpected(semTextoDoServidor(soltada.error()));
        }
        return {};
    }

    std::expected<bool, nl::base::Erro> migracaoEmCurso() override
    {
        const auto emCurso = sql::migracaoEmCurso(executor_);
        if (!emCurso) {
            return std::unexpected(semTextoDoServidor(emCurso.error()));
        }
        return *emCurso;
    }

    std::expected<std::vector<sql::LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes() override
    {
        auto linhas = sql::lerMigracoes(executor_);
        if (!linhas) {
            return std::unexpected(semTextoDoServidor(linhas.error()));
        }
        return linhas;
    }

    std::expected<void, nl::base::Erro> transacao(
        const std::function<std::expected<void, nl::base::Erro>()>& corpo) override
    {
        const auto resultado = executor_.transacao([&corpo](sql::Executor&) { return corpo(); });
        if (!resultado && resultado.error().codigo().starts_with("sql.")) {
            return std::unexpected(semTextoDoServidor(resultado.error()));
        }
        return resultado;
    }

private:
    sql::Executor& executor_;
};

} // namespace

std::unique_ptr<ConexaoDaEscrita> conexaoDaEscritaSobre(sql::Executor& executor)
{
    return std::make_unique<ConexaoSqlDaEscrita>(executor);
}

} // namespace nl::mid::persistencia
