// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade da pasta de cópias do Mid (NL-3.1c, passo 3): sem servidor. Cada slot prova uma linha de
// DA-3.1c.7 (pasta 0700, do dono, sem seguir link) e de DA-3.1c.23 (XDG_DATA_HOME vazio ou relativo é ignorado).

#include <nl/base/erro.h>
#include <nl/mid/persistencia/pasta_copias.h>

#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#include <expected>

#include <sys/stat.h>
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

// Permissões de dono, grupo e outros do caminho (07777), ou -1 se o caminho não existe.
int modoDe(const QString& caminho)
{
    struct stat estado{};
    if (::stat(QFile::encodeName(caminho).constData(), &estado) != 0) {
        return -1;
    }
    return static_cast<int>(estado.st_mode & 07777);
}

// Código estável do erro, ou vazio quando o resultado deu certo.
template <typename T>
QString codigoDe(const std::expected<T, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QString() : QString::fromStdString(resultado.error().codigo());
}

} // namespace

class TstPastaCopias : public QObject
{
    Q_OBJECT

private slots:
    void pastaPeloXdgDataHome();
    void pastaPadraoSemXdg();
    void xdgDataHomeRelativoIgnorado();
    void pastaNasceSoDoDono();
    void pastaLargaFicaSoDoDono();
    void pastaQueELinkSimbolicoRecusada();
};

void TstPastaCopias::pastaPeloXdgDataHome()
{
    const auto caminho = mid::caminhoDaPastaCopias(QStringLiteral("/dados/xdg"), QStringLiteral("/casa/u"));
    QVERIFY2(caminho.has_value(), qPrintable(codigoDe(caminho)));
    QCOMPARE(*caminho, QStringLiteral("/dados/xdg/notalivre/copias"));
}

void TstPastaCopias::pastaPadraoSemXdg()
{
    // Sem XDG_DATA_HOME (nulo) ou vazio, a pasta fica em $HOME/.local/share; sem HOME absoluto, recusa.
    const auto semXdg = mid::caminhoDaPastaCopias(QString(), QStringLiteral("/casa/u"));
    QVERIFY2(semXdg.has_value(), qPrintable(codigoDe(semXdg)));
    QCOMPARE(*semXdg, QStringLiteral("/casa/u/.local/share/notalivre/copias"));

    const auto xdgVazio = mid::caminhoDaPastaCopias(QStringLiteral(""), QStringLiteral("/casa/u"));
    QVERIFY2(xdgVazio.has_value(), qPrintable(codigoDe(xdgVazio)));
    QCOMPARE(*xdgVazio, QStringLiteral("/casa/u/.local/share/notalivre/copias"));

    const auto semNada = mid::caminhoDaPastaCopias(QString(), QString());
    QCOMPARE(codigoDe(semNada), QStringLiteral("copia.pasta_insegura"));
}

void TstPastaCopias::xdgDataHomeRelativoIgnorado()
{
    // DA-3.1c.23: a especificação XDG manda ignorar caminho relativo; o padrão vale no lugar dele.
    const auto relativo = mid::caminhoDaPastaCopias(QStringLiteral("dados/relativo"), QStringLiteral("/casa/u"));
    QVERIFY2(relativo.has_value(), qPrintable(codigoDe(relativo)));
    QCOMPARE(*relativo, QStringLiteral("/casa/u/.local/share/notalivre/copias"));

    const auto ponto = mid::caminhoDaPastaCopias(QStringLiteral("./dados"), QStringLiteral("/casa/u"));
    QVERIFY2(ponto.has_value(), qPrintable(codigoDe(ponto)));
    QCOMPARE(*ponto, QStringLiteral("/casa/u/.local/share/notalivre/copias"));
}

void TstPastaCopias::pastaNasceSoDoDono()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString pasta = tmp.path() + QStringLiteral("/notalivre/copias");

    UmaskZero semMascara;
    const auto aberta = mid::abrirPastaCopias(pasta);
    QVERIFY2(aberta.has_value(), qPrintable(codigoDe(aberta)));
    QCOMPARE(modoDe(pasta), 0700);
}

void TstPastaCopias::pastaLargaFicaSoDoDono()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString pasta = tmp.path() + QStringLiteral("/notalivre/copias");
    QVERIFY(QDir().mkpath(pasta));
    QVERIFY(::chmod(QFile::encodeName(pasta).constData(), 0755) == 0);
    QCOMPARE(modoDe(pasta), 0755);

    const auto aberta = mid::abrirPastaCopias(pasta);
    QVERIFY2(aberta.has_value(), qPrintable(codigoDe(aberta)));
    QCOMPARE(modoDe(pasta), 0700);
}

void TstPastaCopias::pastaQueELinkSimbolicoRecusada()
{
    // O alvo é uma pasta 0700 do próprio usuário: só o link faz a recusa, não o modo nem o dono.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString alvo = tmp.path() + QStringLiteral("/alvo");
    QVERIFY(QDir().mkpath(alvo));
    QVERIFY(::chmod(QFile::encodeName(alvo).constData(), 0700) == 0);

    const QString pasta = tmp.path() + QStringLiteral("/notalivre/copias");
    QVERIFY(QDir().mkpath(tmp.path() + QStringLiteral("/notalivre")));
    QVERIFY(::symlink(QFile::encodeName(alvo).constData(), QFile::encodeName(pasta).constData()) == 0);

    const auto aberta = mid::abrirPastaCopias(pasta);
    QCOMPARE(codigoDe(aberta), QStringLiteral("copia.pasta_insegura"));
    QCOMPARE(modoDe(alvo), 0700);
}

QTEST_APPLESS_MAIN(TstPastaCopias)
#include "tst_pasta_copias.moc"
