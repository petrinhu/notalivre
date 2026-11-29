// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do arquivo de cópia do Mid (NL-3.1c, passos 3 e 3b): sem servidor. Cada slot prova uma linha de
// DA-3.1c.7 e de DA-3.1c.33: o arquivo nasce 0600, nunca sobrescreve, não deixa resto quando a escrita falha no meio
// das partes, devolve código próprio para falta de espaço, nomeia o arquivo sem dado pessoal, recebe cada parte na hora
// e não segue link simbólico na leitura. Escrita falsa entra pela costura de ArquivoCopiaNovo.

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
#include <memory>
#include <utility>
#include <vector>

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <nl/base/erro.h>
#include <nl/mid/persistencia/arquivo_copia.h>
#include <nl/mid/persistencia/pasta_copias.h>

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

// Grava o conteúdo como uma parte só, pelo ArquivoCopiaNovo, e publica. O objeto morre ao sair, então um erro de
// escrita ou de publicação já deixou a pasta limpa quando a função devolve.
std::expected<void, nl::base::Erro> gravaTudo(const mid::PastaCopias& pasta, const mid::NomeDaCopia& nome,
                                              const QByteArray& dados, mid::EscritaDescritor escrita = {},
                                              mid::AberturaSemNome abrir = {})
{
    auto novo = mid::ArquivoCopiaNovo::abrir(pasta, nome, std::move(escrita), std::move(abrir));
    if (!novo) {
        return std::unexpected(novo.error());
    }
    (*novo)->dispositivo().write(dados);
    return (*novo)->publicar();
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
    void arquivoRecebeCadaParteNaHora();
    void aberturaDeLeituraRecusaLinkSimbolico();
    void aberturaDeLeituraRecusaArquivoNaoRegular();
    void aberturaDeLeituraDeCopiaAusente();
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
    const auto gravado = gravaTudo(*pasta, nome, dados);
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

    // Mesmo nome, arquivo anterior já existente: a publicação recusa e o conteúdo antigo fica byte a byte igual.
    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
    const QByteArray antiga("copia antiga que nao pode sumir");
    QFile anterior(arquivo);
    QVERIFY(anterior.open(QIODevice::WriteOnly));
    QVERIFY(anterior.write(antiga) == antiga.size());
    anterior.close();

    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia nova"));
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QFile lido(arquivo);
    QVERIFY(lido.open(QIODevice::ReadOnly));
    QCOMPARE(lido.readAll(), antiga);
}

void TstArquivoCopia::falhaNaGravacaoNaoDeixaArquivo()
{
    // A parte do meio falha: a publicação recusa e a pasta não guarda arquivo nem resto.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    int chamadas = 0;
    const auto segundaFalha = [&chamadas](int, const std::byte*, std::size_t n) -> ssize_t {
        if (++chamadas == 2) {
            errno = EIO;
            return -1;
        }
        return static_cast<ssize_t>(n);
    };
    {
        auto novo = mid::ArquivoCopiaNovo::abrir(*pasta, nome, segundaFalha);
        QVERIFY2(novo.has_value(), qPrintable(codigoDe(novo)));
        (*novo)->dispositivo().write(QByteArray("primeira parte"));
        (*novo)->dispositivo().write(QByteArray("segunda parte, que falha"));
        QCOMPARE(codigoDe((*novo)->publicar()), QStringLiteral("copia.gravacao"));
    }
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "a falha no meio das partes não pode deixar arquivo nem resto na pasta");
}

void TstArquivoCopia::semEspacoDevolveCodigoProprio()
{
    // Falta de espaço numa parte do meio: a publicação devolve copia.sem_espaco e a pasta volta sem arquivo.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    int chamadas = 0;
    const auto segundaSemEspaco = [&chamadas](int, const std::byte*, std::size_t n) -> ssize_t {
        if (++chamadas == 2) {
            errno = ENOSPC;
            return -1;
        }
        return static_cast<ssize_t>(n);
    };
    {
        auto novo = mid::ArquivoCopiaNovo::abrir(*pasta, nome, segundaSemEspaco);
        QVERIFY2(novo.has_value(), qPrintable(codigoDe(novo)));
        (*novo)->dispositivo().write(QByteArray("primeira parte"));
        (*novo)->dispositivo().write(QByteArray("segunda parte"));
        QCOMPARE(codigoDe((*novo)->publicar()), QStringLiteral("copia.sem_espaco"));
    }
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
    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia"), escritaSemEspaco);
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
        const auto gravado = gravaTudo(*pasta, nome, dados, {}, abrir);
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

    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia nova"), {}, abrirComEopnotsupp);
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
    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia parcial"), escritaComErroDeEs, abrirComEopnotsupp);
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
    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia"), trocaETrava, abrirComEopnotsupp);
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
    const auto gravado = gravaTudo(*pasta, nome, QByteArray("copia"), {}, abrirComEacces);
    QCOMPARE(codigoDe(gravado), QStringLiteral("copia.gravacao"));
    QVERIFY2(pastaVazia(caminhoDaPasta(tmp)), "erro de abertura que não é falta de O_TMPFILE não grava nada");
}

void TstArquivoCopia::arquivoRecebeCadaParteNaHora()
{
    // Cada parte chega ao descritor (pela costura) no instante em que é escrita no dispositivo, sem acumular em memória:
    // depois da primeira parte, a costura viu só ela; depois da segunda, viu as duas, uma por chamada. A costura anota e
    // escreve de verdade no descritor, então o conteúdo publicado no fim é o das duas partes.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto nome = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    std::vector<std::size_t> chegadas;
    const auto gravaChegada = [&chegadas](int descritor, const std::byte* dados, std::size_t n) -> ssize_t {
        chegadas.push_back(n);
        std::size_t escritos = 0;
        while (escritos < n) {
            const ssize_t aceitos = ::write(descritor, dados + escritos, n - escritos);
            if (aceitos <= 0) {
                return -1;
            }
            escritos += static_cast<std::size_t>(aceitos);
        }
        return static_cast<ssize_t>(n);
    };
    const QByteArray parte1("primeira parte");
    const QByteArray parte2("segunda parte, mais longa");
    const std::vector<std::size_t> depoisDaPrimeira{static_cast<std::size_t>(parte1.size())};
    const std::vector<std::size_t> depoisDaSegunda{static_cast<std::size_t>(parte1.size()),
                                                   static_cast<std::size_t>(parte2.size())};

    auto novo = mid::ArquivoCopiaNovo::abrir(*pasta, nome, gravaChegada);
    QVERIFY2(novo.has_value(), qPrintable(codigoDe(novo)));
    (*novo)->dispositivo().write(parte1);
    QVERIFY2(chegadas == depoisDaPrimeira, "a primeira parte tem de chegar ao descritor antes da segunda");
    (*novo)->dispositivo().write(parte2);
    QVERIFY2(chegadas == depoisDaSegunda, "a segunda parte tem de chegar na hora, sem acumular a primeira");

    const auto publicado = (*novo)->publicar();
    QVERIFY2(publicado.has_value(), qPrintable(codigoDe(publicado)));
    const QString arquivo = caminhoDaPasta(tmp) + QStringLiteral("/") + nome.texto();
    QFile lido(arquivo);
    QVERIFY(lido.open(QIODevice::ReadOnly));
    QCOMPARE(lido.readAll(), parte1 + parte2);
}

void TstArquivoCopia::aberturaDeLeituraRecusaLinkSimbolico()
{
    // Um link simbólico no lugar da cópia é recusado com copia.arquivo_inseguro (O_NOFOLLOW); o arquivo real abre e lê byte a byte.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto real = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x1111111111111111ULL);
    const QByteArray conteudo("conteudo da copia lida");
    const auto gravado = gravaTudo(*pasta, real, conteudo);
    QVERIFY2(gravado.has_value(), qPrintable(codigoDe(gravado)));

    const auto link = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x2222222222222222ULL);
    const QByteArray alvo = QFile::encodeName(pastaPath + QStringLiteral("/") + real.texto());
    const QByteArray ligacao = QFile::encodeName(pastaPath + QStringLiteral("/") + link.texto());
    QVERIFY(::symlink(alvo.constData(), ligacao.constData()) == 0);

    const auto recusado = mid::abrirCopiaParaLeitura(*pasta, link);
    QCOMPARE(codigoDe(recusado), QStringLiteral("copia.arquivo_inseguro"));

    const auto aberto = mid::abrirCopiaParaLeitura(*pasta, real);
    QVERIFY2(aberto.has_value(), qPrintable(codigoDe(aberto)));
    QCOMPARE((*aberto)->dispositivo().readAll(), conteudo);
}

void TstArquivoCopia::aberturaDeLeituraRecusaArquivoNaoRegular()
{
    // Diretório e FIFO no lugar da cópia recusam com copia.arquivo_inseguro. A FIFO tem de voltar sem travar: sem
    // O_NONBLOCK, o openat bloqueia até outra ponta abrir (fifo(7)), e o slot ficaria preso até o limite do CTest.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto dir = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x3333333333333333ULL);
    QVERIFY(QDir(pastaPath).mkdir(dir.texto()));
    QCOMPARE(codigoDe(mid::abrirCopiaParaLeitura(*pasta, dir)), QStringLiteral("copia.arquivo_inseguro"));

    const auto fifo = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x4444444444444444ULL);
    const QByteArray caminhoFifo = QFile::encodeName(pastaPath + QStringLiteral("/") + fifo.texto());
    QVERIFY(::mkfifo(caminhoFifo.constData(), 0600) == 0);
    QCOMPARE(codigoDe(mid::abrirCopiaParaLeitura(*pasta, fifo)), QStringLiteral("copia.arquivo_inseguro"));
}

void TstArquivoCopia::aberturaDeLeituraDeCopiaAusente()
{
    // Nome sem arquivo na pasta: ENOENT vira copia.ausente, e não copia.pasta_insegura nem copia.leitura.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const auto ausente = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x5555555555555555ULL);
    QCOMPARE(codigoDe(mid::abrirCopiaParaLeitura(*pasta, ausente)), QStringLiteral("copia.ausente"));
}

QTEST_APPLESS_MAIN(TstArquivoCopia)
#include "tst_arquivo_copia.moc"
