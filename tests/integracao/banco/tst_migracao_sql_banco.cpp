// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de integração da migração pela composição real contra o servidor do par (NL-3.1d, passos 8a e 8b, ordem seções 2.4 e
// 3.3): treze slots, sete do 8a e seis do 8b (o anterior no servidor e a limpeza), um por comportamento, com o rótulo banco. Cada
// slot é um processo, com uma linha NL-CONECTOR e uma NL-TLS.
// Conexão do app pela conta do produto (8 privilégios); criação e apagamento dos bancos de teste pela conta de administração.
// Os bancos são só os notalivre_teste_migracao e os dois reservados notalivre_restauro e notalivre_restauro2.
// No R8b a retenção da composição devolve migracao.nao_implementado (a limpeza ainda não está ligada); cada slot falha na primeira
// asserção de comportamento. Os slots de montagem (migrarV2 e a migração 2 para 3) passam, porque a migração já é real.

#include "arranjo_do_produto.h"
#include "catalogo_migracao_banco.h"
#include "registro_conector.h"

#include <mysql.h>

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/dados_conexao.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/foundation/sql/parametro.h>
#include <nl/mid/persistencia/migracao_banco.h>
#include <nl/mid/persistencia/operacoes_migracao_banco.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <expected>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <variant>
#include <vector>

namespace mid = nl::mid::persistencia;

namespace {

// Observador de teste: cada ponto P1 a P8 chama a função do slot, se houver. Nada de QVERIFY aqui (é noexcept).
class ObservadorDeTeste final : public mid::ObservadorDaMigracao {
public:
    std::function<void(mid::PontoDaMigracao)> aoChegar;
    void chegou(mid::PontoDaMigracao ponto) noexcept override
    {
        if (aoChegar) {
            aoChegar(ponto);
        }
    }
};

// Segunda sessão de administração que segura a trava de metadados de nl_teste_mig_notas dentro de uma transação, até liberar.
// Usada só pelo slot da troca ocupada (1205 no RENAME). A thread sai e é unida no destrutor, em todo caminho.
class SegundaSessaoOcupada {
public:
    SegundaSessaoOcupada() : aguardaLiberar_(liberar_.get_future()), aguardaPreso_(preso_.get_future()) {}
    SegundaSessaoOcupada(const SegundaSessaoOcupada&) = delete;
    SegundaSessaoOcupada& operator=(const SegundaSessaoOcupada&) = delete;
    ~SegundaSessaoOcupada()
    {
        liberar();
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    // Abre a thread e só volta quando a transação já leu a tabela (ou a conexão recusou, para não travar o observador).
    void iniciarEEsperarPreso(const ArranjoDoTeste& a)
    {
        thread_ = std::thread([this, a]() { segurar(a); });
        aguardaPreso_.wait();
    }

    void liberar()
    {
        if (!liberou_) {
            liberou_ = true;
            liberar_.set_value();
        }
    }

private:
    void segurar(const ArranjoDoTeste& a)
    {
        auto conexao = abrirAdminSemLinha(a, kBancoDeTeste);
        if (conexao) {
            static_cast<void>(conexao->transacao([this](sql::Executor& dentro) -> std::expected<void, nl::base::Erro> {
                static_cast<void>(dentro.consultar(sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_mig_notas"),
                                                   std::span<const sql::Parametro>()));
                marcarPreso();
                aguardaLiberar_.wait();
                return {};
            }));
        }
        marcarPreso();
    }

    void marcarPreso()
    {
        if (!presoMarcado_) {
            presoMarcado_ = true;
            preso_.set_value();
        }
    }

    std::promise<void> liberar_;
    std::future<void> aguardaLiberar_;
    std::promise<void> preso_;
    std::future<void> aguardaPreso_;
    std::thread thread_;
    bool liberou_ = false;
    bool presoMarcado_ = false;
};

// Estado de um slot: pasta de cópias, conexão de administração, conexão do app no banco de teste e a composição montada.
struct Mundo {
    ArranjoDoTeste a;
    QTemporaryDir pastaTemp{QStringLiteral("/var/tmp/nl-migracao-sql-XXXXXX")};
    QString copias;
    std::ostringstream log;
    std::optional<sql::Executor> admin;
    std::optional<sql::Executor> real;
    std::unique_ptr<mid::OperacoesReaisDaMigracao> composicao;
    bool montado = false;
};

// Texto de um valor do resultado; a comparação de instantâneos passa por aqui.
QByteArray textoDo(const sql::Valor& valor)
{
    if (std::holds_alternative<sql::Nulo>(valor)) {
        return QByteArrayLiteral("NULO");
    }
    if (const auto* inteiro = std::get_if<qint64>(&valor)) {
        return QByteArray::number(*inteiro);
    }
    if (const auto* bytes = std::get_if<QByteArray>(&valor)) {
        return *bytes;
    }
    return std::get<QDate>(valor).toString(Qt::ISODate).toUtf8();
}

// Linhas do resultado em texto, uma por linha, campos separados por barra vertical. Erro vira o código, para a comparação.
QByteArray linhasEmTexto(const std::expected<sql::Linhas, nl::base::Erro>& linhas)
{
    if (!linhas) {
        return QByteArrayLiteral("erro:") + QByteArray::fromStdString(linhas.error().codigo());
    }
    QByteArray saida;
    for (const sql::Linha& linha : *linhas) {
        for (const sql::Valor& valor : linha) {
            saida += textoDo(valor) + QByteArrayLiteral("|");
        }
        saida += QByteArrayLiteral("\n");
    }
    return saida;
}

// Conteúdo de uma tabela do teste, por SQL literal por tabela. A comparação de antes e depois é a prova de que nada mudou.
QByteArray conteudo(sql::Executor& conexao, QByteArrayView tabela)
{
    const std::span<const sql::Parametro> semParametros;
    if (tabela == "nl_teste_mig_notas") {
        return linhasEmTexto(conexao.consultar(
            sql::Consulta::de("SELECT id, valor_centavos, texto, HEX(bytes) FROM nl_teste_mig_notas ORDER BY id"), semParametros));
    }
    if (tabela == "nl_ant_nl_teste_mig_notas") {
        // As linhas do anterior guardado, no mesmo formato das linhas do real (8b: a prova de que o original sobrevive à troca).
        return linhasEmTexto(conexao.consultar(
            sql::Consulta::de("SELECT id, valor_centavos, texto, HEX(bytes) FROM nl_ant_nl_teste_mig_notas ORDER BY id"), semParametros));
    }
    if (tabela == "nl_teste_mig_novos") {
        return linhasEmTexto(conexao.consultar(sql::Consulta::de("SELECT id FROM nl_teste_mig_novos ORDER BY id"), semParametros));
    }
    if (tabela == "nl_migracao") {
        return linhasEmTexto(conexao.consultar(
            sql::Consulta::de("SELECT versao, descricao, HEX(checksum), sucesso FROM nl_migracao ORDER BY versao"), semParametros));
    }
    if (tabela == "nl_teste_mig_terceira") {
        return linhasEmTexto(conexao.consultar(sql::Consulta::de("SELECT id FROM nl_teste_mig_terceira ORDER BY id"), semParametros));
    }
    if (tabela == "nl_teste_mig_filha") {
        return linhasEmTexto(conexao.consultar(sql::Consulta::de("SELECT id, nota FROM nl_teste_mig_filha ORDER BY id"), semParametros));
    }
    return QByteArrayLiteral("tabela fora do arnês");
}

// Instantâneo do banco de teste: a lista de tabelas (information_schema) e todas as linhas de cada tabela do catálogo, em
// ordem de chave. Comparar antes e depois é a prova de que nada mudou; erro de leitura entra como código, também comparado.
QByteArray dadosDoReal(sql::Executor& conexao)
{
    QByteArray saida;
    for (const char* tabela : {"nl_migracao", "nl_teste_mig_notas", "nl_teste_mig_novos", "nl_teste_mig_terceira",
                               "nl_teste_mig_filha"}) {
        saida += QByteArrayLiteral("[") + QByteArray(tabela) + QByteArrayLiteral("]\n") + conteudo(conexao, tabela);
    }
    return saida;
}

QByteArray instantaneo(sql::Executor& conexao)
{
    const std::span<const sql::Parametro> semParametros;
    QByteArray saida = linhasEmTexto(conexao.consultar(
        sql::Consulta::de("SELECT TABLE_NAME FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() ORDER BY TABLE_NAME"),
        semParametros));
    return saida + dadosDoReal(conexao);
}

// Quantas tabelas o banco dado tem agora (0 se o banco não existe ou está vazio).
qint64 contaTabelasDoBanco(sql::Executor& conexao, QByteArrayView banco)
{
    const sql::Parametro nome = sql::Parametro::texto(banco);
    const auto linhas = conexao.consultar(
        sql::Consulta::de("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = ?"),
        std::span<const sql::Parametro>(&nome, 1));
    if (!linhas || linhas->isEmpty()) {
        return -1;
    }
    return std::get<qint64>(linhas->first().first());
}

// Existência de um banco no servidor: 1 ou 0 (information_schema.SCHEMATA), para que zero tabelas não se confunda com ausência.
qint64 existeBanco(sql::Executor& conexao, QByteArrayView banco)
{
    const sql::Parametro nome = sql::Parametro::texto(banco);
    const auto linhas = conexao.consultar(
        sql::Consulta::de("SELECT COUNT(*) FROM information_schema.SCHEMATA WHERE SCHEMA_NAME = ?"),
        std::span<const sql::Parametro>(&nome, 1));
    if (!linhas || linhas->isEmpty()) {
        return -1;
    }
    return std::get<qint64>(linhas->first().first());
}

// Tabelas com o prefixo do anterior no banco da conexão. Zero é o esperado depois de uma troca recusada.
qint64 contaAnteriores(sql::Executor& conexao)
{
    const sql::Parametro padrao = sql::Parametro::texto(QByteArrayView("nl_ant%"));
    const auto linhas = conexao.consultar(
        sql::Consulta::de("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME LIKE ?"),
        std::span<const sql::Parametro>(&padrao, 1));
    if (!linhas || linhas->isEmpty()) {
        return -1;
    }
    return std::get<qint64>(linhas->first().first());
}

// Existência de uma tabela no banco da conexão: 1 ou 0.
qint64 existeTabela(sql::Executor& conexao, QByteArrayView tabela)
{
    const sql::Parametro nome = sql::Parametro::texto(tabela);
    const auto linhas = conexao.consultar(
        sql::Consulta::de("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = ?"),
        std::span<const sql::Parametro>(&nome, 1));
    if (!linhas || linhas->isEmpty()) {
        return -1;
    }
    return std::get<qint64>(linhas->first().first());
}

// Privilégios da conta do produto no banco da conexão, ordenados e juntados por espaço.
QByteArray privilegiosDaConta(sql::Executor& conexao, const ArranjoDoTeste& a, int* quantidade)
{
    const QByteArray padrao = QByteArrayLiteral("'") + a.dados->usuarioProduto.toUtf8() + QByteArrayLiteral("'@%");
    const sql::Parametro parametro = sql::Parametro::texto(padrao);
    const auto linhas = conexao.consultar(
        sql::Consulta::de("SELECT PRIVILEGE_TYPE FROM information_schema.SCHEMA_PRIVILEGES WHERE GRANTEE LIKE ?"),
        std::span<const sql::Parametro>(&parametro, 1));
    if (!linhas) {
        return QByteArrayLiteral("erro:") + QByteArray::fromStdString(linhas.error().codigo());
    }
    *quantidade = static_cast<int>(linhas->size());
    QList<QByteArray> nomes;
    for (const sql::Linha& linha : *linhas) {
        nomes.append(textoDo(linha.first()));
    }
    std::sort(nomes.begin(), nomes.end());
    QByteArray junto;
    for (const QByteArray& nome : nomes) {
        junto += (junto.isEmpty() ? QByteArray() : QByteArray(" ")) + nome;
    }
    return junto;
}

// Valor de lock_wait_timeout da sessão, como texto: a troca nunca pode deixar outro valor na sessão do app (S1 do 8a).
QByteArray esperaDaSessao(sql::Executor& conexao)
{
    return linhasEmTexto(conexao.consultar(sql::Consulta::de("SELECT @@SESSION.lock_wait_timeout"),
                                           std::span<const sql::Parametro>()));
}

// Cria o banco de teste e os de restauro pela conta de administração, migra V1 com a conta do produto e insere três notas.
// QVERIFY dentro do ajudante: o slot confere m.montado logo depois da chamada.
void montar(Mundo& m, const char* slot)
{
    m.a = arranjoDoSlot(slot);
    QVERIFY2(m.a.falta.isEmpty(), m.a.falta.constData());
    QVERIFY2(m.pastaTemp.isValid(), "a pasta temporária do slot em /var/tmp não foi criada");
    m.copias = m.pastaTemp.path() + QStringLiteral("/copias");

    auto primeira = abrir(m.a, m.a.dados->base.toUtf8(), slot);
    QVERIFY2(primeira.has_value(), "a conexão do produto ao servidor devia abrir");

    m.admin = abrirAdminSemLinha(m.a, m.a.dados->base.toUtf8());
    QVERIFY2(m.admin.has_value(), "a conexão de administração do teste devia abrir");
    QVERIFY2(m.admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro")).has_value(),
             "o restauro antigo devia sair");
    QVERIFY2(m.admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro2")).has_value(),
             "o segundo restauro antigo devia sair");
    QVERIFY2(m.admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_migracao")).has_value(),
             "o banco de teste antigo devia sair");
    QVERIFY2(m.admin->executarDdl(sql::Ddl::de(
                 "CREATE DATABASE notalivre_teste_migracao CHARACTER SET utf8mb4 COLLATE utf8mb4_bin")).has_value(),
             "o banco de teste devia ser criado");
    // A conta de administração passa a ter o banco de teste como padrão: os SQL sem prefixo de m.admin caem nele.
    m.admin = abrirAdminSemLinha(m.a, kBancoDeTeste);
    QVERIFY2(m.admin.has_value(), "a conexão de administração no banco de teste devia abrir");

    m.real = abrirSemLinha(m.a, kBancoDeTeste);
    QVERIFY2(m.real.has_value(), "a conexão do app com o banco de teste devia abrir");
    const auto migrado = sql::migrar(*m.real, migracoesDaVersao(1));
    QVERIFY2(migrado.has_value(), situacao(migrado).constData());

    const sql::Parametro linhas[][4] = {
        {sql::Parametro::inteiro(1), sql::Parametro::inteiro(1050), sql::Parametro::texto(QByteArrayView("nota 1")),
         sql::Parametro::bytes(QByteArrayView("a"))},
        {sql::Parametro::inteiro(2), sql::Parametro::inteiro(2099), sql::Parametro::texto(QByteArrayView("nota 2")),
         sql::Parametro::bytes(QByteArrayView("b"))},
        {sql::Parametro::inteiro(3), sql::Parametro::inteiro(0), sql::Parametro::texto(QByteArrayView("nota 3")),
         sql::Parametro::bytes(QByteArrayView("c"))},
    };
    for (const auto& linha : linhas) {
        const auto inserido = m.real->executar(kEntradaNotas.insercao, linha);
        QVERIFY2(inserido.has_value(), situacao(inserido).constData());
    }
    m.montado = true;
}

// Migra pela composição real: monta as frentes pela fábrica (sobre uma PastaCopias nova no mesmo diretório) e roda migrarBanco.
// Devolve o código do primeiro erro (da fábrica ou da migração) ou o resultado: migrado, migrado_com_anterior_retido ou
// nada_a_migrar. A composição fica guardada em m, porque a retenção do 8b a reusa.
QByteArray migrarPelaComposicao(Mundo& m, std::span<const sql::MigracaoEmbutida> embutidas, mid::CatalogoDeCopia produto,
                                mid::ObservadorDaMigracao& observador)
{
    auto pasta = mid::abrirPastaCopias(m.copias);
    if (!pasta) {
        return situacao(pasta);
    }
    auto composicao = mid::operacoesReaisDaMigracao(*m.real, std::move(*pasta), abridorDo(m.a), embutidas, std::move(produto),
                                                    m.log, mid::cofresSemGancho());
    if (!composicao) {
        return situacao(composicao);
    }
    m.composicao = std::move(*composicao);
    const auto resultado = mid::migrarBanco(m.composicao->operacoes(), m.composicao->produto(),
                                            mid::ConfirmacaoDaMigracao::doUsuario(), observador);
    if (!resultado) {
        return QByteArray::fromStdString(resultado.error().erro.codigo());
    }
    switch (*resultado) {
    case mid::ResultadoDaMigracao::Migrado:
        return QByteArrayLiteral("migrado");
    case mid::ResultadoDaMigracao::MigradoComAnteriorRetido:
        return QByteArrayLiteral("migrado_com_anterior_retido");
    case mid::ResultadoDaMigracao::NadaAMigrar:
        return QByteArrayLiteral("nada_a_migrar");
    }
    return QByteArrayLiteral("resultado_desconhecido");
}

// Arquivos de cópia na pasta do slot: a cópia de um bom resultado é um só arquivo.
qint64 arquivosDeCopia(const Mundo& m)
{
    return QDir(m.copias).entryList(QDir::Files | QDir::NoDotAndDotDot).size();
}

// Nomes dos arquivos de cópia da pasta do slot, em ordem: a comparação diz se a cópia ficou, saiu ou ganhou o R.
QStringList nomesDeCopia(const Mundo& m)
{
    return QDir(m.copias).entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
}

// Texto do resumo da retenção, na ordem do cabeçalho de ResumoDaRetencao (sem as guardadas e as ignoradas); erro vira o código.
QByteArray resumoEmTexto(const std::expected<mid::ResumoDaRetencao, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QByteArray::fromStdString(resultado.error().codigo());
    }
    const mid::ResumoDaRetencao& r = *resultado;
    return QByteArray("apagados=") + QByteArray::number(r.anterioresApagados) + QByteArray(" gravados=") +
           QByteArray::number(r.resultadosGravados) + QByteArray(" retidos=") + QByteArray::number(r.retidos) +
           QByteArray(" semcopia=") + QByteArray::number(r.anterioresSemCopia) + QByteArray(" renomeadas=") +
           QByteArray::number(r.copiasRenomeadas) + QByteArray(" removidas=") + QByteArray::number(r.copiasRemovidas);
}

// Retenção na abertura pela composição que a migração montou: o texto do resultado, sem QVERIFY (o slot compara).
QByteArray retencaoPelaComposicao(Mundo& m, mid::ObservadorDaMigracao& observador)
{
    if (!m.composicao) {
        return QByteArrayLiteral("sem_composicao");
    }
    return resumoEmTexto(mid::retencaoNaAbertura(m.composicao->operacoes(), m.composicao->produto(), observador));
}

// Montagem dos slots de retenção: migra V1 para V2 pela composição. Passa no R, porque a migração já é real.
void migrarV2(Mundo& m, mid::ObservadorDaMigracao& observador)
{
    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("migrado"));
}

// Envelhece a marca do anterior em 49 h pela conta de administração (o prazo é de 48 h, pelo relógio do servidor). Uma linha.
void envelhecerMarca(Mundo& m, const sql::Consulta& consulta)
{
    const auto afetadas = m.admin->executar(consulta, std::span<const sql::Parametro>());
    QVERIFY2(afetadas.has_value() && *afetadas == 1, situacao(afetadas).constData());
}

// SHA-256 do arquivo, para provar que o guardado não mudou; arquivo que não abre dá um texto fixo, que também é comparado.
QByteArray shaDoArquivo(const QString& caminho)
{
    QFile arquivo(caminho);
    if (!arquivo.open(QIODevice::ReadOnly)) {
        return QByteArrayLiteral("nao_abriu");
    }
    return QCryptographicHash::hash(arquivo.readAll(), QCryptographicHash::Sha256).toHex();
}

// Prefixo do nome da cópia sem a extensão .nlcopia: a cópia renomeada com R mantém esse prefixo.
QString prefixoDaCopia(const QString& nome)
{
    return nome.chopped(QStringLiteral(".nlcopia").size());
}

} // namespace

class TesteMigracaoSqlBanco : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void migracaoTrocaEConfere();
    void trocaComAContaDe8Privilegios();
    void falhaAntesDaTrocaDeixaOOriginal();
    void conferenciaAoVivoPegaEscritaAlheia();
    void chaveEstrangeiraRecusadaSemDdl();
    void trocaOcupadaNaoDeixaEfeito();
    void marcaApagadaAntesDaTrocaNaoTroca();
    void anteriorNoBancoRealDepoisDaTroca();
    void limpezaDoAnteriorNaAberturaComRelogioInjetado();
    void segundaMigracaoComAnteriorGuardado();
    void posseCaiNaLimpezaNaoApagaMais();
    void copiaAusenteParaOLugarSemApagar();
    void copiaInseguraParaOLugarSemApagar();
};

// Registro do Connector/C deste processo (G-R do CISO): uma linha NL-CONECTOR por processo, antes das asserções.
void TesteMigracaoSqlBanco::initTestCase()
{
    const QString cabecalho = QStringLiteral(MARIADB_PACKAGE_VERSION);
    const QString execucao = QString::fromUtf8(mysql_get_client_info());
    registrarNlConector(cabecalho, execucao, QStringLiteral("nd"), QStringLiteral(NL_MARIADB_PREFIXO_DO_BUILD));
    QVERIFY2(execucao == cabecalho, "libmariadb carregado com versão diferente da do cabeçalho compilado: PARADA ao CISO");
}

// Apaga os três bancos de teste pela conta de administração, mesmo se o slot falhou no meio.
void TesteMigracaoSqlBanco::cleanup()
{
    const ArranjoDoTeste a = arranjoDoTeste();
    if (!a.falta.isEmpty()) {
        return;
    }
    auto admin = abrirAdminSemLinha(a, a.dados->base.toUtf8());
    if (admin) {
        static_cast<void>(admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro")));
        static_cast<void>(admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_restauro2")));
        static_cast<void>(admin->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_migracao")));
    }
}

// Troca e conferência: a migração de V1 para V2 pela composição, com o real igual ao de antes nas tabelas da V1, a tabela nova
// vazia, os anteriores com a marca de resultado 1, um arquivo de cópia, o log sem nome nem caminho, e a trava solta.
void TesteMigracaoSqlBanco::migracaoTrocaEConfere()
{
    Mundo m;
    montar(m, "migracaoTrocaEConfere");
    QVERIFY(m.montado);
    const QByteArray notasAntes = conteudo(*m.real, "nl_teste_mig_notas");
    ObservadorDeTeste observador;

    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("migrado"));
    QCOMPARE(conteudo(*m.real, "nl_teste_mig_notas"), notasAntes);
    QCOMPARE(existeTabela(*m.real, "nl_teste_mig_novos"), qint64{1});
    QCOMPARE(conteudo(*m.real, "nl_teste_mig_novos"), QByteArray());
    QCOMPARE(existeTabela(*m.real, "nl_ant_nl_teste_mig_notas"), qint64{1});
    QCOMPARE(existeTabela(*m.real, "nl_ant_marca"), qint64{1});
    const auto resultadoPosTroca = m.real->consultar(sql::Consulta::de("SELECT resultado_pos_troca FROM nl_ant_marca WHERE id = 1"),
                                                     std::span<const sql::Parametro>());
    QVERIFY2(resultadoPosTroca.has_value() && resultadoPosTroca->size() == 1, situacao(resultadoPosTroca).constData());
    QCOMPARE(std::get<qint64>(resultadoPosTroca->first().first()), qint64{1});
    QCOMPARE(existeBanco(*m.real, QByteArrayView("notalivre_restauro")), qint64{1});
    QCOMPARE(contaTabelasDoBanco(*m.real, QByteArrayView("notalivre_restauro")), qint64{0});
    QCOMPARE(arquivosDeCopia(m), qint64{1});

    const std::string texto = m.log.str();
    QVERIFY(texto.find("\"evento\":\"migracao.fim\"") != std::string::npos);
    for (const char* proibido : {"notalivre_", "nl_ant", "copia-", "/"}) {
        QVERIFY(texto.find(proibido) == std::string::npos);
    }

    auto segunda = abrirSemLinha(m.a, kBancoDeTeste);
    QVERIFY2(segunda.has_value(), "a segunda conexão do produto devia abrir depois da migração");
    const auto semAplicar = sql::migrar(*segunda, migracoesDaVersao(2));
    QVERIFY2(semAplicar.has_value(), situacao(semAplicar).constData());
    QVERIFY(semAplicar->aplicadas.empty());
}

// Conta de 8 privilégios: a migração inteira corre com a conta do produto, e a conta tem os oito privilégios do prefixo.
void TesteMigracaoSqlBanco::trocaComAContaDe8Privilegios()
{
    Mundo m;
    montar(m, "trocaComAContaDe8Privilegios");
    QVERIFY(m.montado);
    ObservadorDeTeste observador;

    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("migrado"));
    int quantidade = 0;
    const QByteArray privilegios = privilegiosDaConta(*m.real, m.a, &quantidade);
    QCOMPARE(quantidade, 8);
    QCOMPARE(privilegios, QByteArrayLiteral("ALTER CREATE DELETE DROP INDEX INSERT SELECT UPDATE"));
}

// Falha antes da troca: a migração 2 falha no temporário (coluna duplicada), e o real não muda nem ganha anterior.
void TesteMigracaoSqlBanco::falhaAntesDaTrocaDeixaOOriginal()
{
    Mundo m;
    montar(m, "falhaAntesDaTrocaDeixaOOriginal");
    QVERIFY(m.montado);
    const QByteArray notasAntes = instantaneo(*m.real);
    ObservadorDeTeste observador;

    QCOMPARE(migrarPelaComposicao(m, migracoesQueFalham(), catalogoQueFalhaNaVersao2(), observador),
             QByteArrayLiteral("sql.execucao"));
    QCOMPARE(instantaneo(*m.real), notasAntes);
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
    QCOMPARE(arquivosDeCopia(m), qint64{1});

    auto segunda = abrirSemLinha(m.a, kBancoDeTeste);
    QVERIFY2(segunda.has_value(), "a segunda conexão do produto devia abrir");
    const auto tomada = sql::migrar(*segunda, migracoesDaVersao(1));
    QVERIFY2(tomada.has_value(), situacao(tomada).constData());
}

// Escrita alheia no meio: a administração insere uma linha no real no ponto P3, e a conferência ao vivo recusa a troca.
void TesteMigracaoSqlBanco::conferenciaAoVivoPegaEscritaAlheia()
{
    Mundo m;
    montar(m, "conferenciaAoVivoPegaEscritaAlheia");
    QVERIFY(m.montado);
    bool gravou = false;
    ObservadorDeTeste observador;
    observador.aoChegar = [&m, &gravou](mid::PontoDaMigracao ponto) {
        if (ponto != mid::PontoDaMigracao::P3) {
            return;
        }
        const sql::Parametro alheia[] = {sql::Parametro::inteiro(99), sql::Parametro::inteiro(0),
                                         sql::Parametro::texto(QByteArrayView("alheia")), sql::Parametro::bytes(QByteArrayView("z"))};
        gravou = m.admin->executar(kEntradaNotas.insercao, alheia).has_value();
    };

    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("migracao.conferencia_ao_vivo_divergente"));
    QCOMPARE(gravou, true);
    const auto contagem = m.real->consultar(sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_mig_notas"),
                                            std::span<const sql::Parametro>());
    QVERIFY2(contagem.has_value() && contagem->size() == 1, situacao(contagem).constData());
    QCOMPARE(std::get<qint64>(contagem->first().first()), qint64{4});
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
}

// Chave estrangeira recusada sem DDL: a administração cria a filha com REFERENCES (o produto não tem esse privilégio), e a
// composição recusa antes de criar qualquer coisa no restauro.
void TesteMigracaoSqlBanco::chaveEstrangeiraRecusadaSemDdl()
{
    Mundo m;
    montar(m, "chaveEstrangeiraRecusadaSemDdl");
    QVERIFY(m.montado);
    QVERIFY2(m.admin->executarDdl(sql::Ddl::de("CREATE TABLE nl_teste_mig_filha (id BIGINT NOT NULL PRIMARY KEY, nota BIGINT NOT "
                                                "NULL, FOREIGN KEY (nota) REFERENCES nl_teste_mig_notas (id)) ENGINE=InnoDB"))
                 .has_value(),
             "a chave estrangeira devia ser criada pela conta de administração");
    const QByteArray notasAntes = conteudo(*m.real, "nl_teste_mig_notas");
    const QByteArray filhaAntes = conteudo(*m.real, "nl_teste_mig_filha");
    const qint64 restauroAntes = existeBanco(*m.real, QByteArrayView("notalivre_restauro"));
    ObservadorDeTeste observador;

    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("copia.objeto_nao_suportado"));
    QCOMPARE(conteudo(*m.real, "nl_teste_mig_notas"), notasAntes);
    QCOMPARE(conteudo(*m.real, "nl_teste_mig_filha"), filhaAntes);
    QCOMPARE(existeBanco(*m.real, QByteArrayView("notalivre_restauro")), restauroAntes);
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
    QCOMPARE(arquivosDeCopia(m), qint64{0});
}

// Troca ocupada: outra sessão segura a trava de metadados da tabela no P6. O RENAME espera e recusa com 1205, sem efeito,
// e a espera da sessão do app volta ao valor de antes (S1 do 8a).
void TesteMigracaoSqlBanco::trocaOcupadaNaoDeixaEfeito()
{
    Mundo m;
    montar(m, "trocaOcupadaNaoDeixaEfeito");
    QVERIFY(m.montado);
    const QByteArray notasAntes = instantaneo(*m.real);
    const QByteArray esperaAntes = esperaDaSessao(*m.real);
    SegundaSessaoOcupada segura;
    ObservadorDeTeste observador;
    observador.aoChegar = [&m, &segura](mid::PontoDaMigracao ponto) {
        if (ponto == mid::PontoDaMigracao::P6) {
            segura.iniciarEEsperarPreso(m.a);
        }
    };

    const QByteArray resultado =
        migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador);
    segura.liberar();
    QCOMPARE(resultado, QByteArrayLiteral("migracao.troca_ocupada"));
    QCOMPARE(instantaneo(*m.real), notasAntes);
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
    QCOMPARE(esperaDaSessao(*m.real), esperaAntes);
}

// Marca apagada antes da troca: no P5 a administração apaga a linha da marca no restauro, e a troca não acontece.
void TesteMigracaoSqlBanco::marcaApagadaAntesDaTrocaNaoTroca()
{
    Mundo m;
    montar(m, "marcaApagadaAntesDaTrocaNaoTroca");
    QVERIFY(m.montado);
    const QByteArray notasAntes = instantaneo(*m.real);
    ObservadorDeTeste observador;
    observador.aoChegar = [&m](mid::PontoDaMigracao ponto) {
        if (ponto == mid::PontoDaMigracao::P5) {
            static_cast<void>(m.admin->executar(sql::Consulta::de("DELETE FROM notalivre_restauro.nl_restauro_marca WHERE id = 1"),
                                                std::span<const sql::Parametro>()));
        }
    };

    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(2), catalogoDaVersao(2, migracoesDaVersao(2)), observador),
             QByteArrayLiteral("migracao.marca_divergente"));
    QCOMPARE(instantaneo(*m.real), notasAntes);
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
}

// Anterior no banco real depois da troca: a retenção logo depois (0 h) não mexe em nada, e o anterior guardado tem as 3 linhas
// de antes e a marca. A cópia fica com o nome de antes, sem R.
void TesteMigracaoSqlBanco::anteriorNoBancoRealDepoisDaTroca()
{
    Mundo m;
    montar(m, "anteriorNoBancoRealDepoisDaTroca");
    QVERIFY(m.montado);
    const QByteArray notasAntes = conteudo(*m.real, "nl_teste_mig_notas");
    ObservadorDeTeste observador;
    migrarV2(m, observador);
    const QStringList copiaAntes = nomesDeCopia(m);

    QCOMPARE(retencaoPelaComposicao(m, observador),
             QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0"));
    QCOMPARE(conteudo(*m.real, "nl_ant_nl_teste_mig_notas"), notasAntes);
    QCOMPARE(existeTabela(*m.real, "nl_ant_marca"), qint64{1});
    QCOMPARE(nomesDeCopia(m).join(QStringLiteral(",")), copiaAntes.join(QStringLiteral(",")));
}

// Limpeza do anterior na abertura, com o relógio injetado por dado (49 h): o anterior sai, a cópia ganha o R, e as tabelas do
// real ficam iguais às de depois da troca. A trilha sai no log como migracao.limpeza, sem nome, caminho nem cópia.
void TesteMigracaoSqlBanco::limpezaDoAnteriorNaAberturaComRelogioInjetado()
{
    Mundo m;
    montar(m, "limpezaDoAnteriorNaAberturaComRelogioInjetado");
    QVERIFY(m.montado);
    ObservadorDeTeste observador;
    migrarV2(m, observador);
    const QByteArray dadosDaTroca = dadosDoReal(*m.real);
    const QStringList copiaAntes = nomesDeCopia(m);
    QVERIFY2(copiaAntes.size() == 1, "a cópia do anterior devia estar na pasta antes da limpeza");
    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    ObservadorDeTeste limpeza;

    QCOMPARE(retencaoPelaComposicao(m, limpeza),
             QByteArrayLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0"));
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
    QCOMPARE(dadosDoReal(*m.real), dadosDaTroca);
    const QStringList copiaDepois = nomesDeCopia(m);
    QVERIFY2(copiaDepois.size() == 1, "a cópia renomeada tem de continuar na pasta");
    QVERIFY(copiaDepois.first() != copiaAntes.first());
    QVERIFY(copiaDepois.first().contains(QStringLiteral("-R")));
    QVERIFY(copiaDepois.first().startsWith(prefixoDaCopia(copiaAntes.first())));

    const std::string texto = m.log.str();
    QVERIFY(texto.find("\"evento\":\"migracao.limpeza\"") != std::string::npos);
    for (const char* proibido : {"notalivre_", "nl_ant", "copia-", "/"}) {
        QVERIFY(texto.find(proibido) == std::string::npos);
    }

    ObservadorDeTeste segunda;
    QCOMPARE(retencaoPelaComposicao(m, segunda),
             QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0"));
}

// Segunda migração com o anterior guardado: a 2 para 3 põe o anterior dela em nl_ant2_, e cada lugar sai pelo próprio prazo.
void TesteMigracaoSqlBanco::segundaMigracaoComAnteriorGuardado()
{
    Mundo m;
    montar(m, "segundaMigracaoComAnteriorGuardado");
    QVERIFY(m.montado);
    ObservadorDeTeste observador;
    migrarV2(m, observador);
    // Retenção imediata (0 h): o texto só é comparado no fim do slot, porque a montagem não pode ficar vermelha no R.
    const QByteArray imediata = retencaoPelaComposicao(m, observador);
    QCOMPARE(migrarPelaComposicao(m, migracoesDaVersao(3), catalogoDaVersao(3, migracoesDaVersao(3)), observador),
             QByteArrayLiteral("migrado"));

    QCOMPARE(retencaoPelaComposicao(m, observador),
             QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0"));
    QCOMPARE(existeTabela(*m.real, "nl_ant_marca"), qint64{1});
    QCOMPARE(existeTabela(*m.real, "nl_ant2_marca"), qint64{1});

    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    ObservadorDeTeste primeira;
    QCOMPARE(retencaoPelaComposicao(m, primeira),
             QByteArrayLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0"));
    QCOMPARE(existeTabela(*m.real, "nl_ant_marca"), qint64{0});
    QCOMPARE(existeTabela(*m.real, "nl_ant2_marca"), qint64{1});

    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant2_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    ObservadorDeTeste segunda;
    QCOMPARE(retencaoPelaComposicao(m, segunda),
             QByteArrayLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0"));
    QCOMPARE(contaAnteriores(*m.real), qint64{0});
    QCOMPARE(imediata, QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=0 renomeadas=0 removidas=0"));
}

// Posse perdida no meio da limpeza: o observador solta as travas em P8 (depois do primeiro DROP) e a guarda antes do R recusa.
// Nada mais é apagado depois da perda (a marca fica, a cópia fica com o nome de antes). Uma nova retenção, com a trava tomada de
// novo, termina a limpeza. Prova também que a posse lida é a da sessão do app.
void TesteMigracaoSqlBanco::posseCaiNaLimpezaNaoApagaMais()
{
    Mundo m;
    montar(m, "posseCaiNaLimpezaNaoApagaMais");
    QVERIFY(m.montado);
    ObservadorDeTeste migracao;
    migrarV2(m, migracao);
    const QStringList copiaAntes = nomesDeCopia(m);
    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    qint64 soltas = -1;
    ObservadorDeTeste observador;
    observador.aoChegar = [&m, &soltas](mid::PontoDaMigracao ponto) {
        if (ponto != mid::PontoDaMigracao::P8) {
            return;
        }
        const auto linhas = m.real->consultar(sql::Consulta::de("SELECT RELEASE_ALL_LOCKS()"), std::span<const sql::Parametro>());
        if (linhas && linhas->size() == 1) {
            if (const auto* valor = std::get_if<qint64>(&linhas->first().first())) {
                soltas = *valor;
            }
        }
    };

    QCOMPARE(retencaoPelaComposicao(m, observador), QByteArrayLiteral("migracao.trava_perdida"));
    QVERIFY2(soltas >= 1, "o observador devia soltar a trava da sessão do app em P8");
    QCOMPARE(existeTabela(*m.real, "nl_ant_nl_teste_mig_notas"), qint64{0});
    QCOMPARE(existeTabela(*m.real, "nl_ant_marca"), qint64{1});
    QCOMPARE(nomesDeCopia(m).join(QStringLiteral(",")), copiaAntes.join(QStringLiteral(",")));

    ObservadorDeTeste nova;
    QCOMPARE(retencaoPelaComposicao(m, nova),
             QByteArrayLiteral("apagados=1 gravados=0 retidos=0 semcopia=0 renomeadas=1 removidas=0"));
}

// Cópia ausente: a cópia saiu da pasta depois da troca. O lugar para (lugar_parado com copia.ausente), nada muda no banco e a
// pasta continua vazia.
void TesteMigracaoSqlBanco::copiaAusenteParaOLugarSemApagar()
{
    Mundo m;
    montar(m, "copiaAusenteParaOLugarSemApagar");
    QVERIFY(m.montado);
    ObservadorDeTeste observador;
    migrarV2(m, observador);
    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    const QStringList copias = nomesDeCopia(m);
    QVERIFY2(copias.size() == 1, "a cópia do anterior devia estar na pasta antes de sair");
    QVERIFY2(QFile::remove(m.copias + QStringLiteral("/") + copias.first()), "o arnês devia tirar a cópia que ele mesmo gerou");
    const QByteArray antes = instantaneo(*m.real);

    ObservadorDeTeste limpeza;
    QCOMPARE(retencaoPelaComposicao(m, limpeza),
             QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0 removidas=0"));
    QCOMPARE(instantaneo(*m.real), antes);
    QCOMPARE(arquivosDeCopia(m), qint64{0});
    const std::string texto = m.log.str();
    QVERIFY(texto.find("\"acao\":\"lugar_parado\"") != std::string::npos);
    QVERIFY(texto.find("\"codigo\":\"copia.ausente\"") != std::string::npos);
}

// Cópia insegura: o arnês renomeia a cópia para fora do padrão e põe, no nome dela, um link simbólico para ela. O lugar para
// (copia.arquivo_inseguro), o banco não muda, e o link e o arquivo guardado ficam como estavam (mesmo alvo e mesmo SHA-256).
void TesteMigracaoSqlBanco::copiaInseguraParaOLugarSemApagar()
{
    Mundo m;
    montar(m, "copiaInseguraParaOLugarSemApagar");
    QVERIFY(m.montado);
    ObservadorDeTeste observador;
    migrarV2(m, observador);
    envelhecerMarca(m, sql::Consulta::de("UPDATE notalivre_teste_migracao.nl_ant_marca SET troca_em = UTC_TIMESTAMP() - INTERVAL 49 HOUR"));
    const QStringList copias = nomesDeCopia(m);
    QVERIFY2(copias.size() == 1, "a cópia do anterior devia estar na pasta antes do desvio");
    const QString caminho = m.copias + QStringLiteral("/") + copias.first();
    const QString guardada = m.copias + QStringLiteral("/guardada.bin");
    QVERIFY2(QFile::rename(caminho, guardada), "o arnês devia tirar a cópia do padrão de nome");
    QVERIFY2(QFile::link(guardada, caminho), "o arnês devia pôr o link simbólico com o nome da cópia");
    const QString alvoAntes = QFileInfo(caminho).symLinkTarget();
    const QByteArray shaAntes = shaDoArquivo(guardada);
    const QByteArray antes = instantaneo(*m.real);

    ObservadorDeTeste limpeza;
    QCOMPARE(retencaoPelaComposicao(m, limpeza),
             QByteArrayLiteral("apagados=0 gravados=0 retidos=0 semcopia=1 renomeadas=0 removidas=0"));
    QCOMPARE(instantaneo(*m.real), antes);
    QCOMPARE(QFileInfo(caminho).symLinkTarget(), alvoAntes);
    QCOMPARE(shaDoArquivo(guardada), shaAntes);
    const std::string texto = m.log.str();
    QVERIFY(texto.find("\"acao\":\"lugar_parado\"") != std::string::npos);
    QVERIFY(texto.find("\"codigo\":\"copia.arquivo_inseguro\"") != std::string::npos);
}

QTEST_GUILESS_MAIN(TesteMigracaoSqlBanco)

#include "tst_migracao_sql_banco.moc"
