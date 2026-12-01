// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura do nome do arquivo da cópia (NL-3.1d, passo 3, assunto: nome; DA-3.1d.9). Aceita só o formato do passo 7, exato:
// copia-AAAAMMDDTHHMMSSZ-<16 hex minúsculos>[-RAAAAMMDDTHHMMSSZ].nlcopia. Qualquer outra coisa devolve vazio.

#include "retencao.h"

#include <QDateTime>
#include <QString>
#include <QTimeZone>

namespace nl::mid::persistencia {

namespace {

constexpr QByteArrayView kPrefixo{"copia-"};
constexpr QByteArrayView kSufixo{".nlcopia"};
constexpr QByteArrayView kSeparadorDeR{"-R"};
constexpr qsizetype kTamanhoDoInstante = 16;   // AAAAMMDDTHHMMSSZ
constexpr qsizetype kTamanhoDoHex = 16;
constexpr qsizetype kMiolo = kTamanhoDoInstante + 1 + kTamanhoDoHex;   // geração, "-", hex
constexpr QLatin1StringView kFormato{"yyyyMMdd'T'HHmmss'Z'"};

// Instante AAAAMMDDTHHMMSSZ: só data e hora válidas em UTC, e escrito de volta no mesmo formato dá o mesmo texto.
std::optional<InstanteLocal> lerInstante(QByteArrayView texto)
{
    const QString lido = QString::fromLatin1(texto);
    const QDateTime data = QDateTime::fromString(lido, QString(kFormato));
    if (!data.isValid()) {
        return std::nullopt;
    }
    const QDateTime utc(data.date(), data.time(), QTimeZone::utc());
    if (utc.toString(QString(kFormato)) != lido) {
        return std::nullopt;
    }
    return InstanteLocal{utc.toSecsSinceEpoch()};
}

// Dezesseis hexadecimais minúsculos, e nada mais.
bool ehHexMinusculo(QByteArrayView texto)
{
    if (texto.size() != kTamanhoDoHex) {
        return false;
    }
    for (const char c : texto) {
        const bool digito = c >= '0' && c <= '9';
        const bool letra = c >= 'a' && c <= 'f';
        if (!digito && !letra) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<NomeDaCopiaLido> lerNomeDaCopia(QByteArrayView nome)
{
    if (!nome.startsWith(kPrefixo) || !nome.endsWith(kSufixo)) {
        return std::nullopt;
    }
    const QByteArrayView miolo = nome.sliced(kPrefixo.size(), nome.size() - kPrefixo.size() - kSufixo.size());
    const bool semR = miolo.size() == kMiolo;
    const bool comR = miolo.size() == kMiolo + kSeparadorDeR.size() + kTamanhoDoInstante;
    if (!semR && !comR) {
        return std::nullopt;
    }
    const std::optional<InstanteLocal> geracao = lerInstante(miolo.first(kTamanhoDoInstante));
    if (!geracao || miolo[kTamanhoDoInstante] != '-') {
        return std::nullopt;
    }
    if (!ehHexMinusculo(miolo.sliced(kTamanhoDoInstante + 1, kTamanhoDoHex))) {
        return std::nullopt;
    }
    if (semR) {
        return NomeDaCopiaLido{*geracao, std::nullopt};
    }
    const qsizetype inicioDoR = kMiolo;
    if (miolo.sliced(inicioDoR, kSeparadorDeR.size()) != kSeparadorDeR) {
        return std::nullopt;
    }
    const std::optional<InstanteLocal> saida = lerInstante(miolo.sliced(inicioDoR + kSeparadorDeR.size()));
    if (!saida) {
        return std::nullopt;
    }
    return NomeDaCopiaLido{*geracao, *saida};
}

} // namespace nl::mid::persistencia
