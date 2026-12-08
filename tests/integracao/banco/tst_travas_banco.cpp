// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de integração das travas no banco (NL-3.1d, passo 5, metades 5a e 5b, DA-3.1d.2 e .3): um slot por comportamento,
// contra o servidor do par. Todo slot conecta pela conta do produto (8 privilégios) e cria e apaga o banco
// notalivre_teste_travas. A primeira conexão de cada slot imprime uma linha NL-TLS antes de qualquer asserção; as outras
// conexões do slot não imprimem. Os slots dividem o banco e a trava notalivre_restauro (RESOURCE_LOCK). As esperas do
// servidor (5 s por tentativa recusada) não têm limite de tempo aqui. Cada resultado entra num texto composto, e a
// primeira QCOMPARE é esse texto.

#include "ambiente_banco.h"
#include "impressao_banco.h"
#include "registro_conector.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/dados_conexao.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/migrador.h>
#include <nl/foundation/sql/parametro.h>
#include <nl/mid/persistencia/copia_seguranca.h>
#include <nl/mid/persistencia/escrita_no_banco.h>
#include <nl/mid/persistencia/operacoes_copia_banco.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <mysql.h>

#include <QByteArray>
#include <QElapsedTimer>
#include <QList>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#include <array>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

constexpr QByteArrayView kBancoDeTeste = "notalivre_teste_travas";
constexpr QByteArrayView kNomeDaTravaNomeada = "nl_teste_travas";

constexpr std::array<sql::MigracaoEmbutida, 1> kItensV1{{
    {"V0001__cria_itens.sql", sql::Ddl::de("CREATE TABLE nl_teste_travas_itens (id INT NOT NULL PRIMARY KEY) ENGINE=InnoDB")},
}};

struct Arranjo {
    std::optional<DadosBanco> dados;
    QByteArray senha;
    QByteArray falta;
};

// Dados do servidor e a senha da conta do produto. Sem variável ou sem arquivo, a falta vai na mensagem e o slot falha.
Arranjo arranjoProduto()
{
    Arranjo arranjo;
    arranjo.dados = dadosDoAmbiente();
    if (!arranjo.dados) {
        arranjo.falta = QByteArrayLiteral("NL_BANCO_* ausente ou inválido: o teste do banco falha, nunca pula");
        return arranjo;
    }
    const auto senha = senhaDoArquivo(arranjo.dados->arquivoSenhaProduto);
    if (!senha) {
        arranjo.falta = QByteArrayLiteral("arquivo da senha da conta do produto ausente ou vazio");
        return arranjo;
    }
    arranjo.senha = *senha;
    return arranjo;
}

// Falta de ambiente: a linha de recusa sai antes da asserção que falha, como nas conexões recusadas.
Arranjo arranjoDoSlot(const char* slot)
{
    Arranjo arranjo = arranjoProduto();
    if (!arranjo.falta.isEmpty()) {
        qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=arranjo erro=0",
              slot);
    }
    return arranjo;
}

// MySQL é o par com servidor TLS e certificado em disco: modo fixado. Os outros pares usam o modo aberto.
bool ehMysql(const DadosBanco& dados)
{
    return dados.servidorTls == QStringLiteral("sim") && dados.certificado == QStringLiteral("disco");
}

sql::DadosConexao dadosDe(const Arranjo& a, QByteArrayView banco)
{
    const bool mysql = ehMysql(*a.dados);
    return sql::DadosConexao{
        .host = a.dados->host.toUtf8(),
        .porta = static_cast<int>(a.dados->porta),
        .banco = banco.toByteArray(),
        .usuario = a.dados->usuarioProduto.toUtf8(),
        .senhaNulTerminada = a.senha.constData(),
        .pluginsPermitidos = mysql ? QByteArray("caching_sha2_password") : QByteArray("mysql_native_password"),
        .modo = mysql ? sql::ModoTls(sql::ModoFixado(impressaoParaFixar(*a.dados))) : sql::ModoTls(sql::ModoAberto{}),
    };
}

// Primeira conexão do slot: imprime a linha NL-TLS antes de qualquer asserção. Recusa também imprime.
std::optional<sql::Executor> abrir(const Arranjo& a, QByteArrayView banco, const char* slot)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (resultado) {
        const QByteArray cifra = resultado->cifraTlsDaSessao();
        qInfo("NL-TLS conexao=%s resultado=tls cliente=%s servidor=nd versao=nd status=nd msg=nenhuma erro=0", slot,
              cifra.isEmpty() ? "nulo" : cifra.constData());
        return std::move(*resultado);
    }
    qInfo("NL-TLS conexao=%s resultado=recusa cliente=nulo servidor=vazio versao=vazio status=nd msg=%s erro=0", slot,
          resultado.error().codigo().c_str());
    return std::nullopt;
}

// Outras conexões do mesmo slot: sem linha NL-TLS.
std::optional<sql::Executor> abrirSemLinha(const Arranjo& a, QByteArrayView banco)
{
    auto resultado = sql::Executor::conectar(dadosDe(a, banco));
    if (!resultado) {
        return std::nullopt;
    }
    return std::move(*resultado);
}

// Banco do slot limpo: sai o que sobrou de outra execução, e o novo nasce com utf8mb4 e utf8mb4_bin.
bool prepararBanco(sql::Executor& setup)
{
    return setup.executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_travas")).has_value()
        && setup.executarDdl(sql::Ddl::de(
                                "CREATE DATABASE notalivre_teste_travas CHARACTER SET utf8mb4 COLLATE utf8mb4_bin"))
               .has_value();
}

// Texto do resultado: "ok" ou o código do erro. Seguro para qualquer resultado.
QByteArray textoDe(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

// Texto do resultado: "sim", "nao" ou o código do erro.
QByteArray textoDe(const std::expected<bool, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QByteArray::fromStdString(resultado.error().codigo());
    }
    return *resultado ? QByteArrayLiteral("sim") : QByteArrayLiteral("nao");
}

// Texto do resultado da migração: "ok" ou o código do erro.
QByteArray textoDe(const std::expected<sql::ResultadoMigracao, nl::base::Erro>& resultado)
{
    return resultado ? QByteArrayLiteral("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

// Texto de uma contagem: o número, ou o código do erro.
QByteArray textoDe(const std::expected<qint64, nl::base::Erro>& resultado)
{
    return resultado ? QByteArray::number(*resultado) : QByteArray::fromStdString(resultado.error().codigo());
}

// Os textos dos resultados, separados por um espaço, na ordem em que o slot os obteve.
QByteArray juntar(const QList<QByteArray>& partes)
{
    QByteArray texto;
    for (const QByteArray& parte : partes) {
        if (!texto.isEmpty()) {
            texto.append(' ');
        }
        texto.append(parte);
    }
    return texto;
}

} // namespace

class TesteTravasBanco : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void travaDaBaseReentranteNasDuasFamilias();
    void posseDaTravaConferidaPeloServidor();
    void travaAtravessaOCommitDoDdl();
    void travaDaMigracaoEmCursoVistaPorOutraSessao();
    void usoSemBancoNaConexaoNaoEhLivre();
    void escritaAlheiaEsperaATrava();
    void solturaQueASessaoNaoSeguraRecusada();
    void travaDaMigracaoPelaConexaoDaCopia();
};

// Registro do Connector/C deste processo: uma linha NL-CONECTOR por processo, antes das asserções.
void TesteTravasBanco::initTestCase()
{
    const QString cabecalho = QStringLiteral(MARIADB_PACKAGE_VERSION);
    const QString execucao = QString::fromUtf8(mysql_get_client_info());
    registrarNlConector(cabecalho, execucao, QStringLiteral("nd"), QStringLiteral(NL_MARIADB_PREFIXO_DO_BUILD));
    QVERIFY2(execucao == cabecalho, "libmariadb carregado com versão diferente da do cabeçalho compilado: PARADA ao CISO");
}

// Sai o banco do teste, mesmo se o slot falhou no meio. Conexão que não abre não apaga nada, e o próximo slot limpa.
void TesteTravasBanco::cleanup()
{
    const Arranjo a = arranjoProduto();
    if (!a.falta.isEmpty()) {
        return;
    }
    auto setup = sql::Executor::conectar(dadosDe(a, a.dados->base.toUtf8()));
    if (setup) {
        static_cast<void>(setup->executarDdl(sql::Ddl::de("DROP DATABASE IF EXISTS notalivre_teste_travas")));
    }
}

// Reentrância: a trava da base é dada duas vezes à mesma sessão, recusada à outra, e só sai com a última soltura.
void TesteTravasBanco::travaDaBaseReentranteNasDuasFamilias()
{
    const auto a = arranjoDoSlot("travaDaBaseReentranteNasDuasFamilias");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "travaDaBaseReentranteNasDuasFamilias");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*segunda)));
    QCOMPARE(juntar(resultados),
             QByteArrayLiteral("ok ok migracao.trava_ocupada ok migracao.trava_ocupada sim ok nao ok ok"));
}

// Posse: o servidor diz, por sessão, se ela segura a trava da base e a nomeada (DA-3.1d.2, M-2).
void TesteTravasBanco::posseDaTravaConferidaPeloServidor()
{
    const auto a = arranjoDoSlot("posseDaTravaConferidaPeloServidor");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "posseDaTravaConferidaPeloServidor");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::tomarTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::posseDaTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::posseDaTravaNomeada(*segunda, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::soltarTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::posseDaTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*primeira)));
    QCOMPARE(juntar(resultados), QByteArrayLiteral("ok sim nao ok sim nao ok nao ok nao"));
}

// Commit do DDL: o CREATE TABLE confirma a transação implícita, e a trava da base continua com a sessão que a tomou.
void TesteTravasBanco::travaAtravessaOCommitDoDdl()
{
    const auto a = arranjoDoSlot("travaAtravessaOCommitDoDdl");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "travaAtravessaOCommitDoDdl");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(primeira->executarDdl(
        sql::Ddl::de("CREATE TABLE nl_teste_travas_ddl (id INT NOT NULL PRIMARY KEY) ENGINE=InnoDB"))));
    resultados.append(textoDe(primeira->transacao([](sql::Executor& executor) -> std::expected<void, nl::base::Erro> {
        const std::array parametros{sql::Parametro::inteiro(qint64{1})};
        const auto inseridas = executor.executar(sql::Consulta::de("INSERT INTO nl_teste_travas_ddl (id) VALUES (?)"),
                                                 parametros);
        if (!inseridas) {
            return std::unexpected(inseridas.error());
        }
        return {};
    })));
    resultados.append(textoDe(sql::posseDaTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*segunda)));
    QCOMPARE(juntar(resultados), QByteArrayLiteral("ok ok ok sim migracao.trava_ocupada ok ok ok"));
}

// Trava da migração em curso: a outra sessão a vê em uso, recusa tomá-la e a vê livre depois da soltura (DA-3.1d.3).
void TesteTravasBanco::travaDaMigracaoEmCursoVistaPorOutraSessao()
{
    const auto a = arranjoDoSlot("travaDaMigracaoEmCursoVistaPorOutraSessao");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "travaDaMigracaoEmCursoVistaPorOutraSessao");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::tomarTravaDaMigracaoEmCurso(*primeira)));
    resultados.append(textoDe(sql::posseDaTravaNomeada(*primeira, QByteArrayLiteral(
        "nl_migrando_4ea0323d4370648d3d3c67110e46981c6c988452e7db6f180b64"))));
    resultados.append(textoDe(sql::migracaoEmCurso(*segunda)));
    resultados.append(textoDe(sql::tomarTravaDaMigracaoEmCurso(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaMigracaoEmCurso(*primeira)));
    resultados.append(textoDe(sql::migracaoEmCurso(*segunda)));
    QCOMPARE(juntar(resultados), QByteArrayLiteral("ok sim sim migracao.trava_ocupada ok nao"));
}

// Uso sem banco: a conexão sem banco não tem DATABASE(), e a consulta de uso não pode dar "livre" (fail-closed).
// A pré-condição (DATABASE() nulo na conexão) é conferida depois da primeira QCOMPARE, que é o texto composto.
void TesteTravasBanco::usoSemBancoNaConexaoNaoEhLivre()
{
    const auto a = arranjoDoSlot("usoSemBancoNaConexaoNaoEhLivre");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "usoSemBancoNaConexaoNaoEhLivre");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto semBanco = abrirSemLinha(a, QByteArrayView(""));

    QList<QByteArray> resultados;
    if (!semBanco) {
        resultados.append(QByteArrayLiteral("sem_conexao"));
    } else {
        resultados.append(textoDe(sql::migracaoEmCurso(*semBanco)));
        resultados.append(textoDe(sql::posseDaTravaDaBase(*semBanco)));
    }
    QCOMPARE(juntar(resultados), QByteArrayLiteral("migracao.trava_falhou nao"));
    QVERIFY(semBanco.has_value());
    const auto banco = sql::bancoDaSessao(*semBanco);
    QVERIFY2(banco.has_value() && !banco->has_value(), "DATABASE() não veio nulo na conexão sem banco (pré-condição)");
}

// Escritor alheio: com a migração em curso, a porta de escrita espera a trava da base pelo servidor e devolve
// migracao.em_curso; sem ela, escrita.ocupada. Liberadas as duas, a gravação entra (DA-3.1d.3, D8).
void TesteTravasBanco::escritaAlheiaEsperaATrava()
{
    const auto a = arranjoDoSlot("escritaAlheiaEsperaATrava");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "escritaAlheiaEsperaATrava");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::migrar(*primeira, kItensV1)));
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaMigracaoEmCurso(*primeira)));

    auto porta = nl::mid::persistencia::conexaoDaEscritaSobre(*segunda);
    const auto corpo = [&segunda]() -> std::expected<void, nl::base::Erro> {
        const std::array parametros{sql::Parametro::inteiro(qint64{1})};
        const auto inseridas = segunda->executar(
            sql::Consulta::de("INSERT INTO nl_teste_travas_itens (id) VALUES (?)"), parametros);
        if (!inseridas) {
            return std::unexpected(inseridas.error());
        }
        return {};
    };

    QElapsedTimer relogio;
    relogio.start();
    resultados.append(textoDe(nl::mid::persistencia::comEscritaNoBanco(*porta, 1, corpo)));
    const qint64 espera1 = relogio.elapsed();
    resultados.append(textoDe(sql::soltarTravaDaMigracaoEmCurso(*primeira)));

    relogio.restart();
    resultados.append(textoDe(nl::mid::persistencia::comEscritaNoBanco(*porta, 1, corpo)));
    const qint64 espera2 = relogio.elapsed();
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));

    resultados.append(textoDe(nl::mid::persistencia::comEscritaNoBanco(*porta, 1, corpo)));
    resultados.append(textoDe(sql::contarLinhas(*segunda, sql::Consulta::de("SELECT COUNT(*) FROM nl_teste_travas_itens"))));
    QCOMPARE(juntar(resultados), QByteArrayLiteral("ok ok ok migracao.em_curso ok escrita.ocupada ok ok 1"));
    QVERIFY2(espera1 >= 4000 && espera2 >= 4000, "a porta não esperou a trava");
}

// Soltura (NL-3.1d, passo 6a1, S2): a soltura de trava que a sessão não segura, ou que já foi solta, ou a de conexão sem
// banco, não dá "ok". O servidor devolve 0 ou nulo, e a resposta vira migracao.trava_falhou. Só a sessão que tomou solta.
void TesteTravasBanco::solturaQueASessaoNaoSeguraRecusada()
{
    const auto a = arranjoDoSlot("solturaQueASessaoNaoSeguraRecusada");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "solturaQueASessaoNaoSeguraRecusada");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QList<QByteArray> resultados;
    resultados.append(textoDe(sql::tomarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::tomarTravaDaMigracaoEmCurso(*primeira)));
    resultados.append(textoDe(sql::tomarTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*segunda)));
    resultados.append(textoDe(sql::soltarTravaDaMigracaoEmCurso(*segunda)));
    resultados.append(textoDe(sql::soltarTravaNomeada(*segunda, kNomeDaTravaNomeada)));
    const auto posseNoMeio = sql::posseDaTravaDaBase(*primeira);
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::soltarTravaDaMigracaoEmCurso(*primeira)));
    resultados.append(textoDe(sql::soltarTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    resultados.append(textoDe(sql::soltarTravaDaBase(*primeira)));
    resultados.append(textoDe(sql::soltarTravaDaMigracaoEmCurso(*primeira)));
    resultados.append(textoDe(sql::soltarTravaNomeada(*primeira, kNomeDaTravaNomeada)));
    auto semBanco = abrirSemLinha(a, QByteArrayView(""));
    resultados.append(semBanco ? textoDe(sql::soltarTravaDaBase(*semBanco)) : QByteArrayLiteral("sem_conexao"));
    resultados.append(semBanco ? textoDe(sql::soltarTravaDaMigracaoEmCurso(*semBanco)) : QByteArrayLiteral("sem_conexao"));
    QCOMPARE(juntar(resultados),
             QByteArrayLiteral("ok ok ok migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou "
                               "ok ok ok migracao.trava_falhou migracao.trava_falhou migracao.trava_falhou "
                               "migracao.trava_falhou migracao.trava_falhou"));
    QVERIFY2(posseNoMeio.has_value() && *posseNoMeio,
             "a posse da base não é da primeira sessão entre a soltura da segunda e a da primeira (B soltou a de A)");
}

// Trava da migração pela conexão da cópia (NL-3.1d, passo 6a2, T2): a conexão que a cópia usa toma e solta a trava da migração
// em curso e a base, e a outra sessão vê a posse. Texto composto; a primeira QCOMPARE é esse texto.
void TesteTravasBanco::travaDaMigracaoPelaConexaoDaCopia()
{
    const auto a = arranjoDoSlot("travaDaMigracaoPelaConexaoDaCopia");
    QVERIFY2(a.falta.isEmpty(), a.falta.constData());
    auto setup = abrir(a, a.dados->base.toUtf8(), "travaDaMigracaoPelaConexaoDaCopia");
    QVERIFY(setup.has_value());
    QVERIFY(prepararBanco(*setup));
    auto primeira = abrirSemLinha(a, kBancoDeTeste);
    auto segunda = abrirSemLinha(a, kBancoDeTeste);
    QVERIFY(primeira.has_value());
    QVERIFY(segunda.has_value());

    QTemporaryDir pastaTemp{QStringLiteral("/var/tmp/nl-travas-XXXXXX")};
    QVERIFY2(pastaTemp.isValid(), "a pasta temporária do slot em /var/tmp não foi criada");
    auto pasta = mid::abrirPastaCopias(pastaTemp.path() + QStringLiteral("/notalivre/copias"));
    QVERIFY2(pasta.has_value(), pasta ? "" : qPrintable(QString::fromStdString(pasta.error().codigo())));
    const mid::AbrirConexaoPeloNome semAbrir = [](QByteArrayView) -> std::expected<sql::Executor, nl::base::Erro> {
        return std::unexpected(nl::base::Erro{"teste.sem_abrir", std::nullopt, "o slot não abre outra conexão"});
    };
    mid::OperacoesReaisDaCopia ops(*primeira, std::move(*pasta), semAbrir, {});
    mid::OperacoesDaGeracao geracao = ops.geracao();
    mid::ConexaoDoBancoReal& conexaoDaCopia = geracao.conexao;

    QList<QByteArray> resultados;
    resultados.append(textoDe(conexaoDaCopia.travar(mid::Trava::BaseDoMigrador)));
    resultados.append(textoDe(conexaoDaCopia.travar(mid::Trava::MigracaoEmCurso)));
    resultados.append(textoDe(sql::migracaoEmCurso(*segunda)));
    resultados.append(textoDe(conexaoDaCopia.destravar(mid::Trava::MigracaoEmCurso)));
    resultados.append(textoDe(sql::migracaoEmCurso(*segunda)));
    resultados.append(textoDe(conexaoDaCopia.destravar(mid::Trava::MigracaoEmCurso)));
    resultados.append(textoDe(conexaoDaCopia.destravar(mid::Trava::BaseDoMigrador)));
    QCOMPARE(juntar(resultados), QByteArrayLiteral("ok ok sim ok nao migracao.trava_falhou ok"));
}

QTEST_GUILESS_MAIN(TesteTravasBanco)
#include "tst_travas_banco.moc"
