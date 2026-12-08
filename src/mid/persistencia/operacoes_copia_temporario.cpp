// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptadores da cópia (NL-3.1c, passos 5, 5b3): mensagem do servidor, DDL aceito, migrações da sessão de escrita e os
// adaptadores do banco reservado (DA-3.1c.61). Todo erro do servidor passa por semTextoDoServidor (nota 1 do CISO).

#include "adaptadores_copia.h"

#include "banco_temporario.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/migrador.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <expected>
#include <limits>
#include <memory>
#include <span>
#include <utility>

#include <QByteArray>
#include <QByteArrayView>

#include <optional>
#include <string>
#include <string_view>

namespace nl::mid::persistencia {
namespace {

// Mensagem fixa por grupo de código do servidor. Nenhum texto do servidor entra aqui.
std::string_view mensagemDoGrupo(std::string_view codigo)
{
    if (codigo.starts_with("sql.conexao_") || codigo == "sql.host_fora_do_loopback" || codigo == "sql.porta_invalida") {
        return "não foi possível abrir a conexão com o banco";
    }
    if (codigo == "sql.tls_recusado" || codigo == "sql.impressao_invalida") {
        return "a conexão segura com o banco foi recusada";
    }
    if (codigo == "sql.transacao" || codigo == "sql.transacao_aninhada" || codigo == "sql.ddl_em_transacao") {
        return "a transação do banco falhou";
    }
    if (codigo.starts_with("sql.")) {
        return "o banco recusou a operação";
    }
    if (codigo == "migracao.trava_falhou") {
        return "a trava da migração falhou no servidor";
    }
    if (codigo.starts_with("migracao.trava_")) {
        return "a trava da migração não foi dada";
    }
    if (codigo.starts_with("migracao.")) {
        return "a migração do banco não pôde seguir";
    }
    return "falha interna da cópia";
}

} // namespace

nl::base::Erro semTextoDoServidor(const nl::base::Erro& erro)
{
    const std::string& codigo = erro.codigo();
    if (codigo.starts_with("copia.")) {
        return erro;
    }
    return nl::base::Erro{codigo, std::nullopt, std::string(mensagemDoGrupo(codigo))};
}

namespace {

// O prefixo de DROP TABLE de cada nome reservado, com o ponto. O resto tem de ser um identificador só (DA-3.1d.8).
constexpr std::string_view kPrefixoDropDoPrimeiro = "DROP TABLE " NL_NOME_DO_TEMPORARIO ".";
constexpr std::string_view kPrefixoDropDoSegundo = "DROP TABLE " NL_NOME_DO_TEMPORARIO2 ".";

bool ehIdentificadorDeTabela(std::string_view nome)
{
    if (nome.empty()) {
        return false;
    }
    return std::all_of(nome.begin(), nome.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

bool ehDropTableDoTrabalho(std::string_view texto)
{
    if (const auto resto = nl::foundation::sql::detalhe::depoisDe(texto, kPrefixoDropDoPrimeiro); resto) {
        return ehIdentificadorDeTabela(*resto);
    }
    if (const auto resto = nl::foundation::sql::detalhe::depoisDe(texto, kPrefixoDropDoSegundo); resto) {
        return ehIdentificadorDeTabela(*resto);
    }
    return false;
}

} // namespace

bool ehDdlDoTemporario(const nl::foundation::sql::Ddl& ddl)
{
    const std::string_view texto = nl::foundation::sql::detalhe::vista(ddl.texto());
    return texto == nl::foundation::sql::detalhe::vista(ddlCriarTemporario(BancoReservado::Primeiro).texto())
        || texto == nl::foundation::sql::detalhe::vista(ddlCriarTemporario(BancoReservado::Segundo).texto())
        || ehDropTableDoTrabalho(texto);
}

// NL-3.1d, 6c1 (DA-3.1d.7): igualdade inteira do texto com um literal do catálogo, o RENAME da troca ou um DROP do anterior.
// Sem prefixo, sem caixa diferente e sem espaço a mais: um texto que só começa igual não passa.
bool ehDdlDoReal(const nl::foundation::sql::Ddl& ddl, const CatalogoDeCopia& produto)
{
    const std::string_view texto = nl::foundation::sql::detalhe::vista(ddl.texto());
    for (const nl::foundation::sql::LiteralDaTroca& troca : produto.trocas) {
        if (texto == nl::foundation::sql::detalhe::vista(troca.renomear.texto())) {
            return true;
        }
    }
    for (const nl::foundation::sql::LiteraisDoAnterior& registro : produto.dropsDoAnterior) {
        for (const nl::foundation::sql::Ddl& apagar : registro.apagar) {
            if (texto == nl::foundation::sql::detalhe::vista(apagar.texto())) {
                return true;
            }
        }
    }
    return false;
}

std::expected<std::span<const nl::foundation::sql::MigracaoEmbutida>, nl::base::Erro>
primeirasEmbutidas(std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas, std::size_t quantidade)
{
    if (quantidade > embutidas.size()) {
        return std::unexpected(nl::base::Erro{"copia.schema_mais_novo", std::nullopt,
                                              "schema do banco mais novo que o catálogo deste app"});
    }
    return embutidas.first(quantidade);
}



namespace {

nl::base::Erro erroFormatoDaLinha()
{
    return nl::base::Erro{"copia.formato_invalido", std::nullopt, "linha da nl_migracao fora da forma do catálogo"};
}

nl::base::Erro erroSessaoForaDoTemporario()
{
    return nl::base::Erro{"copia.sessao_fora_do_temporario", std::nullopt, "a conexão não está no banco reservado da restauração"};
}

nl::base::Erro erroDdlForaDoTemporario()
{
    return nl::base::Erro{"copia.ddl_fora_do_temporario", std::nullopt,
                          "DDL fora dos dois literais do banco reservado, recusado"};
}

// Banco da sessão como texto: nulo vira texto vazio, que a orquestração recusa (copia.sessao_fora_do_temporario).
Resultado<QByteArray> bancoDaSessaoComoTexto(nl::foundation::sql::Executor& executor)
{
    auto nome = nl::foundation::sql::bancoDaSessao(executor);
    if (!nome) {
        return std::unexpected(semTextoDoServidor(nome.error()));
    }
    if (!nome->has_value()) {
        return QByteArray();
    }
    return **nome;
}

// Conferência ao abrir (DA-3.1c.63, B1 e B4): nulo ou nome que não é o reservado recusa antes de devolver a sessão.
Resultado<void> conferirBancoDaSessao(nl::foundation::sql::Executor& executor, BancoReservado reservado)
{
    auto nome = bancoDaSessaoComoTexto(executor);
    if (!nome) {
        return std::unexpected(nome.error());
    }
    if (QByteArrayView(*nome) != nomeDoBanco(reservado)) {
        return std::unexpected(erroSessaoForaDoTemporario());
    }
    return {};
}

} // namespace

ConsultaSqlDoTemporario::ConsultaSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir)
    : executor_(executor), abrir_(std::move(abrir))
{
}

Resultado<std::optional<TemporarioLido>> ConsultaSqlDoTemporario::lerTemporario(BancoReservado reservado)
{
    auto schemata = nl::foundation::sql::lerSchemata(executor_, nomeDoBanco(reservado));
    if (!schemata) {
        return std::unexpected(semTextoDoServidor(schemata.error()));
    }
    if (!schemata->has_value()) {
        return std::optional<TemporarioLido>{};
    }
    auto banco = nl::foundation::sql::descreverBanco(executor_, nomeDoBanco(reservado));
    if (!banco) {
        return std::unexpected(semTextoDoServidor(banco.error()));
    }
    TemporarioLido lido;
    lido.charset = (*schemata)->charset;
    lido.collation = (*schemata)->collation;
    lido.tabelas = std::move(banco->tabelas);
    return std::optional<TemporarioLido>{std::move(lido)};
}

Resultado<std::unique_ptr<SessaoDeLeitura>> ConsultaSqlDoTemporario::abrirSessaoDeLeitura(BancoReservado reservado)
{
    auto conexao = abrir_(nomeDoBanco(reservado));
    if (!conexao) {
        return std::unexpected(semTextoDoServidor(conexao.error()));
    }
    if (auto conferida = conferirBancoDaSessao(*conexao, reservado); !conferida) {
        return std::unexpected(conferida.error());
    }
    return std::unique_ptr<SessaoDeLeitura>(std::make_unique<SessaoSqlDeLeitura>(std::move(*conexao)));
}

SessaoSqlDeLeitura::SessaoSqlDeLeitura(nl::foundation::sql::Executor&& executor) : executor_(std::move(executor)) {}

Resultado<QByteArray> SessaoSqlDeLeitura::bancoDaSessao()
{
    return bancoDaSessaoComoTexto(executor_);
}

Resultado<nl::foundation::sql::Linhas> SessaoSqlDeLeitura::lerPagina(
    const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave)
{
    std::optional<nl::foundation::sql::Linha> chave;
    if (aposChave) {
        auto valores = valoresDaChave(entrada.catalogo, *aposChave);
        if (!valores) {
            return std::unexpected(semTextoDoServidor(valores.error()));
        }
        chave = std::move(*valores);
    }
    auto pagina = nl::foundation::sql::lerPagina(executor_, entrada.catalogo, chave);
    if (!pagina) {
        return std::unexpected(semTextoDoServidor(pagina.error()));
    }
    return *pagina;
}

DdlSqlDoTemporario::DdlSqlDoTemporario(nl::foundation::sql::Executor& executor, AbrirConexaoPeloNome abrir,
                                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas)
    : executor_(executor), abrir_(std::move(abrir)), embutidas_(embutidas)
{
}

Resultado<void> DdlSqlDoTemporario::executarDdl(const nl::foundation::sql::Ddl& ddl)
{
    if (!ehDdlDoTemporario(ddl)) {
        return std::unexpected(erroDdlForaDoTemporario());
    }
    auto feito = executor_.executarDdl(ddl);
    if (!feito) {
        return std::unexpected(semTextoDoServidor(feito.error()));
    }
    return {};
}

Resultado<std::unique_ptr<SessaoDeEscrita>> DdlSqlDoTemporario::abrirSessaoDeEscrita(BancoReservado reservado)
{
    auto conexao = abrir_(nomeDoBanco(reservado));
    if (!conexao) {
        return std::unexpected(semTextoDoServidor(conexao.error()));
    }
    if (auto conferida = conferirBancoDaSessao(*conexao, reservado); !conferida) {
        return std::unexpected(conferida.error());
    }
    return std::unique_ptr<SessaoDeEscrita>(std::make_unique<SessaoSqlDeEscrita>(std::move(*conexao), embutidas_));
}

SessaoSqlDeEscrita::SessaoSqlDeEscrita(nl::foundation::sql::Executor&& executor,
                                       std::span<const nl::foundation::sql::MigracaoEmbutida> embutidas)
    : executor_(std::move(executor)), embutidas_(embutidas)
{
}

Resultado<QByteArray> SessaoSqlDeEscrita::bancoDaSessao()
{
    return bancoDaSessaoComoTexto(executor_);
}

Resultado<void> SessaoSqlDeEscrita::criarMarca(const QByteArray& valor)
{
    auto tabela = executor_.executarDdl(ddlTabelaDaMarca());
    if (!tabela) {
        return std::unexpected(semTextoDoServidor(tabela.error()));
    }
    const std::array parametros{nl::foundation::sql::Parametro::bytes(valor)};
    auto gravada = executor_.executar(consultaGravarMarca(), parametros);
    if (!gravada) {
        return std::unexpected(semTextoDoServidor(gravada.error()));
    }
    return {};
}

Resultado<void> SessaoSqlDeEscrita::migrarAsPrimeiras(std::size_t quantidade)
{
    auto primeiras = primeirasEmbutidas(embutidas_, quantidade);
    if (!primeiras) {
        return std::unexpected(semTextoDoServidor(primeiras.error()));
    }
    auto migrada = nl::foundation::sql::migrar(executor_, *primeiras);
    if (!migrada) {
        return std::unexpected(semTextoDoServidor(migrada.error()));
    }
    return {};
}

Resultado<void> SessaoSqlDeEscrita::inserirPagina(const EntradaDeCopia& entrada,
                                                  const nl::foundation::sql::Linhas& pagina)
{
    auto inserida = nl::foundation::sql::inserirPagina(executor_, entrada.catalogo, pagina);
    if (!inserida) {
        return std::unexpected(semTextoDoServidor(inserida.error()));
    }
    return {};
}

Resultado<qint64> SessaoSqlDeEscrita::atualizarMigracao(const nl::foundation::sql::Linha& linhaDaCopia)
{
    // Colunas na ordem de entradaMigracoes(): versao, descricao, checksum, aplicada_em e sucesso (o último só confere a forma).
    if (linhaDaCopia.size() != 5) {
        return std::unexpected(erroFormatoDaLinha());
    }
    const auto* versao = std::get_if<qint64>(&linhaDaCopia.at(0));
    const auto* descricao = std::get_if<QByteArray>(&linhaDaCopia.at(1));
    const auto* checksum = std::get_if<QByteArray>(&linhaDaCopia.at(2));
    const auto* aplicada = std::get_if<QByteArray>(&linhaDaCopia.at(3));
    const auto* sucesso = std::get_if<qint64>(&linhaDaCopia.at(4));
    if (!versao || !descricao || !checksum || !aplicada || !sucesso || *versao < 0
        || *versao > std::numeric_limits<int>::max()) {
        return std::unexpected(erroFormatoDaLinha());
    }
    const nl::foundation::sql::AtualizacaoMigracao atualizacao{static_cast<int>(*versao), *checksum, *descricao, *aplicada};
    auto afetadas = nl::foundation::sql::atualizarMigracao(executor_, atualizacao);
    if (!afetadas) {
        return std::unexpected(semTextoDoServidor(afetadas.error()));
    }
    return *afetadas;
}

TrocaSqlNoTemporario::TrocaSqlNoTemporario(AbrirConexaoPeloNome abrir) : abrir_(std::move(abrir)) {}

// Valor da linha da marca do banco reservado pedido. Sem linha, ou sem coluna valor, é migracao.marca_divergente (6c2b).
Resultado<QByteArray> TrocaSqlNoTemporario::lerValorDaMarca(BancoReservado banco)
{
    auto conexao = abrir_(nomeDoBanco(banco));
    if (!conexao) {
        return std::unexpected(semTextoDoServidor(conexao.error()));
    }
    if (auto conferida = conferirBancoDaSessao(*conexao, banco); !conferida) {
        return std::unexpected(conferida.error());
    }
    auto linhas = conexao->consultar(consultaLerValorDaMarca(), std::span<const nl::foundation::sql::Parametro>{});
    if (!linhas) {
        return std::unexpected(semTextoDoServidor(linhas.error()));
    }
    if (linhas->isEmpty() || linhas->first().isEmpty()) {
        return std::unexpected(erroMarcaDivergente());
    }
    const auto* valor = std::get_if<QByteArray>(&linhas->first().at(0));
    return valor != nullptr ? *valor : QByteArray();
}

// Dados da troca gravados pelo valor da marca. O instante é o UTC_TIMESTAMP() do servidor, dentro do comando. Sem nome da
// cópia, ou com outra contagem de linhas afetadas que não seja uma, é migracao.marca_divergente.
Resultado<void> TrocaSqlNoTemporario::gravarDadosDaTroca(BancoReservado banco, const QByteArray& valorDaMarca,
                                                         const DadosDaTroca& dados)
{
    if (!dados.copia) {
        return std::unexpected(erroMarcaDivergente());
    }
    auto conexao = abrir_(nomeDoBanco(banco));
    if (!conexao) {
        return std::unexpected(semTextoDoServidor(conexao.error()));
    }
    if (auto conferida = conferirBancoDaSessao(*conexao, banco); !conferida) {
        return std::unexpected(conferida.error());
    }
    const QByteArray nome = dados.copia->texto().toUtf8();
    const std::array parametros{nl::foundation::sql::Parametro::bytes(dados.dona),
                                nl::foundation::sql::Parametro::inteiro(dados.versaoAnterior),
                                nl::foundation::sql::Parametro::inteiro(dados.versaoNova),
                                nl::foundation::sql::Parametro::bytes(nome),
                                nl::foundation::sql::Parametro::bytes(valorDaMarca)};
    auto afetadas = conexao->executar(consultaGravarDadosDaTroca(), parametros);
    if (!afetadas) {
        return std::unexpected(semTextoDoServidor(afetadas.error()));
    }
    if (*afetadas != 1) {
        return std::unexpected(erroMarcaDivergente());
    }
    return {};
}

} // namespace nl::mid::persistencia
