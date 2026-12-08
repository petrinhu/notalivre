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

// Valor relido da linha da marca contra o da memória. Linha apagada relê vazio, que nunca é igual aos 16 bytes da memória.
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

} // namespace

Resultado<void> conferirRealComoNoPasso2(OperacoesDaMigracao& operacoes, const QByteArray& bancoDoPasso2, int versaoK,
                                         const CatalogoDeCopia& produto)
{
    const auto banco = operacoes.conexao.bancoDaConexaoReal();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    if (*banco != bancoDoPasso2) {
        return std::unexpected(erroBancoTrocado());
    }
    const auto linhas = operacoes.origem.lerMigracoesOrigem();
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    const auto migracoes = sql::migracoesDoBanco(*linhas, produto.migracoes);
    if (!migracoes) {
        // Sem nenhuma migração no banco (nl_migracao vazia) é mudança de versão, não banco novo (decisão do CTO, 6c2).
        if (migracoes.error().codigo() == "copia.banco_sem_schema") {
            return std::unexpected(erroVersaoMudou());
        }
        return std::unexpected(migracoes.error());
    }
    if (static_cast<int>(migracoes->size()) != versaoK) {
        return std::unexpected(erroVersaoMudou());
    }
    return {};
}

Resultado<void> preTroca(OperacoesDaMigracao& operacoes, const BancoDeTrabalho& banco, const CopiaGerada& copia,
                         const PlanoDaMigracao& plano, const QByteArray& bancoDoPasso2, const CatalogoDeCopia& produto)
{
    if (auto conferida = conferirCopiaNaPasta(operacoes.arquivos, copia); !conferida) {
        return std::unexpected(conferida.error());
    }
    if (auto posse = conferirPosseDasTravas(operacoes.posse); !posse) {
        return std::unexpected(posse.error());
    }
    if (auto marca = conferirMarcaDoTemporario(operacoes.trocaNoTemporario, banco); !marca) {
        return std::unexpected(marca.error());
    }
    if (auto real = conferirRealComoNoPasso2(operacoes, bancoDoPasso2, plano.par.versaoAnterior, produto); !real) {
        return std::unexpected(real.error());
    }
    const DadosDaTroca dados{bancoDoPasso2, plano.par.versaoAnterior, plano.par.versaoNova, copia.nome};
    return gravarDadosDaTroca(operacoes.trocaNoTemporario, banco, dados);
}

} // namespace nl::mid::persistencia
