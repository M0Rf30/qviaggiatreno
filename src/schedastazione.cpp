/***************************************************************************
 *   Copyright (C) 2008-2012 by fra74                                           *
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

#include "schedastazione.h"
#include "qviaggiatreno.h"
#include "download_viaggiatreno.h"
#include "utils.h"
#include "parser_stazione_italo.h"

#include <QInputDialog>
#include <QLineEdit>


SchedaStazione::SchedaStazione(QViaggiaTreno* parent, const QString& nome, bool nomeEsatto, const unsigned int intervalloStandard)
    : SchedaQViaggiaTreno(parent, tsStazione, intervalloStandard)
{
    m_stazione = nome;
    m_codice = QString();
    m_stato = statoNuovaScheda;
    m_documentoDom = nullptr;
    m_idTabella = m_idNomeSbagliato = m_idNomeAmbiguo = -1;
    m_nomeEsatto = nomeEsatto;

    //imposta il parser
    m_parser = new ParserStazioneViaggiaTreno(this);

    //imposta i modelli
    m_arrivi = new ModelloStazione(this, false);
    m_partenze = new ModelloStazione(this, true);
    m_filtroArrivi = new QSortFilterProxyModel(this);
    m_filtroPartenze = new QSortFilterProxyModel(this);
    m_filtroArrivi->setDynamicSortFilter(true);
    m_filtroPartenze->setDynamicSortFilter(true);
    m_filtroArrivi->setSourceModel(m_arrivi);
    m_filtroPartenze->setSourceModel(m_partenze);

    //crea il widget della scheda
    m_widgetStazione = new WidgetStazione(this, m_filtroArrivi, m_filtroPartenze);
    m_idTabella = addWidget(m_widgetStazione);
    setCurrentIndex(m_idTabella);

    //imposta i valori iniziali dei filtri a "Tutte"
    m_testoFiltroCategorieArrivi = m_testoFiltroCategoriePartenze =
            m_testoFiltroStazioniArrivi = m_testoFiltroStazioniPartenze = "Tutte";
    //connessioni
    connect(this, &SchedaStazione::statoCambiato, parent, &QViaggiaTreno::aggiornaStatoScheda);
    connect(this, &SchedaStazione::nomeSchedaCambiato, parent, &QViaggiaTreno::aggiornaNomeScheda);
    connect(this, &SchedaStazione::apriSchedaStazione, parent, [parent](const QString& stazione, bool nomeEsatto) {
        parent->nuovaStazione(stazione, nomeEsatto);
    });
    connect(this, qOverload<const QString&, const QString&>(&SchedaStazione::apriSchedaTreno), parent,
            [parent](const QString& treno, const QString& codice) {
        parent->nuovoTreno(treno, codice);
    });
    connect(this, &SchedaStazione::messaggioStatus, parent, &QViaggiaTreno::mostraMessaggioStatusBar);
    connect(this, &SchedaStazione::downloadStazione, qViaggiaTreno()->downloadViaggiaTreno(), &DownloadViaggiaTreno::downloadStazione);
    connect(this, &SchedaStazione::downloadStazioneConCodice, qViaggiaTreno()->downloadViaggiaTreno(), &DownloadViaggiaTreno::downloadStazioneCodice);
    connect(this, &SchedaStazione::downloadStazioneItalo, qViaggiaTreno()->downloadViaggiaTreno(), &DownloadViaggiaTreno::downloadStazioneItalo);

}

//restituisce il nome della stazione
//seguendo la convenzione di ViaggiaTreno il nome della stazione viene restituito in maiuscolo
QString SchedaStazione::nomeStazione() const
{
    return m_stazione.toUpper();
}

//restituisce una stringa con il "titolo" di questa scheda, che viene ad esempio usato come etichetta della TabBar
// se titoloItem == true restituisce un titolo per l'item dell'albero
//seguendo la convenzione di Viaggiatreno il nome della stazione verrà scritto tutto in maiuscolo
QString SchedaStazione::titolo( bool titoloBreve ) const
{
    if (titoloBreve)
        return nomeStazione();


    return QString::fromUtf8("Stazione di %1").arg(nomeStazione());
}



//questo slot viene richiamato quando scatta il timer
void SchedaStazione::aggiorna()
{
    cambiaStato(statoInAggiornamento);
    m_vtDisponibile = m_italoDisponibile = false;
    m_vtInAttesa = true;
    m_erroreVT.clear();
    m_arriviVT.clear();
    m_partenzeVT.clear();
    m_fermataPerNome = false;
    richiediStazioneItalo();

    //cancella dallo StackedWidget i widget creati per gestire gli errori
    if (m_idNomeSbagliato != -1)
    {
        QWidget *widgetDaRimuovere = widget(m_idNomeSbagliato);
        widgetDaRimuovere->deleteLater();
        m_idNomeSbagliato = -1;
    }

    if (m_idNomeAmbiguo != -1)
    {
        QWidget *widgetDaRimuovere = widget(m_idNomeAmbiguo);
        widgetDaRimuovere->deleteLater();
        m_idNomeAmbiguo = -1;
    }


    if (m_codice.isEmpty())
        emit (downloadStazione(idScheda(), m_nomeRicerca.isEmpty() ? nomeStazione() : m_nomeRicerca));
    else
        emit (downloadStazioneConCodice(idScheda(), codiceStazione()));

}

//questo slot viene richiamato quando è finito il download della risposta dal sito di viaggiatreno
void SchedaStazione::downloadFinito(const QString& rispostaVT)
{

    //imposta nel parser la risposta di ViaggiaTreno
    m_parser->impostaRispostaVT(rispostaVT);


    //controlla se è stata trovata la stazione e in caso contrario mostra finestra di errore
    if (m_parser->stazioneNonTrovata())
    {
        m_vtInAttesa = false;
        m_erroreVT = QStringLiteral("ViaggiaTreno: stazione non trovata");
        if (m_italoDisponibile)
        {
            aggiornaTabelloni();
            return;
        }
        ferma();
        m_fermataPerNome = true;
        m_idNomeSbagliato = addWidget(creaWidgetErroreNome());
        setCurrentIndex(m_idNomeSbagliato);
        cambiaStato(statoErrore);
        return;
    }


    //controlla se ViaggiaTreno ha segnalato che il nome è ambiguo
    //in tale caso prepara un widget per la selezione
    if (m_parser->nomeStazioneAmbiguo())
    {
        //si è chiesto di aprire una scheda usando esattamente il nome passato?
        if (m_nomeEsatto)
        {
            //ottiene dal parser la lista dei codici stazioni
            QMap<QString, QString> listaCodici = m_parser->listaCodiciStazioni(rispostaVT);

            //scorre la lista e cerca se esiste una stazione con ESATTAMENTE lo stesso nome
            QMapIterator<QString, QString> it(listaCodici);
            while (it.hasNext())
            {
                it.next();
                if (!QString::compare(m_stazione, it.key(), Qt::CaseInsensitive))
                {
                    //trovato nome stazione identico, cambia il codice stazione ed esci
                    cambiaCodiceStazione(it.value());
                    return;
                }

            }

        }

        m_erroreVT = QStringLiteral("ViaggiaTreno: selezionare la stazione esatta");
        m_vtInAttesa = false;
        if (m_italoDisponibile)
        {
            aggiornaTabelloni();
            return;
        }
        ferma();
        m_fermataPerNome = true;
        m_idNomeAmbiguo = addWidget(new WidgetDisambiguaNome(this, m_parser->listaCodiciStazioni(rispostaVT)));
        setCurrentIndex(m_idNomeAmbiguo);
        cambiaStato(statoErrore);
        return;
    }

    if (!m_parser->analizza())
    {
        m_vtInAttesa = false;
        m_erroreVT = QStringLiteral("ViaggiaTreno: errore nell'analisi del tabellone");
        if (m_italoDisponibile)
        {
            aggiornaTabelloni();
            return;
        }
        //errore nel parsing
        m_arriviVT.clear();
        m_partenzeVT.clear();
        m_vtDisponibile = false;
        m_arrivi->aggiornaModello({});
        m_partenze->aggiornaModello({});
        cambiaStato(statoErrore);
        m_widgetStazione->impostaAggiornamento(QString::fromUtf8("Aggiornamento scheda non riuscito: errore nell'analisi della risposta di ViaggiaTreno"), true);
        return;
    }

    //se la stazione è richiesta con il solo codice il nome restituito da ViaggiaTreno è vuoto: si mantiene quello attuale
    if (!m_parser->stazione().isEmpty())
        m_stazione = m_parser->stazione();
    m_arriviVT = m_parser->arrivi();
    m_partenzeVT = m_parser->partenze();
    m_vtDisponibile = true;
    m_vtInAttesa = false;
    m_erroreVT.clear();
    if (m_nomeItalo.compare(nomeStazione(), Qt::CaseInsensitive) != 0)
        richiediStazioneItalo();
    aggiornaTabelloni();
}

//invia al downloader la richiesta del tabellone Italo, identificata da una generazione
//così le risposte di richieste superate (ad esempio dopo un cambio di nome) vengono scartate
void SchedaStazione::richiediStazioneItalo()
{
    ++m_generazioneItalo;
    m_nomeItalo = nomeStazione();
    m_italoDisponibile = false;
    m_italoInAttesa = true;
    m_erroreItalo.clear();
    m_aggiornamentoItalo.clear();
    m_arriviItalo.clear();
    m_partenzeItalo.clear();
    emit downloadStazioneItalo(idScheda(), m_nomeItalo, m_generazioneItalo);
}

//riceve la risposta di Italo in viaggio; supportata è false se Italo non conosce la stazione
void SchedaStazione::downloadStazioneItaloFinito(quint64 generazione, bool supportata,
                                               const QByteArray& risposta, const QString& errore)
{
    if (!attendeStazioneItalo(generazione))
        return;
    m_italoInAttesa = false;
    m_erroreItalo = errore;
    if (supportata && errore.isEmpty())
    {
        ParserStazioneItalo parser;
        if (parser.analizza(risposta, m_erroreItalo))
        {
            m_arriviItalo = parser.arrivi();
            m_partenzeItalo = parser.partenze();
            m_aggiornamentoItalo = parser.aggiornamento();
            m_italoDisponibile = true;
        }
    }
    if (m_vtDisponibile || m_italoDisponibile)
        aggiornaTabelloni();
    else if (!m_vtInAttesa && !m_erroreItalo.isEmpty())
    {
        m_arrivi->aggiornaModello({});
        m_partenze->aggiornaModello({});
        cambiaStato(statoErrore);
        m_widgetStazione->impostaAggiornamento(QStringLiteral("%1 %2").arg(m_erroreVT, m_erroreItalo), true);
    }
}

//mostra nelle tabelle l'unione dei dati di ViaggiaTreno e di Italo disponibili
void SchedaStazione::aggiornaTabelloni()
{
    if (m_fermataPerNome && m_italoDisponibile)
    {
        avvia();
        m_fermataPerNome = false;
    }
    setCurrentIndex(m_idTabella);
    emit(nomeSchedaCambiato(idScheda()));
    m_widgetStazione->impostaTitolo(titolo());

    m_arrivi->aggiornaModello(ParserStazioneItalo::unisci(m_arriviVT, m_arriviItalo));
    m_partenze->aggiornaModello(ParserStazioneItalo::unisci(m_partenzeVT, m_partenzeItalo));

    //le categorie mancanti da una fonte ancora in caricamento non sono scomparse
    if (!m_italoInAttesa && !m_vtInAttesa)
        eliminaFiltriNonApplicabili();

    //il filtro attivo resta selezionabile anche se la fonte in caricamento non l'ha ancora fornito
    auto scelte = [this](QStringList valori, const QString& selezionato)
    {
        if ((m_italoInAttesa || m_vtInAttesa) && selezionato != "Tutte" && !valori.contains(selezionato))
            valori.append(selezionato);
        return valori;
    };
    m_widgetStazione->aggiornaComboFiltroArrivi(m_widgetStazione->tipoFiltroArriviAttivo(),
                                                m_testoFiltroCategorieArrivi, m_testoFiltroStazioniArrivi,
                                                scelte(m_arrivi->categorie(), m_testoFiltroCategorieArrivi),
                                                scelte(m_arrivi->stazioni(), m_testoFiltroStazioniArrivi));
    m_widgetStazione->aggiornaComboFiltroPartenze(m_widgetStazione->tipoFiltroPartenzeAttivo(),
                                                m_testoFiltroCategoriePartenze, m_testoFiltroStazioniPartenze,
                                                scelte(m_partenze->categorie(), m_testoFiltroCategoriePartenze),
                                                scelte(m_partenze->stazioni(), m_testoFiltroStazioniPartenze));

    riapplicaFiltroArrivi();
    riapplicaFiltroPartenze();

    m_ultimoAgg = QDateTime::currentDateTime();
    QString aggiornamento = QStringLiteral("Ultimo aggiornamento: %1").arg(m_ultimoAgg.toString("dd/MM/yyyy hh:mm"));
    if (m_italoDisponibile)
        aggiornamento += QStringLiteral(" - Italo %1").arg(m_aggiornamentoItalo);
    else if (m_italoInAttesa)
        aggiornamento += QStringLiteral(" - Italo: aggiornamento in corso");
    if (m_vtInAttesa)
        aggiornamento += QStringLiteral(" - ViaggiaTreno: aggiornamento in corso");
    const QString errore = QStringLiteral("%1 %2").arg(m_erroreVT, m_erroreItalo).trimmed();
    if (!errore.isEmpty())
        aggiornamento += QStringLiteral(" - Dati parziali: %1").arg(errore);
    m_widgetStazione->impostaAggiornamento(aggiornamento, !errore.isEmpty());
    cambiaStato(!errore.isEmpty() ? statoErrore
                : (m_vtInAttesa || m_italoInAttesa) ? statoInAggiornamento : statoMonitoraggioAttivo);
    emit messaggioStatus(QString::fromUtf8("Aggiornati dati stazione di %1").arg(titolo(true)));
}

//ViaggiaTreno risponde con un errore (HTTP 500) per alcuni nomi completi, ad esempio
//"REGGIO DI CALABRIA CENTRALE", perché nella ricerca usa nomi abbreviati ("REGGIO CAL CLE"):
//in tal caso si riprova togliendo l'ultima parola, ottenendo la lista di stazioni fra cui scegliere
void SchedaStazione::downloadFallito(const QString& errore)
{
    if (m_codice.isEmpty())
    {
        const QString nome = m_nomeRicerca.isEmpty() ? nomeStazione() : m_nomeRicerca;
        const QString nomeRidotto = nome.section(' ', 0, -2, QString::SectionSkipEmpty);
        if (!nomeRidotto.isEmpty())
        {
            m_nomeRicerca = nomeRidotto;
            emit (downloadStazione(idScheda(), m_nomeRicerca));
            return;
        }
    }

    m_vtInAttesa = false;
    m_erroreVT = QStringLiteral("ViaggiaTreno: %1").arg(errore);
    if (m_italoDisponibile)
    {
        aggiornaTabelloni();
        return;
    }
    SchedaQViaggiaTreno::downloadFallito(errore);
    m_widgetStazione->impostaAggiornamento(QString::fromUtf8("Aggiornamento scheda non riuscito: %1").arg(errore), true);
}

void SchedaStazione::modificaNomeStazione()
{
    bool ok;
    QString nuovoNome = QInputDialog::getText(this, QString::fromUtf8("Modifica nome stazione"), QString::fromUtf8("Inserire il nuovo nome della stazione:"),
                                              QLineEdit::Normal, nomeStazione(), &ok);

    if (ok & !nuovoNome.isEmpty())
    {
        m_stazione = nuovoNome;
        m_codice = QString();
        m_nomeRicerca.clear();
        m_widgetStazione->impostaTitolo(titolo());

        //assicurarsi che venga visualizzato il widget della stazione e non il widget di errore
        setCurrentIndex(m_idTabella);
        emit(nomeSchedaCambiato(idScheda()));
        aggiorna();
        avvia();
    }
}

//questo slot risponde ad un attivazione (click, doppio click o quello che
//prevede il sistema operativo) di una cella nelle viste con il prospetto degli arrivi o partenze
//e se il click è avvvenuto in una delle due colonne con link simulati emette un segnale
//che fa aprire la scheda corrispondente
void SchedaStazione::itemAttivato(const QModelIndex& index)
{
    //Utilizzando un modello proxy per il filtraggio sorge una complicazione
    //L'indice ad un elemento del modello proxy non necessariamente
    //corrisponde allo stesso indice del modello originale ed in ogni caso la funzione model()
    //restituisce il modello proxy
    //Di conseguenza si deve per prima cosa recuperare un puntatore al modello filtrato (il proxy)
    const QSortFilterProxyModel *modelloFiltrato = qobject_cast<const QSortFilterProxyModel*>(index.model());
    //Una volta ottenuto utilizzando mapToSource si può convertire l'indice al corrispondente
    //indice nel modello originale
    QModelIndex indice_originale = modelloFiltrato->mapToSource(index);

    int col = indice_originale.column();

    //recupera il puntatore al modello dall'indice
     const ModelloStazione *modello = qobject_cast<const ModelloStazione*>(indice_originale.model());

     if (col == StazioneVT::colStazione)
         emit(apriSchedaStazione(ParserViaggiaTrenoBase::sostituisciNomeStazione(modello->data(indice_originale, Qt::DisplayRole).toString()), true));

     if (col == StazioneVT::colNumero)
         emit(apriSchedaTreno(modello->data(indice_originale, Qt::DisplayRole).toString(),
                              modello->data(indice_originale, Qt::UserRole).toString()));
}

//slot
//cambia il codice della stazione e riaggiorna la scheda
void SchedaStazione::cambiaCodiceStazione(const QString& nuovoCodice)
{
    m_codice = nuovoCodice;
    //Italo in viaggio ragiona per nome: si usa quello della stazione scelta
    const QString nomeScelto = m_parser->listaCodiciStazioni(m_parser->rispostaVT()).key(nuovoCodice);
    if (!nomeScelto.isEmpty())
        m_stazione = nomeScelto;
    setCurrentIndex(m_idTabella);
    aggiorna();
    avvia();
}


//Salva i dati necessari per poter ripristinare la scheda alla prossima apertura
void SchedaStazione::salvaScheda(QSettings& settings)
{
    settings.setValue("tipo scheda", "stazione");
    settings.setValue("intervallo", intervallo());
    settings.setValue("nome stazione", nomeStazione());
    settings.setValue("codice stazione", codiceStazione());

    //salva le impostazioni dei filtri
    settings.setValue("filtro arrivi attivo", m_widgetStazione->tipoFiltroArriviAttivo());
    settings.setValue("filtro categorie arrivi selezionato", m_testoFiltroCategorieArrivi);
    settings.setValue("filtro stazioni arrivi selezionato", m_testoFiltroStazioniArrivi);
    settings.setValue("filtro partenze attivo",m_widgetStazione->tipoFiltroPartenzeAttivo());
    settings.setValue("filtro categorie partenze selezionato", m_testoFiltroCategoriePartenze);
    settings.setValue("filtro stazioni partenze selezionato", m_testoFiltroStazioniPartenze);


}

//riapplica il filtro alla tabella degli arrivi
void SchedaStazione::riapplicaFiltroArrivi()
{
    //per prima cosa invalida il filtro attuale
    m_filtroArrivi->invalidate();
    m_filtroArrivi->setFilterFixedString("");
    m_filtroArrivi->setFilterKeyColumn(-1);



    switch(m_widgetStazione->tipoFiltroArriviAttivo())
    {
    case NessunFiltro: break;
    case FiltraCategoria:
    {
     //si è scelto di filtrare sulla categorie, è inutile procedere però se si è scelto di mostrare tutte le categorie
    if (!m_testoFiltroCategorieArrivi.contains("Tutte"))
    {
    //seleziona la colonna per il filtro
    m_filtroArrivi->setFilterKeyColumn(StazioneVT::colCategoria);
    m_filtroArrivi->setFilterFixedString(m_widgetStazione->filtroArriviAttivo());
     }
    } break;
    case FiltraStazione:
    {
    if (!m_testoFiltroStazioniArrivi.contains("Tutte"))
    {
    m_filtroArrivi->setFilterKeyColumn(StazioneVT::colStazione);
    m_filtroArrivi->setFilterFixedString(m_widgetStazione->filtroArriviAttivo());
    }
    } break;
    }
}

//riapplica il filtro alla tabella delle partenze
void SchedaStazione::riapplicaFiltroPartenze()
{
    //per prima cosa invalida il filtro attuale
    m_filtroPartenze->invalidate();
    m_filtroPartenze->setFilterFixedString("");
    m_filtroPartenze->setFilterKeyColumn(-1);

    switch(m_widgetStazione->tipoFiltroPartenzeAttivo())
    {
    case NessunFiltro: break;
    case FiltraCategoria:
    {
     //si è scelto di filtrare sulla categorie, è inutile procedere però se si è scelto di mostrare tutte le categorie
    if (!m_testoFiltroCategoriePartenze.contains("Tutte"))
    {
    //seleziona la colonna per il filtro
    m_filtroPartenze->setFilterKeyColumn(StazioneVT::colCategoria);
    m_filtroPartenze->setFilterFixedString(m_widgetStazione->filtroPartenzeAttivo());
     }
    } break;
    case FiltraStazione:
    {
    if (!m_testoFiltroStazioniPartenze.contains("Tutte"))
    {
    m_filtroPartenze->setFilterKeyColumn(StazioneVT::colStazione);
    m_filtroPartenze->setFilterFixedString(m_widgetStazione->filtroPartenzeAttivo());
    }
    } break;
    }
}

//questo slot viene attivato quando si cambia il tipo di filtro.
void SchedaStazione::tipoFiltroArriviSelezionato(int tipo)
{
    m_widgetStazione->aggiornaComboFiltroArrivi((tipoFiltro)tipo, m_testoFiltroCategorieArrivi, m_testoFiltroStazioniArrivi,
                                                m_arrivi->categorie(), m_arrivi->stazioni());

   riapplicaFiltroArrivi();
}

void SchedaStazione::tipoFiltroPartenzeSelezionato(int tipo)
{
    m_widgetStazione->aggiornaComboFiltroPartenze((tipoFiltro)tipo, m_testoFiltroCategoriePartenze, m_testoFiltroStazioniPartenze,
                                                m_partenze->categorie(), m_partenze->stazioni());

    riapplicaFiltroPartenze();
}

void SchedaStazione::filtroArriviSelezionato(const QString& filtro)
{
    if (m_widgetStazione->tipoFiltroArriviAttivo() == FiltraCategoria)
        m_testoFiltroCategorieArrivi = filtro;
    else if (m_widgetStazione->tipoFiltroArriviAttivo() == FiltraStazione)
        m_testoFiltroStazioniArrivi = filtro;

    riapplicaFiltroArrivi();
}

void SchedaStazione::filtroPartenzeSelezionato(const QString& filtro)
{
    if (m_widgetStazione->tipoFiltroPartenzeAttivo() == FiltraCategoria)
        m_testoFiltroCategoriePartenze = filtro;
    else if (m_widgetStazione->tipoFiltroPartenzeAttivo() == FiltraStazione)
        m_testoFiltroStazioniPartenze = filtro;

    riapplicaFiltroPartenze();
}


//ripristina i filtri che erano selezionati al momento della chiusura di viaggiatreno
void SchedaStazione::ripristinaFiltri(QSettings &settings)
{
    m_testoFiltroCategorieArrivi = settings.value("filtro categorie arrivi selezionato", "Tutte").toString();
    m_testoFiltroStazioniArrivi = settings.value("filtro stazioni arrivi selezionato", "Tutte").toString();
    m_testoFiltroCategoriePartenze = settings.value("filtro categorie partenze selezionato", "Tutte").toString();
    m_testoFiltroStazioniPartenze =    settings.value("filtro stazioni partenze selezionato", "Tutte").toString();

    tipoFiltro arrivi =  (tipoFiltro)settings.value("filtro arrivi attivo", NessunFiltro).toInt();
    tipoFiltro partenze = (tipoFiltro)settings.value("filtro partenze attivo", NessunFiltro).toInt();

    m_widgetStazione->aggiornaComboFiltroArrivi(arrivi,
                                                m_testoFiltroCategorieArrivi, m_testoFiltroStazioniArrivi,
                                                m_arrivi->categorie(), m_arrivi->stazioni());

    m_widgetStazione->aggiornaComboFiltroPartenze(partenze,
                                                m_testoFiltroCategoriePartenze, m_testoFiltroStazioniPartenze,
                                                m_partenze->categorie(), m_partenze->stazioni());

    m_widgetStazione->impostaComboFiltri(arrivi, partenze);

    riapplicaFiltroArrivi();
    riapplicaFiltroPartenze();
}

//questo metodo controlla se il testo di ciascuno dei 4 filtri attivo è ancora presente nella corrispondente lista
//in caso contrario lo reimposta al valore di default perché non è più applicabile
void SchedaStazione::eliminaFiltriNonApplicabili()
{
    if (!m_arrivi->categorie().contains(m_testoFiltroCategorieArrivi))
        m_testoFiltroCategorieArrivi = "Tutte";
    if (!m_arrivi->stazioni().contains(m_testoFiltroStazioniArrivi))
        m_testoFiltroStazioniArrivi = "Tutte";
    if (!m_partenze->categorie().contains(m_testoFiltroCategoriePartenze))
        m_testoFiltroCategoriePartenze = "Tutte";
    if (!m_partenze->stazioni().contains(m_testoFiltroStazioniPartenze))
        m_testoFiltroStazioniPartenze = "Tutte";
}
