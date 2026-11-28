// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Escrita da cópia (NL-3.1c, passo 2): corpo CBOR do perfil, rodapé de SHA-256 do corpo e SHA-256 do arquivo inteiro.
// Pura: não toca arquivo nem servidor. Cada item sai na forma mais curta, o que o leitor exige (DA-3.1c.22).

#include "nl/foundation/sql/copia_formato.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDate>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <utility>
#include <variant>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;
using detalhe::anexarCabecalhoCbor;
using detalhe::kByteNulo;
using detalhe::kMaiorBytes;
using detalhe::kMaiorInteiroNegativo;
using detalhe::kMaiorInteiroPositivo;
using detalhe::kMaiorLista;
using detalhe::kMaiorTexto;

Erro formatoInvalido()
{
    return detalhe::erroCopia("copia.formato_invalido", "formato da cópia inválido");
}

void anexarInteiro(QByteArray& saida, qint64 valor)
{
    if (valor >= 0) {
        anexarCabecalhoCbor(saida, kMaiorInteiroPositivo, static_cast<std::uint64_t>(valor));
    } else {
        // -1 - valor é o argumento do item negativo; -(valor + 1) não estoura para nenhum qint64 negativo.
        anexarCabecalhoCbor(saida, kMaiorInteiroNegativo, static_cast<std::uint64_t>(-(valor + 1)));
    }
}

std::expected<void, Erro> anexarComprimento(QByteArray& saida, std::uint8_t maior, QByteArrayView dados)
{
    if (static_cast<std::size_t>(dados.size()) > kTetoValorCopia) {
        return std::unexpected(formatoInvalido());
    }
    anexarCabecalhoCbor(saida, maior, static_cast<std::uint64_t>(dados.size()));
    saida.append(dados.data(), dados.size());
    return {};
}

std::expected<void, Erro> anexarTexto(QByteArray& saida, QByteArrayView texto)
{
    if (!texto.isValidUtf8()) {
        return std::unexpected(formatoInvalido());
    }
    return anexarComprimento(saida, kMaiorTexto, texto);
}

std::expected<void, Erro> anexarBytes(QByteArray& saida, QByteArrayView dados)
{
    return anexarComprimento(saida, kMaiorBytes, dados);
}

QByteArray digitos(int valor, qsizetype largura)
{
    const QByteArray numero = QByteArray::number(valor);
    const qsizetype faltam = largura - numero.size();
    return (faltam > 0 ? QByteArray(faltam, '0') : QByteArray()) + numero;
}

bool diaGravavel(QDate dia)
{
    return dia.isValid() && dia.year() >= 1 && dia.year() <= 9999;
}

// Valor de um tipo: a forma do texto da data e do instante é a mesma que o leitor exige.
std::expected<void, Erro> anexarValor(QByteArray& saida, const Valor& valor, TipoColunaCopia tipo)
{
    if (std::holds_alternative<Nulo>(valor)) {
        saida.append(static_cast<char>(kByteNulo));
        return {};
    }
    switch (tipo) {
    case TipoColunaCopia::Inteiro:
        if (const auto* inteiro = std::get_if<qint64>(&valor)) {
            anexarInteiro(saida, *inteiro);
            return {};
        }
        break;
    case TipoColunaCopia::Texto:
        if (const auto* texto = std::get_if<QByteArray>(&valor)) {
            return anexarTexto(saida, *texto);
        }
        break;
    case TipoColunaCopia::Bytes:
        if (const auto* dados = std::get_if<QByteArray>(&valor)) {
            return anexarBytes(saida, *dados);
        }
        break;
    case TipoColunaCopia::Data:
        if (const auto* dia = std::get_if<QDate>(&valor); dia != nullptr && diaGravavel(*dia)) {
            const QByteArray texto = digitos(dia->year(), 4) + "-" + digitos(dia->month(), 2) + "-" + digitos(dia->day(), 2);
            return anexarTexto(saida, texto);
        }
        break;
    case TipoColunaCopia::Instante:
        if (const auto* instante = std::get_if<QByteArray>(&valor); instante != nullptr && detalhe::ehInstanteTexto(*instante)) {
            return anexarTexto(saida, *instante);
        }
        break;
    }
    return std::unexpected(formatoInvalido());
}

// Linhas da seção: uma lista com a quantidade e, em cada linha, uma lista com um valor por coluna.
std::expected<void, Erro> anexarLinhas(QByteArray& saida, const SecaoTabelaCopia& secao)
{
    anexarCabecalhoCbor(saida, kMaiorLista, static_cast<std::uint64_t>(secao.linhas.size()));
    for (const Linha& linha : secao.linhas) {
        if (static_cast<std::size_t>(linha.size()) != secao.colunas.size()) {
            return std::unexpected(formatoInvalido());
        }
        anexarCabecalhoCbor(saida, kMaiorLista, static_cast<std::uint64_t>(linha.size()));
        for (std::size_t coluna = 0; coluna < secao.colunas.size(); ++coluna) {
            const auto escrito = anexarValor(saida, linha.at(static_cast<qsizetype>(coluna)), secao.colunas[coluna].tipo);
            if (!escrito) {
                return std::unexpected(escrito.error());
            }
        }
    }
    return {};
}

// Seção: [nome, colunas, linhas, rodapé]. O rodapé é [contagem, SHA-256 do bloco de linhas], e o hash cobre só esse bloco.
std::expected<void, Erro> anexarSecao(QByteArray& saida, const SecaoTabelaCopia& secao)
{
    anexarCabecalhoCbor(saida, kMaiorLista, 4);
    const auto nome = anexarTexto(saida, secao.nome);
    if (!nome) {
        return std::unexpected(nome.error());
    }

    anexarCabecalhoCbor(saida, kMaiorLista, static_cast<std::uint64_t>(secao.colunas.size()));
    for (const ColunaCopia& coluna : secao.colunas) {
        anexarCabecalhoCbor(saida, kMaiorLista, 2);
        const auto nomeDaColuna = anexarTexto(saida, coluna.nome);
        if (!nomeDaColuna) {
            return std::unexpected(nomeDaColuna.error());
        }
        anexarInteiro(saida, static_cast<qint64>(coluna.tipo));
    }

    QByteArray bloco;
    const auto linhas = anexarLinhas(bloco, secao);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    saida.append(bloco);

    anexarCabecalhoCbor(saida, kMaiorLista, 2);
    anexarInteiro(saida, static_cast<qint64>(secao.linhas.size()));
    return anexarBytes(saida, QCryptographicHash::hash(bloco, QCryptographicHash::Sha256));
}

// Cabeçalho: [instante, versão do app, família do servidor, versão do servidor, migrações].
std::expected<void, Erro> anexarCabecalho(QByteArray& saida, const CabecalhoCopia& cabecalho)
{
    anexarCabecalhoCbor(saida, kMaiorLista, 5);
    anexarInteiro(saida, cabecalho.instanteUtcSegundos);
    for (const QByteArray* campo : {&cabecalho.versaoApp, &cabecalho.familiaServidor, &cabecalho.versaoServidor}) {
        const auto escrito = anexarTexto(saida, *campo);
        if (!escrito) {
            return std::unexpected(escrito.error());
        }
    }
    anexarCabecalhoCbor(saida, kMaiorLista, static_cast<std::uint64_t>(cabecalho.migracoes.size()));
    for (const MigracaoCopia& migracao : cabecalho.migracoes) {
        // Versão de 1 em diante, como no catálogo; o leitor recusa o resto (lerMigracoes).
        if (migracao.versao < 1 || migracao.checksum.size() != kTamanhoChecksumMigracao) {
            return std::unexpected(formatoInvalido());
        }
        anexarCabecalhoCbor(saida, kMaiorLista, 2);
        anexarInteiro(saida, migracao.versao);
        const auto checksum = anexarBytes(saida, migracao.checksum);
        if (!checksum) {
            return std::unexpected(checksum.error());
        }
    }
    return {};
}

} // namespace

std::expected<ArquivoCopia, Erro> escreverCopia(const CopiaBanco& copia)
{
    // Corpo: [marca, versão de formato, cabeçalho, seções]. O rodapé é o SHA-256 do corpo, em bytes crus.
    QByteArray corpo;
    anexarCabecalhoCbor(corpo, kMaiorLista, 4);
    const auto marca = anexarTexto(corpo, QByteArray(kMarcaCopia));
    if (!marca) {
        return std::unexpected(marca.error());
    }
    anexarInteiro(corpo, kVersaoFormatoCopia);
    const auto cabecalho = anexarCabecalho(corpo, copia.cabecalho);
    if (!cabecalho) {
        return std::unexpected(cabecalho.error());
    }
    anexarCabecalhoCbor(corpo, kMaiorLista, static_cast<std::uint64_t>(copia.secoes.size()));
    for (const SecaoTabelaCopia& secao : copia.secoes) {
        const auto escrita = anexarSecao(corpo, secao);
        if (!escrita) {
            return std::unexpected(escrita.error());
        }
    }

    QByteArray arquivo = corpo + QCryptographicHash::hash(corpo, QCryptographicHash::Sha256);
    QByteArray sha256 = QCryptographicHash::hash(arquivo, QCryptographicHash::Sha256);
    return ArquivoCopia{std::move(arquivo), std::move(sha256)};
}

} // namespace nl::foundation::sql
