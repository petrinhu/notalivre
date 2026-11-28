// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração da cópia e da prova de restauração (NL-3.1c, passo 4, plano 2 e 5.2). Recebe as operações por interface
// (DA-3.1c.12): o adaptador real é do passo 5, e a prova de unidade usa operações falsas. Nenhuma função aqui guarda
// segredo, chave ou senha; o SHA-256 da geração fica só na memória do chamador (DA-3.1c.20).

#ifndef NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H
#define NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H

#include "nl/base/erro.h"
#include "nl/foundation/sql/consulta.h"
#include "nl/foundation/sql/copia_catalogo.h"
#include "nl/foundation/sql/copia_formato.h"
#include "nl/mid/persistencia/arquivo_copia.h"
#include "nl/mid/persistencia/banco_temporario.h"
#include "nl/mid/persistencia/catalogo_copia_produto.h"

#include <QByteArray>
#include <QIODevice>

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

/// Linhas por transação de inserção no temporário: um INSERT por linha, uma transação por página (DA-3.1c.33).
inline constexpr std::size_t kLinhasPorPaginaRestauracao = 500;

/// Trava de servidor: a do migrador, com o mesmo nome (plano 1.5), e a da restauração, `nl_restauro` (DA-3.1c.25).
enum class Trava : unsigned char { BaseDoMigrador, RestauroDoTemporario };

struct IdentidadeDoServidor {
    QByteArray familia;   // "MySQL" ou "MariaDB"
    QByteArray versao;    // resposta de VERSION()
};

/// Cópia gerada: o nome, o tamanho e o SHA-256 de todos os bytes. Fica na memória do processo (DA-3.1c.20).
struct CopiaGerada {
    NomeDaCopia nome;
    qint64 tamanho = 0;
    QByteArray sha256;
};

/// Segunda conexão, presa ao banco reservado pela fábrica. Nenhuma operação dela entra antes da conferência do nome.
class SessaoTemporario {
public:
    virtual ~SessaoTemporario() = default;
    /// SELECT DATABASE() da sessão.
    [[nodiscard]] virtual Resultado<QByteArray> bancoDaSessao() = 0;
    /// Tabela-marca (ddlTabelaDaMarca) e a linha com o valor aleatório de 16 bytes (consultaGravarMarca).
    [[nodiscard]] virtual Resultado<void> criarMarca(const QByteArray& valor) = 0;
    /// migrar(temporário, as N primeiras migrações embutidas). Nunca SQL do arquivo (DA-3.1c.9).
    [[nodiscard]] virtual Resultado<void> migrarAsPrimeiras(std::size_t quantidade) = 0;
    /// Uma transação por página: INSERT literal da entrada, uma linha por vez.
    [[nodiscard]] virtual Resultado<void> inserirPagina(const EntradaDeCopia& entrada, const nl::foundation::sql::Linhas& pagina) = 0;
    /// Atualiza descricao, aplicada_em e sucesso da nl_migracao pela linha da cópia; devolve as linhas afetadas.
    [[nodiscard]] virtual Resultado<qint64> atualizarMigracao(const nl::foundation::sql::Linha& linhaDaCopia) = 0;
    /// Próxima página da tabela no temporário, depois de `aposChave` (vazio na primeira página).
    [[nodiscard]] virtual Resultado<nl::foundation::sql::Linhas> lerPagina(const EntradaDeCopia& entrada,
                                                                           const std::optional<nl::foundation::sql::Linha>& aposChave) = 0;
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

/// Operações que a orquestração recebe: banco real, servidor (banco temporário) e arquivo. A geração não escreve no
/// banco real; a restauração só faz DDL no literal reservado (plano 2.4).
class OperacoesCopia {
public:
    virtual ~OperacoesCopia() = default;

    // Relógio e aleatório, injetados (nome da cópia e valor da tabela-marca).
    [[nodiscard]] virtual std::chrono::system_clock::time_point agora() = 0;
    [[nodiscard]] virtual std::uint64_t aleatorio64() = 0;
    [[nodiscard]] virtual QByteArray aleatorio16() = 0;

    // Banco real.
    [[nodiscard]] virtual Resultado<QByteArray> bancoDaConexaoReal() = 0;   // SELECT DATABASE() da conexão do app
    [[nodiscard]] virtual Resultado<void> travar(Trava trava) = 0;
    [[nodiscard]] virtual Resultado<void> destravar(Trava trava) = 0;
    /// Roda o corpo numa transação de leitura, com o mesmo snapshot para todas as leituras dela (plano 1.5).
    [[nodiscard]] virtual Resultado<void> leituraConsistente(const std::function<Resultado<void>()>& corpo) = 0;
    [[nodiscard]] virtual Resultado<QByteArray> lerIsolamento() = 0;
    [[nodiscard]] virtual Resultado<IdentidadeDoServidor> identidadeDoServidor() = 0;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::BancoDescrito> descreverOrigem() = 0;
    [[nodiscard]] virtual Resultado<std::vector<nl::foundation::sql::LinhaMigracaoBanco>> lerMigracoesOrigem() = 0;
    /// COUNT(*) da tabela, feito antes da primeira página dela (DA-3.1c.6).
    [[nodiscard]] virtual Resultado<qint64> contarLinhas(const EntradaDeCopia& entrada) = 0;
    [[nodiscard]] virtual Resultado<nl::foundation::sql::Linhas> lerPaginaOrigem(
        const EntradaDeCopia& entrada, const std::optional<nl::foundation::sql::Linha>& aposChave) = 0;

    // Servidor: banco reservado e a segunda conexão.
    [[nodiscard]] virtual Resultado<std::optional<TemporarioLido>> lerTemporario() = 0;
    /// DDL literal pela conexão real (CREATE e DROP do reservado; o texto vem de banco_temporario.h).
    [[nodiscard]] virtual Resultado<void> executarDdl(const nl::foundation::sql::Ddl& ddl) = 0;
    [[nodiscard]] virtual Resultado<std::unique_ptr<SessaoTemporario>> abrirSessaoDoTemporario() = 0;

    // Arquivo.
    [[nodiscard]] virtual Resultado<std::unique_ptr<SaidaCopia>> abrirArquivoNovo(const NomeDaCopia& nome) = 0;
    [[nodiscard]] virtual Resultado<std::unique_ptr<LeituraCopia>> abrirArquivoParaLeitura(const NomeDaCopia& nome) = 0;
};

/// Banco temporário restaurado e ainda vivo, para a conferência e o descarte. Só restaurar o constrói.
class BancoDeTrabalho {
public:
    BancoDeTrabalho(BancoDeTrabalho&&) noexcept = default;
    BancoDeTrabalho& operator=(BancoDeTrabalho&&) noexcept = default;
    BancoDeTrabalho(const BancoDeTrabalho&) = delete;
    BancoDeTrabalho& operator=(const BancoDeTrabalho&) = delete;
    ~BancoDeTrabalho() = default;

private:
    explicit BancoDeTrabalho(OperacoesCopia& operacoes) noexcept : operacoes_(&operacoes) {}

    OperacoesCopia* operacoes_;

    friend Resultado<BancoDeTrabalho> restaurar(OperacoesCopia&, const CatalogoDeCopia&, const CopiaGerada&);
    friend Resultado<void> conferir(const BancoDeTrabalho&, const CatalogoDeCopia&, const CopiaGerada&);
    friend Resultado<void> descartar(BancoDeTrabalho&&);
};

/// Gera a cópia: trava da base, leitura consistente (isolamento, completude, COUNT e páginas), publicação do arquivo.
/// Qualquer falha recusa sem arquivo.
[[nodiscard]] Resultado<CopiaGerada> gerarCopia(OperacoesCopia& operacoes, const CatalogoDeCopia& catalogo);

/// Restaura a cópia no banco reservado (plano 2.1, passos a até h). Toda falha descarta o que ela criou.
[[nodiscard]] Resultado<BancoDeTrabalho> restaurar(OperacoesCopia& operacoes, const CatalogoDeCopia& catalogo,
                                                   const CopiaGerada& copia);

/// Confere a restauração (plano 2.2): estrutura pela função pura, e releitura do temporário comparada linha a linha.
[[nodiscard]] Resultado<void> conferir(const BancoDeTrabalho& banco, const CatalogoDeCopia& catalogo,
                                       const CopiaGerada& copia);

/// Apaga o banco reservado e confere que ele sumiu do SCHEMATA.
[[nodiscard]] Resultado<void> descartar(BancoDeTrabalho&& banco);

/// Restaura, confere e descarta, nesta ordem.
[[nodiscard]] Resultado<void> provarRestauracao(OperacoesCopia& operacoes, const CatalogoDeCopia& catalogo,
                                                const CopiaGerada& copia);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_COPIA_SEGURANCA_H
