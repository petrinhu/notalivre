// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Conjunto explícito do anterior conhecido (NL-3.1d, passo 1; DA-3.1d.16): as tabelas da versão k do catálogo com o prefixo
// do lugar, mais a marca. Nunca se deduz só pelo prefixo: o conjunto é conferido contra o banco nos dois sentidos.
// Função pura: as tabelas do banco chegam prontas.

#include "nl/foundation/sql/copia_catalogo.h"

#include <QByteArray>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <span>
#include <string_view>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

constexpr std::string_view kPrefixoPrimeiro = NL_PREFIXO_DO_ANTERIOR;
constexpr std::string_view kPrefixoSegundo = NL_PREFIXO_DO_ANTERIOR2;
constexpr std::string_view kSufixoDaMarca = "marca";

Erro estruturaDivergente()
{
    return detalhe::erroCopia("copia.estrutura_divergente", "anterior conhecido diverge do banco real");
}

std::string_view prefixoDo(LugarAnterior lugar)
{
    return lugar == LugarAnterior::Primeiro ? kPrefixoPrimeiro : kPrefixoSegundo;
}

// Nome da tabela no lugar: o prefixo mais o nome do catálogo, ou o sufixo da marca.
QByteArray noLugar(std::string_view prefixo, std::string_view nome)
{
    QByteArray resultado(prefixo.data(), static_cast<qsizetype>(prefixo.size()));
    resultado.append(nome.data(), static_cast<qsizetype>(nome.size()));
    return resultado;
}

// Conjunto contra as tabelas do banco: nenhuma tabela com o prefixo fica de fora do conjunto (sobra), e nenhum nome do
// conjunto deixa de estar no banco (falta).
bool conjuntoBateComOBanco(std::span<const QByteArray> tabelasDoBanco, std::span<const QByteArray> conjunto,
                           std::string_view prefixo)
{
    for (const QByteArray& tabela : tabelasDoBanco) {
        const bool noLugarDoAnterior = detalhe::depoisDe(detalhe::vista(tabela), prefixo).has_value();
        if (noLugarDoAnterior && !detalhe::contemNome(conjunto, detalhe::vista(tabela))) {
            return false;
        }
    }
    for (const QByteArray& nome : conjunto) {
        if (!detalhe::contemNome(tabelasDoBanco, detalhe::vista(nome))) {
            return false;
        }
    }
    return true;
}

} // namespace

std::expected<std::vector<QByteArray>, Erro> conjuntoDoAnteriorConhecido(QByteArrayView dona,
                                                                         QByteArrayView bancoDaConexao, int versao,
                                                                         LugarAnterior lugar,
                                                                         std::span<const QByteArray> tabelasDoBanco,
                                                                         std::span<const EntradaCatalogo> catalogo)
{
    if (detalhe::vista(dona) != detalhe::vista(bancoDaConexao)) {
        return std::unexpected(estruturaDivergente());
    }
    const auto daVersao = catalogoDaVersao(catalogo, versao);
    if (!daVersao) {
        return std::unexpected(estruturaDivergente());
    }
    const std::string_view prefixo = prefixoDo(lugar);
    std::vector<QByteArray> conjunto;
    for (const EntradaCatalogo& entrada : *daVersao) {
        conjunto.push_back(noLugar(prefixo, detalhe::vista(entrada.tabela)));
    }
    conjunto.push_back(noLugar(prefixo, kSufixoDaMarca));
    if (!conjuntoBateComOBanco(tabelasDoBanco, conjunto, prefixo)) {
        return std::unexpected(estruturaDivergente());
    }
    return conjunto;
}

} // namespace nl::foundation::sql
