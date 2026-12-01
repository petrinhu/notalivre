// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Regra própria da nl_migracao na preservação (NL-3.1d, passo 2, DA-3.1d.6): as linhas 1 a k vêm do real; as k+1 a N são
// as do catálogo (versão, descrição, checksum e sucesso conferidos; aplicada_em livre). Função pura, sem SQL.

#include "nl/foundation/sql/copia_preservacao.h"

#include <QByteArray>
#include <QByteArrayView>

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

Erro preservacaoDivergente()
{
    return detalhe::erroCopia("migracao.preservacao_divergente", "a cópia migrada não preserva as linhas do banco");
}

// Mesmo valor: mesma alternativa e mesmo conteúdo (Nulo com nulo é igual). Sem conversão para double ou texto (NF-19).
bool mesmoValor(const Valor& esperado, const Valor& obtido)
{
    if (esperado.index() != obtido.index()) {
        return false;
    }
    return std::visit(
        [&obtido](const auto& valor) -> bool {
            using Tipo = std::decay_t<decltype(valor)>;
            if constexpr (std::is_same_v<Tipo, Nulo>) {
                return true;
            } else {
                return valor == std::get<Tipo>(obtido);
            }
        },
        esperado);
}

// Posição de uma coluna da nl_migracao pelo nome, lida do catálogo da entrada (nunca índice escrito à mão).
std::optional<std::size_t> posicaoDaColuna(std::string_view nome)
{
    const auto colunas = entradaMigracoes().colunas;
    for (std::size_t i = 0; i < colunas.size(); ++i) {
        if (detalhe::vista(colunas[i].nome) == nome) {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace

std::expected<void, Erro> conferirNlMigracaoPreservada(
    ParVersoes par, std::span<const Migracao> catalogo, const Linhas& real, const Linhas& temporario)
{
    const std::optional<std::size_t> posVersao = posicaoDaColuna("versao");
    const std::optional<std::size_t> posDescricao = posicaoDaColuna("descricao");
    const std::optional<std::size_t> posChecksum = posicaoDaColuna("checksum");
    const std::optional<std::size_t> posSucesso = posicaoDaColuna("sucesso");
    if (!posVersao || !posDescricao || !posChecksum || !posSucesso) {
        return std::unexpected(preservacaoDivergente());   // o catálogo da entrada não tem as colunas da regra
    }
    const auto colunasDaEntrada = entradaMigracoes().colunas.size();
    const auto versaoAnterior = static_cast<qsizetype>(par.versaoAnterior);
    const auto versaoNova = static_cast<qsizetype>(par.versaoNova);
    if (real.size() != versaoAnterior || temporario.size() != versaoNova) {
        return std::unexpected(preservacaoDivergente());
    }
    if (static_cast<qsizetype>(catalogo.size()) < versaoNova) {
        return std::unexpected(detalhe::catalogoInvalido());
    }

    // Linhas 1 a k: iguais ao real, coluna a coluna, aplicada_em inclusive.
    for (qsizetype i = 0; i < versaoAnterior; ++i) {
        if (temporario[i].size() != real[i].size()) {
            return std::unexpected(preservacaoDivergente());
        }
        for (qsizetype j = 0; j < real[i].size(); ++j) {
            if (!mesmoValor(real[i][j], temporario[i][j])) {
                return std::unexpected(preservacaoDivergente());
            }
        }
    }

    // Linhas k+1 a N: as do catálogo. aplicada_em fica livre, porque é o instante da aplicação no temporário.
    for (qsizetype i = versaoAnterior; i < versaoNova; ++i) {
        const Linha& linha = temporario[i];
        const auto indice = static_cast<std::size_t>(i);
        if (static_cast<std::size_t>(linha.size()) != colunasDaEntrada) {
            return std::unexpected(preservacaoDivergente());
        }
        const Valor versaoEsperada = Valor(static_cast<qint64>(i + 1));
        const Valor descricaoEsperada = Valor(catalogo[indice].descricao.toUtf8());
        const Valor checksumEsperado = Valor(catalogo[indice].checksum);
        const Valor sucessoEsperado = Valor(static_cast<qint64>(1));
        if (!mesmoValor(versaoEsperada, linha[static_cast<qsizetype>(*posVersao)])
            || !mesmoValor(descricaoEsperada, linha[static_cast<qsizetype>(*posDescricao)])
            || !mesmoValor(checksumEsperado, linha[static_cast<qsizetype>(*posChecksum)])
            || !mesmoValor(sucessoEsperado, linha[static_cast<qsizetype>(*posSucesso)])) {
            return std::unexpected(preservacaoDivergente());
        }
    }
    return {};
}

} // namespace nl::foundation::sql
