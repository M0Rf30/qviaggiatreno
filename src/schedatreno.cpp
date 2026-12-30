/***************************************************************************
 *   Copyright (C) 2008-2010 by fra74                                      *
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
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include <QLocale>
#include "schedatreno.h"
#include "qviaggiatreno.h"
#include "download_viaggiatreno.h"
#include "parser_italo.h"
#include "parser_arenaways.h"
#include "parser_json_viaggiatreno.h"
#include "mappa_treno.h"


SchedaTreno::SchedaTreno(QViaggiaTreno *parent, const QString &numero, const unsigned int intervalloStandard) :
        SchedaQViaggiaTreno(parent, tsTreno, intervalloStandard)
{
    m_numero = numero;
    m_codiceStazioneOrigine = QString();
    m_idTabelle = m_idNumeroAmbiguo = -1;

    //crea il widget con le tabelle
    m_widget = new WidgetDatiTreno(this);
    m_idTabelle = addWidget(m_widget);
    setCurrentIndex(m_idTabelle);

    m_orarioTreno.inizializza();
    m_widget->inizializza();
    m_widget->impostaNumeroTreno(numero);

    //connessioni
    connect(this, &SchedaTreno::statoCambiato, parent, &QViaggiaTreno::aggiornaStatoScheda);
    connect(this, &SchedaTreno::nomeSchedaCambiato, parent, &QViaggiaTreno::aggiornaNomeScheda);
    connect(this, &SchedaTreno::apriSchedaStazione, parent, [parent](const QString& stazione, bool nomeEsatto) {
        parent->nuovaStazione(stazione, nomeEsatto);
    });
    connect(this, &SchedaTreno::messaggioStatus, parent, &QViaggiaTreno::mostraMessaggioStatusBar);
    connect(this, &SchedaTreno::downloadTreno, qViaggiaTreno()->downloadViaggiaTreno(), &DownloadViaggiaTreno::downloadTreno);
    connect(m_widget, &WidgetDatiTreno::apriMappaTreno, this, &SchedaTreno::apriMappaTreno);
    connect(m_widget, &WidgetDatiTreno::trenoAggiornato, this, &SchedaTreno::aggiornaMappaTreno);
}


//apre la mappa del percorso del treno, o la porta in primo piano se è già aperta
void SchedaTreno::apriMappaTreno()
{
    if (!m_mappa)
    {
        m_mappa = new MappaTreno(m_orarioTreno);
        m_mappa->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_mappa, &QObject::destroyed, this, [this]() {m_mappa = nullptr;});
        m_mappa->setWindowTitle(QString::fromUtf8("Mappa del treno %1").arg(m_numero));
        m_mappa->resize(900, 650);
        m_mappa->show();
    }
    m_mappa->raise();
    m_mappa->activateWindow();
}


//aggiorna la mappa del percorso, se aperta, con i dati più recenti del treno
void SchedaTreno::aggiornaMappaTreno(const TrenoVT::DatiTreno& treno)
{
    if (m_mappa)
        m_mappa->aggiornaTreno(treno);
}


//restituisce una stringa contente il numero del treno monitorato
QString SchedaTreno::numero() const
{
    return m_numero;
}

//restituisce il titolo della scheda
//nel caso di una scheda per il monitoraggio di un treno restituisce semplicemente il numero del treno
QString SchedaTreno::titolo( bool /*titoloBreve*/) const
{
    return m_numero;
}

//slot
//questo slot viene richiamato quando scatta il timer
void SchedaTreno::aggiorna()
{
    cambiaStato(statoInAggiornamento);
    //cancella dallo StackedWidget i widget creati per gestire gli errori

    if (m_idNumeroAmbiguo != -1)
    {
        QWidget *widgetDaRimuovere = widget(m_idNumeroAmbiguo);
        widgetDaRimuovere->deleteLater();
        m_idNumeroAmbiguo = -1;
    }

    //la corsa scelta dalla lista resta fissata per la sessione, ma non oltre il giorno di partenza
    const QString codiceAttuale = codiceCorsaAggiornato(m_codiceStazioneOrigine, m_corsaConclusa);
    if (codiceAttuale != m_codiceStazioneOrigine)
    {
        m_codiceStazioneOrigine = codiceAttuale;
        m_corsaConclusa = false;
    }

    //il codice di origine, se presente, è "CODICE" oppure "CODICE;MILLIS" dopo la scelta da una lista
    emit downloadTreno(idScheda(), numero(), codiceOrigine());
}

//andamento del treno scaricato da ViaggiaTreno
void SchedaTreno::downloadTrenoFinito(const QString& numero, const AndamentoTreno& andamento)
{
    if (numero != this->numero())
        return;
    setCurrentIndex(m_idTabelle);
    m_widget->inizializza();
    m_orarioTreno.inizializza();
    impostaDatiTreno(andamento, m_orarioTreno);
    m_corsaConclusa = andamento.arrivato || andamento.cancellato;

    //una corsa risolta per solo numero (o con il solo codice di origine) viene fissata come "CODICE;MILLIS":
    //così si riconoscono le schede duplicate della stessa corsa, e aggiorna() la libera al cambio di giorno
    const QString corsa = andamento.codiceCorsa();
    if (!m_codiceStazioneOrigine.contains(QLatin1Char(';')) && corsa.contains(QLatin1Char(';'))
        && (m_codiceStazioneOrigine.isEmpty() || m_codiceStazioneOrigine == andamento.codiceOrigine))
    {
        m_codiceStazioneOrigine = corsa;
        emit codiceOrigineCambiato(this);
    }

    m_ultimoAgg = QDateTime::currentDateTime();
    m_widget->aggiornaTreno(m_orarioTreno);
    cambiaStato(statoMonitoraggioAttivo);
    emit messaggioStatus(QString::fromUtf8("Aggiornati dati treno %1").arg(titolo(true)));
    const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
    m_widget->impostaAggiornamento(ultimoAggRoma.toString("dd/MM/yyyy hh:mm"));
}

//ViaggiaTreno ha più corse con questo numero: si chiede all'utente quale scegliere
void SchedaTreno::downloadTrenoAmbiguo(const QString& numero, const QMap<QString, QString>& listaCodiciTreno)
{
    if (numero != this->numero())
        return;
    ferma();
    m_idNumeroAmbiguo = addWidget(new WidgetDisambiguaNumeroTreno(this, numero, listaCodiciTreno));
    setCurrentIndex(m_idNumeroAmbiguo);
    cambiaStato(statoErrore);
}

//né ViaggiaTreno né Italo hanno il treno
void SchedaTreno::downloadTrenoNonPrevisto(const QString& numero)
{
    if (numero != this->numero())
        return;
    setCurrentIndex(m_idTabelle);
    m_widget->inizializza();
    m_orarioTreno.inizializza();
    m_widget->impostaStato(TrenoVT::TrenoNonPrevisto);
    m_ultimoAgg = QDateTime::currentDateTime();
    const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
    m_widget->impostaAggiornamento(QLocale().toString(ultimoAggRoma, QLocale::ShortFormat));
    cambiaStato(statoMonitoraggioAttivo);
}

//il download è fallito: la scheda non deve restare bloccata a metà del ciclo riepilogo/dettagli
void SchedaTreno::downloadFallito(const QString& errore)
{
    SchedaQViaggiaTreno::downloadFallito(errore);
    m_widget->impostaAggiornamento(QString::fromUtf8("Aggiornamento scheda non riuscito: %1").arg(errore), true);
}

//treno non previsto da ViaggiaTreno: la risposta arriva dal servizio Italo
void SchedaTreno::downloadItaloFinito(const QString& numero, const QByteArray& risposta, const QString& erroreRete)
{
    if (numero != this->numero())
        return;
    if (!erroreRete.isEmpty())
    {
        downloadFallito(erroreRete);
        return;
    }

    setCurrentIndex(m_idTabelle);
    m_widget->inizializza();
    m_orarioTreno.inizializza();
    ParserItalo parser;
    QString errore;
    if (!parser.analizza(risposta, numero, errore))
    {
        cambiaStato(statoErrore);
        m_widget->impostaAggiornamento(QString::fromUtf8("Aggiornamento scheda non riuscito: %1").arg(errore), true);
        return;
    }

    //Italo non ha il treno: stessa visualizzazione di quando lo ha ViaggiaTreno
    if (parser.trenoNonPrevisto())
    {
        m_widget->impostaStato(TrenoVT::TrenoNonPrevisto);
        m_ultimoAgg = QDateTime::currentDateTime();
        const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
        m_widget->impostaAggiornamento(QLocale().toString(ultimoAggRoma, QLocale::ShortFormat));
        cambiaStato(statoMonitoraggioAttivo);
        return;
    }

    parser.aggiornaTreno(m_orarioTreno);
    m_widget->aggiornaTreno(m_orarioTreno);
    m_ultimoAgg = QDateTime::currentDateTime();
    cambiaStato(statoMonitoraggioAttivo);
    emit messaggioStatus(QString::fromUtf8("Aggiornati dati treno %1 da Italo").arg(titolo(true)));
    const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
    m_widget->impostaAggiornamento(ultimoAggRoma.toString("dd/MM/yyyy hh:mm") + QString::fromUtf8(" (fonte: Italo)"));
}

//treno non previsto da ViaggiaTreno e Italo: la risposta arriva dal sito Arenaways
void SchedaTreno::downloadArenawaysFinito(const QString& numero, const QByteArray& risposta, const QString& erroreRete)
{
    if (numero != this->numero())
        return;
    if (!erroreRete.isEmpty())
    {
        downloadFallito(erroreRete);
        return;
    }

    setCurrentIndex(m_idTabelle);
    m_widget->inizializza();
    m_orarioTreno.inizializza();
    ParserArenaways parser;
    QString errore;
    if (!parser.analizzaTreno(risposta, numero, errore))
    {
        cambiaStato(statoErrore);
        m_widget->impostaAggiornamento(QString::fromUtf8("Aggiornamento scheda non riuscito: %1").arg(errore), true);
        return;
    }

    if (parser.trenoNonPrevisto())
    {
        m_widget->impostaStato(TrenoVT::TrenoNonPrevisto);
        m_ultimoAgg = QDateTime::currentDateTime();
        const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
        m_widget->impostaAggiornamento(QLocale().toString(ultimoAggRoma, QLocale::ShortFormat));
        cambiaStato(statoMonitoraggioAttivo);
        return;
    }

    parser.aggiornaTreno(m_orarioTreno);
    m_widget->aggiornaTreno(m_orarioTreno);
    m_ultimoAgg = QDateTime::currentDateTime();
    cambiaStato(statoMonitoraggioAttivo);
    emit messaggioStatus(QString::fromUtf8("Aggiornati dati treno %1 da Arenaways").arg(titolo(true)));
    const QDateTime ultimoAggRoma = m_ultimoAgg.toTimeZone(fusoRoma());
    m_widget->impostaAggiornamento(ultimoAggRoma.toString("dd/MM/yyyy hh:mm") + QString::fromUtf8(" (fonte: Arenaways)"));
}


//Salva i dati necessari per poter ripristinare la scheda alla prossima apertura
void SchedaTreno::salvaScheda(QSettings& settings)
{
    settings.setValue("tipo scheda", "treno");
    settings.setValue("numero treno", numero());
    settings.setValue("intervallo", intervallo());
    //la data di partenza (parte fissata della corsa solo in sessione, vedi aggiorna) non viene salvata
    //perché alla prossima apertura non sarebbe più valida: si salva il solo codice e la corsa si risolve per numero
    settings.setValue("codice stazione origine", codiceOrigine().section(";", 0, 0));
}

//cambia il codice della stazione di origine ed effettua una nuova richiesta a ViaggiaTreno
void SchedaTreno::cambiaCodiceOrigine(const QString& nuovoCodice)
{
    m_codiceStazioneOrigine = nuovoCodice;
    m_corsaConclusa = false;
    emit codiceOrigineCambiato(this);
    aggiorna();
    avvia();
}

