// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Escritor incremental da cópia (NL-3.1c, passos 2 e 2b; DA-3.1c.33): cada item vai ao dispositivo na hora, e o SHA-256 do
// corpo, do bloco de linhas da seção e do arquivo inteiro é calculado por partes. Cada item sai na forma mais curta, que o
// leitor exige (DA-3.1c.22).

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

Erro contagemDivergente()
{
    return detalhe::erroCopia("copia.contagem_divergente", "quantidade de linhas ou seções diverge da declarada");
}

Erro gravacao()
{
    return detalhe::erroCopia("copia.gravacao", "gravação da cópia não concluída");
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
        // Versão de 1 em diante, como no catálogo; o leitor recusa o resto.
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

// Uma linha: uma lista com um valor por coluna, na ordem da seção.
std::expected<QByteArray, Erro> codificarLinha(const Linha& linha, const std::vector<ColunaCopia>& colunas)
{
    if (static_cast<std::size_t>(linha.size()) != colunas.size()) {
        return std::unexpected(formatoInvalido());
    }
    QByteArray bytes;
    anexarCabecalhoCbor(bytes, kMaiorLista, static_cast<std::uint64_t>(linha.size()));
    for (std::size_t coluna = 0; coluna < colunas.size(); ++coluna) {
        const auto escrito = anexarValor(bytes, linha.at(static_cast<qsizetype>(coluna)), colunas[coluna].tipo);
        if (!escrito) {
            return std::unexpected(escrito.error());
        }
    }
    return bytes;
}

} // namespace

EscritorCopia::EscritorCopia(QIODevice& destino) : destino_(&destino) {}

std::expected<void, Erro> EscritorCopia::emitir(const QByteArray& bytes)
{
    if (destino_->write(bytes.constData(), bytes.size()) != bytes.size()) {
        return std::unexpected(gravacao());
    }
    escritos_ += bytes.size();
    corpoHash_.addData(bytes);
    arquivoHash_.addData(bytes);
    if (emBloco_) {
        blocoHash_.addData(bytes);
    }
    return {};
}

std::expected<void, Erro> EscritorCopia::iniciar(const CabecalhoCopia& cabecalho, std::uint64_t quantidadeSecoes)
{
    if (iniciado_) {
        return std::unexpected(formatoInvalido());
    }
    if (!destino_->isWritable()) {
        return std::unexpected(gravacao());
    }
    // Corpo: [marca, versão de formato, cabeçalho, seções]. A marca e a versão vêm antes da lista de seções (DA-3.1c.28).
    QByteArray inicio;
    anexarCabecalhoCbor(inicio, kMaiorLista, 4);
    if (auto marca = anexarTexto(inicio, QByteArray(kMarcaCopia)); !marca) {
        return std::unexpected(marca.error());
    }
    anexarInteiro(inicio, kVersaoFormatoCopia);
    if (auto escrito = anexarCabecalho(inicio, cabecalho); !escrito) {
        return std::unexpected(escrito.error());
    }
    anexarCabecalhoCbor(inicio, kMaiorLista, quantidadeSecoes);
    if (auto emitido = emitir(inicio); !emitido) {
        return std::unexpected(emitido.error());
    }
    iniciado_ = true;
    secoesRestantes_ = quantidadeSecoes;
    return {};
}

std::expected<void, Erro> EscritorCopia::abrirSecao(QByteArrayView nome, const std::vector<ColunaCopia>& colunas,
                                                    qint64 quantidadeLinhas)
{
    if (!iniciado_ || emSecao_ || secoesRestantes_ == 0 || quantidadeLinhas < 0) {
        return std::unexpected(contagemDivergente());
    }
    // Seção: [nome, colunas, linhas, rodapé]. As colunas vêm no começo, para a seção se descrever sozinha (DA-3.1c.27).
    QByteArray cabecalhoSecao;
    anexarCabecalhoCbor(cabecalhoSecao, kMaiorLista, 4);
    if (auto nomeEscrito = anexarTexto(cabecalhoSecao, nome); !nomeEscrito) {
        return std::unexpected(nomeEscrito.error());
    }
    anexarCabecalhoCbor(cabecalhoSecao, kMaiorLista, static_cast<std::uint64_t>(colunas.size()));
    for (const ColunaCopia& coluna : colunas) {
        anexarCabecalhoCbor(cabecalhoSecao, kMaiorLista, 2);
        if (auto nomeColuna = anexarTexto(cabecalhoSecao, coluna.nome); !nomeColuna) {
            return std::unexpected(nomeColuna.error());
        }
        anexarInteiro(cabecalhoSecao, static_cast<qint64>(coluna.tipo));
    }
    if (auto emitido = emitir(cabecalhoSecao); !emitido) {
        return std::unexpected(emitido.error());
    }

    // O bloco de linhas começa na lista de linhas e acaba no rodapé da seção: o SHA-256 cobre só esse bloco.
    QByteArray cabecalhoLinhas;
    anexarCabecalhoCbor(cabecalhoLinhas, kMaiorLista, static_cast<std::uint64_t>(quantidadeLinhas));
    blocoHash_.reset();
    emBloco_ = true;
    if (auto emitido = emitir(cabecalhoLinhas); !emitido) {
        emBloco_ = false;
        return std::unexpected(emitido.error());
    }
    emSecao_ = true;
    colunas_ = colunas;
    quantidadeSecao_ = quantidadeLinhas;
    linhasEscritas_ = 0;
    return {};
}

std::expected<void, Erro> EscritorCopia::escreverLinha(const Linha& linha)
{
    if (!emSecao_ || linhasEscritas_ >= quantidadeSecao_) {
        return std::unexpected(contagemDivergente());
    }
    auto bytes = codificarLinha(linha, colunas_);
    if (!bytes) {
        return std::unexpected(bytes.error());
    }
    if (auto emitido = emitir(*bytes); !emitido) {
        return std::unexpected(emitido.error());
    }
    ++linhasEscritas_;
    return {};
}

std::expected<void, Erro> EscritorCopia::fecharSecao()
{
    if (!emSecao_ || linhasEscritas_ != quantidadeSecao_) {
        return std::unexpected(contagemDivergente());
    }
    const QByteArray shaDoBloco = blocoHash_.result();
    emBloco_ = false;

    // Rodapé da seção: [contagem, SHA-256 do bloco de linhas].
    QByteArray rodape;
    anexarCabecalhoCbor(rodape, kMaiorLista, 2);
    anexarInteiro(rodape, quantidadeSecao_);
    if (auto sha = anexarBytes(rodape, shaDoBloco); !sha) {
        return std::unexpected(sha.error());
    }
    if (auto emitido = emitir(rodape); !emitido) {
        return std::unexpected(emitido.error());
    }
    emSecao_ = false;
    --secoesRestantes_;
    colunas_.clear();
    return {};
}

std::expected<ArquivoEscrito, Erro> EscritorCopia::terminar()
{
    if (!iniciado_ || emSecao_ || secoesRestantes_ != 0) {
        return std::unexpected(contagemDivergente());
    }
    // O rodapé do arquivo é o SHA-256 do corpo, em bytes crus. Ele entra no arquivo, mas não no hash do corpo.
    const QByteArray rodape = corpoHash_.result();
    if (destino_->write(rodape.constData(), rodape.size()) != rodape.size()) {
        return std::unexpected(gravacao());
    }
    arquivoHash_.addData(rodape);
    escritos_ += rodape.size();
    return ArquivoEscrito{escritos_, arquivoHash_.result()};
}

} // namespace nl::foundation::sql
