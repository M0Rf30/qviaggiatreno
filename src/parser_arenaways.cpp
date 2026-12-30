#include "parser_arenaways.h"

#include "parser_json_viaggiatreno.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QRegularExpressionMatch>

#include <algorithm>

namespace
{
//estrae le stringhe dei chunk Next.js, già decodificate dal JSON in cui sono scritte
QStringList chunkPagina(const QByteArray& pagina, QString& errore)
{
    const QString html = QString::fromUtf8(pagina);
    const QString prefisso = QStringLiteral("self.__next_f.push([1,");
    QStringList chunk;
    int indice = 0;
    while ((indice = html.indexOf(prefisso, indice)) >= 0)
    {
        const int inizio = indice + prefisso.size();
        if (inizio >= html.size() || html.at(inizio) != QLatin1Char('"'))
        {
            errore = QStringLiteral("Arenaways: dati della pagina non validi");
            return {};
        }
        int fine = inizio + 1;
        bool escape = false;
        while (fine < html.size() && (escape || html.at(fine) != QLatin1Char('"')))
        {
            escape = !escape && html.at(fine) == QLatin1Char('\\');
            ++fine;
        }
        if (fine >= html.size())
        {
            errore = QStringLiteral("Arenaways: dati della pagina incompleti");
            return {};
        }
        indice = fine + 1;
        const QByteArray stringa = "[" + html.mid(inizio, fine - inizio + 1).toUtf8() + "]";
        const QJsonDocument documento = QJsonDocument::fromJson(stringa);
        if (documento.isArray() && documento.array().first().isString())
            chunk.append(documento.array().first().toString());
    }
    return chunk;
}

//primo oggetto con trainNumber uguale al numero richiesto e la chiave trainData
QJsonObject trovaTreno(const QJsonValue& valore, const QString& numero)
{
    if (valore.isObject())
    {
        const QJsonObject oggetto = valore.toObject();
        const QJsonValue numeroTreno = oggetto.value("trainNumber");
        const QString testo = numeroTreno.isDouble() ? QString::number(static_cast<qlonglong>(numeroTreno.toDouble()))
                                                     : numeroTreno.toString();
        if (testo == numero && oggetto.contains("trainData"))
            return oggetto;
        for (auto it = oggetto.constBegin(); it != oggetto.constEnd(); ++it)
        {
            const QJsonObject trovato = trovaTreno(it.value(), numero);
            if (!trovato.isEmpty())
                return trovato;
        }
    }
    else if (valore.isArray())
    {
        for (const QJsonValue& elemento : valore.toArray())
        {
            const QJsonObject trovato = trovaTreno(elemento, numero);
            if (!trovato.isEmpty())
                return trovato;
        }
    }
    return {};
}

void raccogliNumeri(const QJsonValue& valore, QStringList& numeri)
{
    static const QRegularExpression percorso(QStringLiteral("\\A/treno/([0-9]+)\\z"));
    if (valore.isObject())
    {
        const QJsonObject oggetto = valore.toObject();
        const QRegularExpressionMatch corrispondenza = percorso.match(oggetto.value("href").toString());
        if (corrispondenza.hasMatch())
            numeri.append(corrispondenza.captured(1));
        for (auto it = oggetto.constBegin(); it != oggetto.constEnd(); ++it)
            raccogliNumeri(it.value(), numeri);
    }
    else if (valore.isArray())
    {
        for (const QJsonValue& elemento : valore.toArray())
            raccogliNumeri(elemento, numeri);
    }
}

//istante (ora italiana) di un evento con campo Time in formato ISO con offset
QDateTime istante(const QJsonObject& evento)
{
    const QDateTime utc = QDateTime::fromString(evento.value("Time").toString(), Qt::ISODate);
    if (!utc.isValid())
        return utc;
    return fusoRoma().isValid() ? utc.toTimeZone(fusoRoma()) : utc.toLocalTime();
}

//istante reale: l'orario programmato più il ritardo indicato dalla pagina
QDateTime istanteReale(const QJsonObject& evento)
{
    const QDateTime programmato = istante(evento);
    return programmato.isValid() ? programmato.addSecs(evento.value("Delay").toInt() * 60) : programmato;
}

QString orario(const QDateTime& istante)
{
    return istante.isValid() ? istante.toString(QStringLiteral("HH:mm")) : QString();
}

QString ritardo(int minuti)
{
    if (!minuti)
        return QStringLiteral("in orario");
    return QStringLiteral("%1 minut%2 in %3").arg(qAbs(minuti))
            .arg(qAbs(minuti) == 1 ? "o" : "i").arg(minuti < 0 ? "anticipo" : "ritardo");
}

//binario indicato per la fermata: quello di arrivo, altrimenti quello di partenza
QString binario(const QJsonObject& tappa)
{
    const QString arrivo = tappa.value("Arrival").toObject().value("Platform").toString();
    return arrivo.isEmpty() ? tappa.value("Departure").toObject().value("Platform").toString() : arrivo;
}
}

bool ParserArenaways::analizzaTreno(const QByteArray& pagina, const QString& numero, QString& errore)
{
    errore.clear();
    m_riepilogo = TrenoVT::DatiTreno();
    m_fermate.clear();
    m_tappe.clear();
    m_nonPrevisto = false;

    const QStringList chunk = chunkPagina(pagina, errore);
    if (!errore.isEmpty())
        return false;
    for (const QString& testo : chunk)
    {
        const int due = testo.indexOf(QLatin1Char(':'));
        if (due < 0 || !testo.contains(QStringLiteral("\"trainData\"")))
            continue;
        const QJsonDocument documento = QJsonDocument::fromJson(testo.mid(due + 1).toUtf8());
        const QJsonValue radice = documento.isArray() ? QJsonValue(documento.array()) : QJsonValue(documento.object());
        const QJsonObject props = trovaTreno(radice, numero);
        if (props.isEmpty())
            continue;
        if (props.value("unavailable").toBool())
        {
            errore = QStringLiteral("Arenaways: dati in tempo reale non disponibili");
            return false;
        }
        const QJsonValue dati = props.value("trainData");
        if (dati.isNull())
        {
            m_nonPrevisto = true;
            m_riepilogo.impostaNumeroTreno(numero);
            m_riepilogo.impostaStatoTreno(TrenoVT::TrenoNonPrevisto);
            return true;
        }
        if (!dati.isObject())
        {
            errore = QStringLiteral("Arenaways: dati del treno non validi");
            return false;
        }
        return analizzaDati(dati.toObject(), numero, errore);
    }
    errore = QStringLiteral("Arenaways: dati del treno assenti nella pagina");
    return false;
}

bool ParserArenaways::analizzaDati(const QJsonObject& dati, const QString& numero, QString& errore)
{
    const QJsonObject intestazione = dati.value("TrainHeader").toObject();
    const QJsonArray percorso = dati.value("Path").toArray();
    if (intestazione.isEmpty() || percorso.isEmpty())
    {
        errore = QStringLiteral("Arenaways: percorso del treno mancante");
        return false;
    }
    QList<QJsonObject> tappe;
    for (const QJsonValue& valore : percorso)
    {
        if (!valore.isObject() || valore.toObject().value("PlaceName").toString().isEmpty())
        {
            errore = QStringLiteral("Arenaways: fermata del treno non valida");
            return false;
        }
        tappe.append(valore.toObject());
    }
    m_tappe = tappe;

    const QJsonObject primo = tappe.first();
    const QJsonObject ultimo = tappe.last();
    const bool partito = primo.value("Departed").toBool();
    const bool arrivato = ultimo.value("Arrived").toBool();
    const QJsonObject rilevamento = intestazione.value("LastCheck").toObject();
    const int ritardoMinuti = rilevamento.value("Delay").toInt();

    m_riepilogo.impostaNumeroTreno(numero);
    m_riepilogo.impostaCategoriaTreno(QStringLiteral("Arenaways"));
    m_riepilogo.impostaStatoTreno(arrivato ? TrenoVT::TrenoArrivato
                                  : partito ? TrenoVT::TrenoInViaggio : TrenoVT::TrenoNonPartito);
    m_riepilogo.impostaDato(TrenoVT::dtPartenza, primo.value("PlaceName").toString());
    m_riepilogo.impostaDato(TrenoVT::dtArrivo, ultimo.value("PlaceName").toString());
    m_riepilogo.impostaDato(TrenoVT::dtOrarioPartenzaProgrammato, orario(istante(primo.value("Departure").toObject())));
    m_riepilogo.impostaDato(TrenoVT::dtOrarioArrivoProgrammato, orario(istante(ultimo.value("Arrival").toObject())));
    if (partito)
        m_riepilogo.impostaDato(TrenoVT::dtOrarioPartenzaReale,
                                orario(istanteReale(primo.value("Departure").toObject())));
    if (arrivato)
        m_riepilogo.impostaDato(TrenoVT::dtOrarioArrivo, orario(istanteReale(ultimo.value("Arrival").toObject())));
    m_riepilogo.impostaDato(TrenoVT::dtBinarioPartenzaReale, binario(primo));
    m_riepilogo.impostaDato(TrenoVT::dtBinarioArrivoReale, binario(ultimo));
    m_riepilogo.impostaDato(TrenoVT::dtRitardoTransito, ritardo(ritardoMinuti));
    m_riepilogo.impostaDato(TrenoVT::dtUltimoRilevamento, rilevamento.value("PlaceName").toString());
    m_riepilogo.impostaDato(TrenoVT::dtOrarioTransito, orario(istante(rilevamento)));

    for (int i = 0; i < tappe.count(); ++i)
    {
        const QJsonObject& tappa = tappe.at(i);
        const QJsonObject arrivo = tappa.value("Arrival").toObject();
        const bool effettuata = tappa.value("Arrived").toBool() || tappa.value("Departed").toBool();
        TrenoVT::Fermata fermata;
        fermata.impostaNomeFermata(tappa.value("PlaceName").toString());
        fermata.impostaEffetuata(effettuata);
        //l'origine non ha un arrivo reale da mostrare
        if (i != 0)
        {
            fermata.impostaOraArrivoProgrammata(orario(istante(arrivo)));
            if (tappa.value("Arrived").toBool())
                fermata.impostaOraArrivoReale(orario(istanteReale(arrivo)));
        }
        fermata.impostaBinarioReale(binario(tappa));
        m_fermate.append(fermata);
    }
    return true;
}

bool ParserArenaways::analizzaTratta(const QByteArray& pagina, QStringList& numeri, QString& errore)
{
    numeri.clear();
    errore.clear();
    const QStringList chunk = chunkPagina(pagina, errore);
    if (!errore.isEmpty())
        return false;
    for (const QString& testo : chunk)
    {
        if (testo.indexOf(QLatin1Char(':')) < 0)
            continue;
        if (testo.contains(QStringLiteral("\"title\":\"No trains on this route\"")))
            return true;
        if (testo.contains(QStringLiteral("\"title\":\"Live data unavailable\"")))
        {
            errore = QStringLiteral("Arenaways: dati in tempo reale non disponibili");
            return false;
        }
        if (!testo.contains(QStringLiteral("\"children\":\"Trains today\"")))
            continue;
        const QJsonDocument documento = QJsonDocument::fromJson(testo.mid(testo.indexOf(QLatin1Char(':')) + 1).toUtf8());
        raccogliNumeri(documento.isArray() ? QJsonValue(documento.array()) : QJsonValue(documento.object()), numeri);
        numeri.removeDuplicates();
        if (numeri.isEmpty())
        {
            errore = QStringLiteral("Arenaways: link dei treni assenti nei risultati della tratta");
            return false;
        }
        return true;
    }
    errore = QStringLiteral("Arenaways: dati della tratta assenti nella pagina");
    return false;
}

void ParserArenaways::aggiornaLista(ListaVT::DatiTreno& treno) const
{
    TrenoVT::DatiTreno dati;
    aggiornaTreno(dati);
    treno.aggiornaDaTreno(dati);
}

void ParserArenaways::aggiornaTreno(TrenoVT::DatiTreno& treno) const
{
    treno = m_riepilogo;
    for (const TrenoVT::Fermata& fermata : m_fermate)
        treno.aggiungiFermata(new TrenoVT::Fermata(fermata));
}

QList<QPair<QString, QString>> ParserArenaways::tratteStazione(const QString& codiceStazione)
{
    //nomi usati dalle pagine delle tratte per le fermate della linea Cuneo-Savigliano
    static const QHash<QString, QString> nomi = {
        {QStringLiteral("S00610"), QStringLiteral("cuneo")},
        {QStringLiteral("S00704"), QStringLiteral("busca")},
        {QStringLiteral("S00702"), QStringLiteral("costigliole saluzzo")},
        {QStringLiteral("S00701"), QStringLiteral("verzuolo")},
        {QStringLiteral("S00700"), QStringLiteral("manta")},
        {QStringLiteral("S00547"), QStringLiteral("saluzzo")},
        {QStringLiteral("S00604"), QStringLiteral("savigliano")},
    };
    const QString nome = nomi.value(codiceStazione);
    if (nome.isEmpty())
        return {};
    const QString cuneo = QStringLiteral("cuneo");
    const QString savigliano = QStringLiteral("savigliano");
    const QList<QPair<QString, QString>> candidate = {
        {cuneo, savigliano}, {savigliano, cuneo},
        {nome, cuneo}, {nome, savigliano}, {cuneo, nome}, {savigliano, nome},
    };
    QList<QPair<QString, QString>> tratte;
    for (const QPair<QString, QString>& tratta : candidate)
        if (tratta.first != tratta.second && !tratte.contains(tratta))
            tratte.append(tratta);
    return tratte;
}

bool ParserArenaways::rigaStazione(const QString& nomeStazione, bool arrivi, StazioneVT::DatiTreno& riga) const
{
    if (m_tappe.isEmpty())
        return false;
    const qsizetype ultimo = m_tappe.size() - 1;
    //sul tabellone di arrivi la controparte e' l'origine, su quello di partenze la destinazione
    const QString controparte = m_tappe.at(arrivi ? 0 : ultimo).value("PlaceName").toString();
    for (qsizetype i = 0; i < m_tappe.size(); ++i)
    {
        const QJsonObject& tappa = m_tappe.at(i);
        if (tappa.value("PlaceName").toString().compare(nomeStazione, Qt::CaseInsensitive) != 0)
            continue;
        //un treno non arriva alla sua origine e non riparte dalla sua destinazione
        if ((arrivi && i == 0) || (!arrivi && i == ultimo))
            continue;
        const QJsonObject evento = tappa.value(arrivi ? "Arrival" : "Departure").toObject();
        const QDateTime programmato = istante(evento);
        riga.impostaCategoria(QStringLiteral("Arenaways"));
        riga.impostaNumero(m_riepilogo.numeroTreno());
        riga.impostaCodiceOrigine(QStringLiteral("Arenaways"));
        riga.impostaStazione(controparte);
        riga.impostaOrario(orario(programmato));
        riga.impostaOrarioMillis(programmato.isValid() ? programmato.toMSecsSinceEpoch() : 0);
        riga.impostaBinarioReale(evento.value("Platform").toString());
        riga.impostaRitardo(QString::number(evento.value("Delay").toInt()));
        return true;
    }
    return false;
}

QList<StazioneVT::DatiTreno> ParserArenaways::unisci(const QList<StazioneVT::DatiTreno>& viaggiatreno,
                                                   const QList<StazioneVT::DatiTreno>& arenaways)
{
    //stessa corsa: stesso numero, orario entro un minuto e stessa controparte (una controparte vuota vale per tutte)
    auto stessaCorsa = [](const StazioneVT::DatiTreno& a, const StazioneVT::DatiTreno& b)
    {
        if (a.numero() != b.numero())
            return false;
        const bool millisValidi = a.orarioMillis() != 0 && b.orarioMillis() != 0;
        if (millisValidi ? qAbs(a.orarioMillis() - b.orarioMillis()) > 60000 : a.orario() != b.orario())
            return false;
        return a.stazione().isEmpty() || b.stazione().isEmpty()
                || a.stazione().compare(b.stazione(), Qt::CaseInsensitive) == 0;
    };

    QList<StazioneVT::DatiTreno> risultato;
    for (const StazioneVT::DatiTreno& treno : viaggiatreno)
    {
        const bool sostituito = std::any_of(arenaways.cbegin(), arenaways.cend(),
                                            [&](const StazioneVT::DatiTreno& a) { return stessaCorsa(treno, a); });
        if (!sostituito)
            risultato.append(treno);
    }
    //ogni treno Arenaways va prima del primo treno che parte dopo di lui
    for (const StazioneVT::DatiTreno& treno : arenaways)
    {
        auto prima = [&treno](const StazioneVT::DatiTreno& altro)
        {
            if (treno.orarioMillis() != 0 && altro.orarioMillis() != 0)
                return treno.orarioMillis() < altro.orarioMillis();
            return treno.orario() < altro.orario();
        };
        qsizetype posizione = 0;
        while (posizione < risultato.size() && !prima(risultato.at(posizione)))
            ++posizione;
        risultato.insert(posizione, treno);
    }
    return risultato;
}
