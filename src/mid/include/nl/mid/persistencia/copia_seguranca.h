// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração pública da cópia e da prova de restauração (NL-3.1c, passo 4, DA-3.1c.36 a .43). As interfaces são por
// frente, com no máximo cinco métodos cada: a geração não alcança DDL nem sessão de escrita, e a conferência não alcança
// DDL nem escrita (privilégio mínimo pelo tipo). restaurar e descartar ficam no cabeçalho privado restauracao.h; o banco
// de trabalho só existe dentro de comBancoDeTrabalho. O SHA-256 da geração fica só na memória (DA-3.1c.20).

#ifndef NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H
#define NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"
#include "nl/foundation/sql/parametro.h"
#include "nl/mid/persistencia/arquivo_copia.h"
#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include <QByteArray>
#include <QIODevice>
#include <QString>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace nl::mid::persistencia {

template <typename T>
using Resultado = std::expected<T, nl::base::Erro>;

/// Qual dos dois bancos reservados de trabalho (P6). O nome da Foundation colide com a classe BancoDeTrabalho do Mid.
using BancoReservado = nl::foundation::sql::BancoDeTrabalho;

class BancoDeTrabalho;

/// Linhas por transação de inserção no temporário: uma transação por página (DA-3.1c.33).
inline constexpr std::size_t kLinhasPorPaginaRestauracao = 500;

/// Trava de servidor: a do migrador, com o mesmo nome (plano 1.5), a da restauração, `nl_restauro` (DA-3.1c.25), e a da
/// migração em curso, `nl_migrando_<SHA>` (plano 11 q). Todo `switch` sobre a trava não tem `default` (NL-I.438).
enum class Trava : unsigned char { BaseDoMigrador, RestauroDoTemporario, MigracaoEmCurso };

struct IdentidadeDoServidor {
    QByteArray familia;   // "MySQL" ou "MariaDB"
    QByteArray versao;    // resposta de VERSION()
};

/// Estado do banco reservado como o servidor o devolve: opções do SCHEMATA e as tabelas do information_schema.
struct TemporarioLido {
    QByteArray charset;
    QByteArray collation;
    std::vector<nl::foundation::sql::TabelaBanco> tabelas;
};

/// Cópia gerada: o nome, o tamanho e o SHA-256 de todos os bytes. Fica na memória do processo (DA-3.1c.20).
struct CopiaGerada {
    NomeDaCopia nome;
    qint64 tamanho = 0;
    QByteArray sha256;
};

// ---------------------------------------------------------------------------------------------------------------------
// Frentes (DA-3.1c.36). Cada interface tem no máximo cinco métodos.

/// Relógio e aleatório, injetados.
class FonteDeTempo {
public:
    virtual ~FonteDeTempo() = default;
    [[nodiscard]] virtual std::chrono::system_clock::time_point agora() = 0;
    [[nodiscard]] virtual std::uint64_t aleatorio64() = 0;
    /// Valor da tabela-marca: tem de ter kTamanhoDaMarca bytes (banco_temporario.h).
    [[nodiscard]] virtual QByteArray aleatorio16() = 0;
};

/// Conexão do app com o banco real: identidade, isolamento, travas e o nome do banco da conexão.
class ConexaoDoBancoReal {
public:
    virtual ~ConexaoDoBancoReal() = default;
    [[nodiscard]] virtual Resultado<QByteArray> bancoDaConexaoReal() = 0;   // SELECT DATABASE() da conexão do app
    [[nodiscard]] virtual Resultado<IdentidadeDoServidor> identidadeDoServidor() = 0;
    [[nodiscard]] virtual Resultado<QByteArray> lerIsolamento() = 0;
    [[nodiscard]] virtual Resultado<void> travar(Trava trava) = 0;
    [[nodiscard]] virtual Resultado<void> destravar(Trava trava) = 0;
};

/// Leitura do banco real, sempre dentro de leituraConsistente (uma transação de leitura, plano 1.5).
class LeituraDaOrigem {
public:
    virtual ~LeituraDaOrigem() = default;
    [[nodiscard]] virtual Resultado<void> leituraConsistente(const std::function<Resultado<void>()>& corpo) = 0;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::BancoDescrito> descreverOrigem() = 0;
    [[nodiscard]] virtual Resultado<std::vector<nl::foundation::sql::LinhaMigracaoBanco>> lerMigracoesOrigem() = 0;
    /// COUNT(*) da tabela, feito antes da primeira página dela (DA-3.1c.6).
    [[nodiscard]] virtual Resultado<qint64> contarLinhas(const EntradaDeCopia& entrada) = 0;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::Linhas> lerPaginaOrigem(
        const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave) = 0;
};

/// Segunda conexão só de leitura, presa ao banco reservado (a conferência).
class SessaoDeLeitura {
public:
    virtual ~SessaoDeLeitura() = default;
    [[nodiscard]] virtual Resultado<QByteArray> bancoDaSessao() = 0;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::Linhas> lerPagina(
        const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave) = 0;
};

/// Consulta do banco reservado: o estado dele e uma sessão de leitura.
class ConsultaDoTemporario {
public:
    virtual ~ConsultaDoTemporario() = default;
    [[nodiscard]] virtual Resultado<std::optional<TemporarioLido>> lerTemporario(BancoReservado banco) = 0;
    [[nodiscard]] virtual Resultado<std::unique_ptr<SessaoDeLeitura>> abrirSessaoDeLeitura(BancoReservado banco) = 0;
};

/// Segunda conexão de escrita, presa ao banco reservado pela fábrica. Nenhuma escrita entra antes do nome conferido.
class SessaoDeEscrita {
public:
    virtual ~SessaoDeEscrita() = default;
    [[nodiscard]] virtual Resultado<QByteArray> bancoDaSessao() = 0;
    /// Tabela-marca (ddlTabelaDaMarca) e a linha com o valor aleatório (consultaGravarMarca).
    [[nodiscard]] virtual Resultado<void> criarMarca(const QByteArray& valor) = 0;
    /// migrar(temporário, as N primeiras migrações embutidas). Nunca SQL do arquivo (DA-3.1c.9).
    [[nodiscard]] virtual Resultado<void> migrarAsPrimeiras(std::size_t quantidade) = 0;
    /// Uma transação por página: INSERT literal da entrada, uma linha por vez.
    [[nodiscard]] virtual Resultado<void> inserirPagina(const EntradaDeCopia& entrada,
                                                        const nl::foundation::sql::Linhas& pagina) = 0;
    /// Atualiza descricao, aplicada_em e sucesso da nl_migracao pela linha da cópia; devolve as linhas afetadas.
    [[nodiscard]] virtual Resultado<qint64> atualizarMigracao(const nl::foundation::sql::Linha& linhaDaCopia) = 0;
};

/// DDL literal e a abertura da sessão de escrita. Só a restauração recebe esta interface.
class DdlDoTemporario {
public:
    virtual ~DdlDoTemporario() = default;
    /// DDL literal pela conexão real: o CREATE e o DROP do reservado (banco_temporario.h), e mais nada.
    [[nodiscard]] virtual Resultado<void> executarDdl(const nl::foundation::sql::Ddl& ddl) = 0;
    [[nodiscard]] virtual Resultado<std::unique_ptr<SessaoDeEscrita>> abrirSessaoDeEscrita(BancoReservado banco) = 0;
};

/// Arquivo de cópia nova: as partes entram pelo dispositivo; publicar dá o nome final; sem publicar, descarta.
class SaidaCopia {
public:
    virtual ~SaidaCopia() = default;
    [[nodiscard]] virtual QIODevice& dispositivo() = 0;
    [[nodiscard]] virtual Resultado<void> publicar() = 0;
};

/// Cópia aberta para leitura, com o dispositivo que o leitor consome.
class LeituraCopia {
public:
    virtual ~LeituraCopia() = default;
    [[nodiscard]] virtual QIODevice& dispositivo() = 0;
};

/// Arquivos da cópia: abrir para escrita nova e abrir para leitura.
class ArquivosDaCopia {
public:
    virtual ~ArquivosDaCopia() = default;
    [[nodiscard]] virtual Resultado<std::unique_ptr<SaidaCopia>> abrirArquivoNovo(const NomeDaCopia& nome) = 0;
    [[nodiscard]] virtual Resultado<std::unique_ptr<LeituraCopia>> abrirArquivoParaLeitura(const NomeDaCopia& nome) = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Objetos de parâmetros (DA-3.1c.36): cada operação recebe só as frentes que usa, por referência.

struct OperacoesDaGeracao {
    FonteDeTempo& tempo;
    ConexaoDoBancoReal& conexao;
    LeituraDaOrigem& origem;
    ArquivosDaCopia& arquivos;
};

struct OperacoesDaRestauracao {
    FonteDeTempo& tempo;
    ConexaoDoBancoReal& conexao;
    ConsultaDoTemporario& consulta;
    DdlDoTemporario& ddl;
    ArquivosDaCopia& arquivos;
};

struct OperacoesDaConferencia {
    LeituraDaOrigem& origem;
    ConsultaDoTemporario& consulta;
    ArquivosDaCopia& arquivos;
};

// ---------------------------------------------------------------------------------------------------------------------
// API pública (DA-3.1c.41)

/// Gera a cópia: trava da base, leitura consistente (isolamento, completude, COUNT e páginas), publicação do arquivo
/// depois da transação e da trava. Qualquer falha recusa sem arquivo.
[[nodiscard]] Resultado<CopiaGerada> gerarCopia(OperacoesDaGeracao& operacoes, const CatalogoDeCopia& catalogo);

/// Restaura, roda o corpo e descarta em todo caminho, devolvendo o erro do corpo primeiro e o do descarte depois.
[[nodiscard]] Resultado<void> comBancoDeTrabalho(
    OperacoesDaRestauracao& operacoes, const CatalogoDeCopia& catalogo, const CopiaGerada& copia,
    const std::function<Resultado<void>(BancoDeTrabalho&)>& corpo);

/// Confere a restauração (plano 2.2): estrutura pela função pura, e releitura do temporário linha a linha.
[[nodiscard]] Resultado<void> conferir(const BancoDeTrabalho& banco, OperacoesDaConferencia& operacoes,
                                       const CatalogoDeCopia& catalogo, const CopiaGerada& copia);

/// A prova: o escopo com conferir no corpo.
[[nodiscard]] Resultado<void> provarRestauracao(OperacoesDaRestauracao& operacoes,
                                                OperacoesDaConferencia& conferencia,
                                                const CatalogoDeCopia& catalogo, const CopiaGerada& copia);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H
