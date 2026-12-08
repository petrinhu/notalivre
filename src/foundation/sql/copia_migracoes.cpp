// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo da nl_migracao e conferência do schema da cópia (NL-3.1c, passo 2). Os SQL da entrada são literais do binário (D4):
// a leitura é paginada por versão, com LIMIT no literal, e a gravação tem um ? por coluna.

#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string_view>
#include <vector>

namespace nl::foundation::sql {
namespace {

using nl::base::Erro;

Erro bancoSemSchema()
{
    return detalhe::erroCopia("copia.banco_sem_schema", "banco sem schema de migração para copiar");
}

Erro migracaoInterrompida()
{
    return detalhe::erroCopia("copia.migracao_interrompida", "migração do banco interrompida, a cópia não sai dela");
}

Erro schemaMaisNovo()
{
    return detalhe::erroCopia("copia.schema_mais_novo", "schema do banco mais novo que o catálogo deste app");
}

Erro catalogoDivergente()
{
    return detalhe::erroCopia("copia.catalogo_divergente", "schema do banco diverge do catálogo deste app");
}

Erro chaveEstrangeiraNaMigracao()
{
    return detalhe::erroCopia("copia.chave_estrangeira_na_migracao", "migração com chave estrangeira, que a cópia não leva");
}

// Caractere de palavra SQL: letra ASCII, dígito ou sublinhado.
bool ehCaractereDePalavra(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

char maiusculo(char c)
{
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : c;
}

// Compara o trecho com a palavra sem distinguir maiúsculas. Os dois têm o mesmo tamanho.
bool iguaisSemCaixa(std::string_view trecho, std::string_view palavra)
{
    for (std::size_t i = 0; i < palavra.size(); ++i) {
        if (maiusculo(trecho[i]) != maiusculo(palavra[i])) {
            return false;
        }
    }
    return true;
}

// Verdadeiro se a palavra aparece inteira no texto: a borda antes e a depois não são caractere de palavra.
bool contemPalavra(std::string_view texto, std::string_view palavra)
{
    if (palavra.size() > texto.size()) {
        return false;
    }
    for (std::size_t inicio = 0; inicio + palavra.size() <= texto.size(); ++inicio) {
        if (!iguaisSemCaixa(texto.substr(inicio, palavra.size()), palavra)) {
            continue;
        }
        const std::size_t fim = inicio + palavra.size();
        const bool bordaAntes = inicio == 0 || !ehCaractereDePalavra(texto[inicio - 1]);
        const bool bordaDepois = fim == texto.size() || !ehCaractereDePalavra(texto[fim]);
        if (bordaAntes && bordaDepois) {
            return true;
        }
    }
    return false;
}

} // namespace

const EntradaCatalogo& entradaMigracoes()
{
    static constexpr ColunaCatalogo colunas[] = {
        {"versao", TipoColunaCopia::Inteiro},
        {"descricao", TipoColunaCopia::Texto},
        {"checksum", TipoColunaCopia::Bytes},
        {"aplicada_em", TipoColunaCopia::Instante},
        {"sucesso", TipoColunaCopia::Inteiro},
    };
    static constexpr QByteArrayView chavePrimaria[] = {"versao"};
    static const EntradaCatalogo entrada{
        "nl_migracao",
        colunas,
        chavePrimaria,
        Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                     "FROM nl_migracao ORDER BY versao LIMIT 500"),
        Consulta::de("SELECT versao, descricao, checksum, CAST(aplicada_em AS CHAR(26)), sucesso "
                     "FROM nl_migracao WHERE versao > ? ORDER BY versao LIMIT 500"),
        Consulta::de("INSERT INTO nl_migracao (versao, descricao, checksum, aplicada_em, sucesso) "
                     "VALUES (?, ?, ?, CAST(? AS DATETIME(6)), ?)"),
    };
    return entrada;
}

std::expected<std::vector<MigracaoCopia>, Erro> migracoesDoBanco(const std::vector<LinhaMigracaoBanco>& linhas,
                                                                 const std::vector<Migracao>& catalogo)
{
    if (linhas.empty()) {
        return std::unexpected(bancoSemSchema());
    }
    for (const LinhaMigracaoBanco& linha : linhas) {
        if (linha.sucesso != 1) {
            return std::unexpected(migracaoInterrompida());
        }
    }
    std::vector<LinhaMigracaoBanco> ordenadas = linhas;
    std::sort(ordenadas.begin(), ordenadas.end(),
              [](const LinhaMigracaoBanco& a, const LinhaMigracaoBanco& b) { return a.versao < b.versao; });
    std::vector<MigracaoCopia> copia;
    copia.reserve(ordenadas.size());
    for (const LinhaMigracaoBanco& linha : ordenadas) {
        copia.push_back(MigracaoCopia{linha.versao, linha.checksum});
    }
    const auto conferida = conferirSchemaDaCopia(copia, catalogo);
    if (!conferida) {
        return std::unexpected(conferida.error());
    }
    return copia;
}

std::expected<std::vector<Migracao>, Erro> conferirSchemaDaCopia(const std::vector<MigracaoCopia>& copia,
                                                                 const std::vector<Migracao>& catalogo)
{
    if (copia.empty()) {
        return std::unexpected(bancoSemSchema());
    }
    if (copia.size() > catalogo.size()) {
        return std::unexpected(schemaMaisNovo());
    }
    // O limite é o menor dos dois tamanhos: a conferência fica dentro do catálogo mesmo que a guarda acima saia.
    const std::size_t n = std::min(copia.size(), catalogo.size());
    for (std::size_t i = 0; i < n; ++i) {
        if (copia[i].versao != static_cast<int>(i) + 1 || copia[i].checksum != catalogo[i].checksum) {
            return std::unexpected(catalogoDivergente());
        }
    }
    return std::vector<Migracao>(catalogo.begin(), catalogo.begin() + static_cast<std::ptrdiff_t>(n));
}

// Recusa toda chave estrangeira no SQL das migrações (DA-3.1d.19). A busca é por palavra inteira, sem distinguir maiúsculas:
// a borda antes e a depois da palavra só bloqueiam quando é letra ASCII, dígito ou sublinhado. Byte fora do ASCII conta como
// borda, então a palavra colada a ele é inteira e recusa (lado seguro). Comentário com a palavra também recusa, porque a
// busca não entende SQL; o caso é deliberado e fica declarado aqui.
std::expected<void, Erro> recusarChaveEstrangeiraNaMigracao(std::span<const Migracao> migracoes)
{
    for (const Migracao& migracao : migracoes) {
        if (contemPalavra(detalhe::vista(migracao.sql), "REFERENCES") || contemPalavra(detalhe::vista(migracao.sql), "FOREIGN")) {
            return std::unexpected(chaveEstrangeiraNaMigracao());
        }
    }
    return {};
}

} // namespace nl::foundation::sql
