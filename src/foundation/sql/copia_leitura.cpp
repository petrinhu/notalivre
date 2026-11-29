// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitor incremental da cópia (NL-3.1c, passos 2 e 2b; DA-3.1c.26 e DA-3.1c.33). A conferência do arquivo inteiro vem
// antes, em blocos de kBlocoCopia, e só ela constrói o ArquivoConferido que o leitor aceita: o SHA-256 do corpo confere
// antes de qualquer item ser interpretado. O leitor não guarda mais que um valor por vez: cada leitura de bytes puxa do
// dispositivo em pedidos de no máximo um bloco. O perfil e a forma mais curta são conferidos aqui, no nosso código, e o
// QtCore só aparece nos testes, como oráculo.

#include "nl/foundation/sql/copia_formato.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDate>
#include <QIODevice>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;
using detalhe::kByteNulo;
using detalhe::kMaiorBytes;
using detalhe::kMaiorInteiroNegativo;
using detalhe::kMaiorInteiroPositivo;
using detalhe::kMaiorLista;
using detalhe::kMaiorSimples;
using detalhe::kMaiorTexto;
using detalhe::kSimplesNulo;

Erro formatoInvalido()
{
    return detalhe::erroCopia("copia.formato_invalido", "formato da cópia inválido");
}

Erro arquivoCorrompido()
{
    return detalhe::erroCopia("copia.arquivo_corrompido", "arquivo da cópia corrompido");
}

Erro formatoDesconhecido()
{
    return detalhe::erroCopia("copia.formato_desconhecido", "formato da cópia desconhecido para este app");
}

Erro formatoMaisNovo()
{
    return detalhe::erroCopia("copia.formato_mais_novo", "formato da cópia mais novo que o deste app");
}

Erro contagemDivergente()
{
    return detalhe::erroCopia("copia.contagem_divergente", "quantidade de linhas ou seções fora da declarada");
}

bool iguais(QByteArrayView esquerdo, QByteArrayView direito)
{
    return std::string_view(esquerdo.data(), static_cast<std::size_t>(esquerdo.size()))
        == std::string_view(direito.data(), static_cast<std::size_t>(direito.size()));
}

std::optional<QDate> dataDoTexto(const QByteArray& texto)
{
    if (!detalhe::ehDataTexto(texto)) {
        return std::nullopt;
    }
    const QDate dia(detalhe::numeroEm(texto, 0, 4), detalhe::numeroEm(texto, 5, 2), detalhe::numeroEm(texto, 8, 2));
    if (!dia.isValid()) {
        return std::nullopt;
    }
    return dia;
}

} // namespace

std::expected<ArquivoConferido, Erro> conferirArquivoCopia(QIODevice& arquivo)
{
    if (!arquivo.isOpen() || !arquivo.isReadable()) {
        return std::unexpected(arquivoCorrompido());
    }
    const qint64 tamanho = arquivo.size();
    if (tamanho < kTamanhoRodapeCopia || !arquivo.seek(0)) {
        return std::unexpected(arquivoCorrompido());
    }
    const qint64 corpoTamanho = tamanho - kTamanhoRodapeCopia;
    QCryptographicHash arquivoHash(QCryptographicHash::Sha256);
    QCryptographicHash corpoHash(QCryptographicHash::Sha256);
    QByteArray cauda;   // os últimos 32 bytes vistos: o rodapé, ao fim da passada
    qint64 posicao = 0;
    while (posicao < tamanho) {
        const QByteArray bloco = arquivo.read(std::min<qint64>(kBlocoCopia, tamanho - posicao));
        if (bloco.isEmpty()) {
            return std::unexpected(arquivoCorrompido());
        }
        arquivoHash.addData(bloco);
        const qint64 noCorpo = std::clamp<qint64>(corpoTamanho - posicao, 0, bloco.size());
        corpoHash.addData(QByteArrayView(bloco).first(noCorpo));
        cauda = (cauda + bloco).right(kTamanhoRodapeCopia);
        posicao += bloco.size();
    }
    if (cauda.size() != kTamanhoRodapeCopia || !iguais(corpoHash.result(), cauda)) {
        return std::unexpected(arquivoCorrompido());
    }
    return ArquivoConferido(tamanho, arquivoHash.result());
}

LeitorCopia::LeitorCopia(QIODevice& arquivo, ArquivoConferido conferido)
    : arquivo_(&arquivo), conferido_(std::move(conferido)), corpoTamanho_(conferido_.tamanho() - kTamanhoRodapeCopia)
{
}

std::expected<LeitorCopia, Erro> LeitorCopia::abrir(QIODevice& arquivo, const ArquivoConferido& conferido)
{
    if (!arquivo.isReadable() || !arquivo.seek(0)) {
        return std::unexpected(arquivoCorrompido());
    }
    return LeitorCopia(arquivo, conferido);
}

namespace {

// Lê `quantidade` bytes do dispositivo em pedidos de no máximo um bloco, e põe cada bloco na passada inteira (lidoHash).
// Um pedido curto é arquivo trocado ou truncado depois da conferência, e recusa como corrompido.
std::expected<void, Erro> lerEmBlocos(QIODevice& arquivo, QCryptographicHash& lidoHash, qsizetype quantidade,
                                      QByteArray& saida)
{
    saida.clear();
    while (saida.size() < quantidade) {
        const qsizetype pedido = std::min<qsizetype>(kBlocoCopia, quantidade - saida.size());
        const QByteArray pedaco = arquivo.read(pedido);
        if (pedaco.size() != pedido) {
            return std::unexpected(arquivoCorrompido());
        }
        lidoHash.addData(pedaco);
        saida.append(pedaco);
    }
    return {};
}

} // namespace

// Lê bytes do corpo pelo caminho único lerEmBlocos. Guarda única do fim do corpo (DA-3.1c.34): quantidade além do resto do
// corpo é formato_invalido, antes de ler. Os bytes se juntam bloco a bloco, então a memória cresce com o que o arquivo tem.
// Nunca é chamada com um byte pendente: quem o pendura (proximoEhNulo) o consome antes de pedir mais bytes.
std::expected<void, Erro> LeitorCopia::lerBytes(qsizetype quantidade, QByteArray& saida)
{
    saida.clear();
    if (pendente_) {
        return std::unexpected(formatoInvalido());
    }
    if (quantidade < 0 || quantidade > corpoTamanho_ - consumido_) {
        return std::unexpected(formatoInvalido());
    }
    if (auto lido = lerEmBlocos(*arquivo_, lidoHash_, quantidade, saida); !lido) {
        return std::unexpected(lido.error());
    }
    corpoHash_.addData(saida);
    if (emBloco_) {
        blocoHash_.addData(saida);
    }
    consumido_ += quantidade;
    return {};
}

std::expected<std::uint8_t, Erro> LeitorCopia::lerByte()
{
    if (pendente_) {
        const std::uint8_t byte = *pendente_;
        pendente_.reset();
        return byte;
    }
    QByteArray um;
    if (auto lido = lerBytes(1, um); !lido) {
        return std::unexpected(lido.error());
    }
    return static_cast<std::uint8_t>(um.at(0));
}

std::expected<bool, Erro> LeitorCopia::proximoEhNulo()
{
    if (!pendente_) {
        if (consumido_ >= corpoTamanho_) {
            return false;
        }
        auto byte = lerByte();
        if (!byte) {
            return std::unexpected(byte.error());
        }
        pendente_ = *byte;
    }
    return *pendente_ == kByteNulo;
}

// Cabeçalho do item: recusa tamanho indefinido, valores reservados, simples fora do nulo e toda forma que não seja a mais
// curta do valor (RFC 8949, 4.2.1).
std::expected<std::pair<std::uint8_t, std::uint64_t>, Erro> LeitorCopia::cabecalhoItem()
{
    auto primeiro = lerByte();
    if (!primeiro) {
        return std::unexpected(primeiro.error());
    }
    const auto maior = static_cast<std::uint8_t>(*primeiro >> 5);
    const auto info = static_cast<std::uint8_t>(*primeiro & 0x1F);
    if (maior == kMaiorSimples) {
        if (info != kSimplesNulo) {
            return std::unexpected(formatoInvalido());
        }
        return std::pair<std::uint8_t, std::uint64_t>{maior, 0};
    }
    if (info >= 28) {
        return std::unexpected(formatoInvalido());   // 28 a 30 são reservados, 31 é indefinido
    }
    if (info < 24) {
        return std::pair<std::uint8_t, std::uint64_t>{maior, info};
    }
    const qsizetype bytesDoArgumento = info == 24 ? 1 : info == 25 ? 2 : info == 26 ? 4 : 8;
    QByteArray argumento;
    if (auto lido = lerBytes(bytesDoArgumento, argumento); !lido) {
        return std::unexpected(lido.error());
    }
    std::uint64_t valor = 0;
    for (qsizetype i = 0; i < bytesDoArgumento; ++i) {
        valor = (valor << 8) | static_cast<std::uint8_t>(argumento.at(i));
    }
    const std::uint64_t minimo = info == 24 ? 24 : info == 25 ? 0x100 : info == 26 ? 0x10000 : 0x100000000ULL;
    if (valor < minimo) {
        return std::unexpected(formatoInvalido());
    }
    return std::pair<std::uint8_t, std::uint64_t>{maior, valor};
}

std::expected<qint64, Erro> LeitorCopia::inteiro()
{
    auto cab = cabecalhoItem();
    if (!cab) {
        return std::unexpected(cab.error());
    }
    if (cab->second > static_cast<std::uint64_t>(std::numeric_limits<qint64>::max())) {
        return std::unexpected(formatoInvalido());
    }
    const auto magnitude = static_cast<qint64>(cab->second);
    if (cab->first == kMaiorInteiroPositivo) {
        return magnitude;
    }
    if (cab->first == kMaiorInteiroNegativo) {
        return -1 - magnitude;
    }
    return std::unexpected(formatoInvalido());
}

// Texto ou bytes. Tipo e teto são estrutura inválida (formato_invalido, DA-3.1c.28). O comprimento além do corpo não se
// confere aqui: a guarda do fim do corpo fica só em lerBytes(), por onde passa toda leitura (DA-3.1c.34).
std::expected<QByteArray, Erro> LeitorCopia::sequencia(std::uint8_t maior)
{
    auto cab = cabecalhoItem();
    if (!cab) {
        return std::unexpected(cab.error());
    }
    if (cab->first != maior || cab->second > kTetoValorCopia) {
        return std::unexpected(formatoInvalido());
    }
    QByteArray dados;
    if (auto lido = lerBytes(static_cast<qsizetype>(cab->second), dados); !lido) {
        return std::unexpected(lido.error());
    }
    return dados;
}

std::expected<QByteArray, Erro> LeitorCopia::texto()
{
    auto dados = sequencia(kMaiorTexto);
    if (dados && !QByteArrayView(*dados).isValidUtf8()) {
        return std::unexpected(formatoInvalido());
    }
    return dados;
}

// Lista: devolve a quantidade. Cada item ocupa ao menos um byte, então a quantidade não pode passar do resto do corpo.
std::expected<std::uint64_t, Erro> LeitorCopia::lista()
{
    auto cab = cabecalhoItem();
    if (!cab) {
        return std::unexpected(cab.error());
    }
    const auto restante = static_cast<std::uint64_t>(corpoTamanho_ - consumido_);
    if (cab->first != kMaiorLista || cab->second > restante) {
        return std::unexpected(formatoInvalido());
    }
    return cab->second;
}

std::expected<void, Erro> LeitorCopia::nulo()
{
    auto cab = cabecalhoItem();
    if (!cab || cab->first != kMaiorSimples) {
        return std::unexpected(formatoInvalido());
    }
    return {};
}

std::expected<Valor, Erro> LeitorCopia::lerValor(TipoColunaCopia tipo)
{
    auto eNulo = proximoEhNulo();
    if (!eNulo) {
        return std::unexpected(eNulo.error());
    }
    if (*eNulo) {
        if (auto consumido = nulo(); !consumido) {
            return std::unexpected(consumido.error());
        }
        return Valor{Nulo{}};
    }
    switch (tipo) {
    case TipoColunaCopia::Inteiro: {
        auto valor = inteiro();
        if (!valor) {
            return std::unexpected(valor.error());
        }
        return Valor{*valor};
    }
    case TipoColunaCopia::Texto: {
        auto valor = texto();
        if (!valor) {
            return std::unexpected(valor.error());
        }
        return Valor{std::move(*valor)};
    }
    case TipoColunaCopia::Bytes: {
        auto valor = sequencia(kMaiorBytes);
        if (!valor) {
            return std::unexpected(valor.error());
        }
        return Valor{std::move(*valor)};
    }
    case TipoColunaCopia::Data: {
        auto valor = texto();
        if (!valor) {
            return std::unexpected(valor.error());
        }
        const std::optional<QDate> dia = dataDoTexto(*valor);
        if (!dia) {
            return std::unexpected(formatoInvalido());
        }
        return Valor{*dia};
    }
    case TipoColunaCopia::Instante: {
        auto valor = texto();
        if (!valor) {
            return std::unexpected(valor.error());
        }
        if (!detalhe::ehInstanteTexto(*valor)) {
            return std::unexpected(formatoInvalido());
        }
        return Valor{std::move(*valor)};
    }
    }
    return std::unexpected(formatoInvalido());
}

// Cabeçalho do corpo. A marca e a versão vêm antes da quantidade de itens do corpo (DA-3.1c.28): versão acima da do app é
// formato_mais_novo mesmo que o corpo tenha outro número de itens, e versão abaixo de 1 é desconhecida.
std::expected<CabecalhoCopia, Erro> LeitorCopia::cabecalho()
{
    if (cabecalhoLido_) {
        return std::unexpected(formatoInvalido());
    }
    auto corpo = cabecalhoItem();
    if (!corpo) {
        return std::unexpected(corpo.error());
    }
    if (corpo->first != kMaiorLista) {
        return std::unexpected(formatoInvalido());
    }
    const std::uint64_t quantidadeDoCorpo = corpo->second;
    auto marca = texto();
    if (!marca) {
        return std::unexpected(marca.error());
    }
    if (*marca != QByteArray(kMarcaCopia)) {
        return std::unexpected(formatoDesconhecido());
    }
    auto versao = inteiro();
    if (!versao) {
        return std::unexpected(versao.error());
    }
    if (*versao < 1) {
        return std::unexpected(formatoDesconhecido());
    }
    if (*versao > kVersaoFormatoCopia) {
        return std::unexpected(formatoMaisNovo());
    }
    if (quantidadeDoCorpo != 4) {
        return std::unexpected(formatoInvalido());
    }

    // Cabeçalho: [instante, versão do app, família do servidor, versão do servidor, migrações].
    auto quantidade = lista();
    if (!quantidade || *quantidade != 5) {
        return std::unexpected(formatoInvalido());
    }
    CabecalhoCopia cabecalho;
    auto instante = inteiro();
    if (!instante) {
        return std::unexpected(instante.error());
    }
    cabecalho.instanteUtcSegundos = *instante;
    for (QByteArray* campo : {&cabecalho.versaoApp, &cabecalho.familiaServidor, &cabecalho.versaoServidor}) {
        auto valor = texto();
        if (!valor) {
            return std::unexpected(valor.error());
        }
        *campo = std::move(*valor);
    }
    auto migracoes = lista();
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    for (std::uint64_t i = 0; i < *migracoes; ++i) {
        auto par = lista();
        if (!par || *par != 2) {
            return std::unexpected(formatoInvalido());
        }
        auto versaoDaMigracao = inteiro();
        if (!versaoDaMigracao || *versaoDaMigracao < 1 || *versaoDaMigracao > std::numeric_limits<int>::max()) {
            return std::unexpected(formatoInvalido());
        }
        auto checksum = sequencia(kMaiorBytes);
        if (!checksum) {
            return std::unexpected(checksum.error());
        }
        if (checksum->size() != kTamanhoChecksumMigracao) {
            return std::unexpected(formatoInvalido());
        }
        cabecalho.migracoes.push_back(MigracaoCopia{static_cast<int>(*versaoDaMigracao), std::move(*checksum)});
    }

    // Quantidade de seções: o último item do corpo antes das seções.
    auto secoes = lista();
    if (!secoes) {
        return std::unexpected(secoes.error());
    }
    secoesRestantes_ = *secoes;
    cabecalhoLido_ = true;
    return cabecalho;
}

std::expected<std::optional<SecaoLida>, Erro> LeitorCopia::proximaSecao()
{
    if (!cabecalhoLido_ || secaoAtual_) {
        return std::unexpected(formatoInvalido());
    }
    if (secoesRestantes_ == 0) {
        return std::optional<SecaoLida>{};
    }
    // Seção: [nome, colunas, linhas, rodapé]. O bloco de linhas começa na lista de linhas e acaba no rodapé.
    auto quantidade = lista();
    if (!quantidade || *quantidade != 4) {
        return std::unexpected(formatoInvalido());
    }
    auto nome = texto();
    if (!nome) {
        return std::unexpected(nome.error());
    }
    auto numeroDeColunas = lista();
    if (!numeroDeColunas) {
        return std::unexpected(numeroDeColunas.error());
    }
    std::vector<ColunaCopia> colunas;
    for (std::uint64_t i = 0; i < *numeroDeColunas; ++i) {
        auto par = lista();
        if (!par || *par != 2) {
            return std::unexpected(formatoInvalido());
        }
        auto nomeDaColuna = texto();
        if (!nomeDaColuna) {
            return std::unexpected(nomeDaColuna.error());
        }
        auto tipo = inteiro();
        if (!tipo || *tipo < static_cast<qint64>(TipoColunaCopia::Inteiro) || *tipo > static_cast<qint64>(TipoColunaCopia::Instante)) {
            return std::unexpected(formatoInvalido());
        }
        colunas.push_back(ColunaCopia{std::move(*nomeDaColuna), static_cast<TipoColunaCopia>(*tipo)});
    }
    blocoHash_.reset();
    emBloco_ = true;
    auto linhas = lista();
    if (!linhas) {
        emBloco_ = false;
        return std::unexpected(linhas.error());
    }
    SecaoLida secao{std::move(*nome), std::move(colunas), static_cast<qint64>(*linhas)};
    secaoAtual_ = secao;
    linhasLidas_ = 0;
    return std::optional<SecaoLida>{std::move(secao)};
}

std::expected<std::optional<Linha>, Erro> LeitorCopia::proximaLinha()
{
    if (!secaoAtual_) {
        return std::unexpected(formatoInvalido());
    }
    if (linhasLidas_ >= secaoAtual_->quantidadeLinhas) {
        return std::optional<Linha>{};
    }
    auto tamanho = lista();
    if (!tamanho || *tamanho != secaoAtual_->colunas.size()) {
        return std::unexpected(formatoInvalido());
    }
    // A linha nasce com uma posição por coluna, e cada valor entra por atribuição no índice. Sem append: o aviso de
    // maybe-uninitialized do GCC 15 (job flatpak, -O3, log 46190165551) aponta para o temporário de
    // QGenericArrayOps::Inserter::insertOne, que só o append e o emplace criam. Esta forma não chama nenhum dos dois;
    // a prova é do CI, porque o GCC 16 local não reproduz o aviso.
    const auto colunas = secaoAtual_->colunas.size();
    Linha linha;
    linha.resize(static_cast<qsizetype>(colunas));
    for (std::size_t i = 0; i < colunas; ++i) {
        auto valor = lerValor(secaoAtual_->colunas[i].tipo);
        if (!valor) {
            return std::unexpected(valor.error());
        }
        linha[static_cast<qsizetype>(i)] = std::move(*valor);
    }
    ++linhasLidas_;
    return std::optional<Linha>{std::move(linha)};
}

// Rodapé da seção: [contagem, SHA-256 do bloco de linhas]. Divergência aqui é integridade (arquivo corrompido).
std::expected<void, Erro> LeitorCopia::fecharSecao()
{
    if (!secaoAtual_ || linhasLidas_ != secaoAtual_->quantidadeLinhas) {
        return std::unexpected(contagemDivergente());
    }
    const QByteArray shaDoBloco = blocoHash_.result();
    emBloco_ = false;
    auto quantidade = lista();
    if (!quantidade || *quantidade != 2) {
        return std::unexpected(formatoInvalido());
    }
    auto contagem = inteiro();
    if (!contagem) {
        return std::unexpected(contagem.error());
    }
    auto sha = sequencia(kMaiorBytes);
    if (!sha) {
        return std::unexpected(sha.error());
    }
    if (*contagem != linhasLidas_ || !iguais(shaDoBloco, *sha)) {
        return std::unexpected(arquivoCorrompido());
    }
    secaoAtual_.reset();
    --secoesRestantes_;
    return {};
}

// Fechamento do corpo (DA-3.1c.40). O rodapé é lido pelo mesmo caminho do corpo, então entra na passada inteira; nada
// pode sobrar depois dele; o SHA-256 do corpo consumido confere com o rodapé. Devolve o SHA-256 de todos os bytes lidos
// na passada, e não o da conferência de abrir: é isso que a orquestração compara com o valor da memória.
std::expected<QByteArray, Erro> LeitorCopia::fechar()
{
    if (secaoAtual_ || secoesRestantes_ != 0 || !cabecalhoLido_) {
        return std::unexpected(formatoInvalido());
    }
    if (consumido_ != corpoTamanho_ || pendente_) {
        return std::unexpected(formatoInvalido());
    }
    if (!arquivo_->seek(corpoTamanho_)) {
        return std::unexpected(arquivoCorrompido());
    }
    QByteArray rodape;
    if (auto lido = lerEmBlocos(*arquivo_, lidoHash_, kTamanhoRodapeCopia, rodape); !lido) {
        return std::unexpected(lido.error());
    }
    if (!arquivo_->atEnd()) {
        return std::unexpected(arquivoCorrompido());
    }
    if (!iguais(corpoHash_.result(), rodape)) {
        return std::unexpected(arquivoCorrompido());
    }
    return lidoHash_.result();
}

} // namespace nl::foundation::sql
