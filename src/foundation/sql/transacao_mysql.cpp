// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Transação sobre o MYSQL (NL-3.1a, bloco I-G; NL-3.1d, passo 5c): o adaptador SessaoDaTransacao sobre a sessão do
// Executor. Só aqui a conduzirTransacao toca o conector; a decisão de COMMIT, ROLLBACK e fechamento fica em transacao.cpp.

#include "nl/foundation/sql/estado.h"
#include "nl/foundation/sql/transacao.h"

#include <mysql.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace nl::foundation::sql::detalhe {

namespace {

// Sinais do conector são noexcept. A mensagem do conector é copiada para um buffer fixo antes da limpeza (emenda R2),
// e o Erro só é montado depois dela.
class SessaoMysql final : public SessaoDaTransacao {
public:
    explicit SessaoMysql(MYSQL*& conexao) : conexao_(conexao) {}

    bool desligarAutocommit() noexcept override { return mysql_autocommit(conexao_, 0) == 0; }
    bool confirmar() noexcept override { return mysql_commit(conexao_) == 0; }
    bool desfazer() noexcept override { return mysql_rollback(conexao_) == 0; }
    bool religarAutocommit() noexcept override { return mysql_autocommit(conexao_, 1) == 0; }

    void fechar() noexcept override
    {
        if (conexao_ != nullptr) {
            mysql_close(conexao_);
            conexao_ = nullptr;
        }
    }

    void guardarErroDoConector() noexcept override
    {
        const char* mensagem = mysql_error(conexao_);
        std::size_t i = 0;
        for (; mensagem != nullptr && mensagem[i] != '\0' && i + 1 < erro_.size(); ++i) {
            erro_[i] = mensagem[i];
        }
        erro_[i] = '\0';
    }

    nl::base::Erro erroGuardado() override
    {
        return nl::base::Erro("sql.transacao", std::nullopt, std::string(erro_.data()));
    }

private:
    MYSQL*& conexao_;
    std::array<char, 512> erro_{};
};

} // namespace

std::expected<void, nl::base::Erro> executarTransacao(Executor& executor, const std::function<std::expected<void, nl::base::Erro>(Executor&)>& corpo)
{
    auto& estado = AcessoAoEstado::estado(executor);
    SessaoMysql sessao(estado.mysql);
    return conduzirTransacao(sessao, estado.emTransacao, [&executor, &corpo]() { return corpo(executor); });
}

} // namespace nl::foundation::sql::detalhe
