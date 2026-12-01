// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Transação da Foundation sql (NL-3.1d, passo 5c): a decisão de COMMIT, ROLLBACK, religar o autocommit e fechar a sessão
// é a função pura conduzirTransacao, sobre a interface SessaoDaTransacao. O adaptador sobre o MYSQL fica em
// transacao_mysql.cpp. Este cabeçalho não inclui <mysql.h> nem estado.h.

#ifndef NL_FOUNDATION_SQL_PRIVADO_TRANSACAO_H
#define NL_FOUNDATION_SQL_PRIVADO_TRANSACAO_H

#include "nl/base/erro.h"

#include <expected>
#include <functional>

namespace nl::foundation::sql::detalhe {

// Sessão vista pela transação. Os métodos são sinal do conector, não erro devolvido ao chamador: todos noexcept, para
// que o caminho de limpeza depois de uma exceção não lance (C8).
class SessaoDaTransacao {
public:
    SessaoDaTransacao() = default;
    virtual ~SessaoDaTransacao() = default;
    SessaoDaTransacao(const SessaoDaTransacao&) = delete;
    SessaoDaTransacao& operator=(const SessaoDaTransacao&) = delete;

    virtual bool desligarAutocommit() noexcept = 0;
    virtual bool confirmar() noexcept = 0;
    virtual bool desfazer() noexcept = 0;
    virtual bool religarAutocommit() noexcept = 0;
    virtual void fechar() noexcept = 0;
    // Copia a mensagem do conector para um buffer fixo, antes da limpeza (emenda R2 do CISO).
    virtual void guardarErroDoConector() noexcept = 0;
    // Monta o sql.transacao com a mensagem guardada; só é chamada depois da limpeza, fora do caminho da exceção.
    [[nodiscard]] virtual nl::base::Erro erroGuardado() = 0;
};

// Erro de sessão fechada (sql.conexao_perdida): o mesmo código que o motor devolve a toda entrada do executor depois
// de fechar a sessão (C7). Definido em transacao.cpp, para que este cabeçalho e as entradas do executor usem um só.
[[nodiscard]] nl::base::Erro erroDeSessaoFechada();

// Conduz uma transação sobre a sessão: autocommit desligado, corpo, COMMIT ou ROLLBACK, religa o autocommit.
// emTransacao sai false em todo caminho (C6); uma exceção do corpo é repropagada depois da limpeza (C2).
[[nodiscard]] std::expected<void, nl::base::Erro> conduzirTransacao(SessaoDaTransacao& sessao, bool& emTransacao, const std::function<std::expected<void, nl::base::Erro>()>& corpo);

} // namespace nl::foundation::sql::detalhe

#endif // NL_FOUNDATION_SQL_PRIVADO_TRANSACAO_H
