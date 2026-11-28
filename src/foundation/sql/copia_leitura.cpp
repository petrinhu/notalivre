// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Leitura da cópia (NL-3.1c, passo 2): confere o SHA-256 do corpo antes de qualquer parse, depois lê item a item. O leitor
// é próprio, escolha do passo 2 e reversível pelo CTO: o QCborStreamReader expõe currentOffset() (qcborstreamreader.h:91),
// mas a pesquisa de 28/11/2026 (plano, seção 0.3) registra que ele não valida o comprimento declarado antes de alocar, e a
// forma mais curta exigiria medir o tamanho de cada item pelo offset seguinte. Isso não foi medido neste Qt instalado. Nenhum
// comprimento vira alocação antes de caber no resto do corpo e no teto de 64 MiB por valor.

#include "nl/foundation/sql/copia_formato.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDate>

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

struct Cabecalho {
    std::uint8_t maior = 0;
    std::uint64_t valor = 0;   // valor do inteiro, comprimento ou quantidade; zero no nulo
};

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
    return detalhe::erroCopia("copia.formato_desconhecido", "formato da cópia desconhecido para esta versão do app");
}

bool iguais(QByteArrayView esquerdo, QByteArrayView direito)
{
    return std::string_view(esquerdo.data(), static_cast<std::size_t>(esquerdo.size()))
        == std::string_view(direito.data(), static_cast<std::size_t>(direito.size()));
}

// Itens do perfil sobre a visão do corpo. Cada função avança a posição só quando devolve sucesso.
class Leitor {
public:
    explicit Leitor(QByteArrayView dados) : dados_(dados) {}

    [[nodiscard]] qsizetype posicao() const noexcept { return posicao_; }
    [[nodiscard]] bool fim() const noexcept { return posicao_ == dados_.size(); }
    [[nodiscard]] QByteArrayView dadosDesde(qsizetype inicio) const { return dados_.sliced(inicio, posicao_ - inicio); }

    // Próximo item é o nulo (0xf6)? Não avança.
    [[nodiscard]] bool proximoEhNulo() const noexcept
    {
        return posicao_ < dados_.size() && static_cast<std::uint8_t>(dados_[posicao_]) == kByteNulo;
    }

    // Cabeçalho do item. Recusa tamanho indefinido, valores reservados, simples fora do nulo, e toda forma que não seja a
    // mais curta do valor (RFC 8949, 4.2.1): o primeiro byte diz o tamanho do argumento, e a conta confere o valor.
    std::expected<Cabecalho, Erro> cabecalho()
    {
        if (posicao_ >= dados_.size()) {
            return std::unexpected(formatoInvalido());
        }
        const auto primeiro = static_cast<std::uint8_t>(dados_[posicao_]);
        ++posicao_;
        const auto maior = static_cast<std::uint8_t>(primeiro >> 5);
        const auto info = static_cast<std::uint8_t>(primeiro & 0x1F);
        if (maior == kMaiorSimples) {
            if (info != kSimplesNulo) {
                return std::unexpected(formatoInvalido());
            }
            return Cabecalho{maior, 0};
        }
        if (info >= 28) {
            return std::unexpected(formatoInvalido());   // 28 a 30 são reservados, 31 é indefinido
        }
        if (info < 24) {
            return Cabecalho{maior, info};
        }
        const qsizetype bytesDoArgumento = info == 24 ? 1 : info == 25 ? 2 : info == 26 ? 4 : 8;
        if (dados_.size() - posicao_ < bytesDoArgumento) {
            return std::unexpected(formatoInvalido());
        }
        std::uint64_t valor = 0;
        for (qsizetype i = 0; i < bytesDoArgumento; ++i) {
            valor = (valor << 8) | static_cast<std::uint8_t>(dados_[posicao_ + i]);
        }
        posicao_ += bytesDoArgumento;
        const std::uint64_t minimo = info == 24 ? 24 : info == 25 ? 0x100 : info == 26 ? 0x10000 : 0x100000000ULL;
        if (valor < minimo) {
            return std::unexpected(formatoInvalido());
        }
        return Cabecalho{maior, valor};
    }

    // Inteiro com sinal: positivo até INT64_MAX, negativo até -2^63. Acima disso, recusa.
    std::expected<qint64, Erro> inteiro()
    {
        const auto cab = cabecalho();
        if (!cab) {
            return std::unexpected(cab.error());
        }
        if (cab->valor > static_cast<std::uint64_t>(std::numeric_limits<qint64>::max())) {
            return std::unexpected(formatoInvalido());
        }
        const auto magnitude = static_cast<qint64>(cab->valor);
        if (cab->maior == kMaiorInteiroPositivo) {
            return magnitude;
        }
        if (cab->maior == kMaiorInteiroNegativo) {
            return -1 - magnitude;
        }
        return std::unexpected(formatoInvalido());
    }

    // Texto ou bytes: tipo certo e teto primeiro (formato inválido); depois, comprimento além do resto do corpo, que é
    // corrupção de registro e tem código próprio (arquivo corrompido), antes de copiar qualquer byte.
    std::expected<QByteArray, Erro> sequencia(std::uint8_t maior)
    {
        const auto cab = cabecalho();
        if (!cab) {
            return std::unexpected(cab.error());
        }
        if (cab->maior != maior || cab->valor > kTetoValorCopia) {
            return std::unexpected(formatoInvalido());
        }
        const auto restante = static_cast<std::uint64_t>(dados_.size() - posicao_);
        if (cab->valor > restante) {
            return std::unexpected(arquivoCorrompido());
        }
        const auto comprimento = static_cast<qsizetype>(cab->valor);
        QByteArray dados(dados_.data() + posicao_, comprimento);
        posicao_ += comprimento;
        return dados;
    }

    std::expected<QByteArray, Erro> bytes()
    {
        return sequencia(kMaiorBytes);
    }

    std::expected<QByteArray, Erro> texto()
    {
        auto dados = sequencia(kMaiorTexto);
        if (dados && !QByteArrayView(*dados).isValidUtf8()) {
            return std::unexpected(formatoInvalido());
        }
        return dados;
    }

    // Lista: devolve a quantidade. Cada item ocupa ao menos um byte, então a quantidade não pode passar do resto.
    std::expected<std::uint64_t, Erro> lista()
    {
        const auto cab = cabecalho();
        if (!cab) {
            return std::unexpected(cab.error());
        }
        const auto restante = static_cast<std::uint64_t>(dados_.size() - posicao_);
        if (cab->maior != kMaiorLista || cab->valor > restante) {
            return std::unexpected(formatoInvalido());
        }
        return cab->valor;
    }

    // Consome o nulo. Chamada só depois de proximoEhNulo().
    std::expected<void, Erro> nulo()
    {
        const auto cab = cabecalho();
        if (!cab || cab->maior != kMaiorSimples) {
            return std::unexpected(formatoInvalido());
        }
        return {};
    }

private:
    QByteArrayView dados_;
    qsizetype posicao_ = 0;
};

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

std::expected<Valor, Erro> lerValor(Leitor& leitor, TipoColunaCopia tipo)
{
    if (leitor.proximoEhNulo()) {
        if (const auto consumido = leitor.nulo(); !consumido) {
            return std::unexpected(consumido.error());
        }
        return Valor{Nulo{}};
    }
    switch (tipo) {
    case TipoColunaCopia::Inteiro: {
        const auto inteiro = leitor.inteiro();
        if (!inteiro) {
            return std::unexpected(inteiro.error());
        }
        return Valor{*inteiro};
    }
    case TipoColunaCopia::Texto: {
        auto texto = leitor.texto();
        if (!texto) {
            return std::unexpected(texto.error());
        }
        return Valor{std::move(*texto)};
    }
    case TipoColunaCopia::Bytes: {
        auto dados = leitor.bytes();
        if (!dados) {
            return std::unexpected(dados.error());
        }
        return Valor{std::move(*dados)};
    }
    case TipoColunaCopia::Data: {
        const auto texto = leitor.texto();
        if (!texto) {
            return std::unexpected(texto.error());
        }
        const std::optional<QDate> dia = dataDoTexto(*texto);
        if (!dia) {
            return std::unexpected(formatoInvalido());
        }
        return Valor{*dia};
    }
    case TipoColunaCopia::Instante: {
        auto texto = leitor.texto();
        if (!texto) {
            return std::unexpected(texto.error());
        }
        if (!detalhe::ehInstanteTexto(*texto)) {
            return std::unexpected(formatoInvalido());
        }
        return Valor{std::move(*texto)};
    }
    }
    return std::unexpected(formatoInvalido());
}

// Colunas: lista de [nome, tipo]. O tipo tem de estar na lista fechada (1 a 5).
std::expected<std::vector<ColunaCopia>, Erro> lerColunas(Leitor& leitor)
{
    const auto quantidade = leitor.lista();
    if (!quantidade) {
        return std::unexpected(quantidade.error());
    }
    std::vector<ColunaCopia> colunas;
    for (std::uint64_t i = 0; i < *quantidade; ++i) {
        const auto par = leitor.lista();
        if (!par || *par != 2) {
            return std::unexpected(formatoInvalido());
        }
        auto nome = leitor.texto();
        if (!nome) {
            return std::unexpected(nome.error());
        }
        const auto tipo = leitor.inteiro();
        if (!tipo || *tipo < static_cast<qint64>(TipoColunaCopia::Inteiro)
            || *tipo > static_cast<qint64>(TipoColunaCopia::Instante)) {
            return std::unexpected(formatoInvalido());
        }
        colunas.push_back(ColunaCopia{std::move(*nome), static_cast<TipoColunaCopia>(*tipo)});
    }
    return colunas;
}

// Linhas: lista de listas, cada uma com um item por coluna. Devolve a quantidade de linhas e as linhas.
std::expected<Linhas, Erro> lerLinhas(Leitor& leitor, const std::vector<ColunaCopia>& colunas)
{
    const auto quantidade = leitor.lista();
    if (!quantidade) {
        return std::unexpected(quantidade.error());
    }
    Linhas linhas;
    for (std::uint64_t i = 0; i < *quantidade; ++i) {
        const auto tamanho = leitor.lista();
        if (!tamanho || *tamanho != colunas.size()) {
            return std::unexpected(formatoInvalido());
        }
        Linha linha;
        for (const ColunaCopia& coluna : colunas) {
            auto valor = lerValor(leitor, coluna.tipo);
            if (!valor) {
                return std::unexpected(valor.error());
            }
            linha.append(std::move(*valor));
        }
        linhas.append(std::move(linha));
    }
    return linhas;
}

// Seção: [nome, colunas, linhas, rodapé]. Confere a contagem e o SHA-256 do bloco de linhas contra o rodapé.
std::expected<SecaoTabelaCopia, Erro> lerSecao(Leitor& leitor)
{
    const auto quantidade = leitor.lista();
    if (!quantidade || *quantidade != 4) {
        return std::unexpected(formatoInvalido());
    }
    auto nome = leitor.texto();
    if (!nome) {
        return std::unexpected(nome.error());
    }
    auto colunas = lerColunas(leitor);
    if (!colunas) {
        return std::unexpected(colunas.error());
    }
    const qsizetype inicioDoBloco = leitor.posicao();
    auto linhas = lerLinhas(leitor, *colunas);
    if (!linhas) {
        return std::unexpected(linhas.error());
    }
    const QByteArray hashDoBloco = QCryptographicHash::hash(leitor.dadosDesde(inicioDoBloco), QCryptographicHash::Sha256);

    const auto rodape = leitor.lista();
    if (!rodape || *rodape != 2) {
        return std::unexpected(formatoInvalido());
    }
    const auto contagem = leitor.inteiro();
    if (!contagem) {
        return std::unexpected(contagem.error());
    }
    auto sha256 = leitor.bytes();
    if (!sha256) {
        return std::unexpected(sha256.error());
    }
    if (*contagem != static_cast<qint64>(linhas->size()) || !iguais(hashDoBloco, *sha256)
        || sha256->size() != kTamanhoRodapeCopia) {
        return std::unexpected(arquivoCorrompido());
    }
    return SecaoTabelaCopia{std::move(*nome), std::move(*colunas), std::move(*linhas)};
}

// Migrações: lista de [versão, checksum]. O checksum tem 32 bytes; a versão cabe em int.
std::expected<std::vector<MigracaoCopia>, Erro> lerMigracoes(Leitor& leitor)
{
    const auto quantidade = leitor.lista();
    if (!quantidade) {
        return std::unexpected(quantidade.error());
    }
    std::vector<MigracaoCopia> migracoes;
    for (std::uint64_t i = 0; i < *quantidade; ++i) {
        const auto par = leitor.lista();
        if (!par || *par != 2) {
            return std::unexpected(formatoInvalido());
        }
        const auto versao = leitor.inteiro();
        if (!versao || *versao < 0 || *versao > std::numeric_limits<int>::max()) {
            return std::unexpected(formatoInvalido());
        }
        auto checksum = leitor.bytes();
        if (!checksum) {
            return std::unexpected(checksum.error());
        }
        if (checksum->size() != kTamanhoChecksumMigracao) {
            return std::unexpected(formatoInvalido());
        }
        migracoes.push_back(MigracaoCopia{static_cast<int>(*versao), std::move(*checksum)});
    }
    return migracoes;
}

// Cabeçalho: [instante, versão do app, família do servidor, versão do servidor, migrações].
std::expected<CabecalhoCopia, Erro> lerCabecalho(Leitor& leitor)
{
    const auto quantidade = leitor.lista();
    if (!quantidade || *quantidade != 5) {
        return std::unexpected(formatoInvalido());
    }
    CabecalhoCopia cabecalho;
    const auto instante = leitor.inteiro();
    if (!instante) {
        return std::unexpected(instante.error());
    }
    cabecalho.instanteUtcSegundos = *instante;
    for (QByteArray* campo : {&cabecalho.versaoApp, &cabecalho.familiaServidor, &cabecalho.versaoServidor}) {
        auto texto = leitor.texto();
        if (!texto) {
            return std::unexpected(texto.error());
        }
        *campo = std::move(*texto);
    }
    auto migracoes = lerMigracoes(leitor);
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    cabecalho.migracoes = std::move(*migracoes);
    return cabecalho;
}

// Corpo: [marca, versão de formato, cabeçalho, seções]. A marca e a versão são conferidas antes do resto do corpo.
std::expected<CopiaBanco, Erro> lerCorpo(Leitor& leitor)
{
    const auto quantidade = leitor.lista();
    if (!quantidade || *quantidade != 4) {
        return std::unexpected(formatoInvalido());
    }
    const auto marca = leitor.texto();
    if (!marca) {
        return std::unexpected(marca.error());
    }
    if (!iguais(*marca, QByteArray(kMarcaCopia))) {
        return std::unexpected(formatoDesconhecido());
    }
    const auto versao = leitor.inteiro();
    if (!versao) {
        return std::unexpected(versao.error());
    }
    if (*versao != kVersaoFormatoCopia) {
        return std::unexpected(formatoDesconhecido());
    }
    auto cabecalho = lerCabecalho(leitor);
    if (!cabecalho) {
        return std::unexpected(cabecalho.error());
    }
    const auto secoes = leitor.lista();
    if (!secoes) {
        return std::unexpected(secoes.error());
    }
    CopiaBanco copia;
    copia.cabecalho = std::move(*cabecalho);
    for (std::uint64_t i = 0; i < *secoes; ++i) {
        auto secao = lerSecao(leitor);
        if (!secao) {
            return std::unexpected(secao.error());
        }
        copia.secoes.push_back(std::move(*secao));
    }
    if (!leitor.fim()) {
        return std::unexpected(formatoInvalido());   // bytes depois da última seção
    }
    return copia;
}

} // namespace

std::expected<CopiaBanco, Erro> lerCopia(QByteArrayView arquivo)
{
    // Primeiro o rodapé: o SHA-256 do corpo tem de conferir antes de qualquer item ser interpretado (M5, M6).
    if (arquivo.size() < kTamanhoRodapeCopia) {
        return std::unexpected(arquivoCorrompido());
    }
    const QByteArrayView corpo = arquivo.first(arquivo.size() - kTamanhoRodapeCopia);
    const QByteArrayView rodape = arquivo.last(kTamanhoRodapeCopia);
    if (!iguais(QCryptographicHash::hash(corpo, QCryptographicHash::Sha256), rodape)) {
        return std::unexpected(arquivoCorrompido());
    }
    Leitor leitor(corpo);
    return lerCorpo(leitor);
}

} // namespace nl::foundation::sql
