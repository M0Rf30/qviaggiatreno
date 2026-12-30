/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "mappa_stazioni.h"

#include <algorithm>
#include <cmath>

#include <QAction>
#include <QMenu>
#include <QPainter>
#include <QShowEvent>

namespace
{
//sotto questo livello di zoom un clic su un cluster ingrandisce la mappa; sopra mostra l'elenco delle stazioni
const int zoomElenco = 15;
const int passoZoomCluster = 2;
const int zoomEtichette = 9;

const QColor coloreStazione(0x1F, 0x6F, 0xEB);

double raggioGruppo(int numero)
{
    if (numero <= 1)
        return 5.0;
    return std::min(12.0 + 3.0 * std::sqrt(static_cast<double>(numero)), 28.0);
}
}

MappaStazioni::MappaStazioni(QWidget* parent) : MappaTile(parent), m_stazioni(catalogoStazioni())
{
    setWindowTitle(QStringLiteral("Mappa delle stazioni"));
}

void MappaStazioni::showEvent(QShowEvent* evento)
{
    MappaTile::showEvent(evento);
    if (m_adattata || m_stazioni.isEmpty())
        return;
    m_adattata = true;
    QList<Mappa::PuntoGeografico> posizioni;
    posizioni.reserve(m_stazioni.size());
    for (const Mappa::StazioneLocalizzata& stazione : std::as_const(m_stazioni))
        posizioni.append(stazione.posizione);
    adattaAPunti(posizioni);
}

void MappaStazioni::aggiornaGruppi()
{
    if (m_zoomGruppi == zoom())
        return;
    m_zoomGruppi = zoom();
    QList<QPointF> punti;
    punti.reserve(m_stazioni.size());
    for (const Mappa::StazioneLocalizzata& stazione : std::as_const(m_stazioni))
        punti.append(Mappa::proiezioneMercatore(stazione.posizione, zoom()));
    m_gruppi = Mappa::raggruppa(punti);
}

void MappaStazioni::disegnaSovrapposizione(QPainter& painter)
{
    aggiornaGruppi();
    const QPointF centroMondo = Mappa::proiezioneMercatore(centro(), zoom());
    const QPointF meta(width() / 2.0, height() / 2.0);
    painter.setRenderHint(QPainter::Antialiasing);

    for (const Mappa::Gruppo& gruppo : std::as_const(m_gruppi))
    {
        const QPointF pos = gruppo.centro - centroMondo + meta;
        if (pos.x() < -40 || pos.y() < -40 || pos.x() > width() + 40 || pos.y() > height() + 40)
            continue;
        const int numero = gruppo.indici.size();
        const double raggio = raggioGruppo(numero);
        painter.setPen(QPen(Qt::white, 1.5));
        painter.setBrush(QColor(coloreStazione.red(), coloreStazione.green(), coloreStazione.blue(), 215));
        painter.drawEllipse(pos, raggio, raggio);
        if (numero > 1)
        {
            painter.setPen(Qt::white);
            painter.drawText(QRectF(pos.x() - raggio, pos.y() - raggio, 2 * raggio, 2 * raggio),
                             Qt::AlignCenter, QString::number(numero));
        }
        else if (zoom() >= zoomEtichette)
        {
            painter.setPen(Qt::black);
            painter.drawText(pos + QPointF(raggio + 3, 4), m_stazioni.at(gruppo.indici.first()).nome);
        }
    }
}

void MappaStazioni::puntoCliccato(const QPoint& punto)
{
    aggiornaGruppi();
    const QPointF centroMondo = Mappa::proiezioneMercatore(centro(), zoom());
    const QPointF meta(width() / 2.0, height() / 2.0);
    const Mappa::Gruppo* scelto = nullptr;
    double distanzaMinima = 0;
    for (const Mappa::Gruppo& gruppo : std::as_const(m_gruppi))
    {
        const QPointF pos = gruppo.centro - centroMondo + meta;
        const QPointF differenza = pos - QPointF(punto);
        const double distanza = std::hypot(differenza.x(), differenza.y());
        if (distanza > raggioGruppo(gruppo.indici.size()) + 4)
            continue;
        if (!scelto || distanza < distanzaMinima)
        {
            scelto = &gruppo;
            distanzaMinima = distanza;
        }
    }
    if (!scelto)
        return;

    if (scelto->indici.size() == 1)
    {
        const Mappa::StazioneLocalizzata& stazione = m_stazioni.at(scelto->indici.first());
        emit apriStazione(stazione.nome, stazione.codice);
    }
    else if (zoom() < zoomElenco)
    {
        impostaVista(Mappa::proiezioneInversa(scelto->centro, zoom()), zoom() + passoZoomCluster);
    }
    else
    {
        sceltaDaGruppo(*scelto, punto);
    }
}

void MappaStazioni::sceltaDaGruppo(const Mappa::Gruppo& gruppo, const QPoint& punto)
{
    QList<int> indici = gruppo.indici;
    std::sort(indici.begin(), indici.end(), [this](int a, int b) {
        return m_stazioni.at(a).nome < m_stazioni.at(b).nome;
    });
    QMenu menu(this);
    for (int indice : std::as_const(indici))
    {
        QAction* azione = menu.addAction(m_stazioni.at(indice).nome);
        azione->setData(indice);
    }
    const QAction* scelta = menu.exec(mapToGlobal(punto));
    if (!scelta)
        return;
    const Mappa::StazioneLocalizzata& stazione = m_stazioni.at(scelta->data().toInt());
    emit apriStazione(stazione.nome, stazione.codice);
}
