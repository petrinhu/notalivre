// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leituras do banco real e trava da base da cópia (NL-3.1c, passo 5b1, DA-3.1c.58 e DA-3.1c.59). Todo SQL é literal, sem
// aspas (consulta.h), e nome, versão e valor entram por parâmetro vinculado. Resposta fora da forma é sql.leitura; erro do
// Executor volta como veio.

// trava_da_base.h vem antes de copia_banco.h: a chamada não qualificada dentro de TravaDaBase, com um Executor de sql,
// acharia a função pública de mesmo nome por ADL e ficaria ambígua. A função pública chama detalhe:: de forma qualificada.
#include "nl/foundation/sql/trava_da_base.h"

#include "nl/foundation/sql/copia_banco.h"
#include "nl/foundation/sql/copia_formato.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

constexpr QByteArrayView kTabelaBase = "BASE TABLE";
constexpr QByteArrayView kPrimario = "PRIMARY";
constexpr QByteArrayView kSim = "YES";

Erro leituraForaDaForma()
{
    return detalhe::erroCopia("sql.leitura", "a resposta do banco veio fora da forma esperada");
}

Erro formatoInvalido()
{
    return detalhe::erroCopia("copia.formato_invalido", "valor fora do tipo ou da forma do catálogo da cópia");
}

Erro indiceComExpressao()
{
    return detalhe::erroCopia("copia.objeto_nao_suportado", "índice com expressão não é suportado pela cópia");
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

// Texto que pode ser nulo: o nulo do servidor volta como nullopt.
std::expected<std::optional<QByteArray>, Erro> textoAnulavel(const Valor& valor)
{
    if (std::holds_alternative<Nulo>(valor)) {
        return std::optional<QByteArray>{};
    }
    if (const auto* texto = std::get_if<QByteArray>(&valor)) {
        return std::optional<QByteArray>{*texto};
    }
    return std::unexpected(leituraForaDaForma());
}

std::expected<qint64, Erro> inteiroObrigatorio(const Valor& valor)
{
    if (const auto* inteiro = std::get_if<qint64>(&valor)) {
        return *inteiro;
    }
    return std::unexpected(leituraForaDaForma());
}

std::expected<int, Erro> comoInt(qint64 valor)
{
    if (valor < std::numeric_limits<int>::min() || valor > std::numeric_limits<int>::max()) {
        return std::unexpected(leituraForaDaForma());
    }
    return static_cast<int>(valor);
}

// Única célula da resposta: uma linha com uma coluna.
std::expected<const Valor*, Erro> unicaCelula(const Linhas& linhas)
{
    if (linhas.size() != 1 || !formaDe(linhas.front(), 1)) {
        return std::unexpected(leituraForaDaForma());
    }
    return &linhas.front().front();
}

std::expected<QByteArray, Erro> textoDeUmaCelula(const std::expected<Linhas, Erro>& resposta)
{
    if (!resposta) {
        return std::unexpected(resposta.error());
    }
    const auto celula = unicaCelula(*resposta);
    if (!celula) {
        return std::unexpected(celula.error());
    }
    return textoObrigatorio(**celula);
}

std::expected<qint64, Erro> contarComParametros(Executor& executor, const Consulta& consulta,
                                                std::span<const Parametro> parametros)
{
    const auto linhas = executor.consultar(consulta, parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    const auto celula = unicaCelula(*linhas);
    if (!celula) {
        return std::unexpected(celula.error());
    }
    return inteiroObrigatorio(**celula);
}

std::expected<int, Erro> contarComoInt(Executor& executor, const Consulta& consulta, std::span<const Parametro> parametros)
{
    const auto total = contarComParametros(executor, consulta, parametros);
    if (!total) {
        return std::unexpected(total.error());
    }
    return comoInt(*total);
}

// O SQLSTATE do servidor não diz se a variável existe: só o preparo e a execução recusada pedem a variável antiga.
bool variavelAusente(const Erro& erro)
{
    return erro.codigo() == "sql.preparo" || erro.codigo() == "sql.execucao";
}

TabelaBanco* tabelaDeNome(std::vector<TabelaBanco>& tabelas, const QByteArray& nome)
{
    const auto achada = std::find_if(tabelas.begin(), tabelas.end(),
                                     [&nome](const TabelaBanco& tabela) { return tabela.nome == nome; });
    return achada == tabelas.end() ? nullptr : &*achada;
}

IndiceBanco* indiceDeNome(std::vector<IndiceBanco>& indices, const QByteArray& nome)
{
    const auto achado = std::find_if(indices.begin(), indices.end(),
                                     [&nome](const IndiceBanco& indice) { return indice.nome == nome; });
    return achado == indices.end() ? nullptr : &*achado;
}

IndiceBanco novoIndice(const QByteArray& nome, bool unico)
{
    IndiceBanco indice;
    indice.nome = nome;
    indice.primario = QByteArrayView(nome) == kPrimario;
    indice.unico = unico;
    return indice;
}

std::expected<TipoColunaCopia, Erro> tipoDaChave(const EntradaCatalogo& entrada, QByteArrayView nome)
{
    for (const ColunaCatalogo& coluna : entrada.colunas) {
        if (coluna.nome == nome) {
            return coluna.tipo;
        }
    }
    return std::unexpected(leituraForaDaForma());
}

// Vínculos da chave da última linha, na ordem da chavePrimaria. A chave vem de uma linha que o banco devolveu, então toda
// recusa aqui é resposta fora da forma (sql.leitura): nome fora das colunas, quantidade errada, nulo e valor fora do tipo.
std::expected<std::vector<Parametro>, Erro> parametrosDaChave(const EntradaCatalogo& entrada, const Linha& aposChave)
{
    if (static_cast<std::size_t>(aposChave.size()) != entrada.chavePrimaria.size()) {
        return std::unexpected(leituraForaDaForma());
    }
    std::vector<Parametro> parametros;
    parametros.reserve(entrada.chavePrimaria.size());
    for (std::size_t k = 0; k < entrada.chavePrimaria.size(); ++k) {
        const Valor& valor = aposChave.at(static_cast<qsizetype>(k));
        if (std::holds_alternative<Nulo>(valor)) {
            return std::unexpected(leituraForaDaForma());
        }
        const auto tipo = tipoDaChave(entrada, entrada.chavePrimaria[k]);
        if (!tipo) {
            return std::unexpected(tipo.error());
        }
        auto parametro = detalhe::parametroDoValor(valor, *tipo);
        if (!parametro) {
            return std::unexpected(leituraForaDaForma());
        }
        parametros.push_back(std::move(*parametro));
    }
    return parametros;
}

std::expected<Linhas, Erro> lerLinhasDaPagina(Executor& executor, const EntradaCatalogo& entrada, const Consulta& consulta,
                                              std::span<const Parametro> parametros)
{
    const auto linhas = executor.consultar(consulta, parametros);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    for (const Linha& linha : *linhas) {
        if (!formaDe(linha, entrada.colunas.size())) {
            return std::unexpected(leituraForaDaForma());
        }
    }
    return *linhas;
}

// Tabelas e visões do banco, na ordem do nome. Visão é tudo que não é BASE TABLE (inclusive a visão de sistema).
std::expected<std::vector<TabelaBanco>, Erro> lerTabelas(Executor& executor, std::span<const Parametro> doBanco)
{
    const auto linhas = executor.consultar(
        Consulta::de("SELECT TABLE_NAME, TABLE_TYPE FROM information_schema.TABLES WHERE TABLE_SCHEMA = ? "
                     "ORDER BY TABLE_NAME"),
        doBanco);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    std::vector<TabelaBanco> tabelas;
    for (const Linha& linha : *linhas) {
        if (!formaDe(linha, 2)) {
            return std::unexpected(leituraForaDaForma());
        }
        const auto nome = textoObrigatorio(linha.at(0));
        const auto tipo = textoObrigatorio(linha.at(1));
        if (!nome || !tipo) {
            return std::unexpected(leituraForaDaForma());
        }
        TabelaBanco tabela;
        tabela.nome = *nome;
        tabela.visao = QByteArrayView(*tipo) != kTabelaBase;
        tabelas.push_back(std::move(tabela));
    }
    return tabelas;
}

// Uma coluna da linha do information_schema.COLUMNS (oito colunas, na ordem da consulta).
std::expected<ColunaBanco, Erro> colunaDaLinha(const Linha& linha)
{
    const auto nome = textoObrigatorio(linha.at(1));
    const auto tipo = textoObrigatorio(linha.at(2));
    const auto anulavel = textoObrigatorio(linha.at(3));
    const auto padrao = textoAnulavel(linha.at(4));
    const auto charset = textoAnulavel(linha.at(5));
    const auto collation = textoAnulavel(linha.at(6));
    if (!nome || !tipo || !anulavel || !padrao || !charset || !collation) {
        return std::unexpected(leituraForaDaForma());
    }
    ColunaBanco coluna;
    coluna.nome = *nome;
    coluna.tipoSql = *tipo;
    coluna.anulavel = QByteArrayView(*anulavel) == kSim;
    coluna.padrao = *padrao;
    coluna.charset = charset->value_or(QByteArray());
    coluna.collation = collation->value_or(QByteArray());
    return coluna;
}

// Colunas de todas as tabelas do banco, na ordem da posição; cada uma vai para a sua tabela pelo nome. O auto-incremento
// vem do EXTRA da coluna, e não do TABLES.AUTO_INCREMENT (que é estatística com cache).
std::expected<void, Erro> lerColunas(Executor& executor, std::span<const Parametro> doBanco,
                                     std::vector<TabelaBanco>& tabelas)
{
    const auto linhas = executor.consultar(
        Consulta::de("SELECT TABLE_NAME, COLUMN_NAME, COLUMN_TYPE, IS_NULLABLE, COLUMN_DEFAULT, CHARACTER_SET_NAME, "
                     "COLLATION_NAME, EXTRA FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = ? "
                     "ORDER BY TABLE_NAME, ORDINAL_POSITION"),
        doBanco);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    for (const Linha& linha : *linhas) {
        if (!formaDe(linha, 8)) {
            return std::unexpected(leituraForaDaForma());
        }
        const auto nomeDaTabela = textoObrigatorio(linha.at(0));
        const auto extra = textoObrigatorio(linha.at(7));
        if (!nomeDaTabela || !extra) {
            return std::unexpected(leituraForaDaForma());
        }
        TabelaBanco* tabela = tabelaDeNome(tabelas, *nomeDaTabela);
        auto coluna = colunaDaLinha(linha);
        if (tabela == nullptr || !coluna) {
            return std::unexpected(leituraForaDaForma());
        }
        tabela->colunas.push_back(std::move(*coluna));
        if (extra->toLower().contains("auto_increment")) {
            tabela->autoIncremento = true;
        }
    }
    return {};
}

// Índices com as colunas na ordem (SEQ_IN_INDEX no ORDER BY). Coluna nula é índice com expressão: a cópia recusa.
std::expected<void, Erro> lerIndices(Executor& executor, std::span<const Parametro> doBanco,
                                     std::vector<TabelaBanco>& tabelas)
{
    const auto linhas = executor.consultar(
        Consulta::de("SELECT TABLE_NAME, INDEX_NAME, COLUMN_NAME, CAST(NON_UNIQUE AS SIGNED) "
                     "FROM information_schema.STATISTICS WHERE TABLE_SCHEMA = ? "
                     "ORDER BY TABLE_NAME, INDEX_NAME, SEQ_IN_INDEX"),
        doBanco);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    for (const Linha& linha : *linhas) {
        if (!formaDe(linha, 4)) {
            return std::unexpected(leituraForaDaForma());
        }
        const auto nomeDaTabela = textoObrigatorio(linha.at(0));
        const auto nomeDoIndice = textoObrigatorio(linha.at(1));
        const auto coluna = textoAnulavel(linha.at(2));
        const auto naoUnico = inteiroObrigatorio(linha.at(3));
        if (!nomeDaTabela || !nomeDoIndice || !coluna || !naoUnico) {
            return std::unexpected(leituraForaDaForma());
        }
        TabelaBanco* tabela = tabelaDeNome(tabelas, *nomeDaTabela);
        if (tabela == nullptr) {
            return std::unexpected(leituraForaDaForma());
        }
        if (!(*coluna).has_value()) {
            return std::unexpected(indiceComExpressao());
        }
        IndiceBanco* indice = indiceDeNome(tabela->indices, *nomeDoIndice);
        if (indice == nullptr) {
            tabela->indices.push_back(novoIndice(*nomeDoIndice, *naoUnico == 0));
            indice = &tabela->indices.back();
        }
        indice->colunas.push_back((*coluna).value());
    }
    return {};
}

// Marca as tabelas com chave estrangeira. A consulta sai de REFERENTIAL_CONSTRAINTS, pelo nome do banco no parâmetro.
std::expected<void, Erro> marcarChavesEstrangeiras(Executor& executor, std::span<const Parametro> doBanco,
                                                   std::vector<TabelaBanco>& tabelas)
{
    const auto linhas = executor.consultar(
        Consulta::de("SELECT TABLE_NAME FROM information_schema.REFERENTIAL_CONSTRAINTS WHERE CONSTRAINT_SCHEMA = ?"),
        doBanco);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    for (const Linha& linha : *linhas) {
        if (!formaDe(linha, 1)) {
            return std::unexpected(leituraForaDaForma());
        }
        const auto nome = textoObrigatorio(linha.at(0));
        if (!nome) {
            return std::unexpected(leituraForaDaForma());
        }
        TabelaBanco* tabela = tabelaDeNome(tabelas, *nome);
        if (tabela == nullptr) {
            return std::unexpected(leituraForaDaForma());
        }
        tabela->chaveEstrangeira = true;
    }
    return {};
}

// Contagens do banco inteiro: gatilhos, rotinas e eventos. Uma consulta por contagem, sem nome de objeto na resposta.
std::expected<void, Erro> contarObjetosDoBanco(Executor& executor, std::span<const Parametro> doBanco, BancoDescrito& banco)
{
    const auto gatilhos = contarComoInt(
        executor, Consulta::de("SELECT CAST(COUNT(*) AS SIGNED) FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA = ?"),
        doBanco);
    if (!gatilhos) {
        return std::unexpected(gatilhos.error());
    }
    const auto rotinas = contarComoInt(
        executor, Consulta::de("SELECT CAST(COUNT(*) AS SIGNED) FROM information_schema.ROUTINES WHERE ROUTINE_SCHEMA = ?"),
        doBanco);
    if (!rotinas) {
        return std::unexpected(rotinas.error());
    }
    const auto eventos = contarComoInt(
        executor, Consulta::de("SELECT CAST(COUNT(*) AS SIGNED) FROM information_schema.EVENTS WHERE EVENT_SCHEMA = ?"),
        doBanco);
    if (!eventos) {
        return std::unexpected(eventos.error());
    }
    banco.gatilhos = *gatilhos;
    banco.rotinas = *rotinas;
    banco.eventos = *eventos;
    return {};
}

// Uma linha da nl_migracao: versao, checksum e sucesso, nessa ordem na consulta.
std::expected<LinhaMigracaoBanco, Erro> linhaDeMigracao(const Linha& linha)
{
    if (!formaDe(linha, 3)) {
        return std::unexpected(leituraForaDaForma());
    }
    const auto versao = inteiroObrigatorio(linha.at(0));
    const auto checksum = textoObrigatorio(linha.at(1));
    const auto sucesso = inteiroObrigatorio(linha.at(2));
    if (!versao || !checksum || !sucesso) {
        return std::unexpected(leituraForaDaForma());
    }
    const auto versaoInt = comoInt(*versao);
    const auto sucessoInt = comoInt(*sucesso);
    if (!versaoInt || !sucessoInt) {
        return std::unexpected(leituraForaDaForma());
    }
    return LinhaMigracaoBanco{*versaoInt, *checksum, *sucessoInt};
}

} // namespace

std::expected<std::optional<QByteArray>, Erro> bancoDaSessao(Executor& executor)
{
    const auto linhas = executor.consultar(Consulta::de("SELECT DATABASE()"), std::span<const Parametro>{});
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    const auto celula = unicaCelula(*linhas);
    if (!celula) {
        return std::unexpected(celula.error());
    }
    return textoAnulavel(**celula);
}

std::expected<QByteArray, Erro> versaoDoServidor(Executor& executor)
{
    return textoDeUmaCelula(executor.consultar(Consulta::de("SELECT VERSION()"), std::span<const Parametro>{}));
}

// Primeiro a variável nova; a antiga só se a nova for recusada no preparo ou na execução (DA-3.1c.19). Outro erro volta como veio.
std::expected<QByteArray, Erro> lerIsolamento(Executor& executor)
{
    const auto sessao = executor.consultar(consultaIsolamentoSessao(), std::span<const Parametro>{});
    if (!sessao && variavelAusente(sessao.error())) {
        return textoDeUmaCelula(executor.consultar(consultaIsolamentoLegado(), std::span<const Parametro>{}));
    }
    return textoDeUmaCelula(sessao);
}

std::expected<BancoDescrito, Erro> descreverBanco(Executor& executor, QByteArrayView nome)
{
    const std::array doBanco{Parametro::texto(nome)};
    BancoDescrito banco;
    auto tabelas = lerTabelas(executor, doBanco);
    if (!tabelas) {
        return std::unexpected(tabelas.error());
    }
    banco.tabelas = std::move(*tabelas);
    if (const auto colunas = lerColunas(executor, doBanco, banco.tabelas); !colunas) {
        return std::unexpected(colunas.error());
    }
    if (const auto indices = lerIndices(executor, doBanco, banco.tabelas); !indices) {
        return std::unexpected(indices.error());
    }
    if (const auto fk = marcarChavesEstrangeiras(executor, doBanco, banco.tabelas); !fk) {
        return std::unexpected(fk.error());
    }
    if (const auto contagens = contarObjetosDoBanco(executor, doBanco, banco); !contagens) {
        return std::unexpected(contagens.error());
    }
    return banco;
}

std::expected<std::vector<LinhaMigracaoBanco>, Erro> lerMigracoes(Executor& executor)
{
    const auto linhas = executor.consultar(
        Consulta::de("SELECT versao, checksum, sucesso FROM nl_migracao ORDER BY versao"), std::span<const Parametro>{});
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    std::vector<LinhaMigracaoBanco> migracoes;
    for (const Linha& linha : *linhas) {
        auto migracao = linhaDeMigracao(linha);
        if (!migracao) {
            return std::unexpected(migracao.error());
        }
        migracoes.push_back(std::move(*migracao));
    }
    return migracoes;
}

std::expected<qint64, Erro> contarLinhas(Executor& executor, const Consulta& contagem)
{
    return contarComParametros(executor, contagem, std::span<const Parametro>{});
}

// Primeira página sem chave; as seguintes com os valores da chave da última linha, na ordem da chavePrimaria.
std::expected<Linhas, Erro> lerPagina(Executor& executor, const EntradaCatalogo& entrada,
                                      const std::optional<Linha>& aposChave)
{
    if (!aposChave) {
        return lerLinhasDaPagina(executor, entrada, entrada.primeiraPagina, std::span<const Parametro>{});
    }
    const auto parametros = parametrosDaChave(entrada, *aposChave);
    if (!parametros) {
        return std::unexpected(parametros.error());
    }
    return lerLinhasDaPagina(executor, entrada, entrada.proximaPagina, *parametros);
}

std::expected<void, Erro> tomarTravaDaBase(Executor& executor)
{
    return detalhe::tomarTravaDaBase(executor);
}

std::expected<void, Erro> soltarTravaDaBase(Executor& executor)
{
    return detalhe::soltarTravaDaBase(executor);
}

std::expected<bool, Erro> posseDaTravaDaBase(Executor& executor)
{
    return detalhe::posseDaTravaDaBase(executor);
}

std::expected<void, Erro> tomarTravaDaMigracaoEmCurso(Executor& executor)
{
    return detalhe::tomarTravaDaMigracaoEmCurso(executor);
}

std::expected<void, Erro> soltarTravaDaMigracaoEmCurso(Executor& executor)
{
    return detalhe::soltarTravaDaMigracaoEmCurso(executor);
}

std::expected<bool, Erro> migracaoEmCurso(Executor& executor)
{
    return detalhe::migracaoEmCurso(executor);
}

namespace detalhe {

std::expected<Parametro, nl::base::Erro> parametroDoValor(const Valor& valor, TipoColunaCopia tipo)
{
    if (std::holds_alternative<Nulo>(valor)) {
        return Parametro::nulo();
    }
    switch (tipo) {
    case TipoColunaCopia::Inteiro:
        if (const auto* inteiro = std::get_if<qint64>(&valor)) {
            return Parametro::inteiro(*inteiro);
        }
        break;
    case TipoColunaCopia::Texto:
    case TipoColunaCopia::Instante:
        if (const auto* texto = std::get_if<QByteArray>(&valor)) {
            return Parametro::texto(*texto);
        }
        break;
    case TipoColunaCopia::Bytes:
        if (const auto* bytes = std::get_if<QByteArray>(&valor)) {
            return Parametro::bytes(*bytes);
        }
        break;
    case TipoColunaCopia::Data:
        if (const auto* dia = std::get_if<QDate>(&valor)) {
            return Parametro::data(*dia);
        }
        break;
    }
    return std::unexpected(formatoInvalido());
}

} // namespace detalhe

} // namespace nl::foundation::sql
