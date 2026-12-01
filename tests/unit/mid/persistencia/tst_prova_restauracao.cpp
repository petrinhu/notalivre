// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da prova de restauração (NL-3.1c, passo 4, plano 5.2 e DA-3.1c.45): sem servidor. A falsa implementa as
// seis frentes e registra um diário único e ordenado, para provar o "antes de" de cada guarda. Toda asserção de resultado
// sai com o código no log (QVERIFY2), e nenhum slot depende de gerarCopia, exceto o de geração.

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
#include <map>
#include <memory>
#include <optional>
#include <set>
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
#include "restauracao.h"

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

mid::CatalogoDeCopia catalogoDeTeste()
{
    mid::CatalogoDeCopia catalogo;
    catalogo.versaoDoApp = QByteArray("1.0.0");
    catalogo.tabelas = {entradaItens(), entradaMigracao()};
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

// Falsa das seis frentes. O diário registra cada operação; `falhas` injeta falhas pelo nome do ponto (vários por vez).
class FalsaOperacoes final : public mid::FonteDeTempo,
                             public mid::ConexaoDoBancoReal,
                             public mid::LeituraDaOrigem,
                             public mid::ConsultaDoTemporario,
                             public mid::DdlDoTemporario,
                             public mid::ArquivosDaCopia {
public:
    QStringList diario;
    QByteArray conexao = QByteArray("notalivre_produto");
    std::optional<QByteArray> sessaoBanco;
    QByteArray sessaoLeituraBanco = QByteArray(NL_NOME_DO_TEMPORARIO);
    std::vector<Tabela> origem;
    std::vector<sql::Migracao> migracoesDoBinario;
    std::optional<TemporarioFalso> temp;
    std::optional<TemporarioFalso> temp2;
    std::map<QString, QByteArray> arquivos;
    std::set<mid::Trava> travas;
    QStringList falhas;
    QByteArray substituto;
    int trocaNaAbertura = 0;
    int aberturas = 0;
    std::size_t tamanhoPagina = 500;
    QIODevice* saidaAtual = nullptr;
    std::uint64_t contadorAleatorio = 0x1122334455667788ULL;

    // FonteDeTempo
    std::chrono::system_clock::time_point agora() override { return instanteFixo(); }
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
        return QByteArray("REPEATABLE-READ");
    }

    mid::Resultado<void> travar(mid::Trava trava) override
    {
        const QString nome = nomeDaTrava(trava);
        if (falha("travar:" + nome)) {
            return std::unexpected(falsoErro("travar:" + nome));
        }
        if (travas.contains(trava)) {
            return std::unexpected(erroComCodigo("copia.restauracao_ocupada"));
        }
        diario.append("trava:" + nome + ":travar");
        travas.insert(trava);
        return {};
    }

    mid::Resultado<void> destravar(mid::Trava trava) override
    {
        const QString nome = nomeDaTrava(trava);
        diario.append("trava:" + nome + ":destravar");
        travas.erase(trava);
        if (falha("destravar:" + nome)) {
            return std::unexpected(falsoErro("destravar:" + nome));
        }
        return {};
    }

    // LeituraDaOrigem
    mid::Resultado<void> leituraConsistente(const std::function<mid::Resultado<void>()>& corpo) override
    {
        diario.append("origem:transacao:inicio");
        auto resultado = corpo();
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
        return linhas;
    }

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
        return sessao;
    }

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

    bool falha(const QString& ponto) const { return falhas.contains(ponto); }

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
        return trava == mid::Trava::BaseDoMigrador ? QStringLiteral("base") : QStringLiteral("restauro");
    }
};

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
    if (falsa_.falha("sessao:migrar")) {
        return std::unexpected(falsoErro("sessao:migrar"));
    }
    if (!falsa_.tempDe(banco_) || quantidade > falsa_.migracoesDoBinario.size()) {
        return std::unexpected(erroComCodigo("teste.schema"));
    }
    std::vector<Tabela> criadas;
    for (const Tabela& tabela : falsa_.origem) {
        Linhas linhas;
        if (tabela.descricao.nome == "nl_migracao") {
            for (std::size_t i = 0; i < quantidade; ++i) {
                const sql::Migracao& migracao = falsa_.migracoesDoBinario[i];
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

} // namespace

class TstProvaRestauracao : public QObject
{
    Q_OBJECT

private slots:
    // Os 13 de antes.
    void nomeReservadoRecusadoAntesDeQualquerDdl();
    void nomeReservadoRecusadoAntesDeQualquerDdl_data();
    void arquivoTrocadoRecusadoAntesDoTemporario();
    void restoVazioReaproveitado();
    void restoVazioComOpcaoDiferenteRecusado();
    void restoVazioComOpcaoDiferenteRecusado_data();
    void restoComMarcaApagado();
    void restoAlheioRecusadoSemApagar();
    void restoAlheioRecusadoSemApagar_data();
    void sessaoForaDoTemporarioNaoEscreve();
    void linhaDivergenteReprova();
    void falhaEmCadaPassoDescartaOTemporario();
    void falhaEmCadaPassoDescartaOTemporario_data();
    void geracaoEntregaCadaPaginaAntesDaSeguinte();
    void restauracaoInserePorPaginaSemGuardarAsAnteriores();
    void arquivoTrocadoEntrePassadasRecusado();
    void arquivoTrocadoEntrePassadasRecusado_data();
    void colunasDaSecaoDivergentesRecusadasAntesDeInserir();

    // Os nove novos (DA-3.1c.45).
    void escopoDoBancoDeTrabalhoSempreDescarta();
    void escopoDoBancoDeTrabalhoSempreDescarta_data();
    void secoesDiferentesDoCatalogoRecusadas();
    void secoesDiferentesDoCatalogoRecusadas_data();
    void limpezaQueFalhaDevolveOErroPrimario();
    void limpezaQueFalhaDevolveOErroPrimario_data();
    void literaisDoTemporarioSaoOsDaConferencia();
    void arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade();
    void sessaoDeLeituraForaDoTemporarioRecusada();
    void mensagensSemCaminhoNomeOuValor();
    void conferenciaComLinhaAMaisOuAMenosReprova();
    void conferenciaComLinhaAMaisOuAMenosReprova_data();
    void marcaQueFalhaNoReaproveitamentoNaoApaga();

    // Passo 4a da NL-3.1d (DA-3.1d.8, .17, P6): descarte por tabela, sem DROP DATABASE, e o segundo nome reservado.
    void descarteSemDropDatabase();
    void descarteSemDropDatabase_data();
    void descarteApagaAMarcaPorUltimo();
    void descarteApagaAMarcaPorUltimo_data();
    void restoComMarcaEParteDoCatalogoApagadoPorTabela();
    void restoComMarcaEParteDoCatalogoApagadoPorTabela_data();
    void segundoNomeNasGuardasDoReservado();
    void segundoNomeNasGuardasDoReservado_data();

    // Passo 4b da NL-3.1d (DA-3.1d.8, P6, decisão 5): salto ao segundo nome, descarte sem preparo e resto no segundo.
    void segundoNomeSoComOPrimeiroPreso();
    void segundoNomeSoComOPrimeiroPreso_data();
    void descarteSemPreparoConfereOsLiterais();
};

void TstProvaRestauracao::nomeReservadoRecusadoAntesDeQualquerDdl_data()
{
    QTest::addColumn<QByteArray>("conexao");
    QTest::addColumn<bool>("recusa");
    QTest::newRow("nome igual ao reservado") << QByteArray(NL_NOME_DO_TEMPORARIO) << true;
    QTest::newRow("nome em maiusculas") << QByteArray("NOTALIVRE_RESTAURO") << true;
    QTest::newRow("conexao do produto passa a guarda") << QByteArray("notalivre_produto") << false;
}

void TstProvaRestauracao::nomeReservadoRecusadoAntesDeQualquerDdl()
{
    QFETCH(QByteArray, conexao);
    QFETCH(bool, recusa);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();
    mundo.ops.conexao = conexao;

    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    if (recusa) {
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.nome_reservado"));
        // Só a leitura do nome da conexão aconteceu: nem trava, nem arquivo, nem DDL.
        QCOMPARE(mundo.ops.diario, QStringList{QStringLiteral("banco:conexao")});
        QVERIFY(!mundo.ops.temp.has_value());
    } else {
        QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
        QCOMPARE(mundo.ops.diario.at(0), QStringLiteral("banco:conexao"));
        QCOMPARE(mundo.ops.diario.at(1), QStringLiteral("trava:base:travar"));
        QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte da restauração aceita");
    }
}

void TstProvaRestauracao::arquivoTrocadoRecusadoAntesDoTemporario()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    const auto outra = copiaAlternativa(mundo);
    QVERIFY2(outra.has_value(), "copia alternativa");
    mundo.ops.diario.clear();
    mundo.ops.substituto = *outra;
    mundo.ops.trocaNaAbertura = mundo.ops.aberturas + 1;

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.arquivo_trocado"));
    // Antes de qualquer comando ao temporário: a conexão e as travas vêm antes, o arquivo depois.
    QCOMPARE(mundo.ops.diario, kDiarioDeTrocaNaPrimeiraPassada);
    QVERIFY(!mundo.ops.temp.has_value());
}

void TstProvaRestauracao::restoVazioReaproveitado()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.temp = TemporarioFalso{};
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    // Sem CREATE e sem DROP: o banco vazio com as opções da criação é usado como está.
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:marca")));
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:migrar:2")));
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
    QVERIFY(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty());
}

void TstProvaRestauracao::restoVazioComOpcaoDiferenteRecusado_data()
{
    QTest::addColumn<QByteArray>("charset");
    QTest::addColumn<QByteArray>("collation");
    QTest::addColumn<bool>("comResto");
    QTest::newRow("charset diferente") << QByteArray("latin1") << QByteArray(NL_COLLATION_DO_TEMPORARIO) << false;
    QTest::newRow("collation diferente") << QByteArray(NL_CHARSET_DO_TEMPORARIO) << QByteArray("utf8mb4_general_ci") << false;
    // Emenda do CISO (passo 4a): resto com marca e t_itens, com charset diferente da criação. Tem de recusar sem DDL.
    QTest::newRow("resto_com_charset_diferente") << QByteArray("latin1") << QByteArray(NL_COLLATION_DO_TEMPORARIO) << true;
    // Passo 4b (decisão 5): resto com collation diferente da criação, mesmo charset. Nasce verde (decidirResto recusa).
    QTest::newRow("resto_com_collation_diferente") << QByteArray(NL_CHARSET_DO_TEMPORARIO) << QByteArray("utf8mb4_general_ci") << true;
}

void TstProvaRestauracao::restoVazioComOpcaoDiferenteRecusado()
{
    QFETCH(QByteArray, charset);
    QFETCH(QByteArray, collation);
    QFETCH(bool, comResto);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    TemporarioFalso opcoes{charset, collation, {}};
    if (comResto) {
        opcoes.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaItensBanco(), Linhas{}}};
    }
    mundo.ops.temp = opcoes;
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.banco_temporario_ocupado"));
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("temp:ler")));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
    QVERIFY(mundo.ops.temp.has_value());
    QCOMPARE(mundo.ops.temp->charset, charset);
    QCOMPARE(mundo.ops.temp->collation, collation);
}

void TstProvaRestauracao::restoComMarcaApagado()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    TemporarioFalso anterior;
    anterior.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{linhaItem(1, "antiga")}},
                        Tabela{tabelaItensBanco(), Linhas{linhaItem(9, "resto")}},
                        Tabela{tabelaMigracaoBanco(), Linhas{}}};
    mundo.ops.temp = anterior;
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    // Apaga só as tabelas do resto, sem CREATE e sem DROP DATABASE (DA-3.1d.8).
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:CREATE DATABASE")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP DATABASE")), 0);
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::restoAlheioRecusadoSemApagar_data()
{
    QTest::addColumn<int>("caso");
    QTest::addColumn<QStringList>("nomesEsperados");
    QTest::newRow("tabela alheia sem a marca") << 0 << QStringList{QStringLiteral("tabela_alheia")};
    QTest::newRow("so tabelas da copia sem a marca") << 1
        << QStringList{QStringLiteral("t_itens"), QStringLiteral("nl_migracao")};
    QTest::newRow("marca com tabela fora do catalogo") << 2
        << QStringList{QStringLiteral(NL_TABELA_DA_MARCA), QStringLiteral("tabela_alheia")};
}

void TstProvaRestauracao::restoAlheioRecusadoSemApagar()
{
    QFETCH(int, caso);
    QFETCH(QStringList, nomesEsperados);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    TemporarioFalso alheio;
    switch (caso) {
    case 0:
        alheio.tabelas = {Tabela{tabelaAlheiaBanco(), Linhas{}}};
        break;
    case 1:
        alheio.tabelas = {Tabela{tabelaItensBanco(), Linhas{linhaItem(1, "x")}}, Tabela{tabelaMigracaoBanco(), Linhas{}}};
        break;
    default:
        alheio.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaAlheiaBanco(), Linhas{}}};
        break;
    }
    mundo.ops.temp = alheio;
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.banco_temporario_ocupado"));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("temp:ler")));
    // Sequência exata dos nomes, não só a contagem: nada foi apagado nem trocado de lugar.
    QList<QByteArray> nomes = mundo.ops.nomesTemp();
    QStringList nomesTexto;
    for (const QByteArray& nome : nomes) {
        nomesTexto.append(QString::fromUtf8(nome));
    }
    QCOMPARE(nomesTexto, nomesEsperados);
}

void TstProvaRestauracao::sessaoForaDoTemporarioNaoEscreve()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.sessaoBanco = QByteArray("notalivre_produto");
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.sessao_fora_do_temporario"));
    // A conexão de escrita foi conferida (controle positivo), e nenhuma marca, migração ou inserção veio antes.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:banco")));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:marca")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:migrar")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir")), 0);
    // O banco foi criado antes da conferência da sessão, e o descarte vem depois dela (ordem, não só presença).
    const int criacao = posicaoDe(mundo.ops.diario, QStringLiteral("ddl:CREATE DATABASE"));
    const int conferencia = posicaoDe(mundo.ops.diario, QStringLiteral("sessao:banco"));
    QVERIFY2(criacao >= 0 && criacao < conferencia, "o CREATE vem antes da conferência da sessão");
    QVERIFY2(temEventoDepois(mundo.ops.diario, QStringLiteral("sessao:banco"), QStringLiteral("temp:ler")),
             "a leitura do descarte vem depois da conferência da sessão");
    QVERIFY(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstProvaRestauracao::linhaDivergenteReprova()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    auto conferencia = conferenciaDe(mundo.ops);
    QVERIFY2(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada).has_value(), "pristino passa");

    Tabela* itensTemp = mundo.ops.tabelaTemp("t_itens");
    QVERIFY(itensTemp != nullptr);
    itensTemp->linhas[1] = linhaItem(2, "trocada");
    QCOMPARE(codigoDe(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada)), QStringLiteral("copia.restauracao_divergente"));
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::falhaEmCadaPassoDescartaOTemporario_data()
{
    QTest::addColumn<QByteArray>("falha");
    QTest::addColumn<int>("troca");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<bool>("criou");
    // Antes da criação e a falha do próprio CREATE: nenhum DROP.
    QTest::newRow("conexao do app") << QByteArray("conexao") << 0 << QByteArray("teste.falha.conexao") << false;
    QTest::newRow("trava da base") << QByteArray("travar:base") << 0 << QByteArray("teste.falha.travar:base") << false;
    QTest::newRow("trava do restauro") << QByteArray("travar:restauro") << 0 << QByteArray("teste.falha.travar:restauro") << false;
    QTest::newRow("arquivo na primeira passada") << QByteArray("arquivo:abrir") << 0 << QByteArray("teste.falha.arquivo:abrir") << false;
    QTest::newRow("arquivo trocado na primeira passada") << QByteArray() << 1 << QByteArray("copia.arquivo_trocado") << false;
    QTest::newRow("leitura do resto") << QByteArray("temp:ler") << 0 << QByteArray("teste.falha.temp:ler") << false;
    QTest::newRow("falha do CREATE") << QByteArray("temp:criar") << 0 << QByteArray("teste.falha.temp:criar") << false;
    // Depois do CREATE com sucesso: DROP e conferência do SCHEMATA.
    QTest::newRow("abrir a sessao") << QByteArray("sessao:abrir") << 0 << QByteArray("teste.falha.sessao:abrir") << true;
    QTest::newRow("nome da sessao") << QByteArray("sessao:banco") << 0 << QByteArray("teste.falha.sessao:banco") << true;
    QTest::newRow("marca") << QByteArray("sessao:marca") << 0 << QByteArray("teste.falha.sessao:marca") << true;
    QTest::newRow("migracao") << QByteArray("sessao:migrar") << 0 << QByteArray("teste.falha.sessao:migrar") << true;
    QTest::newRow("insercao") << QByteArray("sessao:inserir") << 0 << QByteArray("teste.falha.sessao:inserir") << true;
    QTest::newRow("atualizacao da nl_migracao") << QByteArray("sessao:atualizar") << 0 << QByteArray("teste.falha.sessao:atualizar") << true;
    QTest::newRow("valor da marca com tamanho errado") << QByteArray("marca:tamanho") << 0 << QByteArray("copia.marca_invalida") << true;
    // Ramo !soltou de restaurar (DA-3.1c.50): a restauração já deu certo, e soltar a trava da base falha depois dela.
    // O banco era nosso, então o descarte roda (DROP) antes de devolver o erro da trava.
    QTest::newRow("trava da base que falha depois da restauracao") << QByteArray("destravar:base") << 0
        << QByteArray("teste.falha.destravar:base") << true;
    QTest::newRow("arquivo trocado na segunda passada") << QByteArray() << 2 << QByteArray("copia.arquivo_trocado") << true;
}

void TstProvaRestauracao::falhaEmCadaPassoDescartaOTemporario()
{
    QFETCH(QByteArray, falha);
    QFETCH(int, troca);
    QFETCH(QByteArray, codigo);
    QFETCH(bool, criou);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    const auto outra = copiaAlternativa(mundo);
    QVERIFY2(outra.has_value(), "copia alternativa");
    mundo.ops.diario.clear();
    if (falha == "marca:tamanho") {
        mundo.ops.bytesDaMarca = mid::kTamanhoDaMarca - 1;
    } else if (!falha.isEmpty()) {
        mundo.ops.falhas = QStringList{QString::fromUtf8(falha)};
    }
    mundo.ops.substituto = *outra;
    mundo.ops.trocaNaAbertura = troca;

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QString::fromUtf8(codigo));
    // descarteConferido mede o temp:ler depois do CREATE (a conferência do banco), e não o DROP.
    QCOMPARE(descarteConferido(mundo.ops.diario), criou);
    QVERIFY(!mundo.ops.temp.has_value() || mundo.ops.temp->tabelas.empty());
    QVERIFY(mundo.ops.travas.empty());
}

void TstProvaRestauracao::geracaoEntregaCadaPaginaAntesDaSeguinte()
{
    Mundo mundo;
    mundo.ops.tamanhoPagina = 3;
    for (qint64 id = 4; id <= 7; ++id) {
        mundo.itens()->linhas.append(linhaItem(id, "extra"));
    }
    mundo.ops.diario.clear();

    const auto gerada = gerar(mundo);
    QVERIFY2(gerada.has_value(), qPrintable(codigoDe(gerada)));
    // COUNT(*) de cada tabela antes da primeira página dela.
    for (const QString& tabela : {QStringLiteral("t_itens"), QStringLiteral("nl_migracao")}) {
        const int contagem = posicaoDe(mundo.ops.diario, QStringLiteral("origem:contar:") + tabela);
        const int primeiraPagina = posicaoDe(mundo.ops.diario, QStringLiteral("origem:pagina:") + tabela);
        QVERIFY2(contagem >= 0, "o COUNT aparece no diário");
        QVERIFY2(primeiraPagina > contagem, "o COUNT vem antes da primeira página");
    }
    // Cada página pede a seguinte só depois de a anterior estar no dispositivo: o tamanho cresce a cada pedido.
    QList<qint64> tamanhos;
    for (const QString& evento : mundo.ops.diario) {
        if (evento.startsWith(QStringLiteral("origem:pagina:t_itens@"))) {
            tamanhos.append(evento.section(QLatin1Char('@'), 1).toLongLong());
        }
    }
    QCOMPARE(tamanhos.size(), qsizetype(4));
    for (qsizetype i = 1; i < tamanhos.size(); ++i) {
        QVERIFY2(tamanhos.at(i) > tamanhos.at(i - 1), "a página anterior já estava no dispositivo");
    }
    const QByteArray bytes = mundo.ops.arquivos.at(gerada->nome.texto());
    QCOMPARE(sha256(bytes), gerada->sha256);
    QCOMPARE(gerada->tamanho, qint64(bytes.size()));
}

void TstProvaRestauracao::restauracaoInserePorPaginaSemGuardarAsAnteriores()
{
    Mundo mundo;
    for (qint64 id = 4; id <= 1203; ++id) {
        mundo.itens()->linhas.append(linhaItem(id, "lote"));
    }
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    QList<qint64> lotes;
    for (const QString& evento : mundo.ops.diario) {
        if (evento.startsWith(QStringLiteral("sessao:inserir:t_itens:"))) {
            lotes.append(evento.section(QLatin1Char(':'), 3).toLongLong());
        }
    }
    QCOMPARE(lotes, (QList<qint64>{500, 500, 203}));
    const Tabela* temporario = mundo.ops.tabelaTemp("t_itens");
    QVERIFY(temporario != nullptr);
    QCOMPARE(temporario->linhas.size(), qsizetype(1203));
    for (qsizetype i = 0; i < temporario->linhas.size(); ++i) {
        QCOMPARE(std::get<qint64>(temporario->linhas.at(i).at(0)), static_cast<qint64>(i + 1));
    }
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::arquivoTrocadoEntrePassadasRecusado_data()
{
    QTest::addColumn<bool>("naConferencia");
    QTest::newRow("troca na passada de insercao") << false;
    QTest::newRow("troca na passada de conferencia") << true;
}

void TstProvaRestauracao::arquivoTrocadoEntrePassadasRecusado()
{
    QFETCH(bool, naConferencia);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    const auto outra = copiaAlternativa(mundo);
    QVERIFY2(outra.has_value(), "copia alternativa");
    mundo.ops.substituto = *outra;

    if (!naConferencia) {
        // A passada de inserção é a segunda abertura: a troca entre a primeira e ela recusa antes de inserir.
        mundo.ops.trocaNaAbertura = 2;
        mundo.ops.diario.clear();
        auto operacoes = restauracaoDe(mundo.ops);
        const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.arquivo_trocado"));
        // Controle positivo: a migração rodou antes da segunda abertura, que é a que recusa.
        QVERIFY2(posicaoDe(mundo.ops.diario, QStringLiteral("sessao:migrar:2")) >= 0, "a migração rodou antes da recusa");
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir")), 0);
        QVERIFY(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty());
        return;
    }

    mundo.ops.diario.clear();
    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    // A conferência é a terceira abertura: a troca dela recusa antes de ler qualquer página do temporário.
    mundo.ops.trocaNaAbertura = mundo.ops.aberturas + 1;
    mundo.ops.diario.clear();
    auto conferencia = conferenciaDe(mundo.ops);
    QCOMPARE(codigoDe(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada)), QStringLiteral("copia.arquivo_trocado"));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("leitura:pagina")), 0);
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::colunasDaSecaoDivergentesRecusadasAntesDeInserir()
{
    Mundo mundo;
    // A seção de itens declara a coluna nome como BYTES, e o catálogo a quer como TEXTO.
    std::vector<sql::ColunaCopia> colunasDeMigracao;
    for (const sql::ColunaCatalogo& coluna : sql::entradaMigracoes().colunas) {
        colunasDeMigracao.push_back(sql::ColunaCopia{coluna.nome.toByteArray(), coluna.tipo});
    }
    const std::vector<sql::ColunaCopia> colunasDivergentes = {
        sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro},
        sql::ColunaCopia{QByteArray("nome"), sql::TipoColunaCopia::Bytes},
    };
    const auto bytes = escreverCopia(cabecalhoDeTeste(), {
        SecaoDeTeste{QByteArray("t_itens"), colunasDivergentes, Linhas{linhaItem(1, "alfa")}},
        SecaoDeTeste{QByteArray("nl_migracao"), colunasDeMigracao,
                     Linhas{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1),
                            linhaMigracao(2, "dois", 'B', "2026-11-27 10:00:00.000000", 1)}},
    });
    QVERIFY2(bytes.has_value(), "copia escrita à mão");
    const mid::CopiaGerada copia = instalar(mundo.ops, *bytes, mid::nomeDaCopia(instanteFixo(), 7));
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, copia);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.coluna_divergente"));
    // Controle positivo: a migração rodou antes da recusa. Nenhuma linha entrou, e o temporário foi descartado.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:migrar:2")));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir")), 0);
    QVERIFY(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty());
}

// ---------------------------------------------------------------------------------------------------------------------
// Os nove novos

void TstProvaRestauracao::escopoDoBancoDeTrabalhoSempreDescarta_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("corpo passa") << QByteArray("corpo passa");
    QTest::newRow("corpo falha") << QByteArray("corpo falha");
    QTest::newRow("descarte falha") << QByteArray("descarte falha");
    QTest::newRow("provarRestauracao de ponta a ponta") << QByteArray("prova");
}

void TstProvaRestauracao::escopoDoBancoDeTrabalhoSempreDescarta()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();
    if (caso == "descarte falha") {
        mundo.ops.falhas = QStringList{QStringLiteral("temp:apagar")};
    }
    auto operacoes = restauracaoDe(mundo.ops);
    auto conferencia = conferenciaDe(mundo.ops);

    mid::Resultado<void> resultado;
    if (caso == "prova") {
        resultado = mid::provarRestauracao(operacoes, conferencia, mundo.catalogo, *gerada);
        QVERIFY2(resultado.has_value(), qPrintable(codigoDe(resultado)));
        QVERIFY2(mundo.ops.diario.contains(QStringLiteral("leitura:banco")), "a conferência rodou dentro do escopo");
    } else {
        resultado = mid::comBancoDeTrabalho(operacoes, mundo.catalogo, *gerada, [&](mid::BancoDeTrabalho&) {
            if (caso == "corpo falha") {
                return mid::Resultado<void>(std::unexpected(erroComCodigo("teste.corpo")));
            }
            return mid::Resultado<void>{};
        });
        if (caso == "corpo falha") {
            QCOMPARE(codigoDe(resultado), QStringLiteral("teste.corpo"));
        } else if (caso == "descarte falha") {
            QCOMPARE(codigoDe(resultado), QStringLiteral("copia.descarte_incompleto"));
        } else {
            QVERIFY2(resultado.has_value(), qPrintable(codigoDe(resultado)));
        }
    }
    // Em todas as linhas o descarte está no diário, depois do que o corpo fez.
    const int drop = posicaoDe(mundo.ops.diario, QStringLiteral("ddl:DROP TABLE notalivre_restauro."));
    QVERIFY2(drop >= 0, "o descarte aparece no diário em todas as linhas");
    QVERIFY2(mundo.ops.travas.empty(), "nenhuma trava presa em nenhum caso, inclusive no descarte que falha");
}

void TstProvaRestauracao::secoesDiferentesDoCatalogoRecusadas_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("faltando no fim") << QByteArray("faltando");
    QTest::newRow("a mais") << QByteArray("a mais");
    QTest::newRow("repetida") << QByteArray("repetida");
    QTest::newRow("fora de ordem") << QByteArray("fora de ordem");
    QTest::newRow("nome desconhecido") << QByteArray("desconhecido");
}

void TstProvaRestauracao::secoesDiferentesDoCatalogoRecusadas()
{
    QFETCH(QByteArray, caso);
    Mundo mundo;
    const auto itensCols = colunasDoCatalogo(mundo.catalogo.tabelas[0]);
    const auto migracaoCols = colunasDoCatalogo(mundo.catalogo.tabelas[1]);
    const Linhas linhasItens{linhaItem(1, "alfa"), linhaItem(2, "beta"), linhaItem(3, "gama")};
    const Linhas linhasMigracao{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1),
                                linhaMigracao(2, "dois", 'B', "2026-11-27 10:00:00.000000", 1)};
    const SecaoDeTeste itens{QByteArray("t_itens"), itensCols, linhasItens};
    const SecaoDeTeste migracao{QByteArray("nl_migracao"), migracaoCols, linhasMigracao};
    std::vector<SecaoDeTeste> secoes;
    if (caso == "faltando") {
        secoes = {itens};
    } else if (caso == "a mais") {
        secoes = {itens, migracao, SecaoDeTeste{QByteArray("tabela_extra"), {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}}, Linhas{Linha{Valor(qint64(1))}}}};
    } else if (caso == "repetida") {
        secoes = {itens, itens};
    } else if (caso == "fora de ordem") {
        secoes = {migracao, itens};
    } else {
        secoes = {itens, SecaoDeTeste{QByteArray("tabela_fantasma"), {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}}, Linhas{Linha{Valor(qint64(1))}}}};
    }
    const auto bytes = escreverCopia(cabecalhoDeTeste(), secoes);
    QVERIFY2(bytes.has_value(), "copia escrita à mão");
    const mid::CopiaGerada copia = instalar(mundo.ops, *bytes, mid::nomeDaCopia(instanteFixo(), 11));
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, copia);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.secoes_divergentes"));
    // Controle positivo: a migração rodou antes da recusa (a conferência de seções vem depois do esquema).
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:migrar:2")));
    // Nenhuma linha da seção recusada entrou: a seção recusada nunca chega às operações de inserção ou atualização.
    if (caso == "a mais" || caso == "nome desconhecido") {
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir:tabela_")), 0);
    }
    if (caso == "repetida") {
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir:t_itens")), 1);
    }
    if (caso == "fora de ordem" || caso == "repetida") {
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:atualizar")), 0);
    }
    if (caso == "fora de ordem") {
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:inserir")), 0);
    }
    QVERIFY(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty());
}

void TstProvaRestauracao::limpezaQueFalhaDevolveOErroPrimario_data()
{
    QTest::addColumn<QStringList>("falhas");
    QTest::addColumn<QString>("trava");
    QTest::newRow("DROP que falha") << QStringList{QStringLiteral("sessao:inserir"), QStringLiteral("temp:apagar")} << QString();
    QTest::newRow("soltar a trava que falha") << QStringList{QStringLiteral("sessao:inserir"), QStringLiteral("destravar:restauro")} << QString();
    QTest::newRow("soltar a trava da base que falha") << QStringList{QStringLiteral("sessao:inserir"), QStringLiteral("destravar:base")} << QString();
}

void TstProvaRestauracao::limpezaQueFalhaDevolveOErroPrimario()
{
    QFETCH(QStringList, falhas);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();
    mundo.ops.falhas = falhas;

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    // A causa é a inserção que falhou; a limpeza que também falhou não a substitui.
    QCOMPARE(codigoDe(restaurada), QStringLiteral("teste.falha.sessao:inserir"));
    // As duas tentativas de limpeza aparecem no diário, mesmo quando a segunda falha.
    QVERIFY2(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP TABLE notalivre_restauro.")) > 0, "tentativa de DROP");
    QVERIFY2(mundo.ops.diario.contains(QStringLiteral("trava:restauro:destravar")), "tentativa de soltar a trava");
    QVERIFY2(mundo.ops.diario.contains(QStringLiteral("trava:base:destravar")), "tentativa de soltar a trava da base");
}

void TstProvaRestauracao::literaisDoTemporarioSaoOsDaConferencia()
{
    // Literais escritos aqui, à mão: um sabotar das macros do produto não os acompanha e fica vermelho.
    const auto textoDe = [](const nl::foundation::sql::Ddl& ddl) {
        return QByteArray(ddl.texto().data(), ddl.texto().size());
    };
    QCOMPARE(textoDe(mid::ddlCriarTemporario(mid::BancoReservado::Primeiro)),
             QByteArray("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"));
    QCOMPARE(textoDe(mid::ddlCriarTemporario(mid::BancoReservado::Segundo)),
             QByteArray("CREATE DATABASE notalivre_restauro2 CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"));
    QCOMPARE(textoDe(mid::ddlApagarMarca(mid::BancoReservado::Primeiro)),
             QByteArray("DROP TABLE notalivre_restauro.nl_restauro_marca"));
    QCOMPARE(textoDe(mid::ddlApagarMarca(mid::BancoReservado::Segundo)),
             QByteArray("DROP TABLE notalivre_restauro2.nl_restauro_marca"));
    QCOMPARE(textoDe(mid::ddlTabelaDaMarca()),
             QByteArray("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) NOT NULL, dona VARBINARY(256) NULL, versao_anterior INT NULL, versao_nova INT NULL, troca_em DATETIME NULL, nome_da_copia VARBINARY(128) NULL, resultado_pos_troca TINYINT NULL) ENGINE=InnoDB"));
    QCOMPARE(mid::kTamanhoDaMarca, 16);
}

void TstProvaRestauracao::arquivoTrocadoComCabecalhoRuimRecusadoPelaIdentidade()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    // Cabeçalho ruim (sem migrações, o que recusaria no schema) com rodapé consistente: só a identidade pega.
    sql::CabecalhoCopia ruim = cabecalhoDeTeste();
    ruim.migracoes.clear();
    const auto bytesRuins = escreverCopia(ruim, {
        SecaoDeTeste{QByteArray("t_itens"), colunasDoCatalogo(mundo.catalogo.tabelas[0]), mundo.itens()->linhas},
    });
    QVERIFY2(bytesRuins.has_value(), "copia com cabeçalho ruim");
    mundo.ops.arquivos[gerada->nome.texto()] = *bytesRuins;
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.arquivo_trocado"));
    // Sem parse: nenhuma consulta ao temporário veio antes da recusa da identidade.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("arquivo:abrir")));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("temp:")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
}

void TstProvaRestauracao::sessaoDeLeituraForaDoTemporarioRecusada()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));

    // A conexão de leitura da conferência aponta para o banco do produto: recusa antes de ler uma página.
    mundo.ops.sessaoLeituraBanco = QByteArray("notalivre_produto");
    mundo.ops.diario.clear();
    auto conferencia = conferenciaDe(mundo.ops);
    QCOMPARE(codigoDe(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada)), QStringLiteral("copia.sessao_fora_do_temporario"));
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("leitura:banco")));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("leitura:pagina")), 0);
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::mensagensSemCaminhoNomeOuValor()
{
    // Cada cenário de falha tem uma mensagem; nenhuma pode trazer caminho, nome da cópia, de tabela ou de coluna, nem valor.
    const QStringList proibidos = {
        QStringLiteral("/"), QStringLiteral("t_itens"), QStringLiteral("nl_migracao"), QStringLiteral("tabela_alheia"),
        QStringLiteral("tabela_extra"), QStringLiteral("tabela_fantasma"), QStringLiteral("alfa"), QStringLiteral("trocada"),
        QStringLiteral("notalivre_produto"), QStringLiteral("falha de teste"),
        QStringLiteral("notalivre_restauro"), QStringLiteral("copia-"), QStringLiteral(".nlcopia"), QStringLiteral("nl_restauro_marca"),
    };
    QStringList mensagens;

    {   // nome reservado
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.conexao = QByteArray("notalivre_restauro");
        auto operacoes = restauracaoDe(mundo.ops);
        mensagens.append(mensagemDe(mid::restaurar(operacoes, mundo.catalogo, *gerada)));
    }
    {   // arquivo trocado
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        const auto outra = copiaAlternativa(mundo);
        QVERIFY2(outra.has_value(), "copia alternativa");
        mundo.ops.substituto = *outra;
        mundo.ops.trocaNaAbertura = 1;
        auto operacoes = restauracaoDe(mundo.ops);
        mensagens.append(mensagemDe(mid::restaurar(operacoes, mundo.catalogo, *gerada)));
    }
    {   // sessão fora do temporário
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.sessaoBanco = QByteArray("notalivre_produto");
        auto operacoes = restauracaoDe(mundo.ops);
        mensagens.append(mensagemDe(mid::restaurar(operacoes, mundo.catalogo, *gerada)));
    }
    {   // banco ocupado por resto alheio
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.temp = TemporarioFalso{QByteArray(NL_CHARSET_DO_TEMPORARIO), QByteArray(NL_COLLATION_DO_TEMPORARIO), {Tabela{tabelaAlheiaBanco(), Linhas{}}}};
        auto operacoes = restauracaoDe(mundo.ops);
        mensagens.append(mensagemDe(mid::restaurar(operacoes, mundo.catalogo, *gerada)));
    }
    {   // descarte incompleto: a mensagem tem de ser a do produto, não a "falha de teste" da falsa
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.falhas = QStringList{QStringLiteral("temp:apagar")};
        auto operacoes = restauracaoDe(mundo.ops);
        auto conferencia = conferenciaDe(mundo.ops);
        const auto provada = mid::provarRestauracao(operacoes, conferencia, mundo.catalogo, *gerada);
        QVERIFY2(!provada.has_value(), "o descarte que falha tem de reprovar");
        const QString descarte = mensagemDe(provada);
        QCOMPARE(descarte, QStringLiteral("o banco reservado da restauração não foi apagado; a próxima restauração o recolhe"));
        mensagens.append(descarte);
    }
    {   // seções divergentes
        Mundo mundo;
        const auto bytes = escreverCopia(cabecalhoDeTeste(), {
            SecaoDeTeste{QByteArray("tabela_fantasma"), {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}}, Linhas{Linha{Valor(qint64(1))}}},
        });
        QVERIFY2(bytes.has_value(), "copia escrita à mão");
        const mid::CopiaGerada copia = instalar(mundo.ops, *bytes, mid::nomeDaCopia(instanteFixo(), 21));
        auto operacoes = restauracaoDe(mundo.ops);
        mensagens.append(mensagemDe(mid::restaurar(operacoes, mundo.catalogo, copia)));
    }
    QVERIFY2(mensagens.size() == 6, "os seis cenários devolveram mensagem");
    for (const QString& mensagem : mensagens) {
        QVERIFY2(!mensagem.isEmpty(), "cada cenário devolveu erro");
        for (const QString& proibido : proibidos) {
            QVERIFY2(!mensagem.contains(proibido), qPrintable("mensagem com dado proibido: " + proibido));
        }
    }
}

void TstProvaRestauracao::conferenciaComLinhaAMaisOuAMenosReprova_data()
{
    QTest::addColumn<bool>("aMais");
    QTest::newRow("uma linha a mais no temporario") << true;
    QTest::newRow("uma linha a menos no temporario") << false;
}

void TstProvaRestauracao::conferenciaComLinhaAMaisOuAMenosReprova()
{
    QFETCH(bool, aMais);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    auto conferencia = conferenciaDe(mundo.ops);
    QVERIFY2(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada).has_value(), "pristino passa");

    Tabela* itensTemp = mundo.ops.tabelaTemp("t_itens");
    QVERIFY(itensTemp != nullptr);
    if (aMais) {
        itensTemp->linhas.append(linhaItem(4, "extra"));
    } else {
        itensTemp->linhas.removeLast();
    }
    QCOMPARE(codigoDe(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada)), QStringLiteral("copia.restauracao_divergente"));
    QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
}

void TstProvaRestauracao::marcaQueFalhaNoReaproveitamentoNaoApaga()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.temp = TemporarioFalso{};
    mundo.ops.falhas = QStringList{QStringLiteral("sessao:marca")};
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("teste.falha.sessao:marca"));
    // O banco vazio era reaproveitado, não criado: a marca que falha não o torna nosso, e nenhum DROP sai.
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:CREATE")), 0);
    QVERIFY(mundo.ops.temp.has_value());
}

// ---------------------------------------------------------------------------------------------------------------------
// Passo 4a da NL-3.1d (DA-3.1d.8, .17 e P6): o descarte é um DROP TABLE por tabela, a marca por último, e o segundo
// nome reservado entra nas guardas. Os esperados são escritos à mão.

void TstProvaRestauracao::descarteSemDropDatabase_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("prova_completa") << QByteArray("prova_completa");
    QTest::newRow("falha_na_insercao") << QByteArray("falha_na_insercao");
}

void TstProvaRestauracao::descarteSemDropDatabase()
{
    QFETCH(QByteArray, caso);
    const QStringList esperados = {
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.t_itens"),
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_migracao"),
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_restauro_marca"),
    };
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();
    auto operacoes = restauracaoDe(mundo.ops);
    if (caso == "prova_completa") {
        auto conferencia = conferenciaDe(mundo.ops);
        const auto provada = mid::provarRestauracao(operacoes, conferencia, mundo.catalogo, *gerada);
        QCOMPARE(dropsDo(mundo.ops.diario), esperados);
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP DATABASE")), 0);
        QVERIFY2(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty(), "o temporário existe e fica vazio");
        QVERIFY2(provada.has_value(), qPrintable(codigoDe(provada)));
    } else {
        mundo.ops.falhas = QStringList{QStringLiteral("sessao:inserir")};
        const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QCOMPARE(codigoDe(restaurada), QStringLiteral("teste.falha.sessao:inserir"));
        QCOMPARE(dropsDo(mundo.ops.diario), esperados);
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP DATABASE")), 0);
        QVERIFY2(mundo.ops.temp.has_value() && mundo.ops.temp->tabelas.empty(), "o temporário existe e fica vazio");
    }
}

void TstProvaRestauracao::descarteApagaAMarcaPorUltimo_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("resto_lido_com_a_marca_primeiro") << QByteArray("resto_lido_com_a_marca_primeiro");
    QTest::newRow("descarte_depois_da_prova") << QByteArray("descarte_depois_da_prova");
}

void TstProvaRestauracao::descarteApagaAMarcaPorUltimo()
{
    QFETCH(QByteArray, caso);
    const QStringList esperados = {
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.t_itens"),
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_migracao"),
        QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_restauro_marca"),
    };
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.diario.clear();
    auto operacoes = restauracaoDe(mundo.ops);
    if (caso == "resto_lido_com_a_marca_primeiro") {
        // A marca vem antes das tabelas no banco lido: o descarte apaga as tabelas e a marca por último.
        TemporarioFalso resto;
        resto.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{linhaItem(1, "antiga")}},
                         Tabela{tabelaItensBanco(), Linhas{linhaItem(9, "resto")}},
                         Tabela{tabelaMigracaoBanco(), Linhas{}}};
        mundo.ops.temp = resto;
        const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QCOMPARE(dropsAntesDaSessao(mundo.ops.diario), esperados);
        QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
    } else {
        auto conferencia = conferenciaDe(mundo.ops);
        const auto provada = mid::provarRestauracao(operacoes, conferencia, mundo.catalogo, *gerada);
        QCOMPARE(dropsDo(mundo.ops.diario), esperados);
        QVERIFY2(provada.has_value(), qPrintable(codigoDe(provada)));
    }
}

void TstProvaRestauracao::restoComMarcaEParteDoCatalogoApagadoPorTabela_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QStringList>("dropsEsperados");
    QTest::newRow("so_a_marca") << QByteArray("so_a_marca") << QByteArray()
        << QStringList{QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_restauro_marca")};
    QTest::newRow("marca_e_nl_migracao") << QByteArray("marca_e_nl_migracao") << QByteArray()
        << QStringList{QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_migracao"),
                       QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_restauro_marca")};
    QTest::newRow("marca_e_t_itens") << QByteArray("marca_e_t_itens") << QByteArray()
        << QStringList{QStringLiteral("ddl:DROP TABLE notalivre_restauro.t_itens"),
                       QStringLiteral("ddl:DROP TABLE notalivre_restauro.nl_restauro_marca")};
    QTest::newRow("literal_de_outra_tabela") << QByteArray("literal_de_outra_tabela") << QByteArray("copia.catalogo_invalido")
        << QStringList{};
    QTest::newRow("literal_do_outro_nome") << QByteArray("literal_do_outro_nome") << QByteArray("copia.catalogo_invalido")
        << QStringList{};
    QTest::newRow("tabela_sem_entrada") << QByteArray("tabela_sem_entrada") << QByteArray("copia.descarte_incompleto")
        << QStringList{};
}

void TstProvaRestauracao::restoComMarcaEParteDoCatalogoApagadoPorTabela()
{
    QFETCH(QByteArray, caso);
    QFETCH(QByteArray, codigo);
    QFETCH(QStringList, dropsEsperados);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    TemporarioFalso resto;
    if (caso == "so_a_marca") {
        resto.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}};
    } else if (caso == "marca_e_nl_migracao" || caso == "tabela_sem_entrada") {
        resto.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaMigracaoBanco(), Linhas{}}};
    } else if (caso == "marca_e_t_itens") {
        resto.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaItensBanco(), Linhas{}}};
    }
    if (caso == "literal_de_outra_tabela") {
        // O literal do primeiro nome da t_itens aponta para a nl_migracao: a conferência recusa antes de qualquer DDL.
        mundo.catalogo.tabelas[0].apagarNoPrimeiro = sql::Ddl::de("DROP TABLE notalivre_restauro.nl_migracao");
    } else if (caso == "literal_do_outro_nome") {
        mundo.catalogo.tabelas[0].apagarNoPrimeiro = sql::Ddl::de("DROP TABLE notalivre_restauro2.t_itens");
    } else if (caso == "tabela_sem_entrada") {
        // Catálogo só com a t_itens: a nl_migracao do resto não tem entrada e o descarte não pode passar calado.
        mundo.catalogo.tabelas.erase(mundo.catalogo.tabelas.begin() + 1);
    }
    if (!resto.tabelas.empty()) {
        mundo.ops.temp = resto;
    }
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QString::fromUtf8(codigo));
    QCOMPARE(dropsAntesDaSessao(mundo.ops.diario), dropsEsperados);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:CREATE DATABASE")), 0);
}

void TstProvaRestauracao::segundoNomeNasGuardasDoReservado_data()
{
    QTest::addColumn<QByteArray>("caso");
    QTest::newRow("eh_nome_reservado") << QByteArray("eh_nome_reservado");
    QTest::newRow("guarda_m8") << QByteArray("guarda_m8");
    QTest::newRow("resto_alheio_no_segundo") << QByteArray("resto_alheio_no_segundo");
    QTest::newRow("sessao_no_outro_nome") << QByteArray("sessao_no_outro_nome");
    QTest::newRow("leitura_no_outro_nome") << QByteArray("leitura_no_outro_nome");
}

void TstProvaRestauracao::segundoNomeNasGuardasDoReservado()
{
    QFETCH(QByteArray, caso);
    if (caso == "eh_nome_reservado") {
        const QStringList respostas = {
            mid::ehNomeReservado(QByteArrayView("notalivre_restauro2")) ? QStringLiteral("sim") : QStringLiteral("nao"),
            mid::ehNomeReservado(QByteArrayView("NOTALIVRE_RESTAURO2")) ? QStringLiteral("sim") : QStringLiteral("nao"),
            mid::ehNomeReservado(QByteArrayView("notalivre_restauro3")) ? QStringLiteral("sim") : QStringLiteral("nao"),
            mid::ehNomeReservado(QByteArrayView("notalivre_restauro")) ? QStringLiteral("sim") : QStringLiteral("nao"),
        };
        QCOMPARE(respostas.join(QLatin1Char(' ')), QStringLiteral("sim sim nao sim"));
        return;
    }
    if (caso == "resto_alheio_no_segundo") {
        // O primeiro nome está preso e o segundo tem um resto alheio, sem a marca: recusa, sem DROP (P6, D20).
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.falhas = QStringList{QStringLiteral("temp:criar_preso")};
        TemporarioFalso alheio;
        alheio.tabelas = {Tabela{tabelaAlheiaBanco(), Linhas{}}};
        mundo.ops.temp2 = alheio;
        mundo.ops.diario.clear();
        auto operacoes = restauracaoDe(mundo.ops);
        const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.banco_temporario_ocupado"));
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:DROP")), 0);
        return;
    }
    if (caso == "sessao_no_outro_nome") {
        // A sessão de escrita do primeiro nome responde o segundo: a conferência do nome exato recusa antes da marca.
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        mundo.ops.sessaoBanco = QByteArray("notalivre_restauro2");
        mundo.ops.diario.clear();
        auto operacoes = restauracaoDe(mundo.ops);
        const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.sessao_fora_do_temporario"));
        QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("sessao:marca")), 0);
        return;
    }
    if (caso == "leitura_no_outro_nome") {
        // A restauração dá certo; depois a sessão de leitura responde o segundo nome: conferir recusa.
        Mundo mundo;
        const auto gerada = copiaDoMundo(mundo);
        QVERIFY2(gerada.has_value(), "copia de teste");
        auto operacoes = restauracaoDe(mundo.ops);
        auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
        QVERIFY2(restaurada.has_value(), qPrintable(codigoDe(restaurada)));
        mundo.ops.sessaoLeituraBanco = QByteArray("notalivre_restauro2");
        auto conferencia = conferenciaDe(mundo.ops);
        QCOMPARE(codigoDe(mid::conferir(*restaurada, conferencia, mundo.catalogo, *gerada)),
                 QStringLiteral("copia.sessao_fora_do_temporario"));
        return;
    }
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    // A conexão real se chama como o segundo nome reservado: a guarda M8 recusa antes de qualquer trava ou DDL.
    mundo.ops.conexao = QByteArray("notalivre_restauro2");
    mundo.ops.diario.clear();
    auto operacoes = restauracaoDe(mundo.ops);
    const auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.nome_reservado"));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("trava:")), 0);
}

void TstProvaRestauracao::descarteSemPreparoConfereOsLiterais()
{
    // Passo 4b, emenda (a): o descarte chamado sem o preparo confere os literais antes de qualquer DDL.
    Mundo mundo;
    mundo.ops.temp = TemporarioFalso{};
    mundo.ops.temp->tabelas = {Tabela{tabelaItensBanco(), Linhas{linhaItem(1, "alfa")}}};
    mundo.ops.diario.clear();
    std::vector<mid::EntradaDeCopia> tabelas = {entradaItens()};
    tabelas[0].apagarNoPrimeiro = sql::Ddl::de("DROP TABLE notalivre_restauro.nl_migracao");
    const mid::AlvoDoDescarte alvo{mid::BancoReservado::Primeiro, tabelas};
    const auto apagado = mid::apagarTabelasConferido(mundo.ops, mundo.ops, alvo);
    QCOMPARE(codigoDe(apagado), QStringLiteral("copia.catalogo_invalido"));
    QCOMPARE(contagemDe(mundo.ops.diario, QStringLiteral("ddl:")), 0);
    QVERIFY(mundo.ops.temp.has_value());
}

void TstProvaRestauracao::segundoNomeSoComOPrimeiroPreso_data()
{
    QTest::addColumn<QStringList>("falhas");
    QTest::addColumn<QString>("codigo");
    QTest::addColumn<QStringList>("creates");
    QTest::addColumn<bool>("restoNoSegundo");
    QTest::addColumn<bool>("sessao2");
    QTest::addColumn<QStringList>("dropsNoSegundo");
    const QString criarPrimeiro = QStringLiteral("ddl:CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    const QString criarSegundo = QStringLiteral("ddl:CREATE DATABASE notalivre_restauro2 CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    QTest::newRow("diretorio_preso_salta") << QStringList{QStringLiteral("temp:criar_preso")} << QStringLiteral("<ok>")
        << QStringList{criarPrimeiro, criarSegundo} << false << true << QStringList{};
    QTest::newRow("outro_erro_nao_salta") << QStringList{QStringLiteral("temp:criar")} << QStringLiteral("teste.falha.temp:criar")
        << QStringList{criarPrimeiro} << false << false << QStringList{};
    QTest::newRow("os_dois_presos") << QStringList{QStringLiteral("temp:criar_preso"), QStringLiteral("temp2:criar_preso")}
        << QStringLiteral("copia.banco_de_trabalho_preso") << QStringList{criarPrimeiro, criarSegundo} << false << false
        << QStringList{};
    QTest::newRow("segundo_com_outro_erro") << QStringList{QStringLiteral("temp:criar_preso"), QStringLiteral("temp2:criar")}
        << QStringLiteral("teste.falha.temp2:criar") << QStringList{criarPrimeiro, criarSegundo} << false << false
        << QStringList{};
    QTest::newRow("resto_no_segundo_reaproveitado") << QStringList{QStringLiteral("temp:criar_preso")} << QStringLiteral("<ok>")
        << QStringList{criarPrimeiro} << true << true
        << QStringList{QStringLiteral("ddl:DROP TABLE notalivre_restauro2.nl_migracao"),
                       QStringLiteral("ddl:DROP TABLE notalivre_restauro2.nl_restauro_marca")};
}

void TstProvaRestauracao::segundoNomeSoComOPrimeiroPreso()
{
    QFETCH(QStringList, falhas);
    QFETCH(QString, codigo);
    QFETCH(QStringList, creates);
    QFETCH(bool, restoNoSegundo);
    QFETCH(bool, sessao2);
    QFETCH(QStringList, dropsNoSegundo);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY2(gerada.has_value(), "copia de teste");
    mundo.ops.falhas = falhas;
    if (restoNoSegundo) {
        TemporarioFalso resto;
        resto.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaMigracaoBanco(), Linhas{}}};
        mundo.ops.temp2 = resto;
    }
    mundo.ops.diario.clear();

    auto operacoes = restauracaoDe(mundo.ops);
    auto restaurada = mid::restaurar(operacoes, mundo.catalogo, *gerada);
    QCOMPARE(restaurada.has_value() ? QStringLiteral("<ok>") : QString::fromStdString(restaurada.error().codigo()), codigo);
    QCOMPARE(entradasComPrefixo(mundo.ops.diario, QStringLiteral("ddl:CREATE DATABASE")), creates);
    QCOMPARE(dropsAntesDaSessaoDoSegundo(mundo.ops.diario), dropsNoSegundo);
    QCOMPARE(posicaoDe(mundo.ops.diario, QStringLiteral("sessao2:abrir")) >= 0, sessao2);
    if (restaurada) {
        QVERIFY2(mid::descartar(std::move(*restaurada)).has_value(), "descarte aceito");
    }
}

QTEST_APPLESS_MAIN(TstProvaRestauracao)
#include "tst_prova_restauracao.moc"
