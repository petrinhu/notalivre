// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Pré-troca (NL-3.1d, 6c2, passo 11): confere a cópia, a posse das travas, a marca e o real antes da troca, e grava os dados
// da troca na marca do temporário. Átomos (NF-32): cada função confere um assunto.

#include "pre_troca.h"

#include "banco_temporario.h"

#include <nl/foundation/sql/copia_catalogo.h>

#include <optional>
#include <utility>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

namespace {

nl::base::Erro erroTravaPerdida()
{
    return nl::base::Erro{"migracao.trava_perdida", std::nullopt,
                          "a migração perdeu a trava do banco antes da troca; nada foi trocado"};
}

nl::base::Erro erroBancoTrocado()
{
    return nl::base::Erro{"migracao.banco_trocado", std::nullopt, "a conexão mudou de banco antes da troca; nada foi trocado"};
}

nl::base::Erro erroVersaoMudou()
{
    return nl::base::Erro{"migracao.versao_mudou", std::nullopt, "o banco mudou de versão antes da troca; nada foi trocado"};
}

// Posse da base, depois a do restauro: a primeira trava que falta recusa com migracao.trava_perdida (plano 11 r).
Resultado<void> conferirPosseDasTravas(PosseDasTravas& posse)
{
    const auto base = posse.possuiABase();
    if (!base) {
        return std::unexpected(base.error());
    }
    if (!*base) {
        return std::unexpected(erroTravaPerdida());
    }
    const auto restauro = posse.possuiORestauro();
    if (!restauro) {
        return std::unexpected(restauro.error());
    }
    if (!*restauro) {
        return std::unexpected(erroTravaPerdida());
    }
    return {};
}

// Valor relido da linha da marca contra o da memória. Linha ausente ou sem coluna já sai do adaptador como migracao.marca_divergente.
Resultado<void> conferirMarcaDoTemporario(TrocaNoTemporario& frente, const BancoDeTrabalho& banco)
{
    const auto valor = frente.lerValorDaMarca(banco.reservado());
    if (!valor) {
        return std::unexpected(valor.error());
    }
    if (*valor != banco.valorDaMarca()) {
        return std::unexpected(erroMarcaDivergente());
    }
    return {};
}

// Dados da troca na linha da marca, pelo valor da memória. A frente recusa com migracao.marca_divergente se não casar uma linha.
Resultado<void> gravarDadosDaTroca(TrocaNoTemporario& frente, const BancoDeTrabalho& banco, const DadosDaTroca& dados)
{
    return frente.gravarDadosDaTroca(banco.reservado(), banco.valorDaMarca(), dados);
}

// Átomo de leitura (6c2b): a conexão ainda está no banco do passo 2. Diferente dá migracao.banco_trocado.
Resultado<void> conferirBancoDoReal(OperacoesDaMigracao& operacoes, const DadosDoPasso2& passo2)
{
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    if (*banco != passo2.banco) {
        return std::unexpected(erroBancoTrocado());
    }
    return {};
}

// Átomo de leitura (6c2b): o real tem k migrações. nl_migracao vazia é mudança de versão, não banco novo (decisão do CTO,
// 6c2), e recusa antes de migracoesDoBanco. Tamanho diferente de k também é mudança. Erro de leitura sai como veio.
// O terceiro parâmetro é a divergência nomeada do relatório: o catálogo de N vem do DadosDoPasso2.
Resultado<void> conferirVersaoDoReal(OperacoesDaMigracao& operacoes, int versaoK, const DadosDoPasso2& passo2)
{
    const auto linhas = operacoes.origem.lerMigracoesOrigem();
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    if (linhas->empty()) {
        return std::unexpected(erroVersaoMudou());
    }
    const auto migracoes = sql::migracoesDoBanco(*linhas, passo2.produto.migracoes);
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    if (static_cast<int>(migracoes->size()) != versaoK) {
        return std::unexpected(erroVersaoMudou());
    }
    return {};
}

} // namespace

// Composta (6c2b): só chama os dois átomos, nesta ordem, com os mesmos chamadores de antes.
Resultado<void> conferirRealComoNoPasso2(OperacoesDaMigracao& operacoes, const QByteArray& bancoDoPasso2, int versaoK,
                                         const CatalogoDeCopia& produto)
{
    const DadosDoPasso2 passo2{produto, bancoDoPasso2};
    if (auto banco = conferirBancoDoReal(operacoes, passo2); !banco) {
        return std::unexpected(banco.error());
    }
    return conferirVersaoDoReal(operacoes, versaoK, passo2);
}

// Composição de antes do RENAME (6c3, emenda E7b): posse, marca e real, uma leitura só; não grava nada.
Resultado<void> conferenciaDeAntesDoRename(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco,
                                           const DadosDoPasso2& passo2, int versaoK, const CatalogoDeCopia& produto)
{
    if (auto posse = conferirPosseDasTravas(operacoes.posse); !posse) {
        return std::unexpected(posse.error());
    }
    if (auto marca = conferirMarcaDoTemporario(operacoes.trocaNoTemporario, banco); !marca) {
        return std::unexpected(marca.error());
    }
    return conferirRealComoNoPasso2(operacoes, passo2.banco, versaoK, produto);
}

Resultado<void> preTroca(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco, const CopiaGerada& copia,
                         const PlanoDaMigracao& plano, const QByteArray& bancoDoPasso2, const CatalogoDeCopia& produto)
{
    if (auto conferida = conferirCopiaNaPasta(operacoes.arquivos, copia); !conferida) {
        return std::unexpected(conferida.error());
    }
    const DadosDoPasso2 passo2{produto, bancoDoPasso2};
    if (auto antes = conferenciaDeAntesDoRename(operacoes, banco, passo2, plano.par.versaoAnterior, produto); !antes) {
        return std::unexpected(antes.error());
    }
    const DadosDaTroca dados{bancoDoPasso2, plano.par.versaoAnterior, plano.par.versaoNova, copia.nome};
    return gravarDadosDaTroca(operacoes.trocaNoTemporario, banco, dados);
}

} // namespace nl::mid::persistencia
