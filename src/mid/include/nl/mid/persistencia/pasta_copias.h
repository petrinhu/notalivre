// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Pasta privada das cópias do banco (NL-3.1c, DA-3.1c.7 e DA-3.1c.23). A pasta fica 0700, é do dono do processo e
// nunca é seguida por link simbólico. O caminho é uma função pura: quem lê o ambiente é o chamador.

#ifndef NL_MID_PERSISTENCIA_PASTA_COPIAS_H
#define NL_MID_PERSISTENCIA_PASTA_COPIAS_H

#include "nl/base/erro.h"

#include <QString>

#include <expected>

namespace nl::mid::persistencia {

/// Caminho de `notalivre/copias` dentro da pasta de dados do app. Com XDG_DATA_HOME vazio, nulo ou relativo, a base é
/// `home/.local/share` (DA-3.1c.23). Sem base absoluta, recusa com copia.pasta_insegura.
[[nodiscard]] std::expected<QString, nl::base::Erro> caminhoDaPastaCopias(const QString& xdgDataHome,
                                                                          const QString& home);

/// Descritor da pasta de cópias, aberto sem seguir link e do dono do processo. Dono do descritor: fecha no destrutor.
class PastaCopias
{
public:
    explicit PastaCopias(int descritor) noexcept;
    ~PastaCopias();
    PastaCopias(PastaCopias&& outra) noexcept;
    PastaCopias& operator=(PastaCopias&& outra) noexcept;
    PastaCopias(const PastaCopias&) = delete;
    PastaCopias& operator=(const PastaCopias&) = delete;

    [[nodiscard]] int descritor() const noexcept;

private:
    int descritor_;
};

/// Cria a pasta (e o que falta acima dela) com modo 0700, abre sem seguir link, confere o dono e reduz o modo a 0700.
/// Erro: copia.pasta_insegura, sem caminho na mensagem.
[[nodiscard]] std::expected<PastaCopias, nl::base::Erro> abrirPastaCopias(const QString& caminho);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_PASTA_COPIAS_H
