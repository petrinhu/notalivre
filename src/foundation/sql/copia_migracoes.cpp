// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo da nl_migracao e conferência do schema da cópia (NL-3.1c, passo 2). Os SQL da entrada são literais do binário (D4):
// a leitura é paginada por versão, com LIMIT no literal, e a gravação tem um ? por coluna.

#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"

#include <algorithm>
#include <cstddef>
#include <expected>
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

std::expected<void, Erro> recusarChaveEstrangeiraNaMigracao(std::span<const Migracao> migracoes)
{
    static_cast<void>(migracoes);   // DA-3.1d.19: o G busca REFERENCES e FOREIGN por palavra inteira
    return std::unexpected(detalhe::erroCopia("copia.nao_implementado", "função da cópia ainda não implementada"));
}

} // namespace nl::foundation::sql
