// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Resposta do GET_LOCK do migrador (NL-3.1b, parte b2; parecer do CISO, I-a). Função pura, sem chamada do conector: o
// teste de unidade cobre cada forma de resposta, inclusive a nula, que nenhum servidor de teste devolve.
//
// Ordem das travas da cópia (NL-3.1d, passo 5, emenda do CISO): a trava da base vem primeiro, depois a nl_migrando_ da
// migração em curso e por último a nl_restauro, sempre a mais de dentro. Solta-se na ordem inversa. Contrato de quem
// chama (o 6a): ninguém toma a nl_migrando_ sem segurar a trava da base. As primitivas da Foundation não impõem essa
// regra em código; o slot travaDaMigracaoEmCursoVistaPorOutraSessao toma a nl_migrando_ direto. Respostas: a posse trata o nulo como "não segura" (false); o uso trata o
// nulo como "migracao.trava_falhou" (fail-closed), porque a consulta do uso devolve nulo só quando a conexão não tem banco (DATABASE() nulo).

#ifndef NL_FOUNDATION_SQL_PRIVADO_TRAVA_MIGRACAO_H
#define NL_FOUNDATION_SQL_PRIVADO_TRAVA_MIGRACAO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/parametro.h"

#include <expected>

namespace nl::foundation::sql::detalhe {

/// Lê as linhas do GET_LOCK. Uma linha com uma coluna inteira 1: a trava foi dada. Inteiro 0: "migracao.trava_ocupada".
/// Qualquer outra forma (nula, sem linha, mais de uma coluna, texto, outro inteiro): "migracao.trava_falhou".
[[nodiscard]] std::expected<void, nl::base::Erro> respostaDaTrava(const Linhas& linhas);

/// Lê as linhas do IS_USED_LOCK(nome) = CONNECTION_ID(). Uma linha com uma coluna inteira 1: esta sessão segura a trava
/// (true). Inteiro 0 ou nulo: não segura (false). Qualquer outra forma: "migracao.trava_falhou".
[[nodiscard]] std::expected<bool, nl::base::Erro> respostaDaPosse(const Linhas& linhas);

/// Lê as linhas do IS_USED_LOCK(nome) IS NOT NULL. Inteiro 1: em uso (true). Inteiro 0: livre (false). Qualquer outra
/// forma, inclusive o nulo: "migracao.trava_falhou".
[[nodiscard]] std::expected<bool, nl::base::Erro> respostaDoUso(const Linhas& linhas);

/// Lê as linhas do RELEASE_LOCK (solturas da base, da migração em curso e da nomeada). Uma linha com uma coluna inteira
/// 1: a trava foi solta. Qualquer outra forma, inclusive o inteiro 0 (a sessão não segura a trava) e o nulo (a conexão
/// não tem banco, ou o nome não existe): "migracao.trava_falhou", com a mensagem fixa "o servidor não soltou a trava".
[[nodiscard]] std::expected<void, nl::base::Erro> respostaDaSoltura(const Linhas& linhas);

} // namespace nl::foundation::sql::detalhe

#endif // NL_FOUNDATION_SQL_PRIVADO_TRAVA_MIGRACAO_H
