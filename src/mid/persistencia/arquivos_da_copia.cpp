// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptador de ArquivosDaCopia sobre a pasta privada (NL-3.1c, passo 5b2, DA-3.1c.54). R: os métodos são esboço que devolve
// copia.nao_implementado; os invólucros de SaidaCopia e LeituraCopia já existem para o G.

#include "adaptadores_copia.h"

#include <nl/base/erro.h>

#include <QIODevice>

#include <expected>
#include <memory>
#include <optional>
#include <utility>

namespace nl::mid::persistencia {
namespace {

using nl::base::Erro;

Erro naoImplementado()
{
    return Erro{"copia.nao_implementado", std::nullopt, "passo 5b2 em esboço"};
}

// Saída de cópia nova: o dispositivo é o do ArquivoCopiaNovo, e publicar dá o nome final.
class SaidaEmDisco final : public SaidaCopia {
public:
    explicit SaidaEmDisco(std::unique_ptr<ArquivoCopiaNovo> arquivo) : arquivo_(std::move(arquivo)) {}

    QIODevice& dispositivo() override { return arquivo_->dispositivo(); }

    Resultado<void> publicar() override
    {
        auto publicada = arquivo_->publicar();
        if (!publicada) {
            return std::unexpected(semTextoDoServidor(publicada.error()));
        }
        return {};
    }

private:
    std::unique_ptr<ArquivoCopiaNovo> arquivo_;
};

// Leitura de cópia existente: o dispositivo é o do ArquivoCopiaLeitura.
class LeituraEmDisco final : public LeituraCopia {
public:
    explicit LeituraEmDisco(std::unique_ptr<ArquivoCopiaLeitura> arquivo) : arquivo_(std::move(arquivo)) {}

    QIODevice& dispositivo() override { return arquivo_->dispositivo(); }

private:
    std::unique_ptr<ArquivoCopiaLeitura> arquivo_;
};

} // namespace

ArquivosEmDisco::ArquivosEmDisco(PastaCopias pasta) : pasta_(std::move(pasta)) {}

Resultado<std::unique_ptr<SaidaCopia>> ArquivosEmDisco::abrirArquivoNovo(const NomeDaCopia& nome)
{
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

Resultado<std::unique_ptr<LeituraCopia>> ArquivosEmDisco::abrirArquivoParaLeitura(const NomeDaCopia& nome)
{
    static_cast<void>(nome);
    return std::unexpected(naoImplementado());
}

} // namespace nl::mid::persistencia
