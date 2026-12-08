// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Comparação de linhas da cópia (NL-3.1d, passo 6a4, emenda 5.5 item 1). Movida de copia_seguranca.cpp, sem mudança de regra.

#include "comparacao_de_linhas.h"

#include <QByteArray>
#include <QDate>

#include <variant>

namespace nl::mid::persistencia {

namespace sql = nl::foundation::sql;

bool valoresIguais(const sql::Valor& esquerda, const sql::Valor& direita)
{
    if (esquerda.index() != direita.index()) {
        return false;
    }
    if (const auto* inteiro = std::get_if<qint64>(&esquerda)) {
        return *inteiro == std::get<qint64>(direita);
    }
    if (const auto* bytes = std::get_if<QByteArray>(&esquerda)) {
        return *bytes == std::get<QByteArray>(direita);
    }
    if (const auto* dia = std::get_if<QDate>(&esquerda)) {
        return *dia == std::get<QDate>(direita);
    }
    return true;   // nulo: os dois são nulos
}

bool linhasIguais(const sql::Linha& esquerda, const sql::Linha& direita)
{
    if (esquerda.size() != direita.size()) {
        return false;
    }
    for (qsizetype i = 0; i < esquerda.size(); ++i) {
        if (!valoresIguais(esquerda.at(i), direita.at(i))) {
            return false;
        }
    }
    return true;
}

} // namespace nl::mid::persistencia
