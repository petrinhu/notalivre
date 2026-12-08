// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptador de ArquivosDaCopia sobre a pasta privada (NL-3.1c, passo 5b2, DA-3.1c.54). Todo erro que sai daqui passa por
// semTextoDoServidor, e o nome da cópia é o único dado que entra nas chamadas.

#include "adaptadores_copia.h"

#include <nl/base/erro.h>

#include <QIODevice>

#include <expected>
#include <memory>
#include <utility>
#include <vector>

namespace nl::mid::persistencia {
namespace {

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
    auto arquivo = ArquivoCopiaNovo::abrir(pasta_, nome);
    if (!arquivo) {
        return std::unexpected(semTextoDoServidor(arquivo.error()));
    }
    return std::unique_ptr<SaidaCopia>(std::make_unique<SaidaEmDisco>(std::move(*arquivo)));
}

Resultado<std::unique_ptr<LeituraCopia>> ArquivosEmDisco::abrirArquivoParaLeitura(const NomeDaCopia& nome)
{
    auto arquivo = abrirCopiaParaLeitura(pasta_, nome);
    if (!arquivo) {
        return std::unexpected(semTextoDoServidor(arquivo.error()));
    }
    return std::unique_ptr<LeituraCopia>(std::make_unique<LeituraEmDisco>(std::move(*arquivo)));
}

// Esboço do R7b: a retenção em disco ainda não sai do adaptador.
ArquivosDaRetencaoEmDisco::ArquivosDaRetencaoEmDisco(PastaCopias pasta) : pasta_(std::move(pasta)) {}

Resultado<std::vector<QByteArray>> ArquivosDaRetencaoEmDisco::listarCopias()
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "retenção em disco ainda não implementada"});
}

Resultado<void> ArquivosDaRetencaoEmDisco::conferirCopia(const QByteArray&)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "retenção em disco ainda não implementada"});
}

Resultado<QByteArray> ArquivosDaRetencaoEmDisco::renomearComR(const QByteArray&, std::chrono::system_clock::time_point)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "retenção em disco ainda não implementada"});
}

Resultado<void> ArquivosDaRetencaoEmDisco::removerCopia(const QByteArray&)
{
    return std::unexpected(nl::base::Erro{"migracao.nao_implementado", std::nullopt, "retenção em disco ainda não implementada"});
}

} // namespace nl::mid::persistencia
