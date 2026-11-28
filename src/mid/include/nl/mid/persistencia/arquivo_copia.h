// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Gravação de arquivo de cópia nova (NL-3.1c, DA-3.1c.7): nasce 0600 sem nome (O_TMPFILE), ganha nome com linkat, que
// nunca sobrescreve, e é sincronizado com fsync do arquivo e da pasta. Esta fatia não apaga nem sobrescreve cópia.

#ifndef NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H
#define NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H

#include "nl/base/erro.h"
#include "nl/mid/persistencia/pasta_copias.h"

#include <QString>
#include <sys/types.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <span>
#include <utility>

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

/// Grava o conteúdo como arquivo novo de nome `nome` dentro de `pasta`. Com O_TMPFILE, o arquivo nasce sem nome e ganha
/// o nome por linkat. Sem suporte a O_TMPFILE (EOPNOTSUPP ou EISDIR), usa um nome temporário próprio com O_EXCL e
/// renameat2 com RENAME_NOREPLACE. Erros: copia.gravacao (inclusive nome já existente, que nunca é sobrescrito, e falha
/// de fsync), copia.sem_espaco (ENOSPC ou EDQUOT). Sem caminho nem conteúdo na mensagem. Se a escrita falha, nada fica
/// na pasta. Se o fsync da pasta falha depois de publicar o nome, o arquivo já existe: o chamador não o apaga, porque
/// esta fatia não apaga cópia.
[[nodiscard]] std::expected<void, nl::base::Erro> gravarCopiaNova(const PastaCopias& pasta, const NomeDaCopia& nome,
                                                                  std::span<const std::byte> conteudo,
                                                                  EscritaDescritor escrita = {},
                                                                  AberturaSemNome abrirSemNome = {});

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_ARQUIVO_COPIA_H
