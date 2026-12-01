// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Estado do banco (NL-3.1d, passo 3, assunto: estado; DA-3.1d.11, .16 e .17, seção 2.4 da ordem). Função pura: as tabelas,
// as marcas e o catálogo chegam lidos. Nenhuma regra apaga nada: a recusa não carrega ação.

#include "estado_migracao.h"

#include <QByteArray>

#include <algorithm>
#include <set>
#include <string>

namespace nl::mid::persistencia {

namespace {

namespace sql = nl::foundation::sql;

// Códigos e textos fixos (NF-18: sem nome, caminho, instante ou valor).
nl::base::Erro estadoInconsistente()
{
    return nl::base::Erro{"migracao.estado_inconsistente", std::nullopt,
                          "o estado do banco não corresponde a nenhum ponto da migração; nada foi apagado"};
}

nl::base::Erro anteriorAlheio()
{
    return nl::base::Erro{"migracao.anterior_alheio", std::nullopt,
                          "há tabelas com o prefixo reservado do anterior que não são desta instalação; nada foi apagado"};
}

nl::base::Erro schemaMaisNovo()
{
    return nl::base::Erro{"copia.schema_mais_novo", std::nullopt, "schema do banco mais novo que o catálogo deste app"};
}

// Marca completa: todos os campos da troca presentes (DA-3.1d.17). Campo vazio é estado inconsistente.
bool marcaCompleta(const MarcaDoAnterior& marca)
{
    return marca.dona && marca.versaoAnterior && marca.versaoNova && marca.troca && marca.nomeDaCopia;
}

// Situação de um lugar (seção 2.4, regra 2). prefixo é nl_ant_ ou nl_ant2_; a marca do lugar é prefixo + "marca".
std::expected<SituacaoDoLugar, nl::base::Erro> avaliaLugar(const EntradaDoEstado& entrada, QByteArrayView prefixo,
                                                           const std::optional<MarcaDoAnterior>& marcaDoLugar)
{
    const QByteArray nomeDaMarca = QByteArray(prefixo) + "marca";
    std::set<QByteArray> tabelasDeLugar;
    bool temMarcaNoBanco = false;
    for (const QByteArray& tabela : entrada.tabelasDoReal) {
        if (tabela == nomeDaMarca) {
            temMarcaNoBanco = true;
        } else if (tabela.startsWith(prefixo)) {
            tabelasDeLugar.insert(tabela);
        }
    }

    // Sem a tabela-marca no banco: a marca lida sem a tabela recusa; tabelas do prefixo recusam; sem nada, livre.
    if (!temMarcaNoBanco) {
        if (marcaDoLugar) {
            return std::unexpected(estadoInconsistente());
        }
        if (!tabelasDeLugar.empty()) {
            return std::unexpected(anteriorAlheio());
        }
        return SituacaoDoLugar::Livre;
    }

    // Com a tabela-marca: sem linha, ou com campo vazio, recusa.
    if (!marcaDoLugar || !marcaCompleta(*marcaDoLugar)) {
        return std::unexpected(estadoInconsistente());
    }
    const MarcaDoAnterior& marca = *marcaDoLugar;

    // Dona de outro banco: a marca não é desta instalação (DA-3.1d.11, D16).
    if (*marca.dona != QByteArray(entrada.bancoDaConexao)) {
        return std::unexpected(anteriorAlheio());
    }

    // k fora de 1 a N-1, ou versão sem catálogo: recusa antes de comparar as tabelas.
    const int k = *marca.versaoAnterior;
    const int n = *marca.versaoNova;
    if (k < 1 || k >= n) {
        return std::unexpected(estadoInconsistente());
    }
    const std::expected<std::vector<sql::EntradaCatalogo>, nl::base::Erro> cat =
        sql::catalogoDaVersao(entrada.catalogo, k);
    if (!cat) {
        return std::unexpected(estadoInconsistente());
    }

    // O esperado é o prefixo mais cada tabela de cat(k). Tabela de lugar fora do esperado é anterior alheio.
    std::set<QByteArray> esperado;
    for (const sql::EntradaCatalogo& entradaDeCat : *cat) {
        esperado.insert(QByteArray(prefixo) + QByteArray(entradaDeCat.tabela));
    }
    for (const QByteArray& tabela : tabelasDeLugar) {
        if (!esperado.contains(tabela)) {
            return std::unexpected(anteriorAlheio());
        }
    }

    // Igual ao esperado: a situação segue o resultado da conferência pós-troca.
    if (tabelasDeLugar == esperado) {
        switch (marca.resultado) {
        case ResultadoPosTroca::SemResultado:
            return SituacaoDoLugar::AConferir;
        case ResultadoPosTroca::Aprovada:
            return SituacaoDoLugar::Guardado;
        case ResultadoPosTroca::Retido:
            return SituacaoDoLugar::Retido;
        }
    }

    // Subconjunto próprio (a limpeza morreu no meio; a marca sai por último): só com aprovação.
    if (marca.resultado == ResultadoPosTroca::Aprovada) {
        return SituacaoDoLugar::LimpezaInterrompida;
    }
    return std::unexpected(estadoInconsistente());
}

} // namespace

std::expected<EstadoDoBanco, nl::base::Erro> estadoDoBanco(const EntradaDoEstado& entrada)
{
    // Regra 1: schema do real mais novo que o binário, sem olhar mais nada.
    if (entrada.versaoDoReal > entrada.versaoDoBinario) {
        return std::unexpected(schemaMaisNovo());
    }

    // Regra 2: cada lugar, na ordem de prefixo (primeiro e depois segundo).
    const std::expected<SituacaoDoLugar, nl::base::Erro> primeiro =
        avaliaLugar(entrada, NL_PREFIXO_DO_ANTERIOR, entrada.marcaPrimeiro);
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const std::expected<SituacaoDoLugar, nl::base::Erro> segundo =
        avaliaLugar(entrada, NL_PREFIXO_DO_ANTERIOR2, entrada.marcaSegundo);
    if (!segundo) {
        return std::unexpected(segundo.error());
    }

    // Regra 3: toda N de marca é menor ou igual à versão do real (DA-3.1d.18: a igualdade não é exigida).
    for (const std::optional<MarcaDoAnterior>* marca : {&entrada.marcaPrimeiro, &entrada.marcaSegundo}) {
        if (*marca && (*marca)->versaoNova && *(*marca)->versaoNova > entrada.versaoDoReal) {
            return std::unexpected(estadoInconsistente());
        }
    }

    // Regra 4: duas marcas têm troca diferente, e o k da mais recente cobre o N da mais antiga.
    if (entrada.marcaPrimeiro && entrada.marcaSegundo) {
        const MarcaDoAnterior& a = *entrada.marcaPrimeiro;
        const MarcaDoAnterior& b = *entrada.marcaSegundo;
        if (*a.troca == *b.troca) {
            return std::unexpected(estadoInconsistente());
        }
        const MarcaDoAnterior& antiga = *a.troca < *b.troca ? a : b;
        const MarcaDoAnterior& recente = *a.troca < *b.troca ? b : a;
        if (*recente.versaoAnterior < *antiga.versaoNova) {
            return std::unexpected(estadoInconsistente());
        }
    }

    // Regra 5: precisaMigrar pela versão, e o resto passa como veio.
    return EstadoDoBanco{.precisaMigrar = entrada.versaoDoReal < entrada.versaoDoBinario,
                         .restoNoTrabalho = entrada.restoNoTrabalho,
                         .primeiro = *primeiro,
                         .segundo = *segundo};
}

} // namespace nl::mid::persistencia
