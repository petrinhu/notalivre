// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Testes de unidade do arquivo de cópia do Mid (NL-3.1c, passos 3 e 3b): sem servidor. Cada slot prova uma linha de
// DA-3.1c.7 e de DA-3.1c.33: o arquivo nasce 0600, nunca sobrescreve, não deixa resto quando a escrita falha no meio
// das partes, devolve código próprio para falta de espaço, nomeia o arquivo sem dado pessoal, recebe cada parte na hora
// e não segue link simbólico na leitura. Escrita falsa entra pela costura de ArquivoCopiaNovo.

#include <QBuffer>
#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>
#include <QtTest>

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <linux/capability.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

#include <nl/base/erro.h>
#include <nl/mid/persistencia/arquivo_copia.h>
#include <nl/foundation/sql/copia_formato.h>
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

// Tira CAP_DAC_OVERRIDE e CAP_DAC_READ_SEARCH do conjunto efetivo enquanto vive, e devolve o efetivo de antes ao sair
// (QCOMPARE retorna cedo, e o destrutor roda do mesmo jeito). Root lê arquivo de modo 000 só por essas capacidades;
// sem elas, o processo tem o acesso de qualquer usuário. A decisão vem da capacidade lida, não de geteuid().
// Syscall direta (capget e capset), sem libcap (NF-05).
class GuardaCapacidadesDeLeitura
{
public:
    GuardaCapacidadesDeLeitura()
    {
        __user_cap_header_struct cabecalho{_LINUX_CAPABILITY_VERSION_3, 0};
        if (::syscall(SYS_capget, &cabecalho, original_) != 0) {
            const int erroCapget = errno;
            erro_ = QStringLiteral("capget falhou com errno %1, a montagem não consegue isolar a leitura").arg(erroCapget);
            return;
        }
        const std::uint32_t mascara = (1U << CAP_DAC_OVERRIDE) | (1U << CAP_DAC_READ_SEARCH);
        if ((original_[0].effective & mascara) == 0) {
            aplicado_ = true;
            return;
        }
        __user_cap_data_struct ajustado[2] = {original_[0], original_[1]};
        ajustado[0].effective &= ~mascara;
        if (!gravaEfetivo(ajustado)) {
            const int erroCapset = errno;
            erro_ = QStringLiteral("capset falhou com errno %1, a montagem não consegue isolar a leitura").arg(erroCapset);
            return;
        }
        trocou_ = true;
        aplicado_ = true;
    }

    ~GuardaCapacidadesDeLeitura()
    {
        if (trocou_ && !gravaEfetivo(original_)) {
            qWarning("capset não devolveu o conjunto efetivo ao fim do teste (errno %d)", errno);
        }
    }

    GuardaCapacidadesDeLeitura(const GuardaCapacidadesDeLeitura&) = delete;
    GuardaCapacidadesDeLeitura& operator=(const GuardaCapacidadesDeLeitura&) = delete;

    bool aplicado() const { return aplicado_; }
    QString erro() const { return erro_; }

private:
    static bool gravaEfetivo(const __user_cap_data_struct* dados)
    {
        __user_cap_header_struct cabecalho{_LINUX_CAPABILITY_VERSION_3, 0};
        return ::syscall(SYS_capset, &cabecalho, dados) == 0;
    }

    __user_cap_data_struct original_[2]{};
    bool aplicado_ = false;
    bool trocou_ = false;
    QString erro_;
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

// Texto de um resultado de nome: o nome devolvido no sucesso, ou o código do erro.
QString textoOuCodigo(const std::expected<QByteArray, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QString::fromLatin1(*resultado) : QString::fromStdString(resultado.error().codigo());
}

// "<ok>" no sucesso, ou o código do erro.
QString okOuCodigo(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QStringLiteral("<ok>") : QString::fromStdString(resultado.error().codigo());
}

// Os nomes da lista juntados por "|" no sucesso, ou o código do erro.
QString listaOuCodigo(const std::expected<std::vector<QByteArray>, nl::base::Erro>& resultado)
{
    if (!resultado) {
        return QString::fromStdString(resultado.error().codigo());
    }
    QStringList nomes;
    for (const QByteArray& nome : *resultado) {
        nomes.append(QString::fromLatin1(nome));
    }
    return nomes.join(QLatin1Char('|'));
}

// Entradas da pasta, com arquivos, subpastas, links e FIFOs, sem . e .., em ordem.
QStringList entradasDaPasta(const QString& pasta)
{
    QStringList nomes = QDir(pasta).entryList(QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot);
    nomes.sort();
    return nomes;
}

QByteArray lerArquivo(const QString& caminho)
{
    QFile arquivo(caminho);
    if (!arquivo.open(QIODevice::ReadOnly)) {
        return QByteArray("<ilegivel>");
    }
    return arquivo.readAll();
}

bool gravaArquivo(const QString& caminho, const QByteArray& dados)
{
    QFile arquivo(caminho);
    return arquivo.open(QIODevice::WriteOnly) && arquivo.write(dados) == dados.size();
}

// Link simbólico `ligacao` apontando para `alvo`, pelo caminho que o sistema usa.
bool criaLink(const QString& alvo, const QString& ligacao)
{
    const QByteArray alvoBruto = QFile::encodeName(alvo);
    const QByteArray ligacaoBruta = QFile::encodeName(ligacao);
    return ::symlink(alvoBruto.constData(), ligacaoBruta.constData()) == 0;
}

// Cópia de uma seção, uma coluna e uma linha, gravada pelo escritor da Foundation (o formato do rodapé, DA-3.1c.26).
QByteArray copiaGravada()
{
    namespace sql = nl::foundation::sql;
    sql::CabecalhoCopia cabecalho;
    cabecalho.instanteUtcSegundos = 1798761600;
    cabecalho.versaoApp = QByteArray("1.0.0");
    cabecalho.familiaServidor = QByteArray("MySQL");
    cabecalho.versaoServidor = QByteArray("8.4.7");
    cabecalho.migracoes = {sql::MigracaoCopia{1, QByteArray(32, 'A')}};
    const std::vector<sql::ColunaCopia> colunas = {sql::ColunaCopia{QByteArray("id"), sql::TipoColunaCopia::Inteiro}};
    const sql::Linha linha{sql::Valor(qint64(7))};
    QByteArray bytes;
    QBuffer destino(&bytes);
    if (!destino.open(QIODevice::WriteOnly)) {
        return {};
    }
    sql::EscritorCopia escritor(destino);
    if (!escritor.iniciar(cabecalho, 1)) {
        return {};
    }
    if (!escritor.abrirSecao(QByteArray("tabela_minima"), colunas, 1)) {
        return {};
    }
    if (!escritor.escreverLinha(linha) || !escritor.fecharSecao() || !escritor.terminar()) {
        return {};
    }
    return bytes;
}

// "ok" ou o código do erro, para a linha de integridade (ordem 3.8, S-1).
QString textoDaConferencia(const std::expected<void, nl::base::Erro>& resultado)
{
    return resultado.has_value() ? QStringLiteral("ok") : QString::fromStdString(resultado.error().codigo());
}

// Nome com R, no formato de renomearCopiaComR (o carimbo é fixo: o slot não depende dele).
QByteArray nomeComRFixo(const QByteArray& nome)
{
    QString comR = QString::fromLatin1(nome).chopped(QStringLiteral(".nlcopia").size());
    comR += QStringLiteral("-R20261201T000000Z.nlcopia");
    return comR.toLatin1();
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
    void listagemTrazOsNomesDaPasta();
    void renomeacaoComRNuncaSobrescreve();
    void renomeacaoComRNuncaSobrescreve_data();
    void conferenciaDaCopiaNaoMudaNada();
    void conferenciaDaCopiaNaoMudaNada_data();
    void remocaoNaoSegueLinkSimbolico();
    void remocaoSoDeArquivoRegularDoDono();
    void integridadeDaCopiaListadaPeloRodape_data();
    void integridadeDaCopiaListadaPeloRodape();
    void remocaoSoDeArquivoRegularDoDono_data();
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

void TstArquivoCopia::listagemTrazOsNomesDaPasta()
{
    // A listagem traz as cópias, o link e a subpasta em ordem de bytes, sem . nem .. (descritor próprio, S7).
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto primeira = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto segunda = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0xABCDEF0000000001ULL);
    QVERIFY2(gravaTudo(*pasta, primeira, QByteArray("primeira")).has_value(), "a primeira cópia tem de ser gravada");
    QVERIFY2(gravaTudo(*pasta, segunda, QByteArray("segunda")).has_value(), "a segunda cópia tem de ser gravada");
    QVERIFY(QDir(pastaPath).mkdir(QStringLiteral("sub")));
    QVERIFY(criaLink(pastaPath + QStringLiteral("/") + primeira.texto(), pastaPath + QStringLiteral("/lnk")));

    QCOMPARE(listaOuCodigo(mid::listarCopias(*pasta)),
             QStringLiteral("copia-20261128T183900Z-0001020304050607.nlcopia|"
                            "copia-20261128T183900Z-abcdef0000000001.nlcopia|lnk|sub"));
}

void TstArquivoCopia::renomeacaoComRNuncaSobrescreve_data()
{
    QTest::addColumn<QString>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("renomeia_com_r") << QStringLiteral("renomeia_com_r")
                                    << QStringLiteral("copia-20261128T183900Z-0001020304050607-R20261201T000000Z.nlcopia");
    QTest::newRow("destino_existe") << QStringLiteral("destino_existe") << QStringLiteral("copia.destino_existe");
    QTest::newRow("ja_tem_r") << QStringLiteral("ja_tem_r") << QStringLiteral("copia.nome_fora_do_padrao");
    QTest::newRow("link_simbolico") << QStringLiteral("link_simbolico") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("diretorio") << QStringLiteral("diretorio") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("fifo") << QStringLiteral("fifo") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("hardlink_nao_renomeia") << QStringLiteral("hardlink_nao_renomeia")
                                           << QStringLiteral("copia.arquivo_inseguro");
}

void TstArquivoCopia::renomeacaoComRNuncaSobrescreve()
{
    // Renomeia a cópia para o nome com R do instante de saída, sem sobrescrever e sem seguir link.
    QFETCH(QString, caso);
    QFETCH(QString, esperado);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto copia = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto ligacao = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x2222222222222222ULL);
    const QByteArray conteudo("copia de teste");
    const QString comR = QStringLiteral("copia-20261128T183900Z-0001020304050607-R20261201T000000Z.nlcopia");
    const auto saida = instanteUtc(2026, 12, 1, 0, 0, 0);
    QByteArray nomeChamado = copia.texto().toLatin1();

    if (caso == QStringLiteral("renomeia_com_r")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
    } else if (caso == QStringLiteral("destino_existe")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(gravaArquivo(pastaPath + QStringLiteral("/") + comR, QByteArray("outro")));
    } else if (caso == QStringLiteral("ja_tem_r")) {
        QVERIFY(gravaArquivo(pastaPath + QStringLiteral("/") + comR, QByteArray("copia com R")));
        nomeChamado = comR.toLatin1();
    } else if (caso == QStringLiteral("link_simbolico")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(criaLink(pastaPath + QStringLiteral("/") + copia.texto(), pastaPath + QStringLiteral("/") + ligacao.texto()));
        nomeChamado = ligacao.texto().toLatin1();
    } else if (caso == QStringLiteral("diretorio")) {
        QVERIFY(QDir(pastaPath).mkdir(copia.texto()));
    } else if (caso == QStringLiteral("fifo")) {
        QVERIFY(::mkfifo(QFile::encodeName(pastaPath + QStringLiteral("/") + copia.texto()).constData(), 0600) == 0);
    } else if (caso == QStringLiteral("hardlink_nao_renomeia")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(::link(QFile::encodeName(pastaPath + QStringLiteral("/") + copia.texto()).constData(),
                       QFile::encodeName(pastaPath + QStringLiteral("/") + ligacao.texto()).constData()) == 0);
    }

    const QStringList antes = entradasDaPasta(pastaPath);
    const auto resultado = mid::renomearCopiaComR(*pasta, nomeChamado, saida);
    QCOMPARE(textoOuCodigo(resultado), esperado);

    if (caso == QStringLiteral("renomeia_com_r")) {
        QVERIFY2(!QFile::exists(pastaPath + QStringLiteral("/") + copia.texto()), "o nome antigo não pode continuar na pasta");
        QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + comR), conteudo);
        QCOMPARE(modoDe(pastaPath + QStringLiteral("/") + comR), 0600);
    } else if (caso == QStringLiteral("destino_existe")) {
        QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + copia.texto()), conteudo);
        QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + comR), QByteArray("outro"));
    } else if (caso == QStringLiteral("link_simbolico")) {
        QVERIFY2(QFileInfo(pastaPath + QStringLiteral("/") + ligacao.texto()).isSymLink(), "o link tem de continuar");
        QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + copia.texto()), conteudo);
    } else {
        QCOMPARE(entradasDaPasta(pastaPath), antes);
        if (caso == QStringLiteral("hardlink_nao_renomeia")) {
            QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + copia.texto()), conteudo);
        }
    }
}

void TstArquivoCopia::conferenciaDaCopiaNaoMudaNada_data()
{
    QTest::addColumn<QString>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("regular_do_dono") << QStringLiteral("regular_do_dono") << QStringLiteral("<ok>");
    QTest::newRow("link_simbolico") << QStringLiteral("link_simbolico") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("ausente") << QStringLiteral("ausente") << QStringLiteral("copia.ausente");
    QTest::newRow("diretorio") << QStringLiteral("diretorio") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("hardlink") << QStringLiteral("hardlink") << QStringLiteral("copia.arquivo_inseguro");
}

void TstArquivoCopia::conferenciaDaCopiaNaoMudaNada()
{
    // A conferência (pré-voo da abertura, S5) só lê: a pasta fica com os mesmos nomes e o arquivo com o mesmo conteúdo.
    QFETCH(QString, caso);
    QFETCH(QString, esperado);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto copia = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto ligacao = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x2222222222222222ULL);
    const QByteArray conteudo("copia conferida");
    QByteArray nomeChamado = copia.texto().toLatin1();

    if (caso == QStringLiteral("regular_do_dono")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
    } else if (caso == QStringLiteral("link_simbolico")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(criaLink(pastaPath + QStringLiteral("/") + copia.texto(), pastaPath + QStringLiteral("/") + ligacao.texto()));
        nomeChamado = ligacao.texto().toLatin1();
    } else if (caso == QStringLiteral("diretorio")) {
        QVERIFY(QDir(pastaPath).mkdir(copia.texto()));
    } else if (caso == QStringLiteral("hardlink")) {
        QVERIFY2(gravaTudo(*pasta, copia, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(::link(QFile::encodeName(pastaPath + QStringLiteral("/") + copia.texto()).constData(),
                       QFile::encodeName(pastaPath + QStringLiteral("/") + ligacao.texto()).constData()) == 0);
    }

    const QStringList antes = entradasDaPasta(pastaPath);
    const auto resultado = mid::conferirCopia(*pasta, nomeChamado);
    QCOMPARE(okOuCodigo(resultado), esperado);

    QCOMPARE(entradasDaPasta(pastaPath), antes);
    if (caso == QStringLiteral("regular_do_dono") || caso == QStringLiteral("link_simbolico")) {
        QCOMPARE(lerArquivo(pastaPath + QStringLiteral("/") + copia.texto()), conteudo);
    }
}

void TstArquivoCopia::remocaoNaoSegueLinkSimbolico()
{
    // Um link com nome do padrão aponta para um arquivo fora da pasta: removerCopia recusa, e nem o link nem o alvo saem.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString alvo = tmp.path() + QStringLiteral("/alvo.txt");
    QVERIFY(gravaArquivo(alvo, QByteArray("conteudo do alvo")));
    const auto ligacao = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x6666666666666666ULL);
    const QString caminhoDoLink = caminhoDaPasta(tmp) + QStringLiteral("/") + ligacao.texto();
    QVERIFY(criaLink(alvo, caminhoDoLink));

    const auto resultado = mid::removerCopia(*pasta, ligacao.texto().toLatin1());
    QCOMPARE(okOuCodigo(resultado), QStringLiteral("copia.arquivo_inseguro"));
    QVERIFY2(QFileInfo(caminhoDoLink).isSymLink(), "o link tem de continuar na pasta");
    QCOMPARE(lerArquivo(alvo), QByteArray("conteudo do alvo"));
}

void TstArquivoCopia::remocaoSoDeArquivoRegularDoDono_data()
{
    QTest::addColumn<QString>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("regular_do_dono") << QStringLiteral("regular_do_dono") << QStringLiteral("<ok>");
    QTest::newRow("diretorio") << QStringLiteral("diretorio") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("fifo") << QStringLiteral("fifo") << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("fora_do_padrao") << QStringLiteral("fora_do_padrao") << QStringLiteral("copia.nome_fora_do_padrao");
    QTest::newRow("ausente") << QStringLiteral("ausente") << QStringLiteral("copia.ausente");
    QTest::newRow("hardlink_nao_remove") << QStringLiteral("hardlink_nao_remove")
                                         << QStringLiteral("copia.arquivo_inseguro");
    QTest::newRow("sem_permissao_de_leitura") << QStringLiteral("sem_permissao_de_leitura") << QStringLiteral("<ok>");
}

void TstArquivoCopia::remocaoSoDeArquivoRegularDoDono()
{
    // Só o arquivo regular do dono com um vínculo sai; diretório, FIFO, nome fora do padrão e ausente ficam como estão.
    QFETCH(QString, caso);
    QFETCH(QString, esperado);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    const QString pastaPath = caminhoDaPasta(tmp);
    const QByteArray conteudo("copia a remover");
    const auto regular = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const QString caminhoRegular = pastaPath + QStringLiteral("/") + regular.texto();
    const auto outro = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x3333333333333333ULL);
    QByteArray nomeChamado = regular.texto().toLatin1();
    // Só o caso sem_permissao_de_leitura usa o guarda: tirado depois do chmod e devolvido ao fim do slot.
    std::optional<GuardaCapacidadesDeLeitura> guarda;

    if (caso == QStringLiteral("regular_do_dono")) {
        QVERIFY2(gravaTudo(*pasta, regular, conteudo).has_value(), "a cópia tem de ser gravada");
    } else if (caso == QStringLiteral("diretorio")) {
        QVERIFY(QDir(pastaPath).mkdir(outro.texto()));
        nomeChamado = outro.texto().toLatin1();
    } else if (caso == QStringLiteral("fifo")) {
        const QByteArray caminhoFifo = QFile::encodeName(pastaPath + QStringLiteral("/") + outro.texto());
        QVERIFY(::mkfifo(caminhoFifo.constData(), 0600) == 0);
        nomeChamado = outro.texto().toLatin1();
    } else if (caso == QStringLiteral("fora_do_padrao")) {
        QVERIFY(gravaArquivo(pastaPath + QStringLiteral("/notas.txt"), QByteArray("notas")));
        nomeChamado = QByteArrayLiteral("notas.txt");
    } else if (caso == QStringLiteral("ausente")) {
        nomeChamado = outro.texto().toLatin1();
    } else if (caso == QStringLiteral("hardlink_nao_remove")) {
        QVERIFY2(gravaTudo(*pasta, regular, conteudo).has_value(), "a cópia tem de ser gravada");
        const QString segundoVinculo = pastaPath + QStringLiteral("/") + outro.texto();
        QVERIFY(::link(QFile::encodeName(caminhoRegular).constData(), QFile::encodeName(segundoVinculo).constData()) == 0);
    } else if (caso == QStringLiteral("sem_permissao_de_leitura")) {
        QVERIFY2(gravaTudo(*pasta, regular, conteudo).has_value(), "a cópia tem de ser gravada");
        QVERIFY(::chmod(QFile::encodeName(caminhoRegular).constData(), 0) == 0);
        guarda.emplace();
        QVERIFY2(guarda->aplicado(), qPrintable(guarda->erro()));
        const int descritor = ::open(QFile::encodeName(caminhoRegular).constData(), O_RDONLY | O_CLOEXEC);
        const int erroDoOpen = errno;
        if (descritor >= 0) {
            ::close(descritor);
        }
        QVERIFY2(descritor < 0 && erroDoOpen == EACCES,
                 qPrintable(QStringLiteral("a montagem exige EACCES no open O_RDONLY, veio descritor %1 e errno %2")
                                .arg(descritor)
                                .arg(erroDoOpen)));
    }

    const QStringList antes = entradasDaPasta(pastaPath);
    const auto resultado = mid::removerCopia(*pasta, nomeChamado);
    QCOMPARE(okOuCodigo(resultado), esperado);

    if (caso == QStringLiteral("regular_do_dono") || caso == QStringLiteral("sem_permissao_de_leitura")) {
        QVERIFY2(!QFile::exists(caminhoRegular), "a cópia regular do dono tem de sair da pasta");
    } else {
        QCOMPARE(entradasDaPasta(pastaPath), antes);
    }
    if (caso == QStringLiteral("hardlink_nao_remove")) {
        QCOMPARE(lerArquivo(caminhoRegular), conteudo);
    }
}

void TstArquivoCopia::integridadeDaCopiaListadaPeloRodape_data()
{
    QTest::addColumn<QString>("caso");
    QTest::addColumn<QString>("esperado");
    QTest::newRow("truncada") << QStringLiteral("truncada") << QStringLiteral("integra=ok alterada=copia.arquivo_corrompido");
    QTest::newRow("byte_trocado") << QStringLiteral("byte_trocado") << QStringLiteral("integra=ok alterada=copia.arquivo_corrompido");
    QTest::newRow("com_r_truncada") << QStringLiteral("com_r_truncada") << QStringLiteral("integra=ok alterada=copia.arquivo_corrompido");
}

void TstArquivoCopia::integridadeDaCopiaListadaPeloRodape()
{
    // Conferência pelo rodapé (ordem 3.8, S-1): a cópia íntegra passa; a truncada ou com um byte trocado é recusada.
    QFETCH(QString, caso);
    QFETCH(QString, esperado);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const auto pasta = mid::abrirPastaCopias(caminhoDaPasta(tmp));
    QVERIFY2(pasta.has_value(), qPrintable(codigoDe(pasta)));

    // Montagem: a cópia íntegra passa mesmo na conferência do formato, senão o teste não prova nada.
    const QByteArray bytes = copiaGravada();
    QVERIFY2(!bytes.isEmpty(), "a cópia de teste tem de ser gravada pelo escritor da Foundation");
    QByteArray paraLeitura = bytes;
    QBuffer leitor(&paraLeitura);
    QVERIFY(leitor.open(QIODevice::ReadOnly));
    QVERIFY2(nl::foundation::sql::conferirArquivoCopia(leitor).has_value(), "a cópia íntegra tem de passar no rodapé");

    const QString pastaPath = caminhoDaPasta(tmp);
    const auto integra = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x0001020304050607ULL);
    const auto estragada = mid::nomeDaCopia(instanteUtc(2026, 11, 28, 18, 39, 0), 0x3333333333333333ULL);
    QByteArray nomeIntegra = integra.texto().toLatin1();
    QByteArray nomeEstragada = estragada.texto().toLatin1();
    QByteArray alterada = bytes;
    if (caso == QStringLiteral("truncada")) {
        alterada.chop(1);
    } else if (caso == QStringLiteral("byte_trocado")) {
        const qsizetype meio = alterada.size() / 2;
        alterada[meio] = static_cast<char>(alterada[meio] ^ 0x01);
    } else if (caso == QStringLiteral("com_r_truncada")) {
        nomeIntegra = nomeComRFixo(nomeIntegra);
        nomeEstragada = nomeComRFixo(nomeEstragada);
        alterada.chop(1);
    }

    // Pré-condição da fixture: a cópia alterada tem de ser recusada pelo leitor real do rodapé, antes de qualquer conferência.
    QByteArray paraLeituraAlterada = alterada;
    QBuffer leitorAlterada(&paraLeituraAlterada);
    QVERIFY(leitorAlterada.open(QIODevice::ReadOnly));
    QVERIFY2(!nl::foundation::sql::conferirArquivoCopia(leitorAlterada).has_value(),
             "a cópia alterada tem de ser recusada pelo rodapé (pré-condição da fixture)");

    QVERIFY2(gravaArquivo(pastaPath + QStringLiteral("/") + QString::fromLatin1(nomeIntegra), bytes),
             "a cópia íntegra tem de ser gravada");
    QVERIFY2(gravaArquivo(pastaPath + QStringLiteral("/") + QString::fromLatin1(nomeEstragada), alterada),
             "a cópia alterada tem de ser gravada");
    const auto conferidaIntegra = mid::conferirIntegridadeDaCopia(*pasta, nomeIntegra);
    const auto conferidaAlterada = mid::conferirIntegridadeDaCopia(*pasta, nomeEstragada);
    const QString texto = QStringLiteral("integra=%1 alterada=%2")
                              .arg(textoDaConferencia(conferidaIntegra))
                              .arg(textoDaConferencia(conferidaAlterada));
    QCOMPARE(texto, esperado);
}

QTEST_APPLESS_MAIN(TstArquivoCopia)
#include "tst_arquivo_copia.moc"
