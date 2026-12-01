// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Prazo do anterior e da cópia (NL-3.1d, passo 3, assunto: prazo; DA-3.1d.9, .10 e .18). Funções puras: o instante do
// servidor e o local chegam como valores, e os dois tipos não se convertem um no outro (ressalva d do Narciso).

#include "retencao.h"

namespace nl::mid::persistencia {

namespace {

// Átomo único do vencimento (ordem, seção 2.2): decorrido é agora menos a referência, com sinal; o prazo venceu só com
// decorrido maior ou igual ao prazo. Relógio atrás dá decorrido negativo, e nada vence.
bool venceuPrazo(qint64 agora, qint64 referencia, qint64 prazo)
{
    const qint64 decorrido = agora - referencia;
    return decorrido >= prazo;
}

} // namespace

PrazoDoAnterior prazoDoAnterior(InstanteDoServidor troca, ResultadoPosTroca resultado, bool cifradaSaiNoAnterior,
                                EstadoDosCofres cofres, InstanteDoServidor agora)
{
    // 1. Retido nunca sai (P7); sem resultado espera a conferência pós-troca da abertura.
    if (resultado != ResultadoPosTroca::Aprovada) {
        return PrazoDoAnterior{.sai = false, .vencimento = std::nullopt};
    }
    // 2. Aprovada: o vencimento é a troca mais 48 h.
    const InstanteDoServidor vencimento{troca.segundosUtc + kGuardaDoAnteriorSegundos};
    // 3. Cifrada que sai com cofre que não está em dia: fica, sem vencimento (DA-3.1d.10). Indisponível bloqueia como atrasado.
    if (cifradaSaiNoAnterior && cofres != EstadoDosCofres::EmDia) {
        return PrazoDoAnterior{.sai = false, .vencimento = std::nullopt};
    }
    // 4. Senão, sai se o átomo disser vencido.
    const bool sai = venceuPrazo(agora.segundosUtc, troca.segundosUtc, kGuardaDoAnteriorSegundos);
    return PrazoDoAnterior{.sai = sai, .vencimento = vencimento};
}

PrazoDaCopia prazoDaCopia(QByteArrayView nomeDoArquivo, std::span<const QByteArray> nomesCitados, InstanteLocal agora)
{
    // 1. Nome fora do padrão: fica, sem vencimento. Nunca sai (L-53).
    const std::optional<NomeDaCopiaLido> lido = lerNomeDaCopia(nomeDoArquivo);
    if (!lido) {
        return PrazoDaCopia{.sai = false, .vencimento = std::nullopt};
    }
    // 2. Citada pela marca de um anterior, byte a byte: fica, sem vencimento.
    for (const QByteArray& citado : nomesCitados) {
        if (QByteArrayView(citado) == nomeDoArquivo) {
            return PrazoDaCopia{.sai = false, .vencimento = std::nullopt};
        }
    }
    // 3 e 4. Com R: R mais 30 dias. Sem R: a geração mais 48 h mais 30 dias.
    const bool comR = lido->saidaDoAnterior.has_value();
    const InstanteLocal referencia = comR ? *lido->saidaDoAnterior : lido->geracao;
    const qint64 prazo = comR ? kGuardaDaCopiaSegundos : kGuardaDoAnteriorSegundos + kGuardaDaCopiaSegundos;
    const InstanteLocal vencimento{referencia.segundosUtc + prazo};
    // 5. Sai se o átomo disser vencido.
    const bool sai = venceuPrazo(agora.segundosUtc, referencia.segundosUtc, prazo);
    return PrazoDaCopia{.sai = sai, .vencimento = vencimento};
}

} // namespace nl::mid::persistencia
