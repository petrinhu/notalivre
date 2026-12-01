// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Transação (NL-3.1a, bloco I-G; NL-3.1d, passo 5c): autocommit desligado, o corpo roda, e o resultado do corpo decide
// COMMIT ou ROLLBACK. Todo caminho religa o autocommit ou fecha a sessão, e zera emTransacao. Uma transação por executor;
// a transação aninhada é recusada com sql.transacao_aninhada. Este arquivo não conhece o MYSQL: só a interface.

#include "nl/foundation/sql/transacao.h"

#include <optional>
#include <utility>

namespace nl::foundation::sql::detalhe {

nl::base::Erro erroDeSessaoFechada()
{
    return nl::base::Erro("sql.conexao_perdida", std::nullopt, "a conexão com o banco foi fechada");
}

namespace {

// Limpeza depois do corpo (C1, C2, C4, C5): só chamadas noexcept, sem alocar. Devolve false se a sessão foi fechada.
bool desfazerERestaurar(SessaoDaTransacao& sessao) noexcept
{
    if (!sessao.desfazer()) {
        sessao.fechar();
        return false;
    }
    if (!sessao.religarAutocommit()) {
        sessao.fechar();
        return false;
    }
    return true;
}

} // namespace

std::expected<void, nl::base::Erro> conduzirTransacao(SessaoDaTransacao& sessao, bool& emTransacao, const std::function<std::expected<void, nl::base::Erro>()>& corpo)
{
    if (emTransacao) {
        return std::unexpected(nl::base::Erro("sql.transacao_aninhada", std::nullopt, "transação dentro de transação"));
    }
    if (!sessao.desligarAutocommit()) {
        // C9: falha de autocommit = 0 é sql.transacao, sem rodar o corpo e sem limpeza.
        sessao.guardarErroDoConector();
        return std::unexpected(sessao.erroGuardado());
    }
    emTransacao = true;

    std::expected<void, nl::base::Erro> resultado;
    try {
        resultado = corpo();
    } catch (...) {
        // C2 e C8: a limpeza não aloca e não lança; a exceção do corpo sai igual, depois dela.
        static_cast<void>(desfazerERestaurar(sessao));
        emTransacao = false;
        throw;
    }

    if (!resultado) {
        // C1 e C4: corpo com erro; o erro do corpo sai sem mudança.
        static_cast<void>(desfazerERestaurar(sessao));
        emTransacao = false;
        return resultado;
    }

    if (sessao.confirmar()) {
        // C5: o dado já está gravado; se religar falhar, a sessão fecha e o sucesso segue.
        if (!sessao.religarAutocommit()) {
            sessao.fechar();
        }
        emTransacao = false;
        return {};
    }

    // C3: commit falhou. O erro do conector é guardado antes da limpeza, porque a próxima chamada o sobrescreve.
    sessao.guardarErroDoConector();
    if (!sessao.desfazer()) {
        // C4 com commit falho: rollback falhou, a sessão fecha, e o chamador vê a conexão perdida.
        sessao.fechar();
        emTransacao = false;
        return std::unexpected(erroDeSessaoFechada());
    }
    if (!sessao.religarAutocommit()) {
        sessao.fechar();
    }
    emTransacao = false;
    return std::unexpected(sessao.erroGuardado());
}

} // namespace nl::foundation::sql::detalhe
