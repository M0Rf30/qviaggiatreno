/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "mappa_core.h"

#include <algorithm>
#include <cmath>

#include <QChar>
#include <QJsonArray>
#include <QtMath>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QStringList>

namespace Mappa
{

namespace
{
const double qPi = 3.14159265358979323846;
//limite della proiezione Web Mercator
const double latitudineMassima = 85.0511287798;
const double raggioTerra = 6371.0;
const double fattoreTracciato = 2.0;
const double margineTracciatoKm = 1.0;
const double distanzaMassimaAggancioKm = 0.5;
const double distanzaFusione = 0.8;

PuntoGeografico punto(const QJsonValue& coppia)
{
    const QJsonArray valori = coppia.toArray();
    if (valori.size() < 2)
        return {};
    //GeoJSON: [longitudine, latitudine]
    return {valori.at(1).toDouble(), valori.at(0).toDouble()};
}

bool valido(const PuntoGeografico& p)
{
    return std::isfinite(p.lat) && std::isfinite(p.lon) && std::abs(p.lat) <= 90.0 && std::abs(p.lon) <= 180.0;
}
}

QList<StazioneLocalizzata> leggiCatalogo(const QString& csv)
{
    QList<StazioneLocalizzata> catalogo;
    const QStringList righe = csv.split(QLatin1Char('\n'));
    for (const QString& riga : righe)
    {
        const QStringList parti = riga.trimmed().split(QLatin1Char(','));
        if (parti.size() != 4)
            continue;
        const QString codice = parti.at(0).trimmed();
        const QString nome = parti.at(1).trimmed();
        bool okLat = false, okLon = false;
        const double lat = parti.at(2).trimmed().toDouble(&okLat);
        const double lon = parti.at(3).trimmed().toDouble(&okLon);
        if (codice.isEmpty() || nome.isEmpty() || !okLat || !okLon)
            continue;
        const PuntoGeografico posizione{lat, lon};
        if (!valido(posizione))
            continue;
        catalogo.append({nome, codice, posizione});
    }
    return catalogo;
}

QString confrontoNomi(const QString& nome)
{
    QString risultato;
    const QString scomposto = nome.normalized(QString::NormalizationForm_D);
    for (const QChar c : scomposto)
    {
        if (c.category() == QChar::Mark_NonSpacing || c.category() == QChar::Mark_SpacingCombining
            || c.category() == QChar::Mark_Enclosing)
            continue;
        if (c.isLetterOrNumber())
            risultato.append(c.toUpper());
    }
    return risultato;
}

std::optional<PuntoGeografico> posizioneStazione(const QList<StazioneLocalizzata>& catalogo, const QString& nome)
{
    const QString cercato = confrontoNomi(nome);
    for (const StazioneLocalizzata& stazione : catalogo)
    {
        if (confrontoNomi(stazione.nome) == cercato)
            return stazione.posizione;
    }
    return std::nullopt;
}

std::optional<PuntoGeografico> posizioneStazioneUnica(const QList<StazioneLocalizzata>& catalogo, const QString& nome)
{
    const QString cercato = confrontoNomi(nome);
    if (cercato.isEmpty())
        return std::nullopt;
    QList<PuntoGeografico> posizioni;
    for (const StazioneLocalizzata& stazione : catalogo)
    {
        if (confrontoNomi(stazione.nome) != cercato)
            continue;
        const bool gia = std::any_of(posizioni.cbegin(), posizioni.cend(), [&](const PuntoGeografico& p) {
            return p.lat == stazione.posizione.lat && p.lon == stazione.posizione.lon;
        });
        if (!gia)
            posizioni.append(stazione.posizione);
    }
    if (posizioni.size() == 1)
        return posizioni.first();
    return std::nullopt;
}

QPointF proiezioneMercatore(const PuntoGeografico& punto, double zoom)
{
    const double lato = 256.0 * std::pow(2.0, zoom);
    const double lat = std::clamp(punto.lat, -latitudineMassima, latitudineMassima);
    const double radianti = lat * qPi / 180.0;
    const double x = (punto.lon + 180.0) / 360.0 * lato;
    const double y = (1.0 - std::log(std::tan(radianti) + 1.0 / std::cos(radianti)) / qPi) / 2.0 * lato;
    return {x, y};
}

PuntoGeografico proiezioneInversa(const QPointF& mondo, double zoom)
{
    const double lato = 256.0 * std::pow(2.0, zoom);
    const double lon = mondo.x() / lato * 360.0 - 180.0;
    const double n = qPi - 2.0 * qPi * mondo.y() / lato;
    const double lat = 180.0 / qPi * std::atan(std::sinh(n));
    return {lat, lon};
}

double distanzaKm(const PuntoGeografico& a, const PuntoGeografico& b)
{
    const double lat1 = a.lat * qPi / 180.0;
    const double lat2 = b.lat * qPi / 180.0;
    const double dLat = lat2 - lat1;
    const double dLon = (b.lon - a.lon) * qPi / 180.0;
    const double h = std::sin(dLat / 2) * std::sin(dLat / 2)
                   + std::cos(lat1) * std::cos(lat2) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2.0 * raggioTerra * std::asin(std::min(1.0, std::sqrt(h)));
}

bool riprovaConQualsiasiBinario(bool giaRiprovato, int statoHttp, bool rispostaRiuscita, bool percorsoAssente)
{
    return !giaRiprovato && (statoHttp == 400 || (rispostaRiuscita && percorsoAssente));
}

QList<Gruppo> raggruppa(const QList<QPointF>& punti, double cellaPx)
{
    //prima fase: celle della griglia, ciascuna con il baricentro dei suoi punti
    QMap<QPair<qint64, qint64>, Gruppo> celle;
    QMap<QPair<qint64, qint64>, QPointF> somme;
    for (int i = 0; i < punti.size(); ++i)
    {
        const QPair<qint64, qint64> chiave(static_cast<qint64>(std::floor(punti[i].x() / cellaPx)),
                                           static_cast<qint64>(std::floor(punti[i].y() / cellaPx)));
        Gruppo& gruppo = celle[chiave];
        gruppo.indici.append(i);
        somme[chiave] += punti[i];
    }
    QList<Gruppo> gruppi;
    for (auto it = celle.cbegin(); it != celle.cend(); ++it)
    {
        Gruppo g = it.value();
        g.centro = somme[it.key()] / g.indici.size();
        gruppi.append(g);
    }

    //seconda fase: unisce i gruppi con centri più vicini della soglia, finché è possibile
    bool unito = true;
    while (unito)
    {
        unito = false;
        for (int i = 0; i < gruppi.size() && !unito; ++i)
        {
            for (int j = i + 1; j < gruppi.size() && !unito; ++j)
            {
                const QPointF differenza = gruppi[i].centro - gruppi[j].centro;
                const double distanza = std::hypot(differenza.x(), differenza.y());
                if (distanza >= distanzaFusione * cellaPx)
                    continue;
                const double n = gruppi[i].indici.size();
                const double m = gruppi[j].indici.size();
                gruppi[i].centro = (gruppi[i].centro * n + gruppi[j].centro * m) / (n + m);
                gruppi[i].indici += gruppi[j].indici;
                gruppi.removeAt(j);
                unito = true;
            }
        }
    }
    return gruppi;
}

QVector<PuntoGeografico> percorsoFerroviario(const QByteArray& risposta)
{
    const QJsonObject radice = QJsonDocument::fromJson(risposta).object();
    const QJsonArray percorsi = radice.value(QStringLiteral("paths")).toArray();
    if (percorsi.isEmpty())
        return {};
    const QJsonArray coordinate = percorsi.first().toObject()
                                      .value(QStringLiteral("points")).toObject()
                                      .value(QStringLiteral("coordinates")).toArray();
    QVector<PuntoGeografico> punti;
    punti.reserve(coordinate.size());
    for (const QJsonValue& coppia : coordinate)
    {
        const PuntoGeografico p = punto(coppia);
        if (valido(p))
            punti.append(p);
    }
    if (punti.size() < 2)
        return {};
    return punti;
}

bool estremiVicini(const QVector<PuntoGeografico>& percorso, const PuntoGeografico& da, const PuntoGeografico& a)
{
    return percorso.size() >= 2 && distanzaKm(da, percorso.first()) <= distanzaMassimaAggancioKm
           && distanzaKm(a, percorso.last()) <= distanzaMassimaAggancioKm;
}

bool percorsoPlausibile(const QVector<PuntoGeografico>& percorso, const PuntoGeografico& da, const PuntoGeografico& a)
{
    if (percorso.size() < 2)
        return false;
    double lunghezza = 0;
    for (int i = 1; i < percorso.size(); ++i)
        lunghezza += distanzaKm(percorso[i - 1], percorso[i]);
    return lunghezza <= fattoreTracciato * distanzaKm(da, a) + margineTracciatoKm;
}

}
