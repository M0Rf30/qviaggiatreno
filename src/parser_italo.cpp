#include "parser_italo.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTime>
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
bool testo(const QJsonObject& oggetto, const QString& chiave, bool richiesto = false)
{
    const QJsonValue valore = oggetto.value(chiave);
    return richiesto ? valore.isString() && !valore.toString().trimmed().isEmpty()
                     : valore.isUndefined() || valore.isNull() || valore.isString();
}

bool ora(const QJsonObject& oggetto, const QString& chiave, bool richiesta = false)
{
    if (!testo(oggetto, chiave, richiesta))
        return false;
    const QString valore = oggetto.value(chiave).toString();
    return (!richiesta && valore.isEmpty()) || QTime::fromString(valore, "HH:mm").isValid();
}

bool stazioneValida(const QJsonObject& stazione)
{
    const QJsonValue ordine = stazione.value("StationNumber");
    const double numero = ordine.toDouble(-1);
    return testo(stazione, "LocationCode", true) && testo(stazione, "LocationDescription", true)
            && ordine.isDouble() && numero >= 0 && numero <= std::numeric_limits<int>::max()
            && std::floor(numero) == numero
            && ora(stazione, "EstimatedArrivalTime") && ora(stazione, "ActualArrivalTime")
            && ora(stazione, "EstimatedDepartureTime") && ora(stazione, "ActualDepartureTime")
            && testo(stazione, "ActualArrivalPlatform");
}

QString ritardo(int minuti)
{
    if (!minuti)
        return QStringLiteral("in orario");
    return QStringLiteral("%1 minut%2 in %3").arg(qAbs(minuti))
            .arg(qAbs(minuti) == 1 ? "o" : "i").arg(minuti < 0 ? "anticipo" : "ritardo");
}
}

bool ParserItalo::analizza(const QByteArray& risposta, const QString& numero, QString& errore)
{
    errore.clear();
    QJsonParseError erroreJson;
    const QJsonDocument documento = QJsonDocument::fromJson(risposta, &erroreJson);
    if (erroreJson.error != QJsonParseError::NoError || !documento.isObject())
    {
        errore = QStringLiteral("Risposta JSON Italo non valida: %1").arg(erroreJson.errorString());
        return false;
    }

    const QJsonObject radice = documento.object();
    if (!radice.value("IsEmpty").isBool())
    {
        errore = QStringLiteral("Campo IsEmpty mancante o non valido nella risposta Italo");
        return false;
    }

    ParserItalo risultato;
    if (radice.value("IsEmpty").toBool())
    {
        risultato.m_riepilogo.impostaNumeroTreno(numero);
        risultato.m_riepilogo.impostaStatoTreno(TrenoVT::TrenoNonPrevisto);
        *this = risultato;
        return true;
    }

    const QJsonObject treno = radice.value("TrainSchedule").toObject();
    const QJsonObject partenza = treno.value("StazionePartenza").toObject();
    const QJsonObject situazione = treno.value("Distruption").toObject();
    const QJsonValue valoreRitardo = situazione.value("DelayAmount");
    const double minuti = valoreRitardo.toDouble();
    bool numeroValido = false;
    const uint numeroRichiesto = numero.toUInt(&numeroValido);
    if (!numeroValido || !numeroRichiesto || !testo(treno, "TrainNumber", true)
            || treno.value("TrainNumber").toString().toUInt() != numeroRichiesto
            || !testo(treno, "DepartureStation", true) || !testo(treno, "DepartureStationDescription", true)
            || !testo(treno, "ArrivalStation", true) || !testo(treno, "ArrivalStationDescription", true)
            || !ora(treno, "DepartureDate", true) || !ora(treno, "ArrivalDate", true)
            || !ora(radice, "LastUpdate", true) || !stazioneValida(partenza)
            || partenza.value("LocationCode") != treno.value("DepartureStation")
            || !treno.value("StazioniFerme").isArray() || !treno.value("StazioniNonFerme").isArray()
            || !situazione.value("Warning").isBool() || !valoreRitardo.isDouble()
            || minuti <= std::numeric_limits<int>::min() || minuti > std::numeric_limits<int>::max()
            || std::floor(minuti) != minuti)
    {
        errore = QStringLiteral("Dati del treno mancanti o non validi nella risposta Italo");
        return false;
    }

    QList<QJsonObject> effettuate, previste;
    auto leggiStazioni = [](const QJsonArray& elementi, QList<QJsonObject>& stazioni)
    {
        for (const QJsonValue& elemento : elementi)
        {
            if (!elemento.isObject() || !stazioneValida(elemento.toObject()))
                return false;
            stazioni.append(elemento.toObject());
        }
        std::sort(stazioni.begin(), stazioni.end(), [](const QJsonObject& a, const QJsonObject& b)
        {
            return a.value("StationNumber").toInt() < b.value("StationNumber").toInt();
        });
        return true;
    };
    if (!leggiStazioni(treno.value("StazioniFerme").toArray(), effettuate)
            || !leggiStazioni(treno.value("StazioniNonFerme").toArray(), previste))
    {
        errore = QStringLiteral("Dati delle fermate non validi nella risposta Italo");
        return false;
    }

    QList<QJsonObject> stazioni = effettuate;
    stazioni.append(previste);
    int ordine = partenza.value("StationNumber").toInt();
    for (const QJsonObject& stazione : stazioni)
    {
        if (stazione.value("StationNumber").toInt() <= ordine)
        {
            errore = QStringLiteral("Ordine delle fermate non valido nella risposta Italo");
            return false;
        }
        ordine = stazione.value("StationNumber").toInt();
    }
    if (stazioni.isEmpty() || stazioni.last().value("LocationCode") != treno.value("ArrivalStation"))
    {
        errore = QStringLiteral("Stazione di arrivo mancante nella risposta Italo");
        return false;
    }

    const bool arrivato = previste.isEmpty();
    const bool partito = arrivato || !effettuate.isEmpty()
            || !partenza.value("ActualDepartureTime").toString().isEmpty();
    const bool avviso = situazione.value("Warning").toBool();
    TrenoVT::DatiTreno& dati = risultato.m_riepilogo;
    dati.impostaNumeroTreno(QStringLiteral("Italo %1").arg(treno.value("TrainNumber").toString()));
    dati.impostaCategoriaTreno("Italo");
    dati.impostaStatoTreno(avviso ? TrenoVT::DatiSconosciuti : arrivato ? TrenoVT::TrenoArrivato
                                           : partito ? TrenoVT::TrenoInViaggio : TrenoVT::TrenoNonPartito);
    dati.impostaDato(TrenoVT::dtPartenza, treno.value("DepartureStationDescription").toString());
    dati.impostaDato(TrenoVT::dtArrivo, treno.value("ArrivalStationDescription").toString());
    dati.impostaDato(TrenoVT::dtOrarioPartenzaProgrammato, treno.value("DepartureDate").toString());
    dati.impostaDato(TrenoVT::dtOrarioArrivoProgrammato, treno.value("ArrivalDate").toString());
    if (partito)
        dati.impostaDato(TrenoVT::dtOrarioPartenzaReale, partenza.value("ActualDepartureTime").toString());
    if (arrivato)
        dati.impostaDato(TrenoVT::dtOrarioArrivo, stazioni.last().value("ActualArrivalTime").toString());
    dati.impostaDato(TrenoVT::dtBinarioPartenzaReale, partenza.value("ActualArrivalPlatform").toString());
    dati.impostaDato(TrenoVT::dtBinarioArrivoReale, stazioni.last().value("ActualArrivalPlatform").toString());
    if (avviso)
        dati.impostaDato(TrenoVT::dtProvvedimenti, QStringLiteral("Italo segnala dati di circolazione non aggiornati"));
    else
        dati.impostaDato(TrenoVT::dtRitardoTransito, ritardo(static_cast<int>(minuti)));

    //Leg indica la prossima fermata: non e' un rilevamento gia' effettuato.
    if (partito)
    {
        const QJsonObject ultima = effettuate.isEmpty() ? partenza : effettuate.last();
        dati.impostaDato(TrenoVT::dtUltimoRilevamento, ultima.value("LocationDescription").toString());
        const QString oraPartenza = ultima.value("ActualDepartureTime").toString();
        dati.impostaDato(TrenoVT::dtOrarioTransito, arrivato || oraPartenza.isEmpty()
                        ? ultima.value("ActualArrivalTime").toString() : oraPartenza);
    }

    stazioni.prepend(partenza);
    for (int i = 0; i < stazioni.count(); ++i)
    {
        const QJsonObject& stazione = stazioni.at(i);
        TrenoVT::Fermata fermata;
        fermata.impostaNomeFermata(stazione.value("LocationDescription").toString());
        fermata.impostaEffetuata(i == 0 ? partito : i <= effettuate.count());
        //L'origine ha un orario di arrivo fittizio (01:00), da non visualizzare.
        if (i != 0)
        {
            fermata.impostaOraArrivoProgrammata(stazione.value("EstimatedArrivalTime").toString());
            if (fermata.effettuata())
                fermata.impostaOraArrivoReale(stazione.value("ActualArrivalTime").toString());
            else
                fermata.impostaOraArrivoStimata(stazione.value("ActualArrivalTime").toString());
        }
        fermata.impostaBinarioReale(stazione.value("ActualArrivalPlatform").toString());
        risultato.m_fermate.append(fermata);
    }
    risultato.m_aggiornamento = radice.value("LastUpdate").toString();
    *this = risultato;
    return true;
}

void ParserItalo::aggiornaTreno(TrenoVT::DatiTreno& treno) const
{
    treno = m_riepilogo;
    for (const TrenoVT::Fermata& fermata : m_fermate)
        treno.aggiungiFermata(new TrenoVT::Fermata(fermata));
}

void ParserItalo::aggiornaLista(ListaVT::DatiTreno& treno) const
{
    treno.cancella();
    treno.impostaStatoTreno(m_riepilogo.statoTreno());
    treno.impostaDato(ListaVT::dtCategoria, m_riepilogo.categoriaTreno());
    const QPair<ListaVT::Dati, TrenoVT::Dati> corrispondenze[] = {
        {ListaVT::dtOrigine, TrenoVT::dtPartenza},
        {ListaVT::dtDestinazione, TrenoVT::dtArrivo},
        {ListaVT::dtPartenzaProgrammata, TrenoVT::dtOrarioPartenzaProgrammato},
        {ListaVT::dtPartenzaEffettiva, TrenoVT::dtOrarioPartenzaReale},
        {ListaVT::dtArrivoProgrammato, TrenoVT::dtOrarioArrivoProgrammato},
        {ListaVT::dtArrivoEffettivo, TrenoVT::dtOrarioArrivo},
        {ListaVT::dtUltimoRilevamento, TrenoVT::dtUltimoRilevamento},
        {ListaVT::dtOrarioTransito, TrenoVT::dtOrarioTransito},
        {ListaVT::dtRitardoTransito, TrenoVT::dtRitardoTransito}
    };
    for (const auto& coppia : corrispondenze)
        treno.impostaDato(coppia.first, m_riepilogo.dato(coppia.second));
    if (!m_riepilogo.dato(TrenoVT::dtProvvedimenti).isEmpty())
        treno.impostaDato(ListaVT::dtRitardoTransito, m_riepilogo.dato(TrenoVT::dtProvvedimenti));
    for (const TrenoVT::Fermata& fermata : m_fermate)
        if (fermata.effettuata())
        {
            treno.impostaDato(ListaVT::dtUltimaFermata, fermata.nomeFermata());
            treno.impostaDato(ListaVT::dtOrarioFermataProgrammato, fermata.oraArrivoProgrammata());
            treno.impostaDato(ListaVT::dtOrarioFermataEffettivo, fermata.oraArrivoReale());
        }
}
