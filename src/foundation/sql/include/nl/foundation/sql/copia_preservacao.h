// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Preservação das linhas na restauração (NL-3.1d, passo 2, DA-3.1d.6): decisão pura sobre linhas já lidas. Não lê o banco,
// não monta SQL e não conhece o Mid (NF-02). Quem lê as páginas do real e do temporário é o passo 6b.

#ifndef NL_FOUNDATION_SQL_COPIA_PRESERVACAO_H
#define NL_FOUNDATION_SQL_COPIA_PRESERVACAO_H

#include <QString>
#include <QByteArray>
#include <QByteArrayView>

#include "nl/base/erro.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/migracao.h"
#include "nl/foundation/sql/parametro.h"

#include <expected>
#include <optional>
#include <span>
#include <vector>

namespace nl::foundation::sql {

/// Padrão de uma coluna que só existe na versão N (DA-3.1d.6). Quem tem o catálogo o declara: o teste agora, o Mid no 6b.
struct PadraoDaColunaNova {
    QByteArrayView tabela;
    QByteArrayView coluna;
    Valor padrao;
};

/// Como a tabela é conferida: nas duas versões, ou só em N (tem de estar vazia).
enum class ComparacaoDaTabela { EmKEEmN, SoEmN };

/// Regra de uma tabela de cat(N), já resolvida contra cat(k). A nl_migracao não entra aqui (regra própria).
struct PreservacaoDaTabela {
    QByteArray tabela;
    ComparacaoDaTabela comparacao = ComparacaoDaTabela::EmKEEmN;
    qsizetype colunasEmK = 0;                          // tamanho da linha lida do real
    std::vector<std::optional<qsizetype>> origem;      // por coluna de N, na ordem de cat(N): a posição em k, ou vazio se nova
    std::vector<Valor> padrao;                         // por coluna de N; vale só onde a origem é vazia
};

namespace detalhe {

/// Erro "migracao.preservacao_divergente", com texto fixo (NF-18). Definida em copia_preservacao.cpp.
nl::base::Erro preservacaoDivergente();

/// Mesmo valor: mesma alternativa e mesmo conteúdo; Nulo com Nulo é igual. Sem conversão para double ou texto (NF-19).
/// Definida em copia_preservacao.cpp.
bool mesmoValor(const Valor& esperado, const Valor& obtido);

} // namespace detalhe

/// Plano de preservação do par (k, N): uma regra por tabela de cat(N) que está em cat(k) ou só em N, sem a nl_migracao.
/// Erros: "migracao.mudanca_nao_suportada", "copia.catalogo_invalido", e os de catalogoDaVersao.
[[nodiscard]] std::expected<std::vector<PreservacaoDaTabela>, nl::base::Erro> planoDePreservacao(
    std::span<const EntradaCatalogo> catalogo, ParVersoes par, std::span<const PadraoDaColunaNova> padroes);

/// Confere uma página do temporário contra a página do real, pela regra da tabela. Erros: "migracao.preservacao_divergente".
[[nodiscard]] std::expected<void, nl::base::Erro> conferirPaginaPreservada(
    const PreservacaoDaTabela& regra, const Linhas& real, const Linhas& temporario);

/// Confere a nl_migracao: as linhas 1 a k iguais ao real e as linhas k+1 a N do catálogo. Erros: "migracao.preservacao_divergente".
/// Assume catalogo[i] como a versão i+1, como catalogoDe garante (sequência 1 a N); esta função não a reconfere.
[[nodiscard]] std::expected<void, nl::base::Erro> conferirNlMigracaoPreservada(
    ParVersoes par, std::span<const Migracao> catalogo, const Linhas& real, const Linhas& temporario);

} // namespace nl::foundation::sql

#endif // NL_FOUNDATION_SQL_COPIA_PRESERVACAO_H
