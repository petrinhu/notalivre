// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade dos prazos de retenção (NL-3.1d, passo 3, DA-3.1d.9, .10 e .18): sem servidor e sem relógio. Os
// instantes são valores: T é a troca do anterior (do servidor), G a geração da cópia e R a saída do anterior (locais).
// Cada linha fixa a decisão (sai) como primeira asserção, depois o vencimento como texto (<sem> ou segundos UTC).

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QTime>
#include <QTimeZone>
#include <QtCore/qtenvironmentvariables.h>
#include <QtTest>

#include <ctime>

#include <optional>
#include <span>
#include <type_traits>
#include <vector>

#include "retencao.h"

namespace mid = nl::mid::persistencia;

// Ressalva d do Narciso: o instante do servidor e o do relógio local não se convertem um no outro (C++ não os mistura).
static_assert(!std::is_convertible_v<mid::InstanteDoServidor, mid::InstanteLocal>,
              "o instante do servidor não converte para o instante local");
static_assert(!std::is_convertible_v<mid::InstanteLocal, mid::InstanteDoServidor>,
              "o instante local não converte para o instante do servidor");

namespace {

constexpr qint64 kHora = 3600;
constexpr qint64 kDia = 24 * kHora;

// Texto dos instantes: T (troca do servidor), G (geração da cópia) e R (saída do anterior, dez dias depois de G).
constexpr const char kTextoT[] = "20270110T120000Z";
constexpr const char kTextoG[] = "20270115T080000Z";
constexpr const char kTextoR[] = "20270125T080000Z";
// Horário no buraco da transição do horário de verão de America/Sao_Paulo (2018-11-04, 00:00 vira 01:00): 00:30 não existe local.
constexpr const char kTextoNoBuraco[] = "20181104T003000Z";

// Fuso com transição, fixado antes do main: a leitura do nome não pode depender do fuso da máquina (ressalva A).
// Fuso com transição, fixado antes do main: a leitura do nome não pode depender do fuso da máquina (ressalva A).
[[maybe_unused]] const bool kFusoComTransicao = [] {
    qputenv("TZ", "America/Sao_Paulo");
    tzset();
    return true;
}();

// Data e hora separadas, em UTC: o helper não passa pelo fuso local (o mesmo padrão de retencao_nome.cpp).
QDateTime instanteDoTexto(const char* texto)
{
    const QString lido = QString::fromLatin1(texto);
    const QDate dia = QDate::fromString(lido.first(8), QStringLiteral("yyyyMMdd"));
    const QTime momento = QTime::fromString(lido.sliced(9, 6), QStringLiteral("HHmmss"));
    return QDateTime(dia, momento, QTimeZone::utc());
}

QDateTime referencia(const QByteArray& nome)
{
    if (nome == "T") {
        return instanteDoTexto(kTextoT);
    }
    if (nome == "G") {
        return instanteDoTexto(kTextoG);
    }
    if (nome == "Y" || nome == "Z") {
        return instanteDoTexto(kTextoNoBuraco);
    }
    return instanteDoTexto(kTextoR);
}

qint64 segundosDe(const QByteArray& nome)
{
    return referencia(nome).toSecsSinceEpoch();
}

// Nome da cópia com a forma do passo 7: copia-AAAAMMDDTHHMMSSZ-<16 hex>.nlcopia, e com -R<AAAAMMDDTHHMMSSZ> antes da extensão.
QByteArray nomeCopia(bool comR)
{
    QByteArray nome = "copia-20270115T080000Z-0123456789abcdef";
    if (comR) {
        nome += "-R20270125T080000Z";
    }
    return nome + ".nlcopia";
}

// Qual função o caso testa. Typed, para que a escolha não dependa de texto.
enum class Alvo { Anterior, Copia };

// Um caso de prazo. Anterior mede a partir de T; Copia mede a partir de G, com o nome e a citação.
struct Caso {
    Alvo alvo;
    QByteArray resultado;
    bool cifrada;
    QByteArray cofres;
    QByteArray nome;
    bool citada;
    qint64 deltaAgora;
    bool sai;
    bool temVencimento;
    QByteArray refVencimento;
    qint64 deltaVencimento;
};

Caso casoAnterior(const char* resultado, bool cifrada, const char* cofres, qint64 deltaAgora, bool sai,
                  bool temVencimento, qint64 deltaVencimento)
{
    return Caso{Alvo::Anterior, resultado, cifrada, cofres, "", false, deltaAgora, sai, temVencimento, "T",
                deltaVencimento};
}

Caso casoCopia(const QByteArray& nome, bool citada, qint64 deltaAgora, bool sai, bool temVencimento,
               const char* refVencimento, qint64 deltaVencimento)
{
    return Caso{Alvo::Copia, "Aprovada", false, "EmDia", nome, citada, deltaAgora, sai, temVencimento, refVencimento,
                deltaVencimento};
}

mid::ResultadoPosTroca resultadoDoTexto(const QByteArray& texto)
{
    if (texto == "Aprovada") {
        return mid::ResultadoPosTroca::Aprovada;
    }
    if (texto == "Retido") {
        return mid::ResultadoPosTroca::Retido;
    }
    return mid::ResultadoPosTroca::SemResultado;
}

mid::EstadoDosCofres cofresDoTexto(const QByteArray& texto)
{
    if (texto == "Atrasado") {
        return mid::EstadoDosCofres::Atrasado;
    }
    if (texto == "Indisponivel") {
        return mid::EstadoDosCofres::Indisponivel;
    }
    return mid::EstadoDosCofres::EmDia;
}

// Vencimento esperado como texto: "<sem>" ou os segundos UTC da referência mais o delta.
QString vencimentoEsperado(const Caso& caso)
{
    if (!caso.temVencimento) {
        return QStringLiteral("<sem>");
    }
    return QString::number(segundosDe(caso.refVencimento) + caso.deltaVencimento);
}

// Uma função testada, uma auxiliar: prazoDoAnterior. Primeiro a decisão, depois o vencimento.
void conferePrazoDoAnterior(const Caso& caso)
{
    const mid::InstanteDoServidor troca{segundosDe("T")};
    const mid::InstanteDoServidor agora{segundosDe("T") + caso.deltaAgora};
    const mid::PrazoDoAnterior prazo = mid::prazoDoAnterior(troca, resultadoDoTexto(caso.resultado), caso.cifrada,
                                                            cofresDoTexto(caso.cofres), agora);
    QCOMPARE(prazo.sai, caso.sai);
    const QString obtido = prazo.vencimento ? QString::number(prazo.vencimento->segundosUtc)
                                            : QStringLiteral("<sem>");
    QCOMPARE(obtido, vencimentoEsperado(caso));
}

// Uma função testada, uma auxiliar: prazoDaCopia. Primeiro a decisão, depois o vencimento.
void conferePrazoDaCopia(const Caso& caso)
{
    std::vector<QByteArray> citados;
    if (caso.citada) {
        citados.push_back(caso.nome);
    }
    const mid::InstanteLocal agora{segundosDe("G") + caso.deltaAgora};
    const mid::PrazoDaCopia prazo = mid::prazoDaCopia(caso.nome, citados, agora);
    QCOMPARE(prazo.sai, caso.sai);
    const QString obtido = prazo.vencimento ? QString::number(prazo.vencimento->segundosUtc)
                                            : QStringLiteral("<sem>");
    QCOMPARE(obtido, vencimentoEsperado(caso));
}

} // namespace

Q_DECLARE_METATYPE(Caso)

class TstRetencao : public QObject
{
    Q_OBJECT

private slots:
    void anteriorGuardado48hComRelogioInjetado();
    void anteriorGuardado48hComRelogioInjetado_data();
    void copiaGuardada30DiasDepoisDoAnterior();
    void copiaGuardada30DiasDepoisDoAnterior_data();
    void anteriorRetidoNuncaSai();
    void anteriorRetidoNuncaSai_data();
    void copiaSemAnteriorGuardada48hMais30Dias();
    void copiaSemAnteriorGuardada48hMais30Dias_data();
    void relogioAtrasadoNaoRemove();
    void relogioAtrasadoNaoRemove_data();
    void limpezaBloqueadaComCofreAtrasado();
    void limpezaBloqueadaComCofreAtrasado_data();
    void copiaCitadaPelaMarcaNuncaSai();
    void copiaCitadaPelaMarcaNuncaSai_data();
    void nomeForaDoPadraoNuncaSai();
    void nomeForaDoPadraoNuncaSai_data();
};

void TstRetencao::anteriorGuardado48hComRelogioInjetado_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("quarenta_e_sete_59_59_fica") << casoAnterior("Aprovada", false, "EmDia", 172799, false, true, 2 * kDia);
    QTest::newRow("quarenta_e_oito_sai") << casoAnterior("Aprovada", false, "EmDia", 2 * kDia, true, true, 2 * kDia);
    QTest::newRow("um_ano_depois_sai") << casoAnterior("Aprovada", false, "EmDia", 365 * kDia, true, true, 2 * kDia);
    QTest::newRow("sem_conferencia_pos_troca_fica")
        << casoAnterior("SemResultado", false, "EmDia", 365 * kDia, false, false, 0);
}

void TstRetencao::anteriorGuardado48hComRelogioInjetado()
{
    QFETCH(Caso, caso);
    conferePrazoDoAnterior(caso);
}

void TstRetencao::copiaGuardada30DiasDepoisDoAnterior_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("trinta_dias_da_geracao_ainda_fica")
        << casoCopia(nomeCopia(true), false, 30 * kDia + 1, false, true, "R", 30 * kDia);
    QTest::newRow("um_segundo_antes_fica")
        << casoCopia(nomeCopia(true), false, 40 * kDia - 1, false, true, "R", 30 * kDia);
    QTest::newRow("no_prazo_sai") << casoCopia(nomeCopia(true), false, 40 * kDia, true, true, "R", 30 * kDia);
    QTest::newRow("r_no_horario_de_verao_sai")
        << casoCopia("copia-20270115T080000Z-0123456789abcdef-R20181104T003000Z.nlcopia", false, 0, true, true, "Y",
                     30 * kDia);
}

void TstRetencao::copiaGuardada30DiasDepoisDoAnterior()
{
    QFETCH(Caso, caso);
    conferePrazoDaCopia(caso);
}

void TstRetencao::anteriorRetidoNuncaSai_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("retido_um_ano_depois") << casoAnterior("Retido", false, "EmDia", 365 * kDia, false, false, 0);
    QTest::newRow("retido_com_cofres_em_dia_e_cifrada")
        << casoAnterior("Retido", true, "EmDia", 365 * kDia, false, false, 0);
}

void TstRetencao::anteriorRetidoNuncaSai()
{
    QFETCH(Caso, caso);
    conferePrazoDoAnterior(caso);
}

void TstRetencao::copiaSemAnteriorGuardada48hMais30Dias_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("um_segundo_antes_fica")
        << casoCopia(nomeCopia(false), false, 32 * kDia - 1, false, true, "G", 32 * kDia);
    QTest::newRow("no_prazo_sai") << casoCopia(nomeCopia(false), false, 32 * kDia, true, true, "G", 32 * kDia);
    QTest::newRow("geracao_no_horario_de_verao_sai")
        << casoCopia("copia-20181104T003000Z-0123456789abcdef.nlcopia", false, 0, true, true, "Z", 32 * kDia);
}

void TstRetencao::copiaSemAnteriorGuardada48hMais30Dias()
{
    QFETCH(Caso, caso);
    conferePrazoDaCopia(caso);
}

void TstRetencao::relogioAtrasadoNaoRemove_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("anterior_um_segundo_antes_da_troca")
        << casoAnterior("Aprovada", false, "EmDia", -1, false, true, 2 * kDia);
    QTest::newRow("copia_com_r_um_segundo_antes_de_r")
        << casoCopia(nomeCopia(true), false, 10 * kDia - 1, false, true, "R", 30 * kDia);
    QTest::newRow("copia_sem_r_um_ano_antes_da_geracao")
        << casoCopia(nomeCopia(false), false, -365 * kDia, false, true, "G", 32 * kDia);
}

void TstRetencao::relogioAtrasadoNaoRemove()
{
    QFETCH(Caso, caso);
    if (caso.alvo == Alvo::Anterior) {
        conferePrazoDoAnterior(caso);
    } else {
        conferePrazoDaCopia(caso);
    }
}

void TstRetencao::limpezaBloqueadaComCofreAtrasado_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("cifrada_sai_cofre_atrasado")
        << casoAnterior("Aprovada", true, "Atrasado", 49 * kHora, false, false, 0);
    QTest::newRow("cifrada_sai_gancho_indisponivel")
        << casoAnterior("Aprovada", true, "Indisponivel", 49 * kHora, false, false, 0);
    QTest::newRow("cifrada_sai_cofres_em_dia")
        << casoAnterior("Aprovada", true, "EmDia", 49 * kHora, true, true, 2 * kDia);
    QTest::newRow("sem_cifrada_que_sai_cofre_atrasado")
        << casoAnterior("Aprovada", false, "Atrasado", 49 * kHora, true, true, 2 * kDia);
}

void TstRetencao::limpezaBloqueadaComCofreAtrasado()
{
    QFETCH(Caso, caso);
    conferePrazoDoAnterior(caso);
}

void TstRetencao::copiaCitadaPelaMarcaNuncaSai_data()
{
    QTest::addColumn<Caso>("caso");
    QTest::newRow("citada_sem_r") << casoCopia(nomeCopia(false), true, 365 * kDia, false, false, "", 0);
    QTest::newRow("citada_com_r") << casoCopia(nomeCopia(true), true, 365 * kDia, false, false, "", 0);
    QTest::newRow("mesmo_nome_sem_citacao_sai")
        << casoCopia(nomeCopia(false), false, 365 * kDia, true, true, "G", 32 * kDia);
}

void TstRetencao::copiaCitadaPelaMarcaNuncaSai()
{
    QFETCH(Caso, caso);
    conferePrazoDaCopia(caso);
}

void TstRetencao::nomeForaDoPadraoNuncaSai_data()
{
    QTest::addColumn<Caso>("caso");
    const qint64 dezAnos = 3650 * kDia;
    const QByteArray nomeCerto = nomeCopia(false);
    QTest::newRow("temporario_da_gravacao")
        << casoCopia(".nl-copia-tmp-0123456789abcdef", false, dezAnos, false, false, "", 0);
    QTest::newRow("sufixo_a_mais") << casoCopia(nomeCerto + ".bak", false, dezAnos, false, false, "", 0);
    QTest::newRow("hex_maiusculo")
        << casoCopia("copia-20270115T080000Z-0123456789ABCDEF.nlcopia", false, dezAnos, false, false, "", 0);
    QTest::newRow("hex_curto")
        << casoCopia("copia-20270115T080000Z-0123456789abcde.nlcopia", false, dezAnos, false, false, "", 0);
    QTest::newRow("mes_treze")
        << casoCopia("copia-20271315T080000Z-0123456789abcdef.nlcopia", false, dezAnos, false, false, "", 0);
    QTest::newRow("dia_30_de_fevereiro")
        << casoCopia("copia-20270230T080000Z-0123456789abcdef.nlcopia", false, dezAnos, false, false, "", 0);
    QTest::newRow("r_com_dia_30_de_fevereiro")
        << casoCopia("copia-20270115T080000Z-0123456789abcdef-R20270230T080000Z.nlcopia", false, dezAnos, false,
                     false, "", 0);
    QTest::newRow("r_com_mes_treze")
        << casoCopia("copia-20270115T080000Z-0123456789abcdef-R20271315T080000Z.nlcopia", false, dezAnos, false,
                     false, "", 0);
    QTest::newRow("r_duplo")
        << casoCopia("copia-20270115T080000Z-0123456789abcdef-R20270125T080000Z-R20270125T080000Z.nlcopia", false,
                     dezAnos, false, false, "", 0);
    QTest::newRow("sem_extensao")
        << casoCopia("copia-20270115T080000Z-0123456789abcdef", false, dezAnos, false, false, "", 0);
    QTest::newRow("outro_arquivo") << casoCopia("notas.txt", false, dezAnos, false, false, "", 0);
    QTest::newRow("com_barra") << casoCopia(QByteArray("x/") + nomeCerto, false, dezAnos, false, false, "", 0);
}

void TstRetencao::nomeForaDoPadraoNuncaSai()
{
    QFETCH(Caso, caso);
    conferePrazoDaCopia(caso);
}

QTEST_APPLESS_MAIN(TstRetencao)

#include "tst_retencao.moc"
