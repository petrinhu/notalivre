// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Pasta privada das cópias (NL-3.1c, DA-3.1c.7 e DA-3.1c.23). O modo e o dono são conferidos pelo descritor, não pelo
// caminho, e o caminho não é seguido por link no último componente (O_NOFOLLOW).

#include "nl/mid/persistencia/pasta_copias.h"

#include <QDir>
#include <QFile>

#include <cerrno>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nl::mid::persistencia {

namespace {

constexpr mode_t modoPastaPrivada = 0700;

nl::base::Erro erroDePasta(std::string mensagem)
{
    return nl::base::Erro("copia.pasta_insegura", std::nullopt, std::move(mensagem));
}

// Cria a pasta com modo 0700 (o umask só tira bits) e, se falta a pasta-mãe, cria a mãe antes. Já existir não é erro:
// quem confere o tipo e o dono é ajustarPastaPrivada, pelo descritor.
bool criarPastaPrivada(const std::filesystem::path& pasta)
{
    if (::mkdir(pasta.c_str(), modoPastaPrivada) == 0 || errno == EEXIST) {
        return true;
    }
    if (errno != ENOENT || !pasta.has_parent_path() || pasta.parent_path() == pasta) {
        return false;
    }
    if (!criarPastaPrivada(pasta.parent_path())) {
        return false;
    }
    return ::mkdir(pasta.c_str(), modoPastaPrivada) == 0 || errno == EEXIST;
}

// Confere o dono e reduz o modo a 0700 pelo descritor, sem voltar ao caminho (a janela de troca fica fora).
std::expected<void, nl::base::Erro> ajustarPastaPrivada(int descritor)
{
    struct stat estado{};
    if (::fstat(descritor, &estado) != 0 || estado.st_uid != ::geteuid()) {
        return std::unexpected(erroDePasta("a pasta de cópias não pertence ao usuário do processo"));
    }
    if ((estado.st_mode & 07777) != modoPastaPrivada && ::fchmod(descritor, modoPastaPrivada) != 0) {
        return std::unexpected(erroDePasta("não foi possível reduzir a pasta de cópias a 0700"));
    }
    return {};
}

} // namespace

std::expected<QString, nl::base::Erro> caminhoDaPastaCopias(const QString& xdgDataHome, const QString& home)
{
    // Especificação XDG: valor vazio ou relativo é inválido e vale o padrão. Vazio ou nulo cai no mesmo caso.
    const bool xdgUsavel = !xdgDataHome.isEmpty() && QDir::isAbsolutePath(xdgDataHome);
    if (!xdgUsavel && !QDir::isAbsolutePath(home)) {
        return std::unexpected(erroDePasta("não há pasta de dados absoluta para as cópias"));
    }
    const QString base = xdgUsavel ? xdgDataHome : QDir(home).filePath(QStringLiteral(".local/share"));
    return QDir(base).filePath(QStringLiteral("notalivre/copias"));
}

PastaCopias::PastaCopias(int descritor) noexcept : descritor_(descritor) {}

PastaCopias::~PastaCopias()
{
    if (descritor_ >= 0) {
        ::close(descritor_);
    }
}

PastaCopias::PastaCopias(PastaCopias&& outra) noexcept : descritor_(std::exchange(outra.descritor_, -1)) {}

PastaCopias& PastaCopias::operator=(PastaCopias&& outra) noexcept
{
    if (this != &outra) {
        if (descritor_ >= 0) {
            ::close(descritor_);
        }
        descritor_ = std::exchange(outra.descritor_, -1);
    }
    return *this;
}

int PastaCopias::descritor() const noexcept
{
    return descritor_;
}

std::expected<PastaCopias, nl::base::Erro> abrirPastaCopias(const QString& caminho)
{
    const std::filesystem::path pasta(QFile::encodeName(caminho).toStdString());
    if (!criarPastaPrivada(pasta)) {
        return std::unexpected(erroDePasta("não foi possível criar a pasta de cópias"));
    }
    // O_NOFOLLOW recusa link simbólico no último componente; O_DIRECTORY recusa arquivo no lugar da pasta.
    const int descritor = ::open(pasta.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (descritor < 0) {
        return std::unexpected(erroDePasta("a pasta de cópias não pode ser aberta como diretório próprio"));
    }
    PastaCopias aberta(descritor);
    if (auto ajustada = ajustarPastaPrivada(aberta.descritor()); !ajustada) {
        return std::unexpected(ajustada.error());
    }
    return std::expected<PastaCopias, nl::base::Erro>(std::in_place, std::move(aberta));
}

} // namespace nl::mid::persistencia
