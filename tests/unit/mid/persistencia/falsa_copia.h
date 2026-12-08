// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Falsa comum das seis frentes da prova de restauração (NL-3.1d, passo 6a2, decisão 6 da ordem): movida de tst_prova_restauracao.cpp,
// verbatim, com três mudanças: trava por contador com posse conferida, o caso de MigracaoEmCurso no nome, e a lista `lancar`
// (um ponto de falha que lança em vez de devolver erro). Usada também pelo passo 6a3 e pelo 6a4 da migração.

#pragma once

// Cabeçalho comum (6a3): cada slot usa parte das auxiliares, e o aviso de função não usada não vale aqui.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

#include <QBuffer>
#include <QByteArray>
#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QIODevice>
#include <QString>
#include <QStringList>
#include <QTimeZone>
#include <QtTest>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <algorithm>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/copia_formato.h>
#include <nl/foundation/sql/migracao.h>
#include <nl/foundation/sql/parametro.h>
#include <nl/mid/persistencia/arquivo_copia.h>
#include <nl/mid/persistencia/catalogo_copia_produto.h>
#include <nl/mid/persistencia/copia_seguranca.h>

#include "banco_temporario.h"
#include "entrada_do_estado.h"
#include "estado_migracao.h"
#include "nl/mid/persistencia/migracao_banco.h"
#include "restauracao.h"
#include "retencao.h"

#include <stdexcept>

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

using Valor = sql::Valor;
using Linha = sql::Linha;
using Linhas = sql::Linhas;

nl::base::Erro falsoErro(const QString& ponto)
{
    return nl::base::Erro{QStringLiteral("teste.falha.%1").arg(ponto).toStdString(), std::nullopt, "falha de teste"};
}

nl::base::Erro erroComCodigo(const char* codigo)
{
    return nl::base::Erro{codigo, std::nullopt, "falha de teste"};
}

template <typename T>
QString codigoDe(const mid::Resultado<T>& resultado)
{
    return resultado.has_value() ? QString() : QString::fromStdString(resultado.error().codigo());
}

template <typename T>
QString mensagemDe(const mid::Resultado<T>& resultado)
{
    return resultado.has_value() ? QString() : QString::fromStdString(resultado.error().mensagem());
}

int posicaoDe(const QStringList& diario, const QString& prefixo)
{
    for (qsizetype i = 0; i < diario.size(); ++i) {
        if (diario.at(i).startsWith(prefixo)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int contagemDe(const QStringList& diario, const QString& prefixo)
{
    int total = 0;
    for (const QString& evento : diario) {
        total += evento.startsWith(prefixo) ? 1 : 0;
    }
    return total;
}

// Os DROP do diário, na ordem em que saíram, e só os que saíram antes do primeiro sessao:abrir.
QStringList dropsDo(const QStringList& diario)
{
    QStringList drops;
    for (const QString& evento : diario) {
        if (evento.startsWith(QStringLiteral("ddl:DROP"))) {
            drops.append(evento);
        }
    }
    return drops;
}

QStringList dropsAntesDaSessao(const QStringList& diario)
{
    QStringList drops;
    for (const QString& evento : diario) {
        if (evento.startsWith(QStringLiteral("sessao:abrir"))) {
            break;
        }
        if (evento.startsWith(QStringLiteral("ddl:DROP"))) {
            drops.append(evento);
        }
    }
    return drops;
}

QStringList entradasComPrefixo(const QStringList& diario, const QString& prefixo)
{
    QStringList entradas;
    for (const QString& evento : diario) {
        if (evento.startsWith(prefixo)) {
            entradas.append(evento);
        }
    }
    return entradas;
}

// Os DROP do diário que saíram antes do primeiro sessao2:abrir (a sessão do segundo nome).
QStringList dropsAntesDaSessaoDoSegundo(const QStringList& diario)
{
    QStringList drops;
    for (const QString& evento : diario) {
        if (evento.startsWith(QStringLiteral("sessao2:abrir"))) {
            break;
        }
        if (evento.startsWith(QStringLiteral("ddl:DROP"))) {
            drops.append(evento);
        }
    }
    return drops;
}

// Verdadeiro quando o descarte conferiu o banco: há um temp:ler depois do último CREATE DATABASE.
bool descarteConferido(const QStringList& diario)
{
    int criacao = -1;
    int leitura = -1;
    for (qsizetype i = 0; i < diario.size(); ++i) {
        if (diario.at(i).startsWith(QStringLiteral("ddl:CREATE DATABASE"))) {
            criacao = static_cast<int>(i);
        }
        if (diario.at(i).startsWith(QStringLiteral("temp:ler"))) {
            leitura = static_cast<int>(i);
        }
    }
    return criacao >= 0 && leitura > criacao;
}

// Verdadeiro quando um evento que começa por `evento` aparece depois do primeiro que começa por `marco`.
bool temEventoDepois(const QStringList& diario, const QString& marco, const QString& evento)
{
    const int posMarco = posicaoDe(diario, marco);
    return posMarco >= 0 && posicaoDe(diario.mid(posMarco + 1), evento) >= 0;
}

std::chrono::system_clock::time_point instanteFixo()
{
    const qint64 segundos = QDateTime(QDate(2026, 11, 28), QTime(12, 0, 0), QTimeZone::utc()).toSecsSinceEpoch();
    return std::chrono::system_clock::time_point(std::chrono::seconds(segundos));
}

QByteArray sha256(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

QByteArray checksumDe(char letra)
{
    return QByteArray(32, letra);
}

sql::ColunaBanco colunaBanco(const char* nome, const char* tipo, const char* charset = "", const char* collation = "")
{
    sql::ColunaBanco coluna;
    coluna.nome = QByteArray(nome);
    coluna.tipoSql = QByteArray(tipo);
    coluna.charset = QByteArray(charset);
    coluna.collation = QByteArray(collation);
    return coluna;
}

sql::TabelaBanco tabelaBanco(const char* nome, std::vector<sql::ColunaBanco> colunas)
{
    sql::TabelaBanco tabela;
    tabela.nome = QByteArray(nome);
    tabela.colunas = std::move(colunas);
    tabela.indices.push_back(sql::IndiceBanco{QByteArray("PRIMARY"), {tabela.colunas.front().nome}, true, true});
    return tabela;
}

sql::TabelaBanco tabelaItensBanco()
{
    return tabelaBanco("t_itens", {colunaBanco("id", "bigint(20)"),
                                   colunaBanco("nome", "varchar(120)", "utf8mb4", "utf8mb4_bin")});
}

sql::TabelaBanco tabelaMigracaoBanco()
{
    return tabelaBanco("nl_migracao", {colunaBanco("versao", "int(11)"),
                                       colunaBanco("descricao", "varchar(255)", "utf8mb4", "utf8mb4_bin"),
                                       colunaBanco("checksum", "binary(32)"),
                                       colunaBanco("aplicada_em", "datetime(6)"),
                                       colunaBanco("sucesso", "tinyint(4)")});
}

sql::TabelaBanco tabelaMarcaBanco()
{
    return tabelaBanco(NL_TABELA_DA_MARCA, {colunaBanco("id", "int(11)"), colunaBanco("valor", "binary(16)")});
}

sql::TabelaBanco tabelaAlheiaBanco()
{
    return tabelaBanco("tabela_alheia", {colunaBanco("id", "int(11)")});
}

constexpr sql::ColunaCatalogo kColunasItens[] = {{"id", sql::TipoColunaCopia::Inteiro},
                                                 {"nome", sql::TipoColunaCopia::Texto}};
constexpr QByteArrayView kChaveItens[] = {"id"};

mid::EntradaDeCopia entradaItens()
{
    return mid::EntradaDeCopia{
        sql::EntradaCatalogo{
            "t_itens",
            kColunasItens,
            kChaveItens,
            sql::Consulta::de("SELECT id, nome FROM t_itens ORDER BY id LIMIT 500"),
            sql::Consulta::de("SELECT id, nome FROM t_itens WHERE id > ? ORDER BY id LIMIT 500"),
            sql::Consulta::de("INSERT INTO t_itens (id, nome) VALUES (?, ?)"),
        },
        sql::Consulta::de("SELECT COUNT(*) FROM t_itens"),
        false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.t_itens"),
    };
}

mid::EntradaDeCopia entradaMigracao()
{
    return mid::EntradaDeCopia{sql::entradaMigracoes(), sql::Consulta::de("SELECT COUNT(*) FROM nl_migracao"), true,
                               sql::Ddl::de("DROP TABLE notalivre_restauro.nl_migracao"),
                               sql::Ddl::de("DROP TABLE notalivre_restauro2.nl_migracao")};
}

// Tabela de outra versão (N): cópia de entradaItens() com o nome trocado (NL-3.1d, 6b1). Só entra no catálogo de descarte.
mid::EntradaDeCopia entradaNovos()
{
    return mid::EntradaDeCopia{
        sql::EntradaCatalogo{
            "t_novos",
            kColunasItens,
            kChaveItens,
            sql::Consulta::de("SELECT id, nome FROM t_novos ORDER BY id LIMIT 500"),
            sql::Consulta::de("SELECT id, nome FROM t_novos WHERE id > ? ORDER BY id LIMIT 500"),
            sql::Consulta::de("INSERT INTO t_novos (id, nome) VALUES (?, ?)"),
        },
        sql::Consulta::de("SELECT COUNT(*) FROM t_novos"),
        false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.t_novos"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.t_novos"),
    };
}

// Literais da troca do par (NL-3.1d, 6c1; DA-3.1d.7 e .8). São literais de compilação, na forma que conferirLiteraisDaTroca
// aceita: um RENAME por lugar e banco, um DROP TABLE por tabela do anterior mais o da marca, e uma página por tabela e lugar.
// O conjunto com t_novos acrescenta a tabela que nasce em N. O par é a chave da busca; o texto só muda com a tabela.
const sql::Ddl kRenomearSemNovas[] = {
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant_t_itens, nl_migracao TO nl_ant_nl_migracao, "
                 "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant_t_itens, nl_migracao TO nl_ant_nl_migracao, "
                 "notalivre_restauro2.t_itens TO t_itens, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant2_t_itens, nl_migracao TO nl_ant2_nl_migracao, "
                 "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.nl_restauro_marca TO nl_ant2_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant2_t_itens, nl_migracao TO nl_ant2_nl_migracao, "
                 "notalivre_restauro2.t_itens TO t_itens, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca"),
};
const sql::Ddl kRenomearComNovas[] = {
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant_t_itens, nl_migracao TO nl_ant_nl_migracao, "
                 "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.t_novos TO t_novos, notalivre_restauro.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant_t_itens, nl_migracao TO nl_ant_nl_migracao, "
                 "notalivre_restauro2.t_itens TO t_itens, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.t_novos TO t_novos, notalivre_restauro2.nl_restauro_marca TO nl_ant_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant2_t_itens, nl_migracao TO nl_ant2_nl_migracao, "
                 "notalivre_restauro.t_itens TO t_itens, notalivre_restauro.nl_migracao TO nl_migracao, "
                 "notalivre_restauro.t_novos TO t_novos, notalivre_restauro.nl_restauro_marca TO nl_ant2_marca"),
    sql::Ddl::de("RENAME TABLE t_itens TO nl_ant2_t_itens, nl_migracao TO nl_ant2_nl_migracao, "
                 "notalivre_restauro2.t_itens TO t_itens, notalivre_restauro2.nl_migracao TO nl_migracao, "
                 "notalivre_restauro2.t_novos TO t_novos, notalivre_restauro2.nl_restauro_marca TO nl_ant2_marca"),
};
const sql::Ddl kApagarPrimeiro[] = {sql::Ddl::de("DROP TABLE nl_ant_t_itens"), sql::Ddl::de("DROP TABLE nl_ant_nl_migracao"),
                                    sql::Ddl::de("DROP TABLE nl_ant_marca")};
const sql::Ddl kApagarSegundo[] = {sql::Ddl::de("DROP TABLE nl_ant2_t_itens"), sql::Ddl::de("DROP TABLE nl_ant2_nl_migracao"),
                                   sql::Ddl::de("DROP TABLE nl_ant2_marca")};
const mid::PaginasDoAnterior kPaginasDoAnterior[] = {
    {"t_itens", sql::LugarAnterior::Primeiro, "nl_ant_t_itens",
     sql::Consulta::de("SELECT id, nome FROM nl_ant_t_itens ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, nome FROM nl_ant_t_itens WHERE id > ? ORDER BY id LIMIT 500")},
    {"t_itens", sql::LugarAnterior::Segundo, "nl_ant2_t_itens",
     sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_itens ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_itens WHERE id > ? ORDER BY id LIMIT 500")},
    {"nl_migracao", sql::LugarAnterior::Primeiro, "nl_ant_nl_migracao",
     sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                       "FROM nl_ant_nl_migracao ORDER BY versao LIMIT 500"),
     sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                       "FROM nl_ant_nl_migracao WHERE versao > ? ORDER BY versao LIMIT 500")},
    {"nl_migracao", sql::LugarAnterior::Segundo, "nl_ant2_nl_migracao",
     sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                       "FROM nl_ant2_nl_migracao ORDER BY versao LIMIT 500"),
     sql::Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                       "FROM nl_ant2_nl_migracao WHERE versao > ? ORDER BY versao LIMIT 500")},
};
// Páginas da tabela de N (t_novos), só com o conjunto que a põe na união.
const mid::PaginasDoAnterior kPaginasDasNovas[] = {
    {"t_novos", sql::LugarAnterior::Primeiro, "nl_ant_t_novos",
     sql::Consulta::de("SELECT id, nome FROM nl_ant_t_novos ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, nome FROM nl_ant_t_novos WHERE id > ? ORDER BY id LIMIT 500")},
    {"t_novos", sql::LugarAnterior::Segundo, "nl_ant2_t_novos",
     sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_novos ORDER BY id LIMIT 500"),
     sql::Consulta::de("SELECT id, nome FROM nl_ant2_t_novos WHERE id > ? ORDER BY id LIMIT 500")},
};

// Conjunto de literais de um par (NL-3.1d, 6c1). Com novas, t_novos entra no RENAME de N e nas páginas da união.
struct ConjuntoDeTroca {
    std::vector<sql::LiteralDaTroca> trocas;
    std::vector<sql::LiteraisDoAnterior> dropsDoAnterior;
    std::vector<mid::PaginasDoAnterior> paginasDoAnterior;
};

ConjuntoDeTroca conjuntoDoPar(sql::ParVersoes par, bool comNovas)
{
    const sql::Ddl* renomear = comNovas ? kRenomearComNovas : kRenomearSemNovas;
    ConjuntoDeTroca conjunto;
    conjunto.trocas = {
        sql::LiteralDaTroca{par, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Primeiro, renomear[0]},
        sql::LiteralDaTroca{par, sql::LugarAnterior::Primeiro, sql::BancoDeTrabalho::Segundo, renomear[1]},
        sql::LiteralDaTroca{par, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Primeiro, renomear[2]},
        sql::LiteralDaTroca{par, sql::LugarAnterior::Segundo, sql::BancoDeTrabalho::Segundo, renomear[3]},
    };
    conjunto.dropsDoAnterior = {
        sql::LiteraisDoAnterior{par.versaoAnterior, sql::LugarAnterior::Primeiro, kApagarPrimeiro},
        sql::LiteraisDoAnterior{par.versaoAnterior, sql::LugarAnterior::Segundo, kApagarSegundo},
    };
    conjunto.paginasDoAnterior.assign(std::begin(kPaginasDoAnterior), std::end(kPaginasDoAnterior));
    if (comNovas) {
        conjunto.paginasDoAnterior.insert(conjunto.paginasDoAnterior.end(), std::begin(kPaginasDasNovas),
                                          std::end(kPaginasDasNovas));
    }
    return conjunto;
}

// Sem par declarado (S0): nenhum RENAME nem DROP; as páginas das tabelas da união ficam, porque a conferência as exige sempre.
ConjuntoDeTroca conjuntoSemPar()
{
    ConjuntoDeTroca conjunto;
    conjunto.paginasDoAnterior.assign(std::begin(kPaginasDoAnterior), std::end(kPaginasDoAnterior));
    return conjunto;
}

void comTrocas(mid::CatalogoDeCopia& produto, const ConjuntoDeTroca& conjunto)
{
    produto.trocas = conjunto.trocas;
    produto.dropsDoAnterior = conjunto.dropsDoAnterior;
    produto.paginasDoAnterior = conjunto.paginasDoAnterior;
}

mid::CatalogoDeCopia catalogoDeTeste()
{
    mid::CatalogoDeCopia catalogo;
    catalogo.versaoDoApp = QByteArray("1.0.0");
    catalogo.tabelas = {entradaItens(), entradaMigracao()};
    catalogo.tabelasDoDescarte = catalogo.tabelas;   // cópia explícita: o descarte de hoje vê as mesmas tabelas (6b1)
    comTrocas(catalogo, conjuntoDoPar(sql::ParVersoes{1, 2}, false));   // S12 (NL-3.1d, 6c1)
    sql::Migracao um;
    um.versao = 1;
    um.descricao = QStringLiteral("um");
    um.checksum = checksumDe('A');
    sql::Migracao dois;
    dois.versao = 2;
    dois.descricao = QStringLiteral("dois");
    dois.checksum = checksumDe('B');
    catalogo.migracoes = {um, dois};
    return catalogo;
}

Linha linhaItem(qint64 id, const char* nome)
{
    return Linha{Valor(id), Valor(QByteArray(nome))};
}

Linha linhaMigracao(qint64 versao, const char* descricao, char letra, const char* instante, qint64 sucesso)
{
    return Linha{Valor(versao), Valor(QByteArray(descricao)), Valor(checksumDe(letra)), Valor(QByteArray(instante)),
                 Valor(sucesso)};
}

int compararValor(const Valor& esquerda, const Valor& direita)
{
    if (const auto* a = std::get_if<qint64>(&esquerda)) {
        const qint64 b = std::get<qint64>(direita);
        return *a < b ? -1 : (*a > b ? 1 : 0);
    }
    const QByteArray& a = std::get<QByteArray>(esquerda);
    const QByteArray& b = std::get<QByteArray>(direita);
    return a < b ? -1 : (a > b ? 1 : 0);
}

bool valoresIguais(const Valor& esquerda, const Valor& direita)
{
    if (esquerda.index() != direita.index()) {
        return false;
    }
    if (const auto* a = std::get_if<qint64>(&esquerda)) {
        return *a == std::get<qint64>(direita);
    }
    if (const auto* a = std::get_if<QByteArray>(&esquerda)) {
        return *a == std::get<QByteArray>(direita);
    }
    return true;
}

Linhas paginaDepois(const Linhas& linhas, const std::optional<Linha>& aposChave, std::size_t tamanho)
{
    Linhas pagina;
    for (const Linha& linha : linhas) {
        if (aposChave && compararValor(linha.at(0), aposChave->at(0)) <= 0) {
            continue;
        }
        if (static_cast<std::size_t>(pagina.size()) == tamanho) {
            break;
        }
        pagina.append(linha);
    }
    return pagina;
}

struct Tabela {
    sql::TabelaBanco descricao;
    Linhas linhas;
};

struct TemporarioFalso {
    QByteArray charset = QByteArray(NL_CHARSET_DO_TEMPORARIO);
    QByteArray collation = QByteArray(NL_COLLATION_DO_TEMPORARIO);
    std::vector<Tabela> tabelas;
};

class FalsaOperacoes;

// Leitura da conferência: a sessão de leitura, presa ao banco reservado.
class SessaoLeituraFalsa final : public mid::SessaoDeLeitura {
public:
    SessaoLeituraFalsa(FalsaOperacoes& falsa, mid::BancoReservado banco) : falsa_(falsa), banco_(banco) {}
    ~SessaoLeituraFalsa() override;   // definido depois de FalsaOperacoes: subtrai das sessões abertas
    mid::Resultado<QByteArray> bancoDaSessao() override;
    mid::Resultado<Linhas> lerPagina(const mid::EntradaDeCopia& entrada, const std::optional<Linha>& aposChave) override;

private:
    FalsaOperacoes& falsa_;
    mid::BancoReservado banco_;
};

// Escrita: a segunda conexão de restauração.
class SessaoEscritaFalsa final : public mid::SessaoDeEscrita {
public:
    SessaoEscritaFalsa(FalsaOperacoes& falsa, mid::BancoReservado banco) : falsa_(falsa), banco_(banco) {}
    ~SessaoEscritaFalsa() override;   // definido depois de FalsaOperacoes: subtrai das sessões abertas
    mid::Resultado<QByteArray> bancoDaSessao() override;
    mid::Resultado<void> criarMarca(const QByteArray& valor) override;
    mid::Resultado<void> migrarAsPrimeiras(std::size_t quantidade) override;
    mid::Resultado<void> inserirPagina(const mid::EntradaDeCopia& entrada, const Linhas& pagina) override;
    mid::Resultado<qint64> atualizarMigracao(const Linha& linhaDaCopia) override;

private:
    FalsaOperacoes& falsa_;
    mid::BancoReservado banco_;
};

class SaidaFalsa final : public mid::SaidaCopia {
public:
    SaidaFalsa(FalsaOperacoes& falsa, QString nome);
    ~SaidaFalsa() override;
    QIODevice& dispositivo() override { return buffer_; }
    mid::Resultado<void> publicar() override;

private:
    FalsaOperacoes& falsa_;
    QString nome_;
    QByteArray bytes_;
    QBuffer buffer_;
};

class LeituraFalsa final : public mid::LeituraCopia {
public:
    explicit LeituraFalsa(QByteArray bytes) : bytes_(std::move(bytes)), buffer_(&bytes_) { buffer_.open(QIODevice::ReadOnly); }
    QIODevice& dispositivo() override { return buffer_; }

private:
    QByteArray bytes_;
    QBuffer buffer_;
};

// Falsa das seis frentes, mais as duas da pré-troca (NL-3.1d, 6c2). O diário registra cada operação; `falhas` injeta falhas
// pelo nome do ponto (vários por vez).
class FalsaOperacoes final : public mid::FonteDeTempo,
                             public mid::ConexaoDoBancoReal,
                             public mid::LeituraDaOrigem,
                             public mid::ConsultaDoTemporario,
                             public mid::DdlDoTemporario,
                             public mid::ArquivosDaCopia,
                             public mid::EstadoDoReal,
                             public mid::VersoesDosCofres,
                             public mid::PosseDasTravas,
                             public mid::TrocaNoTemporario,
                             public mid::TrocaNoReal,
                             public mid::RegistroDaMigracao,
                             public mid::RelogioDaMigracao,
                             public mid::LimpezaNoReal,
                             public mid::ArquivosDaRetencao {
public:
    QStringList diario;
    // Registro e relógio da migração (NL-3.1d, 6c4): cada evento vira texto, na ordem, com o nome que o tipo dá.
    QStringList eventos;
    std::int64_t relogioMs = 1000;   // cada leitura devolve o valor e soma 7: o par de leituras do fluxo dá 7 ms
    QByteArray conexao = QByteArray("notalivre_produto");
    // Troca no real (NL-3.1d, 6c3): ganchos de cada passo, opt-in; o padrão é o caminho feliz. Os de depois da gravação só
    // valem depois de um troca:gravar: no diário.
    bool trocaSemEfeito = false;                 // grava real:troca: e não muda o real
    bool trocaSemMarca = false;                  // muda tudo, menos a marca do temporário
    bool trocaFalhaDepoisDoEfeito = false;       // aplica a troca e devolve a falha real:troca
    bool releituraFalhaDepoisDaTroca = false;    // depois de real:troca:, lerMigracoesOrigem falha
    bool conexaoMudaDepoisDaGravacao = false;    // depois de troca:gravar:, bancoDaConexaoReal devolve outro nome
    bool marcaMudaDepoisDaGravacao = false;      // depois de troca:gravar:, o valor da marca do temporário muda
    int sessoesAbertas = 0;                      // leituras e escritas abertas: a troca recusa com sessão aberta (decisão 6)
    bool emLeituraConsistente = false;           // transação de origem em curso: a troca também recusa
    // Pré-troca (NL-3.1d, 6c2): posse de cada trava; e os dois ganchos que mudam o real depois de ponto:P5 (só a pré-troca os vê).
    bool posseDaBase = true;
    bool posseDoRestauro = true;
    bool conexaoMudaDepoisDeP5 = false;
    bool migracoesMudamDepoisDeP5 = false;
    bool migracoesGanhamDepoisDeP5 = false; // NL-3.1d, 6c2b: a versão 2 entra no real depois de ponto:P5.
    // Frentes do 6a3 (ordem 4.2 e 4.4): a marca de cada lugar (vazia = sem linha), o instante do servidor e o cofre.
    std::optional<nl::foundation::sql::Linhas> marcaPrimeiro;
    std::optional<nl::foundation::sql::Linhas> marcaSegundo;
    qint64 agoraSegundosUtc = 0;
    bool cofreAtrasadoResposta = false;
    bool cofreIndisponivel = false;
    // Isolamento (D2, opt-in, 6a4): a n-ésima leitura devolve isolamentoTrocado ou falha; 0 desliga e mantém o de hoje.
    int trocaIsolamentoNaLeitura = 0;
    int leiturasDeIsolamento = 0;
    bool isolamentoFalhaNaTroca = false;
    QByteArray isolamentoTrocado = QByteArray("READ-COMMITTED");
    // Migração para N (NL-3.1d, 6b2, decisão 5, opt-in): a segunda chamada de migrarAsPrimeiras é a do passo 9.
    int chamadasDeMigrar = 0;
    int migracaoFalhaNaChamada = 0;  // 0 nunca; 2 falha a segunda chamada com teste.falha.sessao:migrar
    std::function<void(std::vector<Tabela>&)> alterarNaMigracaoParaN;  // monta o N do temporário na segunda chamada
    // Retenção na abertura (NL-3.1d, 7b): relógio local injetado; o instante do servidor entra na gravação da troca (desligado por
    // padrão: o anteriorGuardado liga); posse e banco que caem depois do primeiro DROP; cópias que a remoção recusa.
    std::optional<std::chrono::system_clock::time_point> agoraLocal;
    bool trocaGravaInstante = false;
    bool posseCaiDepoisDoPrimeiroDrop = false;
    bool conexaoMudaDepoisDoPrimeiroDrop = false;
    // Gancho do 8b (opt-in, desligado por padrão): depois da primeira listagem de cópias, bancoDaConexaoReal devolve outro nome.
    bool conexaoMudaDepoisDaListagem = false;
    // Gancho do 8b2 (opt-in): depois do primeiro arquivo:remover, bancoDaConexaoReal devolve outro nome.
    bool conexaoMudaDepoisDoPrimeiroRemover = false;
    // Gancho do R7b3 (opt-in, desligado por padrão): logo depois do primeiro DROP do real entrar no diário, a cópia citada pela
    // marca do lugar (com ou sem R) sai do mapa `arquivos`, como se alguém a tivesse apagado da pasta.
    bool copiaSomeDepoisDoPrimeiroDrop = false;
    std::set<QByteArray> removerInseguro;
    // Integridade (ordem 3.8, S-1, opt-in): as cópias deste conjunto têm o rodapé que não confere.
    std::set<QByteArray> copiasCorrompidas;

    mid::Resultado<nl::foundation::sql::Linhas> lerMarca(nl::foundation::sql::LugarAnterior lugar) override
    {
        const bool primeiro = lugar == nl::foundation::sql::LugarAnterior::Primeiro;
        const QString ponto = primeiro ? QStringLiteral("estado:marca:primeiro") : QStringLiteral("estado:marca:segundo");
        diario << ponto;
        if (falha(ponto)) {
            return std::unexpected(falsoErro(ponto));
        }
        // Como o SELECT do adaptador real: as seis colunas da tabela-marca (dona ... resultado_pos_troca). A linha de oito colunas
        // do temporário sai pela projeção; linha de seis montada à mão passa como está (NL-3.1d, 7b, emenda 3.5).
        const auto& marca = primeiro ? marcaPrimeiro : marcaSegundo;
        nl::foundation::sql::Linhas saida;
        if (marca) {
            for (const nl::foundation::sql::Linha& linha : *marca) {
                if (linha.size() == 8) {
                    saida.append(nl::foundation::sql::Linha{linha.at(2), linha.at(3), linha.at(4), linha.at(5), linha.at(6), linha.at(7)});
                } else {
                    saida.append(linha);
                }
            }
        }
        return saida;
    }

    mid::Resultado<qint64> agoraDoServidor() override
    {
        diario << QStringLiteral("estado:agora");
        if (falha(QStringLiteral("estado:agora"))) {
            return std::unexpected(falsoErro("estado:agora"));
        }
        return agoraSegundosUtc;
    }

    mid::Resultado<bool> cofreAtrasado() override
    {
        diario << QStringLiteral("cofres:atrasado");
        if (falha(QStringLiteral("cofres:atrasado"))) {
            return std::unexpected(falsoErro("cofres:atrasado"));
        }
        if (cofreIndisponivel) {
            return std::unexpected(nl::base::Erro{"cofre.indisponivel", std::nullopt,
                                                  "a versão dos cofres não está disponível"});
        }
        return cofreAtrasadoResposta;
    }

    std::optional<QByteArray> sessaoBanco;
    QByteArray sessaoLeituraBanco = QByteArray(NL_NOME_DO_TEMPORARIO);
    std::vector<Tabela> origem;
    std::vector<sql::Migracao> migracoesDoBinario;
    std::optional<TemporarioFalso> temp;
    std::optional<TemporarioFalso> temp2;
    std::map<QString, QByteArray> arquivos;
    std::map<mid::Trava, int> travas;  // posse por contador: a mesma sessão toma de novo e solta uma vez por tomada
    QStringList falhas;
    QStringList lancar;  // pontos que lançam em vez de devolver erro (exceção do caminho de limpeza)
    QByteArray substituto;
    int trocaNaAbertura = 0;
    int aberturas = 0;
    std::size_t tamanhoPagina = 500;
    QIODevice* saidaAtual = nullptr;
    std::uint64_t contadorAleatorio = 0x1122334455667788ULL;

    // FonteDeTempo
    std::chrono::system_clock::time_point agora() override { return agoraLocal ? *agoraLocal : instanteFixo(); }
    std::uint64_t aleatorio64() override { return ++contadorAleatorio; }
    int bytesDaMarca = mid::kTamanhoDaMarca;
    QByteArray aleatorio16() override { return QByteArray(bytesDaMarca, 'M'); }

    // ConexaoDoBancoReal
    mid::Resultado<QByteArray> bancoDaConexaoReal() override
    {
        diario.append("banco:conexao");
        if (falha("conexao")) {
            return std::unexpected(falsoErro("conexao"));
        }
        // Gancho da pré-troca (6c2): o banco da conexão muda depois de ponto:P5.
        if (conexaoMudaDepoisDeP5 && diario.contains(QStringLiteral("ponto:P5"))) {
            return QByteArray("notalivre_produto_trocado");
        }
        // Gancho da troca (6c3): o banco da conexão muda depois da gravação dos dados da troca.
        if (conexaoMudaDepoisDaGravacao && gravouDadosDaTroca()) {
            return QByteArray("notalivre_produto_trocado");
        }
        if (conexaoMudaDepoisDoPrimeiroDrop && temEntradaComPrefixo(QStringLiteral("real:drop:"))) {
            return QByteArray("outro_banco");
        }
        if (conexaoMudaDepoisDaListagem && temEntradaComPrefixo(QStringLiteral("arquivo:listar"))) {
            return QByteArray("outro_banco");
        }
        if (conexaoMudaDepoisDoPrimeiroRemover && temEntradaComPrefixo(QStringLiteral("arquivo:remover:"))) {
            return QByteArray("outro_banco");
        }
        return conexao;
    }

    mid::Resultado<mid::IdentidadeDoServidor> identidadeDoServidor() override
    {
        diario.append("origem:identidade");
        return mid::IdentidadeDoServidor{QByteArray("MySQL"), QByteArray("8.4.7")};
    }

    mid::Resultado<QByteArray> lerIsolamento() override
    {
        diario.append("origem:isolamento");
        if (falha("origem:isolamento")) {
            return std::unexpected(falsoErro("origem:isolamento"));
        }
        ++leiturasDeIsolamento;
        if (trocaIsolamentoNaLeitura > 0 && leiturasDeIsolamento == trocaIsolamentoNaLeitura) {
            if (isolamentoFalhaNaTroca) {
                return std::unexpected(falsoErro("origem:isolamento"));
            }
            return isolamentoTrocado;
        }
        return QByteArray("REPEATABLE-READ");
    }

    mid::Resultado<void> travar(mid::Trava trava) override
    {
        const QString nome = nomeDaTrava(trava);
        if (falha("travar:" + nome)) {
            return std::unexpected(falsoErro("travar:" + nome));
        }
        diario.append("trava:" + nome + ":travar");
        ++travas[trava];
        return {};
    }

    mid::Resultado<void> destravar(mid::Trava trava) override
    {
        const QString nome = nomeDaTrava(trava);
        const auto posse = travas.find(trava);
        if (posse == travas.end()) {
            diario.append("trava:" + nome + ":destravar:sem_posse");
            return std::unexpected(erroComCodigo("migracao.trava_falhou"));
        }
        diario.append("trava:" + nome + ":destravar");
        if (--posse->second == 0) {
            travas.erase(posse);
        }
        if (falha("destravar:" + nome)) {
            return std::unexpected(falsoErro("destravar:" + nome));
        }
        return {};
    }

    // LeituraDaOrigem
    mid::Resultado<void> leituraConsistente(const std::function<mid::Resultado<void>()>& corpo) override
    {
        diario.append("origem:transacao:inicio");
        emLeituraConsistente = true;
        auto resultado = corpo();
        emLeituraConsistente = false;
        diario.append("origem:transacao:fim");
        return resultado;
    }

    mid::Resultado<sql::BancoDescrito> descreverOrigem() override
    {
        diario.append("origem:descrever");
        sql::BancoDescrito banco;
        for (const Tabela& tabela : origem) {
            banco.tabelas.push_back(tabela.descricao);
        }
        return banco;
    }

    mid::Resultado<std::vector<sql::LinhaMigracaoBanco>> lerMigracoesOrigem() override
    {
        diario.append("origem:migracoes");
        // Gancho da troca (6c3): a releitura depois de real:troca: falha (a troca pode ter acontecido; a conferência é incerta).
        if (releituraFalhaDepoisDaTroca && temEntradaComPrefixo(QStringLiteral("real:troca:"))) {
            return std::unexpected(falsoErro("origem:migracoes"));
        }
        std::vector<sql::LinhaMigracaoBanco> linhas;
        const Tabela* migracoes = tabelaOrigem("nl_migracao");
        if (migracoes == nullptr) {
            return linhas;
        }
        for (const Linha& linha : migracoes->linhas) {
            linhas.push_back(sql::LinhaMigracaoBanco{static_cast<int>(std::get<qint64>(linha.at(0))),
                                                     std::get<QByteArray>(linha.at(2)),
                                                     static_cast<int>(std::get<qint64>(linha.at(4)))});
        }
        // Gancho da pré-troca (6c2): o real perde uma migração depois de ponto:P5.
        if (migracoesMudamDepoisDeP5 && diario.contains(QStringLiteral("ponto:P5")) && !linhas.empty()) {
            linhas.pop_back();
        }
        // Gancho da pré-troca (6c2b): o real ganha a versão 2 do catálogo (checksum de dois) depois de ponto:P5.
        if (migracoesGanhamDepoisDeP5 && diario.contains(QStringLiteral("ponto:P5"))) {
            linhas.push_back(sql::LinhaMigracaoBanco{2, checksumDe('B'), 1});
        }
        return linhas;
    }

    // PosseDasTravas (NL-3.1d, 6c2): uma posse por trava, com o ponto de falha da trava.
    mid::Resultado<bool> possuiABase() override
    {
        diario << QStringLiteral("posse:base");
        if (falha(QStringLiteral("posse:base"))) {
            return std::unexpected(falsoErro("posse:base"));
        }
        if (posseCaiDepoisDoPrimeiroDrop && temEntradaComPrefixo(QStringLiteral("real:drop:"))) {
            return false;
        }
        return posseDaBase;
    }

    mid::Resultado<bool> possuiORestauro() override
    {
        diario << QStringLiteral("posse:restauro");
        if (falha(QStringLiteral("posse:restauro"))) {
            return std::unexpected(falsoErro("posse:restauro"));
        }
        return posseDoRestauro;
    }

    // TrocaNoTemporario (NL-3.1d, 6c2): a marca é a linha 1 da tabela-marca do temporário pedido.
    mid::Resultado<QByteArray> lerValorDaMarca(mid::BancoReservado banco) override
    {
        diario << QStringLiteral("troca:marca:ler");
        if (falha(QStringLiteral("troca:marca:ler"))) {
            return std::unexpected(falsoErro("troca:marca:ler"));
        }
        const Tabela* marca = tabelaTempDe(banco, QByteArray(NL_TABELA_DA_MARCA));
        if (marca == nullptr || marca->linhas.isEmpty()) {
            return QByteArray();   // ausente: a pré-troca recusa como divergente
        }
        const sql::Valor& valor = marca->linhas.first().value(1);
        if (const auto* bytes = std::get_if<QByteArray>(&valor)) {
            return *bytes;
        }
        return QByteArray();
    }

    mid::Resultado<void> gravarDadosDaTroca(mid::BancoReservado banco, const QByteArray& valorDaMarca,
                                            const mid::DadosDaTroca& dados) override
    {
        const QString nome = dados.copia ? dados.copia->texto() : QString();
        diario << QStringLiteral("troca:gravar:%1:%2:%3:%4")
                      .arg(QString::fromUtf8(dados.dona), QString::number(dados.versaoAnterior),
                           QString::number(dados.versaoNova), nome);
        if (falha(QStringLiteral("troca:gravar"))) {
            return std::unexpected(falsoErro("troca:gravar"));
        }
        Tabela* marca = tabelaTempDe(banco, QByteArray(NL_TABELA_DA_MARCA));
        if (marca == nullptr) {
            return std::unexpected(erroComCodigo("teste.sem_marca"));
        }
        // Como o literal do G: uma linha, com o valor da marca; qualquer outra contagem é divergência.
        sql::Linha* alvo = nullptr;
        int casadas = 0;
        for (sql::Linha& linha : marca->linhas) {
            if (valoresIguais(linha.value(1), sql::Valor(valorDaMarca))) {
                alvo = &linha;
                ++casadas;
            }
        }
        if (casadas != 1) {
            return std::unexpected(erroComCodigo("migracao.marca_divergente"));
        }
        // As colunas da troca, na ordem do DDL da marca (id, valor, dona, versao_anterior, versao_nova, troca_em,
        // nome_da_copia, resultado_pos_troca). O instante é do servidor: a falsa não o tem e grava nulo.
        alvo->resize(8);
        (*alvo)[2] = sql::Valor(dados.dona);
        (*alvo)[3] = sql::Valor(qint64(dados.versaoAnterior));
        (*alvo)[4] = sql::Valor(qint64(dados.versaoNova));
        (*alvo)[5] = trocaGravaInstante ? sql::Valor(agoraSegundosUtc) : sql::Valor(sql::Nulo{});
        (*alvo)[6] = sql::Valor(nome.toUtf8());
        (*alvo)[7] = sql::Valor(sql::Nulo{});
        // Gancho da troca (6c3, emenda E7b): a marca muda depois da gravação; a conferência de antes do RENAME a acha.
        if (marcaMudaDepoisDaGravacao) {
            marca->linhas.first()[1] = sql::Valor(QByteArray(mid::kTamanhoDaMarca, 'X'));
        }
        return {};
    }

    // TrocaNoReal (NL-3.1d, 6c3). Ordem fixa: grava real:troca: no diário, depois confere sessão e falha, depois aplica.
    mid::Resultado<void> executarTroca(const sql::Ddl& renomear, sql::ParVersoes, sql::LugarAnterior lugar,
                                       sql::BancoDeTrabalho banco) override
    {
        diario << QStringLiteral("real:troca:") + QString::fromUtf8(renomear.texto());
        if (sessoesAbertas > 0 || emLeituraConsistente) {
            return std::unexpected(erroComCodigo("teste.sessao_aberta_na_troca"));
        }
        if (falha(QStringLiteral("real:troca"))) {
            return std::unexpected(falsoErro("real:troca"));
        }
        if (trocaSemEfeito) {
            return {};
        }
        aplicarTroca(lugar, banco, !trocaSemMarca);
        if (trocaFalhaDepoisDoEfeito) {
            return std::unexpected(falsoErro("real:troca"));
        }
        return {};
    }

    mid::Resultado<void> gravarResultadoPosTroca(sql::LugarAnterior lugar, mid::ResultadoPosTroca resultado) override
    {
        const bool primeiro = lugar == sql::LugarAnterior::Primeiro;
        const bool aprovada = resultado == mid::ResultadoPosTroca::Aprovada;
        diario << QStringLiteral("real:resultado:") + (primeiro ? QStringLiteral("primeiro") : QStringLiteral("segundo")) + QStringLiteral(":")
                      + (aprovada ? QStringLiteral("aprovada") : QStringLiteral("retido"));
        if (falha(QStringLiteral("real:resultado"))) {
            return std::unexpected(falsoErro("real:resultado"));
        }
        std::optional<sql::Linhas>& marca = primeiro ? marcaPrimeiro : marcaSegundo;
        if (marca && !marca->empty()) {
            // Linha de oito colunas do temporário: resultado_pos_troca é a última (índice 7); de seis, o índice 5.
            const qsizetype coluna = (*marca)[0].size() == 8 ? 7 : 5;
            (*marca)[0][coluna] = sql::Valor(qint64(aprovada ? 1 : 2));
        }
        return {};
    }

    // Aplica o RENAME no mundo: as tabelas do real sem prefixo de anterior ganham o do lugar; as do temporário do banco pedido
    // vão para o real; a marca vira a do lugar (marcaPrimeiro ou marcaSegundo). Com comMarca falso, a marca fica no temporário.
    void aplicarTroca(sql::LugarAnterior lugar, sql::BancoDeTrabalho banco, bool comMarca)
    {
        const bool primeiro = lugar == sql::LugarAnterior::Primeiro;
        const QByteArray prefixo = primeiro ? QByteArray("nl_ant_") : QByteArray("nl_ant2_");
        for (Tabela& tabela : origem) {
            if (!tabela.descricao.nome.startsWith("nl_ant")) {
                tabela.descricao.nome = prefixo + tabela.descricao.nome;
            }
        }
        std::optional<TemporarioFalso>& do_banco = tempDe(banco == sql::BancoDeTrabalho::Segundo ? mid::BancoReservado::Segundo
                                                                                                 : mid::BancoReservado::Primeiro);
        if (!do_banco) {
            return;
        }
        std::vector<Tabela> mover;
        std::vector<Tabela> ficam;
        for (const Tabela& tabela : do_banco->tabelas) {
            const bool eMarca = tabela.descricao.nome == QByteArray(NL_TABELA_DA_MARCA);
            (eMarca && !comMarca ? ficam : mover).push_back(tabela);
        }
        for (const Tabela& tabela : mover) {
            if (tabela.descricao.nome == QByteArray(NL_TABELA_DA_MARCA)) {
                Tabela noReal = tabela;
                noReal.descricao.nome = prefixo + QByteArray("marca");
                origem.push_back(noReal);
                (primeiro ? marcaPrimeiro : marcaSegundo) = tabela.linhas;
            } else {
                origem.push_back(tabela);
            }
        }
        do_banco->tabelas = ficam;
    }

    // Diário: houve algum evento com esse prefixo; e a gravação dos dados da troca (ganchos de depois da gravação).
    bool temEntradaComPrefixo(const QString& prefixo) const
    {
        for (const QString& evento : diario) {
            if (evento.startsWith(prefixo)) {
                return true;
            }
        }
        return false;
    }

    bool gravouDadosDaTroca() const { return temEntradaComPrefixo(QStringLiteral("troca:gravar:")); }

    mid::Resultado<qint64> contarLinhas(const mid::EntradaDeCopia& entrada) override
    {
        diario.append("origem:contar:" + QString::fromUtf8(entrada.catalogo.tabela));
        if (falha("origem:contar")) {
            return std::unexpected(falsoErro("origem:contar"));
        }
        const Tabela* tabela = tabelaOrigem(entrada.catalogo.tabela.toByteArray());
        return tabela == nullptr ? 0 : static_cast<qint64>(tabela->linhas.size());
    }

    mid::Resultado<Linhas> lerPaginaOrigem(const mid::EntradaDeCopia& entrada,
                                           const std::optional<Linha>& aposChave) override
    {
        const qint64 tamanhoNoDevice = saidaAtual == nullptr ? 0 : saidaAtual->size();
        diario.append("origem:pagina:" + QString::fromUtf8(entrada.catalogo.tabela) + "@" + QString::number(tamanhoNoDevice));
        if (falha("origem:pagina")) {
            return std::unexpected(falsoErro("origem:pagina"));
        }
        const Tabela* tabela = tabelaOrigem(entrada.catalogo.tabela.toByteArray());
        if (tabela == nullptr) {
            return Linhas{};
        }
        return paginaDepois(tabela->linhas, aposChave, tamanhoPagina);
    }

    // ConsultaDoTemporario
    mid::Resultado<std::optional<mid::TemporarioLido>> lerTemporario(mid::BancoReservado banco) override
    {
        const bool segundo = banco == mid::BancoReservado::Segundo;
        diario.append(segundo ? "temp2:ler" : "temp:ler");
        if (falha(segundo ? "temp2:ler" : "temp:ler")) {
            return std::unexpected(falsoErro(segundo ? "temp2:ler" : "temp:ler"));
        }
        const std::optional<TemporarioFalso>& do_banco = tempDe(banco);
        if (!do_banco) {
            return std::optional<mid::TemporarioLido>{};
        }
        mid::TemporarioLido lido;
        lido.charset = do_banco->charset;
        lido.collation = do_banco->collation;
        for (const Tabela& tabela : do_banco->tabelas) {
            lido.tabelas.push_back(tabela.descricao);
        }
        return std::optional<mid::TemporarioLido>{lido};
    }

    mid::Resultado<std::unique_ptr<mid::SessaoDeLeitura>> abrirSessaoDeLeitura(mid::BancoReservado banco) override
    {
        const bool segundo = banco == mid::BancoReservado::Segundo;
        diario.append(segundo ? "leitura2:abrir" : "leitura:abrir");
        if (falha(segundo ? "leitura2:abrir" : "leitura:abrir")) {
            return std::unexpected(falsoErro(segundo ? "leitura2:abrir" : "leitura:abrir"));
        }
        std::unique_ptr<mid::SessaoDeLeitura> sessao = std::make_unique<SessaoLeituraFalsa>(*this, banco);
        ++sessoesAbertas;   // NL-3.1d, 6c3: o destrutor da sessão subtrai (decisão 6)
        return sessao;
    }

    // DdlDoTemporario: só os literais exatos dos dois nomes reservados; qualquer outro DDL é recusado.
    // O CREATE do primeiro nome sai de ddlCriarTemporario(Primeiro): a falsa não usa o atalho sem argumento (DA-3.1d.8).
    mid::Resultado<void> executarDdl(const sql::Ddl& ddl) override
    {
        const QString texto = QString::fromUtf8(ddl.texto());
        diario.append("ddl:" + texto);
        if (texto == QString::fromUtf8(mid::ddlCriarTemporario(mid::BancoReservado::Primeiro).texto())) {
            return criarTemporario(mid::BancoReservado::Primeiro);
        }
        if (texto == QString::fromUtf8(mid::ddlCriarTemporario(mid::BancoReservado::Segundo).texto())) {
            return criarTemporario(mid::BancoReservado::Segundo);
        }
        const QString prefixo1 = QStringLiteral("DROP TABLE notalivre_restauro.");
        const QString prefixo2 = QStringLiteral("DROP TABLE notalivre_restauro2.");
        if (texto.startsWith(prefixo1) || texto.startsWith(prefixo2)) {
            const bool segundo = texto.startsWith(prefixo2);
            if (falha("temp:apagar")) {
                return std::unexpected(falsoErro("temp:apagar"));
            }
            std::optional<TemporarioFalso>& do_banco = tempDe(segundo ? mid::BancoReservado::Segundo : mid::BancoReservado::Primeiro);
            if (!do_banco) {
                return std::unexpected(erroComCodigo("teste.sem_temporario"));
            }
            const QByteArray nome = texto.mid((segundo ? prefixo2 : prefixo1).size()).toUtf8();
            for (auto it = do_banco->tabelas.begin(); it != do_banco->tabelas.end(); ++it) {
                if (it->descricao.nome == nome) {
                    do_banco->tabelas.erase(it);
                    return {};
                }
            }
            return std::unexpected(erroComCodigo("teste.sem_tabela"));
        }
        return std::unexpected(erroComCodigo("teste.ddl_desconhecido"));
    }

    mid::Resultado<std::unique_ptr<mid::SessaoDeEscrita>> abrirSessaoDeEscrita(mid::BancoReservado banco) override
    {
        const bool segundo = banco == mid::BancoReservado::Segundo;
        diario.append(segundo ? "sessao2:abrir" : "sessao:abrir");
        if (falha(segundo ? "sessao2:abrir" : "sessao:abrir")) {
            return std::unexpected(falsoErro(segundo ? "sessao2:abrir" : "sessao:abrir"));
        }
        std::unique_ptr<mid::SessaoDeEscrita> sessao = std::make_unique<SessaoEscritaFalsa>(*this, banco);
        ++sessoesAbertas;   // NL-3.1d, 6c3: o destrutor da sessão subtrai (decisão 6)
        return sessao;
    }

    // RegistroDaMigracao (NL-3.1d, 6c4): o nome vem do tipo; os campos saem como no formato esperado pelo teste.
    void registrar(const mid::EventoDaMigracao& evento) noexcept override
    {
        const QString nome = evento.tipo == mid::TipoDoEvento::Fim ? QStringLiteral("migracao.fim")
                                                                   : QStringLiteral("migracao.recusa");
        eventos.append(QStringLiteral("%1 codigo=%2 versaoAnterior=%3 versaoNova=%4 tabelas=%5 tamanhoBytes=%6 duracaoMs=%7")
                           .arg(nome, QString::fromUtf8(evento.codigo), QString::number(evento.versaoAnterior),
                                QString::number(evento.versaoNova), QString::number(evento.tabelas),
                                QString::number(evento.tamanhoBytes), QString::number(evento.duracaoMs)));
    }

    // RegistroDaMigracao da limpeza (NL-3.1d, 7d): grava migracao.limpeza com a ação em texto fixo, o lugar, o instante e o código.
    void registrarLimpeza(const mid::EventoDaLimpeza& evento) noexcept override
    {
        const QString acao = [&evento] {
            switch (evento.acao) {
            case mid::AcaoDaLimpeza::ApagarTabelaDoAnterior: return QStringLiteral("apagar_tabela_do_anterior");
            case mid::AcaoDaLimpeza::RenomearCopia: return QStringLiteral("renomear_copia");
            case mid::AcaoDaLimpeza::ApagarMarcaDoAnterior: return QStringLiteral("apagar_marca_do_anterior");
            case mid::AcaoDaLimpeza::RemoverCopia: return QStringLiteral("remover_copia");
            case mid::AcaoDaLimpeza::LugarParado: return QStringLiteral("lugar_parado");
            }
            return QStringLiteral("acao_desconhecida");
        }();
        eventos.append(QStringLiteral("migracao.limpeza acao=%1 lugar=%2 instanteServidor=%3 codigo=%4")
                           .arg(acao, QString::number(evento.lugar), QString::number(evento.instanteServidor),
                                QString::fromUtf8(evento.codigo)));
    }

    // RelogioDaMigracao (NL-3.1d, 6c4): começa em 1000 e soma 7 a cada leitura.
    std::int64_t agoraMs() noexcept override
    {
        const std::int64_t atual = relogioMs;
        relogioMs += 7;
        return atual;
    }

    // Tamanho da única cópia publicada no mundo (zero se não houve cópia).
    qint64 tamanhoDaUltimaCopia() const { return arquivos.empty() ? 0 : arquivos.begin()->second.size(); }

    // ArquivosDaCopia
    mid::Resultado<std::unique_ptr<mid::SaidaCopia>> abrirArquivoNovo(const mid::NomeDaCopia& nome) override
    {
        diario.append("arquivo:novo");
        if (falha("arquivo:novo")) {
            return std::unexpected(falsoErro("arquivo:novo"));
        }
        std::unique_ptr<mid::SaidaCopia> saida = std::make_unique<SaidaFalsa>(*this, nome.texto());
        return saida;
    }

    mid::Resultado<std::unique_ptr<mid::LeituraCopia>> abrirArquivoParaLeitura(const mid::NomeDaCopia& nome) override
    {
        diario.append("arquivo:abrir");
        ++aberturas;
        if (falha("arquivo:abrir")) {
            return std::unexpected(falsoErro("arquivo:abrir"));
        }
        const auto encontrado = arquivos.find(nome.texto());
        if (encontrado == arquivos.end()) {
            return std::unexpected(erroComCodigo("copia.ausente"));
        }
        QByteArray bytes = aberturas == trocaNaAbertura ? substituto : encontrado->second;
        std::unique_ptr<mid::LeituraCopia> leitura = std::make_unique<LeituraFalsa>(std::move(bytes));
        return leitura;
    }

    std::optional<TemporarioFalso>& tempDe(mid::BancoReservado banco) { return banco == mid::BancoReservado::Segundo ? temp2 : temp; }

    Tabela* tabelaTempDe(mid::BancoReservado banco, const QByteArray& nome)
    {
        std::optional<TemporarioFalso>& do_banco = tempDe(banco);
        if (!do_banco) {
            return nullptr;
        }
        for (Tabela& tabela : do_banco->tabelas) {
            if (tabela.descricao.nome == nome) {
                return &tabela;
            }
        }
        return nullptr;
    }

    // Cria um dos dois bancos reservados. Ponto `_preso` devolve o código do diretório preso (D20).
    mid::Resultado<void> criarTemporario(mid::BancoReservado banco)
    {
        const bool segundo = banco == mid::BancoReservado::Segundo;
        const QString ponto = segundo ? QStringLiteral("temp2:criar") : QStringLiteral("temp:criar");
        if (falha(ponto + QStringLiteral("_preso"))) {
            return std::unexpected(erroComCodigo("sql.diretorio_do_banco_existe"));
        }
        if (falha(ponto)) {
            return std::unexpected(falsoErro(ponto));
        }
        std::optional<TemporarioFalso>& do_banco = tempDe(banco);
        if (do_banco) {
            return std::unexpected(erroComCodigo("teste.ja_existe"));
        }
        do_banco = TemporarioFalso{};
        return {};
    }

    // LimpezaNoReal (NL-3.1d, 7b): o DROP do anterior no real; o DROP da marca zera a marca do lugar.
    mid::Resultado<void> apagarDoAnterior(const sql::Ddl& apagar, sql::LugarAnterior lugar, int) override
    {
        const QString texto = QString::fromUtf8(apagar.texto());
        diario << QStringLiteral("real:drop:") + texto;
        if (copiaSomeDepoisDoPrimeiroDrop) {
            const auto& marcaDoLugar = lugar == sql::LugarAnterior::Primeiro ? marcaPrimeiro : marcaSegundo;
            if (marcaDoLugar && !marcaDoLugar->isEmpty()) {
                const QByteArray citada = std::get<QByteArray>(marcaDoLugar->first().at(marcaDoLugar->first().size() == 8 ? 6 : 4));
                const QString radical = QString::fromUtf8(citada.chopped(QByteArray(".nlcopia").size()));
                for (auto it = arquivos.begin(); it != arquivos.end();) {
                    const bool mesmaCopia = it->first == radical + QStringLiteral(".nlcopia")
                                            || (it->first.startsWith(radical + QStringLiteral("-R")) && it->first.endsWith(QStringLiteral(".nlcopia")));
                    it = mesmaCopia ? arquivos.erase(it) : std::next(it);
                }
            }
        }
        const bool marca = texto.endsWith(QStringLiteral("marca"));
        const QString ponto = marca ? QStringLiteral("real:drop_marca") : QStringLiteral("real:drop");
        if (falha(ponto)) {
            return std::unexpected(falsoErro(ponto));
        }
        const QByteArray nome = texto.mid(QStringLiteral("DROP TABLE ").size()).toUtf8();
        for (auto it = origem.begin(); it != origem.end(); ++it) {
            if (it->descricao.nome == nome) {
                origem.erase(it);
                if (marca) {
                    (lugar == sql::LugarAnterior::Primeiro ? marcaPrimeiro : marcaSegundo).reset();
                }
                return {};
            }
        }
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }

    // ArquivosDaRetencao (NL-3.1d, 7b): a pasta de cópias da falsa é o mapa `arquivos`.
    mid::Resultado<std::vector<QByteArray>> listarCopias() override
    {
        diario << QStringLiteral("arquivo:listar");
        if (falha(QStringLiteral("arquivo:listar"))) {
            return std::unexpected(falsoErro("arquivo:listar"));
        }
        std::vector<QByteArray> nomes;
        for (const auto& par : arquivos) {
            nomes.push_back(par.first.toUtf8());
        }
        return nomes;
    }

    mid::Resultado<void> conferirCopia(const QByteArray& nome) override
    {
        diario << QStringLiteral("arquivo:conferir:") + QString::fromUtf8(nome);
        if (falha(QStringLiteral("arquivo:conferir"))) {
            return std::unexpected(falsoErro("arquivo:conferir"));
        }
        if (arquivos.find(QString::fromUtf8(nome)) == arquivos.end()) {
            return std::unexpected(erroComCodigo("copia.ausente"));
        }
        return {};
    }

    mid::Resultado<QByteArray> renomearComR(const QByteArray& nome, std::chrono::system_clock::time_point saida) override
    {
        const qint64 segundos = std::chrono::duration_cast<std::chrono::seconds>(saida.time_since_epoch()).count();
        const QString carimbo = QDateTime::fromSecsSinceEpoch(segundos, QTimeZone::utc()).toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
        const QString de = QString::fromUtf8(nome);
        const QString para = de.chopped(QStringLiteral(".nlcopia").size()) + QStringLiteral("-R") + carimbo + QStringLiteral(".nlcopia");
        diario << QStringLiteral("arquivo:renomear:%1:%2").arg(de, para);
        if (falha(QStringLiteral("arquivo:renomear"))) {
            return std::unexpected(falsoErro("arquivo:renomear"));
        }
        const auto encontrada = arquivos.find(de);
        if (encontrada == arquivos.end()) {
            return std::unexpected(erroComCodigo("copia.ausente"));
        }
        if (arquivos.find(para) != arquivos.end()) {
            return std::unexpected(erroComCodigo("copia.destino_existe"));
        }
        const QByteArray bytes = encontrada->second;
        arquivos.erase(encontrada);
        arquivos[para] = bytes;
        return para.toUtf8();
    }

    mid::Resultado<void> removerCopia(const QByteArray& nome) override
    {
        diario << QStringLiteral("arquivo:remover:") + QString::fromUtf8(nome);
        if (falha(QStringLiteral("arquivo:remover"))) {
            return std::unexpected(falsoErro("arquivo:remover"));
        }
        if (removerInseguro.contains(nome)) {
            return std::unexpected(erroComCodigo("copia.arquivo_inseguro"));
        }
        const auto encontrada = arquivos.find(QString::fromUtf8(nome));
        if (encontrada == arquivos.end()) {
            return std::unexpected(erroComCodigo("copia.ausente"));
        }
        arquivos.erase(encontrada);
        return {};
    }

    mid::Resultado<void> conferirIntegridade(const QByteArray& nome) override
    {
        if (falha(QStringLiteral("arquivo:integridade"))) {
            return std::unexpected(falsoErro("arquivo:integridade"));
        }
        if (copiasCorrompidas.contains(nome)) {
            return std::unexpected(erroComCodigo("copia.arquivo_corrompido"));
        }
        return {};
    }

    bool falha(const QString& ponto) const
    {
        if (lancar.contains(ponto)) {
            throw std::runtime_error("lançou de propósito");
        }
        return falhas.contains(ponto);
    }

    Tabela* tabelaOrigem(const QByteArray& nome)
    {
        for (Tabela& tabela : origem) {
            if (tabela.descricao.nome == nome) {
                return &tabela;
            }
        }
        return nullptr;
    }

    Tabela* tabelaTemp(const QByteArray& nome)
    {
        if (!temp) {
            return nullptr;
        }
        for (Tabela& tabela : temp->tabelas) {
            if (tabela.descricao.nome == nome) {
                return &tabela;
            }
        }
        return nullptr;
    }

    QList<QByteArray> nomesTemp() const
    {
        QList<QByteArray> nomes;
        if (temp) {
            for (const Tabela& tabela : temp->tabelas) {
                nomes.append(tabela.descricao.nome);
            }
        }
        return nomes;
    }

    static QString nomeDaTrava(mid::Trava trava)
    {
        switch (trava) {
        case mid::Trava::BaseDoMigrador:
            return QStringLiteral("base");
        case mid::Trava::RestauroDoTemporario:
            return QStringLiteral("restauro");
        case mid::Trava::MigracaoEmCurso:
            return QStringLiteral("migrando");
        }
        std::unreachable();
    }
};

// Fechar uma sessão a tira da contagem (NL-3.1d, 6c3, decisão 6): a troca só roda com a contagem zerada.
SessaoLeituraFalsa::~SessaoLeituraFalsa() { --falsa_.sessoesAbertas; }
SessaoEscritaFalsa::~SessaoEscritaFalsa() { --falsa_.sessoesAbertas; }

mid::Resultado<QByteArray> SessaoLeituraFalsa::bancoDaSessao()
{
    falsa_.diario.append("leitura:banco");
    return falsa_.sessaoLeituraBanco;
}

mid::Resultado<Linhas> SessaoLeituraFalsa::lerPagina(const mid::EntradaDeCopia& entrada, const std::optional<Linha>& aposChave)
{
    falsa_.diario.append("leitura:pagina:" + QString::fromUtf8(entrada.catalogo.tabela));
    Tabela* tabela = falsa_.tabelaTempDe(banco_, entrada.catalogo.tabela.toByteArray());
    if (tabela == nullptr) {
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }
    return paginaDepois(tabela->linhas, aposChave, falsa_.tamanhoPagina);
}

mid::Resultado<QByteArray> SessaoEscritaFalsa::bancoDaSessao()
{
    falsa_.diario.append("sessao:banco");
    if (falsa_.falha("sessao:banco")) {
        return std::unexpected(falsoErro("sessao:banco"));
    }
    if (falsa_.sessaoBanco) {
        return *falsa_.sessaoBanco;
    }
    return QByteArray(banco_ == mid::BancoReservado::Segundo ? NL_NOME_DO_TEMPORARIO2 : NL_NOME_DO_TEMPORARIO);
}

mid::Resultado<void> SessaoEscritaFalsa::criarMarca(const QByteArray& valor)
{
    falsa_.diario.append("sessao:marca");
    if (falsa_.falha("sessao:marca")) {
        return std::unexpected(falsoErro("sessao:marca"));
    }
    if (!falsa_.tempDe(banco_)) {
        return std::unexpected(erroComCodigo("teste.sem_temporario"));
    }
    falsa_.tempDe(banco_)->tabelas.push_back(Tabela{tabelaMarcaBanco(), Linhas{Linha{Valor(qint64(1)), Valor(valor)}}});
    return {};
}

mid::Resultado<void> SessaoEscritaFalsa::migrarAsPrimeiras(std::size_t quantidade)
{
    falsa_.diario.append("sessao:migrar:" + QString::number(quantidade));
    const int chamada = ++falsa_.chamadasDeMigrar;
    if (falsa_.falha("sessao:migrar") || falsa_.migracaoFalhaNaChamada == chamada) {
        return std::unexpected(falsoErro("sessao:migrar"));
    }
    if (!falsa_.tempDe(banco_) || quantidade > falsa_.migracoesDoBinario.size()) {
        return std::unexpected(erroComCodigo("teste.schema"));
    }
    std::vector<Tabela> criadas;
    for (const Tabela& tabela : falsa_.origem) {
        // A migração real só cria as tabelas do catálogo; o anterior do real nunca vai ao temporário (6a4).
        if (tabela.descricao.nome.startsWith(NL_PREFIXO_DO_ANTERIOR) || tabela.descricao.nome.startsWith(NL_PREFIXO_DO_ANTERIOR2)) {
            continue;
        }
        // Decisão 5a (6b2): tabela que já está no temporário mantém as suas linhas; a nl_migracao só ganha as versões que faltam.
        const Tabela* jaNoTemp = falsa_.tabelaTempDe(banco_, tabela.descricao.nome);
        Linhas linhas = jaNoTemp != nullptr ? jaNoTemp->linhas : Linhas{};
        if (tabela.descricao.nome == "nl_migracao") {
            for (qsizetype i = linhas.size(); i < static_cast<qsizetype>(quantidade); ++i) {
                const sql::Migracao& migracao = falsa_.migracoesDoBinario[static_cast<std::size_t>(i)];
                linhas.append(Linha{Valor(qint64(migracao.versao)), Valor(migracao.descricao.toUtf8()),
                                    Valor(migracao.checksum), Valor(QByteArray("2026-11-27 10:00:00.000000")),
                                    Valor(qint64(1))});
            }
        }
        criadas.push_back(Tabela{tabela.descricao, linhas});
    }
    // A migração não apaga a tabela-marca que a restauração já criou antes dela.
    if (const Tabela* marca = falsa_.tabelaTempDe(banco_, NL_TABELA_DA_MARCA); marca != nullptr) {
        criadas.push_back(*marca);
    }
    falsa_.tempDe(banco_)->tabelas = criadas;
    // Decisão 5b (6b2): na segunda chamada, o N do temporário é montado pelo teste (coluna nova, tabela nova, valor alterado).
    if (falsa_.alterarNaMigracaoParaN && chamada == 2) {
        falsa_.alterarNaMigracaoParaN(falsa_.tempDe(banco_)->tabelas);
    }
    return {};
}

mid::Resultado<void> SessaoEscritaFalsa::inserirPagina(const mid::EntradaDeCopia& entrada, const Linhas& pagina)
{
    const QString nome = QString::fromUtf8(entrada.catalogo.tabela);
    falsa_.diario.append("sessao:inserir:" + nome + ":" + QString::number(pagina.size()));
    if (falsa_.falha("sessao:inserir")) {
        return std::unexpected(falsoErro("sessao:inserir"));
    }
    Tabela* tabela = falsa_.tabelaTempDe(banco_, entrada.catalogo.tabela.toByteArray());
    if (tabela == nullptr) {
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }
    for (const Linha& linha : pagina) {
        tabela->linhas.append(linha);
    }
    return {};
}

mid::Resultado<qint64> SessaoEscritaFalsa::atualizarMigracao(const Linha& linhaDaCopia)
{
    falsa_.diario.append("sessao:atualizar:" + QString::number(std::get<qint64>(linhaDaCopia.at(0))));
    if (falsa_.falha("sessao:atualizar")) {
        return std::unexpected(falsoErro("sessao:atualizar"));
    }
    Tabela* migracoes = falsa_.tabelaTempDe(banco_, "nl_migracao");
    if (migracoes == nullptr) {
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }
    qint64 afetadas = 0;
    for (Linha& linha : migracoes->linhas) {
        if (valoresIguais(linha.at(0), linhaDaCopia.at(0)) && valoresIguais(linha.at(2), linhaDaCopia.at(2))) {
            linha[1] = linhaDaCopia.at(1);
            linha[3] = linhaDaCopia.at(3);
            linha[4] = linhaDaCopia.at(4);
            ++afetadas;
        }
    }
    return afetadas;
}

SaidaFalsa::SaidaFalsa(FalsaOperacoes& falsa, QString nome) : falsa_(falsa), nome_(std::move(nome)), buffer_(&bytes_)
{
    buffer_.open(QIODevice::WriteOnly);
    falsa_.saidaAtual = &buffer_;
}

SaidaFalsa::~SaidaFalsa()
{
    if (falsa_.saidaAtual == &buffer_) {
        falsa_.saidaAtual = nullptr;
    }
}

mid::Resultado<void> SaidaFalsa::publicar()
{
    falsa_.diario.append("arquivo:publicar");
    if (falsa_.falha("arquivo:publicar")) {
        return std::unexpected(falsoErro("arquivo:publicar"));
    }
    falsa_.arquivos[nome_] = bytes_;
    return {};
}

// Estado de um teste: banco real com itens e nl_migracao, duas migrações do binário.
// Observador falso da migração (6a3): cada ponto chegado vai ao diário como ponto:Pn, na ordem.
class ObservadorFalso final : public mid::ObservadorDaMigracao {
public:
    explicit ObservadorFalso(FalsaOperacoes& ops) : ops_(ops) {}

    // Ação opcional depois do diário, no ponto dado: muda o real antes da C1 (D1, 6a4). chegou é noexcept: a ação não lança.
    std::optional<mid::PontoDaMigracao> mudaEm;
    std::function<void(FalsaOperacoes&)> mudanca;

    void chegou(mid::PontoDaMigracao ponto) noexcept override
    {
        ops_.diario << QStringLiteral("ponto:P%1").arg(static_cast<int>(ponto) + 1);
        if (mudaEm && *mudaEm == ponto && mudanca) {
            mudanca(ops_);
        }
    }

private:
    FalsaOperacoes& ops_;
};

struct Mundo {
    FalsaOperacoes ops;
    mid::CatalogoDeCopia catalogo;

    Mundo() : catalogo(catalogoDeTeste())
    {
        ops.migracoesDoBinario = catalogo.migracoes;
        ops.origem.push_back(Tabela{tabelaItensBanco(), Linhas{linhaItem(1, "alfa"), linhaItem(2, "beta"),
                                                              linhaItem(3, "gama")}});
        ops.origem.push_back(Tabela{tabelaMigracaoBanco(),
                                    Linhas{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1),
                                           linhaMigracao(2, "dois", 'B', "2026-11-27 10:00:00.000000", 1)}});
    }

    Tabela* itens() { return ops.tabelaOrigem("t_itens"); }
};

mid::OperacoesDaGeracao geracaoDe(FalsaOperacoes& f) { return mid::OperacoesDaGeracao{f, f, f, f}; }
mid::OperacoesDaRestauracao restauracaoDe(FalsaOperacoes& f) { return mid::OperacoesDaRestauracao{f, f, f, f, f}; }
mid::OperacoesDaConferencia conferenciaDe(FalsaOperacoes& f) { return mid::OperacoesDaConferencia{f, f, f}; }

// Gera a cópia com gerarCopia. Usado só pelo slot de geração.
mid::Resultado<mid::CopiaGerada> gerar(Mundo& mundo)
{
    auto operacoes = geracaoDe(mundo.ops);
    return mid::gerarCopia(operacoes, mundo.catalogo);
}

mid::CopiaGerada instalar(FalsaOperacoes& ops, const QByteArray& bytes, const mid::NomeDaCopia& nome)
{
    ops.arquivos[nome.texto()] = bytes;
    return mid::CopiaGerada{nome, bytes.size(), sha256(bytes)};
}

struct SecaoDeTeste {
    QByteArray nome;
    std::vector<sql::ColunaCopia> colunas;
    Linhas linhas;
};

std::optional<QByteArray> escreverCopia(const sql::CabecalhoCopia& cabecalho, const std::vector<SecaoDeTeste>& secoes)
{
    QByteArray bytes;
    QBuffer destino(&bytes);
    if (!destino.open(QIODevice::WriteOnly)) {
        return std::nullopt;
    }
    sql::EscritorCopia escritor(destino);
    if (!escritor.iniciar(cabecalho, secoes.size())) {
        return std::nullopt;
    }
    for (const SecaoDeTeste& secao : secoes) {
        if (!escritor.abrirSecao(secao.nome, secao.colunas, secao.linhas.size())) {
            return std::nullopt;
        }
        for (const Linha& linha : secao.linhas) {
            if (!escritor.escreverLinha(linha)) {
                return std::nullopt;
            }
        }
        if (!escritor.fecharSecao()) {
            return std::nullopt;
        }
    }
    if (!escritor.terminar()) {
        return std::nullopt;
    }
    return bytes;
}

sql::CabecalhoCopia cabecalhoDeTeste()
{
    sql::CabecalhoCopia cabecalho;
    cabecalho.instanteUtcSegundos = 1798761600;
    cabecalho.versaoApp = QByteArray("1.0.0");
    cabecalho.familiaServidor = QByteArray("MySQL");
    cabecalho.versaoServidor = QByteArray("8.4.7");
    cabecalho.migracoes = {sql::MigracaoCopia{1, checksumDe('A')}, sql::MigracaoCopia{2, checksumDe('B')}};
    return cabecalho;
}

std::vector<sql::ColunaCopia> colunasDoCatalogo(const mid::EntradaDeCopia& entrada)
{
    std::vector<sql::ColunaCopia> colunas;
    for (const sql::ColunaCatalogo& coluna : entrada.catalogo.colunas) {
        colunas.push_back(sql::ColunaCopia{coluna.nome.toByteArray(), coluna.tipo});
    }
    return colunas;
}

// Cópia do estado atual do mundo, escrita pelo escritor da Foundation (o que a geração escreveria, sem gerarCopia).
std::optional<QByteArray> bytesDoMundo(Mundo& mundo)
{
    std::vector<SecaoDeTeste> secoes;
    for (const mid::EntradaDeCopia& entrada : mundo.catalogo.tabelas) {
        Tabela* tabela = mundo.ops.tabelaOrigem(entrada.catalogo.tabela.toByteArray());
        if (tabela == nullptr) {
            return std::nullopt;
        }
        secoes.push_back(SecaoDeTeste{entrada.catalogo.tabela.toByteArray(), colunasDoCatalogo(entrada), tabela->linhas});
    }
    return escreverCopia(cabecalhoDeTeste(), secoes);
}

std::optional<mid::CopiaGerada> copiaDoMundo(Mundo& mundo)
{
    const auto bytes = bytesDoMundo(mundo);
    if (!bytes) {
        return std::nullopt;
    }
    return instalar(mundo.ops, *bytes, mid::nomeDaCopia(instanteFixo(), mundo.ops.aleatorio64()));
}

// Bytes de uma cópia com uma linha de itens trocada. Não é instalada: serve de arquivo trocado.
std::optional<QByteArray> copiaAlternativa(Mundo& mundo)
{
    Tabela* itens = mundo.itens();
    const Linha antes = itens->linhas.at(0);
    itens->linhas[0] = linhaItem(1, "trocada");
    auto bytes = bytesDoMundo(mundo);
    itens->linhas[0] = antes;
    return bytes;
}

const QStringList kDiarioDeTrocaNaPrimeiraPassada = {
    QStringLiteral("banco:conexao"),
    QStringLiteral("trava:base:travar"),
    QStringLiteral("trava:restauro:travar"),
    QStringLiteral("arquivo:abrir"),
    QStringLiteral("trava:restauro:destravar"),
    QStringLiteral("trava:base:destravar"),
};

// NL-3.1d, 7b (R7b): operações da migração sobre a falsa, o estado lido por estadoDoBanco e as fixtures da retenção na abertura.
// Os ajudantes conferem a própria montagem (QVERIFY2) antes da primeira asserção de cada linha (emenda 3 da ordem, seção 3.5).

mid::OperacoesDaMigracao operacoesDe(Mundo& mundo)
{
    return mid::OperacoesDaMigracao{mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops,
                                    mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops, mundo.ops};
}

// Real em k=1: a migração de número 2 some da origem (a origem só tem as duas primeiras).
void realEmK1(Mundo& m)
{
    m.ops.tabelaOrigem("nl_migracao")->linhas.removeLast();
}

// Cópia de renomeada (tst_migracao_banco.cpp:233-237): as duas ficam no mesmo namespace anônimo, então esta tem outro nome.
sql::TabelaBanco renomeadaFalsa(sql::TabelaBanco t, const char* nome)
{
    t.nome = nome;
    return t;
}

qint64 segundosDo(std::chrono::system_clock::time_point instante)
{
    return std::chrono::duration_cast<std::chrono::seconds>(instante.time_since_epoch()).count();
}

// T0 da retenção: os segundos de instanteFixo(), o instante do servidor da montagem.
qint64 segundosT0()
{
    return segundosDo(instanteFixo());
}

// Texto do resumo da retenção: os cinco contadores pedidos pela linha, ou o código do erro.
QString textoDoAnterior(const std::expected<mid::ResumoDaRetencao, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QString::fromStdString(resultado.error().codigo());
    }
    const mid::ResumoDaRetencao& r = *resultado;
    return QStringLiteral("apagados=%1 gravados=%2 retidos=%3 semcopia=%4 renomeadas=%5")
        .arg(r.anterioresApagados)
        .arg(r.resultadosGravados)
        .arg(r.retidos)
        .arg(r.anterioresSemCopia)
        .arg(r.copiasRenomeadas);
}

// Texto dos contadores da remoção de cópias (ordem 4.3, 7c): removidas, guardadas e ignoradas, ou o código do erro.
QString textoDasCopias(const std::expected<mid::ResumoDaRetencao, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QString::fromStdString(resultado.error().codigo());
    }
    const mid::ResumoDaRetencao& r = *resultado;
    return QStringLiteral("removidas=%1 guardadas=%2 ignoradas=%3")
        .arg(r.copiasRemovidas)
        .arg(r.copiasGuardadas)
        .arg(r.copiasIgnoradas);
}

// Linha da marca no formato do real (seis colunas, na ordem do SELECT): dona, k, N, troca, nome e resultado.
sql::Linha marcaDoRealDaFalsa(const QByteArray& dona, qint64 k, qint64 n, qint64 troca, const QByteArray& nome, qint64 resultado)
{
    return sql::Linha{sql::Valor(dona), sql::Valor(k), sql::Valor(n), sql::Valor(troca), sql::Valor(nome), sql::Valor(resultado)};
}

QByteArray nomeDaMarcaPrimeira(Mundo& m)
{
    const sql::Linha& linha = m.ops.marcaPrimeiro->first();
    return std::get<QByteArray>(linha.at(linha.size() == 8 ? 6 : 4));
}

// Estado lido do banco da falsa, pela função de decisão do estado (estado_migracao.h): não é erro quando o estado é legível.
bool estadoLegivel(Mundo& m, const mid::CatalogoDeCopia& produto)
{
    const std::vector<sql::EntradaCatalogo> catalogo = mid::entradasDoCatalogo(produto);
    std::vector<QByteArray> reais;
    qint64 versaoDoReal = 0;
    for (const Tabela& tabela : m.ops.origem) {
        reais.push_back(tabela.descricao.nome);
    }
    if (Tabela* migracoes = m.ops.tabelaOrigem("nl_migracao"); migracoes != nullptr) {
        for (const Linha& linha : migracoes->linhas) {
            versaoDoReal = std::max(versaoDoReal, std::get<qint64>(linha.at(0)));
        }
    }
    const auto primeiro = mid::marcaDaLinha(m.ops.lerMarca(sql::LugarAnterior::Primeiro).value_or(sql::Linhas{}));
    const auto segundo = mid::marcaDaLinha(m.ops.lerMarca(sql::LugarAnterior::Segundo).value_or(sql::Linhas{}));
    if (!primeiro || !segundo) {
        return false;
    }
    mid::EntradaDoEstado entrada;
    entrada.bancoDaConexao = m.ops.conexao;
    entrada.versaoDoReal = static_cast<int>(versaoDoReal);
    entrada.versaoDoBinario = static_cast<int>(produto.migracoes.size());
    entrada.tabelasDoReal = std::span<const QByteArray>(reais);
    entrada.marcaPrimeiro = *primeiro;
    entrada.marcaSegundo = *segundo;
    entrada.restoNoTrabalho = false;
    entrada.catalogo = std::span<const sql::EntradaCatalogo>(catalogo);
    return mid::estadoDoBanco(entrada).has_value();
}

// Real com um anterior guardado no lugar 1: a migração de k=1 para N=2, com o instante do servidor em T0. Confere o resultado.
void anteriorGuardado(Mundo& m)
{
    realEmK1(m);
    m.ops.trocaGravaInstante = true;
    m.ops.agoraSegundosUtc = segundosT0();
    mid::ObservadorDaMigracao observador;
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::migrarBanco(operacoes, m.catalogo, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QVERIFY2(resultado.has_value() && *resultado == mid::ResultadoDaMigracao::Migrado,
             "a montagem do anterior guardado não deu migrado");
    QVERIFY2(estadoLegivel(m, m.catalogo), "a leitura do estado depois do anterior guardado deu erro");
    m.ops.diario.clear();
}

// Real com dois anteriores: o lugar 1 ocupado por (k=1, N=2) com troca em T0 menos 1 h e a cópia no mapa, e a migração de
// (2, 3) guarda o lugar 2 com troca em T0. Devolve em `produto` o da migração (3 versões); a abertura usa outro, com os DROP de k=1 e k=2.
void doisAnterioresGuardados(Mundo& m, mid::CatalogoDeCopia& produto)
{
    produto = m.catalogo;
    sql::Migracao tres;
    tres.versao = 3;
    tres.descricao = QStringLiteral("tres");
    tres.checksum = checksumDe('C');
    produto.migracoes.push_back(tres);
    m.ops.migracoesDoBinario = produto.migracoes;
    comTrocas(produto, conjuntoDoPar(sql::ParVersoes{2, 3}, false));
    m.ops.origem.push_back(Tabela{renomeadaFalsa(tabelaItensBanco(), "nl_ant_t_itens"), sql::Linhas{}});
    m.ops.origem.push_back(Tabela{renomeadaFalsa(tabelaMigracaoBanco(), "nl_ant_nl_migracao"), sql::Linhas{}});
    m.ops.origem.push_back(Tabela{renomeadaFalsa(tabelaMarcaBanco(), "nl_ant_marca"), sql::Linhas{}});
    const QByteArray nome = mid::nomeDaCopia(instanteFixo() - std::chrono::hours(24), 0x1111111111111111ULL).texto().toLatin1();
    m.ops.arquivos[QString::fromLatin1(nome)] = QByteArray("copia do lugar 1");
    m.ops.marcaPrimeiro = sql::Linhas{marcaDoRealDaFalsa("notalivre_produto", 1, 2, segundosT0() - 3600, nome, 1)};
    m.ops.trocaGravaInstante = true;
    m.ops.agoraSegundosUtc = segundosT0();
    mid::ObservadorDaMigracao observador;
    auto operacoes = operacoesDe(m);
    const auto resultado = mid::migrarBanco(operacoes, produto, mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    QVERIFY2(resultado.has_value() && *resultado == mid::ResultadoDaMigracao::Migrado,
             "a montagem dos dois anteriores não deu migrado");
    QVERIFY2(estadoLegivel(m, produto), "a leitura do estado com os dois anteriores deu erro");
    m.ops.diario.clear();
}

// Produto da abertura com os DROP de k=1 e k=2 nos dois lugares (emenda 5 da ordem): a união dos dois pares.
mid::CatalogoDeCopia comOsDropsDeDoisPares(const mid::CatalogoDeCopia& produto)
{
    mid::CatalogoDeCopia saida = produto;
    const ConjuntoDeTroca um = conjuntoDoPar(sql::ParVersoes{1, 2}, false);
    const ConjuntoDeTroca dois = conjuntoDoPar(sql::ParVersoes{2, 3}, false);
    saida.dropsDoAnterior = um.dropsDoAnterior;
    saida.dropsDoAnterior.insert(saida.dropsDoAnterior.end(), dois.dropsDoAnterior.begin(), dois.dropsDoAnterior.end());
    return saida;
}

// Produto da abertura com a coluna `nome` de t_itens cifrada na versão 1 e ausente na versão 2 (ordem 3.3 e 3.5, item 6): as
// demais entradas do catálogo ficam como estão. Só para a abertura, nunca para migrar (a migração recusa a coluna que sai).
// A v2 leva as consultas literais sem `nome`, para casar com as colunas; a abertura não as executa.
mid::CatalogoDeCopia produtoComCifradaQueSai(const mid::CatalogoDeCopia& base)
{
    static const std::vector<sql::ColunaCatalogo> colunasV1 = {kColunasItens[0],
                                                               sql::ColunaCatalogo{"nome", kColunasItens[1].tipo, true}};
    static constexpr sql::ColunaCatalogo kColunasV2Span[] = {{"id", sql::TipoColunaCopia::Inteiro}};
    mid::EntradaDeCopia v1 = entradaItens();
    v1.catalogo.colunas = std::span<const sql::ColunaCatalogo>(colunasV1);
    v1.catalogo.versaoInicial = 1;
    v1.catalogo.versaoFinal = 1;
    mid::EntradaDeCopia v2{
        sql::EntradaCatalogo{
            "t_itens",
            kColunasV2Span,
            kChaveItens,
            sql::Consulta::de("SELECT id FROM t_itens ORDER BY id LIMIT 500"),
            sql::Consulta::de("SELECT id FROM t_itens WHERE id > ? ORDER BY id LIMIT 500"),
            sql::Consulta::de("INSERT INTO t_itens (id) VALUES (?)"),
        },
        sql::Consulta::de("SELECT COUNT(*) FROM t_itens"),
        false,
        sql::Ddl::de("DROP TABLE notalivre_restauro.t_itens"),
        sql::Ddl::de("DROP TABLE notalivre_restauro2.t_itens"),
    };
    v2.catalogo.versaoInicial = 2;
    mid::CatalogoDeCopia saida = base;
    std::vector<mid::EntradaDeCopia> tabelas;
    for (const mid::EntradaDeCopia& entrada : base.tabelas) {
        if (entrada.catalogo.tabela.toByteArray() == QByteArray("t_itens")) {
            tabelas.push_back(v1);
            tabelas.push_back(v2);
        } else {
            tabelas.push_back(entrada);
        }
    }
    saida.tabelas = tabelas;
    return saida;
}

} // namespace

#pragma GCC diagnostic pop
