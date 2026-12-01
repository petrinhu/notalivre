// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

// Adaptador real da porta de escrita sobre a conexão do app (NL-3.1d, passo 5b). Esboço do R: os cinco métodos devolvem
// migracao.nao_implementado.

#include <nl/mid/persistencia/escrita_no_banco.h>

#include <nl/foundation/sql/executor.h>

#include <optional>

namespace nl::mid::persistencia {

namespace {

nl::base::Erro naoImplementado()
{
    return nl::base::Erro{"migracao.nao_implementado", std::nullopt, "não implementado"};
}

class ConexaoSqlDaEscrita final : public ConexaoDaEscrita {
public:
    explicit ConexaoSqlDaEscrita(nl::foundation::sql::Executor& executor) : executor_(executor) {}

    std::expected<void, nl::base::Erro> tomarTravaDaBase() override { return std::unexpected(naoImplementado()); }
    std::expected<void, nl::base::Erro> soltarTravaDaBase() override { return std::unexpected(naoImplementado()); }
    std::expected<bool, nl::base::Erro> migracaoEmCurso() override { return std::unexpected(naoImplementado()); }
    std::expected<std::vector<nl::foundation::sql::LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes() override
    {
        return std::unexpected(naoImplementado());
    }
    std::expected<void, nl::base::Erro> transacao(
        const std::function<std::expected<void, nl::base::Erro>()>& /*corpo*/) override
    {
        return std::unexpected(naoImplementado());
    }

private:
    nl::foundation::sql::Executor& executor_;
};

} // namespace

std::unique_ptr<ConexaoDaEscrita> conexaoDaEscritaSobre(nl::foundation::sql::Executor& executor)
{
    return std::make_unique<ConexaoSqlDaEscrita>(executor);
}

} // namespace nl::mid::persistencia
