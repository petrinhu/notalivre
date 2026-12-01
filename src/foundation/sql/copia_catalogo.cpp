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

Erro versaoForaDoCatalogo()
{
    return detalhe::erroCopia("copia.versao_fora_do_catalogo", "versão do schema sem entrada no catálogo de cópia");
}

Erro catalogoInvalido()
{
    return detalhe::erroCopia("copia.catalogo_invalido", "catálogo de cópia inválido, com faixas de uma tabela sobrepostas");
}

Erro colunaCifradaRemovida()
{
    return detalhe::erroCopia("copia.coluna_cifrada_removida",
                              "coluna cifrada sairia do catálogo antes do topo, com o cofre atrasado");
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
                return std::unexpected(catalogoInvalido());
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
    if (banco.gatilhos > 0 || banco.rotinas > 0 || banco.eventos > 0) {
        return std::unexpected(objetoNaoSuportado());
    }
    std::vector<std::size_t> posicoes;
    for (const TabelaBanco& tabela : banco.tabelas) {
        if (tabela.visao || tabela.chaveEstrangeira || tabela.autoIncremento || chavePrimariaDo(tabela) == nullptr) {
            return std::unexpected(objetoNaoSuportado());
        }
        if (detalhe::contemNome(anteriorConhecido, detalhe::vista(tabela.nome))) {
            // DA-3.1d.16: o anterior conhecido sai da conferência de catálogo e de colunas; a de objeto (acima) vale para ele.
            continue;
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
    if (versao < 1) {
        return std::unexpected(versaoForaDoCatalogo());
    }
    std::vector<EntradaCatalogo> daVersao;
    for (const EntradaCatalogo& entrada : catalogo) {
        if (versao >= entrada.versaoInicial && versao <= entrada.versaoFinal) {
            daVersao.push_back(entrada);
        }
    }
    if (daVersao.empty()) {
        return std::unexpected(versaoForaDoCatalogo());
    }
    return daVersao;
}

std::expected<void, Erro> validarCatalogo(std::span<const EntradaCatalogo> catalogo)
{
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
