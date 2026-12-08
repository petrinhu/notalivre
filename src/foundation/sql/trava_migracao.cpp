// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Resposta do GET_LOCK do migrador (NL-3.1b, parte b2; parecer do CISO, I-a). Um nulo do servidor nunca vira trava dada.

#include "nl/foundation/sql/trava_migracao.h"

#include <optional>
#include <variant>

namespace nl::foundation::sql::detalhe {
namespace {

// O inteiro da resposta, só quando ela é uma linha com uma coluna inteira.
std::optional<qint64> inteiroUnico(const Linhas& linhas)
{
    if (linhas.size() != 1 || linhas.front().size() != 1) {
        return std::nullopt;
    }
    if (const auto* inteiro = std::get_if<qint64>(&linhas.front().front())) {
        return *inteiro;
    }
    return std::nullopt;
}

// Uma linha com uma coluna nula: o servidor devolveu NULL.
bool ehNulo(const Linhas& linhas)
{
    return linhas.size() == 1 && linhas.front().size() == 1 && std::holds_alternative<Nulo>(linhas.front().front());
}

nl::base::Erro erroTravaFalhou()
{
    return nl::base::Erro{"migracao.trava_falhou", std::nullopt, "o servidor não deu a trava da migração"};
}

} // namespace

std::expected<void, nl::base::Erro> respostaDaTrava(const Linhas& linhas)
{
    const std::optional<qint64> resposta = inteiroUnico(linhas);
    if (resposta == qint64{0}) {
        return std::unexpected(nl::base::Erro{"migracao.trava_ocupada", std::nullopt,
                                              "outra sessão está migrando este banco; tente de novo em instantes"});
    }
    if (resposta != qint64{1}) {
        return std::unexpected(nl::base::Erro{"migracao.trava_falhou", std::nullopt, "o servidor não deu a trava da migração"});
    }
    return {};
}

std::expected<bool, nl::base::Erro> respostaDaPosse(const Linhas& linhas)
{
    if (ehNulo(linhas)) {
        return false;
    }
    const std::optional<qint64> resposta = inteiroUnico(linhas);
    if (resposta == qint64{0}) {
        return false;
    }
    if (resposta == qint64{1}) {
        return true;
    }
    return std::unexpected(erroTravaFalhou());
}

std::expected<bool, nl::base::Erro> respostaDoUso(const Linhas& linhas)
{
    const std::optional<qint64> resposta = inteiroUnico(linhas);
    if (resposta == qint64{0}) {
        return false;
    }
    if (resposta == qint64{1}) {
        return true;
    }
    return std::unexpected(erroTravaFalhou());
}

// Só a linha com inteiro 1 é soltura feita. Inteiro 0 (a sessão não segura a trava) e nulo (sem banco na conexão, ou nome
// que não existe) não são soltura: viram migracao.trava_falhou, com texto fixo (NL-3.1d, passo 6a1, S1).
std::expected<void, nl::base::Erro> respostaDaSoltura(const Linhas& linhas)
{
    if (inteiroUnico(linhas) == qint64{1}) {
        return {};
    }
    return std::unexpected(nl::base::Erro{"migracao.trava_falhou", std::nullopt, "o servidor não soltou a trava"});
}

} // namespace nl::foundation::sql::detalhe
