// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Faixas de versões do catálogo de cópia (NL-3.1d, passo 1; DA-3.1d.4 e .10): escolha do catálogo de uma versão e validação
// do catálogo. Funções puras: não lêem banco nem montam SQL.

#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <span>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

Erro colunaCifradaRemovida()
{
    return detalhe::erroCopia("copia.coluna_cifrada_removida",
                              "coluna cifrada sairia do catálogo antes do topo, com o cofre atrasado");
}

// Faixa invertida (início depois do fim) não existe: recusa antes de qualquer outra regra.
std::expected<void, Erro> conferirFaixas(std::span<const EntradaCatalogo> catalogo)
{
    for (const EntradaCatalogo& entrada : catalogo) {
        if (entrada.versaoInicial > entrada.versaoFinal) {
            return std::unexpected(detalhe::catalogoInvalido());
        }
    }
    return {};
}

// Duas faixas da mesma tabela se cruzam quando o maior início é menor ou igual ao menor fim.
bool faixasSeCruzam(const EntradaCatalogo& a, const EntradaCatalogo& b)
{
    return detalhe::vista(a.tabela) == detalhe::vista(b.tabela)
        && std::max(a.versaoInicial, b.versaoInicial) <= std::min(a.versaoFinal, b.versaoFinal);
}

std::expected<void, Erro> conferirSobreposicao(std::span<const EntradaCatalogo> catalogo)
{
    for (std::size_t i = 0; i < catalogo.size(); ++i) {
        for (std::size_t j = i + 1; j < catalogo.size(); ++j) {
            if (faixasSeCruzam(catalogo[i], catalogo[j])) {
                return std::unexpected(detalhe::catalogoInvalido());
            }
        }
    }
    return {};
}

// Maior versão final do catálogo: o topo, até onde a cópia de hoje vai.
int topoDoCatalogo(std::span<const EntradaCatalogo> catalogo)
{
    int topo = 0;
    for (const EntradaCatalogo& entrada : catalogo) {
        topo = std::max(topo, entrada.versaoFinal);
    }
    return topo;
}

bool marcadaCifrada(const EntradaCatalogo& entrada, QByteArrayView nome)
{
    for (const ColunaCatalogo& coluna : entrada.colunas) {
        if (coluna.cifrada && detalhe::vista(coluna.nome) == detalhe::vista(nome)) {
            return true;
        }
    }
    return false;
}

// A faixa que começa logo depois da entrada da mesma tabela leva a coluna cifrada, marcada cifrada.
bool carregadaNaFaixaSeguinte(std::span<const EntradaCatalogo> catalogo, const EntradaCatalogo& entrada,
                              QByteArrayView nome)
{
    return std::any_of(catalogo.begin(), catalogo.end(), [&](const EntradaCatalogo& seguinte) {
        return detalhe::vista(seguinte.tabela) == detalhe::vista(entrada.tabela)
            && seguinte.versaoInicial == entrada.versaoFinal + 1 && marcadaCifrada(seguinte, nome);
    });
}

// Entrada que termina antes do topo: cada coluna cifrada dela tem de seguir cifrada na faixa seguinte (DA-3.1d.10).
// A conta versaoFinal + 1 só roda quando versaoFinal é menor que o topo, então não estoura o inteiro.
std::expected<void, Erro> conferirCifradaDaEntrada(std::span<const EntradaCatalogo> catalogo,
                                                   const EntradaCatalogo& entrada, int topo)
{
    if (entrada.versaoFinal >= topo) {
        return {};
    }
    for (const ColunaCatalogo& coluna : entrada.colunas) {
        if (coluna.cifrada && !carregadaNaFaixaSeguinte(catalogo, entrada, coluna.nome)) {
            return std::unexpected(colunaCifradaRemovida());
        }
    }
    return {};
}

} // namespace

std::expected<std::vector<EntradaCatalogo>, Erro> catalogoDaVersao(std::span<const EntradaCatalogo> catalogo, int versao)
{
    if (versao < 1) {
        return std::unexpected(detalhe::versaoForaDoCatalogo());
    }
    std::vector<EntradaCatalogo> daVersao;
    for (const EntradaCatalogo& entrada : catalogo) {
        if (versao >= entrada.versaoInicial && versao <= entrada.versaoFinal) {
            daVersao.push_back(entrada);
        }
    }
    if (daVersao.empty()) {
        return std::unexpected(detalhe::versaoForaDoCatalogo());
    }
    return daVersao;
}

std::expected<void, Erro> validarCatalogo(std::span<const EntradaCatalogo> catalogo)
{
    const std::expected<void, Erro> faixasCertas = conferirFaixas(catalogo);
    if (!faixasCertas) {
        return faixasCertas;
    }
    const std::expected<void, Erro> semSobreposicao = conferirSobreposicao(catalogo);
    if (!semSobreposicao) {
        return semSobreposicao;
    }
    const int topo = topoDoCatalogo(catalogo);
    for (const EntradaCatalogo& entrada : catalogo) {
        const std::expected<void, Erro> cifradaFica = conferirCifradaDaEntrada(catalogo, entrada, topo);
        if (!cifradaFica) {
            return cifradaFica;
        }
    }
    return {};
}

} // namespace nl::foundation::sql
