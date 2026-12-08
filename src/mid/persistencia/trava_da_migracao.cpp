// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Travas da migração (NL-3.1d, 7b, E1): as quatro funções de tomada e soltura, movidas de migracao_banco.cpp sem mudar corpo.
// Compartilhadas pela migração e pela retenção na abertura (L-17).

#include "trava_da_migracao.h"

namespace nl::mid::persistencia {

// Soltura de uma trava com exceção em curso (T3): roda no seu próprio try, e a exceção secundária dela é engolida aqui.
// A primária segue com `throw;` no chamador.
void soltarTravaNaExcecao(ConexaoDoBancoReal& conexao, Trava trava)
{
    try {
        static_cast<void>(conexao.destravar(trava));
    } catch (...) {
        // Exceção secundária da soltura: não troca a primária.
    }
}

// Tomada da migração em curso (emenda 5.7 item 2): se o travar lançar, a base sai no seu próprio try e a exceção segue.
Resultado<void> travarMigracao(OperacoesDaMigracao& operacoes)
{
    try {
        return operacoes.conexao.travar(Trava::MigracaoEmCurso);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
}

// Soltura das duas travas na ordem inversa da tomada: migrando, depois base. Se a soltura da migração lançar, a base sai
// no seu próprio try antes de a exceção seguir, e nada é solto duas vezes (emenda 5.7 item 2). A primeira falha devolvida
// é a de migrando, e a soltura da base roda mesmo assim.
Resultado<void> soltarTravas(OperacoesDaMigracao& operacoes)
{
    Resultado<void> migrando;
    try {
        migrando = operacoes.conexao.destravar(Trava::MigracaoEmCurso);
    } catch (...) {
        soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
    const Resultado<void> base = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!migrando) {
        return std::unexpected(migrando.error());
    }
    return base;
}

// Caminho de exceção do corpo: cada soltura roda no seu próprio try, e a exceção primária segue como veio (T3).
void soltarTravasNaExcecao(OperacoesDaMigracao& operacoes)
{
    soltarTravaNaExcecao(operacoes.conexao, Trava::MigracaoEmCurso);
    soltarTravaNaExcecao(operacoes.conexao, Trava::BaseDoMigrador);
}

} // namespace nl::mid::persistencia
