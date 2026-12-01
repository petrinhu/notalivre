// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da resposta do GET_LOCK do migrador (NL-3.1b, parte b2; parecer do CISO, I-a): sem servidor, um caso
// por forma de resposta. No R, o esboço devolve sql.nao_implementado e cada caso falha.

#include <nl/base/erro.h>
#include <nl/foundation/sql/parametro.h>
#include <nl/foundation/sql/trava_migracao.h>

#include <QByteArray>
#include <QtTest>

#include <expected>

namespace sql = nl::foundation::sql;

namespace {

QByteArray codigoDe(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado ? QByteArray("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

QByteArray textoDe(const std::expected<bool, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QByteArray::fromStdString(resultado.error().codigo());
    }
    return *resultado ? QByteArrayLiteral("sim") : QByteArrayLiteral("nao");
}

// Uma resposta do servidor por nome da forma; "sem_linha" é a resposta sem linha nenhuma.
sql::Linhas linhasDaForma(const QByteArray& forma)
{
    if (forma == "um") {
        return sql::Linhas{sql::Linha{sql::Valor{qint64{1}}}};
    }
    if (forma == "zero") {
        return sql::Linhas{sql::Linha{sql::Valor{qint64{0}}}};
    }
    if (forma == "dois") {
        return sql::Linhas{sql::Linha{sql::Valor{qint64{2}}}};
    }
    if (forma == "nulo") {
        return sql::Linhas{sql::Linha{sql::Valor{sql::Nulo{}}}};
    }
    if (forma == "duas_colunas") {
        return sql::Linhas{sql::Linha{sql::Valor{qint64{1}}, sql::Valor{qint64{1}}}};
    }
    if (forma == "texto") {
        return sql::Linhas{sql::Linha{sql::Valor{QByteArray("1")}}};
    }
    return {};
}

} // namespace

class TesteTravaDaMigracao : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() {}
    void cleanupTestCase() {}
    void umDaATrava();
    void zeroEhTravaOcupada();
    void nuloEhTravaFalhou();
    void semLinhaEhTravaFalhou();
    void duasColunasEhTravaFalhou();
    void textoEhTravaFalhou();
    void posseSoComUmDoServidor_data();
    void posseSoComUmDoServidor();
    void usoSoComZeroOuUmDoServidor_data();
    void usoSoComZeroOuUmDoServidor();
    void respostaDaSolturaPorForma_data();
    void respostaDaSolturaPorForma();
};

void TesteTravaDaMigracao::umDaATrava()
{
    const auto resultado = sql::detalhe::respostaDaTrava(sql::Linhas{sql::Linha{sql::Valor{qint64{1}}}});
    QVERIFY2(resultado.has_value(), codigoDe(resultado).constData());
}

void TesteTravaDaMigracao::zeroEhTravaOcupada()
{
    const auto resultado = sql::detalhe::respostaDaTrava(sql::Linhas{sql::Linha{sql::Valor{qint64{0}}}});
    QVERIFY(!resultado.has_value());
    QCOMPARE(codigoDe(resultado), QByteArrayLiteral("migracao.trava_ocupada"));
}

// O servidor devolve NULL quando a trava dá erro: nunca é trava dada.
void TesteTravaDaMigracao::nuloEhTravaFalhou()
{
    const auto resultado = sql::detalhe::respostaDaTrava(sql::Linhas{sql::Linha{sql::Valor{sql::Nulo{}}}});
    QVERIFY(!resultado.has_value());
    QCOMPARE(codigoDe(resultado), QByteArrayLiteral("migracao.trava_falhou"));
}

void TesteTravaDaMigracao::semLinhaEhTravaFalhou()
{
    const auto resultado = sql::detalhe::respostaDaTrava(sql::Linhas{});
    QVERIFY(!resultado.has_value());
    QCOMPARE(codigoDe(resultado), QByteArrayLiteral("migracao.trava_falhou"));
}

void TesteTravaDaMigracao::duasColunasEhTravaFalhou()
{
    const auto resultado =
        sql::detalhe::respostaDaTrava(sql::Linhas{sql::Linha{sql::Valor{qint64{1}}, sql::Valor{qint64{1}}}});
    QVERIFY(!resultado.has_value());
    QCOMPARE(codigoDe(resultado), QByteArrayLiteral("migracao.trava_falhou"));
}

void TesteTravaDaMigracao::textoEhTravaFalhou()
{
    const auto resultado = sql::detalhe::respostaDaTrava(sql::Linhas{sql::Linha{sql::Valor{QByteArray("1")}}});
    QVERIFY(!resultado.has_value());
    QCOMPARE(codigoDe(resultado), QByteArrayLiteral("migracao.trava_falhou"));
}

void TesteTravaDaMigracao::posseSoComUmDoServidor_data()
{
    QTest::addColumn<QByteArray>("forma");
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("um") << QByteArray("um") << QByteArray("sim");
    QTest::newRow("zero") << QByteArray("zero") << QByteArray("nao");
    QTest::newRow("nulo") << QByteArray("nulo") << QByteArray("nao");
    QTest::newRow("dois") << QByteArray("dois") << QByteArray("migracao.trava_falhou");
    QTest::newRow("sem_linha") << QByteArray("sem_linha") << QByteArray("migracao.trava_falhou");
    QTest::newRow("duas_colunas") << QByteArray("duas_colunas") << QByteArray("migracao.trava_falhou");
    QTest::newRow("texto") << QByteArray("texto") << QByteArray("migracao.trava_falhou");
}

void TesteTravaDaMigracao::posseSoComUmDoServidor()
{
    QFETCH(QByteArray, forma);
    QFETCH(QByteArray, esperado);
    QCOMPARE(textoDe(sql::detalhe::respostaDaPosse(linhasDaForma(forma))), esperado);
}

void TesteTravaDaMigracao::usoSoComZeroOuUmDoServidor_data()
{
    QTest::addColumn<QByteArray>("forma");
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("um") << QByteArray("um") << QByteArray("sim");
    QTest::newRow("zero") << QByteArray("zero") << QByteArray("nao");
    QTest::newRow("nulo") << QByteArray("nulo") << QByteArray("migracao.trava_falhou");
    QTest::newRow("dois") << QByteArray("dois") << QByteArray("migracao.trava_falhou");
    QTest::newRow("sem_linha") << QByteArray("sem_linha") << QByteArray("migracao.trava_falhou");
    QTest::newRow("texto") << QByteArray("texto") << QByteArray("migracao.trava_falhou");
}

void TesteTravaDaMigracao::usoSoComZeroOuUmDoServidor()
{
    QFETCH(QByteArray, forma);
    QFETCH(QByteArray, esperado);
    QCOMPARE(textoDe(sql::detalhe::respostaDoUso(linhasDaForma(forma))), esperado);
}

// Soltura (NL-3.1d, passo 6a1, S1): só a linha com inteiro 1 é soltura feita. Nas linhas de erro, a primeira asserção
// é o código e a segunda é a mensagem fixa.
void TesteTravaDaMigracao::respostaDaSolturaPorForma_data()
{
    QTest::addColumn<QByteArray>("forma");
    QTest::addColumn<QByteArray>("esperado");
    QTest::newRow("um") << QByteArray("um") << QByteArray("ok");
    QTest::newRow("zero") << QByteArray("zero") << QByteArray("migracao.trava_falhou");
    QTest::newRow("nulo") << QByteArray("nulo") << QByteArray("migracao.trava_falhou");
    QTest::newRow("sem_linha") << QByteArray("sem_linha") << QByteArray("migracao.trava_falhou");
    QTest::newRow("duas_colunas") << QByteArray("duas_colunas") << QByteArray("migracao.trava_falhou");
    QTest::newRow("texto") << QByteArray("texto") << QByteArray("migracao.trava_falhou");
    QTest::newRow("dois") << QByteArray("dois") << QByteArray("migracao.trava_falhou");
}

void TesteTravaDaMigracao::respostaDaSolturaPorForma()
{
    QFETCH(QByteArray, forma);
    QFETCH(QByteArray, esperado);
    const auto resultado = sql::detalhe::respostaDaSoltura(linhasDaForma(forma));
    QCOMPARE(codigoDe(resultado), esperado);
    if (!resultado) {
        QCOMPARE(QByteArray::fromStdString(resultado.error().mensagem()),
                 QByteArrayLiteral("o servidor não soltou a trava"));
    }
}

QTEST_GUILESS_MAIN(TesteTravaDaMigracao)
#include "tst_migracao_trava.moc"
