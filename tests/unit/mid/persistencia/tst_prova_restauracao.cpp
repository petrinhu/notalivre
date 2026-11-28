// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da prova de restauração (NL-3.1c, passo 4, plano 5.2): sem servidor. As operações são falsas e
// registram um diário único e ordenado, para provar o "antes de" de cada guarda: nenhum DDL antes da guarda do nome,
// nenhuma escrita antes do nome da sessão, nenhuma linha antes da conferência das colunas, e o temporário descartado em
// toda falha que veio depois da criação.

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
#include <nl/mid/persistencia/banco_temporario.h>
#include <nl/mid/persistencia/catalogo_copia_produto.h>
#include <nl/mid/persistencia/copia_seguranca.h>

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

using Valor = sql::Valor;
using Linha = sql::Linha;
using Linhas = sql::Linhas;

// Código de falha das operações falsas: "teste.falha.<ponto>", para o teste ver de qual ponto veio o erro.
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

int posicaoDe(const QStringList& diario, const QString& prefixo)
{
    for (qsizetype i = 0; i < diario.size(); ++i) {
        if (diario.at(i).startsWith(prefixo)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::chrono::system_clock::time_point instanteFixo()
{
    const qint64 segundos =
        QDateTime(QDate(2026, 11, 28), QTime(12, 0, 0), QTimeZone::utc()).toSecsSinceEpoch();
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

// Tabela com chave primária na primeira coluna, como a completude confere.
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

// Entradas do catálogo de teste. As colunas e a chave são literais estáticos, como no produto.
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
    };
}

mid::EntradaDeCopia entradaMigracao()
{
    return mid::EntradaDeCopia{sql::entradaMigracoes(), sql::Consulta::de("SELECT COUNT(*) FROM nl_migracao"), true};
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

// Ordem das chaves nas páginas: inteiros e textos, como a chave primária das tabelas de teste.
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

// Página do conjunto ordenado depois da chave dada, no tamanho pedido.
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

class FalsaOperacoes;

struct Tabela {
    sql::TabelaBanco descricao;
    Linhas linhas;
};

struct TemporarioFalso {
    QByteArray charset = QByteArray(NL_CHARSET_DO_TEMPORARIO);
    QByteArray collation = QByteArray(NL_COLLATION_DO_TEMPORARIO);
    std::vector<Tabela> tabelas;
};

// Segunda conexão falsa: cada operação entra no diário antes de devolver o resultado.
class SessaoFalsa final : public mid::SessaoTemporario {
public:
    explicit SessaoFalsa(FalsaOperacoes& falsa) : falsa_(falsa) {}
    mid::Resultado<QByteArray> bancoDaSessao() override;
    mid::Resultado<void> criarMarca(const QByteArray& valor) override;
    mid::Resultado<void> migrarAsPrimeiras(std::size_t quantidade) override;
    mid::Resultado<void> inserirPagina(const mid::EntradaDeCopia& entrada, const Linhas& pagina) override;
    mid::Resultado<qint64> atualizarMigracao(const Linha& linhaDaCopia) override;
    mid::Resultado<Linhas> lerPagina(const mid::EntradaDeCopia& entrada,
                                     const std::optional<Linha>& aposChave) override;

private:
    FalsaOperacoes& falsa_;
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

// Operações falsas com um banco real, um banco reservado e um arquivo em memória. Cada chamada registra o diário; a
// falha injetada é pelo nome do ponto (falhaEm). O relógio e o aleatório andam, para a cópia ter nome novo a cada vez.
class FalsaOperacoes final : public mid::OperacoesCopia {
public:
    QStringList diario;
    QByteArray conexao = QByteArray("notalivre_produto");
    QByteArray sessaoBanco = QByteArray(NL_NOME_DO_TEMPORARIO);
    std::vector<Tabela> origem;
    std::vector<sql::Migracao> migracoesDoBinario;
    std::optional<TemporarioFalso> temp;
    std::map<QString, QByteArray> arquivos;
    std::set<mid::Trava> travas;
    QString falhaEm;
    QByteArray substituto;
    int trocaNaAbertura = 0;
    int aberturas = 0;
    std::size_t tamanhoPagina = 500;
    QIODevice* saidaAtual = nullptr;
    std::uint64_t contadorAleatorio = 0x1122334455667788ULL;

    std::chrono::system_clock::time_point agora() override { return instanteFixo(); }
    std::uint64_t aleatorio64() override { return ++contadorAleatorio; }
    QByteArray aleatorio16() override { return QByteArray(mid::kTamanhoDaMarca, 'M'); }

    mid::Resultado<QByteArray> bancoDaConexaoReal() override
    {
        diario.append("banco:conexao");
        if (falha("conexao")) {
            return std::unexpected(falsoErro("conexao"));
        }
        return conexao;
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
        return {};
    }

    mid::Resultado<void> leituraConsistente(const std::function<mid::Resultado<void>()>& corpo) override
    {
        diario.append("origem:transacao:inicio");
        auto resultado = corpo();
        diario.append("origem:transacao:fim");
        return resultado;
    }

    mid::Resultado<QByteArray> lerIsolamento() override
    {
        diario.append("origem:isolamento");
        if (falha("origem:isolamento")) {
            return std::unexpected(falsoErro("origem:isolamento"));
        }
        return QByteArray("REPEATABLE-READ");
    }

    mid::Resultado<mid::IdentidadeDoServidor> identidadeDoServidor() override
    {
        diario.append("origem:identidade");
        return mid::IdentidadeDoServidor{QByteArray("MySQL"), QByteArray("8.4.7")};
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
        const QString nome = QString::fromUtf8(entrada.catalogo.tabela);
        diario.append("origem:contar:" + nome);
        if (falha("origem:contar")) {
            return std::unexpected(falsoErro("origem:contar"));
        }
        const Tabela* tabela = tabelaOrigem(entrada.catalogo.tabela.toByteArray());
        return tabela == nullptr ? 0 : static_cast<qint64>(tabela->linhas.size());
    }

    mid::Resultado<Linhas> lerPaginaOrigem(const mid::EntradaDeCopia& entrada,
                                           const std::optional<Linha>& aposChave) override
    {
        const QString nome = QString::fromUtf8(entrada.catalogo.tabela);
        const qint64 tamanhoNoDevice = saidaAtual == nullptr ? 0 : saidaAtual->size();
        diario.append("origem:pagina:" + nome + "@" + QString::number(tamanhoNoDevice));
        if (falha("origem:pagina")) {
            return std::unexpected(falsoErro("origem:pagina"));
        }
        const Tabela* tabela = tabelaOrigem(entrada.catalogo.tabela.toByteArray());
        if (tabela == nullptr) {
            return Linhas{};
        }
        return paginaDepois(tabela->linhas, aposChave, tamanhoPagina);
    }

    mid::Resultado<std::optional<mid::TemporarioLido>> lerTemporario() override
    {
        diario.append("temp:ler");
        if (falha("temp:ler")) {
            return std::unexpected(falsoErro("temp:ler"));
        }
        if (!temp) {
            return std::optional<mid::TemporarioLido>{};
        }
        mid::TemporarioLido lido;
        lido.charset = temp->charset;
        lido.collation = temp->collation;
        for (const Tabela& tabela : temp->tabelas) {
            lido.tabelas.push_back(tabela.descricao);
        }
        return std::optional<mid::TemporarioLido>{lido};
    }

    mid::Resultado<void> executarDdl(const sql::Ddl& ddl) override
    {
        const QString texto = QString::fromUtf8(ddl.texto());
        diario.append("ddl:" + texto);
        if (texto.startsWith(QStringLiteral("CREATE DATABASE"))) {
            if (falha("temp:criar")) {
                return std::unexpected(falsoErro("temp:criar"));
            }
            if (temp) {
                return std::unexpected(erroComCodigo("teste.ja_existe"));
            }
            temp = TemporarioFalso{};
            return {};
        }
        if (falha("temp:apagar")) {
            return std::unexpected(falsoErro("temp:apagar"));
        }
        temp.reset();
        return {};
    }

    mid::Resultado<std::unique_ptr<mid::SessaoTemporario>> abrirSessaoDoTemporario() override
    {
        diario.append("sessao:abrir");
        if (falha("sessao:abrir")) {
            return std::unexpected(falsoErro("sessao:abrir"));
        }
        std::unique_ptr<mid::SessaoTemporario> sessao = std::make_unique<SessaoFalsa>(*this);
        return sessao;
    }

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

    bool falha(const QString& ponto) const { return !falhaEm.isEmpty() && falhaEm == ponto; }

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

    static QString nomeDaTrava(mid::Trava trava)
    {
        return trava == mid::Trava::BaseDoMigrador ? QStringLiteral("base") : QStringLiteral("restauro");
    }
};

mid::Resultado<QByteArray> SessaoFalsa::bancoDaSessao()
{
    falsa_.diario.append("sessao:banco");
    if (falsa_.falha("sessao:banco")) {
        return std::unexpected(falsoErro("sessao:banco"));
    }
    return falsa_.sessaoBanco;
}

mid::Resultado<void> SessaoFalsa::criarMarca(const QByteArray& valor)
{
    falsa_.diario.append("sessao:marca");
    if (falsa_.falha("sessao:marca")) {
        return std::unexpected(falsoErro("sessao:marca"));
    }
    if (!falsa_.temp) {
        return std::unexpected(erroComCodigo("teste.sem_temporario"));
    }
    falsa_.temp->tabelas.push_back(Tabela{tabelaMarcaBanco(), Linhas{Linha{Valor(qint64(1)), Valor(valor)}}});
    return {};
}

mid::Resultado<void> SessaoFalsa::migrarAsPrimeiras(std::size_t quantidade)
{
    falsa_.diario.append("sessao:migrar:" + QString::number(quantidade));
    if (falsa_.falha("sessao:migrar")) {
        return std::unexpected(falsoErro("sessao:migrar"));
    }
    if (!falsa_.temp || quantidade > falsa_.migracoesDoBinario.size()) {
        return std::unexpected(erroComCodigo("teste.schema"));
    }
    // A migração cria as tabelas do produto com as linhas da nl_migracao do que aplicou.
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
    if (const Tabela* marca = falsa_.tabelaTemp(NL_TABELA_DA_MARCA); marca != nullptr) {
        criadas.push_back(*marca);
    }
    falsa_.temp->tabelas = criadas;
    return {};
}

mid::Resultado<void> SessaoFalsa::inserirPagina(const mid::EntradaDeCopia& entrada, const Linhas& pagina)
{
    const QString nome = QString::fromUtf8(entrada.catalogo.tabela);
    falsa_.diario.append("sessao:inserir:" + nome + ":" + QString::number(pagina.size()));
    if (falsa_.falha("sessao:inserir")) {
        return std::unexpected(falsoErro("sessao:inserir"));
    }
    Tabela* tabela = falsa_.tabelaTemp(entrada.catalogo.tabela.toByteArray());
    if (tabela == nullptr) {
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }
    for (const Linha& linha : pagina) {
        tabela->linhas.append(linha);
    }
    return {};
}

mid::Resultado<qint64> SessaoFalsa::atualizarMigracao(const Linha& linhaDaCopia)
{
    falsa_.diario.append("sessao:atualizar:" + QString::number(std::get<qint64>(linhaDaCopia.at(0))));
    if (falsa_.falha("sessao:atualizar")) {
        return std::unexpected(falsoErro("sessao:atualizar"));
    }
    Tabela* migracoes = falsa_.tabelaTemp("nl_migracao");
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

mid::Resultado<Linhas> SessaoFalsa::lerPagina(const mid::EntradaDeCopia& entrada,
                                              const std::optional<Linha>& aposChave)
{
    falsa_.diario.append("sessao:pagina:" + QString::fromUtf8(entrada.catalogo.tabela));
    if (falsa_.falha("sessao:ler")) {
        return std::unexpected(falsoErro("sessao:ler"));
    }
    Tabela* tabela = falsa_.tabelaTemp(entrada.catalogo.tabela.toByteArray());
    if (tabela == nullptr) {
        return std::unexpected(erroComCodigo("teste.sem_tabela"));
    }
    return paginaDepois(tabela->linhas, aposChave, falsa_.tamanhoPagina);
}

SaidaFalsa::SaidaFalsa(FalsaOperacoes& falsa, QString nome)
    : falsa_(falsa), nome_(std::move(nome)), buffer_(&bytes_)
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

// Estado de uma restauração ou geração: um banco real com uma tabela de itens e a nl_migracao, duas migrações.
struct Mundo {
    FalsaOperacoes ops;
    mid::CatalogoDeCopia catalogo;

    Mundo() : catalogo(catalogoDeTeste())
    {
        ops.migracoesDoBinario = catalogo.migracoes;
        ops.origem.push_back(Tabela{tabelaItensBanco(), Linhas{linhaItem(1, "alfa"), linhaItem(2, "beta"),
                                                              linhaItem(3, "gama")}});
        ops.origem.push_back(Tabela{tabelaMigracaoBanco(), Linhas{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1),
                                                                 linhaMigracao(2, "dois", 'B', "2026-11-27 10:00:00.000000", 1)}});
    }

    Tabela* itens() { return ops.tabelaOrigem("t_itens"); }
};

struct SecaoDeTeste {
    QByteArray nome;
    std::vector<sql::ColunaCopia> colunas;
    Linhas linhas;
};

// Escreve um arquivo de cópia com as seções dadas, pelo escritor da Foundation.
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

// Gera a cópia com gerarCopia. Usado só pelo slot de geração.
std::optional<mid::CopiaGerada> gerar(Mundo& mundo)
{
    auto gerada = mid::gerarCopia(mundo.ops, mundo.catalogo);
    if (!gerada) {
        return std::nullopt;
    }
    return std::move(*gerada);
}

mid::CopiaGerada instalar(FalsaOperacoes& ops, const QByteArray& bytes, const mid::NomeDaCopia& nome)
{
    ops.arquivos[nome.texto()] = bytes;
    return mid::CopiaGerada{nome, bytes.size(), sha256(bytes)};
}

std::vector<sql::ColunaCopia> colunasDoCatalogo(const mid::EntradaDeCopia& entrada)
{
    std::vector<sql::ColunaCopia> colunas;
    for (const sql::ColunaCatalogo& coluna : entrada.catalogo.colunas) {
        colunas.push_back(sql::ColunaCopia{coluna.nome.toByteArray(), coluna.tipo});
    }
    return colunas;
}

// Cópia do estado atual do mundo, escrita pelo escritor da Foundation: é o que a geração escreveria, sem depender dela.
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

// Cópia pronta para restaurar: instalada no arquivo falso com um nome novo.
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
    // Guarda do nome (plano 2.1, a; DA-3.1c.21): nenhum DDL antes dela.
    void nomeReservadoRecusadoAntesDeQualquerDdl();
    void nomeReservadoRecusadoAntesDeQualquerDdl_data();

    // Arquivo trocado na primeira passada: recusa antes de qualquer comando ao servidor.
    void arquivoTrocadoRecusadoAntesDoServidor();

    // Regra única do resto (DA-3.1c.18).
    void restoVazioReaproveitado();
    void restoVazioComOpcaoDiferenteRecusado();
    void restoVazioComOpcaoDiferenteRecusado_data();
    void restoComMarcaApagado();
    void restoAlheioRecusadoSemApagar();
    void restoAlheioRecusadoSemApagar_data();

    // Segunda conexão: nenhuma escrita antes de SELECT DATABASE() igual ao reservado (DA-3.1c.21, passo f).
    void sessaoForaDoTemporarioNaoEscreve();

    // Comparação linha a linha e descarte em toda falha (plano 2.2 e 2.1).
    void linhaDivergenteReprova();
    void falhaEmCadaPassoDescartaOTemporario();
    void falhaEmCadaPassoDescartaOTemporario_data();

    // Geração: COUNT(*) antes da primeira página, e cada página entregue antes da seguinte (DA-3.1c.6, DA-3.1c.33).
    void geracaoEntregaCadaPaginaAntesDaSeguinte();

    // Restauração: uma transação por página, sem guardar as anteriores (DA-3.1c.33).
    void restauracaoInserePorPaginaSemGuardarAsAnteriores();

    // Identidade da cópia em cada passada (DA-3.1c.33 e DA-3.1c.20).
    void arquivoTrocadoEntrePassadasRecusado();
    void arquivoTrocadoEntrePassadasRecusado_data();

    // Colunas da seção conferidas antes da primeira linha (DA-3.1c.27).
    void colunasDaSecaoDivergentesRecusadasAntesDeInserir();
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
    QVERIFY(gerada.has_value());
    mundo.ops.diario.clear();
    mundo.ops.conexao = conexao;

    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    if (recusa) {
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.nome_reservado"));
        // Só a leitura do nome da conexão aconteceu: nem trava, nem arquivo, nem DDL.
        QCOMPARE(mundo.ops.diario, QStringList{QStringLiteral("banco:conexao")});
        QVERIFY(!mundo.ops.temp.has_value());
    } else {
        QVERIFY(restaurada.has_value());
        QVERIFY(mundo.ops.diario.indexOf(QStringLiteral("banco:conexao")) == 0);
        QVERIFY(mundo.ops.diario.indexOf(QStringLiteral("trava:base:travar")) == 1);
        QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
    }
}

void TstProvaRestauracao::arquivoTrocadoRecusadoAntesDoServidor()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    const auto outra = copiaAlternativa(mundo);
    QVERIFY(outra.has_value());
    mundo.ops.diario.clear();
    mundo.ops.substituto = *outra;
    mundo.ops.trocaNaAbertura = mundo.ops.aberturas + 1;

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.arquivo_trocado"));
    QCOMPARE(mundo.ops.diario, kDiarioDeTrocaNaPrimeiraPassada);
    QVERIFY(!mundo.ops.temp.has_value());
}

void TstProvaRestauracao::restoVazioReaproveitado()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    mundo.ops.temp = TemporarioFalso{};
    mundo.ops.diario.clear();

    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QVERIFY(restaurada.has_value());
    // Sem CREATE e sem DROP: o banco vazio com as opções da criação é usado como está.
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("ddl:")).isEmpty());
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:marca")));
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:migrar:2")));
    QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
    QVERIFY(!mundo.ops.temp.has_value());
}

void TstProvaRestauracao::restoVazioComOpcaoDiferenteRecusado_data()
{
    QTest::addColumn<QByteArray>("charset");
    QTest::addColumn<QByteArray>("collation");
    QTest::newRow("charset diferente") << QByteArray("latin1") << QByteArray(NL_COLLATION_DO_TEMPORARIO);
    QTest::newRow("collation diferente") << QByteArray(NL_CHARSET_DO_TEMPORARIO) << QByteArray("utf8mb4_general_ci");
}

void TstProvaRestauracao::restoVazioComOpcaoDiferenteRecusado()
{
    QFETCH(QByteArray, charset);
    QFETCH(QByteArray, collation);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    mundo.ops.temp = TemporarioFalso{charset, collation, {}};
    mundo.ops.diario.clear();

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.banco_temporario_ocupado"));
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("temp:ler")));
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("ddl:")).isEmpty());
    QVERIFY(mundo.ops.temp.has_value());
    QCOMPARE(mundo.ops.temp->charset, charset);
    QCOMPARE(mundo.ops.temp->collation, collation);
}

void TstProvaRestauracao::restoComMarcaApagado()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    TemporarioFalso anterior;
    anterior.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{linhaItem(1, "antiga")}},
                        Tabela{tabelaItensBanco(), Linhas{linhaItem(9, "resto")}},
                        Tabela{tabelaMigracaoBanco(), Linhas{}}};
    mundo.ops.temp = anterior;
    mundo.ops.diario.clear();

    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QVERIFY(restaurada.has_value());
    // Apaga o resto e cria de novo, nesta ordem.
    const int drop = posicaoDe(mundo.ops.diario, QStringLiteral("ddl:DROP DATABASE"));
    const int create = posicaoDe(mundo.ops.diario, QStringLiteral("ddl:CREATE DATABASE"));
    QVERIFY(drop >= 0);
    QVERIFY(create > drop);
    QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
}

void TstProvaRestauracao::restoAlheioRecusadoSemApagar_data()
{
    QTest::addColumn<int>("caso");
    QTest::newRow("tabela alheia sem a marca") << 0;
    QTest::newRow("so tabelas da copia sem a marca") << 1;
    QTest::newRow("marca com tabela fora do catalogo") << 2;
}

void TstProvaRestauracao::restoAlheioRecusadoSemApagar()
{
    QFETCH(int, caso);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    TemporarioFalso alheio;
    switch (caso) {
    case 0:
        alheio.tabelas = {Tabela{tabelaAlheiaBanco(), Linhas{}}};
        break;
    case 1:
        alheio.tabelas = {Tabela{tabelaItensBanco(), Linhas{linhaItem(1, "x")}},
                          Tabela{tabelaMigracaoBanco(), Linhas{}}};
        break;
    default:
        alheio.tabelas = {Tabela{tabelaMarcaBanco(), Linhas{}}, Tabela{tabelaAlheiaBanco(), Linhas{}}};
        break;
    }
    const int quantidade = static_cast<int>(alheio.tabelas.size());
    mundo.ops.temp = alheio;
    mundo.ops.diario.clear();

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.banco_temporario_ocupado"));
    // Nada foi apagado nem criado: o banco e as tabelas seguem como estavam.
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("ddl:")).isEmpty());
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("temp:ler")));
    QVERIFY(mundo.ops.temp.has_value());
    QCOMPARE(static_cast<int>(mundo.ops.temp->tabelas.size()), quantidade);
}

void TstProvaRestauracao::sessaoForaDoTemporarioNaoEscreve()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    mundo.ops.sessaoBanco = QByteArray("notalivre_produto");
    mundo.ops.diario.clear();

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.nome_reservado"));
    // A conexão de restauração foi conferida (positivo), e não houve marca, migração nem inserção.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:banco")));
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:marca")).isEmpty());
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:migrar")).isEmpty());
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:inserir")).isEmpty());
    // O banco foi criado antes da conferência da sessão, então o descarte o apaga.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("ddl:DROP DATABASE notalivre_restauro")));
    QVERIFY(!mundo.ops.temp.has_value());
    QVERIFY(mundo.ops.travas.empty());
}

void TstProvaRestauracao::linhaDivergenteReprova()
{
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QVERIFY(restaurada.has_value());
    // Pristino: a conferência passa (positivo).
    QVERIFY(mid::conferir(*restaurada, mundo.catalogo, *gerada).has_value());

    // Uma linha do temporário diferente da cópia: a releitura linha a linha tem de reprovar.
    Tabela* itensTemp = mundo.ops.tabelaTemp("t_itens");
    QVERIFY(itensTemp != nullptr);
    itensTemp->linhas[1] = linhaItem(2, "trocada");
    QCOMPARE(codigoDe(mid::conferir(*restaurada, mundo.catalogo, *gerada)), QStringLiteral("copia.restauracao_divergente"));
    QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
}

void TstProvaRestauracao::falhaEmCadaPassoDescartaOTemporario_data()
{
    QTest::addColumn<QByteArray>("falha");
    QTest::addColumn<int>("troca");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<bool>("criou");
    // Antes da criação (passos a até e) e a falha do próprio CREATE, que não deixa banco nosso: nenhum DROP.
    QTest::newRow("conexao do app") << QByteArray("conexao") << 0 << QByteArray("teste.falha.conexao") << false;
    QTest::newRow("trava da base") << QByteArray("travar:base") << 0 << QByteArray("teste.falha.travar:base") << false;
    QTest::newRow("trava do restauro") << QByteArray("travar:restauro") << 0
                                       << QByteArray("teste.falha.travar:restauro") << false;
    QTest::newRow("arquivo na primeira passada") << QByteArray("arquivo:abrir") << 0
                                                 << QByteArray("teste.falha.arquivo:abrir") << false;
    QTest::newRow("arquivo trocado na primeira passada") << QByteArray() << 1 << QByteArray("copia.arquivo_trocado")
                                                         << false;
    QTest::newRow("leitura do resto") << QByteArray("temp:ler") << 0 << QByteArray("teste.falha.temp:ler") << false;
    // Depois do CREATE com sucesso: DROP e conferência do SCHEMATA.
    QTest::newRow("falha do CREATE") << QByteArray("temp:criar") << 0 << QByteArray("teste.falha.temp:criar") << false;
    QTest::newRow("abrir a sessao") << QByteArray("sessao:abrir") << 0 << QByteArray("teste.falha.sessao:abrir") << true;
    QTest::newRow("nome da sessao") << QByteArray("sessao:banco") << 0 << QByteArray("teste.falha.sessao:banco") << true;
    QTest::newRow("marca") << QByteArray("sessao:marca") << 0 << QByteArray("teste.falha.sessao:marca") << true;
    QTest::newRow("migracao") << QByteArray("sessao:migrar") << 0 << QByteArray("teste.falha.sessao:migrar") << true;
    QTest::newRow("insercao") << QByteArray("sessao:inserir") << 0 << QByteArray("teste.falha.sessao:inserir") << true;
    QTest::newRow("atualizacao da nl_migracao") << QByteArray("sessao:atualizar") << 0
                                                << QByteArray("teste.falha.sessao:atualizar") << true;
    QTest::newRow("arquivo trocado na segunda passada") << QByteArray() << 2 << QByteArray("copia.arquivo_trocado")
                                                        << true;
}

void TstProvaRestauracao::falhaEmCadaPassoDescartaOTemporario()
{
    QFETCH(QByteArray, falha);
    QFETCH(int, troca);
    QFETCH(QByteArray, codigo);
    QFETCH(bool, criou);
    Mundo mundo;
    const auto gerada = copiaDoMundo(mundo);
    QVERIFY(gerada.has_value());
    const auto outra = copiaAlternativa(mundo);
    QVERIFY(outra.has_value());
    mundo.ops.diario.clear();
    mundo.ops.falhaEm = QString::fromUtf8(falha);
    mundo.ops.substituto = *outra;
    mundo.ops.trocaNaAbertura = troca;

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QCOMPARE(codigoDe(restaurada), QString::fromUtf8(codigo));
    // Descarte: o DROP só aparece quando o temporário já era nosso; o banco sumiu; e nenhuma trava ficou presa.
    QCOMPARE(mundo.ops.diario.filter(QStringLiteral("DROP DATABASE")).isEmpty(), !criou);
    QVERIFY(!mundo.ops.temp.has_value());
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
    QVERIFY(gerada.has_value());
    // COUNT(*) de cada tabela antes da primeira página dela.
    for (const QString& tabela : {QStringLiteral("t_itens"), QStringLiteral("nl_migracao")}) {
        const int contagem = posicaoDe(mundo.ops.diario, "origem:contar:" + tabela);
        const int primeiraPagina = posicaoDe(mundo.ops.diario, "origem:pagina:" + tabela);
        QVERIFY(contagem >= 0);
        QVERIFY(primeiraPagina > contagem);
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
        QVERIFY(tamanhos.at(i) > tamanhos.at(i - 1));
    }
    // A cópia que sai é íntegra e tem o SHA-256 da memória.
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
    QVERIFY(gerada.has_value());
    mundo.ops.diario.clear();

    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QVERIFY(restaurada.has_value());
    // Uma transação por página de 500, a última com o resto: os lotes saem na ordem, sem reenvio.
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
    QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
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
    QVERIFY(gerada.has_value());
    const auto outra = copiaAlternativa(mundo);
    QVERIFY(outra.has_value());
    mundo.ops.substituto = *outra;

    if (!naConferencia) {
        // A passada de inserção é a segunda abertura: a troca entre a primeira e ela recusa antes de inserir.
        mundo.ops.trocaNaAbertura = 2;
        mundo.ops.diario.clear();
        const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
        QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.arquivo_trocado"));
        QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:inserir")).isEmpty());
        QVERIFY(!mundo.ops.temp.has_value());
        return;
    }

    mundo.ops.diario.clear();
    auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, *gerada);
    QVERIFY(restaurada.has_value());
    // A conferência é a terceira abertura: a troca dela recusa antes de ler qualquer linha do temporário.
    mundo.ops.trocaNaAbertura = mundo.ops.aberturas + 1;
    mundo.ops.diario.clear();
    QCOMPARE(codigoDe(mid::conferir(*restaurada, mundo.catalogo, *gerada)), QStringLiteral("copia.arquivo_trocado"));
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:pagina")).isEmpty());
    QVERIFY(mid::descartar(std::move(*restaurada)).has_value());
}

void TstProvaRestauracao::colunasDaSecaoDivergentesRecusadasAntesDeInserir()
{
    Mundo mundo;
    // Cópia escrita à mão: a seção de itens declara a coluna nome como BYTES, e o catálogo a quer como TEXTO.
    std::vector<sql::ColunaCopia> colunasDeMigracao;
    for (const sql::ColunaCatalogo& coluna : sql::entradaMigracoes().colunas) {
        colunasDeMigracao.push_back(sql::ColunaCopia{coluna.nome.toByteArray(), coluna.tipo});
    }
    const std::vector<sql::ColunaCopia> colunasDivergentes = {
        sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro},
        sql::ColunaCopia{QByteArray("nome"), sql::TipoColunaCopia::Bytes},
    };
    const auto bytes = escreverCopia(cabecalhoDeTeste(), {
        SecaoDeTeste{QByteArray("nl_migracao"), colunasDeMigracao,
                     Linhas{linhaMigracao(1, "um", 'A', "2026-11-27 10:00:00.000000", 1),
                            linhaMigracao(2, "dois", 'B', "2026-11-27 10:00:00.000000", 1)}},
        SecaoDeTeste{QByteArray("t_itens"), colunasDivergentes, Linhas{linhaItem(1, "alfa")}},
    });
    QVERIFY(bytes.has_value());
    const mid::CopiaGerada copia = instalar(mundo.ops, *bytes, mid::nomeDaCopia(instanteFixo(), 7));
    mundo.ops.diario.clear();

    const auto restaurada = mid::restaurar(mundo.ops, mundo.catalogo, copia);
    QCOMPARE(codigoDe(restaurada), QStringLiteral("copia.coluna_divergente"));
    // A migração rodou (positivo) e nenhuma linha entrou: a divergência veio antes da primeira linha da seção.
    QVERIFY(mundo.ops.diario.contains(QStringLiteral("sessao:migrar:2")));
    QVERIFY(mundo.ops.diario.filter(QStringLiteral("sessao:inserir")).isEmpty());
    QVERIFY(!mundo.ops.temp.has_value());
}

QTEST_APPLESS_MAIN(TstProvaRestauracao)
#include "tst_prova_restauracao.moc"
