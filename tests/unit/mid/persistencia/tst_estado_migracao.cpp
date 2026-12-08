// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do estado do banco e do lugar da próxima troca (NL-3.1d, passo 3, DA-3.1d.7, .11 e .16, seção 2 do
// plano): sem servidor. O catálogo de teste tem quatro versões (tabela_a de 1 a 4, tabela_b de 2 a 4, tabela_c de 1 a 2 e
// tabela_d de 4 a 4). Cada linha fixa o código como primeira asserção; depois, cada campo do resultado.

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QTime>
#include <QTimeZone>
#include <QtTest>

#include <expected>
#include <optional>
#include <span>
#include <vector>

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "estado_migracao.h"

namespace mid = nl::mid::persistencia;
namespace sql = nl::foundation::sql;

namespace {

constexpr qint64 kHora = 3600;
constexpr qint64 kQuarentaEOitoHoras = 48 * kHora;

// T1 é a troca da primeira marca; T2 é uma hora depois. Os instantes saem do mesmo texto que o teste usa nos nomes.
constexpr const char kTextoT1[] = "20270110T120000Z";
constexpr const char kTextoT2[] = "20270110T130000Z";

using R = mid::ResultadoPosTroca;

// Data e hora separadas, em UTC: o helper não passa pelo fuso local (o mesmo padrão de retencao_nome.cpp).
QDateTime instanteDoTexto(const char* texto)
{
    const QString lido = QString::fromLatin1(texto);
    const QDate dia = QDate::fromString(lido.first(8), QStringLiteral("yyyyMMdd"));
    const QTime momento = QTime::fromString(lido.sliced(9, 6), QStringLiteral("HHmmss"));
    return QDateTime(dia, momento, QTimeZone::utc());
}

qint64 segundosDoTexto(const char* texto)
{
    return instanteDoTexto(texto).toSecsSinceEpoch();
}

QByteArray nomeDaCopiaSemR()
{
    return "copia-20270115T080000Z-0123456789abcdef.nlcopia";
}

// Entrada do catálogo de teste. Os SQL são literais, como os do catálogo do produto; o estado não os executa.
sql::EntradaCatalogo entradaDeTeste(QByteArrayView tabela, int inicio, int fim)
{
    return sql::EntradaCatalogo{tabela,
                                {},
                                {},
                                sql::Consulta::de("SELECT id FROM tabela_de_teste ORDER BY id LIMIT 3"),
                                sql::Consulta::de("SELECT id FROM tabela_de_teste WHERE id > ? ORDER BY id LIMIT 3"),
                                sql::Consulta::de("INSERT INTO tabela_de_teste (id) VALUES (?)"),
                                inicio,
                                fim};
}

const std::vector<sql::EntradaCatalogo>& catalogoDeQuatroVersoes()
{
    static const std::vector<sql::EntradaCatalogo> catalogo{entradaDeTeste("tabela_a", 1, 4),
                                                            entradaDeTeste("tabela_b", 2, 4),
                                                            entradaDeTeste("tabela_c", 1, 2),
                                                            entradaDeTeste("tabela_d", 4, 4)};
    return catalogo;
}

mid::MarcaDoAnterior marca(const char* dona, int k, int n, const char* troca, R resultado)
{
    return mid::MarcaDoAnterior{QByteArray(dona), k, n, mid::InstanteDoServidor{segundosDoTexto(troca)},
                                nomeDaCopiaSemR(), resultado};
}

// Campo da marca que o caso deixa vazio (DA-3.1d.17: as colunas da troca são anuláveis).
enum class Campo { Dona, K, N, Troca, NomeDaCopia };

// Marca aprovada de 1 a 3 em T1, com um campo zerado.
mid::MarcaDoAnterior marcaSem(Campo campo)
{
    mid::MarcaDoAnterior m = marca("notalivre", 1, 3, kTextoT1, R::Aprovada);
    switch (campo) {
    case Campo::Dona:
        m.dona.reset();
        break;
    case Campo::K:
        m.versaoAnterior.reset();
        break;
    case Campo::N:
        m.versaoNova.reset();
        break;
    case Campo::Troca:
        m.troca.reset();
        break;
    case Campo::NomeDaCopia:
        m.nomeDaCopia.reset();
        break;
    }
    return m;
}

// Um cenário de estado. Campos na ordem de EntradaDoEstado; tabelas são as do real, com as do anterior que o caso pede.
struct Cenario {
    QByteArray banco;
    int versaoDoReal;
    int versaoDoBinario;
    std::vector<QByteArray> tabelas;
    std::optional<mid::MarcaDoAnterior> primeiro;
    std::optional<mid::MarcaDoAnterior> segundo;
    bool resto;
};

// Resultado esperado de estadoDoBanco. Em caso de erro, só o código conta.
struct Esperado {
    QByteArray codigo;
    bool precisaMigrar;
    bool resto;
    QByteArray primeiro;
    QByteArray segundo;
};

// Uma linha de lugarDaProximaTroca. V1 é T1 mais 48 h. V2 é T2 mais 48 h, ou T1 menos 2 h mais 48 h quando
// segundoMaisAntigo: o segundo lugar foi trocado antes do primeiro, e o menor vencimento é o dele.
struct LinhaLugar {
    QByteArray situacaoPrimeiro;
    bool venceNoPrimeiro;
    QByteArray situacaoSegundo;
    bool venceNoSegundo;
    bool segundoMaisAntigo;
    QByteArray codigo;
    QByteArray lugar;
    QByteArray venceEm;
};

} // namespace

Q_DECLARE_METATYPE(Cenario)
Q_DECLARE_METATYPE(Esperado)
Q_DECLARE_METATYPE(LinhaLugar)

class TstEstadoMigracao : public QObject
{
    Q_OBJECT

private slots:
    void estadoPelaVersaoEPelaMarca();
    void estadoPelaVersaoEPelaMarca_data();
    void anteriorAlheioRecusadoSemApagar();
    void anteriorAlheioRecusadoSemApagar_data();
    void estadoInconsistenteRecusadoSemApagar();
    void estadoInconsistenteRecusadoSemApagar_data();
    void segundoAnteriorNoSegundoLugar();
    void segundoAnteriorNoSegundoLugar_data();
};

namespace {

mid::SituacaoDoLugar situacaoDoTexto(const QByteArray& texto)
{
    if (texto == "AConferir") {
        return mid::SituacaoDoLugar::AConferir;
    }
    if (texto == "Guardado") {
        return mid::SituacaoDoLugar::Guardado;
    }
    if (texto == "Retido") {
        return mid::SituacaoDoLugar::Retido;
    }
    if (texto == "LimpezaInterrompida") {
        return mid::SituacaoDoLugar::LimpezaInterrompida;
    }
    return mid::SituacaoDoLugar::Livre;
}

QString textoDaSituacao(mid::SituacaoDoLugar situacao)
{
    switch (situacao) {
    case mid::SituacaoDoLugar::Livre:
        return QStringLiteral("Livre");
    case mid::SituacaoDoLugar::AConferir:
        return QStringLiteral("AConferir");
    case mid::SituacaoDoLugar::Guardado:
        return QStringLiteral("Guardado");
    case mid::SituacaoDoLugar::Retido:
        return QStringLiteral("Retido");
    case mid::SituacaoDoLugar::LimpezaInterrompida:
        return QStringLiteral("LimpezaInterrompida");
    }
    return QStringLiteral("?");
}

// Confere o código e, se o estado existe, cada campo. Primeiro o código; depois os campos do EstadoDoBanco.
void confereEstado(const Cenario& cenario, const Esperado& esperado)
{
    const mid::EntradaDoEstado entrada{cenario.banco,
                                       cenario.versaoDoReal,
                                       cenario.versaoDoBinario,
                                       cenario.tabelas,
                                       cenario.primeiro,
                                       cenario.segundo,
                                       cenario.resto,
                                       catalogoDeQuatroVersoes()};
    const auto obtido = mid::estadoDoBanco(entrada);
    const QString codigo = obtido ? QStringLiteral("<ok>") : QString::fromStdString(obtido.error().codigo());
    QCOMPARE(codigo, QString::fromLatin1(esperado.codigo));
    if (!obtido) {
        return;
    }
    QCOMPARE(obtido->precisaMigrar, esperado.precisaMigrar);
    QCOMPARE(obtido->restoNoTrabalho, esperado.resto);
    QCOMPARE(textoDaSituacao(obtido->primeiro), QString::fromLatin1(esperado.primeiro));
    QCOMPARE(textoDaSituacao(obtido->segundo), QString::fromLatin1(esperado.segundo));
}

} // namespace

void TstEstadoMigracao::estadoPelaVersaoEPelaMarca_data()
{
    QTest::addColumn<Cenario>("cenario");
    QTest::addColumn<Esperado>("esperado");
    const char* t1 = kTextoT1;
    const char* t2 = kTextoT2;

    QTest::newRow("normal_em_n")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b"}, std::nullopt, std::nullopt, false}
        << Esperado{"<ok>", false, false, "Livre", "Livre"};
    QTest::newRow("p1_real_em_k")
        << Cenario{"notalivre", 1, 3, {"tabela_a", "tabela_c"}, std::nullopt, std::nullopt, false}
        << Esperado{"<ok>", true, false, "Livre", "Livre"};
    QTest::newRow("p2_a_p6_antes_resto_no_trabalho")
        << Cenario{"notalivre", 1, 3, {"tabela_a", "tabela_c"}, std::nullopt, std::nullopt, true}
        << Esperado{"<ok>", true, true, "Livre", "Livre"};
    QTest::newRow("p6_depois_e_p7_sem_resultado")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::SemResultado), std::nullopt, false}
        << Esperado{"<ok>", false, false, "AConferir", "Livre"};
    QTest::newRow("p7_aprovada")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"<ok>", false, false, "Guardado", "Livre"};
    QTest::newRow("p7_retido")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Retido), std::nullopt, false}
        << Esperado{"<ok>", false, false, "Retido", "Livre"};
    QTest::newRow("p8_limpeza_interrompida")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"<ok>", false, false, "LimpezaInterrompida", "Livre"};
    QTest::newRow("p8_so_a_marca")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"<ok>", false, false, "LimpezaInterrompida", "Livre"};
    QTest::newRow("dois_lugares_guardados")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca", "nl_ant2_tabela_a",
                    "nl_ant2_tabela_b", "nl_ant2_tabela_c", "nl_ant2_marca"},
                   marca("notalivre", 1, 2, t1, R::Aprovada), marca("notalivre", 2, 3, t2, R::Aprovada), false}
        << Esperado{"<ok>", false, false, "Guardado", "Guardado"};
    QTest::newRow("retido_com_o_real_adiante")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 2, t1, R::Retido), std::nullopt, false}
        << Esperado{"<ok>", false, false, "Retido", "Livre"};
    QTest::newRow("dois_lugares_com_intervalo")
        << Cenario{"notalivre", 4, 4,
                   {"tabela_a", "tabela_b", "tabela_d", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca",
                    "nl_ant2_tabela_a", "nl_ant2_tabela_b", "nl_ant2_marca"},
                   marca("notalivre", 1, 2, t1, R::Retido), marca("notalivre", 3, 4, t2, R::Aprovada), false}
        << Esperado{"<ok>", false, false, "Retido", "Guardado"};
    QTest::newRow("real_atras_da_marca")
        << Cenario{"notalivre", 2, 3, {"tabela_a", "tabela_b", "tabela_c", "nl_ant_tabela_a", "nl_ant_tabela_c",
                                       "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("schema_mais_novo")
        << Cenario{"notalivre", 4, 3, {"tabela_a", "tabela_b", "tabela_d"}, std::nullopt, std::nullopt, false}
        << Esperado{"copia.schema_mais_novo", false, false, "Livre", "Livre"};
}

void TstEstadoMigracao::estadoPelaVersaoEPelaMarca()
{
    QFETCH(Cenario, cenario);
    QFETCH(Esperado, esperado);
    confereEstado(cenario, esperado);
}

void TstEstadoMigracao::anteriorAlheioRecusadoSemApagar_data()
{
    QTest::addColumn<Cenario>("cenario");
    QTest::addColumn<Esperado>("esperado");
    const char* t1 = kTextoT1;
    QTest::newRow("marca_de_outro_banco")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("outro", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"migracao.anterior_alheio", false, false, "Livre", "Livre"};
    QTest::newRow("tabela_fora_do_catalogo_da_versao")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_b", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"migracao.anterior_alheio", false, false, "Livre", "Livre"};
    QTest::newRow("tabelas_sem_marca")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b", "nl_ant_tabela_a"}, std::nullopt, std::nullopt, false}
        << Esperado{"migracao.anterior_alheio", false, false, "Livre", "Livre"};
}

void TstEstadoMigracao::anteriorAlheioRecusadoSemApagar()
{
    QFETCH(Cenario, cenario);
    QFETCH(Esperado, esperado);
    confereEstado(cenario, esperado);
}

void TstEstadoMigracao::estadoInconsistenteRecusadoSemApagar_data()
{
    QTest::addColumn<Cenario>("cenario");
    QTest::addColumn<Esperado>("esperado");
    const char* t1 = kTextoT1;
    const char* t2 = kTextoT2;

    QTest::newRow("marca_sem_avanco")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_b", "nl_ant_marca"},
                   marca("notalivre", 3, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("versao_da_marca_fora_do_catalogo")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 0, 3, t1, R::Aprovada), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_dados_da_troca")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marcaSem(Campo::Dona), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_k")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marcaSem(Campo::K), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_n")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marcaSem(Campo::N), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_troca")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marcaSem(Campo::Troca), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_nome_da_copia")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"},
                   marcaSem(Campo::NomeDaCopia), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_sem_linha")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca"}, std::nullopt,
                   std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("marca_lida_sem_tabela")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b"}, marca("notalivre", 1, 3, t1, R::Aprovada),
                   std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("subconjunto_sem_aprovacao")
        << Cenario{"notalivre", 3, 3, {"tabela_a", "tabela_b", "nl_ant_tabela_c", "nl_ant_marca"},
                   marca("notalivre", 1, 3, t1, R::SemResultado), std::nullopt, false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
    QTest::newRow("duas_marcas_fora_de_cadeia")
        << Cenario{"notalivre", 3, 3,
                   {"tabela_a", "tabela_b", "nl_ant_tabela_a", "nl_ant_tabela_c", "nl_ant_marca", "nl_ant2_tabela_a",
                    "nl_ant2_tabela_c", "nl_ant2_marca"},
                   marca("notalivre", 1, 2, t1, R::Aprovada), marca("notalivre", 1, 3, t2, R::Aprovada), false}
        << Esperado{"migracao.estado_inconsistente", false, false, "Livre", "Livre"};
}

void TstEstadoMigracao::estadoInconsistenteRecusadoSemApagar()
{
    QFETCH(Cenario, cenario);
    QFETCH(Esperado, esperado);
    confereEstado(cenario, esperado);
}

void TstEstadoMigracao::segundoAnteriorNoSegundoLugar_data()
{
    QTest::addColumn<LinhaLugar>("linha");
    QTest::newRow("os_dois_livres")
        << LinhaLugar{"Livre", false, "Livre", false, false, "<ok>", "Primeiro", "<sem>"};
    QTest::newRow("primeiro_ocupado")
        << LinhaLugar{"Guardado", true, "Livre", false, false, "<ok>", "Segundo", "<sem>"};
    QTest::newRow("so_o_segundo_ocupado")
        << LinhaLugar{"Livre", false, "Guardado", true, false, "<ok>", "Primeiro", "<sem>"};
    QTest::newRow("os_dois_ocupados_com_prazo")
        << LinhaLugar{"Guardado", true, "Guardado", true, false, "migracao.lugares_ocupados", "-", "V1"};
    QTest::newRow("mais_antigo_sem_prazo")
        << LinhaLugar{"Guardado", false, "Guardado", true, false, "migracao.lugares_ocupados", "-", "V2"};
    QTest::newRow("os_dois_sem_prazo")
        << LinhaLugar{"Retido", false, "Guardado", false, false, "migracao.lugares_ocupados", "-", "<sem>"};
    QTest::newRow("segundo_com_prazo_antes_do_primeiro")
        << LinhaLugar{"Guardado", true, "Guardado", true, true, "migracao.lugares_ocupados", "-", "V2"};
}

void TstEstadoMigracao::segundoAnteriorNoSegundoLugar()
{
    QFETCH(LinhaLugar, linha);
    const qint64 v1 = segundosDoTexto(kTextoT1) + kQuarentaEOitoHoras;
    const qint64 base2 = linha.segundoMaisAntigo ? segundosDoTexto(kTextoT1) - 2 * kHora : segundosDoTexto(kTextoT2);
    const qint64 v2 = base2 + kQuarentaEOitoHoras;
    const mid::LugarOcupado primeiro{situacaoDoTexto(linha.situacaoPrimeiro),
                                     linha.venceNoPrimeiro ? std::optional{mid::InstanteDoServidor{v1}}
                                                           : std::nullopt};
    const mid::LugarOcupado segundo{situacaoDoTexto(linha.situacaoSegundo),
                                    linha.venceNoSegundo ? std::optional{mid::InstanteDoServidor{v2}}
                                                         : std::nullopt};

    const auto obtido = mid::lugarDaProximaTroca(primeiro, segundo);
    const QString codigo = obtido ? QStringLiteral("<ok>") : QString::fromStdString(obtido.error().erro.codigo());
    QCOMPARE(codigo, QString::fromLatin1(linha.codigo));
    const QString lugar = obtido ? (*obtido == sql::LugarAnterior::Primeiro ? QStringLiteral("Primeiro")
                                                                           : QStringLiteral("Segundo"))
                                 : QStringLiteral("-");
    QCOMPARE(lugar, QString::fromLatin1(linha.lugar));
    const QString venceEm = (!obtido && obtido.error().venceEm) ? QString::number(obtido.error().venceEm->segundosUtc)
                                                                : QStringLiteral("<sem>");
    const QString esperadoVenceEm = linha.venceEm == "V1"   ? QString::number(v1)
                                    : linha.venceEm == "V2" ? QString::number(v2)
                                                            : QStringLiteral("<sem>");
    QCOMPARE(venceEm, esperadoVenceEm);
}

QTEST_APPLESS_MAIN(TstEstadoMigracao)

#include "tst_estado_migracao.moc"
