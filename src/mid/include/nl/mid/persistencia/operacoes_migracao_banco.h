// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Composição real da migração (NL-3.1d, passo 8a, ordem seção 2.2): dona das frentes reais da migração e da retenção, sobre a
// conexão do app. Não copia nem move: as frentes guardam referências umas às outras. Ainda não ligada ao app (NL-3.8).
//
// Contrato de uso: a PastaCopias recebida tem de ser exclusiva do banco real do executorDoApp, porque a retenção só protege
// as cópias citadas pelas marcas desse banco. Como cumprir isso (pasta por banco, identidade do banco na cópia ou um banco por
// instalação) é da NL-3.8 (ordem seção 11).

#ifndef NL_MID_PERSISTENCIA_OPERACOES_MIGRACAO_BANCO_H
#define NL_MID_PERSISTENCIA_OPERACOES_MIGRACAO_BANCO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/migrador.h"
#include "nl/mid/persistencia/catalogo_copia_produto.h"
#include "nl/mid/persistencia/migracao_banco.h"
#include "nl/mid/persistencia/operacoes_copia_banco.h"
#include "nl/mid/persistencia/pasta_copias.h"

#include <expected>
#include <memory>
#include <ostream>
#include <span>

namespace nl::foundation::sql {
class Executor;
}

namespace nl::mid::persistencia {

/// Dona das frentes reais da migração. Sem cópia nem movimento: as referências das frentes apontam para dentro dela.
class OperacoesReaisDaMigracao {
public:
    ~OperacoesReaisDaMigracao();
    OperacoesReaisDaMigracao(const OperacoesReaisDaMigracao&) = delete;
    OperacoesReaisDaMigracao& operator=(const OperacoesReaisDaMigracao&) = delete;
    OperacoesReaisDaMigracao(OperacoesReaisDaMigracao&&) = delete;
    OperacoesReaisDaMigracao& operator=(OperacoesReaisDaMigracao&&) = delete;

    /// As frentes montadas, na forma que migrarBanco e retencaoNaAbertura recebem.
    [[nodiscard]] OperacoesDaMigracao& operacoes() noexcept;
    /// O catálogo que as frentes usam: a cópia própria, viva enquanto este objeto viver.
    [[nodiscard]] const CatalogoDeCopia& produto() const noexcept;

private:
    struct Interno;
    explicit OperacoesReaisDaMigracao(std::unique_ptr<Interno> interno);
    friend std::expected<std::unique_ptr<OperacoesReaisDaMigracao>, nl::base::Erro> operacoesReaisDaMigracao(
        nl::foundation::sql::Executor&, PastaCopias, AbrirConexaoPeloNome,
        std::span<const nl::foundation::sql::MigracaoEmbutida>, CatalogoDeCopia, std::ostream&,
        std::unique_ptr<VersoesDosCofres>);
    std::unique_ptr<Interno> interno_;
};

/// Valida o catálogo (validarCatalogoDoProduto) antes de ligar qualquer frente; o primeiro erro sai sem nada aberto.
/// cofres nulo é recusado com "cofre.indisponivel" antes de abrir qualquer coisa; quem chama hoje passa cofresSemGancho().
[[nodiscard]] std::expected<std::unique_ptr<OperacoesReaisDaMigracao>, nl::base::Erro> operacoesReaisDaMigracao(
    nl::foundation::sql::Executor& executorDoApp, PastaCopias pasta, AbrirConexaoPeloNome abrirPeloNome,
    std::span<const nl::foundation::sql::MigracaoEmbutida> migracoes, CatalogoDeCopia produto, std::ostream& destinoDoLog,
    std::unique_ptr<VersoesDosCofres> cofres);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_OPERACOES_MIGRACAO_BANCO_H
