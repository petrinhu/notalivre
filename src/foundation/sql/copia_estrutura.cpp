// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Comparação de estrutura entre o banco real e o temporário (NL-3.1c, passo 2; DA-3.1c.24). Função pura: as duas leituras
// chegam prontas, e a comparação não olha CREATE_OPTIONS, para a cifra da NL-3.6 não divergir antes de existir.

#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

Erro estruturaDivergente()
{
    return detalhe::erroCopia("copia.estrutura_divergente", "estrutura do banco temporário diverge do banco real");
}

bool colunasIguais(const TabelaBanco& real, const TabelaBanco& temporario)
{
    if (real.colunas.size() != temporario.colunas.size()) {
        return false;
    }
    for (std::size_t i = 0; i < real.colunas.size(); ++i) {
        const ColunaBanco& a = real.colunas[i];
        const ColunaBanco& b = temporario.colunas[i];
        if (a.nome != b.nome || a.tipoSql != b.tipoSql || a.anulavel != b.anulavel || a.padrao != b.padrao
            || a.charset != b.charset || a.collation != b.collation) {
            return false;
        }
    }
    return true;
}

// Índices ordenados pelo nome: a comparação não depende da ordem em que o servidor os devolve.
std::vector<const IndiceBanco*> indicesOrdenados(const TabelaBanco& tabela)
{
    std::vector<const IndiceBanco*> ordenados;
    ordenados.reserve(tabela.indices.size());
    for (const IndiceBanco& indice : tabela.indices) {
        ordenados.push_back(&indice);
    }
    std::sort(ordenados.begin(), ordenados.end(),
              [](const IndiceBanco* a, const IndiceBanco* b) { return a->nome < b->nome; });
    return ordenados;
}

bool indicesIguais(const TabelaBanco& real, const TabelaBanco& temporario)
{
    const std::vector<const IndiceBanco*> a = indicesOrdenados(real);
    const std::vector<const IndiceBanco*> b = indicesOrdenados(temporario);
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i]->nome != b[i]->nome || a[i]->colunas != b[i]->colunas || a[i]->unico != b[i]->unico
            || a[i]->primario != b[i]->primario) {
            return false;
        }
    }
    return true;
}

bool tabelasIguais(const TabelaBanco& real, const TabelaBanco& temporario)
{
    return real.visao == temporario.visao && colunasIguais(real, temporario) && indicesIguais(real, temporario);
}

} // namespace

std::expected<void, Erro> compararEstrutura(const std::vector<TabelaBanco>& real,
                                            const std::vector<TabelaBanco>& temporario,
                                            const QByteArray& tabelaMarca,
                                            std::span<const QByteArray> anteriorConhecido)
{
    std::vector<const TabelaBanco*> restantes;
    for (const TabelaBanco& tabela : temporario) {
        if (tabela.nome != tabelaMarca) {
            restantes.push_back(&tabela);
        }
    }
    // DA-3.1d.16: o anterior conhecido sai só do lado real; o temporário não tem esses nomes e a conta vale sem eles.
    std::size_t reaisSemConjunto = 0;
    for (const TabelaBanco& tabela : real) {
        if (!detalhe::contemNome(anteriorConhecido, detalhe::vista(tabela.nome))) {
            ++reaisSemConjunto;
        }
    }
    if (restantes.size() != reaisSemConjunto) {
        return std::unexpected(estruturaDivergente());
    }
    for (const TabelaBanco& tabelaReal : real) {
        if (detalhe::contemNome(anteriorConhecido, detalhe::vista(tabelaReal.nome))) {
            continue;
        }
        const auto encontrada = std::find_if(restantes.begin(), restantes.end(),
                                             [&tabelaReal](const TabelaBanco* candidata) {
                                                 return candidata->nome == tabelaReal.nome;
                                             });
        if (encontrada == restantes.end() || !tabelasIguais(tabelaReal, **encontrada)) {
            return std::unexpected(estruturaDivergente());
        }
    }
    return {};
}

} // namespace nl::foundation::sql
