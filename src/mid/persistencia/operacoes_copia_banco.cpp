// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Adaptadores reais da cópia sobre o banco (NL-3.1c, passo 5b2, DA-3.1c.58 e .60). R: todos os corpos são esboço que devolve
// copia.nao_implementado (ou valor vazio, nas funções que não devolvem erro), por asserção nos slots.

#include "nl/mid/persistencia/operacoes_copia_banco.h"

#include "adaptadores_copia.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/copia_banco.h>
#include <nl/foundation/sql/executor.h>

#include <QByteArray>

#include <expected>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace nl::mid::persistencia {
namespace {

using nl::base::Erro;
using nl::foundation::sql::Executor;
using nl::foundation::sql::Linha;
using nl::foundation::sql::Linhas;

Erro naoImplementado()
{
    return Erro{"copia.nao_implementado", std::nullopt, "passo 5b2 em esboço"};
}

// Conexão do app com o banco real. Esboço no R: a identidade, o isolamento e as travas devolvem copia.nao_implementado.
class ConexaoSqlDoApp final : public ConexaoDoBancoReal {
public:
    explicit ConexaoSqlDoApp(Executor& executor) : executor_(executor) {}

    Resultado<QByteArray> bancoDaConexaoReal() override { return std::unexpected(naoImplementado()); }
    Resultado<IdentidadeDoServidor> identidadeDoServidor() override { return std::unexpected(naoImplementado()); }
    Resultado<QByteArray> lerIsolamento() override { return std::unexpected(naoImplementado()); }
    Resultado<void> travar(Trava trava) override
    {
        static_cast<void>(trava);
        return std::unexpected(naoImplementado());
    }
    Resultado<void> destravar(Trava trava) override
    {
        static_cast<void>(trava);
        return std::unexpected(naoImplementado());
    }

private:
    Executor& executor_;
};

// Leitura do banco real para a geração. Esboço no R.
class LeituraSqlDaOrigem final : public LeituraDaOrigem {
public:
    explicit LeituraSqlDaOrigem(Executor& executor) : executor_(executor) {}

    Resultado<void> leituraConsistente(const std::function<Resultado<void>()>& corpo) override
    {
        static_cast<void>(corpo);
        return std::unexpected(naoImplementado());
    }
    Resultado<nl::foundation::sql::BancoDescrito> descreverOrigem() override
    {
        return std::unexpected(naoImplementado());
    }
    Resultado<std::vector<nl::foundation::sql::LinhaMigracaoBanco>> lerMigracoesOrigem() override
    {
        return std::unexpected(naoImplementado());
    }
    Resultado<qint64> contarLinhas(const EntradaDeCopia& entrada) override
    {
        static_cast<void>(entrada);
        return std::unexpected(naoImplementado());
    }
    Resultado<Linhas> lerPaginaOrigem(const EntradaDeCopia& entrada, const std::optional<Linha>& aposChave) override
    {
        static_cast<void>(entrada);
        static_cast<void>(aposChave);
        return std::unexpected(naoImplementado());
    }

private:
    Executor& executor_;
};

} // namespace

struct OperacoesReaisDaCopia::Adaptadores {
    FonteDeTempoDoSistema tempo;
    ConexaoSqlDoApp conexao;
    LeituraSqlDaOrigem origem;
    ArquivosEmDisco arquivos;

    Adaptadores(Executor& executor, PastaCopias pasta)
        : conexao(executor), origem(executor), arquivos(std::move(pasta))
    {
    }
};

OperacoesReaisDaCopia::OperacoesReaisDaCopia(Executor& executor, PastaCopias pasta)
    : adaptadores_(std::make_unique<Adaptadores>(executor, std::move(pasta)))
{
}

OperacoesReaisDaCopia::~OperacoesReaisDaCopia() = default;

OperacoesDaGeracao OperacoesReaisDaCopia::geracao()
{
    return OperacoesDaGeracao{adaptadores_->tempo, adaptadores_->conexao, adaptadores_->origem, adaptadores_->arquivos};
}

std::expected<Linha, Erro> valoresDaChave(const nl::foundation::sql::EntradaCatalogo& entrada, const Linha& linha)
{
    static_cast<void>(entrada);
    static_cast<void>(linha);
    return std::unexpected(naoImplementado());
}

QByteArray familiaPelaVersao(const QByteArray& versao)
{
    static_cast<void>(versao);
    return QByteArray();
}

} // namespace nl::mid::persistencia
