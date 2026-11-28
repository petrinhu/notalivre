// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do arquivo de cópia do Mid (NL-3.1c, passo 3): sem servidor. Cada slot prova uma linha de
// DA-3.1c.7: o arquivo nasce 0600, nunca sobrescreve, não deixa resto quando a gravação falha, devolve código próprio
// para falta de espaço e nomeia o arquivo sem dado pessoal. Escrita falsa entra pela costura de gravarCopiaNova.

#include <nl/base/erro.h>
#include <nl/mid/persistencia/arquivo_copia.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>
#include <QtTest>

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <span>

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace mid = nl::mid::persistencia;

namespace {

// Restaura o umask ao sair, inclusive quando um QVERIFY encerra o slot cedo.
class UmaskZero
{
public:
    UmaskZero() : anterior_(::umask(0)) {}
    ~UmaskZero() { ::umask(anterior_); }
    UmaskZero(const UmaskZero&) = delete;
    UmaskZero& operator=(const UmaskZero&) = delete;

private:
    mode_t anterior_;
};

int modoDe(const QString& caminho)
{
    struct stat estado{};
    if (::stat(QFile::encodeName(caminho).constData(), &estado) != 0) {
        return -1;
    }
    return static_cast<int>(estado.st_mode & 07777);
}

template <typename T>
QString codigoDe(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QString() : QString::fromStdString(resultado.error().codigo());
}

std::chrono::system_clock::time_point instanteUtc(int ano, int mes, int dia, int hora, int minuto, int segundo)
{
    const qint64 segundos =
        QDateTime(QDate(ano, mes, dia), QTime(hora, minuto, segundo), QTimeZone::utc()).toSecsSinceEpoch();
    return std::chrono::system_clock::time_point(std::chrono::seconds(segundos));
}

std::span<const std::byte> comoBytes(const QByteArray& dados)
{
    return {reinterpret_cast<const std::byte*>(dados.constData()), static_cast<std::size_t>(dados.size())};
}

// Escritas falsas da costura: falta de espaço e erro de E/S, cada uma devolve -1 com o errno do caso.
ssize_t escritaSemEspaco(int, const std::byte*, std::size_t)
{
    errno = ENOSPC;
    return -1;
}

ssize_t escritaComErroDeEs(int, const std::byte*, std::size_t)
{
    errno = EIO;
    return -1;
}

// Pasta de teste aberta pelo caminho real de abrirPastaCopias (que cria notalivre/copias 0700 se faltar).
QString caminhoDaPasta(const QTemporaryDir& tmp)
{
    return tmp.path() + QStringLiteral("/notalivre/copias");
}

bool pastaVazia(const QString& pasta)
{
    return QDir(pasta).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty();
}

int contaEntradas(const QString& pasta)
{
    return static_cast<int>(QDir(pasta).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).size());
}

// Aberturas falsas da costura: EOPNOTSUPP e EISDIR forçam o caminho alternativo (open(2)); EACCES é erro que não o aciona.
int abrirComEopnotsupp(int)
{
    errno = EOPNOTSUPP;
    return -1;
}

int abrirComEisdir(int)
{
    errno = EISDIR;
    return -1;
}

int abrirComEacces(int)
{
    errno = EACCES;
    return -1;
}

} // namespace

class TstArquivoCopia : public QObject
{
    Q_OBJECT

private slots:
    void arquivoNasceSoDoDono();
    void copiaAnteriorNuncaSobrescrita();
    void falhaNaGravacaoNaoDeixaArquivo();
    void semEspacoDevolveCodigoProprio();
    void nomeSemDadoPessoal();
    void erroSemCaminho();
    void fallbackGravaComoDono0600ConteudoExato();
    void fallbackNuncaSobrescreve();
    void falhaNoFallbackNaoDeixaTemporario();
    void fallbackNaoRemoveArquivoAlheio();
    void outroErroDeAberturaNaoVaiAoFallback();
};

void TstArquivoCopia::arquivoNasceSoDoDono()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    UmaskZero semMascara;
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const QByteArray dados("copia de teste");
    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(dados));
    QVERIFY2(gravado.has_value(), qPrintable(codigoDe(gravado)));

    const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
    QCOMPARE(modoDe(arquivo), 0600);
    QFile lido(arquivo);
    QVERIFY(lido.open(QIODevice::ReadOnly));
    QCOMPARE(lido.readAll(), dados);
}

void TstArquivoCopia::copiaAnteriorNuncaSobrescrita()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    // Mesmo nome, arquivo anterior já existente: a gravação recusa e o conteúdo antigo fica byte a byte igual.
    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
    const QByteArray antiga("copia antiga que nao pode sumir");
    QFile anterior(arquivo);
    QVERIFY(anterior.open(QIODevice::WriteOnly));
    QVERIFY(anterior.write(antiga) == antiga.size());
    anterior.close();

    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia nova")));
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QFile lido(arquivo);
    QVERIFY(lido.open(QIODevice::ReadOnly));
    QCOMPARE(lido.readAll(), antiga);
}

void TstArquivoCopia::falhaNaGravacaoNaoDeixaArquivo()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado =
        mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia parcial")), escritaComErroDeEs);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "a gravação que falhou não pode deixar arquivo nem resto na pasta");
}

void TstArquivoCopia::semEspacoDevolveCodigoProprio()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia")), escritaSemEspaco);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.sem_espaco"));
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "sem espaço, a pasta não pode ficar com arquivo");
}

void TstArquivoCopia::nomeSemDadoPessoal()
{
    // copia-AAAAMMDDTHHMMSSZ-<16 hexadecimais minúsculos>.nlcopia, do instante UTC e dos 64 bits injetados.
    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    QCOMPARE(nome.texto(), QStringLiteral("copia-20261128T183900Z-0001020304050607.nlcopia"));

    const auto outro = mid::nomeDaCopia(instanteUtc(2026, 1, 2, 3, 4, 5), 0xABCDEFULL);
    QCOMPARE(outro.texto(), QStringLiteral("copia-20260102T030405Z-0000000000abcdef.nlcopia"));
}

void TstArquivoCopia::erroSemCaminho()
{
    // A mensagem de erro não leva o caminho da pasta, o nome do arquivo nem barra de caminho.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia")), escritaSemEspaco);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.sem_espaco"));

    const QString mensagem = QString::fromStdString(gravado.error().mensagem());
    QVERIFY(!mensagem.isEmpty());
    QVERIFY2(!mensagem.contains(tmp.path()), "a mensagem não pode levar o caminho da pasta");
    QVERIFY2(!mensagem.contains(nome.texto()), "a mensagem não pode levar o nome do arquivo");
    QVERIFY2(!mensagem.contains(QStringLiteral("/")), "a mensagem não pode levar barra de caminho");
}

void TstArquivoCopia::fallbackGravaComoDono0600ConteudoExato()
{
    // Para EOPNOTSUPP e EISDIR o arquivo sai 0600 com o conteúdo exato, e nenhum temporário sobra na pasta.
    const QByteArray dados("copia pelo caminho alternativo");
    for (const auto abrir : {&abrirComEopnotsupp, &abrirComEisdir}) {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        UmaskZero semMascara;
        const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
        QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

        const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
        const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(dados), {}, abrir);
        QVERIFY2(gravado.has_value(), qPrintable(codigoDe(gravado)));

        const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
        QCOMPARE(modoDe(arquivo), 0600);
        QFile lido(arquivo);
        QVERIFY(lido.open(QIODevice::ReadOnly));
        QCOMPARE(lido.readAll(), dados);
        QCOMPARE(contaEntradas(caminhoDaPasta(tmp)), 1);
    }
}

void TstArquivoCopia::fallbackNuncaSobrescreve()
{
    // Com o nome final já existente, RENAME_NOREPLACE recusa: o conteúdo antigo fica byte a byte e nada sobra.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
    const QByteArray antiga("copia antiga do caminho alternativo");
    QFile anterior(arquivo);
    QVERIFY(anterior.open(QIODevice::WriteOnly));
    QVERIFY(anterior.write(antiga) == antiga.size());
    anterior.close();

    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia nova")), {}, abrirComEopnotsupp);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QFile lido(arquivo);
    QVERIFY(lido.open(QIODevice::ReadOnly));
    QCOMPARE(lido.readAll(), antiga);
    QCOMPARE(contaEntradas(caminhoDaPasta(tmp)), 1);
}

void TstArquivoCopia::falhaNoFallbackNaoDeixaTemporario()
{
    // Falha de escrita depois de criado o temporário: o próprio temporário é removido e a pasta volta vazia.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia parcial")),
                                              escritaComErroDeEs, abrirComEopnotsupp);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "a falha no caminho alternativo não pode deixar temporário na pasta");
}

void TstArquivoCopia::fallbackNaoRemoveArquivoAlheio()
{
    // A escrita troca o temporário por um arquivo alheio de mesmo nome e falha. A remoção confere o inode e deixa o
    // alheio intacto: só remove o nome que o próprio processo criou.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto trocaETrava = [pastaPath](int, const std::byte*, std::size_t) -> ssize_t {
        const QStringList temporarios =
            QDir(pastaPath).entryList(QStringList{QStringLiteral(".nl-copia-tmp-*")}, QDir::Files | QDir::Hidden);
        for (const QString& temporario : temporarios) {
            const QString caminho = pastaPath + QStringLiteral("/") + temporario;
            QFile::remove(caminho);
            QFile alheio(caminho);
            if (alheio.open(QIODevice::WriteOnly)) {
                alheio.write("alheio");
            }
        }
        errno = EIO;
        return -1;
    };

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado =
        mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia")), trocaETrava, abrirComEopnotsupp);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));

    const QStringList restos = QDir(pastaPath).entryList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);
    QVERIFY2(restos.size() == 1, "o arquivo alheio tem de continuar na pasta, e só ele");
    QFile alheio(pastaPath + QStringLiteral("/") + restos.first());
    QVERIFY(alheio.open(QIODevice::ReadOnly));
    QCOMPARE(alheio.readAll(), QByteArray("alheio"));
}

void TstArquivoCopia::outroErroDeAberturaNaoVaiAoFallback()
{
    // EACCES não é falta de O_TMPFILE: recusa, sem temporário e sem arquivo, em vez de cair no caminho alternativo.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto gravado = mid::gravarCopiaNova(*pasta, nome, comoBytes(QByteArray("copia")), {}, abrirComEacces);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "erro de abertura que não é falta de O_TMPFILE não grava nada");
}

QTEST_APPLESS_MAIN(TstArquivoCopia)
#include "tst_arquivo_copia.moc"
