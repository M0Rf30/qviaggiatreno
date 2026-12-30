/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef MAPPA_CORE_H
#define MAPPA_CORE_H

#include <optional>

#include <QByteArray>
#include <QList>
#include <QPointF>
#include <QString>
#include <QVector>

//funzioni pure per le mappe: catalogo stazioni, proiezione, raggruppamento e tracciati ferroviari
namespace Mappa
{

//coordinate geografiche in gradi decimali
struct PuntoGeografico
{
    double lat = 0;
    double lon = 0;
};

//stazione con posizione nel catalogo (formato CODICE,NOME,LAT,LON)
struct StazioneLocalizzata
{
    QString nome;
    QString codice;
    PuntoGeografico posizione;
};

//stazioni vicine sulla mappa; il centro è in pixel del mondo al livello di zoom usato per il raggruppamento
struct Gruppo
{
    QPointF centro;
    QVector<int> indici;
};

//le righe senza coordinate non vengono restituite: non possono essere disegnate
QList<StazioneLocalizzata> leggiCatalogo(const QString& csv);

//nome normalizzato per i confronti: senza accenti, solo lettere e cifre, maiuscolo
QString confrontoNomi(const QString& nome);

//posizione della prima stazione del catalogo con lo stesso nome
std::optional<PuntoGeografico> posizioneStazione(const QList<StazioneLocalizzata>& catalogo, const QString& nome);

//posizione solo se il nome corrisponde a una sola posizione distinta
std::optional<PuntoGeografico> posizioneStazioneUnica(const QList<StazioneLocalizzata>& catalogo, const QString& nome);

//proiezione Web Mercator in pixel del mondo (lato 256 * 2^zoom)
QPointF proiezioneMercatore(const PuntoGeografico& punto, double zoom);
PuntoGeografico proiezioneInversa(const QPointF& mondo, double zoom);

double distanzaKm(const PuntoGeografico& a, const PuntoGeografico& b);

//raggruppa i punti in celle quadrate di cellaPx pixel, poi unisce i gruppi i cui centri sono troppo vicini
QList<Gruppo> raggruppa(const QList<QPointF>& punti, double cellaPx = 56.0);

//coordinate del primo percorso della risposta di OpenRailRouting (GeoJSON, [lon,lat]); vuoto se assente
QVector<PuntoGeografico> percorsoFerroviario(const QByteArray& risposta);

bool estremiVicini(const QVector<PuntoGeografico>& percorso, const PuntoGeografico& da, const PuntoGeografico& a);

bool riprovaConQualsiasiBinario(bool giaRiprovato, int statoHttp, bool rispostaRiuscita, bool percorsoAssente);

//un tracciato è accettato solo se non è molto più lungo del percorso in linea d'aria
bool percorsoPlausibile(const QVector<PuntoGeografico>& percorso, const PuntoGeografico& da, const PuntoGeografico& a);
}

#endif // MAPPA_CORE_H
