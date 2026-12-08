// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Petrus Alves da Silva Costa
// Restauração e descarte (NL-3.1c, passo 4, DA-3.1c.41 e .43): privados do Mid. Só o caminho da restauração e a prova
// alcançam estas funções, pelo escopo comBancoDeTrabalho (copia_seguranca.h). O BancoDeTrabalho só existe dentro dele.

#ifndef NL_MID_PERSISTENCIA_RESTAURACAO_H
#define NL_MID_PERSISTENCIA_RESTAURACAO_H

#include <nl/mid/persistencia/copia_seguranca.h>

#include "banco_temporario.h"

namespace nl::mid::persistencia {

/// Banco reservado restaurado e ainda vivo. Guarda só o que o descarte usa. Não faz entrada e saída no destrutor
/// (DA-3.1c.41): o que sobrar numa queda cai pela regra única da restauração seguinte.
class BancoDeTrabalho {
public:
    // Sem movimento nem cópia (N1, DA-3.1c.48): o corpo de comBancoDeTrabalho recebe referência e não leva o banco para
    // fora do escopo. restaurar o monta no lugar, dentro do std::expected, pela chave abaixo.
    BancoDeTrabalho(BancoDeTrabalho&&) = delete;
    BancoDeTrabalho& operator=(BancoDeTrabalho&&) = delete;
    BancoDeTrabalho(const BancoDeTrabalho&) = delete;
    BancoDeTrabalho& operator=(const BancoDeTrabalho&) = delete;
    ~BancoDeTrabalho() = default;

    /// Chave de criação: só restaurar a produz, e por isso só ela monta o banco (DA-3.1c.41).
    class Chave {
    private:
        Chave() = default;
        friend Resultado<BancoDeTrabalho> restaurar(OperacoesDaRestauracao&, const CatalogoDeCopia&, const CopiaGerada&);
    };

    BancoDeTrabalho(Chave, ConsultaDoTemporario& consulta, DdlDoTemporario& ddl, ConexaoDoBancoReal& conexao,
                    const AlvoDoDescarte& alvo, QByteArray valorDaMarca) noexcept
        : consulta_(&consulta), ddl_(&ddl), conexao_(&conexao), alvo_(alvo), valorDaMarca_(std::move(valorDaMarca))
    {
    }

    /// Banco reservado que a restauração escolheu (P6): o primeiro, ou o segundo com o diretório preso.
    [[nodiscard]] BancoReservado reservado() const noexcept { return alvo_.banco; }

    /// Valor da linha da marca que a restauração gravou (NL-3.1d, 6c2, decisão 7): a pré-troca o relê e o compara.
    [[nodiscard]] const QByteArray& valorDaMarca() const noexcept { return valorDaMarca_; }

private:

    ConsultaDoTemporario* consulta_;
    DdlDoTemporario* ddl_;
    ConexaoDoBancoReal* conexao_;
    AlvoDoDescarte alvo_;
    QByteArray valorDaMarca_;

    friend Resultado<BancoDeTrabalho> restaurar(OperacoesDaRestauracao&, const CatalogoDeCopia&, const CopiaGerada&);
    friend Resultado<void> descartar(BancoDeTrabalho&&);
};

/// Restaura a cópia no banco reservado (plano 2.1, a até h). Em falha, descarta o que criou e solta a trava.
[[nodiscard]] Resultado<BancoDeTrabalho> restaurar(OperacoesDaRestauracao& operacoes, const CatalogoDeCopia& catalogo,
                                                   const CopiaGerada& copia);
/// Catálogo temporário é proibido: o BancoDeTrabalho guarda o span das tabelas do descarte (NL-3.1d, 6b1, U4).
Resultado<BancoDeTrabalho> restaurar(OperacoesDaRestauracao&, const CatalogoDeCopia&&, const CopiaGerada&) = delete;

/// Apaga o banco reservado e solta a trava; conferir no SCHEMATA que ele sumiu. Erro: copia.descarte_incompleto.
[[nodiscard]] Resultado<void> descartar(BancoDeTrabalho&& banco);

/// Confere a cópia na pasta contra o SHA-256 da memória (NL-3.1d, 6c2, passo 11). A comparação é a mesma da passagem da
/// restauração (abrirConferidaNaPasta, em copia_seguranca.cpp): uma linha só, a âncora do M12. Erros: copia.ausente,
/// copia.arquivo_corrompido ou copia.arquivo_trocado.
[[nodiscard]] Resultado<void> conferirCopiaNaPasta(ArquivosDaCopia& arquivos, const CopiaGerada& copia);

} // namespace nl::mid::persistencia

#endif // NL_MID_PERSISTENCIA_RESTAURACAO_H
