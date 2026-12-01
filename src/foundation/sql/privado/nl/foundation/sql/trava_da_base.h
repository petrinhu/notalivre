// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Trava da base (NL-3.1c, passo 5, plano 2.2): extraída do migrador sem mudar comportamento. O migrador usa esta trava;
// a cópia a usará no passo 5b, pelo mesmo nome, para nunca rodar junto com a migração na mesma base. Privado da Foundation sql.

#ifndef NL_FOUNDATION_SQL_PRIVADO_TRAVA_DA_BASE_H
#define NL_FOUNDATION_SQL_PRIVADO_TRAVA_DA_BASE_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/executor.h"

#include <expected>

namespace nl::foundation::sql::detalhe {

/// Toma a trava da base: GET_LOCK com o prefixo nl_mig_ e o SHA-256 de DATABASE(), com a espera do migrador.
/// Erros: migracao.trava_ocupada e migracao.trava_falhou (trava_migracao.h), e os de sql.*.
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaBase(Executor& executor);

/// Solta a trava tomada pela mesma base. Só a resposta 1 é soltura (respostaDaSoltura); as outras viram migracao.trava_falhou.
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaBase(Executor& executor);

/// IS_USED_LOCK da trava da base igual ao CONNECTION_ID() desta sessão (DA-3.1d.2, M-2).
[[nodiscard]] std::expected<bool, nl::base::Erro> posseDaTravaDaBase(Executor& executor);
/// GET_LOCK da trava da migração em curso, com a espera do migrador (DA-3.1d.3). Respostas: as de respostaDaTrava.
[[nodiscard]] std::expected<void, nl::base::Erro> tomarTravaDaMigracaoEmCurso(Executor& executor);
/// RELEASE_LOCK da trava da migração em curso. Só a resposta 1 é soltura (respostaDaSoltura).
[[nodiscard]] std::expected<void, nl::base::Erro> soltarTravaDaMigracaoEmCurso(Executor& executor);
/// A trava da migração em curso desta base está em uso por alguma sessão.
[[nodiscard]] std::expected<bool, nl::base::Erro> migracaoEmCurso(Executor& executor);

/// Solta a trava em todo caminho de volta, com sucesso ou com erro. Só solta o que tomou.
class TravaDaBase {
public:
    explicit TravaDaBase(Executor& executor) : executor_(executor) {}
    TravaDaBase(const TravaDaBase&) = delete;
    TravaDaBase& operator=(const TravaDaBase&) = delete;
    ~TravaDaBase()
    {
        if (tomada_) {
            static_cast<void>(soltarTravaDaBase(executor_));
        }
    }

    std::expected<void, nl::base::Erro> tomar()
    {
        if (auto tomada = tomarTravaDaBase(executor_); !tomada) {
            return tomada;
        }
        tomada_ = true;
        return {};
    }

private:
    Executor& executor_;
    bool tomada_ = false;
};

} // namespace nl::foundation::sql::detalhe

#endif // NL_FOUNDATION_SQL_PRIVADO_TRAVA_DA_BASE_H
