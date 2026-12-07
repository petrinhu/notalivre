// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

#ifndef NL_MID_PERSISTENCIA_ESCRITA_NO_BANCO_H
#define NL_MID_PERSISTENCIA_ESCRITA_NO_BANCO_H

// Porta de toda escrita do app no banco real (NL-3.1d, passo 5b, DA-3.1d.3).

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_catalogo.h>

#include <expected>
#include <functional>
#include <memory>
#include <vector>

namespace nl::foundation::sql {
class Executor;
} // namespace nl::foundation::sql

namespace nl::mid::persistencia {

/// Frente da porta de escrita sobre a conexão do app com o banco real (DA-3.1d.3). Cinco métodos, no máximo (DA-3.1c.36).
class ConexaoDaEscrita {
public:
    virtual ~ConexaoDaEscrita() = default;
    /// GET_LOCK da trava da base, com a espera do migrador.
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> tomarTravaDaBase() = 0;
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> soltarTravaDaBase() = 0;
    /// A trava da migração em curso desta base está em uso.
    [[nodiscard]] virtual std::expected<bool, nl::base::Erro> migracaoEmCurso() = 0;
    /// Linhas da nl_migracao do banco real, em ordem de versão.
    [[nodiscard]] virtual std::expected<std::vector<nl::foundation::sql::LinhaMigracaoBanco>, nl::base::Erro>
    lerMigracoes() = 0;
    /// Roda o corpo numa transação da mesma conexão: erro do corpo desfaz.
    [[nodiscard]] virtual std::expected<void, nl::base::Erro> transacao(
        const std::function<std::expected<void, nl::base::Erro>()>& corpo) = 0;
};

/// Porta de toda escrita do app no banco real (DA-3.1d.3). Toma a trava da base; ocupada além da espera, devolve
/// migracao.em_curso se a trava da migração em curso estiver em uso, ou escrita.ocupada se não. Com a trava, confere a
/// versão do schema do real contra a do binário (migracao.schema_diferente) e roda o corpo numa transação. Solta a trava
/// em todo caminho em que a tomou, inclusive com erro. O erro do corpo sai primeiro; corpo gravado com trava que não
/// saiu: escrita.trava_nao_solta. Quem recebe escrita.trava_nao_solta não repete o corpo e fecha a conexão: o servidor
/// solta as travas da sessão, e a reconexão automática está desligada (opcoes_sessao.cpp:21). O corpo escreve pela mesma
/// conexão da frente. `sql.conexao_perdida` vindo da transação é estado desconhecido: o commit pode ter sido gravado ou não.
/// Quem recebe confere no banco antes de repetir o corpo.
[[nodiscard]] std::expected<void, nl::base::Erro> comEscritaNoBanco(
    ConexaoDaEscrita& conexao, int versaoDoBinario, const std::function<std::expected<void, nl::base::Erro>()>& corpo);

/// Adaptador real sobre a conexão do app (escrita_no_banco_sql.cpp). Vive enquanto o executor viver.
[[nodiscard]] std::unique_ptr<ConexaoDaEscrita> conexaoDaEscritaSobre(nl::foundation::sql::Executor& executor);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ESCRITA_NO_BANCO_H
