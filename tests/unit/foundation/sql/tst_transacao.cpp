// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da transação (NL-3.1d, passo 5c; ordem docs/pesquisa/onda3_NL-3.1d_ordem_transacao.md, item 3): sem
// servidor, um dublê de SessaoDaTransacao registra o diário das chamadas e falha onde a linha mandar. No R, o esboço
// devolve sql.nao_implementado e cada linha falha pela primeira asserção.

#include <nl/base/erro.h>
#include <nl/foundation/sql/transacao.h>

#include <QByteArray>
#include <QString>
#include <QtTest>

#include <expected>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace det = nl::foundation::sql::detalhe;

namespace {

QByteArray codigoDe(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado ? QByteArray("ok") : QByteArray::fromStdString(resultado.error().codigo());
}

struct Falhas {
    bool desligar = false;
    bool commit = false;
    bool rollback = false;
    bool religar = false;
};

// Dublê: cada chamada da sessão entra no diário; falha conforme Falhas.
class SessaoFalsa final : public det::SessaoDaTransacao {
public:
    explicit SessaoFalsa(Falhas falhas) : falhas_(falhas) {}

    bool desligarAutocommit() noexcept override { return registra("auto:0", !falhas_.desligar); }
    bool confirmar() noexcept override { return registra("commit", !falhas_.commit); }
    bool desfazer() noexcept override { return registra("rollback", !falhas_.rollback); }
    bool religarAutocommit() noexcept override { return registra("auto:1", !falhas_.religar); }
    void fechar() noexcept override { diario_.push_back("fechar"); }
    void guardarErroDoConector() noexcept override { diario_.push_back("erro"); }
    nl::base::Erro erroGuardado() override { return nl::base::Erro("sql.transacao", std::nullopt, "falha do conector"); }

    void marcar(const char* marca) { diario_.emplace_back(marca); }

    QByteArray diarioTexto() const
    {
        std::string texto;
        for (const auto& entrada : diario_) {
            if (!texto.empty()) {
                texto += ' ';
            }
            texto += entrada;
        }
        return QByteArray::fromStdString(texto);
    }

private:
    bool registra(const char* chamada, bool ok)
    {
        diario_.emplace_back(chamada);
        return ok;
    }

    Falhas falhas_;
    std::vector<std::string> diario_;
};

} // namespace

class TesteTransacao : public QObject
{
    Q_OBJECT

private slots:
    void transacaoConduzidaPorCaminho();
    void transacaoConduzidaPorCaminho_data();
    void excecaoDoCorpoDesfazERepropaga();
    void excecaoDoCorpoDesfazERepropaga_data();
};

// Corpo: 0 devolve sucesso, 1 devolve erro do corpo.
void TesteTransacao::transacaoConduzidaPorCaminho()
{
    QFETCH(int, corpo);
    QFETCH(bool, falhaDesligar);
    QFETCH(bool, falhaCommit);
    QFETCH(bool, falhaRollback);
    QFETCH(bool, falhaReligar);
    QFETCH(bool, aninhada);
    QFETCH(QByteArray, diarioEsperado);
    QFETCH(QByteArray, codigoEsperado);

    SessaoFalsa sessao(Falhas{falhaDesligar, falhaCommit, falhaRollback, falhaReligar});
    bool emTransacao = aninhada;
    const auto resultado = det::conduzirTransacao(sessao, emTransacao, [&sessao, corpo]() -> std::expected<void, nl::base::Erro> {
        sessao.marcar("corpo");
        if (corpo == 1) {
            return std::unexpected(nl::base::Erro("teste.corpo", std::nullopt, "corpo devolveu erro"));
        }
        return {};
    });

    QCOMPARE(codigoDe(resultado), codigoEsperado);
    QCOMPARE(sessao.diarioTexto(), diarioEsperado);
    QCOMPARE(emTransacao, aninhada);
}

void TesteTransacao::transacaoConduzidaPorCaminho_data()
{
    QTest::addColumn<int>("corpo");
    QTest::addColumn<bool>("falhaDesligar");
    QTest::addColumn<bool>("falhaCommit");
    QTest::addColumn<bool>("falhaRollback");
    QTest::addColumn<bool>("falhaReligar");
    QTest::addColumn<bool>("aninhada");
    QTest::addColumn<QByteArray>("diarioEsperado");
    QTest::addColumn<QByteArray>("codigoEsperado");

    QTest::newRow("corpo_ok") << 0 << false << false << false << false << false
                              << QByteArray("auto:0 corpo commit auto:1") << QByteArray("ok");
    QTest::newRow("corpo_ok_religar_falha") << 0 << false << false << false << true << false
                                            << QByteArray("auto:0 corpo commit auto:1 fechar") << QByteArray("ok");
    QTest::newRow("commit_falha") << 0 << false << true << false << false << false
                                  << QByteArray("auto:0 corpo commit erro rollback auto:1") << QByteArray("sql.transacao");
    QTest::newRow("commit_falha_rollback_falha") << 0 << false << true << true << false << false
                                                 << QByteArray("auto:0 corpo commit erro rollback fechar")
                                                 << QByteArray("sql.conexao_perdida");
    QTest::newRow("commit_falha_religar_falha") << 0 << false << true << false << true << false
                                                << QByteArray("auto:0 corpo commit erro rollback auto:1 fechar")
                                                << QByteArray("sql.transacao");
    QTest::newRow("corpo_erro") << 1 << false << false << false << false << false
                                << QByteArray("auto:0 corpo rollback auto:1") << QByteArray("teste.corpo");
    QTest::newRow("corpo_erro_rollback_falha") << 1 << false << false << true << false << false
                                               << QByteArray("auto:0 corpo rollback fechar") << QByteArray("teste.corpo");
    QTest::newRow("corpo_erro_religar_falha") << 1 << false << false << false << true << false
                                              << QByteArray("auto:0 corpo rollback auto:1 fechar") << QByteArray("teste.corpo");
    QTest::newRow("desligar_falha") << 0 << true << false << false << false << false
                                    << QByteArray("auto:0 erro") << QByteArray("sql.transacao");
    QTest::newRow("aninhada") << 0 << false << false << false << false << true
                              << QByteArray("") << QByteArray("sql.transacao_aninhada");
}

// O corpo lança; a exceção tem de sair igual, com a limpeza feita e emTransacao falso.
void TesteTransacao::excecaoDoCorpoDesfazERepropaga()
{
    QFETCH(bool, falhaRollback);
    QFETCH(bool, falhaReligar);
    QFETCH(QByteArray, diarioEsperado);

    SessaoFalsa sessao(Falhas{false, false, falhaRollback, falhaReligar});
    bool emTransacao = false;
    bool lancou = false;
    QByteArray mensagem;
    try {
        static_cast<void>(det::conduzirTransacao(sessao, emTransacao, [&sessao]() -> std::expected<void, nl::base::Erro> {
            sessao.marcar("corpo");
            throw std::runtime_error("corpo lançou de propósito");
        }));
    } catch (const std::runtime_error& excecao) {
        lancou = true;
        mensagem = QByteArray(excecao.what());
    }

    QVERIFY2(lancou, "a exceção do corpo não saiu da conduzirTransacao");
    QCOMPARE(mensagem, QByteArray("corpo lançou de propósito"));
    QCOMPARE(sessao.diarioTexto(), diarioEsperado);
    QCOMPARE(emTransacao, false);
}

void TesteTransacao::excecaoDoCorpoDesfazERepropaga_data()
{
    QTest::addColumn<bool>("falhaRollback");
    QTest::addColumn<bool>("falhaReligar");
    QTest::addColumn<QByteArray>("diarioEsperado");

    QTest::newRow("lanca") << false << false << QByteArray("auto:0 corpo rollback auto:1");
    QTest::newRow("lanca_rollback_falha") << true << false << QByteArray("auto:0 corpo rollback fechar");
    QTest::newRow("lanca_religar_falha") << false << true << QByteArray("auto:0 corpo rollback auto:1 fechar");
}

QTEST_GUILESS_MAIN(TesteTransacao)
#include "tst_transacao.moc"
