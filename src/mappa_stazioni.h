/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef MAPPA_STAZIONI_H
#define MAPPA_STAZIONI_H

#include "mappa_tile.h"

//mappa di tutte le stazioni del catalogo, raggruppate in cluster ai livelli di zoom bassi
class MappaStazioni : public MappaTile
{
    Q_OBJECT

public:
    explicit MappaStazioni(QWidget* parent = nullptr);

signals:
    void apriStazione(const QString& nome, const QString& codice);

protected:
    void showEvent(QShowEvent* evento) override;
    void disegnaSovrapposizione(QPainter& painter) override;
    void puntoCliccato(const QPoint& punto) override;

private:
    void aggiornaGruppi();
    void sceltaDaGruppo(const Mappa::Gruppo& gruppo, const QPoint& punto);

    QList<Mappa::StazioneLocalizzata> m_stazioni;
    QList<Mappa::Gruppo> m_gruppi;
    int m_zoomGruppi = -1;
    bool m_adattata = false;
};

#endif // MAPPA_STAZIONI_H
