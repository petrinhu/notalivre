// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Formato da cópia do banco (NL-3.1c, passo 2): regra pura, sem servidor e sem arquivo. O arquivo é o corpo CBOR do perfil
// (RFC 8949, forma determinística) seguido de 32 bytes com o SHA-256 do corpo. Quem lê confere o rodapé antes de qualquer
// parse, e recusa todo item fora do perfil, inclusive o que não está na forma mais curta.

#ifndef NL_FOUNDATION_SQL_COPIA_FORMATO_H
#define NL_FOUNDATION_SQL_COPIA_FORMATO_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/parametro.h"

#include <QByteArray>
#include <QByteArrayView>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace nl::foundation::sql {

inline constexpr int kVersaoFormatoCopia = 1;
inline constexpr qsizetype kTamanhoRodapeCopia = 32;               // SHA-256 do corpo, em bytes crus
inline constexpr qsizetype kTamanhoChecksumMigracao = 32;          // SHA-256 do SQL de cada migração
inline constexpr std::size_t kTetoValorCopia = std::size_t{64} * 1024 * 1024;   // 64 MiB por valor (DA-3.1c.3)
inline constexpr char kMarcaCopia[] = "NLCOPIA";

/// Tipo de uma coluna na cópia. Lista fechada (DA-3.1c.5): o que não está aqui recusa.
enum class TipoColunaCopia : std::uint8_t {
    Inteiro = 1,   // int64 com sinal; no Valor, qint64
    Texto = 2,     // UTF-8 conferido; no Valor, QByteArray
    Bytes = 3,     // bytes crus; no Valor, QByteArray
    Data = 4,      // "AAAA-MM-DD"; no Valor, QDate
    Instante = 5,  // "AAAA-MM-DD HH:MM:SS.ffffff"; no Valor, QByteArray com o texto
};

struct ColunaCopia {
    QByteArray nome;
    TipoColunaCopia tipo = TipoColunaCopia::Inteiro;
};

/// Uma tabela da cópia: nome, colunas na ordem da tabela e as linhas, com um Valor por coluna (Nulo quando é nulo).
struct SecaoTabelaCopia {
    QByteArray nome;
    std::vector<ColunaCopia> colunas;
    Linhas linhas;
};

/// Migração aplicada no banco de origem: versão a partir de 1 e o SHA-256 do SQL (32 bytes).
struct MigracaoCopia {
    int versao = 0;
    QByteArray checksum;
};

struct CabecalhoCopia {
    qint64 instanteUtcSegundos = 0;        // instante da geração, do relógio injetado
    QByteArray versaoApp;
    QByteArray familiaServidor;            // por exemplo "MySQL" ou "MariaDB"
    QByteArray versaoServidor;             // resposta de VERSION()
    std::vector<MigracaoCopia> migracoes;  // o schema da cópia: versões 1..N
};

struct CopiaBanco {
    CabecalhoCopia cabecalho;
    std::vector<SecaoTabelaCopia> secoes;
};

/// Arquivo escrito e o SHA-256 de todos os seus bytes, que a geração guarda só na memória (DA-3.1c.20).
struct ArquivoCopia {
    QByteArray bytes;
    QByteArray sha256;
};

/// Escreve a cópia. Erros: "copia.formato_invalido" (valor de tipo errado, tamanho acima do teto, checksum fora de 32 bytes,
/// data ou instante fora da forma).
[[nodiscard]] std::expected<ArquivoCopia, nl::base::Erro> escreverCopia(const CopiaBanco& copia);

/// Lê e confere o arquivo: primeiro o SHA-256 do corpo, depois o perfil, item a item.
/// Erros: "copia.arquivo_corrompido" (tamanho menor que o rodapé, SHA-256 que não confere, contagem ou SHA-256 de
/// seção que não batem, texto ou bytes com comprimento além do resto do corpo), "copia.formato_desconhecido" (marca ou
/// versão de formato diferente da conhecida, inclusive mais nova), "copia.formato_invalido" (item fora do perfil, teto de
/// 64 MiB por valor, UTF-8 inválido, valor de tipo errado).
[[nodiscard]] std::expected<CopiaBanco, nl::base::Erro> lerCopia(QByteArrayView arquivo);

namespace detalhe {

// Maior tipo do CBOR (RFC 8949, primeiro byte >> 5) usado pelo perfil.
inline constexpr std::uint8_t kMaiorInteiroPositivo = 0;
inline constexpr std::uint8_t kMaiorInteiroNegativo = 1;
inline constexpr std::uint8_t kMaiorBytes = 2;
inline constexpr std::uint8_t kMaiorTexto = 3;
inline constexpr std::uint8_t kMaiorLista = 4;
inline constexpr std::uint8_t kMaiorSimples = 7;
inline constexpr std::uint8_t kSimplesNulo = 22;   // o único item simples do perfil
inline constexpr std::uint8_t kByteNulo = 0xF6;    // (kMaiorSimples << 5) | kSimplesNulo

// Escreve o cabeçalho de um item na forma mais curta (RFC 8949, 4.2.1): valor direto abaixo de 24, depois 1, 2, 4 ou 8
// bytes em big-endian, conforme o menor que cabe.
inline void anexarCabecalhoCbor(QByteArray& saida, std::uint8_t maior, std::uint64_t valor)
{
    const auto base = static_cast<std::uint8_t>(maior << 5);
    const auto anexar = [&saida](std::uint8_t byte) { saida.append(static_cast<char>(byte)); };
    if (valor < 24) {
        anexar(static_cast<std::uint8_t>(base | valor));
        return;
    }
    const int bytesDoValor = valor <= 0xFF ? 1 : valor <= 0xFFFF ? 2 : valor <= 0xFFFFFFFFu ? 4 : 8;
    const std::uint8_t info = bytesDoValor == 1 ? 24 : bytesDoValor == 2 ? 25 : bytesDoValor == 4 ? 26 : 27;
    anexar(static_cast<std::uint8_t>(base | info));
    for (int deslocamento = (bytesDoValor - 1) * 8; deslocamento >= 0; deslocamento -= 8) {
        anexar(static_cast<std::uint8_t>((valor >> deslocamento) & 0xFF));
    }
}

// Forma fixa de data e instante no texto da cópia: só dígitos nas posições de dígito. A validade do dia (mês e dia do
// calendário) fica com QDate, que quem lê confere depois.
inline bool digitosEm(QByteArrayView texto, qsizetype inicio, qsizetype quantidade)
{
    for (qsizetype posicao = inicio; posicao < inicio + quantidade; ++posicao) {
        if (texto[posicao] < '0' || texto[posicao] > '9') {
            return false;
        }
    }
    return true;
}

inline int numeroEm(QByteArrayView texto, qsizetype inicio, qsizetype quantidade)
{
    int valor = 0;
    for (qsizetype posicao = inicio; posicao < inicio + quantidade; ++posicao) {
        valor = valor * 10 + (texto[posicao] - '0');
    }
    return valor;
}

// "AAAA-MM-DD"
inline bool ehDataTexto(QByteArrayView texto)
{
    return texto.size() == 10 && texto[4] == '-' && texto[7] == '-' && digitosEm(texto, 0, 4)
        && digitosEm(texto, 5, 2) && digitosEm(texto, 8, 2);
}

// "AAAA-MM-DD HH:MM:SS.ffffff"
inline bool ehInstanteTexto(QByteArrayView texto)
{
    return texto.size() == 26 && texto[4] == '-' && texto[7] == '-' && texto[10] == ' ' && texto[13] == ':'
        && texto[16] == ':' && texto[19] == '.' && digitosEm(texto, 0, 4) && digitosEm(texto, 5, 2)
        && digitosEm(texto, 8, 2) && digitosEm(texto, 11, 2) && digitosEm(texto, 14, 2)
        && digitosEm(texto, 17, 2) && digitosEm(texto, 20, 6);
}

// Erro de cópia com código estável e mensagem fixa: sem caminho, sem nome de tabela, coluna ou valor (ADR-0005).
inline nl::base::Erro erroCopia(const char* codigo, const char* mensagem)
{
    return nl::base::Erro{codigo, std::nullopt, mensagem};
}

} // namespace detalhe

} // namespace nl::foundation::sql

#endif // NL_FOUNDATION_SQL_COPIA_FORMATO_H
