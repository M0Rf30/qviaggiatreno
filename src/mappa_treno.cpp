/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "mappa_treno.h"

#include <algorithm>

#include <QDebug>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QShowEvent>
#include <QStringList>
#include <QUrlQuery>

namespace
{
const char* const urlInstradamento = "https://routing.openrailrouting.org/route";
const char* const profiloInstradamento = "tgv_all";
const char* const profiloAlternativo = "all_tracks";
const int richiesteContemporanee = 4;

const QColor colorePercorso(0x00, 0x66, 0x33);
const QColor coloreDaPercorrere(0x6A, 0x35, 0xA5);
const QColor coloreRilevamento(0xD3, 0x2F, 0x2F);
const QColor coloreApprossimato(0x70, 0x70, 0x70);

const int larghezzaLegenda = 280;
const int altezzaRigaLegenda = 20;
}

MappaTreno::MappaTreno(const TrenoVT::DatiTreno& treno, QWidget* parent) : MappaTile(parent)
{
    setWindowTitle(QStringLiteral("Mappa del treno %1").arg(treno.numeroTreno()));
    ricostruisci(treno);
}

void MappaTreno::aggiornaTreno(const TrenoVT::DatiTreno& treno)
{
    ricostruisci(treno);
    adattaSeNecessario();
    update();
}

void MappaTreno::showEvent(QShowEvent* evento)
{
    MappaTile::showEvent(evento);
    adattaSeNecessario();
}

void MappaTreno::adattaSeNecessario()
{
    if (m_adattata || !isVisible())
        return;
    QList<Mappa::PuntoGeografico> posizioni;
    for (const FermataMappa& fermata : std::as_const(m_fermate))
    {
        if (fermata.posizione)
            posizioni.append(*fermata.posizione);
    }
    if (posizioni.isEmpty())
        return;
    m_adattata = true;
    adattaAPunti(posizioni);
}

void MappaTreno::ricostruisci(const TrenoVT::DatiTreno& treno)
{
    const QList<Mappa::StazioneLocalizzata> catalogo = catalogoStazioni();

    m_fermate.clear();
    for (const TrenoVT::Fermata* fermata : treno.fermate())
    {
        FermataMappa fm;
        fm.nome = fermata->nomeFermata();
        fm.effettuata = fermata->effettuata();
        if (!fermata->soppressa())
            fm.posizione = Mappa::posizioneStazione(catalogo, fm.nome);
        m_fermate.append(fm);
    }

    m_ultimoRilevamento = treno.dato(TrenoVT::dtUltimoRilevamento);
    m_posizioneUltimo = m_ultimoRilevamento.isEmpty() ? std::nullopt
                                                      : Mappa::posizioneStazione(catalogo, m_ultimoRilevamento);

    //l'ultima fermata effettuata segna il confine tra tratti percorsi e da percorrere
    int ultimaEffettuata = -1;
    QList<int> localizzate;
    for (int i = 0; i < m_fermate.size(); ++i)
    {
        if (m_fermate.at(i).effettuata)
            ultimaEffettuata = i;
        if (m_fermate.at(i).posizione)
            localizzate.append(i);
    }

    m_tratte.clear();
    for (int k = 1; k < localizzate.size(); ++k)
    {
        const int inizio = localizzate.at(k - 1);
        const int fine = localizzate.at(k);
        Tratta tratta;
        tratta.da = *m_fermate.at(inizio).posizione;
        tratta.a = *m_fermate.at(fine).posizione;
        tratta.passata = fine <= ultimaEffettuata;
        tratta.chiave = chiaveRotta(tratta.da, tratta.a);
        m_tratte.append(tratta);

        if (!m_rotte.contains(tratta.chiave) && !m_pendenti.contains(tratta.chiave))
            accodaRotta({tratta.chiave, tratta.da, tratta.a});
    }
    avviaRichieste();
}

QString MappaTreno::chiaveRotta(const Mappa::PuntoGeografico& da, const Mappa::PuntoGeografico& a)
{
    return QStringLiteral("%1,%2;%3,%4").arg(da.lat, 0, 'f', 6).arg(da.lon, 0, 'f', 6)
                                         .arg(a.lat, 0, 'f', 6).arg(a.lon, 0, 'f', 6);
}

void MappaTreno::accodaRotta(const RichiestaRotta& richiesta)
{
    m_pendenti.insert(richiesta.chiave);
    m_coda.enqueue(richiesta);
}

void MappaTreno::avviaRichieste()
{
    while (m_inCorso.size() < richiesteContemporanee && !m_coda.isEmpty())
    {
        const RichiestaRotta richiesta = m_coda.dequeue();

        QUrlQuery query;
        query.addQueryItem(QStringLiteral("point"), QStringLiteral("%1,%2").arg(richiesta.da.lat, 0, 'f', 6).arg(richiesta.da.lon, 0, 'f', 6));
        query.addQueryItem(QStringLiteral("point"), QStringLiteral("%1,%2").arg(richiesta.a.lat, 0, 'f', 6).arg(richiesta.a.lon, 0, 'f', 6));
        query.addQueryItem(QStringLiteral("profile"), QString::fromLatin1(
            richiesta.profiloAlternativo ? profiloAlternativo : profiloInstradamento));
        query.addQueryItem(QStringLiteral("points_encoded"), QStringLiteral("false"));
        query.addQueryItem(QStringLiteral("instructions"), QStringLiteral("false"));
        query.addQueryItem(QStringLiteral("calc_points"), QStringLiteral("true"));
        QUrl url(QString::fromLatin1(urlInstradamento));
        url.setQuery(query);

        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("QViaggiaTreno/%1").arg(QVT_VERSION));
        QNetworkReply* risposta = gestoreRete()->get(req);
        m_inCorso.insert(risposta, richiesta);
        connect(risposta, &QNetworkReply::finished, this, [this, risposta]() {
            const RichiestaRotta richiestaCompletata = m_inCorso.take(risposta);
            QVector<Mappa::PuntoGeografico> percorso;
            if (risposta->error() == QNetworkReply::NoError)
                percorso = Mappa::percorsoFerroviario(risposta->readAll());
            if (!Mappa::estremiVicini(percorso, richiestaCompletata.da, richiestaCompletata.a))
                percorso.clear();
            const int statoHttp = risposta->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (Mappa::riprovaConQualsiasiBinario(richiestaCompletata.profiloAlternativo, statoHttp,
                                                   risposta->error() == QNetworkReply::NoError, percorso.isEmpty()))
            {
                RichiestaRotta alternativa = richiestaCompletata;
                alternativa.profiloAlternativo = true;
                m_coda.enqueue(alternativa);
                risposta->deleteLater();
                avviaRichieste();
                return;
            }
            if (risposta->error() != QNetworkReply::NoError && statoHttp != 400)
            {
                qWarning() << "OpenRailRouting:" << risposta->errorString();
                m_pendenti.remove(richiestaCompletata.chiave);
                risposta->deleteLater();
                avviaRichieste();
                update();
                return;
            }
            if (!Mappa::percorsoPlausibile(percorso, richiestaCompletata.da, richiestaCompletata.a))
                percorso.clear();
            m_rotte.insert(richiestaCompletata.chiave, percorso);
            m_pendenti.remove(richiestaCompletata.chiave);
            risposta->deleteLater();
            avviaRichieste();
            update();
        });
    }
}

void MappaTreno::disegnaSovrapposizione(QPainter& painter)
{
    painter.setRenderHint(QPainter::Antialiasing);

    for (const Tratta& tratta : std::as_const(m_tratte))
    {
        const QColor colore = tratta.passata ? colorePercorso : coloreDaPercorrere;
        const auto rotta = m_rotte.constFind(tratta.chiave);
        const bool approssimata = rotta == m_rotte.constEnd() || rotta->isEmpty();

        QPolygonF linea;
        if (approssimata)
        {
            linea << proiezione(tratta.da) << proiezione(tratta.a);
        }
        else
        {
            for (const Mappa::PuntoGeografico& punto : std::as_const(*rotta))
                linea << proiezione(punto);
        }

        QPen penna(approssimata ? coloreApprossimato : colore, 4);
        if (approssimata)
            penna.setStyle(Qt::DashLine);
        painter.setPen(penna);
        painter.drawPolyline(linea);
    }

    painter.setPen(QPen(Qt::white, 1.5));
    for (const FermataMappa& fermata : std::as_const(m_fermate))
    {
        if (!fermata.posizione)
            continue;
        const QPointF pos = proiezione(*fermata.posizione);
        painter.setBrush(fermata.effettuata ? colorePercorso : coloreDaPercorrere);
        painter.drawEllipse(pos, 5, 5);
        if (zoom() >= 9)
        {
            painter.setPen(Qt::black);
            painter.drawText(pos + QPointF(8, 4), fermata.nome);
            painter.setPen(QPen(Qt::white, 1.5));
        }
    }

    if (m_posizioneUltimo)
    {
        painter.setPen(QPen(Qt::white, 2));
        painter.setBrush(coloreRilevamento);
        painter.drawEllipse(proiezione(*m_posizioneUltimo), 8, 8);
    }

    //legenda in alto a sinistra
    const bool nessunaLocalizzata = std::none_of(m_fermate.cbegin(), m_fermate.cend(),
                                                 [](const FermataMappa& f) {return f.posizione.has_value();});
    QStringList righe{QStringLiteral("Tratto percorso"), QStringLiteral("Tratto da percorrere"),
                      QStringLiteral("Percorso non disponibile (linea retta)")};
    if (m_posizioneUltimo)
        righe.append(QStringLiteral("Ultimo rilevamento: %1").arg(m_ultimoRilevamento));
    else if (nessunaLocalizzata)
        righe.append(QStringLiteral("Nessuna stazione localizzata"));

    const int altezza = 12 + righe.size() * altezzaRigaLegenda;
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 220));
    painter.drawRect(QRect(10, 10, larghezzaLegenda, altezza));

    const QColor coloriLegenda[] = {colorePercorso, coloreDaPercorrere, coloreApprossimato};
    for (int i = 0; i < righe.size(); ++i)
    {
        const int y = 22 + i * altezzaRigaLegenda;
        painter.setPen(Qt::black);
        painter.drawText(QPoint(50, y + 5), righe.at(i));
        if (i < 3)
        {
            painter.setPen(QPen(coloriLegenda[i], 4, i == 2 ? Qt::DashLine : Qt::SolidLine));
            painter.drawLine(QPoint(20, y), QPoint(40, y));
        }
        else if (m_posizioneUltimo)
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(coloreRilevamento);
            painter.drawEllipse(QPointF(30, y), 6, 6);
        }
    }
}
