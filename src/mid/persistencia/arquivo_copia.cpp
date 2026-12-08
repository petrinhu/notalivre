// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Arquivo de cópia por partes (NL-3.1c, DA-3.1c.7 e DA-3.1c.33). A escrita sai por um QIODevice sem buffer: cada parte
// vai ao descritor pela costura EscritaDescritor no instante em que é escrita. O caminho principal é O_TMPFILE: o arquivo
// nasce sem nome, 0600, e ganha o nome por linkat, que falha se o nome existe. Sem suporte a O_TMPFILE, o caminho
// alternativo cria um nome temporário com O_EXCL e publica por renameat2 com RENAME_NOREPLACE. A leitura abre a cópia
// com O_NOFOLLOW e confere que é arquivo regular do próprio usuário. O fsync do arquivo e o da pasta não são observáveis
// em teste de unidade; ficam para a revisão do diff.

#include "nl/mid/persistencia/arquivo_copia.h"

#include <QDateTime>
#include <QFile>
#include <QIODevice>
#include <QRandomGenerator>
#include <QString>
#include <QTimeZone>

#include <cerrno>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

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

nl::base::Erro erroDeAberturaDaCopia(int codigoDoSistema)
{
    if (codigoDoSistema == ENOENT) {
        return nl::base::Erro("copia.ausente", std::nullopt, "a cópia não está mais na pasta");
    }
    if (codigoDoSistema == ELOOP) {
        return erroDeCopiaInseguro();
    }
    return nl::base::Erro("copia.leitura", std::nullopt, "não foi possível abrir a cópia para leitura");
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

// Confere que o descritor é arquivo regular do dono do processo (fstat, depois do O_NOFOLLOW da abertura).
std::expected<void, nl::base::Erro> conferirRegularDoDono(int descritor)
{
    struct stat estado{};
    if (::fstat(descritor, &estado) != 0 || !S_ISREG(estado.st_mode) || estado.st_uid != ::geteuid()) {
        return std::unexpected(erroDeCopiaInseguro());
    }
    return {};
}

} // namespace

NomeDaCopia nomeDaCopia(std::chrono::system_clock::time_point agora, std::uint64_t aleatorio)
{
    const auto segundos = std::chrono::duration_cast<std::chrono::seconds>(agora.time_since_epoch()).count();
    const QDateTime instante = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(segundos), QTimeZone::utc());
    const QString marca = instante.toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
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
        if (::renameat2(e.descritorDaPasta_, e.temporario_.c_str(), e.descritorDaPasta_, destino.c_str(),
                        renomeiaSemSobrescrever) != 0) {
            return std::unexpected(erroDeGravacao(errno));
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
        return std::unexpected(nl::base::Erro("copia.leitura", std::nullopt, "não foi possível abrir a cópia para leitura"));
    }
    return std::unique_ptr<ArquivoCopiaLeitura>(new ArquivoCopiaLeitura(std::move(estado)));
}

ArquivoCopiaLeitura::ArquivoCopiaLeitura(std::unique_ptr<Estado> estado) noexcept : estado_(std::move(estado)) {}

ArquivoCopiaLeitura::~ArquivoCopiaLeitura() = default;

QIODevice& ArquivoCopiaLeitura::dispositivo() noexcept
{
    return estado_->arquivo;
}

// Esboços do R7a (ordem do passo 7, seção 2.4 e emenda E11): ainda não implementados. Só existem para o teste compilar
// e ficar vermelho pela primeira asserção.
std::expected<std::vector<QByteArray>, nl::base::Erro> listarCopias(const PastaCopias&)
{
    return std::vector<QByteArray>{};
}

std::expected<QByteArray, nl::base::Erro> renomearCopiaComR(const PastaCopias&, const QByteArray&,
                                                           std::chrono::system_clock::time_point)
{
    return std::unexpected(nl::base::Erro("copia.nao_implementado", std::nullopt, "operação ainda não implementada"));
}

std::expected<void, nl::base::Erro> conferirCopia(const PastaCopias&, const QByteArray&)
{
    return std::unexpected(nl::base::Erro("copia.nao_implementado", std::nullopt, "operação ainda não implementada"));
}

std::expected<void, nl::base::Erro> removerCopia(const PastaCopias&, const QByteArray&)
{
    return std::unexpected(nl::base::Erro("copia.nao_implementado", std::nullopt, "operação ainda não implementada"));
}

} // namespace nl::mid::persistencia
