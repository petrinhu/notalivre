// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Arquivo de cópia nova (NL-3.1c, DA-3.1c.7). O caminho principal é O_TMPFILE: o arquivo nasce sem nome, 0600, e só
// ganha nome por linkat, que falha se o nome existe. Sem suporte a O_TMPFILE, o caminho alternativo cria um nome
// temporário com O_EXCL e publica por renameat2 com RENAME_NOREPLACE. O fsync do arquivo e o da pasta não são
// observáveis em teste de unidade; ficam para a revisão do diff.

#include "nl/mid/persistencia/arquivo_copia.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <QString>
#include <QTimeZone>

#include <cerrno>
#include <cstddef>
#include <expected>
#include <optional>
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

ssize_t escreverComWrite(int descritor, const std::byte* dados, std::size_t tamanho)
{
    return ::write(descritor, dados, tamanho);
}

// Fecha o descritor do arquivo sem nome (O_TMPFILE) em toda saída, inclusive a de erro, para o arquivo sumir.
class DescritorTemporario
{
public:
    explicit DescritorTemporario(int descritor) noexcept : descritor_(descritor) {}
    ~DescritorTemporario()
    {
        ::close(descritor_);
    }
    DescritorTemporario(const DescritorTemporario&) = delete;
    DescritorTemporario& operator=(const DescritorTemporario&) = delete;

    [[nodiscard]] int descritor() const noexcept { return descritor_; }

private:
    int descritor_;
};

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

// Nome temporário do caminho alternativo: prefixo fixo e 64 bits do gerador seguro do Qt. O nome é único por sorte,
// e o O_EXCL recusa o que já existe; nenhum arquivo alheio é aberto nem sobrescrito.
std::string nomeTemporario()
{
    const QString aleatorio = QStringLiteral("%1").arg(
        static_cast<qulonglong>(QRandomGenerator::system()->generate64()), 16, 16, QLatin1Char('0'));
    return ".nl-copia-tmp-" + aleatorio.toStdString();
}

// Dono do nome temporário criado com O_EXCL por este processo. Na destruição, remove o nome só se ele ainda aponta
// para o inode que este processo abriu (fstat no descritor, fstatat sem seguir link no nome). Publicado = o nome
// virou o final por renameat2; então nada é removido.
class TemporarioNomeado
{
public:
    TemporarioNomeado(int descritorDaPasta, std::string nome, int descritor) noexcept
        : descritorDaPasta_(descritorDaPasta),
          nome_(std::move(nome)),
          descritor_(descritor),
          identificado_(::fstat(descritor, &propria_) == 0)
    {
    }

    ~TemporarioNomeado()
    {
        if (!publicado_ && !outroArquivoNoNome()) {
            ::unlinkat(descritorDaPasta_, nome_.c_str(), 0);
        }
        ::close(descritor_);
    }

    TemporarioNomeado(const TemporarioNomeado&) = delete;
    TemporarioNomeado& operator=(const TemporarioNomeado&) = delete;

    [[nodiscard]] int descritor() const noexcept { return descritor_; }
    void publicar() noexcept { publicado_ = true; }

private:
    // Se o nome deixou de ser o inode criado (outro processo o trocou), não é nosso: não se remove.
    // Sem fstat, o nome ainda é o que o O_EXCL criou; só ele fica elegível.
    [[nodiscard]] bool outroArquivoNoNome() const noexcept
    {
        if (!identificado_) {
            return false;
        }
        struct stat atual{};
        if (::fstatat(descritorDaPasta_, nome_.c_str(), &atual, AT_SYMLINK_NOFOLLOW) != 0) {
            return true;
        }
        return atual.st_dev != propria_.st_dev || atual.st_ino != propria_.st_ino;
    }

    int descritorDaPasta_;
    std::string nome_;
    int descritor_;
    struct stat propria_{};
    bool identificado_;
    bool publicado_ = false;
};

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

// Caminho alternativo, sem O_TMPFILE: nome temporário com O_EXCL e O_NOFOLLOW, escrita, fsync, renameat2 que recusa o
// destino existente, fsync da pasta. Toda saída de erro antes da publicação remove só o próprio temporário.
std::expected<void, nl::base::Erro> gravarPorNomeTemporario(const PastaCopias& pasta, const NomeDaCopia& nome,
                                                            std::span<const std::byte> conteudo,
                                                            const EscritaDescritor& escrita)
{
    const std::string temporario = nomeTemporario();
    const int criado = ::openat(pasta.descritor(), temporario.c_str(),
                                O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, modoArquivoPrivado);
    if (criado < 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    TemporarioNomeado dono(pasta.descritor(), temporario, criado);

    if (auto escrito = escreverTudo(dono.descritor(), conteudo, escrita); !escrito) {
        return std::unexpected(escrito.error());
    }
    if (::fsync(dono.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }

    // renameat2(2): RENAME_NOREPLACE devolve EEXIST se o destino existe, e a cópia anterior fica intacta.
    const std::string destino = nome.texto().toStdString();
    if (::renameat2(pasta.descritor(), temporario.c_str(), pasta.descritor(), destino.c_str(),
                    renomeiaSemSobrescrever) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    dono.publicar();
    if (::fsync(pasta.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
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

std::expected<void, nl::base::Erro> gravarCopiaNova(const PastaCopias& pasta, const NomeDaCopia& nome,
                                                    std::span<const std::byte> conteudo, EscritaDescritor escrita,
                                                    AberturaSemNome abrirSemNome)
{
    if (!escrita) {
        escrita = escreverComWrite;
    }
    if (!abrirSemNome) {
        abrirSemNome = abrirTemporarioSemNome;
    }
    const int criado = abrirSemNome(pasta.descritor());
    if (criado < 0) {
        const int codigo = errno;
        if (semSuporteAoTmpfile(codigo)) {
            return gravarPorNomeTemporario(pasta, nome, conteudo, escrita);
        }
        return std::unexpected(erroDeGravacao(codigo));
    }
    const DescritorTemporario temporario(criado);

    if (auto escrito = escreverTudo(temporario.descritor(), conteudo, escrita); !escrito) {
        return std::unexpected(escrito.error());
    }
    if (::fsync(temporario.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }

    // AT_SYMLINK_FOLLOW em /proc/self/fd/N dá o nome ao arquivo sem nome; linkat falha com EEXIST se o nome existe.
    const std::string origem = "/proc/self/fd/" + std::to_string(temporario.descritor());
    const std::string destino = nome.texto().toStdString();
    if (::linkat(AT_FDCWD, origem.c_str(), pasta.descritor(), destino.c_str(), AT_SYMLINK_FOLLOW) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    if (::fsync(pasta.descritor()) != 0) {
        return std::unexpected(erroDeGravacao(errno));
    }
    return {};
}

} // namespace nl::mid::persistencia
