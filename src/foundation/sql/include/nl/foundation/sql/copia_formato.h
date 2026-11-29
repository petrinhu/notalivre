// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Formato da cópia do banco (NL-3.1c, passos 2 e 2b): regra pura sobre QIODevice, sem servidor e sem arquivo do sistema.
// O arquivo é o corpo CBOR do perfil (RFC 8949, forma determinística) seguido de 32 bytes com o SHA-256 do corpo. Escrita e
// leitura são incrementais (DA-3.1c.33): a linha entra no dispositivo na hora, e o leitor não guarda mais que um bloco.
// Escritor e leitor são próprios (DA-3.1c.26); o QtCore só aparece nos testes, como oráculo.

#ifndef NL_FOUNDATION_SQL_COPIA_FORMATO_H
#define NL_FOUNDATION_SQL_COPIA_FORMATO_H

// QString antes do <string> do erro.h: o GCC 16 acusa sfinae-incomplete quando o QChar vem depois.
#include <QString>
#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QIODevice>

#include "nl/base/erro.h"
#include "nl/foundation/sql/parametro.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nl::foundation::sql {

inline constexpr int kVersaoFormatoCopia = 1;
inline constexpr qsizetype kTamanhoRodapeCopia = 32;               // SHA-256 do corpo, em bytes crus
inline constexpr qsizetype kTamanhoChecksumMigracao = 32;          // SHA-256 do SQL de cada migração
inline constexpr std::size_t kTetoValorCopia = std::size_t{64} * 1024 * 1024;   // 64 MiB por valor (DA-3.1c.3)
inline constexpr qsizetype kBlocoCopia = qsizetype{64} * 1024;     // bloco de leitura e de conferência (DA-3.1c.33)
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

/// Uma tabela da cópia: nome, colunas no começo da seção (DA-3.1c.27) e as linhas, com um Valor por coluna (Nulo quando é nulo).
struct SecaoTabelaCopia {
    QByteArray nome;
    std::vector<ColunaCopia> colunas;
    Linhas linhas;
};

/// Cópia inteira em memória: só para testes e para o modelo de comparação. A cópia de produção não a monta (DA-3.1c.33).
struct CopiaBanco {
    CabecalhoCopia cabecalho;
    std::vector<SecaoTabelaCopia> secoes;
};

/// Arquivo escrito: tamanho e o SHA-256 de todos os bytes, que o chamador guarda só na memória (DA-3.1c.20).
struct ArquivoEscrito {
    qint64 tamanho = 0;
    QByteArray sha256;
};

/// Arquivo cujo SHA-256 do corpo foi conferido contra o rodapé, em passada própria. Só conferirArquivoCopia constrói
/// este tipo, e só o LeitorCopia o aceita: o hash vem antes do parse por construção (DA-3.1c.33).
class ArquivoConferido {
public:
    [[nodiscard]] qint64 tamanho() const noexcept { return tamanho_; }
    [[nodiscard]] const QByteArray& sha256() const noexcept { return sha256_; }

private:
    ArquivoConferido(qint64 tamanho, QByteArray sha256) : tamanho_(tamanho), sha256_(std::move(sha256)) {}
    qint64 tamanho_ = 0;
    QByteArray sha256_;
    friend std::expected<ArquivoConferido, nl::base::Erro> conferirArquivoCopia(QIODevice& arquivo);
};

/// Confere o arquivo inteiro em blocos de kBlocoCopia: SHA-256 de todos os bytes e SHA-256 do corpo contra o rodapé.
/// Erros: "copia.arquivo_corrompido" (tamanho menor que o rodapé, dispositivo que não lê o que diz ter, SHA-256 do corpo
/// que não confere).
[[nodiscard]] std::expected<ArquivoConferido, nl::base::Erro> conferirArquivoCopia(QIODevice& arquivo);

/// Escritor incremental. Cada item vai ao dispositivo na hora; a memória fica em uma linha e no bloco da seção.
/// Erros: "copia.formato_invalido" (valor de tipo errado, tamanho acima do teto, checksum fora de 32 bytes, data ou instante
/// fora da forma, linha com a quantidade errada de colunas), "copia.contagem_divergente" (linha a mais ou a menos na
/// seção, seção a mais ou a menos), "copia.gravacao" (o dispositivo não aceitou todos os bytes).
class EscritorCopia {
public:
    explicit EscritorCopia(QIODevice& destino);

    [[nodiscard]] std::expected<void, nl::base::Erro> iniciar(const CabecalhoCopia& cabecalho,
                                                              std::uint64_t quantidadeSecoes);
    /// quantidadeLinhas vem do COUNT(*) feito antes das páginas: a seção fecha quando chegarem exatamente essas linhas.
    [[nodiscard]] std::expected<void, nl::base::Erro> abrirSecao(QByteArrayView nome,
                                                                 const std::vector<ColunaCopia>& colunas,
                                                                 qint64 quantidadeLinhas);
    [[nodiscard]] std::expected<void, nl::base::Erro> escreverLinha(const Linha& linha);
    [[nodiscard]] std::expected<void, nl::base::Erro> fecharSecao();
    [[nodiscard]] std::expected<ArquivoEscrito, nl::base::Erro> terminar();

private:
    [[nodiscard]] std::expected<void, nl::base::Erro> emitir(const QByteArray& bytes);

    QIODevice* destino_;
    QCryptographicHash corpoHash_{QCryptographicHash::Sha256};
    QCryptographicHash arquivoHash_{QCryptographicHash::Sha256};
    QCryptographicHash blocoHash_{QCryptographicHash::Sha256};
    qint64 escritos_ = 0;
    bool iniciado_ = false;
    bool emSecao_ = false;
    bool emBloco_ = false;
    std::uint64_t secoesRestantes_ = 0;
    std::vector<ColunaCopia> colunas_;
    qint64 quantidadeSecao_ = 0;
    qint64 linhasEscritas_ = 0;
};

/// Uma seção como o leitor a encontra: o nome, as colunas (no começo da seção, DA-3.1c.27) e a quantidade de linhas.
struct SecaoLida {
    QByteArray nome;
    std::vector<ColunaCopia> colunas;
    qint64 quantidadeLinhas = 0;
};

/// Leitor incremental, aberto só a partir de um ArquivoConferido. Lê um item por vez e não guarda mais que um bloco de
/// kBlocoCopia para cada leitura de bytes. Erros: "copia.formato_desconhecido" (marca errada ou versão abaixo de 1),
/// "copia.formato_mais_novo" (versão acima da do app), "copia.formato_invalido" (perfil, comprimento além do corpo, teto,
/// UTF-8, tipo, data ou instante), "copia.arquivo_corrompido" (contagem ou SHA-256 de seção, ou do corpo no fechamento).
class LeitorCopia {
public:
    [[nodiscard]] static std::expected<LeitorCopia, nl::base::Erro> abrir(QIODevice& arquivo,
                                                                          const ArquivoConferido& conferido);
    [[nodiscard]] std::expected<CabecalhoCopia, nl::base::Erro> cabecalho();
    [[nodiscard]] std::expected<std::optional<SecaoLida>, nl::base::Erro> proximaSecao();
    [[nodiscard]] std::expected<std::optional<Linha>, nl::base::Erro> proximaLinha();
    [[nodiscard]] std::expected<void, nl::base::Erro> fecharSecao();
    /// Fecha o corpo: lê o rodapé pelo mesmo caminho do corpo, confere que nada sobra depois dele e que o SHA-256 do corpo
    /// lido confere com o rodapé, e devolve o SHA-256 de todos os bytes que a passada leu (DA-3.1c.40). Não é o da
    /// conferência de abrir: quem compara com o valor da memória compara o que foi consumido de fato.
    [[nodiscard]] std::expected<QByteArray, nl::base::Erro> fechar();

private:
    LeitorCopia(QIODevice& arquivo, ArquivoConferido conferido);

    [[nodiscard]] std::expected<std::uint8_t, nl::base::Erro> lerByte();
    [[nodiscard]] std::expected<void, nl::base::Erro> lerBytes(qsizetype quantidade, QByteArray& saida);
    [[nodiscard]] std::expected<bool, nl::base::Erro> proximoEhNulo();
    [[nodiscard]] std::expected<std::pair<std::uint8_t, std::uint64_t>, nl::base::Erro> cabecalhoItem();
    [[nodiscard]] std::expected<qint64, nl::base::Erro> inteiro();
    [[nodiscard]] std::expected<QByteArray, nl::base::Erro> sequencia(std::uint8_t maior);
    [[nodiscard]] std::expected<QByteArray, nl::base::Erro> texto();
    [[nodiscard]] std::expected<std::uint64_t, nl::base::Erro> lista();
    [[nodiscard]] std::expected<void, nl::base::Erro> nulo();
    [[nodiscard]] std::expected<Valor, nl::base::Erro> lerValor(TipoColunaCopia tipo);

    QIODevice* arquivo_;
    ArquivoConferido conferido_;
    qsizetype corpoTamanho_ = 0;
    qsizetype consumido_ = 0;
    std::optional<std::uint8_t> pendente_;
    QCryptographicHash corpoHash_{QCryptographicHash::Sha256};
    QCryptographicHash lidoHash_{QCryptographicHash::Sha256};   // todos os bytes lidos na passada, corpo e rodapé
    QCryptographicHash blocoHash_{QCryptographicHash::Sha256};
    bool emBloco_ = false;
    bool cabecalhoLido_ = false;
    std::uint64_t secoesRestantes_ = 0;
    std::optional<SecaoLida> secaoAtual_;
    qint64 linhasLidas_ = 0;
};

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

// "AAAA-MM-DD" e "AAAA-MM-DD HH:MM:SS.ffffff": forma fixa, só dígitos nas posições de dígito. A validade do dia fica com
// QDate, que quem lê confere depois.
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

inline bool ehDataTexto(QByteArrayView texto)
{
    return texto.size() == 10 && texto[4] == '-' && texto[7] == '-' && digitosEm(texto, 0, 4)
        && digitosEm(texto, 5, 2) && digitosEm(texto, 8, 2);
}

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
