// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Prazo do anterior e da cópia (NL-3.1d, passo 3, assunto: prazo). Esboço do R: devolve "sai" sem vencimento, de propósito,
// para que as linhas que esperam "fica" caiam aqui em vermelho. O G troca o corpo pelas regras da seção 2.2 da ordem.

#include "retencao.h"

namespace nl::mid::persistencia {

PrazoDoAnterior prazoDoAnterior(InstanteDoServidor troca, ResultadoPosTroca resultado, bool cifradaSaiNoAnterior,
                                EstadoDosCofres cofres, InstanteDoServidor agora)
{
    static_cast<void>(troca);
    static_cast<void>(resultado);
    static_cast<void>(cifradaSaiNoAnterior);
    static_cast<void>(cofres);
    static_cast<void>(agora);
    return PrazoDoAnterior{.sai = true, .vencimento = std::nullopt};
}

PrazoDaCopia prazoDaCopia(QByteArrayView nomeDoArquivo, std::span<const QByteArray> nomesCitados, InstanteLocal agora)
{
    static_cast<void>(nomeDoArquivo);
    static_cast<void>(nomesCitados);
    static_cast<void>(agora);
    return PrazoDaCopia{.sai = true, .vencimento = std::nullopt};
}

} // namespace nl::mid::persistencia
