// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade dos adaptadores puros da cópia (NL-3.1c, passo 5a, plano 5.2): sem servidor. Cada slot prova uma
// regra: o texto do servidor não sai (com código e valor dentro dele), só o DDL literal do temporário passa, a migração
// recusa além do schema, e a fonte de tempo devolve 16 bytes e sorteios que mudam. Toda asserção sai com a mensagem no log.

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QtTest>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <span>

#include <nl/base/erro.h>
#include <nl/foundation/sql/consulta.h>
#include <nl/foundation/sql/migrador.h>

#include "adaptadores_copia.h"
#include "banco_temporario.h"

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

class TstAdaptadoresCopia : public QObject
{
    Q_OBJECT

private slots:
    void semTextoDoServidorTrocaOTexto();
    void semTextoDoServidorTrocaOTexto_data();
    void ehDdlDoTemporarioAceitaSoOsLiterais();
    void ehDdlDoTemporarioAceitaSoOsLiterais_data();
    void primeirasEmbutidasRecusaAlemDoSchema();
    void fonteDeTempoDevolve16Bytes();
};

void TstAdaptadoresCopia::semTextoDoServidorTrocaOTexto_data()
{
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QByteArray>("entrada");
    QTest::addColumn<QByteArray>("esperada");
    // Texto do servidor com chave, IP, número de erro e caminho: nada disso pode sair na mensagem do adaptador.
    const QByteArray doServidor = "Duplicate entry '123.456.789-00' for key 'PRIMARY' at 10.0.0.5 (1045) /var/lib/mysql";
    const QByteArray recusa = QByteArray("o banco recusou a opera") + QByteArray("\xc3\xa7\xc3\xa3") + QByteArray("o");
    QTest::newRow("erro de execucao") << QByteArray("sql.execucao") << doServidor << recusa;
    QTest::newRow("erro de preparo") << QByteArray("sql.preparo") << doServidor << recusa;
    QTest::newRow("erro de leitura") << QByteArray("sql.leitura") << doServidor << recusa;
    QTest::newRow("erro de transacao") << QByteArray("sql.transacao") << doServidor
        << QByteArray("a transa\xc3\xa7\xc3\xa3o do banco falhou");
    QTest::newRow("conexao perdida") << QByteArray("sql.conexao_perdida") << doServidor
        << QByteArray("n\xc3\xa3o foi poss\xc3\xadvel abrir a conex\xc3\xa3o com o banco");
    QTest::newRow("conexao recusada") << QByteArray("sql.conexao_recusada") << doServidor
        << QByteArray("n\xc3\xa3o foi poss\xc3\xadvel abrir a conex\xc3\xa3o com o banco");
    QTest::newRow("tls recusado") << QByteArray("sql.tls_recusado") << doServidor
        << QByteArray("a conex\xc3\xa3o segura com o banco foi recusada");
    QTest::newRow("trava ocupada") << QByteArray("migracao.trava_ocupada") << doServidor
        << QByteArray("a trava da migra\xc3\xa7\xc3\xa3o n\xc3\xa3o foi dada");
    QTest::newRow("codigo desconhecido") << QByteArray("zzz.desconhecido") << doServidor
        << QByteArray("falha interna da c\xc3\xb3pia");
    // Código da cópia: a mensagem já é do produto, e passa como está (a saída é igual à entrada).
    QTest::newRow("codigo da copia passa") << QByteArray("copia.arquivo_trocado")
        << QByteArray("a c\xc3\xb3pia mudou desde a gera\xc3\xa7\xc3\xa3o")
        << QByteArray("a c\xc3\xb3pia mudou desde a gera\xc3\xa7\xc3\xa3o");
}

void TstAdaptadoresCopia::semTextoDoServidorTrocaOTexto()
{
    QFETCH(QByteArray, codigo);
    QFETCH(QByteArray, entrada);
    QFETCH(QByteArray, esperada);
    const nl::base::Erro origem{codigo.toStdString(), std::nullopt, entrada.toStdString()};
    const nl::base::Erro saida = mid::semTextoDoServidor(origem);
    QCOMPARE(QString::fromStdString(saida.codigo()), QString::fromStdString(origem.codigo()));
    QCOMPARE(QString::fromStdString(saida.mensagem()), QString::fromUtf8(esperada));
    if (codigo.startsWith("copia.")) {
        return;
    }
    // Nas linhas do servidor, nenhum pedaço do texto de entrada sai.
    const QString mensagem = QString::fromStdString(saida.mensagem());
    for (const char* pedaco : {"123.456.789-00", "10.0.0.5", "1045", "/var/lib", "PRIMARY", "Duplicate entry"}) {
        QVERIFY2(!mensagem.contains(QString::fromUtf8(pedaco)), pedaco);
    }
}

void TstAdaptadoresCopia::ehDdlDoTemporarioAceitaSoOsLiterais_data()
{
    QTest::addColumn<int>("caso");
    QTest::addColumn<bool>("aceito");
    QTest::newRow("CREATE literal do temporario") << 0 << true;
    QTest::newRow("DROP literal do temporario") << 1 << true;
    QTest::newRow("DROP de outro banco") << 2 << false;
    QTest::newRow("CREATE com outra collation") << 3 << false;
    QTest::newRow("CREATE da tabela-marca") << 4 << false;
    QTest::newRow("outro DDL qualquer") << 5 << false;
}

void TstAdaptadoresCopia::ehDdlDoTemporarioAceitaSoOsLiterais()
{
    QFETCH(int, caso);
    QFETCH(bool, aceito);
    // Os literais são escritos à mão aqui: um sabotar das macros do produto não os acompanha.
    static const sql::Ddl criacao = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    static const sql::Ddl remocao = sql::Ddl::de("DROP DATABASE notalivre_restauro");
    static const sql::Ddl outroBanco = sql::Ddl::de("DROP DATABASE notalivre_produto");
    static const sql::Ddl outraCollation = sql::Ddl::de("CREATE DATABASE notalivre_restauro CHARACTER SET latin1 COLLATE latin1_swedish_ci");
    static const sql::Ddl marca = sql::Ddl::de("CREATE TABLE nl_restauro_marca (id INT NOT NULL PRIMARY KEY, valor BINARY(16) NOT NULL) ENGINE=InnoDB");
    static const sql::Ddl outro = sql::Ddl::de("CREATE TABLE t (a INT)");
    const sql::Ddl* escolhido = &outro;
    switch (caso) {
    case 0: escolhido = &criacao; break;
    case 1: escolhido = &remocao; break;
    case 2: escolhido = &outroBanco; break;
    case 3: escolhido = &outraCollation; break;
    case 4: escolhido = &marca; break;
    default: break;
    }
    QCOMPARE(mid::ehDdlDoTemporario(*escolhido), aceito);
}

void TstAdaptadoresCopia::primeirasEmbutidasRecusaAlemDoSchema()
{
    static const sql::MigracaoEmbutida embutidas[] = {
        {"V0001__um.sql", sql::Ddl::de("CREATE TABLE um (a INT)")},
        {"V0002__dois.sql", sql::Ddl::de("CREATE TABLE dois (a INT)")},
    };
    const std::span<const sql::MigracaoEmbutida> lista(embutidas);

    const auto nenhuma = mid::primeirasEmbutidas(lista, 0);
    QVERIFY2(nenhuma.has_value(), "zero migrações é um recorte válido");
    QVERIFY2(nenhuma->empty(), "zero migrações devolve vazio");

    const auto todas = mid::primeirasEmbutidas(lista, 2);
    QVERIFY2(todas.has_value(), "o schema inteiro passa");
    QCOMPARE(todas->size(), std::size_t{2});

    const auto alem = mid::primeirasEmbutidas(lista, 3);
    QVERIFY2(!alem.has_value(), "mais migrações que o binário recusa");
    QCOMPARE(QString::fromStdString(alem.error().codigo()), QStringLiteral("copia.schema_mais_novo"));
}

void TstAdaptadoresCopia::fonteDeTempoDevolve16Bytes()
{
    mid::FonteDeTempoDoSistema fonte;
    std::set<QByteArray> marcas;
    std::set<std::uint64_t> sorteios;
    for (int i = 0; i < 8; ++i) {
        const QByteArray marca = fonte.aleatorio16();
        QVERIFY2(marca.size() == 16, "a marca tem exatamente 16 bytes");
        marcas.insert(marca);
        sorteios.insert(fonte.aleatorio64());
    }
    QVERIFY2(marcas.size() > 1, "dois valores da marca são diferentes entre si");
    QVERIFY2(sorteios.size() > 1, "o aleatório de 64 bits não repete em oito sorteios");
    const auto agora = std::chrono::system_clock::now();
    const auto lido = fonte.agora();
    const auto diferenca = agora > lido ? agora - lido : lido - agora;
    QVERIFY2(diferenca < std::chrono::seconds(5), "o relógio é o do sistema");
}

QTEST_APPLESS_MAIN(TstAdaptadoresCopia)
#include "tst_adaptadores_copia.moc"
