// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Prazos de retenção do anterior e da cópia (NL-3.1d, passo 3, DA-3.1d.9, .10 e .18). Privado do Mid. Funções puras: os
// instantes chegam como valores (o do servidor vem do UTC_TIMESTAMP() gravado na troca; o local vem do relógio que o
// chamador lê). Nenhuma função lê relógio, arquivo ou banco.

#ifndef NL_MID_PERSISTENCIA_RETENCAO_H
#define NL_MID_PERSISTENCIA_RETENCAO_H

#include <QByteArray>
#include <QByteArrayView>

#include <compare>
#include <cstdint>
#include <optional>
#include <span>

namespace nl::mid::persistencia {

/// Instante lido do servidor (UTC_TIMESTAMP()), em segundos UTC. Só o prazo do anterior o usa (ressalva d do Narciso).
struct InstanteDoServidor {
    qint64 segundosUtc = 0;
    friend auto operator<=>(const InstanteDoServidor&, const InstanteDoServidor&) = default;
};

/// Instante do relógio local, em segundos UTC. Só o arquivo da cópia o usa (geração e R, no nome).
struct InstanteLocal {
    qint64 segundosUtc = 0;
    friend auto operator<=>(const InstanteLocal&, const InstanteLocal&) = default;
};

inline constexpr qint64 kGuardaDoAnteriorSegundos = qint64{48} * 3600;   // DA-3.1d.9
inline constexpr qint64 kGuardaDaCopiaSegundos = qint64{30} * 24 * 3600; // DA-3.1d.9

/// Resultado da conferência pós-troca (DA-3.1d.18, P7). SemResultado: a abertura ainda não conferiu.
enum class ResultadoPosTroca { SemResultado, Aprovada, Retido };

/// Valor que o gancho VersoesDosCofres entrega (DA-3.1d.10). Cofre removido pela NF-28 nunca conta como atrasado
/// (C1 do CLO): quem monta este valor já o deixa de fora.
enum class EstadoDosCofres { EmDia, Atrasado, Indisponivel };

/// Prazo e vencimento (C3 do CLO: o vencimento é a fonte do aviso). Sem vencimento: não há prazo que corra.
struct PrazoDoAnterior {
    bool sai = false;
    std::optional<InstanteDoServidor> vencimento;
};

struct PrazoDaCopia {
    bool sai = false;
    std::optional<InstanteLocal> vencimento;
};

[[nodiscard]] PrazoDoAnterior prazoDoAnterior(InstanteDoServidor troca, ResultadoPosTroca resultado,
                                              bool cifradaSaiNoAnterior, EstadoDosCofres cofres,
                                              InstanteDoServidor agora);

/// Nome da cópia lido: o instante da geração e, se houver, o R (saída do anterior).
struct NomeDaCopiaLido {
    InstanteLocal geracao;
    std::optional<InstanteLocal> saidaDoAnterior;
};

[[nodiscard]] std::optional<NomeDaCopiaLido> lerNomeDaCopia(QByteArrayView nome);

[[nodiscard]] PrazoDaCopia prazoDaCopia(QByteArrayView nomeDoArquivo, std::span<const QByteArray> nomesCitados,
                                        InstanteLocal agora);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_RETENCAO_H
