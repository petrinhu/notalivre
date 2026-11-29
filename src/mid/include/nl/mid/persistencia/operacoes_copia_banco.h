// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Composição pública dos adaptadores reais da cópia (NL-3.1c, passo 5b2, DA-3.1c.58 e .60). A conexão do app e a pasta
// de cópias entram por parâmetro; nenhuma senha, chave ou segredo passa por aqui (DA-3.1c.2). Nesta fatia só sai de
// verdade o que a geração chama; a restauração e a conferência ficam em esboço até o passo 5b3.

#ifndef NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H
#define NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H

#include "nl/mid/persistencia/copia_seguranca.h"
#include "nl/mid/persistencia/pasta_copias.h"

#include <memory>

namespace nl::foundation::sql {
class Executor;
}

namespace nl::mid::persistencia {

/// Dono dos adaptadores reais. geracao() devolve referências a eles: o objeto tem de viver enquanto a geração rodar.
/// Sem cópia nem movimento, para as referências não ficarem soltas.
class OperacoesReaisDaCopia {
public:
    OperacoesReaisDaCopia(nl::foundation::sql::Executor& executor, PastaCopias pasta);
    ~OperacoesReaisDaCopia();
    OperacoesReaisDaCopia(const OperacoesReaisDaCopia&) = delete;
    OperacoesReaisDaCopia& operator=(const OperacoesReaisDaCopia&) = delete;
    OperacoesReaisDaCopia(OperacoesReaisDaCopia&&) = delete;
    OperacoesReaisDaCopia& operator=(OperacoesReaisDaCopia&&) = delete;

    [[nodiscard]] OperacoesDaGeracao geracao();

private:
    struct Adaptadores;
    std::unique_ptr<Adaptadores> adaptadores_;
};

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_OPERACOES_COPIA_BANCO_H
