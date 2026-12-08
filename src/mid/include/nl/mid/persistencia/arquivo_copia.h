// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Arquivo de cópia por partes (NL-3.1c, DA-3.1c.7 e DA-3.1c.33). A escrita entra pelo QIODevice de ArquivoCopiaNovo, que
// manda cada parte ao descritor na hora. A leitura abre a cópia como QIODevice, sem seguir link. Nenhuma função
// sobrescreve cópia. A remoção e a renomeação com R (passo 7a) só mexem em nome do padrão e em arquivo regular do dono
// com um vínculo, conferido de novo logo antes, e nunca seguem link; quem decide quando remover é a retenção.

#ifndef NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H
#define NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H

#include "nl/base/erro.h"
#include "nl/mid/persistencia/pasta_copias.h"

#include <QByteArray>
#include <QString>
#include <sys/types.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

class QIODevice;

namespace nl::mid::persistencia {

class NomeDaCopia;

/// Nome `copia-AAAAMMDDTHHMMSSZ-<16 hexadecimais minúsculos>.nlcopia`, do instante UTC e dos 64 bits injetados.
/// Não leva dado pessoal, caminho nem identificador de usuário.
[[nodiscard]] NomeDaCopia nomeDaCopia(std::chrono::system_clock::time_point agora, std::uint64_t aleatorio);

/// Nome de arquivo válido por construção: só nomeDaCopia o produz, então nenhum nome com barra ou vazio existe.
class NomeDaCopia
{
public:
    [[nodiscard]] const QString& texto() const noexcept { return texto_; }

private:
    friend NomeDaCopia nomeDaCopia(std::chrono::system_clock::time_point agora, std::uint64_t aleatorio);
    explicit NomeDaCopia(QString texto) : texto_(std::move(texto)) {}

    QString texto_;
};

/// Escrita de um bloco no descritor, no formato do write(2). A costura existe para o teste injetar ENOSPC e EIO.
using EscritaDescritor = std::function<ssize_t(int descritor, const std::byte* dados, std::size_t tamanho)>;

/// Abertura de arquivo sem nome (O_TMPFILE) dentro da pasta; devolve o descritor ou -1 com errno. A costura existe para
/// o teste forçar o caminho alternativo (EOPNOTSUPP ou EISDIR, open(2)).
using AberturaSemNome = std::function<int(int descritorDaPasta)>;

/// Arquivo de cópia nova em construção. Nasce sem nome (O_TMPFILE, ou nome temporário próprio no caminho alternativo).
/// As partes entram por dispositivo(), e cada uma vai ao descritor quando é escrita, sem acumular. publicar() dá o nome
/// final: fsync do arquivo, linkat (ou renameat2 com RENAME_NOREPLACE no caminho alternativo, que nunca sobrescreve) e
/// fsync da pasta. Quem não publica descarta: ao morrer, o objeto some com o que criou e nada mais. A pasta tem de
/// continuar aberta enquanto o objeto viver.
class ArquivoCopiaNovo
{
public:
    /// Erros: copia.gravacao (abertura que não é falta de O_TMPFILE, inclusive EACCES), sem nome no caminho alternativo
    /// com colisão de nome temporário.
    [[nodiscard]] static std::expected<std::unique_ptr<ArquivoCopiaNovo>, nl::base::Erro>
    abrir(const PastaCopias& pasta, const NomeDaCopia& nome, EscritaDescritor escrita = {},
          AberturaSemNome abrirSemNome = {});

    ~ArquivoCopiaNovo();
    ArquivoCopiaNovo(const ArquivoCopiaNovo&) = delete;
    ArquivoCopiaNovo& operator=(const ArquivoCopiaNovo&) = delete;

    /// Dispositivo de escrita sem buffer. Uma falha de escrita fica guardada e aparece em publicar().
    [[nodiscard]] QIODevice& dispositivo() noexcept;

    /// Publica o arquivo com o nome final. Devolve a falha de escrita guardada, se houver, sem publicar.
    /// Erros: copia.gravacao e copia.sem_espaco (ENOSPC ou EDQUOT), sem caminho nem conteúdo na mensagem.
    /// Se o fsync da pasta falha depois de publicar o nome, o arquivo já existe: o chamador não o apaga, porque a remoção
    /// de cópia passa só por removerCopia, com a regra dela.
    [[nodiscard]] std::expected<void, nl::base::Erro> publicar();

private:
    struct Estado;
    explicit ArquivoCopiaNovo(std::unique_ptr<Estado> estado) noexcept;

    std::unique_ptr<Estado> estado_;
};

/// Cópia aberta para leitura: arquivo regular do usuário, aberto com O_RDONLY, O_NOFOLLOW e O_CLOEXEC.
class ArquivoCopiaLeitura
{
public:
    /// Abre a cópia `nome` dentro de `pasta` para leitura, sem seguir link e sem travar em FIFO (O_NONBLOCK). Códigos
    /// (DA-3.1c.35): copia.ausente (ENOENT); copia.arquivo_inseguro (ELOOP, não regular ou outro dono); copia.leitura
    /// (outra falha de abertura). copia.pasta_insegura fica só para a pasta.
    [[nodiscard]] static std::expected<std::unique_ptr<ArquivoCopiaLeitura>, nl::base::Erro>
    abrir(const PastaCopias& pasta, const NomeDaCopia& nome);

    ~ArquivoCopiaLeitura();
    ArquivoCopiaLeitura(const ArquivoCopiaLeitura&) = delete;
    ArquivoCopiaLeitura& operator=(const ArquivoCopiaLeitura&) = delete;

    /// Dispositivo de leitura, para o LeitorCopia consumir.
    [[nodiscard]] QIODevice& dispositivo() noexcept;

private:
    struct Estado;
    explicit ArquivoCopiaLeitura(std::unique_ptr<Estado> estado) noexcept;

    std::unique_ptr<Estado> estado_;
};

/// Atalho de ArquivoCopiaLeitura::abrir, pelo nome da DA-3.1c.33.
[[nodiscard]] inline std::expected<std::unique_ptr<ArquivoCopiaLeitura>, nl::base::Erro>
abrirCopiaParaLeitura(const PastaCopias& pasta, const NomeDaCopia& nome)
{
    return ArquivoCopiaLeitura::abrir(pasta, nome);
}

/// Nomes de todas as entradas da pasta (menos `.` e `..`), em ordem crescente de bytes, sem filtro: o filtro é da
/// retenção. Erro: copia.leitura, sem caminho.
[[nodiscard]] std::expected<std::vector<QByteArray>, nl::base::Erro> listarCopias(const PastaCopias& pasta);

/// Renomeia a cópia `nome` (do padrão, sem R) para o nome com R do instante `saida`, sem sobrescrever. Devolve o nome
/// novo. Erros, todos sem caminho:
/// - copia.nome_fora_do_padrao: o nome não é do padrão, já tem R, ou o nome novo não sai no padrão; nada muda.
/// - copia.ausente: a cópia saiu da pasta; nada muda.
/// - copia.arquivo_inseguro: não é arquivo regular do dono com um vínculo só, ou a entrada trocou de inode; nada muda.
/// - copia.leitura: falha ao abrir o nome para a conferência (que não seja ENOENT); nada muda.
/// - copia.destino_existe: já existe cópia com o nome novo; nada muda.
/// - copia.sem_espaco (ENOSPC ou EDQUOT) ou copia.gravacao (qualquer outra falha da troca, EINVAL inclusive); nada muda.
/// - fsync da pasta que falha depois da troca: copia.sem_espaco ou copia.gravacao, com a troca feita; o nome novo fica.
[[nodiscard]] std::expected<QByteArray, nl::base::Erro> renomearCopiaComR(const PastaCopias& pasta,
                                                                         const QByteArray& nome,
                                                                         std::chrono::system_clock::time_point saida);

/// Só leitura: confere que `nome` é uma cópia do padrão (com ou sem R) e arquivo regular do dono com um vínculo só, sem
/// mudar nada. Erros, todos sem caminho: copia.nome_fora_do_padrao, copia.ausente, copia.arquivo_inseguro e
/// copia.leitura (falha ao abrir o nome para a conferência que não seja ENOENT).
[[nodiscard]] std::expected<void, nl::base::Erro> conferirCopia(const PastaCopias& pasta, const QByteArray& nome);

/// Conferência de integridade da cópia `nome` (ordem 3.8, S-1): nome do padrão (com ou sem R), arquivo regular do dono com um
/// vínculo, e SHA-256 do corpo contra o rodapé (conferirArquivoCopia). Erros, todos sem caminho: copia.nome_fora_do_padrao,
/// copia.ausente, copia.arquivo_inseguro, copia.leitura e copia.arquivo_corrompido. Só lê; nunca muda nada.
[[nodiscard]] std::expected<void, nl::base::Erro> conferirIntegridadeDaCopia(const PastaCopias& pasta, const QByteArray& nome);

/// Remove a cópia `nome` só se for do padrão (com ou sem R) e arquivo regular do dono com um vínculo só, conferido de
/// novo logo antes. Nunca segue link. Erros, todos sem caminho: copia.nome_fora_do_padrao, copia.ausente,
/// copia.arquivo_inseguro, copia.leitura (falha ao abrir o nome para a conferência que não seja ENOENT), copia.gravacao
/// ou copia.sem_espaco (falha do unlinkat, pelo mesmo mapeamento de erroDeGravacao). Se o fsync da pasta falha depois do
/// unlinkat, o erro sai com a cópia já removida.
[[nodiscard]] std::expected<void, nl::base::Erro> removerCopia(const PastaCopias& pasta, const QByteArray& nome);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H
