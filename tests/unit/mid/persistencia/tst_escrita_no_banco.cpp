// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa

// Porta de escrita (NL-3.1d, passo 5b, DA-3.1d.3): sem servidor, com a frente falsa. Cada linha tem a primeira QCOMPARE
// no código do resultado e a segunda no diário das chamadas à frente, juntado por espaço.

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/mid/persistencia/escrita_no_banco.h>

#include <QByteArray>
#include <QList>
#include <QStringList>
#include <QtTest>

#include <expected>
#include <functional>
#include <optional>
#include <stdexcept>
#include <vector>

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

constexpr int kVersaoDoBinario = 3;

using Resultado = std::expected<void, nl::base::Erro>;

nl::base::Erro erro(const char* codigo)
{
    return nl::base::Erro{codigo, std::nullopt, "falha de teste"};
}

// Código do resultado: "<ok>" ou o código do erro.
QByteArray textoDe(const Resultado& resultado)
{
    return resultado ? QByteArrayLiteral("<ok>") : QByteArray::fromStdString(resultado.error().codigo());
}

QByteArray diarioDe(const QStringList& diario)
{
    return diario.join(QStringLiteral(" ")).toUtf8();
}

class FalsaConexaoDaEscrita final : public mid::ConexaoDaEscrita {
public:
    QStringList diario;
    std::optional<nl::base::Erro> erroAoTomar;
    std::optional<nl::base::Erro> erroDoUso;
    std::optional<nl::base::Erro> erroDasMigracoes;
    std::optional<nl::base::Erro> erroDaTransacao;
    std::optional<nl::base::Erro> erroAoSoltar;
    bool emCurso = false;
    std::vector<sql::LinhaMigracaoBanco> migracoes = {
        sql::LinhaMigracaoBanco{1, QByteArray(32, '\x01'), 1},
        sql::LinhaMigracaoBanco{2, QByteArray(32, '\x01'), 1},
        sql::LinhaMigracaoBanco{3, QByteArray(32, '\x01'), 1},
    };

    std::expected<void, nl::base::Erro> tomarTravaDaBase() override
    {
        diario << QStringLiteral("trava:tomar");
        if (erroAoTomar) {
            return std::unexpected(*erroAoTomar);
        }
        return {};
    }

    std::expected<void, nl::base::Erro> soltarTravaDaBase() override
    {
        diario << QStringLiteral("trava:soltar");
        if (erroAoSoltar) {
            return std::unexpected(*erroAoSoltar);
        }
        return {};
    }

    std::expected<bool, nl::base::Erro> migracaoEmCurso() override
    {
        diario << QStringLiteral("uso:ler");
        if (erroDoUso) {
            return std::unexpected(*erroDoUso);
        }
        return emCurso;
    }

    std::expected<std::vector<sql::LinhaMigracaoBanco>, nl::base::Erro> lerMigracoes() override
    {
        diario << QStringLiteral("migracoes:ler");
        if (erroDasMigracoes) {
            return std::unexpected(*erroDasMigracoes);
        }
        return migracoes;
    }

    std::expected<void, nl::base::Erro> transacao(const std::function<Resultado()>& corpo) override
    {
        diario << QStringLiteral("transacao:abrir");
        if (erroDaTransacao) {
            return std::unexpected(*erroDaTransacao);
        }
        try {
            Resultado resultado = corpo();
            diario << QStringLiteral("transacao:fim");
            return resultado;
        } catch (...) {
            diario << QStringLiteral("transacao:rollback");
            throw;
        }
    }
};

// Versões do real a partir do texto "versao:sucesso ..."; "falha" põe erro na leitura; vazio é nenhuma linha.
void montarMigracoes(FalsaConexaoDaEscrita& falsa, const QByteArray& versoes)
{
    if (versoes == "falha") {
        falsa.erroDasMigracoes = erro("teste.falha.migracoes");
        return;
    }
    falsa.migracoes.clear();
    for (const QByteArray& par : versoes.split(' ')) {
        if (par.isEmpty()) {
            continue;
        }
        const QList<QByteArray> partes = par.split(':');
        falsa.migracoes.push_back(sql::LinhaMigracaoBanco{partes[0].toInt(), QByteArray(32, '\x01'), partes[1].toInt()});
    }
}

} // namespace

class TesteEscritaNoBanco : public QObject
{
    Q_OBJECT

private slots:
    void escritaDuranteMigracaoRecusada();
    void escritaDuranteMigracaoRecusada_data();
    void escritaComSchemaDiferenteRecusada();
    void escritaComSchemaDiferenteRecusada_data();
    void escritaSoltaATravaEmTodoCaminho();
    void escritaSoltaATravaEmTodoCaminho_data();
    void excecaoDoCorpoFazRollbackESoltaATrava();
    void excecaoDoCorpoFazRollbackESoltaATrava_data();
};

// Primeiro: a trava da base e o uso da migração em curso decidem a recusa (D8, DA-3.1d.3).
void TesteEscritaNoBanco::escritaDuranteMigracaoRecusada_data()
{
    QTest::addColumn<QByteArray>("trava");
    QTest::addColumn<QByteArray>("uso");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QByteArray>("diario");

    QTest::newRow("migracao_segura_as_duas") << QByteArrayLiteral("ocupada") << QByteArrayLiteral("sim")
                                             << QByteArrayLiteral("migracao.em_curso")
                                             << QByteArrayLiteral("trava:tomar uso:ler");
    QTest::newRow("outro_escritor") << QByteArrayLiteral("ocupada") << QByteArrayLiteral("nao")
                                    << QByteArrayLiteral("escrita.ocupada") << QByteArrayLiteral("trava:tomar uso:ler");
    QTest::newRow("uso_falha") << QByteArrayLiteral("ocupada") << QByteArrayLiteral("falha")
                               << QByteArrayLiteral("teste.falha.uso") << QByteArrayLiteral("trava:tomar uso:ler");
    QTest::newRow("trava_falhou") << QByteArrayLiteral("falhou") << QByteArrayLiteral("sim")
                                  << QByteArrayLiteral("migracao.trava_falhou") << QByteArrayLiteral("trava:tomar");
    QTest::newRow("mesma_conexao_migra") << QByteArrayLiteral("tomada") << QByteArrayLiteral("sim")
                                         << QByteArrayLiteral("migracao.em_curso")
                                         << QByteArrayLiteral("trava:tomar uso:ler trava:soltar");
    QTest::newRow("uso_falha_com_trava") << QByteArrayLiteral("tomada") << QByteArrayLiteral("falha")
                                         << QByteArrayLiteral("teste.falha.uso")
                                         << QByteArrayLiteral("trava:tomar uso:ler trava:soltar");
}

void TesteEscritaNoBanco::escritaDuranteMigracaoRecusada()
{
    QFETCH(QByteArray, trava);
    QFETCH(QByteArray, uso);
    QFETCH(QByteArray, codigo);
    QFETCH(QByteArray, diario);

    FalsaConexaoDaEscrita falsa;
    if (trava == "ocupada") {
        falsa.erroAoTomar = erro("migracao.trava_ocupada");
    } else if (trava == "falhou") {
        falsa.erroAoTomar = erro("migracao.trava_falhou");
    }
    if (uso == "sim") {
        falsa.emCurso = true;
    } else if (uso == "falha") {
        falsa.erroDoUso = erro("teste.falha.uso");
    }

    const Resultado resultado = mid::comEscritaNoBanco(falsa, kVersaoDoBinario, [&falsa]() -> Resultado {
        falsa.diario << QStringLiteral("corpo");
        return {};
    });
    QCOMPARE(textoDe(resultado), codigo);
    QCOMPARE(diarioDe(falsa.diario), diario);
}

// Segundo: o schema do real precisa ser a sequência exata 1 a N, com sucesso 1 (D9, DA-3.1d.3).
void TesteEscritaNoBanco::escritaComSchemaDiferenteRecusada_data()
{
    QTest::addColumn<QByteArray>("versoes");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QByteArray>("diario");

    const QByteArray c = QByteArrayLiteral("trava:tomar uso:ler migracoes:ler transacao:abrir corpo transacao:fim trava:soltar");
    const QByteArray r = QByteArrayLiteral("trava:tomar uso:ler migracoes:ler trava:soltar");

    QTest::newRow("mesma_versao") << QByteArrayLiteral("1:1 2:1 3:1") << QByteArrayLiteral("<ok>") << c;
    QTest::newRow("real_mais_velho") << QByteArrayLiteral("1:1 2:1") << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("real_mais_novo") << QByteArrayLiteral("1:1 2:1 3:1 4:1") << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("versao_interrompida") << QByteArrayLiteral("1:1 2:1 3:0") << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("fora_de_sequencia") << QByteArrayLiteral("1:1 2:1 4:1") << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("sem_schema") << QByteArray() << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("leitura_falha") << QByteArrayLiteral("falha") << QByteArrayLiteral("teste.falha.migracoes") << r;
}

void TesteEscritaNoBanco::escritaComSchemaDiferenteRecusada()
{
    QFETCH(QByteArray, versoes);
    QFETCH(QByteArray, codigo);
    QFETCH(QByteArray, diario);

    FalsaConexaoDaEscrita falsa;
    montarMigracoes(falsa, versoes);

    const Resultado resultado = mid::comEscritaNoBanco(falsa, kVersaoDoBinario, [&falsa]() -> Resultado {
        falsa.diario << QStringLiteral("corpo");
        return {};
    });
    QCOMPARE(textoDe(resultado), codigo);
    QCOMPARE(diarioDe(falsa.diario), diario);
}

// Terceiro: a trava tomada sai em todo caminho, e o erro primário é o que sai (DA-3.1d.3, decisões 4 e 5 do passo 5).
void TesteEscritaNoBanco::escritaSoltaATravaEmTodoCaminho_data()
{
    QTest::addColumn<QByteArray>("falhas");
    QTest::addColumn<QByteArray>("codigo");
    QTest::addColumn<QByteArray>("diario");

    const QByteArray c = QByteArrayLiteral("trava:tomar uso:ler migracoes:ler transacao:abrir corpo transacao:fim trava:soltar");
    const QByteArray r = QByteArrayLiteral("trava:tomar uso:ler migracoes:ler trava:soltar");

    QTest::newRow("corpo_ok") << QByteArray() << QByteArrayLiteral("<ok>") << c;
    QTest::newRow("corpo_falha") << QByteArrayLiteral("corpo") << QByteArrayLiteral("teste.falha.corpo") << c;
    QTest::newRow("transacao_falha") << QByteArrayLiteral("transacao") << QByteArrayLiteral("teste.falha.transacao")
                                     << QByteArrayLiteral("trava:tomar uso:ler migracoes:ler transacao:abrir trava:soltar");
    QTest::newRow("schema_diferente") << QByteArrayLiteral("versao") << QByteArrayLiteral("migracao.schema_diferente") << r;
    QTest::newRow("soltar_falha_depois_da_gravacao") << QByteArrayLiteral("soltar") << QByteArrayLiteral("escrita.trava_nao_solta") << c;
    QTest::newRow("soltar_falha_depois_do_erro") << QByteArrayLiteral("corpo soltar") << QByteArrayLiteral("teste.falha.corpo") << c;
    QTest::newRow("trava_ocupada") << QByteArrayLiteral("ocupada") << QByteArrayLiteral("escrita.ocupada")
                                   << QByteArrayLiteral("trava:tomar uso:ler");
    QTest::newRow("em_curso_soltar_falha") << QByteArrayLiteral("em_curso soltar") << QByteArrayLiteral("migracao.em_curso")
                                           << QByteArrayLiteral("trava:tomar uso:ler trava:soltar");
    QTest::newRow("uso_falha_soltar_falha") << QByteArrayLiteral("uso soltar") << QByteArrayLiteral("teste.falha.uso")
                                            << QByteArrayLiteral("trava:tomar uso:ler trava:soltar");
}

void TesteEscritaNoBanco::escritaSoltaATravaEmTodoCaminho()
{
    QFETCH(QByteArray, falhas);
    QFETCH(QByteArray, codigo);
    QFETCH(QByteArray, diario);

    FalsaConexaoDaEscrita falsa;
    std::optional<nl::base::Erro> erroDoCorpo;
    for (const QByteArray& falha : falhas.split(' ')) {
        if (falha == "corpo") {
            erroDoCorpo = erro("teste.falha.corpo");
        } else if (falha == "transacao") {
            falsa.erroDaTransacao = erro("teste.falha.transacao");
        } else if (falha == "soltar") {
            falsa.erroAoSoltar = erro("teste.falha.soltar");
        } else if (falha == "ocupada") {
            falsa.erroAoTomar = erro("migracao.trava_ocupada");
        } else if (falha == "versao") {
            montarMigracoes(falsa, QByteArrayLiteral("1:1 2:1"));
        } else if (falha == "em_curso") {
            falsa.emCurso = true;
        } else if (falha == "uso") {
            falsa.erroDoUso = erro("teste.falha.uso");
        }
    }

    const Resultado resultado = mid::comEscritaNoBanco(falsa, kVersaoDoBinario, [&falsa, &erroDoCorpo]() -> Resultado {
        falsa.diario << QStringLiteral("corpo");
        if (erroDoCorpo) {
            return std::unexpected(*erroDoCorpo);
        }
        return {};
    });
    QCOMPARE(textoDe(resultado), codigo);
    QCOMPARE(diarioDe(falsa.diario), diario);
}

// Exceção do corpo: a exceção sai da porta, a transação faz rollback e a trava da base é solta antes de sair (DA-3.1d.3).
void TesteEscritaNoBanco::excecaoDoCorpoFazRollbackESoltaATrava_data()
{
    QTest::addColumn<QByteArray>("falhaNaSoltura");
    QTest::addColumn<QByteArray>("esperado");

    const QByteArray esperado = QByteArrayLiteral(
        "excecao trava:tomar uso:ler migracoes:ler transacao:abrir corpo transacao:rollback trava:soltar");
    QTest::newRow("corpo_lanca") << QByteArrayLiteral("nao") << esperado;
    QTest::newRow("corpo_lanca_soltar_falha") << QByteArrayLiteral("sim") << esperado;
}

void TesteEscritaNoBanco::excecaoDoCorpoFazRollbackESoltaATrava()
{
    QFETCH(QByteArray, falhaNaSoltura);
    QFETCH(QByteArray, esperado);

    FalsaConexaoDaEscrita falsa;
    if (falhaNaSoltura == "sim") {
        falsa.erroAoSoltar = erro("teste.falha.soltar");
    }

    bool lancou = false;
    try {
        static_cast<void>(mid::comEscritaNoBanco(falsa, kVersaoDoBinario, [&falsa]() -> Resultado {
            falsa.diario << QStringLiteral("corpo");
            throw std::runtime_error("falha de teste no corpo");
        }));
    } catch (const std::runtime_error&) {
        lancou = true;
    }
    QCOMPARE(QByteArray(lancou ? "excecao " : "sem_excecao ") + diarioDe(falsa.diario), esperado);
}

QTEST_GUILESS_MAIN(TesteEscritaNoBanco)
#include "tst_escrita_no_banco.moc"
