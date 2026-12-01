// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura do nome do arquivo da cópia (NL-3.1d, passo 3, assunto: nome; DA-3.1d.9). Aceita só o formato do passo 7, exato:
// copia-AAAAMMDDTHHMMSSZ-<16 hex minúsculos>[-RAAAAMMDDTHHMMSSZ].nlcopia. Qualquer outra coisa devolve vazio.

#include "retencao.h"

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QTime>
#include <QTimeZone>

namespace nl::mid::persistencia {

namespace {

constexpr QByteArrayView kPrefixo{"copia-"};
constexpr QByteArrayView kSufixo{".nlcopia"};
constexpr QByteArrayView kSeparadorDeR{"-R"};
constexpr qsizetype kTamanhoDoInstante = 16;   // AAAAMMDDTHHMMSSZ
constexpr qsizetype kTamanhoDoHex = 16;
constexpr qsizetype kMiolo = kTamanhoDoInstante + 1 + kTamanhoDoHex;   // geração, "-", hex

// Instante AAAAMMDDTHHMMSSZ: data e hora lidas separadas, sem fuso (QDate e QTime não conhecem o fuso da máquina, ressalva A).
// Só data e hora válidas, e escritas de volta no mesmo formato dão o mesmo texto. Monta-se o QDateTime já em UTC.
std::optional<InstanteLocal> lerInstante(QByteArrayView texto)
{
    if (texto.size() != kTamanhoDoInstante || texto[8] != 'T' || texto[15] != 'Z') {
        return std::nullopt;
    }
    const QString dataTexto = QString::fromLatin1(texto.first(8));
    const QString horaTexto = QString::fromLatin1(texto.sliced(9, 6));
    const QDate dia = QDate::fromString(dataTexto, QStringLiteral("yyyyMMdd"));
    const QTime momento = QTime::fromString(horaTexto, QStringLiteral("HHmmss"));
    if (!dia.isValid() || !momento.isValid()) {
        return std::nullopt;
    }
    if (dia.toString(QStringLiteral("yyyyMMdd")) != dataTexto || momento.toString(QStringLiteral("HHmmss")) != horaTexto) {
        return std::nullopt;
    }
    const QDateTime utc(dia, momento, QTimeZone::utc());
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
