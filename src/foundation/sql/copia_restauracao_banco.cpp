// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// SCHEMATA, inserção por página, atualização da nl_migracao e trava nomeada da cópia (NL-3.1c, passo 5b1, DA-3.1c.58 e
// DA-3.1c.59). Todo SQL é literal, sem aspas (consulta.h); nome, versão, checksum e valor entram por parâmetro vinculado.

#include "nl/foundation/sql/copia_banco.h"

#include "nl/foundation/sql/copia_formato.h"
#include "nl/foundation/sql/migrador.h"
#include "nl/foundation/sql/trava_migracao.h"

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

Erro leituraForaDaForma()
{
    return detalhe::erroCopia("sql.leitura", "a resposta do banco veio fora da forma esperada");
}

Erro formatoInvalido()
{
    return detalhe::erroCopia("copia.formato_invalido", "valor fora do tipo ou da forma do catálogo da cópia");
}

// Forma da linha: a quantidade de colunas que a consulta pediu.
bool formaDe(const Linha& linha, std::size_t colunas)
{
    return static_cast<std::size_t>(linha.size()) == colunas;
}

std::expected<QByteArray, Erro> textoObrigatorio(const Valor& valor)
{
    if (const auto* texto = std::get_if<QByteArray>(&valor)) {
        return *texto;
    }
    return std::unexpected(leituraForaDaForma());
}

// Vínculos de uma linha, um por coluna da entrada, pelo tipo da coluna. Quantidade errada recusa.
std::expected<std::vector<Parametro>, Erro> parametrosDaLinha(const EntradaCatalogo& entrada, const Linha& linha)
{
    if (!formaDe(linha, entrada.colunas.size())) {
        return std::unexpected(formatoInvalido());
    }
    std::vector<Parametro> parametros;
    parametros.reserve(entrada.colunas.size());
    for (std::size_t c = 0; c < entrada.colunas.size(); ++c) {
        auto parametro = detalhe::parametroDoValor(linha.at(static_cast<qsizetype>(c)), entrada.colunas[c].tipo);
        if (!parametro) {
            return std::unexpected(parametro.error());
        }
        parametros.push_back(std::move(*parametro));
    }
    return parametros;
}

} // namespace

// Uma linha do information_schema.SCHEMATA para o banco; sem linha, nullopt (o banco não existe).
std::expected<std::optional<SchemataBanco>, Erro> lerSchemata(Executor& executor, QByteArrayView nome)
{
    const std::array parametros{Parametro::texto(nome)};
    const auto linhas = executor.consultar(
        Consulta::de("SELECT DEFAULT_CHARACTER_SET_NAME, DEFAULT_COLLATION_NAME FROM information_schema.SCHEMATA "
                     "WHERE SCHEMA_NAME = ?"),
        parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    if (linhas->empty()) {
        return std::optional<SchemataBanco>{};
    }
    if (linhas->size() != 1 || !formaDe(linhas->front(), 2)) {
        return std::unexpected(leituraForaDaForma());
    }
    const auto charset = textoObrigatorio(linhas->front().at(0));
    const auto collation = textoObrigatorio(linhas->front().at(1));
    if (!charset || !collation) {
        return std::unexpected(leituraForaDaForma());
    }
    return std::optional<SchemataBanco>{SchemataBanco{*charset, *collation}};
}

// Uma transação por página, com um INSERT por linha. Erro de uma linha desfaz a página inteira.
std::expected<void, Erro> inserirPagina(Executor& executor, const EntradaCatalogo& entrada, const Linhas& linhas)
{
    return executor.transacao([&entrada, &linhas](Executor& transacao) -> std::expected<void, Erro> {
        for (const Linha& linha : linhas) {
            const auto parametros = parametrosDaLinha(entrada, linha);
            if (!parametros) {
                return std::unexpected(parametros.error());
            }
            const auto inserida = transacao.executar(entrada.insercao, *parametros);
            if (!inserida) {
                return std::unexpected(inserida.error());
            }
        }
        return {};
    });
}

// Linhas afetadas: 1 quando a versão e o checksum batem; 0 quando nenhuma linha casa.
std::expected<qint64, Erro> atualizarMigracao(Executor& executor, const AtualizacaoMigracao& atualizacao)
{
    const std::array parametros{Parametro::texto(atualizacao.descricao), Parametro::texto(atualizacao.aplicadaEm),
                                Parametro::inteiro(atualizacao.versao), Parametro::bytes(atualizacao.checksum)};
    return executor.executar(
        Consulta::de("UPDATE nl_migracao SET descricao = ?, aplicada_em = CAST(? AS DATETIME(6)) "
                     "WHERE versao = ? AND checksum = ?"),
        parametros);
}

// GET_LOCK com o nome da cópia e a espera do migrador; a resposta passa pela mesma regra da trava da base.
std::expected<void, Erro> tomarTravaNomeada(Executor& executor, QByteArrayView nome)
{
    const std::array parametros{Parametro::texto(nome), Parametro::inteiro(kEsperaDaTravaSegundos)};
    const auto linhas = executor.consultar(Consulta::de("SELECT GET_LOCK(?, ?)"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return detalhe::respostaDaTrava(*linhas);
}

// RELEASE_LOCK: só a resposta 1 é soltura; a regra é a da respostaDaSoltura (trava_migracao.h), e as outras viram falha.
std::expected<void, Erro> soltarTravaNomeada(Executor& executor, QByteArrayView nome)
{
    const std::array parametros{Parametro::texto(nome)};
    const auto linhas = executor.consultar(Consulta::de("SELECT RELEASE_LOCK(?)"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return detalhe::respostaDaSoltura(*linhas);
}

// IS_USED_LOCK da trava nomeada igual ao CONNECTION_ID() desta sessão; a resposta passa por respostaDaPosse.
std::expected<bool, Erro> posseDaTravaNomeada(Executor& executor, QByteArrayView nome)
{
    const std::array parametros{Parametro::texto(nome)};
    const auto linhas = executor.consultar(Consulta::de("SELECT IS_USED_LOCK(?) = CONNECTION_ID()"), parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    return detalhe::respostaDaPosse(*linhas);
}

} // namespace nl::foundation::sql
