// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Catálogo de cópia (NL-3.1c, passo 2): descrição de tabela e entrada fixa por tabela, com os SQL literais do binário (D4).
// Toda função aqui é pura: recebe descrições já lidas do banco e devolve a decisão. Quem lê o information_schema, o
// SELECT de conferência e a trava são do passo 5; nada neste arquivo executa SQL.

#ifndef NL_FOUNDATION_SQL_COPIA_CATALOGO_H
#define NL_FOUNDATION_SQL_COPIA_CATALOGO_H

// QString antes do <string> do erro.h: o GCC 16 acusa sfinae-incomplete quando o QChar vem depois.
#include <QString>
#include <QByteArray>
#include <QByteArrayView>

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_formato.h"
#include "nl/foundation/sql/migracao.h"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace nl::foundation::sql {

namespace detalhe {

// Vista de texto para comparar nomes e SQL por igualdade exata, byte a byte. Não monta texto nenhum.
inline std::string_view vista(QByteArrayView texto) noexcept
{
    return std::string_view(texto.data(), static_cast<std::size_t>(texto.size()));
}

// Resto do texto depois do prefixo, ou vazio se o texto não começa por ele.
inline std::optional<std::string_view> depoisDe(std::string_view texto, std::string_view prefixo) noexcept
{
    if (texto.size() < prefixo.size() || texto.substr(0, prefixo.size()) != prefixo) {
        return std::nullopt;
    }
    return texto.substr(prefixo.size());
}

// Verdadeiro se o nome está na lista, por igualdade exata.
inline bool contemNome(std::span<const QByteArray> nomes, std::string_view nome) noexcept
{
    for (const QByteArray& candidato : nomes) {
        if (vista(candidato) == nome) {
            return true;
        }
    }
    return false;
}

// Erros comuns de catálogo, um texto por código (NF-18): usados por copia_catalogo, copia_versoes e copia_troca.
inline nl::base::Erro versaoForaDoCatalogo()
{
    return erroCopia("copia.versao_fora_do_catalogo", "versão do schema sem entrada no catálogo de cópia");
}

inline nl::base::Erro catalogoInvalido()
{
    return erroCopia("copia.catalogo_invalido", "catálogo de cópia inválido, fora de uma regra de faixa ou de literal");
}

} // namespace detalhe

/// Coluna esperada pelo catálogo, na ordem da tabela. O nome é literal do binário.
struct ColunaCatalogo {
    QByteArrayView nome;
    TipoColunaCopia tipo;
    bool cifrada = false;   // coluna de conteúdo cifrado: não pode sair com cofre atrasado (DA-3.1d.10)
};

/// Entrada fixa de uma tabela. Os SQL são literais (Consulta::de, conferidos na compilação, D4): a primeira página, a
/// seguinte (que recebe o valor da chave da última linha, com um ? por coluna da chave) e o INSERT (um ? por coluna).
/// A faixa de versões do schema em que a tabela existe é inclusiva nos dois lados (DA-3.1d.4).
struct EntradaCatalogo {
    QByteArrayView tabela;
    std::span<const ColunaCatalogo> colunas;
    std::span<const QByteArrayView> chavePrimaria;
    Consulta primeiraPagina;
    Consulta proximaPagina;
    Consulta insercao;
    int versaoInicial = 1;
    int versaoFinal = 2147483647;
};

/// Lado do anterior no banco real: prefixo nl_ant_ (primeiro) ou nl_ant2_ (segundo lugar, P1).
enum class LugarAnterior { Primeiro, Segundo };

/// Banco de trabalho reservado: notalivre_restauro (primeiro) ou notalivre_restauro2 (segundo nome, P6).
enum class BancoDeTrabalho { Primeiro, Segundo };

/// Par de versões (k, N) que o catálogo declara para a troca (DA-3.1d.7).
struct ParVersoes {
    int versaoAnterior = 0;
    int versaoNova = 0;
};

/// Catálogo da versão k: as entradas cuja faixa contém k, na ordem do catálogo (DA-3.1d.4). Função pura.
/// Erros: "copia.versao_fora_do_catalogo" (k menor que 1 ou sem nenhuma entrada).
[[nodiscard]] std::expected<std::vector<EntradaCatalogo>, nl::base::Erro> catalogoDaVersao(
    std::span<const EntradaCatalogo> catalogo, int versao);

/// Valida o catálogo: faixas da mesma tabela não podem se sobrepor, e coluna cifrada não pode sair entre k e k+1, nem
/// com a tabela terminando em k (DA-3.1d.10). Erros: "copia.catalogo_invalido", "copia.coluna_cifrada_removida".
[[nodiscard]] std::expected<void, nl::base::Erro> validarCatalogo(std::span<const EntradaCatalogo> catalogo);

/// Prefixos do anterior no banco real (DA-3.1d.7): nl_ant_ no primeiro lugar e nl_ant2_ no segundo (P1). A marca do lugar
/// é o prefixo mais "marca". O catálogo do produto junta os literais com estes prefixos; a Foundation não monta SQL com eles.
#define NL_PREFIXO_DO_ANTERIOR "nl_ant_"
#define NL_PREFIXO_DO_ANTERIOR2 "nl_ant2_"

/// Nomes do banco de trabalho e da tabela-marca dele (DA-3.1d.7 e P6). Moram no Mid (banco_temporario.h); a Foundation não
/// inclui o Mid (NF-02), então quem chama os passa.
struct NomesDoTrabalho {
    QByteArrayView primeiro;   // nome do banco de trabalho no primeiro par de bancos
    QByteArrayView segundo;    // nome do banco de trabalho no segundo par de bancos
    QByteArrayView marca;      // nome da tabela-marca dentro do banco de trabalho
};

/// Um RENAME TABLE literal do par declarado, por lugar do anterior e banco de trabalho (DA-3.1d.7). O catálogo do produto o
/// escreve, e a Foundation só o busca e o confere (conferirLiteraisDaTroca). Os quatro registros de um par são o que a troca
/// precisa para as duas combinações de lugar e de banco.
struct LiteralDaTroca {
    ParVersoes par;
    LugarAnterior lugar;
    BancoDeTrabalho banco;
    Ddl renomear;
};

/// DROP TABLE literais do anterior da versão k num lugar: as tabelas do catálogo primeiro e a marca por último (DA-3.1d.8 e
/// .9). Há um registro por par declarado e por lugar.
struct LiteraisDoAnterior {
    int versao = 0;
    LugarAnterior lugar = LugarAnterior::Primeiro;
    std::span<const Ddl> apagar;
};

/// Literal do RENAME TABLE do par, no lugar e no banco pedidos. Nenhum SQL é montado em execução: o registro já tem o texto.
/// Erros: "copia.par_fora_do_catalogo" (sem registro para essa combinação).
[[nodiscard]] std::expected<Ddl, nl::base::Erro> literalDaTroca(std::span<const LiteralDaTroca> literais, ParVersoes par,
                                                                LugarAnterior lugar, BancoDeTrabalho banco);

/// DROP TABLE literais do anterior da versão k no lugar pedido, na ordem do registro (tabelas primeiro, marca por último).
/// Erros: "copia.versao_fora_do_catalogo" (sem registro para essa versão e lugar).
[[nodiscard]] std::expected<std::span<const Ddl>, nl::base::Erro> literaisDoDropDoAnterior(
    std::span<const LiteraisDoAnterior> literais, int versao, LugarAnterior lugar);

/// Prova de cobertura dos literais da troca (DA-3.1d.7 e .8), pura e sem SQL montado. Para cada par declarado (k, N) das
/// trocas, com P o prefixo do lugar, B o nome do banco de trabalho do registro, M o nome da tabela-marca e cat(v) o catálogo
/// da versão v: (1) k maior ou igual a 1, k menor que N, e cat(k) e cat(N) sem erro; (2) exatamente quatro registros por par,
/// um por lugar e banco; (3) o renomear começa por "RENAME TABLE " e tem os pedaços "origem TO destino" nesta ordem: cada
/// tabela t de cat(k) como "t TO Pt"; cada u de cat(N) como "B.u TO u"; por último "B.M TO Pmarca"; (4) para cada lugar,
/// exatamente um registro de drops com versão k, cujo apagar é "DROP TABLE Pt" de cada t de cat(k) e por último
/// "DROP TABLE Pmarca"; drops de versão que não é k de nenhum par declarado recusam; (5) a comparação é exata, por pedaço.
/// Erros: "copia.catalogo_invalido" (qualquer regra acima).
[[nodiscard]] std::expected<void, nl::base::Erro> conferirLiteraisDaTroca(std::span<const EntradaCatalogo> catalogo,
                                                                          std::span<const LiteralDaTroca> trocas,
                                                                          std::span<const LiteraisDoAnterior> drops,
                                                                          const NomesDoTrabalho& nomes);

/// Conjunto explícito do anterior conhecido (DA-3.1d.16): as tabelas do catálogo da versão k com o prefixo do lugar,
/// mais a marca. Só vale se a dona da marca for o banco da conexão e se as tabelas do banco forem exatamente esse
/// conjunto. Nunca deduzido só pelo prefixo. Erros: "copia.estrutura_divergente".
[[nodiscard]] std::expected<std::vector<QByteArray>, nl::base::Erro> conjuntoDoAnteriorConhecido(
    QByteArrayView dona, QByteArrayView bancoDaConexao, int versao, LugarAnterior lugar,
    std::span<const QByteArray> tabelasDoBanco, std::span<const EntradaCatalogo> catalogo);

/// Recusa toda chave estrangeira no SQL das migrações: a palavra REFERENCES ou FOREIGN, por palavra inteira e sem
/// distinção de maiúsculas, com ou sem nome (DA-3.1d.19). Comentário com a palavra também recusa. Função pura.
/// Erros: "copia.chave_estrangeira_na_migracao".
[[nodiscard]] std::expected<void, nl::base::Erro> recusarChaveEstrangeiraNaMigracao(std::span<const Migracao> migracoes);

/// Coluna como o information_schema do banco real a descreve (lida pelo passo 5; aqui só o dado).
struct ColunaBanco {
    QByteArray nome;
    QByteArray tipoSql;       // COLUMN_TYPE, por exemplo "int(11)", "varchar(255)", "datetime(6)"
    bool anulavel = false;
    std::optional<QByteArray> padrao;   // nulo quando a coluna não tem padrão; vazio é o padrão de texto vazio
    QByteArray charset;       // vazio quando não é texto
    QByteArray collation;
};

struct IndiceBanco {
    QByteArray nome;
    std::vector<QByteArray> colunas;
    bool unico = false;
    bool primario = false;
};

struct TabelaBanco {
    QByteArray nome;
    bool visao = false;
    bool chaveEstrangeira = false;
    bool autoIncremento = false;
    std::vector<ColunaBanco> colunas;
    std::vector<IndiceBanco> indices;
};

/// Banco real como a cópia o vê. Gatilhos, rotinas e eventos são contagens do banco inteiro.
struct BancoDescrito {
    std::vector<TabelaBanco> tabelas;
    int gatilhos = 0;
    int rotinas = 0;
    int eventos = 0;
};

/// Linha da nl_migracao do banco real (aplicadas e sucesso).
struct LinhaMigracaoBanco {
    int versao = 0;
    QByteArray checksum;
    int sucesso = 0;
};

/// Entrada do catálogo da nl_migracao (copia_migracoes.cpp). A restauração dela confere versão e checksum e grava
/// descricao e aplicada_em da cópia (plano 2.1, passo h).
[[nodiscard]] const EntradaCatalogo& entradaMigracoes();

/// Tipo da cópia de uma coluna do banco. Lista fechada (DA-3.1c.5): inteiro com sinal (TINYINT, SMALLINT, MEDIUMINT, INT, BIGINT), texto utf8mb4 com
/// utf8mb4_bin (VARCHAR e TEXT), bytes (BINARY, VARBINARY, BLOB), DATE e DATETIME(6).
/// Erros: "copia.tipo_nao_suportado".
[[nodiscard]] std::expected<TipoColunaCopia, nl::base::Erro> tipoDaColuna(const ColunaBanco& coluna);

/// Completude exata (DA-3.1c.4 e DA-3.1c.46): recusa o que a cópia não sabe levar e, nas tabelas que sabe, confere colunas
/// (nome, ordem e tipo) e a chave primária. Cada entrada do catálogo tem de ter tabela no banco: a ausente recusa, porque
/// a geração não grava cópia sem a seção de uma tabela que o schema diz ter. Devolve as posições no catálogo das tabelas
/// do banco, em ordem de catálogo (a ordem da restauração).
/// Erros: "copia.objeto_nao_suportado" (visão, gatilho, rotina, evento, chave estrangeira, AUTO_INCREMENT, tabela sem
/// chave primária), "copia.tabela_fora_do_catalogo", "copia.coluna_divergente", "copia.tipo_nao_suportado",
/// "copia.estrutura_divergente" (entrada do catálogo ausente no banco).
/// anteriorConhecido: nomes do anterior conhecido (DA-3.1d.16) a deixar fora da conferência; vazio é o comportamento de hoje.
[[nodiscard]] std::expected<std::vector<std::size_t>, nl::base::Erro> conferirCompletude(
    std::span<const EntradaCatalogo> catalogo, const BancoDescrito& banco,
    std::span<const QByteArray> anteriorConhecido = {});

/// Schema do banco real a partir da nl_migracao: sem linhas recusa, linha com sucesso 0 recusa, e a sequência e os
/// checksums passam pela mesma regra de conferirSchemaDaCopia.
/// Erros: "copia.banco_sem_schema", "copia.migracao_interrompida", e os de conferirSchemaDaCopia.
[[nodiscard]] std::expected<std::vector<MigracaoCopia>, nl::base::Erro> migracoesDoBanco(
    const std::vector<LinhaMigracaoBanco>& linhas, const std::vector<Migracao>& catalogo);

/// Schema da cópia contra o catálogo do binário: N versões de 1 a N, cada checksum igual ao do catálogo. Devolve as N
/// primeiras migrações do catálogo, que são as que a restauração aplica.
/// Erros: "copia.banco_sem_schema" (N igual a 0), "copia.schema_mais_novo" (N maior que o catálogo),
/// "copia.catalogo_divergente" (versão fora da sequência ou checksum diferente).
[[nodiscard]] std::expected<std::vector<Migracao>, nl::base::Erro> conferirSchemaDaCopia(
    const std::vector<MigracaoCopia>& copia, const std::vector<Migracao>& catalogo);

/// Decisão pura sobre o valor lido de @@SESSION.transaction_isolation (ou tx_isolation). Só REPEATABLE-READ e
/// SERIALIZABLE passam (DA-3.1c.19). Erros: "copia.isolamento_inadequado".
[[nodiscard]] std::expected<void, nl::base::Erro> conferirIsolamento(QByteArrayView valor);

/// Consultas que o passo 5 executa para ler o isolamento: a variável nova e a antiga (MariaDB 10.11 e anteriores).
[[nodiscard]] Consulta consultaIsolamentoSessao();
[[nodiscard]] Consulta consultaIsolamentoLegado();

/// Comparação de estrutura (DA-3.1c.24): tabelas (nome e tipo), colunas (nome, tipo, nulidade, padrão, charset, collation e
/// ordem) e índices (nome, colunas, unicidade e chave primária). A tabela de nome igual a tabelaMarca, no temporário, fica
/// fora da comparação. Erros: "copia.estrutura_divergente".
[[nodiscard]] std::expected<void, nl::base::Erro> compararEstrutura(const std::vector<TabelaBanco>& real,
                                                                    const std::vector<TabelaBanco>& temporario,
                                                                    const QByteArray& tabelaMarca,
                                                                    std::span<const QByteArray> anteriorConhecido = {});

} // namespace nl::foundation::sql

#endif // NL_FOUNDATION_SQL_COPIA_CATALOGO_H
