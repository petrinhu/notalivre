// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Composição real da migração (NL-3.1d, passo 8a, ordem seção 2.2). Fiação só: cada átomo faz uma coisa, e a fábrica os encadeia.
// A limpeza e a retenção ficam no adaptador provisório até o G8b, que o apaga ao ligar as frentes reais.

#include "nl/mid/persistencia/operacoes_migracao_banco.h"

#include "adaptadores_copia.h"
#include "registro_da_migracao.h"

#include <fcntl.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <utility>
#include <vector>

namespace nl::mid::persistencia {

namespace {

using nl::foundation::sql::Ddl;
using nl::foundation::sql::LugarAnterior;
using nl::foundation::sql::MigracaoEmbutida;

/// Erro das frentes da limpeza e da retenção enquanto não estão ligadas (até o G8b).
nl::base::Erro erroDaFrenteNaoLigada()
{
    return nl::base::Erro{"migracao.nao_implementado", std::nullopt, "a limpeza ainda não está ligada nesta versão"};
}

/// Adaptador provisório da limpeza e da retenção (ordem 2.2, regra 7). Todo método devolve erroDaFrenteNaoLigada, e o G8b o apaga.
class LimpezaERetencaoAindaNaoLigadas final : public LimpezaNoReal, public ArquivosDaRetencao {
public:
    Resultado<void> apagarDoAnterior(const Ddl&, LugarAnterior, int) override { return std::unexpected(erroDaFrenteNaoLigada()); }
    Resultado<std::vector<QByteArray>> listarCopias() override { return std::unexpected(erroDaFrenteNaoLigada()); }
    Resultado<void> conferirCopia(const QByteArray&) override { return std::unexpected(erroDaFrenteNaoLigada()); }
    Resultado<QByteArray> renomearComR(const QByteArray&, std::chrono::system_clock::time_point) override
    {
        return std::unexpected(erroDaFrenteNaoLigada());
    }
    Resultado<void> removerCopia(const QByteArray&) override { return std::unexpected(erroDaFrenteNaoLigada()); }
    Resultado<void> conferirIntegridade(const QByteArray&) override { return std::unexpected(erroDaFrenteNaoLigada()); }
};

/// Segunda posse da pasta de cópias (ordem 2.2, regra 10): F_DUPFD_CLOEXEC aponta para a mesma descrição aberta, sem reabrir
/// pelo caminho. Com -1, a pasta não pode ser duplicada e a fábrica recusa sem abrir nada.
Resultado<PastaCopias> segundaPosseDaPasta(const PastaCopias& pasta)
{
    const int descritor = ::fcntl(pasta.descritor(), F_DUPFD_CLOEXEC, 0);
    if (descritor < 0) {
        return std::unexpected(nl::base::Erro{"copia.pasta_indisponivel", std::nullopt,
                                              "a pasta de cópias não pôde ser aberta de novo"});
    }
    return PastaCopias{descritor};
}

/// Log da migração (ordem 2.2, regra 4): serviço fixo, sem nome de banco, com a allowlist e o catálogo de eventos da migração.
nl::foundation::log::Log logDaMigracao(std::ostream& destino)
{
    return nl::foundation::log::Log{destino, "migracao", allowlistDaMigracao(), catalogoDeEventosDaMigracao()};
}

/// Frentes da migração montadas só a partir das referências já construídas (ordem 2.2, regras 2, 3, 5, 6 e 7). Não cria nada.
OperacoesDaMigracao frentesDaMigracao(OperacoesDaGeracao gera, OperacoesDaRestauracao restaura, EstadoDoReal& estado,
                                      VersoesDosCofres& cofres, PosseDasTravas& posse, TrocaNoTemporario& troca,
                                      TrocaNoReal& trocaReal, RegistroDaMigracao& registro, RelogioDaMigracao& relogio,
                                      LimpezaNoReal& limpeza, ArquivosDaRetencao& retencao)
{
    return OperacoesDaMigracao{gera.tempo,  gera.conexao, gera.origem,  restaura.consulta, restaura.ddl, gera.arquivos,
                               estado,      cofres,       posse,         troca,            trocaReal,    registro,
                               relogio,     limpeza,      retencao};
}

} // namespace

/// Dono das frentes. A ordem dos membros é o contrato: o catálogo vem primeiro, para que TrocaSqlNoReal guarde referência a ele,
/// e as frentes da migração vêm por último, depois de tudo o que referenciam.
struct OperacoesReaisDaMigracao::Interno {
    Interno(nl::foundation::sql::Executor& executorDoApp, PastaCopias pasta, PastaCopias segunda,
            AbrirConexaoPeloNome abrirPeloNome, std::span<const MigracaoEmbutida> migracoes, CatalogoDeCopia catalogo,
            std::ostream& destinoDoLog, std::unique_ptr<VersoesDosCofres> cofresRecebidos);

    CatalogoDeCopia produto_;
    nl::foundation::log::Log log_;
    RegistroEmLog registro_;
    PastaCopias segunda_;
    OperacoesReaisDaCopia copia_;
    TrocaSqlNoTemporario troca_;
    PosseSqlDasTravas posse_;
    TrocaSqlNoReal trocaReal_;
    std::unique_ptr<EstadoDoReal> estado_;
    std::unique_ptr<VersoesDosCofres> cofres_;
    RelogioDaMigracaoDoSistema relogio_;
    LimpezaERetencaoAindaNaoLigadas naoLigadas_;
    OperacoesDaMigracao ops_;
};

OperacoesReaisDaMigracao::Interno::Interno(nl::foundation::sql::Executor& executorDoApp, PastaCopias pasta, PastaCopias segunda,
                                           AbrirConexaoPeloNome abrirPeloNome, std::span<const MigracaoEmbutida> migracoes,
                                           CatalogoDeCopia catalogo, std::ostream& destinoDoLog,
                                           std::unique_ptr<VersoesDosCofres> cofresRecebidos)
    : produto_{std::move(catalogo)},
      log_{logDaMigracao(destinoDoLog)},
      registro_{log_},
      segunda_{std::move(segunda)},
      copia_{executorDoApp, std::move(pasta), abrirPeloNome, migracoes},
      troca_{abrirPeloNome},
      posse_{executorDoApp},
      trocaReal_{executorDoApp, produto_},
      estado_{estadoDoRealSobre(executorDoApp)},
      cofres_{std::move(cofresRecebidos)},
      relogio_{},
      naoLigadas_{},
      ops_(frentesDaMigracao(copia_.geracao(), copia_.restauracao(), *estado_, *cofres_, posse_, troca_, trocaReal_, registro_,
                             relogio_, naoLigadas_, naoLigadas_))
{
}

OperacoesReaisDaMigracao::OperacoesReaisDaMigracao(std::unique_ptr<Interno> interno) : interno_{std::move(interno)} {}

OperacoesReaisDaMigracao::~OperacoesReaisDaMigracao() = default;

OperacoesDaMigracao& OperacoesReaisDaMigracao::operacoes() noexcept
{
    return interno_->ops_;
}

const CatalogoDeCopia& OperacoesReaisDaMigracao::produto() const noexcept
{
    return interno_->produto_;
}

// Fábrica (ordem 2.2, regra 11): valida o catálogo antes de tudo, recusa cofres nulos com cofre.indisponivel (emenda 14.2 c),
// duplica a posse da pasta, e só então constrói o Interno. O new fica aqui porque o construtor de OperacoesReaisDaMigracao
// é privado e só a fábrica é amiga dele.
std::expected<std::unique_ptr<OperacoesReaisDaMigracao>, nl::base::Erro> operacoesReaisDaMigracao(
    nl::foundation::sql::Executor& executorDoApp, PastaCopias pasta, AbrirConexaoPeloNome abrirPeloNome,
    std::span<const MigracaoEmbutida> migracoes, CatalogoDeCopia produto, std::ostream& destinoDoLog,
    std::unique_ptr<VersoesDosCofres> cofres)
{
    if (auto validado = validarCatalogoDoProduto(produto); !validado) {
        return std::unexpected(validado.error());
    }
    if (!cofres) {
        return std::unexpected(nl::base::Erro{"cofre.indisponivel", std::nullopt, "a versão dos cofres não está disponível"});
    }
    auto segunda = segundaPosseDaPasta(pasta);
    if (!segunda) {
        return std::unexpected(segunda.error());
    }
    auto interno = std::make_unique<OperacoesReaisDaMigracao::Interno>(executorDoApp, std::move(pasta), std::move(*segunda),
                                                                       std::move(abrirPeloNome), migracoes, std::move(produto),
                                                                       destinoDoLog, std::move(cofres));
    return std::unique_ptr<OperacoesReaisDaMigracao>(new OperacoesReaisDaMigracao(std::move(interno)));
}

} // namespace nl::mid::persistencia
