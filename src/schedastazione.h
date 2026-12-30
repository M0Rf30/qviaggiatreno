
/***************************************************************************
 *   Copyright (C) 2008-2012 by fra74   *
 *   francesco.b74@gmail.com   *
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

#ifndef SCHEDASTAZIONE_H
#define SCHEDASTAZIONE_H

#include <QListWidget>
#include <QSortFilterProxyModel>
#include "schedaviaggiatreno.h"
#include "modello_stazione.h"

#include "ui_wgtstazione.h"

enum tipoFiltro {NessunFiltro=0, FiltraCategoria=1, FiltraStazione=2};

class QViaggiaTreno;

class WidgetStazione: public QWidget, private Ui::wgtStazione
{
    Q_OBJECT
public:
    WidgetStazione(QWidget *parent, QAbstractItemModel* modelloArrivi,
                   QAbstractItemModel *modelloPartenze);

    void impostaTitolo(const QString& titolo);
    void impostaAggiornamento(const QString& aggiornamento, bool errore = false);
    tipoFiltro tipoFiltroArriviAttivo() const {return (tipoFiltro)comboBoxTipoFiltroArrivi->currentIndex();}
    tipoFiltro tipoFiltroPartenzeAttivo() const {return (tipoFiltro)comboBoxTipoFiltroPartenze->currentIndex();}
    QString filtroArriviAttivo() const {return comboBoxFiltroArrivi->currentText();}
    QString  filtroPartenzeAttivo() const {return comboBoxFiltroPartenze->currentText();}
    void aggiornaComboFiltroArrivi(tipoFiltro filtro, QString filtroCategoria, QString filtroStazione, QStringList categorie, QStringList stazioni);
    void aggiornaComboFiltroPartenze(tipoFiltro filtro, QString filtroCategoria, QString filtroStazione, QStringList categorie, QStringList stazioni);
    void impostaComboFiltri(tipoFiltro arrivi, tipoFiltro partenze);

public Q_SLOTS:
    void mouseEntered(const QModelIndex& index);
};

class SchedaStazione : public SchedaQViaggiaTreno
{
    Q_OBJECT

public:
    SchedaStazione(QViaggiaTreno *parent, const QString& nome, bool nomeEsatto, const unsigned int intervalloStandard = 2);

    QString nomeStazione() const;
    QString codiceStazione() const { return m_codice; }
    QString titolo( bool titoloBreve = false) const override;
    void salvaScheda(QSettings& settings) override;
    virtual void ripristinaFiltri(QSettings& settings);
    //usati dal downloader per consegnare la risposta di Italo in viaggio alla richiesta con generazione
    bool attendeStazioneItalo(quint64 generazione) const {return m_generazioneItalo == generazione;}
    void downloadStazioneItaloFinito(quint64 generazione, bool supportata, const QByteArray& risposta,
                                     const QString& errore = QString());
    //usati dal downloader per consegnare il tabellone Arenaways alla richiesta con generazione
    bool attendeStazioneArenaways(quint64 generazione) const {return m_generazioneArenaways == generazione;}
    void downloadStazioneArenawaysFinito(quint64 generazione, const QList<StazioneVT::DatiTreno>& arrivi,
                                         const QList<StazioneVT::DatiTreno>& partenze, const QString& errore);

public Q_SLOTS:
    void aggiorna() override;
    void cambiaCodiceStazione(const QString& nuovoCodice);
    void modificaNomeStazione();

    void downloadStazioniTrovate(const QList<StazioneTrovata>& stazioni) override;
    void downloadTabelloni(const QList<StazioneVT::DatiTreno>& arrivi, const QList<StazioneVT::DatiTreno>& partenze) override;
    void downloadFallito(const QString& errore) override;

    //slot collegati ai widget della scheda (pubblici perché connessi da WidgetStazione)
    void itemAttivato(const QModelIndex& index);
    void tipoFiltroArriviSelezionato(int);
    void tipoFiltroPartenzeSelezionato(int);
    void filtroArriviSelezionato(const QString&);
    void filtroPartenzeSelezionato(const QString&);


private:
    int m_idTabella, m_idNomeSbagliato, m_idNomeAmbiguo;
    bool m_nomeEsatto;
    QString m_stazione, m_codice;
    //nome usato per la ricerca quando quello completo provoca un errore di ViaggiaTreno
    QString m_nomeRicerca;
    //stato del tabellone Italo in viaggio, affiancato a quello di ViaggiaTreno
    quint64 m_generazioneItalo = 0;
    QString m_nomeItalo, m_erroreVT, m_erroreItalo, m_aggiornamentoItalo;
    bool m_vtDisponibile = false, m_italoDisponibile = false, m_italoInAttesa = false, m_vtInAttesa = false;
    //tabellone Arenaways della linea Cuneo-Savigliano: disponibile solo per le stazioni di quella linea
    quint64 m_generazioneArenaways = 0;
    QString m_codiceArenaways, m_erroreArenaways;
    bool m_arenawaysInAttesa = false;
    QList<StazioneVT::DatiTreno> m_arriviArenaways, m_partenzeArenaways;
    //true quando il monitoraggio è fermo perché il nome non è valido per ViaggiaTreno
    bool m_fermataPerNome = false;
    QList<StazioneVT::DatiTreno> m_arriviVT, m_partenzeVT, m_arriviItalo, m_partenzeItalo;
    void richiediStazioneItalo();
    void richiediStazioneArenaways();
    void aggiornaTabelloni();
    WidgetStazione* m_widgetStazione;
    //codici delle stazioni trovate per nome (nome → codice), usati per scegliere la stazione
    QMap<QString, QString> m_codiciStazioni;

    ModelloStazione *m_arrivi,  *m_partenze;
    QSortFilterProxyModel *m_filtroArrivi, *m_filtroPartenze;


    QString m_testoFiltroCategorieArrivi, m_testoFiltroCategoriePartenze,
        m_testoFiltroStazioniArrivi, m_testoFiltroStazioniPartenze;

    QWidget* creaWidgetErroreNome();
    void aggiornaComboFiltroArrivi(tipoFiltro filtroAttivo);
    void aggiornaComboFiltroPartenze(tipoFiltro filtroAttivo);

    void riapplicaFiltroArrivi();
    void riapplicaFiltroPartenze();
    void eliminaFiltriNonApplicabili();


Q_SIGNALS:
    void downloadStazione(quint32, const QString&);
    void downloadStazioneConCodice(quint32, const QString&);
    void downloadStazioneItalo(quint32, const QString&, quint64);
    void downloadStazioneArenaways(quint32, const QString&, const QString&, quint64);

};


//widget che viene mostrato quando il nome della stazione introdotto risulta ambiguo
//codice nel file schedastazione_widget.cpp
class WidgetDisambiguaNome : public QWidget
{
    Q_OBJECT

public:
    WidgetDisambiguaNome(SchedaStazione *parent, QMap<QString, QString>listaCodiciStazioni);

private:
    QListWidget* listaNomi;

private Q_SLOTS:
    void sceltaNomeStazione();

Q_SIGNALS:
    void nomeDisambiguato(const QString& nuovoCodice);
};


//widget che visualizza il prospetto arrivi/partenze della stazione

#endif
