// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Arquivo de cópia por partes (NL-3.1c, DA-3.1c.7 e DA-3.1c.33). A escrita sai por um QIODevice sem buffer: cada parte
// vai ao descritor pela costura EscritaDescritor no instante em que é escrita. O caminho principal é O_TMPFILE: o arquivo
// nasce sem nome, 0600, e ganha o nome por linkat, que falha se o nome existe. Sem suporte a O_TMPFILE, o caminho
// alternativo cria um nome temporário com O_EXCL e publica por renameat2 com RENAME_NOREPLACE. A leitura abre a cópia
// com O_NOFOLLOW e confere que é arquivo regular do próprio usuário. O fsync do arquivo e o da pasta não são observáveis
// em teste de unidade; ficam para a revisão do diff.

#include "nl/foundation/sql/copia_formato.h"
#include "nl/mid/persistencia/arquivo_copia.h"
#include "retencao.h"

#include <QDateTime>
#include <QFile>
#include <QIODevice>
#include <QRandomGenerator>
#include <QString>
#include <QTimeZone>

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace nl::mid::persistencia {

namespace {

constexpr mode_t modoArquivoPrivado = 0600;
// RENAME_NOREPLACE de linux/fs.h: valor 1 da ABI do kernel, fixo. Recusa o destino que já existe (renameat2(2)).
constexpr unsigned renomeiaSemSobrescrever = 1U;

// Texto AAAAMMDDTHHMMSSZ do instante UTC: o do nome da cópia e o do R. Gêmea de agoraLocal (retencao_abertura.cpp), que
// converte o relógio local em segundos UTC; não unificar agora, porque estão em camadas de arquivo diferentes (ordem 3.11, T2;
// a unificação vai à onda de atomização).
QByteArray textoDoInstanteUtc(std::chrono::system_clock::time_point instante)
{
    const auto segundos = std::chrono::duration_cast<std::chrono::seconds>(instante.time_since_epoch()).count();
    const QDateTime momento = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(segundos), QTimeZone::utc());
    return momento.toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'")).toLatin1();
}

constexpr QByteArrayView kSufixoDaCopia{".nlcopia"};
constexpr QByteArrayView kSeparadorDeR{"-R"};

nl::base::Erro erroDeGravacao(int codigoDoSistema)
{
    if (codigoDoSistema == ENOSPC || codigoDoSistema == EDQUOT) {
        return nl::base::Erro("copia.sem_espaco", std::nullopt, "não há espaço no disco para gravar a cópia");
    }
    return nl::base::Erro("copia.gravacao", std::nullopt, "não foi possível gravar a cópia na pasta privada");
}

// Códigos da abertura de leitura (DA-3.1c.35): ausente (ENOENT), inseguro (ELOOP do O_NOFOLLOW, não regular, outro dono)
// e leitura (qualquer outra falha de abertura, o par de copia.gravacao). Nenhum mostra caminho.
nl::base::Erro erroDeCopiaInseguro()
{
    return nl::base::Erro("copia.arquivo_inseguro", std::nullopt,
                          "a cópia não é um arquivo regular próprio do usuário");
}

nl::base::Erro erroDeCopiaAusente()
{
    return nl::base::Erro("copia.ausente", std::nullopt, "a cópia não está mais na pasta");
}

// Falha de renameat2 ou de unlinkat sobre o nome da cópia: ENOENT é a cópia que saiu da pasta depois da conferência.
nl::base::Erro erroDeMudancaDoNome(int codigoDoSistema)
{
    if (codigoDoSistema == ENOENT) {
        return erroDeCopiaAusente();
    }
    return erroDeGravacao(codigoDoSistema);
}

// Falha ao abrir a cópia para leitura, que não seja ausente nem insegura (ordem 3.12, T1). Átomo único: os três sítios da leitura.
nl::base::Erro erroDeLeituraDaCopia()
{
    return nl::base::Erro("copia.leitura", std::nullopt, "não foi possível abrir a cópia para leitura");
}

nl::base::Erro erroDeAberturaDaCopia(int codigoDoSistema)
{
    if (codigoDoSistema == ENOENT) {
        return erroDeCopiaAusente();
    }
    if (codigoDoSistema == ELOOP) {
        return erroDeCopiaInseguro();
    }
    return erroDeLeituraDaCopia();
}

ssize_t escreverComWrite(int descritor, const std::byte* dados, std::size_t tamanho)
{
    return ::write(descritor, dados, tamanho);
}

// Caminho principal: arquivo sem nome. O kernel recusa com EOPNOTSUPP quando o sistema não tem O_TMPFILE e com EISDIR
// quando o kernel é antigo demais para ele (open(2)).
int abrirTemporarioSemNome(int descritorDaPasta)
{
    return ::openat(descritorDaPasta, ".", O_TMPFILE | O_WRONLY | O_CLOEXEC, modoArquivoPrivado);
}

bool semSuporteAoTmpfile(int codigoDoSistema)
{
    return codigoDoSistema == EOPNOTSUPP || codigoDoSistema == EISDIR;
}

// Nome temporário do caminho alternativo: prefixo fixo e 64 bits do gerador global do Qt. A documentação do Qt diz que o
// global é semeado por securelySeeded(), que vem do system(), e é thread-safe; o system() não serve para geração em
// massa, mas aqui basta um nome por arquivo. O O_EXCL recusa o que já existe; nenhum arquivo alheio é aberto nem
// sobrescrito.
std::string nomeTemporario()
{
    const QString aleatorio = QStringLiteral("%1").arg(
        static_cast<qulonglong>(QRandomGenerator::global()->generate64()), 16, 16, QLatin1Char('0'));
    return ".nl-copia-tmp-" + aleatorio.toStdString();
}

// Repete a escrita até o fim do bloco. EINTR repete; zero bytes aceitos ou qualquer outra falha recusa.
std::expected<void, nl::base::Erro> escreverTudo(int descritor, std::span<const std::byte> conteudo,
                                                 const EscritaDescritor& escrita)
{
    std::size_t gravados = 0;
    while (gravados < conteudo.size()) {
        const ssize_t aceitos = escrita(descritor, conteudo.data() + gravados, conteudo.size() - gravados);
        if (aceitos < 0) {
            if (errno == EINTR) {
                continue;
            }
            return std::unexpected(erroDeGravacao(errno));
        }
        if (aceitos == 0) {
            return std::unexpected(erroDeGravacao(0));
        }
        gravados += static_cast<std::size_t>(aceitos);
    }
    return {};
}

// Dispositivo sem buffer sobre o descritor: cada writeData vai à costura na hora, então a parte escrita pelo chamador
// chega ao descritor antes da próxima. Dono do descritor: fecha na destruição. A falha fica guardada para publicar().
class DispositivoDescritor : public QIODevice
{
public:
    DispositivoDescritor(int descritor, EscritaDescritor escrita) : descritor_(descritor), escrita_(std::move(escrita))
    {
        open(QIODevice::WriteOnly | QIODevice::Unbuffered);
    }
    ~DispositivoDescritor() override
    {
        ::close(descritor_);
    }
    DispositivoDescritor(const DispositivoDescritor&) = delete;
    DispositivoDescritor& operator=(const DispositivoDescritor&) = delete;

    [[nodiscard]] int descritor() const noexcept { return descritor_; }
    [[nodiscard]] const std::optional<nl::base::Erro>& falha() const noexcept { return falha_; }

protected:
    qint64 readData(char*, qint64) override { return -1; }

    qint64 writeData(const char* dados, qint64 tamanho) override
    {
        const std::span<const std::byte> bytes(reinterpret_cast<const std::byte*>(dados),
                                               static_cast<std::size_t>(tamanho));
        auto escrito = escreverTudo(descritor_, bytes, escrita_);
        if (!escrito) {
            falha_ = escrito.error();
            return -1;
        }
        return tamanho;
    }

private:
    int descritor_;
    EscritaDescritor escrita_;
    std::optional<nl::base::Erro> falha_;
};

nl::base::Erro erroDeNomeForaDoPadrao()
{
    return nl::base::Erro("copia.nome_fora_do_padrao", std::nullopt,
                          "o nome não é de uma cópia do app; nada foi mudado");
}

nl::base::Erro erroDeLeituraDaPasta()
{
    return nl::base::Erro("copia.leitura", std::nullopt, "não foi possível ler a pasta das cópias");
}

// Identidade do inode conferido: st_dev e st_ino, para mesmaEntrada repetir a conferência logo antes da mudança.
struct IdentidadeDaEntrada {
    dev_t dispositivo = 0;
    ino_t inode = 0;
};

// Renomeação sem sobrescrita: o único renameat2 do arquivo (D19). Devolve 0 ou o errno da chamada, sem tradução.
int renomearSemSobrescrever(int descritorDaPasta, const std::string& de, const std::string& para)
{
    if (::renameat2(descritorDaPasta, de.c_str(), descritorDaPasta, para.c_str(), renomeiaSemSobrescrever) == 0) {
        return 0;
    }
    return errno;
}

// Regra de um vínculo (ordem 3.11, T2): arquivo regular do dono do processo, com um só vínculo, conferido pelo fstat do descritor
// aberto. É a regra da remoção e da integridade; a gêmea sem o vínculo é conferirRegularDoDono. Devolve o struct stat do fstat
// (ordem 3.12, T3), para quem precisa de st_dev e st_ino sem um segundo fstat.
std::expected<struct stat, nl::base::Erro> conferirRegularDoDonoComUmVinculo(int descritor)
{
    struct stat estado{};
    if (::fstat(descritor, &estado) != 0 || !S_ISREG(estado.st_mode) || estado.st_uid != ::geteuid() || estado.st_nlink != 1) {
        return std::unexpected(erroDeCopiaInseguro());
    }
    return estado;
}

// Abre o nome com O_PATH e O_NOFOLLOW, sem ler o arquivo: modo 000, FIFO e dispositivo não travam nem falham na conferência.
// O fstat no descritor O_PATH confere o tipo (um link aberto assim é S_IFLNK, que cai em não regular), o dono e um vínculo
// só (conferirRegularDoDonoComUmVinculo). Fecha o descritor em todo caminho. Devolve a identidade do inode.
std::expected<IdentidadeDaEntrada, nl::base::Erro> conferirEntradaRegularDoDono(int descritorDaPasta,
                                                                                const std::string& nome)
{
    const int descritor = ::openat(descritorDaPasta, nome.c_str(), O_PATH | O_NOFOLLOW | O_CLOEXEC);
    if (descritor < 0) {
        return std::unexpected(erroDeAberturaDaCopia(errno));
    }
    // Daqui até o close, o descritor O_PATH é nosso: toda saída o fecha.
    const auto estado = conferirRegularDoDonoComUmVinculo(descritor);
    ::close(descritor);
    if (!estado) {
        return std::unexpected(estado.error());
    }
    return IdentidadeDaEntrada{estado->st_dev, estado->st_ino};
}

// Repete a conferência do inode sem seguir link, logo antes da mudança do nome. ENOENT é a cópia que saiu da pasta; outro
// erro ou identidade diferente recusa como inseguro.
std::expected<void, nl::base::Erro> mesmaEntrada(int descritorDaPasta, const std::string& nome,
                                                 IdentidadeDaEntrada esperada)
{
    struct stat atual{};
    if (::fstatat(descritorDaPasta, nome.c_str(), &atual, AT_SYMLINK_NOFOLLOW) != 0) {
        if (errno == ENOENT) {
            return std::unexpected(erroDeCopiaAusente());
        }
        return std::unexpected(erroDeCopiaInseguro());
    }
    if (atual.st_dev != esperada.dispositivo || atual.st_ino != esperada.inode) {
        return std::unexpected(erroDeCopiaInseguro());
    }
    return {};
}

// Nome novo da cópia com R: o nome sem .nlcopia, mais -R e o instante de saída, mais .nlcopia. O nome sai conferido com
// lerNomeDaCopia (com R e saída presente) antes de qualquer troca; senão, nada é mudado. O chamador já validou que `nome`
// é do padrão e não tem R. Esta conferência é defesa: a função pública já lê `nome` sem R, e um time_point representável
// em ns do system_clock (1677 a 2262) dá ano de quatro dígitos. Só dispara se textoDoInstanteUtc devolver texto com ano
// fora de quatro dígitos, caso que a função pública não alcança.
std::expected<QByteArray, nl::base::Erro> nomeComR(const QByteArray& nome,
                                                   std::chrono::system_clock::time_point saida)
{
    QByteArray novo = nome.chopped(kSufixoDaCopia.size());
    novo += kSeparadorDeR;
    novo += textoDoInstanteUtc(saida);
    novo += kSufixoDaCopia;
    const std::optional<NomeDaCopiaLido> conferido = lerNomeDaCopia(novo);
    if (!conferido || !conferido->saidaDoAnterior) {
        return std::unexpected(erroDeNomeForaDoPadrao());
    }
    return novo;
}

// Ordem crescente de bytes sem sinal (o char do Qt é com sinal em algumas plataformas).
bool antesEmBytes(const QByteArray& a, const QByteArray& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return static_cast<unsigned char>(x) < static_cast<unsigned char>(y);
    });
}

// Fecha o DIR de fdopendir. Functor em vez de decltype(&closedir): o atributo __nonnull da função de C dispara
// -Wignored-attributes como argumento de template, e o build é com -Werror.
struct FechaDiretorio {
    void operator()(DIR* diretorio) const noexcept
    {
        static_cast<void>(::closedir(diretorio));
    }
};

// Confere que o descritor é arquivo regular do dono do processo (fstat, depois do O_NOFOLLOW da abertura). Gêmea de
// conferirRegularDoDonoComUmVinculo, sem a regra de um vínculo: é a da leitura da restauração (ArquivoCopiaLeitura::abrir).
// Não unificar agora: mudaria o contrato dessa leitura; a unificação vai à onda de atomização (ordem 3.11, T2).
std::expected<void, nl::base::Erro> conferirRegularDoDono(int descritor)
{
    struct stat estado{};
    if (::fstat(descritor, &estado) != 0 || !S_ISREG(estado.st_mode) || estado.st_uid != ::geteuid()) {
        return std::unexpected(erroDeCopiaInseguro());
    }
    return {};
}

// Reabre para leitura o inode já preso pelo O_PATH, pelo caminho /proc/self/fd (ordem 3.12, T2). Não fecha o descritor O_PATH:
// quem chama fecha. Falha de qualquer causa, inclusive ENOENT (falta de /proc, não cópia ausente, ordem 3.12, S2), vira
// copia.leitura.
std::expected<int, nl::base::Erro> reabrirParaLeitura(int descritorOPath)
{
    const std::string porProc = "/proc/self/fd/" + std::to_string(descritorOPath);
    const int descritor = ::open(porProc.c_str(), O_RDONLY | O_CLOEXEC);
    if (descritor < 0) {
        return std::unexpected(erroDeLeituraDaCopia());
    }
    return descritor;
}

} // namespace

NomeDaCopia nomeDaCopia(std::chrono::system_clock::time_point agora, std::uint64_t aleatorio)
{
    const QString marca = QString::fromLatin1(textoDoInstanteUtc(agora));
    const QString hexadecimal =
        QStringLiteral("%1").arg(static_cast<qulonglong>(aleatorio), 16, 16, QLatin1Char('0'));
    return NomeDaCopia(QStringLiteral("copia-%1-%2.nlcopia").arg(marca, hexadecimal));
}

// Estado do arquivo em construção. Na destruição sem publicação, remove o nome temporário só se ele ainda aponta para o
// inode que este processo criou (fstat no descritor, fstatat sem seguir link no nome). Sem nome temporário (O_TMPFILE),
// nada há para remover: o arquivo some quando o descritor fecha.
struct ArquivoCopiaNovo::Estado {
    Estado(int descritorDaPasta, NomeDaCopia nome, std::string temporario, int descritor, EscritaDescritor escrita)
        : descritorDaPasta_(descritorDaPasta),
          nome_(std::move(nome)),
          temporario_(std::move(temporario)),
          identificado_(::fstat(descritor, &propria_) == 0),
          dispositivo_(std::make_unique<DispositivoDescritor>(descritor, std::move(escrita)))
    {
    }

    ~Estado()
    {
        if (!publicado_ && !temporario_.empty() && !outroArquivoNoNome()) {
            ::unlinkat(descritorDaPasta_, temporario_.c_str(), 0);
        }
    }

    Estado(const Estado&) = delete;
    Estado& operator=(const Estado&) = delete;

    // Se o nome deixou de ser o inode criado (outro processo o trocou), não é nosso: não se remove.
    // Sem fstat no início, o nome ainda é o que o O_EXCL criou; só ele fica elegível.
    [[nodiscard]] bool outroArquivoNoNome() const noexcept
    {
        if (!identificado_) {
            return false;
        }
        struct stat atual{};
        if (::fstatat(descritorDaPasta_, temporario_.c_str(), &atual, AT_SYMLINK_NOFOLLOW) != 0) {
            return true;
        }
        return atual.st_dev != propria_.st_dev || atual.st_ino != propria_.st_ino;
    }

    int descritorDaPasta_;
    NomeDaCopia nome_;
    std::string temporario_;
    struct stat propria_{};
    bool identificado_;
    bool publicado_ = false;
    std::unique_ptr<DispositivoDescritor> dispositivo_;
};

std::expected<std::unique_ptr<ArquivoCopiaNovo>, nl::base::Erro>
ArquivoCopiaNovo::abrir(const PastaCopias& pasta, const NomeDaCopia& nome, EscritaDescritor escrita,
                        AberturaSemNome abrirSemNome)
{
    if (!escrita) {
        escrita = escreverComWrite;
    }
    if (!abrirSemNome) {
        abrirSemNome = abrirTemporarioSemNome;
    }
    const int criado = abrirSemNome(pasta.descritor());
    if (criado >= 0) {
        return std::unique_ptr<ArquivoCopiaNovo>(new ArquivoCopiaNovo(
            std::make_unique<Estado>(pasta.descritor(), nome, std::string(), criado, std::move(escrita))));
    }

    // Caminho alternativo: só para a falta de O_TMPFILE. Outro erro de abertura recusa sem criar nada.
    const int codigo = errno;
    if (!semSuporteAoTmpfile(codigo)) {
        return std::unexpected(erroDeGravacao(codigo));
    }
    const std::string temporario = nomeTemporario();
    const int nomeado = ::openat(pasta.descritor(), temporario.c_str(),
                                 O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, modoArquivoPrivado);
    if (nomeado < 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    return std::unique_ptr<ArquivoCopiaNovo>(new ArquivoCopiaNovo(
        std::make_unique<Estado>(pasta.descritor(), nome, temporario, nomeado, std::move(escrita))));
}

ArquivoCopiaNovo::ArquivoCopiaNovo(std::unique_ptr<Estado> estado) noexcept : estado_(std::move(estado)) {}

ArquivoCopiaNovo::~ArquivoCopiaNovo() = default;

QIODevice& ArquivoCopiaNovo::dispositivo() noexcept
{
    return *estado_->dispositivo_;
}

std::expected<void, nl::base::Erro> ArquivoCopiaNovo::publicar()
{
    Estado& e = *estado_;
    if (e.dispositivo_->falha()) {
        return std::unexpected(*e.dispositivo_->falha());
    }
    const int descritor = e.dispositivo_->descritor();
    if (::fsync(descritor) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }

    const std::string destino = e.nome_.texto().toStdString();
    if (e.temporario_.empty()) {
        // AT_SYMLINK_FOLLOW em /proc/self/fd/N dá o nome ao arquivo sem nome; linkat falha com EEXIST se o nome existe.
        const std::string origem = "/proc/self/fd/" + std::to_string(descritor);
        if (::linkat(AT_FDCWD, origem.c_str(), e.descritorDaPasta_, destino.c_str(), AT_SYMLINK_FOLLOW) != 0) {
            return std::unexpected(erroDeGravacao(errno));
        }
    } else {
        // renameat2(2): RENAME_NOREPLACE devolve EEXIST se o destino existe, e a cópia anterior fica intacta.
        if (const int codigo = renomearSemSobrescrever(e.descritorDaPasta_, e.temporario_, destino); codigo != 0) {
            return std::unexpected(erroDeGravacao(codigo));
        }
    }
    e.publicado_ = true;
    if (::fsync(e.descritorDaPasta_) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    return {};
}

struct ArquivoCopiaLeitura::Estado {
    explicit Estado(int descritor) noexcept : descritor_(descritor) {}
    ~Estado()
    {
        arquivo.close();
        ::close(descritor_);
    }
    Estado(const Estado&) = delete;
    Estado& operator=(const Estado&) = delete;

    int descritor_;
    QFile arquivo;
};

std::expected<std::unique_ptr<ArquivoCopiaLeitura>, nl::base::Erro>
ArquivoCopiaLeitura::abrir(const PastaCopias& pasta, const NomeDaCopia& nome)
{
    // O_NOFOLLOW recusa link simbólico no nome (ELOOP). O_NONBLOCK faz a abertura de uma FIFO voltar sem esperar outra
    // ponta (fifo(7)); a FIFO então cai na conferência de arquivo regular. A conferência de tipo e dono vem pelo descritor.
    const std::string caminho = nome.texto().toStdString();
    const int descritor = ::openat(pasta.descritor(), caminho.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (descritor < 0) {
        return std::unexpected(erroDeAberturaDaCopia(errno));
    }
    // A partir daqui o Estado é dono do descritor: qualquer saída de erro o fecha.
    auto estado = std::make_unique<Estado>(descritor);
    if (auto regular = conferirRegularDoDono(descritor); !regular) {
        return std::unexpected(regular.error());
    }
    if (!estado->arquivo.open(descritor, QIODevice::ReadOnly)) {
        return std::unexpected(erroDeLeituraDaCopia());
    }
    return std::unique_ptr<ArquivoCopiaLeitura>(new ArquivoCopiaLeitura(std::move(estado)));
}

ArquivoCopiaLeitura::ArquivoCopiaLeitura(std::unique_ptr<Estado> estado) noexcept : estado_(std::move(estado)) {}

ArquivoCopiaLeitura::~ArquivoCopiaLeitura() = default;

QIODevice& ArquivoCopiaLeitura::dispositivo() noexcept
{
    return estado_->arquivo;
}

std::expected<std::vector<QByteArray>, nl::base::Erro> listarCopias(const PastaCopias& pasta)
{
    // Descritor próprio por openat(".") (S7): abertura nova, com deslocamento próprio, sem dup nem lseek.
    const int descritor = ::openat(pasta.descritor(), ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (descritor < 0) {
        return std::unexpected(erroDeLeituraDaPasta());
    }
    // O unique_ptr fecha o DIR em toda saída, inclusive a de bad_alloc no emplace_back ou no sort.
    std::unique_ptr<DIR, FechaDiretorio> diretorio(::fdopendir(descritor));
    if (!diretorio) {
        ::close(descritor);
        return std::unexpected(erroDeLeituraDaPasta());
    }
    std::vector<QByteArray> nomes;
    for (;;) {
        errno = 0;
        const struct dirent* entrada = ::readdir(diretorio.get());
        if (entrada == nullptr) {
            if (errno != 0) {
                return std::unexpected(erroDeLeituraDaPasta());
            }
            break;
        }
        if (std::strcmp(entrada->d_name, ".") == 0 || std::strcmp(entrada->d_name, "..") == 0) {
            continue;
        }
        nomes.emplace_back(entrada->d_name);
    }
    std::ranges::sort(nomes, antesEmBytes);
    return nomes;
}

// Janela residual, declarada (decisão 12 da ordem do passo 7; ADR-0010 do passo 13): entre o último fstatat e a troca do
// nome, só um processo do próprio usuário, com acesso à pasta 0700 dele, pode trocar a entrada. Não é tratada aqui.
std::expected<QByteArray, nl::base::Erro> renomearCopiaComR(const PastaCopias& pasta, const QByteArray& nome,
                                                           std::chrono::system_clock::time_point saida)
{
    const std::optional<NomeDaCopiaLido> lido = lerNomeDaCopia(nome);
    if (!lido || lido->saidaDoAnterior) {
        return std::unexpected(erroDeNomeForaDoPadrao());
    }
    const std::string de = nome.toStdString();
    auto identidade = conferirEntradaRegularDoDono(pasta.descritor(), de);
    if (!identidade) {
        return std::unexpected(identidade.error());
    }
    auto novo = nomeComR(nome, saida);
    if (!novo) {
        return std::unexpected(novo.error());
    }
    // A conversão sai antes da última conferência: entre mesmaEntrada e o renameat2 não há mais nada a fazer.
    const std::string para = novo->toStdString();
    if (auto seguro = mesmaEntrada(pasta.descritor(), de, *identidade); !seguro) {
        return std::unexpected(seguro.error());
    }
    const int codigo = renomearSemSobrescrever(pasta.descritor(), de, para);
    if (codigo == EEXIST) {
        return std::unexpected(nl::base::Erro("copia.destino_existe", std::nullopt,
                                              "já existe uma cópia com esse nome; nada foi mudado"));
    }
    if (codigo != 0) {
        return std::unexpected(erroDeMudancaDoNome(codigo));
    }
    if (::fsync(pasta.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    return *novo;
}

std::expected<void, nl::base::Erro> conferirCopia(const PastaCopias& pasta, const QByteArray& nome)
{
    if (!lerNomeDaCopia(nome)) {
        return std::unexpected(erroDeNomeForaDoPadrao());
    }
    auto identidade = conferirEntradaRegularDoDono(pasta.descritor(), nome.toStdString());
    if (!identidade) {
        return std::unexpected(identidade.error());
    }
    return {};
}

// Janela residual, declarada (decisão 12 da ordem do passo 7; ADR-0010 do passo 13): entre o último fstatat e o unlinkat,
// só um processo do próprio usuário, com acesso à pasta 0700 dele, pode trocar a entrada. Não é tratada aqui.
std::expected<void, nl::base::Erro> removerCopia(const PastaCopias& pasta, const QByteArray& nome)
{
    if (!lerNomeDaCopia(nome)) {
        return std::unexpected(erroDeNomeForaDoPadrao());
    }
    const std::string alvo = nome.toStdString();
    auto identidade = conferirEntradaRegularDoDono(pasta.descritor(), alvo);
    if (!identidade) {
        return std::unexpected(identidade.error());
    }
    if (auto seguro = mesmaEntrada(pasta.descritor(), alvo, *identidade); !seguro) {
        return std::unexpected(seguro.error());
    }
    if (::unlinkat(pasta.descritor(), alvo.c_str(), 0) != 0) {
        return std::unexpected(erroDeMudancaDoNome(errno));
    }
    if (::fsync(pasta.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    return {};
}

// Conferência de integridade (ordem 3.8, S-1; ordem 3.11, S3): nome do padrão, abertura sem seguir link pelo descritor da pasta em
// O_PATH (não lê o conteúdo), arquivo regular do dono com um vínculo (conferirRegularDoDonoComUmVinculo) e, só então, leitura pelo
// /proc/self/fd do mesmo inode para o SHA-256 do corpo contra o rodapé. Só lê. Não compara com o SHA-256 da geração (passagem M12) e
// não repete as linhas das âncoras M3 e M4.
std::expected<void, nl::base::Erro> conferirIntegridadeDaCopia(const PastaCopias& pasta, const QByteArray& nome)
{
    if (!lerNomeDaCopia(nome)) {
        return std::unexpected(erroDeNomeForaDoPadrao());
    }
    const std::string alvo = nome.toStdString();
    const int caminho = ::openat(pasta.descritor(), alvo.c_str(), O_PATH | O_NOFOLLOW | O_CLOEXEC);
    if (caminho < 0) {
        return std::unexpected(erroDeAberturaDaCopia(errno));
    }
    // Daqui até o close, o descritor O_PATH é nosso: toda saída o fecha. O valor do fstat não é usado aqui.
    if (auto regular = conferirRegularDoDonoComUmVinculo(caminho); !regular) {
        ::close(caminho);
        return std::unexpected(regular.error());
    }
    // A reabertura é do mesmo inode, pelo /proc/self/fd (reabrirParaLeitura); o O_PATH fecha em toda saída a partir daqui.
    const auto reaberto = reabrirParaLeitura(caminho);
    ::close(caminho);
    if (!reaberto) {
        return std::unexpected(reaberto.error());
    }
    const int descritor = *reaberto;
    QFile arquivo;
    if (!arquivo.open(descritor, QIODevice::ReadOnly, QFileDevice::DontCloseHandle)) {
        ::close(descritor);
        return std::unexpected(erroDeLeituraDaCopia());
    }
    const auto conferido = nl::foundation::sql::conferirArquivoCopia(arquivo);
    arquivo.close();
    ::close(descritor);
    if (!conferido) {
        return std::unexpected(conferido.error());
    }
    return {};
}

} // namespace nl::mid::persistencia
