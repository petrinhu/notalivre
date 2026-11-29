// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Composição pública dos adaptadores reais da cópia (NL-3.1c, passos 5b2 e 5b3, DA-3.1c.58, .60 e .61). A conexão do app, a
// pasta de cópias e a função que abre conexão pelo nome entram por parâmetro; nenhuma senha, chave ou segredo passa por
// aqui (DA-3.1c.2). A função de abrir conexão é montada por quem tem a senha: a cópia só passa o nome do banco.

#ifndef NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H
#define NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H

#include "nl/mid/persistencia/copia_seguranca.h"
#include "nl/mid/persistencia/pasta_copias.h"

#include <nl/base/erro.h>
#include <nl/foundation/sql/executor.h>
#include <nl/foundation/sql/migrador.h>

#include <QByteArrayView>

#include <expected>
#include <functional>
#include <memory>
#include <span>

namespace nl::mid::persistencia {

/// Abre uma conexão nova do app, com a conta do produto, no banco de nome dado. Quem monta a função tem a senha; a cópia
/// só escolhe o nome (DA-3.1c.2 e DA-3.1c.61). Erro dela passa por semTextoDoServidor antes de sair do Mid.
using AbrirConexaoPeloNome =
    std::function<std::expected<nl::foundation::sql::Executor, nl::base::Erro>(QByteArrayView nome)>;

/// Dono dos adaptadores reais. geracao(), restauracao() e conferencia() devolvem referências a eles: o objeto tem de viver
/// enquanto a operação rodar. Sem cópia nem movimento, para as referências não ficarem soltas.
class OperacoesReaisDaCopia {
public:
    OperacoesReaisDaCopia(nl::foundation::sql::Executor& executor, PastaCopias pasta, AbrirConexaoPeloNome abrirConexao,
                          std::span<const nl::foundation::sql::MigracaoEmbutida> migracoes);
    ~OperacoesReaisDaCopia();
    OperacoesReaisDaCopia(const OperacoesReaisDaCopia&) = delete;
    OperacoesReaisDaCopia& operator=(const OperacoesReaisDaCopia&) = delete;
    OperacoesReaisDaCopia(OperacoesReaisDaCopia&&) = delete;
    OperacoesReaisDaCopia& operator=(OperacoesReaisDaCopia&&) = delete;

    [[nodiscard]] OperacoesDaGeracao geracao();
    [[nodiscard]] OperacoesDaRestauracao restauracao();
    [[nodiscard]] OperacoesDaConferencia conferencia();

private:
    struct Adaptadores;
    std::unique_ptr<Adaptadores> adaptadores_;
};

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H
