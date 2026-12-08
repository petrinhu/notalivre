// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Plano por tabela e conferência de página da preservação (NL-3.1d, passo 2, DA-3.1d.6). Função pura: recebe o catálogo
// e as linhas já lidas, e devolve a decisão. Nenhum SQL, nenhuma conexão.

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
#include <vector>

namespace nl::foundation::sql {

namespace detalhe {

nl::base::Erro preservacaoDivergente()
{
    return erroCopia("migracao.preservacao_divergente", "a cópia migrada não preserva as linhas do banco");
}

// Mesmo valor: mesma alternativa e mesmo conteúdo. Nulo com nulo é igual; número por igualdade de inteiro, sem double.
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

} // namespace detalhe

namespace {

using nl::base::Erro;

Erro mudancaNaoSuportada()
{
    return detalhe::erroCopia("migracao.mudanca_nao_suportada",
                              "a migração muda o tipo ou a chave de uma tabela, o que esta versão não suporta");
}

// Chave primária igual nas duas versões: os mesmos nomes, na mesma ordem.
bool mesmaChave(std::span<const QByteArrayView> antiga, std::span<const QByteArrayView> nova)
{
    if (antiga.size() != nova.size()) {
        return false;
    }
    for (std::size_t i = 0; i < antiga.size(); ++i) {
        if (detalhe::vista(antiga[i]) != detalhe::vista(nova[i])) {
            return false;
        }
    }
    return true;
}

std::optional<std::size_t> posicaoDaColuna(std::span<const ColunaCatalogo> colunas, std::string_view nome)
{
    for (std::size_t i = 0; i < colunas.size(); ++i) {
        if (detalhe::vista(colunas[i].nome) == nome) {
            return i;
        }
    }
    return std::nullopt;
}

// Quantos padrões declarados casam com a tabela e a coluna. A regra exige exatamente um por coluna nova.
std::size_t padroesQueCasam(std::span<const PadraoDaColunaNova> padroes, std::string_view tabela, std::string_view coluna)
{
    std::size_t casam = 0;
    for (const PadraoDaColunaNova& padrao : padroes) {
        if (detalhe::vista(padrao.tabela) == tabela && detalhe::vista(padrao.coluna) == coluna) {
            ++casam;
        }
    }
    return casam;
}

Valor padraoDaColunaNova(std::span<const PadraoDaColunaNova> padroes, std::string_view tabela, std::string_view coluna)
{
    for (const PadraoDaColunaNova& padrao : padroes) {
        if (detalhe::vista(padrao.tabela) == tabela && detalhe::vista(padrao.coluna) == coluna) {
            return padrao.padrao;
        }
    }
    return Valor(Nulo{});
}

// Regra de uma tabela que só existe em N: a página do temporário tem de estar vazia.
PreservacaoDaTabela regraSoEmN(const EntradaCatalogo& nova)
{
    PreservacaoDaTabela regra;
    regra.tabela = nova.tabela.toByteArray();
    regra.comparacao = ComparacaoDaTabela::SoEmN;
    regra.colunasEmK = 0;
    regra.origem.assign(nova.colunas.size(), std::nullopt);
    regra.padrao.assign(nova.colunas.size(), Valor(Nulo{}));
    return regra;
}

} // namespace

std::expected<std::vector<PreservacaoDaTabela>, Erro> planoDePreservacao(
    std::span<const EntradaCatalogo> catalogo, ParVersoes par, std::span<const PadraoDaColunaNova> padroes)
{
    const auto catalogoAnterior = catalogoDaVersao(catalogo, par.versaoAnterior);
    if (!catalogoAnterior) {
        return std::unexpected(catalogoAnterior.error());
    }
    const auto catalogoNovo = catalogoDaVersao(catalogo, par.versaoNova);
    if (!catalogoNovo) {
        return std::unexpected(catalogoNovo.error());
    }

    const std::string_view tabelaDaMigracao = detalhe::vista(entradaMigracoes().tabela);
    std::vector<PreservacaoDaTabela> plano;
    std::size_t colunasComPadrao = 0;

    for (const EntradaCatalogo& nova : *catalogoNovo) {
        if (detalhe::vista(nova.tabela) == tabelaDaMigracao) {
            continue;   // a nl_migracao tem regra própria (conferirNlMigracaoPreservada)
        }
        const EntradaCatalogo* antiga = nullptr;
        for (const EntradaCatalogo& candidata : *catalogoAnterior) {
            if (detalhe::vista(candidata.tabela) == detalhe::vista(nova.tabela)) {
                antiga = &candidata;
                break;
            }
        }
        if (antiga == nullptr) {
            plano.push_back(regraSoEmN(nova));
            continue;
        }
        if (!mesmaChave(antiga->chavePrimaria, nova.chavePrimaria)) {
            return std::unexpected(mudancaNaoSuportada());
        }

        PreservacaoDaTabela regra;
        regra.tabela = nova.tabela.toByteArray();
        regra.comparacao = ComparacaoDaTabela::EmKEEmN;
        regra.colunasEmK = static_cast<qsizetype>(antiga->colunas.size());
        for (const ColunaCatalogo& coluna : nova.colunas) {
            const std::string_view nome = detalhe::vista(coluna.nome);
            const std::optional<std::size_t> posicaoEmK = posicaoDaColuna(antiga->colunas, nome);
            if (posicaoEmK) {
                if (antiga->colunas[*posicaoEmK].tipo != coluna.tipo) {
                    return std::unexpected(mudancaNaoSuportada());
                }
                regra.origem.emplace_back(static_cast<qsizetype>(*posicaoEmK));
                regra.padrao.emplace_back(Nulo{});
                continue;
            }
            if (padroesQueCasam(padroes, detalhe::vista(nova.tabela), nome) != 1) {
                return std::unexpected(detalhe::catalogoInvalido());
            }
            regra.origem.push_back(std::nullopt);
            regra.padrao.push_back(padraoDaColunaNova(padroes, detalhe::vista(nova.tabela), nome));
            ++colunasComPadrao;
        }
        plano.push_back(std::move(regra));
    }

    // Padrão que sobra (tabela ou coluna que não é nova em uma tabela de k e N) recusa, como o repetido.
    if (padroes.size() != colunasComPadrao) {
        return std::unexpected(detalhe::catalogoInvalido());
    }
    return plano;
}

std::expected<void, Erro> conferirPaginaPreservada(const PreservacaoDaTabela& regra, const Linhas& real, const Linhas& temporario)
{
    if (regra.comparacao == ComparacaoDaTabela::SoEmN && !temporario.isEmpty()) {
        return std::unexpected(detalhe::preservacaoDivergente());
    }
    if (real.size() != temporario.size()) {
        return std::unexpected(detalhe::preservacaoDivergente());
    }
    const qsizetype colunasDeN = static_cast<qsizetype>(regra.origem.size());
    for (qsizetype i = 0; i < real.size(); ++i) {
        if (real[i].size() != regra.colunasEmK) {
            return std::unexpected(detalhe::preservacaoDivergente());
        }
        if (temporario[i].size() != colunasDeN) {
            return std::unexpected(detalhe::preservacaoDivergente());
        }
        for (qsizetype j = 0; j < colunasDeN; ++j) {
            const auto indice = static_cast<std::size_t>(j);
            const std::optional<qsizetype>& origem = regra.origem[indice];
            const Valor& esperado = origem ? real[i][*origem] : regra.padrao[indice];
            if (!detalhe::mesmoValor(esperado, temporario[i][j])) {
                return std::unexpected(detalhe::preservacaoDivergente());
            }
        }
    }
    return {};
}

} // namespace nl::foundation::sql
