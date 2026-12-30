/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef MAPPA_TRENO_H
#define MAPPA_TRENO_H

#include <optional>

#include <QHash>
#include <QQueue>
#include <QSet>

#include "mappa_tile.h"
#include "modello_viaggiatreno.h"

class QNetworkReply;

//mappa del percorso di un treno: fermate, tratti percorsi e da percorrere, ultimo rilevamento
class MappaTreno : public MappaTile
{
public:
    explicit MappaTreno(const TrenoVT::DatiTreno& treno, QWidget* parent = nullptr);

    //aggiorna fermate e rilevamento senza cambiare la vista; le geometrie già scaricate vengono riusate
    void aggiornaTreno(const TrenoVT::DatiTreno& treno);

protected:
    void showEvent(QShowEvent* evento) override;
    void disegnaSovrapposizione(QPainter& painter) override;

private:
    struct FermataMappa
    {
        QString nome;
        bool effettuata = false;
        std::optional<Mappa::PuntoGeografico> posizione;
    };

    struct Tratta
    {
        Mappa::PuntoGeografico da;
        Mappa::PuntoGeografico a;
        bool passata = false;
        QString chiave;
    };

    struct RichiestaRotta
    {
        QString chiave;
        Mappa::PuntoGeografico da;
        Mappa::PuntoGeografico a;
        bool profiloAlternativo = false;
    };

    void ricostruisci(const TrenoVT::DatiTreno& treno);
    void accodaRotta(const RichiestaRotta& richiesta);
    void avviaRichieste();
    void adattaSeNecessario();
    static QString chiaveRotta(const Mappa::PuntoGeografico& da, const Mappa::PuntoGeografico& a);

    QList<FermataMappa> m_fermate;
    QList<Tratta> m_tratte;
    QString m_ultimoRilevamento;
    std::optional<Mappa::PuntoGeografico> m_posizioneUltimo;
    //geometrie ferroviarie per coppia di coordinate; un percorso vuoto indica la linea retta di ripiego
    QHash<QString, QVector<Mappa::PuntoGeografico>> m_rotte;
    QSet<QString> m_pendenti;
    QQueue<RichiestaRotta> m_coda;
    QHash<QNetworkReply*, RichiestaRotta> m_inCorso;
    bool m_adattata = false;
};

#endif // MAPPA_TRENO_H
