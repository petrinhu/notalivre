// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Orquestração da cópia (NL-3.1c, passo 4, plano 1.5, 2.1, 2.2 e DA-3.1c.36 a .44). A geração lê numa transação e escreve
// por páginas. A restauração faz passadas sobre o arquivo, cada uma reaberta e conferida contra o SHA-256 da memória
// antes do parse. As seções do arquivo são exatamente as do catálogo, na ordem dele (DA-3.1c.42).

#include <nl/mid/persistencia/copia_seguranca.h>

#include "banco_temporario.h"
#include "comparacao_de_linhas.h"
#include "restauracao.h"

#include <nl/foundation/sql/copia_catalogo.h>
#include <nl/foundation/sql/copia_formato.h>

#include <QByteArray>
#include <QByteArrayView>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nl::mid::persistencia {
namespace {

using nl::base::Erro;
using nl::foundation::sql::ColunaCatalogo;
using nl::foundation::sql::ColunaCopia;
using nl::foundation::sql::EntradaCatalogo;
using nl::foundation::sql::LeitorCopia;
using nl::foundation::sql::Linha;
using nl::foundation::sql::Linhas;
using nl::foundation::sql::SecaoLida;
using nl::foundation::sql::Valor;

Erro erro(const char* codigo, const char* mensagem)
{
    return Erro{codigo, std::nullopt, mensagem};
}

Erro erroNomeReservado()
{
    return erro("copia.nome_reservado", "o banco da conexão é o nome reservado da restauração");
}

Erro erroArquivoTrocado()
{
    return erro("copia.arquivo_trocado", "a cópia mudou desde a geração");
}

Erro erroSecoesDivergentes()
{
    return erro("copia.secoes_divergentes", "as seções da cópia não são as do catálogo deste app, na ordem dele");
}

Erro erroColunaDivergente()
{
    return erro("copia.coluna_divergente", "as colunas de uma tabela da cópia não são as do catálogo deste app");
}

Erro erroRestauracaoDivergente()
{
    return erro("copia.restauracao_divergente", "a restauração não reproduz a cópia");
}

Erro erroEstruturaSemTemporario()
{
    return erro("copia.estrutura_divergente", "o banco reservado não existe para a conferência de estrutura");
}

Erro erroMarcaInvalida()
{
    return erro("copia.marca_invalida", "o valor da marca da restauração não tem o tamanho do contrato");
}

std::vector<ColunaCopia> colunasDaEntrada(const EntradaDeCopia& entrada)
{
    std::vector<ColunaCopia> colunas;
    for (const ColunaCatalogo& coluna : entrada.catalogo.colunas) {
        colunas.push_back(ColunaCopia{coluna.nome.toByteArray(), coluna.tipo});
    }
    return colunas;
}

// Seção da cópia e o catálogo, coluna a coluna: nome, tipo e ordem (DA-3.1c.27).
bool colunasConferem(const std::vector<ColunaCopia>& secao, std::span<const ColunaCatalogo> esperadas)
{
    if (secao.size() != esperadas.size()) {
        return false;
    }
    for (std::size_t i = 0; i < secao.size(); ++i) {
        if (QByteArrayView(secao[i].nome) != esperadas[i].nome || secao[i].tipo != esperadas[i].tipo) {
            return false;
        }
    }
    return true;
}

// A seção da posição i tem de ser a entrada i do catálogo (DA-3.1c.42): a mais, repetida, fora de ordem ou de nome
// desconhecido recusa na própria seção, antes das linhas dela.
bool secaoEhDaPosicao(const SecaoLida& secao, const CatalogoDeCopia& catalogo, std::size_t posicao)
{
    return posicao < catalogo.tabelas.size() && QByteArrayView(secao.nome) == catalogo.tabelas[posicao].catalogo.tabela;
}

// Uma passagem pelo arquivo: o dispositivo reaberto e conferido por inteiro contra o SHA-256 da memória antes do parse
// (DA-3.1c.20 e .33). O leitor só nasce daqui, então nenhum byte não conferido é interpretado.
struct Passagem {
    std::unique_ptr<LeituraCopia> arquivo;
    LeitorCopia leitor;
};

// Primeira metade da passagem (NL-3.1d, 6c2, passo 11): abre a cópia, confere o corpo pelo rodapé e compara o SHA-256 com o
// da memória. Uma comparação só no arquivo (âncora do M12); a pré-troca e a passagem da restauração passam por aqui.
struct ConferidaNaPasta {
    std::unique_ptr<LeituraCopia> arquivo;
    nl::foundation::sql::ArquivoConferido conferido;
};

Resultado<ConferidaNaPasta> abrirConferidaNaPasta(ArquivosDaCopia& arquivos, const CopiaGerada& copia)
{
    auto arquivo = arquivos.abrirArquivoParaLeitura(copia.nome);
    if (!arquivo) {
        return std::unexpected(arquivo.error());
    }
    auto conferido = nl::foundation::sql::conferirArquivoCopia((*arquivo)->dispositivo());
    if (!conferido) {
        return std::unexpected(conferido.error());
    }
    if (conferido->sha256() != copia.sha256) {
        return std::unexpected(erroArquivoTrocado());
    }
    return ConferidaNaPasta{std::move(*arquivo), std::move(*conferido)};
}

Resultado<Passagem> abrirPassagem(ArquivosDaCopia& arquivos, const CopiaGerada& copia)
{
    auto aberta = abrirConferidaNaPasta(arquivos, copia);
    if (!aberta) {
        return std::unexpected(aberta.error());
    }
    auto leitor = LeitorCopia::abrir(aberta->arquivo->dispositivo(), aberta->conferido);
    if (!leitor) {
        return std::unexpected(leitor.error());
    }
    return Passagem{std::move(aberta->arquivo), std::move(*leitor)};
}

// Fecha o corpo e confere a identidade: o SHA-256 do que foi lido tem de ser o da memória (plano 2.2, item 1).
Resultado<void> fecharComIdentidade(Passagem& passagem, const CopiaGerada& copia)
{
    auto sha = passagem.leitor.fechar();
    if (!sha) {
        return std::unexpected(sha.error());
    }
    if (*sha != copia.sha256) {
        return std::unexpected(erroArquivoTrocado());
    }
    return {};
}

// ---------------------------------------------------------------------------------------------------------------------
// Geração (plano 1.5)

Resultado<void> escreverSecoes(LeituraDaOrigem& origem, const CatalogoDeCopia& catalogo,
                               const std::vector<std::size_t>& posicoes, nl::foundation::sql::EscritorCopia& escritor)
{
    for (const std::size_t posicao : posicoes) {
        const EntradaDeCopia& entrada = catalogo.tabelas[posicao];
        // COUNT(*) no mesmo snapshot, antes da primeira página (DA-3.1c.6): a seção fecha com essa quantidade.
        auto quantidade = origem.contarLinhas(entrada);
        if (!quantidade) {
            return std::unexpected(quantidade.error());
        }
        if (auto aberta = escritor.abrirSecao(entrada.catalogo.tabela, colunasDaEntrada(entrada), *quantidade); !aberta) {
            return std::unexpected(aberta.error());
        }
        std::optional<Linha> ultima;
        for (;;) {
            auto pagina = origem.lerPaginaOrigem(entrada, ultima);
            if (!pagina) {
                return std::unexpected(pagina.error());
            }
            if (pagina->isEmpty()) {
                break;
            }
            // Cada linha vai ao dispositivo antes da página seguinte ser pedida (DA-3.1c.33).
            for (const Linha& linha : *pagina) {
                if (auto escrita = escritor.escreverLinha(linha); !escrita) {
                    return std::unexpected(escrita.error());
                }
            }
            ultima = pagina->last();
        }
        if (auto fechada = escritor.fecharSecao(); !fechada) {
            return std::unexpected(fechada.error());
        }
    }
    return {};
}

// Uma geração terminada e ainda não publicada: sem publicar, a saída some e nenhum arquivo nasce.
struct GeracaoPendente {
    std::unique_ptr<SaidaCopia> saida;
    NomeDaCopia nome;
    nl::foundation::sql::ArquivoEscrito escrito;
};

Resultado<GeracaoPendente> geracaoNaTransacao(OperacoesDaGeracao& ops, const CatalogoDeCopia& catalogo)
{
    auto isolamento = ops.conexao.lerIsolamento();
    if (!isolamento) {
        return std::unexpected(isolamento.error());
    }
    if (auto conferido = nl::foundation::sql::conferirIsolamento(*isolamento); !conferido) {
        return std::unexpected(conferido.error());
    }
    auto banco = ops.origem.descreverOrigem();
    if (!banco) {
        return std::unexpected(banco.error());
    }
    auto posicoes = nl::foundation::sql::conferirCompletude(entradasDoCatalogo(catalogo), *banco, catalogo.anteriorConhecido);
    if (!posicoes) {
        return std::unexpected(posicoes.error());
    }
    auto linhasDeMigracao = ops.origem.lerMigracoesOrigem();
    if (!linhasDeMigracao) {
        return std::unexpected(linhasDeMigracao.error());
    }
    auto migracoes = nl::foundation::sql::migracoesDoBanco(*linhasDeMigracao, catalogo.migracoes);
    if (!migracoes) {
        return std::unexpected(migracoes.error());
    }
    auto identidade = ops.conexao.identidadeDoServidor();
    if (!identidade) {
        return std::unexpected(identidade.error());
    }

    const auto agora = ops.tempo.agora();
    const NomeDaCopia nome = nomeDaCopia(agora, ops.tempo.aleatorio64());
    auto saida = ops.arquivos.abrirArquivoNovo(nome);
    if (!saida) {
        return std::unexpected(saida.error());
    }

    nl::foundation::sql::CabecalhoCopia cabecalho;
    cabecalho.instanteUtcSegundos = std::chrono::duration_cast<std::chrono::seconds>(agora.time_since_epoch()).count();
    cabecalho.versaoApp = catalogo.versaoDoApp;
    cabecalho.familiaServidor = identidade->familia;
    cabecalho.versaoServidor = identidade->versao;
    cabecalho.migracoes = *migracoes;

    nl::foundation::sql::EscritorCopia escritor((*saida)->dispositivo());
    if (auto iniciada = escritor.iniciar(cabecalho, posicoes->size()); !iniciada) {
        return std::unexpected(iniciada.error());
    }
    if (auto escritas = escreverSecoes(ops.origem, catalogo, *posicoes, escritor); !escritas) {
        return std::unexpected(escritas.error());
    }
    auto escrito = escritor.terminar();
    if (!escrito) {
        return std::unexpected(escrito.error());
    }
    return GeracaoPendente{std::move(*saida), nome, *escrito};
}

// ---------------------------------------------------------------------------------------------------------------------
// Descarte: só o caminho do banco que é nosso (plano 2.3)

Resultado<void> descartarNosso(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl, ConexaoDoBancoReal& conexao,
                               const AlvoDoDescarte& alvo)
{
    auto apagado = apagarTabelasConferido(consulta, ddl, alvo);
    auto soltou = conexao.destravar(Trava::RestauroDoTemporario);
    // Se o apagar e a soltura falham juntos, sai o erro da soltura (NL-3.1d, 6c3d): trava presa na sessão do app bloqueia
    // outra instância, e o desfecho da migração não pode esconder isso atrás do erro do apagar.
    if (!soltou) {
        return std::unexpected(soltou.error());
    }
    if (!apagado) {
        return std::unexpected(apagado.error());
    }
    return {};
}

// Soltura de trava na limpeza que roda com uma exceção em curso (T3, NL-I.442): a soltura roda no seu próprio try, e a
// exceção secundária dela é engolida aqui. A primária segue com `throw;` no chamador.
void soltarTravaSobExcecao(ConexaoDoBancoReal& conexao, Trava trava)
{
    try {
        static_cast<void>(conexao.destravar(trava));
    } catch (...) {
        // Exceção secundária da soltura: não troca a primária.
    }
}

// Descarte do que é nosso no caminho de erro (T3): se o descarte lançar, a trava do restauro sai antes da exceção.
Resultado<void> descartarNossoSeguro(ConsultaDoTemporario& consulta, DdlDoTemporario& ddl, ConexaoDoBancoReal& conexao,
                                     const AlvoDoDescarte& alvo)
{
    try {
        return descartarNosso(consulta, ddl, conexao, alvo);
    } catch (...) {
        soltarTravaSobExcecao(conexao, Trava::RestauroDoTemporario);
        throw;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Restauração (plano 2.1, b a h, sob a trava do restauro; a guarda (a) fica em restaurar, antes das travas)

class Restauracao {
public:
    // `tabelasDoDescarte` é o span já aprovado por tabelasParaDescarte em restaurar (NL-3.1d, 6b1, U4).
    Restauracao(OperacoesDaRestauracao& ops, const CatalogoDeCopia& catalogo, const CopiaGerada& copia,
                std::span<const EntradaDeCopia> tabelasDoDescarte)
        : ops_(ops), catalogo_(catalogo), copia_(copia), alvo_{BancoReservado::Primeiro, tabelasDoDescarte}
    {
    }

    const AlvoDoDescarte& alvo() const { return alvo_; }

    const QByteArray& valorDaMarca() const { return valor_; }

    // Em falha, descarta o que é nosso (só depois de o banco ser nosso) e solta a trava. Erro da limpeza não substitui
    // o da passada (DA-3.1c.39, ponto 5); exceção da limpeza é primária, com as duas travas soltas (3.6, item 1).
    Resultado<void> executar()
    {
        if (auto travada = ops_.conexao.travar(Trava::RestauroDoTemporario); !travada) {
            return std::unexpected(travada.error());
        }
        Resultado<void> resultado;
        try {
            resultado = passos();
        } catch (...) {
            limparSobExcecao();
            throw;
        }
        if (resultado) {
            return {};
        }
        static_cast<void>(limpar());
        return std::unexpected(resultado.error());
    }

private:
    // Limpeza do caminho de erro: o que é nosso sai com o descarte; senão, só a trava do restauro sai.
    Resultado<void> limpar()
    {
        if (temporarioNosso_) {
            return descartarNossoSeguro(ops_.consulta, ops_.ddl, ops_.conexao, alvo_);
        }
        return ops_.conexao.destravar(Trava::RestauroDoTemporario);
    }

    // Limpeza do caminho de exceção: a mesma do erro, com a exceção secundária engolida aqui (T3). A primária segue.
    void limparSobExcecao()
    {
        try {
            static_cast<void>(limpar());
        } catch (...) {
            // Exceção secundária da limpeza: não troca a primária.
        }
    }

private:
    Resultado<void> passos()
    {
        auto schema = schemaDaCopia();
        if (!schema) {
            return std::unexpected(schema.error());
        }
        auto criado = prepararTemporario(ops_.consulta, ops_.ddl, nomesDasTabelas(alvo_.tabelas), alvo_.tabelas);
        if (!criado) {
            return std::unexpected(criado.error());
        }
        alvo_.banco = criado->banco;
        temporarioNosso_ = criado->criado;   // reaproveitado: nosso só depois da marca (DA-3.1c.44)
        if (criado->banco == BancoReservado::Primeiro) {
            if (auto recolhido = recolherOutroNome(ops_.consulta, ops_.ddl, nomesDasTabelas(alvo_.tabelas), alvo_.tabelas);
                !recolhido) {
                return std::unexpected(recolhido.error());
            }
        }
        return gravarNoTemporario(*schema);
    }

    // (c) e (d): passada 1, cabeçalho com formato e versão, e o schema da cópia contra o do binário.
    Resultado<std::vector<nl::foundation::sql::Migracao>> schemaDaCopia()
    {
        auto passagem = abrirPassagem(ops_.arquivos, copia_);
        if (!passagem) {
            return std::unexpected(passagem.error());
        }
        auto cabecalho = passagem->leitor.cabecalho();
        if (!cabecalho) {
            return std::unexpected(cabecalho.error());
        }
        return nl::foundation::sql::conferirSchemaDaCopia(cabecalho->migracoes, catalogo_.migracoes);
    }

    // (f), (g) e (h): segunda conexão, nome conferido antes de qualquer escrita, marca, migração e as seções.
    Resultado<void> gravarNoTemporario(const std::vector<nl::foundation::sql::Migracao>& schema)
    {
        auto sessao = ops_.ddl.abrirSessaoDeEscrita(alvo_.banco);
        if (!sessao) {
            return std::unexpected(sessao.error());
        }
        auto banco = (*sessao)->bancoDaSessao();
        if (!banco) {
            return std::unexpected(banco.error());
        }
        if (QByteArrayView(*banco) != nomeDoBanco(alvo_.banco)) {
            return std::unexpected(erroSessaoFora());
        }
        valor_ = ops_.tempo.aleatorio16();
        if (valor_.size() != kTamanhoDaMarca) {
            return std::unexpected(erroMarcaInvalida());
        }
        if (auto marcada = (*sessao)->criarMarca(valor_); !marcada) {
            return std::unexpected(marcada.error());
        }
        temporarioNosso_ = true;   // a marca passou: o banco é nosso mesmo se foi reaproveitado
        if (auto migrada = (*sessao)->migrarAsPrimeiras(schema.size()); !migrada) {
            return std::unexpected(migrada.error());
        }
        return secoes(**sessao);
    }

    // (h): passada 2. Cada seção é a entrada da posição i, com as colunas conferidas antes da primeira linha.
    Resultado<void> secoes(SessaoDeEscrita& sessao)
    {
        auto passagem = abrirPassagem(ops_.arquivos, copia_);
        if (!passagem) {
            return std::unexpected(passagem.error());
        }
        if (auto cabecalho = passagem->leitor.cabecalho(); !cabecalho) {
            return std::unexpected(cabecalho.error());
        }
        std::size_t posicao = 0;
        for (;;) {
            auto secao = passagem->leitor.proximaSecao();
            if (!secao) {
                return std::unexpected(secao.error());
            }
            if (!secao->has_value()) {
                break;
            }
            const SecaoLida& lida = **secao;
            if (!secaoEhDaPosicao(lida, catalogo_, posicao)) {
                return std::unexpected(erroSecoesDivergentes());
            }
            if (auto gravada = gravarSecao(sessao, passagem->leitor, lida, catalogo_.tabelas[posicao]); !gravada) {
                return std::unexpected(gravada.error());
            }
            ++posicao;
        }
        if (posicao != catalogo_.tabelas.size()) {
            return std::unexpected(erroSecoesDivergentes());
        }
        return fecharComIdentidade(*passagem, copia_);
    }

    Resultado<void> gravarSecao(SessaoDeEscrita& sessao, LeitorCopia& leitor, const SecaoLida& secao,
                                const EntradaDeCopia& entrada)
    {
        if (!colunasConferem(secao.colunas, entrada.catalogo.colunas)) {
            return std::unexpected(erroColunaDivergente());
        }
        auto gravada = entrada.migracao ? atualizarMigracoes(sessao, leitor) : inserirLinhas(sessao, entrada, leitor);
        if (!gravada) {
            return std::unexpected(gravada.error());
        }
        if (auto fechada = leitor.fecharSecao(); !fechada) {
            return std::unexpected(fechada.error());
        }
        return {};
    }

    // A nl_migracao já tem as linhas, gravadas pelo migrador: cada linha da cópia atualiza descricao e aplicada_em, e a
    // linha tem de existir com a versão e o checksum dela (uma linha afetada).
    Resultado<void> atualizarMigracoes(SessaoDeEscrita& sessao, LeitorCopia& leitor)
    {
        for (;;) {
            auto linha = leitor.proximaLinha();
            if (!linha) {
                return std::unexpected(linha.error());
            }
            if (!linha->has_value()) {
                return {};
            }
            auto afetadas = sessao.atualizarMigracao(**linha);
            if (!afetadas) {
                return std::unexpected(afetadas.error());
            }
            if (*afetadas != 1) {
                return std::unexpected(erroRestauracaoDivergente());
            }
        }
    }

    // Uma transação por página: as linhas vão em lotes de kLinhasPorPaginaRestauracao, e o lote sai antes de o leitor
    // avançar; nada das páginas anteriores fica guardado.
    Resultado<void> inserirLinhas(SessaoDeEscrita& sessao, const EntradaDeCopia& entrada, LeitorCopia& leitor)
    {
        Linhas pagina;
        for (;;) {
            auto linha = leitor.proximaLinha();
            if (!linha) {
                return std::unexpected(linha.error());
            }
            if (!linha->has_value()) {
                break;
            }
            pagina.append(std::move(**linha));
            if (static_cast<std::size_t>(pagina.size()) == kLinhasPorPaginaRestauracao) {
                if (auto inserida = sessao.inserirPagina(entrada, pagina); !inserida) {
                    return std::unexpected(inserida.error());
                }
                pagina.clear();
            }
        }
        if (pagina.isEmpty()) {
            return {};
        }
        if (auto inserida = sessao.inserirPagina(entrada, pagina); !inserida) {
            return std::unexpected(inserida.error());
        }
        return {};
    }

    OperacoesDaRestauracao& ops_;
    const CatalogoDeCopia& catalogo_;
    const CopiaGerada& copia_;
    AlvoDoDescarte alvo_;
    bool temporarioNosso_ = false;
    QByteArray valor_;   // valor da linha da marca, gravado no banco e levado ao BancoDeTrabalho (NL-3.1d, 6c2)
};

// ---------------------------------------------------------------------------------------------------------------------
// Conferência (plano 2.2): estrutura pela função pura, e releitura do temporário linha a linha

Resultado<void> conferirSecao(SessaoDeLeitura& sessao, const EntradaDeCopia& entrada, LeitorCopia& leitor,
                              const SecaoLida& secao)
{
    std::optional<Linha> ultima;
    qsizetype comparadas = 0;
    for (;;) {
        auto pagina = sessao.lerPagina(entrada, ultima);
        if (!pagina) {
            return std::unexpected(pagina.error());
        }
        if (pagina->isEmpty()) {
            break;
        }
        for (const Linha& daTemp : *pagina) {
            auto daCopia = leitor.proximaLinha();
            if (!daCopia) {
                return std::unexpected(daCopia.error());
            }
            if (!daCopia->has_value() || !linhasIguais(daTemp, **daCopia)) {
                return std::unexpected(erroRestauracaoDivergente());
            }
            ++comparadas;
        }
        ultima = pagina->last();
    }
    auto sobra = leitor.proximaLinha();
    if (!sobra) {
        return std::unexpected(sobra.error());
    }
    if (sobra->has_value() || static_cast<qint64>(comparadas) != secao.quantidadeLinhas) {
        return std::unexpected(erroRestauracaoDivergente());
    }
    if (auto fechada = leitor.fecharSecao(); !fechada) {
        return std::unexpected(fechada.error());
    }
    return {};
}

} // namespace

Resultado<void> conferirCopiaNaPasta(ArquivosDaCopia& arquivos, const CopiaGerada& copia)
{
    auto conferida = abrirConferidaNaPasta(arquivos, copia);
    if (!conferida) {
        return std::unexpected(conferida.error());
    }
    return {};
}

// ---------------------------------------------------------------------------------------------------------------------
// Funções públicas

// Leitura consistente da geração com a trava da base (T3): se o corpo lançar, a base sai antes da exceção sair.
Resultado<void> leituraSobBase(OperacoesDaGeracao& operacoes, const std::function<Resultado<void>()>& corpo)
{
    try {
        return operacoes.origem.leituraConsistente(corpo);
    } catch (...) {
        soltarTravaSobExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
}

// Restauração com a trava da base (T3): se a passada lançar, a base sai antes da exceção sair.
Resultado<void> executarSobBase(OperacoesDaRestauracao& operacoes, Restauracao& restauracao)
{
    try {
        return restauracao.executar();
    } catch (...) {
        soltarTravaSobExcecao(operacoes.conexao, Trava::BaseDoMigrador);
        throw;
    }
}

Resultado<CopiaGerada> gerarCopia(OperacoesDaGeracao& operacoes, const CatalogoDeCopia& catalogo)
{
    if (auto travada = operacoes.conexao.travar(Trava::BaseDoMigrador); !travada) {
        return std::unexpected(travada.error());
    }
    std::optional<GeracaoPendente> geracao;
    auto leitura = leituraSobBase(operacoes, [&]() -> Resultado<void> {
        auto resultado = geracaoNaTransacao(operacoes, catalogo);
        if (!resultado) {
            return std::unexpected(resultado.error());
        }
        geracao = std::move(*resultado);
        return {};
    });
    auto soltou = operacoes.conexao.destravar(Trava::BaseDoMigrador);
    if (!leitura) {
        return std::unexpected(leitura.error());   // a saída pendente some sem publicar: nenhum arquivo
    }
    if (!soltou) {
        return std::unexpected(soltou.error());
    }
    // Publicar é o último passo que pode falhar: só depois da transação e da trava solta o arquivo ganha nome.
    if (auto publicada = geracao->saida->publicar(); !publicada) {
        return std::unexpected(publicada.error());
    }
    return CopiaGerada{geracao->nome, geracao->escrito.tamanho, geracao->escrito.sha256};
}

// Soltura da base depois de executar aprovar (CTO 3.6 item 4, NL-I.437): se ela lançar, o temporário e a nl_restauro saem
// antes de a exceção sair. A base não é solta de novo aqui: a trava é reentrante e a segunda soltura tiraria a posse de fora.
Resultado<void> soltarBaseDepoisDeAprovar(OperacoesDaRestauracao& operacoes, Restauracao& restauracao)
{
    try {
        return operacoes.conexao.destravar(Trava::BaseDoMigrador);
    } catch (...) {
        try {
            static_cast<void>(descartarNossoSeguro(operacoes.consulta, operacoes.ddl, operacoes.conexao, restauracao.alvo()));
        } catch (...) {
            // Exceção secundária do descarte: não troca a primária.
        }
        throw;
    }
}

Resultado<BancoDeTrabalho> restaurar(OperacoesDaRestauracao& operacoes, const CatalogoDeCopia& catalogo,
                                     const CopiaGerada& copia)
{
    // (a) antes de qualquer trava: a leitura do nome não muda o estado do servidor (DA-3.1c.38).
    auto real = operacoes.conexao.bancoDaConexaoReal();
    if (!real) {
        return std::unexpected(real.error());
    }
    if (ehNomeReservado(*real)) {
        return std::unexpected(erroNomeReservado());
    }
    // Antes de qualquer trava e de qualquer DDL: sem a união das tabelas de todas as versões, o descarte recusa (NL-3.1d, 6b1, U4).
    auto tabelasDoDescarte = tabelasParaDescarte(catalogo);
    if (!tabelasDoDescarte) {
        return std::unexpected(tabelasDoDescarte.error());
    }
    if (auto travada = operacoes.conexao.travar(Trava::BaseDoMigrador); !travada) {
        return std::unexpected(travada.error());
    }
    Restauracao restauracao(operacoes, catalogo, copia, *tabelasDoDescarte);
    auto executada = executarSobBase(operacoes, restauracao);
    if (!executada) {
        static_cast<void>(operacoes.conexao.destravar(Trava::BaseDoMigrador));
        return std::unexpected(executada.error());
    }
    auto soltou = soltarBaseDepoisDeAprovar(operacoes, restauracao);
    if (!soltou) {
        static_cast<void>(descartarNossoSeguro(operacoes.consulta, operacoes.ddl, operacoes.conexao, restauracao.alvo()));
        return std::unexpected(soltou.error());
    }
    return Resultado<BancoDeTrabalho>(std::in_place, BancoDeTrabalho::Chave{}, operacoes.consulta, operacoes.ddl,
                                      operacoes.conexao, restauracao.alvo(), restauracao.valorDaMarca());
}

Resultado<void> descartar(BancoDeTrabalho&& banco)
{
    return descartarNossoSeguro(*banco.consulta_, *banco.ddl_, *banco.conexao_, banco.alvo_);
}

// Descarte no caminho de exceção do corpo (T3): a limpeza roda, a exceção dela é engolida aqui, e a do corpo segue.
void descartarSobExcecao(BancoDeTrabalho& banco)
{
    try {
        static_cast<void>(descartar(std::move(banco)));
    } catch (...) {
        // Exceção secundária do descarte: não troca a do corpo.
    }
}

Resultado<void> comBancoDeTrabalho(OperacoesDaRestauracao& operacoes, const CatalogoDeCopia& catalogo,
                                   const CopiaGerada& copia,
                                   const std::function<Resultado<void>(BancoDeTrabalho&)>& corpo)
{
    auto banco = restaurar(operacoes, catalogo, copia);
    if (!banco) {
        return std::unexpected(banco.error());
    }
    Resultado<void> resultado;
    try {
        resultado = corpo(*banco);
    } catch (...) {
        descartarSobExcecao(*banco);
        throw;
    }
    auto descartado = descartar(std::move(*banco));
    if (!resultado) {
        return std::unexpected(resultado.error());
    }
    if (!descartado) {
        return std::unexpected(descartado.error());
    }
    return {};
}

Resultado<void> conferir(const BancoDeTrabalho& banco, OperacoesDaConferencia& operacoes, const CatalogoDeCopia& catalogo,
                         const CopiaGerada& copia)
{
    auto real = operacoes.origem.descreverOrigem();
    if (!real) {
        return std::unexpected(real.error());
    }
    auto lido = operacoes.consulta.lerTemporario(banco.reservado());
    if (!lido) {
        return std::unexpected(lido.error());
    }
    if (!lido->has_value()) {
        return std::unexpected(erroEstruturaSemTemporario());
    }
    if (auto estrutura = nl::foundation::sql::compararEstrutura(real->tabelas, (*lido)->tabelas, kTabelaDaMarca.toByteArray(),
                                                                catalogo.anteriorConhecido);
        !estrutura) {
        return std::unexpected(estrutura.error());
    }
    auto sessao = operacoes.consulta.abrirSessaoDeLeitura(banco.reservado());
    if (!sessao) {
        return std::unexpected(sessao.error());
    }
    auto nome = (*sessao)->bancoDaSessao();
    if (!nome) {
        return std::unexpected(nome.error());
    }
    if (QByteArrayView(*nome) != nomeDoBanco(banco.reservado())) {
        return std::unexpected(erroSessaoFora());
    }
    auto passagem = abrirPassagem(operacoes.arquivos, copia);
    if (!passagem) {
        return std::unexpected(passagem.error());
    }
    if (auto cabecalho = passagem->leitor.cabecalho(); !cabecalho) {
        return std::unexpected(cabecalho.error());
    }
    std::size_t posicao = 0;
    for (;;) {
        auto secao = passagem->leitor.proximaSecao();
        if (!secao) {
            return std::unexpected(secao.error());
        }
        if (!secao->has_value()) {
            break;
        }
        const SecaoLida& lida = **secao;
        if (!secaoEhDaPosicao(lida, catalogo, posicao)) {
            return std::unexpected(erroSecoesDivergentes());
        }
        if (auto conferida = conferirSecao(**sessao, catalogo.tabelas[posicao], passagem->leitor, lida); !conferida) {
            return std::unexpected(conferida.error());
        }
        ++posicao;
    }
    if (posicao != catalogo.tabelas.size()) {
        return std::unexpected(erroSecoesDivergentes());
    }
    return fecharComIdentidade(*passagem, copia);
}

Resultado<void> provarRestauracao(OperacoesDaRestauracao& operacoes, OperacoesDaConferencia& conferencia,
                                  const CatalogoDeCopia& catalogo, const CopiaGerada& copia)
{
    return comBancoDeTrabalho(operacoes, catalogo, copia, [&](BancoDeTrabalho& banco) {
        return conferir(banco, conferencia, catalogo, copia);
    });
}

} // namespace nl::mid::persistencia
