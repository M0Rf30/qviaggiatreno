#include "parser_json_viaggiatreno.h"

#include <algorithm>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QTimeZone>

namespace
{
//ViaggiaTreno scrive alcuni numeri come stringhe, ad esempio millisDataPartenza
QString testo(const QJsonObject& o, const char* chiave)
{
    const QJsonValue v = o.value(chiave);
    if (v.isString())
        return v.toString().trimmed();
    if (v.isDouble())
        return QString::number(static_cast<qint64>(v.toDouble()));
    return QString();
}

qint64 millis(const QJsonObject& o, const char* chiave)
{
    return testo(o, chiave).toLongLong();
}

int intero(const QJsonObject& o, const char* chiave)
{
    return testo(o, chiave).toInt();
}

bool booleano(const QJsonObject& o, const char* chiave)
{
    return o.value(chiave).toBool();
}

CorsaTreno corsa(const QJsonObject& o)
{
    CorsaTreno c;
    c.numero = testo(o, "numeroTreno");
    c.codiceOrigine = testo(o, "codLocOrig");
    c.descrizioneOrigine = testo(o, "descLocOrig");
    c.millisPartenza = millis(o, "millisDataPartenza");
    return c;
}

FermataTreno fermata(const QJsonObject& o, bool soppressa)
{
    FermataTreno f;
    f.stazione = testo(o, "stazione");
    f.codice = testo(o, "id");
    f.progressivo = intero(o, "progressivo");
    f.ritardo = intero(o, "ritardo");
    f.soppressa = soppressa;
    f.arrivoProgrammatoMillis = millis(o, "orarioArrivo");
    if (f.arrivoProgrammatoMillis == 0)
        f.arrivoProgrammatoMillis = millis(o, "arrivo_teorico");
    f.partenzaProgrammataMillis = millis(o, "orarioPartenza");
    if (f.partenzaProgrammataMillis == 0)
        f.partenzaProgrammataMillis = millis(o, "partenza_teorica");
    f.arrivoRealeMillis = millis(o, "arrivoReale");
    f.partenzaRealeMillis = millis(o, "partenzaReale");
    //"effettiva" è l'orario reale quando la fermata è già stata effettuata
    const qint64 effettiva = millis(o, "effettiva");
    if (f.arrivoRealeMillis == 0 && f.partenzaRealeMillis == 0 && effettiva != 0)
        f.partenzaRealeMillis = effettiva;
    f.effettuata = !soppressa && (f.arrivoRealeMillis != 0 || f.partenzaRealeMillis != 0);
    f.binarioProgrammato = testo(o, "binarioProgrammatoPartenzaDescrizione");
    if (f.binarioProgrammato.isEmpty())
        f.binarioProgrammato = testo(o, "binarioProgrammatoArrivoDescrizione");
    f.binarioReale = testo(o, "binarioEffettivoPartenzaDescrizione");
    if (f.binarioReale.isEmpty())
        f.binarioReale = testo(o, "binarioEffettivoArrivoDescrizione");
    return f;
}
}

QList<CorsaTreno> parseCercaNumeroTreno(const QByteArray& json)
{
    QList<CorsaTreno> corse;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (doc.isObject())
    {
        corse.append(corsa(doc.object()));
    }
    else if (doc.isArray())
    {
        for (const QJsonValue& v : doc.array())
            if (v.isObject())
                corse.append(corsa(v.toObject()));
    }

    //le corse senza numero o senza origine non si possono aprire
    corse.erase(std::remove_if(corse.begin(), corse.end(), [](const CorsaTreno& c) {
        return c.numero.isEmpty() || c.codiceOrigine.isEmpty() || c.millisPartenza == 0;
    }), corse.end());
    return corse;
}

QList<StazioneTrovata> parseAutocompletaStazione(const QByteArray& testo)
{
    QList<StazioneTrovata> stazioni;
    for (const QByteArray& riga : testo.split('\n'))
    {
        const QList<QByteArray> parti = riga.split('|');
        if (parti.size() < 2)
            continue;
        StazioneTrovata s;
        s.nome = QString::fromUtf8(parti.at(0)).trimmed();
        s.codice = QString::fromUtf8(parti.at(1)).trimmed();
        if (!s.nome.isEmpty() && !s.codice.isEmpty())
            stazioni.append(s);
    }
    return stazioni;
}

QList<TrenoTabellone> parseTabellone(const QByteArray& json, bool arrivo)
{
    QList<TrenoTabellone> treni;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray())
        return treni;

    for (const QJsonValue& v : doc.array())
    {
        const QJsonObject o = v.toObject();
        TrenoTabellone t;
        t.numero = testo(o, "numeroTreno");
        t.categoria = testo(o, "categoriaDescrizione");
        if (t.categoria.isEmpty())
            t.categoria = testo(o, "categoria");
        t.origine = testo(o, "origine");
        t.destinazione = testo(o, "destinazione");
        t.codiceOrigine = testo(o, "codOrigine");
        t.dataPartenzaMillis = millis(o, "dataPartenzaTreno");
        t.orarioMillis = millis(o, arrivo ? "orarioArrivo" : "orarioPartenza");
        t.ritardo = intero(o, "ritardo");
        t.cancellato = intero(o, "provvedimento") == 1;
        t.effettuato = arrivo ? booleano(o, "arrivato") : (o.contains("nonPartito") && !booleano(o, "nonPartito"));
        const char* binPrg = arrivo ? "binarioProgrammatoArrivoDescrizione" : "binarioProgrammatoPartenzaDescrizione";
        const char* binEff = arrivo ? "binarioEffettivoArrivoDescrizione" : "binarioEffettivoPartenzaDescrizione";
        t.binarioProgrammato = testo(o, binPrg);
        t.binarioReale = testo(o, binEff);
        treni.append(t);
    }
    return treni;
}

bool parseAndamentoTreno(const QByteArray& json, AndamentoTreno& andamento)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return false;

    const QJsonObject o = doc.object();
    andamento.numero = testo(o, "numeroTreno");
    andamento.categoria = testo(o, "categoriaDescrizione");
    if (andamento.categoria.isEmpty())
        andamento.categoria = testo(o, "categoria");
    andamento.origine = testo(o, "origine");
    andamento.destinazione = testo(o, "destinazione");
    andamento.ritardo = intero(o, "ritardo");
    andamento.stazioneUltimoRilevamento = testo(o, "stazioneUltimoRilevamento");
    andamento.oraUltimoRilevamentoMillis = millis(o, "oraUltimoRilevamento");
    andamento.arrivato = booleano(o, "arrivato");
    andamento.nonPartito = booleano(o, "nonPartito");
    andamento.cancellato = testo(o, "subTitle").contains("cancellat", Qt::CaseInsensitive);

    //le fermate soppresse si mescolano a quelle regolari nell'ordine del percorso
    andamento.fermate.clear();
    for (const QJsonValue& v : o.value("fermate").toArray())
        andamento.fermate.append(fermata(v.toObject(), false));
    for (const QJsonValue& v : o.value("fermateSoppresse").toArray())
        andamento.fermate.append(fermata(v.toObject(), true));
    std::stable_sort(andamento.fermate.begin(), andamento.fermate.end(),
                     [](const FermataTreno& a, const FermataTreno& b) { return a.progressivo < b.progressivo; });
    return true;
}

QList<CorsaTreno> parseCercaNumeroTrenoAutocomplete(const QByteArray& testo)
{
    QList<CorsaTreno> corse;
    for (const QByteArray& riga : testo.split('\n'))
    {
        const QList<QByteArray> parti = riga.split('|');
        if (parti.size() < 2)
            continue;

        //il valore è NUMERO-CODICE-MILLIS; il codice stazione non contiene trattini
        const QList<QByteArray> valore = parti.at(1).trimmed().split('-');
        if (valore.size() < 3)
            continue;

        CorsaTreno c;
        c.numero = QString::fromUtf8(valore.first()).trimmed();
        c.codiceOrigine = QString::fromUtf8(valore.at(1)).trimmed();
        c.millisPartenza = valore.last().trimmed().toLongLong();

        //la descrizione è "NUMERO - ORIGINE - DATA"
        const QStringList descrizione = QString::fromUtf8(parti.at(0)).split(" - ");
        if (descrizione.size() >= 2)
            c.descrizioneOrigine = descrizione.at(1).trimmed();

        if (!c.numero.isEmpty() && !c.codiceOrigine.isEmpty() && c.millisPartenza != 0)
            corse.append(c);
    }
    return corse;
}

namespace
{
//HH:mm nell'ora italiana; vuoto se l'orario non c'è
QString oraItaliana(qint64 millis)
{
    if (millis == 0)
        return QString();
    return QDateTime::fromMSecsSinceEpoch(millis, QTimeZone("Europe/Rome")).toString("HH:mm");
}

//orario previsto più il ritardo della fermata, per le fermate non ancora effettuate
QString oraStimata(qint64 programmata, int ritardo)
{
    if (programmata == 0)
        return QString();
    return oraItaliana(programmata + static_cast<qint64>(ritardo) * 60000);
}

//stessa frase usata per i treni Italo
QString frasiRitardo(int minuti)
{
    if (!minuti)
        return QStringLiteral("in orario");
    return QStringLiteral("%1 minut%2 in %3").arg(qAbs(minuti))
            .arg(qAbs(minuti) == 1 ? "o" : "i").arg(minuti < 0 ? "anticipo" : "ritardo");
}
}

void impostaDatiTreno(const AndamentoTreno& andamento, TrenoVT::DatiTreno& treno)
{
    treno.inizializza();

    treno.impostaNumeroTreno(andamento.categoria.isEmpty() ? andamento.numero
                             : QStringLiteral("%1 %2").arg(andamento.categoria, andamento.numero));
    treno.impostaCategoriaTreno(andamento.categoria);
    treno.impostaDato(TrenoVT::dtPartenza, andamento.origine);
    treno.impostaDato(TrenoVT::dtArrivo, andamento.destinazione);

    if (andamento.cancellato)
        treno.impostaStatoTreno(TrenoVT::TrenoCancellato);
    else if (andamento.nonPartito)
        treno.impostaStatoTreno(TrenoVT::TrenoNonPartito);
    else if (andamento.arrivato)
        treno.impostaStatoTreno(TrenoVT::TrenoArrivato);
    else
        treno.impostaStatoTreno(TrenoVT::TrenoInViaggio);

    if (!andamento.cancellato)
        treno.impostaDato(TrenoVT::dtRitardoTransito, frasiRitardo(andamento.ritardo));

    if (andamento.oraUltimoRilevamentoMillis != 0)
    {
        treno.impostaDato(TrenoVT::dtUltimoRilevamento, andamento.stazioneUltimoRilevamento);
        treno.impostaDato(TrenoVT::dtOrarioTransito, oraItaliana(andamento.oraUltimoRilevamentoMillis));
    }

    if (!andamento.fermate.isEmpty())
    {
        const FermataTreno& prima = andamento.fermate.first();
        const FermataTreno& ultima = andamento.fermate.last();
        treno.impostaDato(TrenoVT::dtOrarioPartenzaProgrammato, oraItaliana(prima.partenzaProgrammataMillis));
        treno.impostaDato(TrenoVT::dtOrarioPartenzaReale, oraItaliana(prima.partenzaRealeMillis));
        treno.impostaDato(TrenoVT::dtBinarioPartenzaProgrammato, prima.binarioProgrammato);
        treno.impostaDato(TrenoVT::dtBinarioPartenzaReale, prima.binarioReale);

        treno.impostaDato(TrenoVT::dtOrarioArrivoProgrammato, oraItaliana(ultima.arrivoProgrammatoMillis));
        treno.impostaDato(TrenoVT::dtBinarioArrivoProgrammato, ultima.binarioProgrammato);
        treno.impostaDato(TrenoVT::dtBinarioArrivoReale, ultima.binarioReale);
        if (andamento.arrivato)
            treno.impostaDato(TrenoVT::dtOrarioArrivo, oraItaliana(ultima.arrivoRealeMillis));
        else
            treno.impostaDato(TrenoVT::dtOrarioArrivo, oraStimata(ultima.arrivoProgrammatoMillis, ultima.ritardo));
    }

    for (const FermataTreno& f : andamento.fermate)
    {
        auto* fermata = new TrenoVT::Fermata;
        fermata->impostaNomeFermata(f.stazione);
        if (f.soppressa)
            fermata->impostaSoppressa(true);
        else
            fermata->impostaEffetuata(f.effettuata);
        fermata->impostaBinarioProgrammato(f.binarioProgrammato);
        fermata->impostaBinarioReale(f.binarioReale);

        const qint64 programmata = f.arrivoProgrammatoMillis ? f.arrivoProgrammatoMillis : f.partenzaProgrammataMillis;
        fermata->impostaOraArrivoProgrammata(oraItaliana(programmata));
        if (f.effettuata)
            fermata->impostaOraArrivoReale(oraItaliana(f.arrivoRealeMillis ? f.arrivoRealeMillis : f.partenzaRealeMillis));
        else if (!f.soppressa)
            fermata->impostaOraArrivoStimata(oraStimata(programmata, f.ritardo));

        treno.aggiungiFermata(fermata);
    }
}

QList<StazioneVT::DatiTreno> righeTabellone(const QList<TrenoTabellone>& righe, bool arrivo)
{
    QList<StazioneVT::DatiTreno> treni;
    for (const TrenoTabellone& r : righe)
    {
        StazioneVT::DatiTreno treno;
        treno.impostaCategoria(r.categoria);
        treno.impostaNumero(r.numero);
        treno.impostaCodiceOrigine(r.codiceOrigine);
        treno.impostaStazione(arrivo ? r.origine : r.destinazione);
        treno.impostaBinarioProgrammato(r.binarioProgrammato);
        treno.impostaBinarioReale(r.binarioReale);
        treno.impostaOrario(oraItaliana(r.orarioMillis));
        treno.impostaRitardo(QString::number(r.ritardo));
        treni.append(treno);
    }
    return treni;
}

QString sostituisciNomeStazione(const QString& nome)
{
    if (nome.contains("M N CADORNA"))
        return QString(nome).replace("M N CADORNA", "MILANO NORD CADORNA", Qt::CaseInsensitive);
    if (nome.contains("CAMNAGO LENTATE"))
        return QString(nome).replace("CAMNAGO LENTATE", "CAMNAGO-LENTATE", Qt::CaseInsensitive);

    return nome;
}
