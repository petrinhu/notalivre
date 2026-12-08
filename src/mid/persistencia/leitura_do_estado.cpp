// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura do estado de antes e plano da migração (NL-3.1d, 7b, E1 e decisão 6): movidos de migracao_banco.cpp sem mudar texto.
// Compartilhados pela migração e pela retenção na abertura (L-17).

#include "leitura_do_estado.h"

#include "banco_temporario.h"
#include "entrada_do_estado.h"
#include "preservacao_do_temporario.h"

#include <QByteArray>

#include <algorithm>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

RecusaDaMigracao recusaDe(const nl::base::Erro& erro)
{
    return RecusaDaMigracao{erro, std::nullopt};
}

namespace {

// Resto do banco de trabalho: verdadeiro se algum dos dois nomes tem tabela da cópia a apagar (passo 4).
Passo<bool> restoNoTrabalho(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    const auto primeiro = operacoes.consulta.lerTemporario(BancoReservado::Primeiro);
    if (!primeiro) {
        return std::unexpected(recusaDe(primeiro.error()));
    }
    const auto segundo = operacoes.consulta.lerTemporario(BancoReservado::Segundo);
    if (!segundo) {
        return std::unexpected(recusaDe(segundo.error()));
    }
    const std::vector<QByteArray> nomes = nomesDasTabelas(produto);
    return decidirResto(*primeiro, nomes) == DecisaoDoResto::ApagarTabelas
           || decidirResto(*segundo, nomes) == DecisaoDoResto::ApagarTabelas;
}

// Marca de um lugar: só é lida quando a tabela-marca existe no banco real (passo 4).
Passo<std::optional<MarcaDoAnterior>> lerMarcaDoLugar(OperacoesDaMigracao& operacoes, sql::LugarAnterior lugar,
                                                      const QByteArray& nomeDaTabela,
                                                      const std::vector<QByteArray>& tabelasDoReal)
{
    if (std::find(tabelasDoReal.begin(), tabelasDoReal.end(), nomeDaTabela) == tabelasDoReal.end()) {
        return std::optional<MarcaDoAnterior>{};
    }
    const auto linhas = operacoes.estado.lerMarca(lugar);
    if (!linhas) {
        return std::unexpected(recusaDe(linhas.error()));
    }
    const auto marca = marcaDaLinha(*linhas);
    if (!marca) {
        return std::unexpected(recusaDe(marca.error()));
    }
    return *marca;
}

// Versão do real (k, pelas migrações do banco) e os nomes das tabelas do real. Mesma ordem de leitura de antes.
struct LeituraDoReal {
    int versaoDoReal = 0;
    std::vector<QByteArray> tabelasDoReal;
};

// Lê as migrações da origem, confere contra o catálogo do produto (dá k) e descreve as tabelas do real.
Passo<LeituraDoReal> lerVersaoETabelasDoReal(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    const auto linhasDaOrigem = operacoes.origem.lerMigracoesOrigem();
    if (!linhasDaOrigem) {
        return std::unexpected(recusaDe(linhasDaOrigem.error()));
    }
    const auto migracoes = sql::migracoesDoBanco(*linhasDaOrigem, produto.migracoes);
    if (!migracoes) {
        return std::unexpected(recusaDe(migracoes.error()));
    }
    const auto descrito = operacoes.origem.descreverOrigem();
    if (!descrito) {
        return std::unexpected(recusaDe(descrito.error()));
    }
    LeituraDoReal leitura;
    leitura.versaoDoReal = static_cast<int>(migracoes->size());
    leitura.tabelasDoReal.reserve(descrito->tabelas.size());
    for (const sql::TabelaBanco& tabela : descrito->tabelas) {
        leitura.tabelasDoReal.push_back(tabela.nome);
    }
    return leitura;
}

// Lê a marca de cada lugar, na ordem primeiro e depois segundo, só onde a tabela-marca existe.
Passo<MarcasDosLugares> lerMarcasDosLugares(OperacoesDaMigracao& operacoes, const std::vector<QByteArray>& tabelasDoReal)
{
    const QByteArray marcaPrimeiro(NL_PREFIXO_DO_ANTERIOR "marca");
    const QByteArray marcaSegundo(NL_PREFIXO_DO_ANTERIOR2 "marca");
    const auto primeiro = lerMarcaDoLugar(operacoes, sql::LugarAnterior::Primeiro, marcaPrimeiro, tabelasDoReal);
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const auto segundo = lerMarcaDoLugar(operacoes, sql::LugarAnterior::Segundo, marcaSegundo, tabelasDoReal);
    if (!segundo) {
        return std::unexpected(segundo.error());
    }
    return MarcasDosLugares{*primeiro, *segundo};
}

// Monta a EntradaDoEstado com o que foi lido e chama estadoDoBanco: a decisão de antes, sem nenhuma leitura nova.
Passo<EstadoDeAntes> decidirEstadoDeAntes(const CatalogoDeCopia& produto, const QByteArray& banco,
                                          const LeituraDoReal& leitura, const MarcasDosLugares& marcas,
                                          bool restoNoTrabalhoLido)
{
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    EntradaDoEstado entrada;
    entrada.bancoDaConexao = banco;
    entrada.versaoDoReal = leitura.versaoDoReal;
    entrada.versaoDoBinario = static_cast<int>(produto.migracoes.size());
    entrada.tabelasDoReal = std::span<const QByteArray>(leitura.tabelasDoReal);
    entrada.marcaPrimeiro = marcas.primeiro;
    entrada.marcaSegundo = marcas.segundo;
    entrada.restoNoTrabalho = restoNoTrabalhoLido;
    entrada.catalogo = std::span<const sql::EntradaCatalogo>(entradas);
    const auto estado = estadoDoBanco(entrada);
    if (!estado) {
        return std::unexpected(recusaDe(estado.error()));
    }
    EstadoDeAntes antes;
    antes.estado = *estado;
    antes.versaoDoReal = leitura.versaoDoReal;
    antes.marcaPrimeiro = marcas.primeiro;
    antes.marcaSegundo = marcas.segundo;
    antes.tabelasDoReal = leitura.tabelasDoReal;
    return antes;
}

} // namespace

// Ordem 3.9, item 1: a lista de tabelas é relida antes das marcas. Com a lista do início, o lugar limpo nesta abertura teria a
// tabela-marca já apagada e não leria a marca.
Passo<MarcasDosLugares> relerMarcasDosLugares(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto)
{
    const auto leitura = lerVersaoETabelasDoReal(operacoes, produto);
    if (!leitura) {
        return std::unexpected(leitura.error());
    }
    return lerMarcasDosLugares(operacoes, leitura->tabelasDoReal);
}

// Estado de antes, na ordem do plano: migrações e tabelas, marcas, resto do trabalho e, por último, a decisão do estado.
Passo<EstadoDeAntes> lerEstadoDeAntes(OperacoesDaMigracao& operacoes, const CatalogoDeCopia& produto,
                                      const QByteArray& banco, EventoDaMigracao& evento)
{
    const auto leitura = lerVersaoETabelasDoReal(operacoes, produto);
    if (!leitura) {
        return std::unexpected(leitura.error());
    }
    // k entra no evento logo depois da leitura, mesmo que as leituras seguintes recusem (6c4, "as lidas").
    evento.versaoAnterior = leitura->versaoDoReal;
    const auto marcas = lerMarcasDosLugares(operacoes, leitura->tabelasDoReal);
    if (!marcas) {
        return std::unexpected(marcas.error());
    }
    const auto resto = restoNoTrabalho(operacoes, produto);
    if (!resto) {
        return std::unexpected(resto.error());
    }
    return decidirEstadoDeAntes(produto, banco, *leitura, *marcas, *resto);
}

// Passo 5c (NL-3.1d, 6b2, DA-3.1d.6; 6c1, DA-3.1d.7): o plano de preservação do par (k, N) e o literal do RENAME do par nos
// dois bancos de trabalho, antes de qualquer P1, arquivo ou DDL. A Foundation recusa a mudança que não se preserva
// (migracao.mudanca_nao_suportada), o catálogo que não confere (copia.catalogo_invalido) e o par sem literal
// (copia.par_fora_do_catalogo).
Passo<PlanoDaMigracao> planoDaMigracao(const CatalogoDeCopia& produto, int versaoK, const CatalogoDeCopia& catalogoK,
                                       sql::LugarAnterior lugar)
{
    const int versaoN = static_cast<int>(produto.migracoes.size());
    auto catalogoN = catalogoDeCopiaDaVersao(produto, versaoN);
    if (!catalogoN) {
        return std::unexpected(recusaDe(catalogoN.error()));
    }
    const nl::foundation::sql::ParVersoes par{versaoK, versaoN};
    const std::vector<sql::EntradaCatalogo> entradas = entradasDoCatalogo(produto);
    auto regras = sql::planoDePreservacao(entradas, par, produto.padroesDasColunasNovas);
    if (!regras) {
        return std::unexpected(recusaDe(regras.error()));
    }
    auto primeiro = sql::literalDaTroca(produto.trocas, par, lugar, sql::BancoDeTrabalho::Primeiro);
    if (!primeiro) {
        return std::unexpected(recusaDe(primeiro.error()));
    }
    auto segundo = sql::literalDaTroca(produto.trocas, par, lugar, sql::BancoDeTrabalho::Segundo);
    if (!segundo) {
        return std::unexpected(recusaDe(segundo.error()));
    }
    return PlanoDaMigracao{par,
                           std::move(*regras),
                           catalogoK,
                           std::move(*catalogoN),
                           lugar,
                           std::move(*primeiro),
                           std::move(*segundo)};
}

} // namespace nl::mid::persistencia
