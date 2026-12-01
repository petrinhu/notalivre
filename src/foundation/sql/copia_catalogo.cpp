// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Completude do banco frente ao catálogo de cópia (NL-3.1c, passo 2): decisão pura sobre descrições já lidas. Não lê o
// information_schema; isso é do passo 5.

#include "nl/foundation/sql/copia_catalogo.h"

#include <QByteArray>
#include <QByteArrayView>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

// Esboço do R: toda função nova recusa com este código até o G. Código estável, sem nome nem valor (NF-18).
Erro naoImplementado()
{
    return detalhe::erroCopia("copia.nao_implementado", "função da cópia ainda não implementada");
}

Erro objetoNaoSuportado()
{
    return detalhe::erroCopia("copia.objeto_nao_suportado", "objeto do banco que a cópia não sabe levar");
}

Erro tabelaForaDoCatalogo()
{
    return detalhe::erroCopia("copia.tabela_fora_do_catalogo", "tabela do banco fora do catálogo de cópia");
}

Erro colunaDivergente()
{
    return detalhe::erroCopia("copia.coluna_divergente", "coluna do banco diverge do catálogo de cópia");
}

Erro tipoNaoSuportado()
{
    return detalhe::erroCopia("copia.tipo_nao_suportado", "tipo de coluna fora da lista da cópia");
}

Erro entradaAusenteNoBanco()
{
    return detalhe::erroCopia("copia.estrutura_divergente", "tabela do catálogo de cópia ausente no banco");
}

bool mesmoTexto(QByteArrayView esquerdo, QByteArrayView direito)
{
    return std::string_view(esquerdo.data(), static_cast<std::size_t>(esquerdo.size()))
        == std::string_view(direito.data(), static_cast<std::size_t>(direito.size()));
}

std::optional<std::size_t> posicaoNoCatalogo(std::span<const EntradaCatalogo> catalogo, const QByteArray& tabela)
{
    for (std::size_t posicao = 0; posicao < catalogo.size(); ++posicao) {
        if (mesmoTexto(catalogo[posicao].tabela, tabela)) {
            return posicao;
        }
    }
    return std::nullopt;
}

const IndiceBanco* chavePrimariaDo(const TabelaBanco& tabela)
{
    for (const IndiceBanco& indice : tabela.indices) {
        if (indice.primario) {
            return &indice;
        }
    }
    return nullptr;
}

// A chave primária do banco tem de ser a do catálogo, coluna por coluna e na mesma ordem.
std::expected<void, Erro> conferirChave(const EntradaCatalogo& entrada, const TabelaBanco& tabela)
{
    const IndiceBanco* primario = chavePrimariaDo(tabela);
    if (primario == nullptr) {
        return std::unexpected(objetoNaoSuportado());
    }
    if (primario->colunas.size() != entrada.chavePrimaria.size()) {
        return std::unexpected(colunaDivergente());
    }
    for (std::size_t i = 0; i < entrada.chavePrimaria.size(); ++i) {
        if (!mesmoTexto(entrada.chavePrimaria[i], primario->colunas[i])) {
            return std::unexpected(colunaDivergente());
        }
    }
    return {};
}

// Colunas do banco contra as do catálogo: mesma quantidade, mesmo nome e mesma ordem, e tipo da cópia igual ao esperado.
std::expected<void, Erro> conferirColunas(const EntradaCatalogo& entrada, const TabelaBanco& tabela)
{
    if (tabela.colunas.size() != entrada.colunas.size()) {
        return std::unexpected(colunaDivergente());
    }
    for (std::size_t i = 0; i < entrada.colunas.size(); ++i) {
        const ColunaCatalogo& esperada = entrada.colunas[i];
        const ColunaBanco& real = tabela.colunas[i];
        if (!mesmoTexto(esperada.nome, real.nome)) {
            return std::unexpected(colunaDivergente());
        }
        const auto tipo = tipoDaColuna(real);
        if (!tipo) {
            return std::unexpected(tipo.error());
        }
        if (*tipo != esperada.tipo) {
            return std::unexpected(colunaDivergente());
        }
    }
    return conferirChave(entrada, tabela);
}

} // namespace

std::expected<TipoColunaCopia, Erro> tipoDaColuna(const ColunaBanco& coluna)
{
    const QByteArray tipo = coluna.tipoSql.toLower();
    if (tipo.contains("unsigned")) {
        return std::unexpected(tipoNaoSuportado());
    }
    const qsizetype abre = tipo.indexOf('(');
    const QByteArray base = abre < 0 ? tipo : tipo.first(abre);
    QByteArray argumentos = abre < 0 ? QByteArray() : tipo.sliced(abre + 1);
    if (argumentos.endsWith(')')) {
        argumentos.chop(1);
    }

    if (base == "tinyint" || base == "smallint" || base == "mediumint" || base == "int" || base == "bigint") {
        return TipoColunaCopia::Inteiro;
    }
    if (base == "varchar" || base == "text") {
        if (coluna.charset == "utf8mb4" && coluna.collation == "utf8mb4_bin") {
            return TipoColunaCopia::Texto;
        }
        return std::unexpected(tipoNaoSuportado());
    }
    if (base == "binary" || base == "varbinary" || base == "blob") {
        return TipoColunaCopia::Bytes;
    }
    if (base == "date" && argumentos.isEmpty()) {
        return TipoColunaCopia::Data;
    }
    if (base == "datetime" && argumentos == "6") {
        return TipoColunaCopia::Instante;
    }
    return std::unexpected(tipoNaoSuportado());
}

std::expected<std::vector<std::size_t>, Erro> conferirCompletude(std::span<const EntradaCatalogo> catalogo,
                                                                 const BancoDescrito& banco,
                                                                 std::span<const QByteArray> anteriorConhecido)
{
    static_cast<void>(anteriorConhecido);   // DA-3.1d.16: ainda sem efeito, entra no G
    if (banco.gatilhos > 0 || banco.rotinas > 0 || banco.eventos > 0) {
        return std::unexpected(objetoNaoSuportado());
    }
    std::vector<std::size_t> posicoes;
    for (const TabelaBanco& tabela : banco.tabelas) {
        if (tabela.visao || tabela.chaveEstrangeira || tabela.autoIncremento || chavePrimariaDo(tabela) == nullptr) {
            return std::unexpected(objetoNaoSuportado());
        }
        const std::optional<std::size_t> posicao = posicaoNoCatalogo(catalogo, tabela.nome);
        if (!posicao) {
            return std::unexpected(tabelaForaDoCatalogo());
        }
        const auto conferidas = conferirColunas(catalogo[*posicao], tabela);
        if (!conferidas) {
            return std::unexpected(conferidas.error());
        }
        posicoes.push_back(*posicao);
    }
    // Completude exata (DA-3.1c.46): cada entrada do catálogo tem de estar no banco. Sem isso, a geração gravaria uma cópia
    // sem a seção dessa tabela, e a restauração posicional a recusaria. Nomes de tabela são únicos no schema, então uma
    // posição não se repete e o tamanho basta para conferir a cobertura.
    if (posicoes.size() != catalogo.size()) {
        return std::unexpected(entradaAusenteNoBanco());
    }
    // Ordem do catálogo, que é a da restauração, e não a ordem em que o banco devolveu as tabelas.
    std::sort(posicoes.begin(), posicoes.end());
    return posicoes;
}

std::expected<std::vector<EntradaCatalogo>, Erro> catalogoDaVersao(std::span<const EntradaCatalogo> catalogo, int versao)
{
    static_cast<void>(catalogo);
    static_cast<void>(versao);
    return std::unexpected(naoImplementado());
}

std::expected<void, Erro> validarCatalogo(std::span<const EntradaCatalogo> catalogo)
{
    static_cast<void>(catalogo);
    return std::unexpected(naoImplementado());
}

std::expected<Ddl, Erro> literalDaTroca(std::span<const LiteralDaTroca> literais, ParVersoes par, LugarAnterior lugar,
                                        BancoDeTrabalho banco)
{
    static_cast<void>(literais);
    static_cast<void>(par);
    static_cast<void>(lugar);
    static_cast<void>(banco);
    return std::unexpected(naoImplementado());
}

std::expected<std::span<const Ddl>, Erro> literaisDoDropDoAnterior(std::span<const LiteraisDoAnterior> literais,
                                                                   int versao, LugarAnterior lugar)
{
    static_cast<void>(literais);
    static_cast<void>(versao);
    static_cast<void>(lugar);
    return std::unexpected(naoImplementado());
}

std::expected<void, Erro> conferirLiteraisDaTroca(std::span<const EntradaCatalogo> catalogo,
                                                  std::span<const LiteralDaTroca> trocas,
                                                  std::span<const LiteraisDoAnterior> drops,
                                                  const NomesDoTrabalho& nomes)
{
    static_cast<void>(catalogo);
    static_cast<void>(trocas);
    static_cast<void>(drops);
    static_cast<void>(nomes);
    return std::unexpected(naoImplementado());
}

std::expected<std::vector<QByteArray>, Erro> conjuntoDoAnteriorConhecido(QByteArrayView dona,
                                                                         QByteArrayView bancoDaConexao, int versao,
                                                                         LugarAnterior lugar,
                                                                         std::span<const QByteArray> tabelasDoBanco,
                                                                         std::span<const EntradaCatalogo> catalogo)
{
    static_cast<void>(dona);
    static_cast<void>(bancoDaConexao);
    static_cast<void>(versao);
    static_cast<void>(lugar);
    static_cast<void>(tabelasDoBanco);
    static_cast<void>(catalogo);
    return std::unexpected(naoImplementado());
}

} // namespace nl::foundation::sql
