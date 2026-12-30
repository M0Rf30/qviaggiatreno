/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "mappa_tile.h"

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QFile>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QWheelEvent>

namespace
{
const int latoTessera = 256;
const int tessereInCache = 300;
const int sogliaTrascinamento = 4;
const int deltaRotellaPerZoom = 240;
const char* const modelloUrlTessera = "https://tile.openstreetmap.org/%1/%2/%3.png";
const char* const attribuzione = "\u00a9 OpenStreetMap contributors";

//centro iniziale: come nell'app Android (Italia, zoom 6)
const Mappa::PuntoGeografico centroIniziale{42.8, 12.5};
}

MappaTile::MappaTile(QWidget* parent) : QWidget(parent), m_rete(new QNetworkAccessManager(this)),
    m_cache(tessereInCache), m_centro(centroIniziale)
{
    setMinimumSize(320, 240);
    m_timerClic.setSingleShot(true);
    connect(&m_timerClic, &QTimer::timeout, this, [this]() { puntoCliccato(m_puntoClic); });
}

void MappaTile::impostaVista(const Mappa::PuntoGeografico& centro, int zoom)
{
    m_centro = centro;
    m_zoom = std::clamp(zoom, zoomMinimo, zoomMassimo);
    update();
}

void MappaTile::adattaAPunti(const QList<Mappa::PuntoGeografico>& punti)
{
    if (punti.isEmpty())
        return;
    double minLat = punti.first().lat, maxLat = minLat;
    double minLon = punti.first().lon, maxLon = minLon;
    for (const Mappa::PuntoGeografico& p : punti)
    {
        minLat = std::min(minLat, p.lat);
        maxLat = std::max(maxLat, p.lat);
        minLon = std::min(minLon, p.lon);
        maxLon = std::max(maxLon, p.lon);
    }
    const Mappa::PuntoGeografico centro{(minLat + maxLat) / 2.0, (minLon + maxLon) / 2.0};
    const int larghezza = std::max(width() - 40, 100);
    const int altezza = std::max(height() - 40, 100);
    int zoom = zoomMinimo;
    for (int z = zoomMassimo; z >= zoomMinimo; --z)
    {
        const QPointF a = Mappa::proiezioneMercatore({maxLat, minLon}, z);
        const QPointF b = Mappa::proiezioneMercatore({minLat, maxLon}, z);
        if (std::abs(b.x() - a.x()) <= larghezza && std::abs(b.y() - a.y()) <= altezza)
        {
            zoom = z;
            break;
        }
    }
    impostaVista(centro, zoom);
}

QPointF MappaTile::proiezione(const Mappa::PuntoGeografico& punto) const
{
    const QPointF centroMondo = Mappa::proiezioneMercatore(m_centro, m_zoom);
    return Mappa::proiezioneMercatore(punto, m_zoom) - centroMondo + QPointF(width() / 2.0, height() / 2.0);
}

void MappaTile::paintEvent(QPaintEvent* /*evento*/)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0xE8, 0xE8, 0xE8));

    const QPointF centroMondo = Mappa::proiezioneMercatore(m_centro, m_zoom);
    const QPointF angolo = centroMondo - QPointF(width() / 2.0, height() / 2.0);
    const int tessere = 1 << m_zoom;
    const int xIniziale = static_cast<int>(std::floor(angolo.x() / latoTessera));
    const int yIniziale = static_cast<int>(std::floor(angolo.y() / latoTessera));
    const int xFinale = static_cast<int>(std::floor((angolo.x() + width()) / latoTessera));
    const int yFinale = static_cast<int>(std::floor((angolo.y() + height()) / latoTessera));

    for (int y = yIniziale; y <= yFinale; ++y)
    {
        if (y < 0 || y >= tessere)
            continue;
        for (int x = xIniziale; x <= xFinale; ++x)
        {
            const int xAvvolto = ((x % tessere) + tessere) % tessere;
            const QPoint pos(qRound(x * latoTessera - angolo.x()), qRound(y * latoTessera - angolo.y()));
            const QString chiave = QStringLiteral("%1/%2/%3").arg(m_zoom).arg(xAvvolto).arg(y);
            const QImage* immagine = m_cache.object(chiave);
            if (immagine)
            {
                if (!immagine->isNull())
                    painter.drawImage(pos, *immagine);
                continue;
            }
            richiediTessera(xAvvolto, y, m_zoom);
        }
    }

    disegnaSovrapposizione(painter);

    //attribuzione obbligatoria per i dati OpenStreetMap
    const QFontMetrics metriche(font());
    const QRect testo = metriche.boundingRect(QString::fromUtf8(attribuzione)).adjusted(-4, -2, 4, 2);
    const QRect sfondo(width() - testo.width() - 4, height() - testo.height() - 4, testo.width(), testo.height());
    painter.fillRect(sfondo, QColor(255, 255, 255, 200));
    painter.setPen(Qt::black);
    painter.drawText(sfondo, Qt::AlignCenter, QString::fromUtf8(attribuzione));
}

void MappaTile::richiediTessera(int x, int y, int z)
{
    const QString chiave = QStringLiteral("%1/%2/%3").arg(z).arg(x).arg(y);
    if (m_inAttesa.contains(chiave))
        return;
    m_inAttesa.insert(chiave);

    QNetworkRequest richiesta(QUrl(QString::fromLatin1(modelloUrlTessera).arg(z).arg(x).arg(y)));
    richiesta.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("QViaggiaTreno/%1").arg(QVT_VERSION));
    QNetworkReply* risposta = m_rete->get(richiesta);
    connect(risposta, &QNetworkReply::finished, this, [this, risposta, chiave]() {
        m_inAttesa.remove(chiave);
        //una tessera non scaricata resta vuota (sfondo grigio) senza bloccare la mappa
        QImage* immagine = new QImage();
        if (risposta->error() == QNetworkReply::NoError)
            immagine->loadFromData(risposta->readAll());
        m_cache.insert(chiave, immagine, 1);
        risposta->deleteLater();
        update();
    });
}

void MappaTile::mousePressEvent(QMouseEvent* evento)
{
    if (evento->button() != Qt::LeftButton)
        return;
    eseguiClicInAttesa();
    m_trascinando = true;
    m_spostato = false;
    m_ultimoPunto = evento->pos();
    m_puntoPremuto = evento->pos();
    setCursor(Qt::ClosedHandCursor);
}

void MappaTile::mouseMoveEvent(QMouseEvent* evento)
{
    if (!m_trascinando)
        return;
    const QPoint spostamento = evento->pos() - m_ultimoPunto;
    if (!m_spostato && (evento->pos() - m_puntoPremuto).manhattanLength() > sogliaTrascinamento)
        m_spostato = true;
    if (!m_spostato)
        return;
    m_ultimoPunto = evento->pos();
    const QPointF nuovoCentro = Mappa::proiezioneMercatore(m_centro, m_zoom) - QPointF(spostamento);
    m_centro = Mappa::proiezioneInversa(nuovoCentro, m_zoom);
    update();
}

void MappaTile::mouseReleaseEvent(QMouseEvent* evento)
{
    if (evento->button() != Qt::LeftButton || !m_trascinando)
        return;
    m_trascinando = false;
    setCursor(Qt::ArrowCursor);
    if (!m_spostato)
    {
        m_puntoClic = evento->pos();
        //Attende il possibile doppio clic prima di aprire una stazione o un cluster.
        m_timerClic.start(QApplication::doubleClickInterval());
    }
}

void MappaTile::mouseDoubleClickEvent(QMouseEvent* evento)
{
    if (evento->button() != Qt::LeftButton)
        return;
    m_timerClic.stop();
    m_trascinando = false;
    m_accumuloRotella = 0;
    setCursor(Qt::ArrowCursor);
    zoomAttorno(evento->pos(), m_zoom + 1);
    evento->accept();
}

void MappaTile::wheelEvent(QWheelEvent* evento)
{
    const int delta = evento->angleDelta().y();
    if (delta == 0)
    {
        evento->ignore();
        return;
    }
    eseguiClicInAttesa();
    if ((m_zoom == zoomMassimo && delta > 0) || (m_zoom == zoomMinimo && delta < 0))
    {
        m_accumuloRotella = 0;
        evento->accept();
        return;
    }
    m_accumuloRotella += delta;
    const int passi = m_accumuloRotella / deltaRotellaPerZoom;
    m_accumuloRotella %= deltaRotellaPerZoom;
    if (passi != 0)
        zoomAttorno(evento->position().toPoint(), m_zoom + passi);
    if ((m_zoom == zoomMassimo && m_accumuloRotella > 0) ||
        (m_zoom == zoomMinimo && m_accumuloRotella < 0))
        m_accumuloRotella = 0;
    evento->accept();
}

void MappaTile::eseguiClicInAttesa()
{
    if (!m_timerClic.isActive())
        return;
    m_timerClic.stop();
    puntoCliccato(m_puntoClic);
}

void MappaTile::zoomAttorno(const QPoint& punto, int nuovoZoom)
{
    nuovoZoom = std::clamp(nuovoZoom, zoomMinimo, zoomMassimo);
    if (nuovoZoom == m_zoom)
        return;
    //il punto sotto il cursore resta fermo durante lo zoom
    const QPointF offset = QPointF(punto) - QPointF(width() / 2.0, height() / 2.0);
    const Mappa::PuntoGeografico sotto = Mappa::proiezioneInversa(Mappa::proiezioneMercatore(m_centro, m_zoom) + offset, m_zoom);
    const QPointF nuovoMondo = Mappa::proiezioneMercatore(sotto, nuovoZoom) - offset;
    m_centro = Mappa::proiezioneInversa(nuovoMondo, nuovoZoom);
    m_zoom = nuovoZoom;
    update();
}

QList<Mappa::StazioneLocalizzata> catalogoStazioni()
{
    static const QList<Mappa::StazioneLocalizzata> catalogo = [] {
        QFile file(QStringLiteral(":/dati/stations.csv"));
        if (!file.open(QIODevice::ReadOnly))
            return QList<Mappa::StazioneLocalizzata>();
        return Mappa::leggiCatalogo(QString::fromUtf8(file.readAll()));
    }();
    return catalogo;
}
