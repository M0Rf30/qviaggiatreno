/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef MAPPA_TILE_H
#define MAPPA_TILE_H

#include <QCache>
#include <QImage>
#include <QPoint>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include "mappa_core.h"

class QNetworkAccessManager;

//catalogo delle stazioni con coordinate, letto una sola volta da src/dati/stations.csv
QList<Mappa::StazioneLocalizzata> catalogoStazioni();

//mappa OpenStreetMap disegnata con QPainter: scarica le tessere in modo asincrono e le tiene in memoria
class MappaTile : public QWidget
{
    Q_OBJECT

public:
    static constexpr int zoomMinimo = 2;
    static constexpr int zoomMassimo = 18;

    explicit MappaTile(QWidget* parent = nullptr);

    int zoom() const {return m_zoom;}
    Mappa::PuntoGeografico centro() const {return m_centro;}

    void impostaVista(const Mappa::PuntoGeografico& centro, int zoom);
    //sceglie il livello di zoom più alto che contiene tutti i punti
    void adattaAPunti(const QList<Mappa::PuntoGeografico>& punti);

protected:
    void paintEvent(QPaintEvent* evento) override;
    void mousePressEvent(QMouseEvent* evento) override;
    void mouseMoveEvent(QMouseEvent* evento) override;
    void mouseReleaseEvent(QMouseEvent* evento) override;
    void mouseDoubleClickEvent(QMouseEvent* evento) override;
    void wheelEvent(QWheelEvent* evento) override;

    //disegno aggiuntivo sopra la mappa, in coordinate del widget
    virtual void disegnaSovrapposizione(QPainter& painter) {Q_UNUSED(painter)}
    //clic senza trascinamento
    virtual void puntoCliccato(const QPoint& punto) {Q_UNUSED(punto)}

    QPointF proiezione(const Mappa::PuntoGeografico& punto) const;
    QNetworkAccessManager* gestoreRete() const {return m_rete;}

private:
    void eseguiClicInAttesa();
    void zoomAttorno(const QPoint& punto, int nuovoZoom);
    void richiediTessera(int x, int y, int z);

    QNetworkAccessManager* m_rete;
    QCache<QString, QImage> m_cache;
    QSet<QString> m_inAttesa;
    Mappa::PuntoGeografico m_centro;
    int m_zoom = 6;
    int m_accumuloRotella = 0;
    QTimer m_timerClic;
    bool m_trascinando = false;
    bool m_spostato = false;
    QPoint m_ultimoPunto;
    QPoint m_puntoPremuto;
    QPoint m_puntoClic;
};

#endif // MAPPA_TILE_H
