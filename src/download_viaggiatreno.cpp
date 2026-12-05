/***************************************************************************
 *   Copyright (C) 2010-2011 by fra74                                           *
 *   francesco.b74@gmail.com                                               *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include "download_viaggiatreno.h"
#include "qviaggiatreno.h"
#include "parser_stazione_italo.h"
#include "parser_italo.h"
#include "parser_json_viaggiatreno.h"
#include "schedaviaggiatreno.h"
#include "schedastazione.h"
#include "schedatreno.h"

#include <QCoreApplication>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <utility>

namespace {
//servizio JSON di ViaggiaTreno usato dall'app Android; risponde 403 senza uno User-Agent da browser
const QString s_urlJsonVT = QStringLiteral("http://www.viaggiatreno.it/infomobilita/resteasy/viaggiatreno/");
const QByteArray s_userAgentJsonVT = QByteArrayLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                                                       "(KHTML, like Gecko) Chrome/120.0 Safari/537.36 QViaggiaTreno");
//data del tabellone nel formato accettato dal servizio JSON (come nell'app Android): fuso di Roma e nomi in inglese
QString dataTabellone()
{
    const QDateTime ora = QDateTime::currentDateTime().toTimeZone(QTimeZone(QByteArrayLiteral("Europe/Rome")));
    return QLocale::c().toString(ora, QStringLiteral("ddd MMM dd yyyy HH:mm:ss 'GMT+0100 (Ora standard dell’Europa centrale)'"));
}

//codifica un segmento di percorso per il servizio JSON (come addPathSegment dell'app Android)
QString segmentoPercorso(const QString& segmento)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(segmento));
}
}

DownloadViaggiaTreno::DownloadViaggiaTreno(QViaggiaTreno* qvt, QNetworkAccessManager *nam)
    : m_qvt(qvt), m_nam(nam)
{
    //crea e connette i timer
    m_timerDownload = new QTimer(this);
    m_timerControlloVT = new QTimer(this);
    connect(m_timerControlloVT, &QTimer::timeout, this, &DownloadViaggiaTreno::controllaViaggiaTreno);
    connect(m_timerDownload, &QTimer::timeout, this, &DownloadViaggiaTreno::download);
}


//slot
// questo slot viene richiamato ad intervalli prefissati
//lo slot controlla se ci sono altre richieste di schede da caricare in coda, in caso positivo scarica la prima e richiama la funzione
//privata più opportuna per impostare la richiesta HTTP
//in futuro in questo slot si verificherà anche se la scheda è già nella cache
void DownloadViaggiaTreno::download()
{
    // se non ci sono richieste in coda esce immediatamente
    if (m_codaDownload.isEmpty())
        return;

    //altrimenti prende il primo elemento in coda
    DownloadViaggiaTrenoItem * item = m_codaDownload.dequeue();

    //individua il tipo di scheda richiesta a viaggiaTreno e richiama la funzione privata giusta
    //per generare la richiesta HTTP
    switch(item->tipoScheda())
        {
        case StazioneConNome: richiestaHTTPStazioneConNome(item); break;
        case StazioneConCodice: richiestaHTTPStazioneConCodice(item); break;
        case Treno: richiestaHTTPTreno(item); break;
        }
}

// slot richiamati dalle schede per mettere in coda un download
//gli item in coda hanno come parent il downloader, così vengono liberati alla sua distruzione
void DownloadViaggiaTreno::downloadStazione(quint32 idScheda, const QString &nomeStazione)
{
    DownloadViaggiaTrenoItem *item = new DownloadViaggiaTrenoItem(idScheda, StazioneConNome);
    item->setParent(this);
    item->impostaDato("NomeStazione", nomeStazione);

    m_codaDownload.enqueue(item);
}

void DownloadViaggiaTreno::downloadStazioneCodice(quint32 idScheda, const QString &codiceStazione)
{
    DownloadViaggiaTrenoItem *item = new DownloadViaggiaTrenoItem(idScheda, StazioneConCodice);
    item->setParent(this);
    item->impostaDato("CodiceStazione", codiceStazione);

    m_codaDownload.enqueue(item);
}

//accoda il download dell'andamento di un treno; codiceCorsa è vuoto, "CODICE" (origine) o "CODICE;MILLIS"
void DownloadViaggiaTreno::downloadTreno(quint32 idScheda, const QString &numero, const QString &codiceCorsa)
{
    DownloadViaggiaTrenoItem *item = new DownloadViaggiaTrenoItem(idScheda, Treno);
    item->setParent(this);
    item->impostaDato("Numero", numero);
    item->impostaDato("CodiceCorsa", codiceCorsa);

    m_codaDownload.enqueue(item);
}

//richiede a Italo in viaggio l'elenco delle stazioni, necessario per trovare il codice della stazione richiesta
void DownloadViaggiaTreno::downloadStazioneItalo(quint32 idScheda, const QString& nomeStazione, quint64 generazione)
{
    if (!m_stazioniItalo.isEmpty())
    {
        richiestaHTTPStazioneItalo(idScheda, nomeStazione, generazione);
        return;
    }
    m_richiesteStazioniItalo.append({idScheda, nomeStazione, generazione});
    if (m_caricamentoStazioniItalo)
        return;
    m_caricamentoStazioniItalo = true;
    QNetworkRequest request(QUrl(QStringLiteral("https://italoinviaggio.italotreno.com/api/getStations"
                              "?ntvAjaxControlAction=getStations&includeWhiteLabel=false&lang=it")));
    request.setTransferTimeout(15000);
    QNetworkReply *reply = m_nam->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]()
    {
        QString errore;
        if (reply->error() != QNetworkReply::NoError)
            errore = QStringLiteral("Elenco stazioni Italo: %1").arg(reply->errorString());
        else
            ParserStazioneItalo::leggiStazioni(reply->readAll(), m_stazioniItalo, errore);
        m_caricamentoStazioniItalo = false;
        const QList<RichiestaStazioneItalo> richieste = m_richiesteStazioniItalo;
        m_richiesteStazioniItalo.clear();
        for (const RichiestaStazioneItalo& richiesta : richieste)
        {
            if (!errore.isEmpty())
            {
                SchedaStazione *scheda = qobject_cast<SchedaStazione*>(m_qvt->scheda(richiesta.idScheda));
                if (scheda)
                    scheda->downloadStazioneItaloFinito(richiesta.generazione, false, {}, errore);
            }
            else
                richiestaHTTPStazioneItalo(richiesta.idScheda, richiesta.nome, richiesta.generazione);
        }
        reply->deleteLater();
    });
}

//richiede il tabellone della stazione a Italo in viaggio, usando il codice trovato nell'elenco
void DownloadViaggiaTreno::richiestaHTTPStazioneItalo(quint32 idScheda, const QString& nomeStazione, quint64 generazione)
{
    SchedaStazione *scheda = qobject_cast<SchedaStazione*>(m_qvt->scheda(idScheda));
    if (!scheda || !scheda->attendeStazioneItalo(generazione))
        return;
    const QString codice = ParserStazioneItalo::codiceStazione(m_stazioniItalo, nomeStazione);
    if (codice.isEmpty())
    {
        scheda->downloadStazioneItaloFinito(generazione, false, {});
        return;
    }
    QUrl url(QStringLiteral("https://italoinviaggio.italotreno.com/api/RicercaStazioneService"));
    QUrlQuery query;
    query.addQueryItem("CodiceStazione", codice);
    query.addQueryItem("NomeStazione", nomeStazione);
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(15000);
    QNetworkReply *reply = m_nam->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, idScheda, generazione]()
    {
        SchedaStazione *scheda = qobject_cast<SchedaStazione*>(m_qvt->scheda(idScheda));
        if (scheda)
        {
            const QString errore = reply->error() == QNetworkReply::NoError ? QString()
                        : QStringLiteral("Tabellone Italo: %1").arg(reply->errorString());
            scheda->downloadStazioneItaloFinito(generazione, true, reply->readAll(), errore);
        }
        reply->deleteLater();
    });
}

//costruisce un'istanza della classe DownloadViaggiaTrenoItem
DownloadViaggiaTrenoItem::DownloadViaggiaTrenoItem(quint32 idScheda, TipoSchedaViaggiaTreno tipoScheda)
{
    m_scheda = idScheda;
    m_tipoSchedaVT = tipoScheda;

    //imposta data/ora richiesta
    m_dataEOra = QDateTime::currentDateTime();
}

//richiede il nome di stazione al servizio JSON; la risposta è gestita da downloadStazioniTrovate
void DownloadViaggiaTreno::richiestaHTTPStazioneConNome(DownloadViaggiaTrenoItem *item)
{
    inviaGetJson(item, QStringLiteral("autocompletaStazione/") + segmentoPercorso(item->dato("NomeStazione")),
                 [this, item](QNetworkReply *reply)
    {
        SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
        if (scheda)
        {
            if (reply->error() != QNetworkReply::NoError)
                scheda->downloadFallito(reply->errorString());
            else
                scheda->downloadStazioniTrovate(parseAutocompletaStazione(reply->readAll()));
        }
        delete item;
    });
}

//richiede il tabellone della stazione (partenze, poi arrivi) fornendone il codice
void DownloadViaggiaTreno::richiestaHTTPStazioneConCodice(DownloadViaggiaTrenoItem *item)
{
    const QString codice = item->dato("CodiceStazione");
    const QString data = segmentoPercorso(dataTabellone());
    inviaGetJson(item, QStringLiteral("partenze/") + segmentoPercorso(codice) + QLatin1Char('/') + data,
                 [this, item, codice, data](QNetworkReply *reply)
    {
        SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
        if (!scheda)
        {
            delete item;
            return;
        }
        if (reply->error() != QNetworkReply::NoError)
        {
            scheda->downloadFallito(reply->errorString());
            delete item;
            return;
        }
        item->impostaDato("Partenze", QString::fromUtf8(reply->readAll()));
        inviaGetJson(item, QStringLiteral("arrivi/") + segmentoPercorso(codice) + QLatin1Char('/') + data,
                     [this, item](QNetworkReply *replyArrivi)
        {
            SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
            if (scheda)
            {
                if (replyArrivi->error() != QNetworkReply::NoError)
                {
                    scheda->downloadFallito(replyArrivi->errorString());
                }
                else
                {
                    const QList<StazioneVT::DatiTreno> partenze =
                        righeTabellone(parseTabellone(item->dato("Partenze").toUtf8(), false), false);
                    const QList<StazioneVT::DatiTreno> arrivi =
                        righeTabellone(parseTabellone(replyArrivi->readAll(), true), true);
                    scheda->downloadTabelloni(arrivi, partenze);
                }
            }
            delete item;
        });
    });
}

//invia una richiesta GET al servizio JSON di ViaggiaTreno; gestore riceve la risposta terminata e deve
//eliminare l'item (o passarlo a un'altra richiesta)
void DownloadViaggiaTreno::inviaGetJson(DownloadViaggiaTrenoItem *item, const QString& percorso,
                                        std::function<void(QNetworkReply*)> gestore)
{
    QNetworkRequest request(QUrl(s_urlJsonVT + percorso));
    request.setRawHeader("User-Agent", s_userAgentJsonVT);
    request.setTransferTimeout(15000);
    request.setOriginatingObject(item);
    QNetworkReply *reply = m_nam->get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, gestore]()
    {
        gestore(reply);
        reply->deleteLater();
    });
}

//richiede l'andamento di un treno: il numero viene cercato tra le corse proposte da ViaggiaTreno
//(autocompletamento, poi cercaNumeroTreno se vuoto), filtrate per stazione di origine se nota
void DownloadViaggiaTreno::richiestaHTTPTreno(DownloadViaggiaTrenoItem *item)
{
    const QString numero = item->dato("Numero");
    const QString codiceCorsa = item->dato("CodiceCorsa");
    //"CODICE;MILLIS": la corsa è già stata scelta dall'utente, si richiede direttamente l'andamento
    if (codiceCorsa.contains(QLatin1Char(';')))
    {
        richiestaAndamentoTreno(item, codiceCorsa.section(QLatin1Char(';'), 0, 0),
                                codiceCorsa.section(QLatin1Char(';'), 1, 1));
        return;
    }

    inviaGetJson(item, QStringLiteral("cercaNumeroTrenoTrenoAutocomplete/") + numero,
                 [this, item](QNetworkReply *reply)
    {
        if (!m_qvt->scheda(item->idScheda()))
        {
            delete item;
            return;
        }
        if (reply->error() != QNetworkReply::NoError)
        {
            item->impostaDato("ErroreVT", reply->errorString());
            richiestaHTTPItalo(item);
            return;
        }
        const QList<CorsaTreno> corse = parseCercaNumeroTrenoAutocomplete(reply->readAll());
        if (!corse.isEmpty())
        {
            gestisciCorseTreno(item, corse);
            return;
        }
        //autocompletamento vuoto: ViaggiaTreno può comunque conoscere la corsa tramite cercaNumeroTreno
        inviaGetJson(item, QStringLiteral("cercaNumeroTreno/") + item->dato("Numero"),
                     [this, item](QNetworkReply *reply)
        {
            if (!m_qvt->scheda(item->idScheda()))
            {
                delete item;
                return;
            }
            if (reply->error() != QNetworkReply::NoError)
            {
                item->impostaDato("ErroreVT", reply->errorString());
                gestisciCorseTreno(item, {});
                return;
            }
            gestisciCorseTreno(item, parseCercaNumeroTreno(reply->readAll()));
        });
    });
}

//sceglie la corsa da scaricare: nessuna corsa → Italo; più corse → l'utente sceglie; una corsa → andamento
void DownloadViaggiaTreno::gestisciCorseTreno(DownloadViaggiaTrenoItem *item, QList<CorsaTreno> corse)
{
    SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
    if (!scheda)
    {
        delete item;
        return;
    }
    const QString codiceOrigine = item->dato("CodiceCorsa");
    if (!codiceOrigine.isEmpty())
    {
        QList<CorsaTreno> filtrate;
        for (const CorsaTreno& corsa : std::as_const(corse))
        {
            if (corsa.codiceOrigine == codiceOrigine)
                filtrate.append(corsa);
        }
        corse = filtrate;
    }

    if (corse.isEmpty())
    {
        richiestaHTTPItalo(item);
        return;
    }
    if (corse.size() == 1)
    {
        richiestaAndamentoTreno(item, corse.first().codiceOrigine, QString::number(corse.first().millisPartenza));
        return;
    }

    //più corse dello stesso numero: l'etichetta mostra data, ora e stazione di origine (unica per corsa),
    //il valore è "NUMERO;CODICE;MILLIS"; chiavi uguali farebbero perdere una corsa dalla lista
    QMap<QString, QString> scelte;
    for (const CorsaTreno& corsa : std::as_const(corse))
    {
        const QString data = QDateTime::fromMSecsSinceEpoch(corsa.millisPartenza, QTimeZone("Europe/Rome"))
                             .toString(QStringLiteral("dd/MM/yyyy HH:mm"));
        const QString origine = corsa.descrizioneOrigine.isEmpty() ? corsa.codiceOrigine : corsa.descrizioneOrigine;
        scelte.insert(data + QStringLiteral(" - ") + origine,
                      corsa.numero + QLatin1Char(';') + corsa.codiceOrigine
                      + QLatin1Char(';') + QString::number(corsa.millisPartenza));
    }
    scheda->downloadTrenoAmbiguo(item->dato("Numero"), scelte);
    delete item;
}

//richiede a ViaggiaTreno l'andamento di una corsa identificata da stazione di origine e partenza
void DownloadViaggiaTreno::richiestaAndamentoTreno(DownloadViaggiaTrenoItem *item, const QString& codiceOrigine,
                                                   const QString& millis)
{
    inviaGetJson(item, QStringLiteral("andamentoTreno/%1/%2/%3").arg(codiceOrigine, item->dato("Numero"), millis),
                 [this, item](QNetworkReply *reply)
    {
        SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
        if (!scheda)
        {
            delete item;
            return;
        }
        if (reply->error() != QNetworkReply::NoError)
        {
            item->impostaDato("ErroreVT", reply->errorString());
            richiestaHTTPItalo(item);
            return;
        }
        //204 senza corpo o risposta non valida: ViaggiaTreno non ha dati sulla corsa
        AndamentoTreno andamento;
        if (!parseAndamentoTreno(reply->readAll(), andamento))
        {
            richiestaHTTPItalo(item);
            return;
        }
        scheda->downloadTrenoFinito(item->dato("Numero"), andamento);
        delete item;
    });
}


//slot
//richiede a Italo in viaggio i dati di un treno che ViaggiaTreno non riconosce
void DownloadViaggiaTreno::richiestaHTTPItalo(DownloadViaggiaTrenoItem *item)
{
    QUrl url(QStringLiteral("https://italoinviaggio.italotreno.com/api/RicercaTrenoService"));
    QUrlQuery query;
    query.addQueryItem("TrainNumber", item->dato("Numero"));
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(15000);
    request.setOriginatingObject(item);
    QNetworkReply *reply = m_nam->get(request);
    connect(reply, &QNetworkReply::finished, this, &DownloadViaggiaTreno::downloadItaloEffettuato);
}

//slot
//chiamato quando la richiesta a Italo è terminata
void DownloadViaggiaTreno::downloadItaloEffettuato()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    DownloadViaggiaTrenoItem *item = qobject_cast<DownloadViaggiaTrenoItem*>(reply->request().originatingObject());
    if (!item)
        return;
    SchedaQViaggiaTreno *scheda = m_qvt->scheda(item->idScheda());
    if (scheda)
    {
        const QString numero = item->dato("Numero");
        const QByteArray risposta = reply->readAll();
        ParserItalo parser;
        QString erroreJson;
        const bool trovato = reply->error() == QNetworkReply::NoError
                && parser.analizza(risposta, numero, erroreJson) && !parser.trenoNonPrevisto();
        if (trovato)
        {
            scheda->downloadItaloFinito(numero, risposta);
        }
        else if (!item->dato("ErroreVT").isEmpty())
        {
            //ViaggiaTreno non ha risposto e Italo non ha il treno: l'errore di rete è l'informazione utile
            scheda->downloadFallito(QStringLiteral("ViaggiaTreno: %1").arg(item->dato("ErroreVT")));
        }
        else
        {
            //nessuno dei due servizi ha dati sulla corsa
            scheda->downloadTrenoNonPrevisto(numero);
        }
    }
    delete item;
}


//slot
//effettua un controllo periodico (asincrono) sul corretto funzionamento del servizio JSON di viaggiatreno
void DownloadViaggiaTreno::controllaViaggiaTreno()
{
    //se c'è già un controllo in corso non ne avvia un altro
    if (m_controlloInCorso)
        return;

    //chiede l'autocompletamento di una stazione nota: una risposta non vuota indica che il servizio risponde
    QNetworkRequest request(QUrl(s_urlJsonVT + QStringLiteral("autocompletaStazione/MILANO")));
    request.setRawHeader("User-Agent", s_userAgentJsonVT);
    request.setTransferTimeout(m_qvt->configurazione().intervalloControlloVT()*1000);

    m_controlloInCorso = m_nam->get(request);
    connect(m_controlloInCorso, &QNetworkReply::finished, this, &DownloadViaggiaTreno::controlloTerminato);
}

//conclusione del controllo: il servizio funziona se non ci sono errori e la risposta non è vuota
void DownloadViaggiaTreno::controlloTerminato()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    m_controlloInCorso = nullptr;

    const bool funziona = reply->error() == QNetworkReply::NoError && !reply->readAll().trimmed().isEmpty();

    emit statoViaggiaTreno(funziona);
    if (funziona)
    {
        if (!m_timerDownload->isActive())
            m_timerDownload->start();
    }
    else
        //ferma i donwload da ViaggiaTreno
        m_timerDownload->stop();
}

//avvia il downloader
void DownloadViaggiaTreno::avvia()
{
    //inizializza i timer
    m_timerDownload->setInterval(m_qvt->configurazione().intervalloQueryVT()*1000);
    m_timerControlloVT->setInterval(m_qvt->configurazione().intervalloControlloVT()*60*1000);
    //avvia il timer per il controllo periodico del funzionamento di ViaggiaTreno
    m_timerControlloVT->start();

    //esegue un controllo preliminare sul funzionamento di Viaggiatreno;
    //il timer di download parte solo se il controllo ha esito positivo
    controllaViaggiaTreno();
}
