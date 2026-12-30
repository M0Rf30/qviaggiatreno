/***************************************************************************
 *   Copyright (C) 2008-2010 by fra74                                           *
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


#ifndef SCHEDATRENO_H
#define SCHEDATRENO_H

#include "schedaviaggiatreno.h"
#include "parser_json_viaggiatreno.h"
#include "modello_viaggiatreno.h"

#include <QLabel>
#include <QListWidget>

class QViaggiaTreno;
class WidgetDatiTreno;
class MappaTreno;


class SchedaTreno : public SchedaQViaggiaTreno
{
    Q_OBJECT

public:
    SchedaTreno(QViaggiaTreno *parent, const QString & numero, const unsigned int intervalloStandard = 2);

    QString numero() const;
    QString titolo( bool titoloBreve = false) const override;
    QString codiceOrigine() const {return m_codiceStazioneOrigine;}
    void salvaScheda(QSettings& ) override;

public slots:
    void aggiorna() override;
    void downloadTrenoFinito(const QString& numero, const AndamentoTreno& andamento) override;
    void downloadTrenoAmbiguo(const QString& numero, const QMap<QString, QString>& listaCodiciTreno) override;
    void downloadTrenoNonPrevisto(const QString& numero) override;
    void downloadItaloFinito(const QString& numero, const QByteArray& risposta, const QString& erroreRete = QString()) override;
    void downloadArenawaysFinito(const QString& numero, const QByteArray& risposta, const QString& erroreRete = QString()) override;
    void downloadFallito(const QString& errore) override;
    void cambiaCodiceOrigine(const QString& nuovoCodice);

private slots:
    void apriMappaTreno();
    void aggiornaMappaTreno(const TrenoVT::DatiTreno& treno);

private:
    QString m_numero, m_codiceStazioneOrigine;
    int m_idTabelle, m_idNumeroAmbiguo;
    bool m_corsaConclusa = false;
    WidgetDatiTreno* m_widget;
    TrenoVT::DatiTreno m_orarioTreno;
    //finestra della mappa del percorso, aperta dal pulsante della scheda
    MappaTreno* m_mappa = nullptr;

signals:
    void downloadTreno(quint32 idScheda, const QString& numero, const QString& codiceCorsa);
    void codiceOrigineCambiato(SchedaTreno* scheda);
};

//widget che viene mostrato quando il numero treno introdotto risulta ambiguo
//codice nel file schedatreno_widget.cpp
class WidgetDisambiguaNumeroTreno : public QWidget
{
Q_OBJECT

public:
    WidgetDisambiguaNumeroTreno(SchedaQViaggiaTreno *parent, const QString& numero, QMap<QString, QString>listaCodiciTreno);

private:
    QListWidget* lista;

private slots:
    void sceltaTreno();

signals:
    void numeroDisambiguato(const QString& nuovoCodice);
};

class TabellaFermate;
class WidgetDatiTreno : public QWidget
{
        Q_OBJECT

public:
        WidgetDatiTreno(SchedaTreno* parent);

        void impostaNumeroTreno(const QString& numero);
        void impostaAggiornamento(const QString& messaggio, bool errore = false);
        void aggiornaTreno(const TrenoVT::DatiTreno& treno);
        void impostaStato(TrenoVT::StatoTreno stato);
        void impostaStato(TrenoVT::StatoTreno stato, TrenoVT::DatiTreno treno);
        void impostaProvvedimenti(const QString& provvedimenti);

        void inizializza();

private:
        QLabel *m_titolo, *m_aggiornamento;
        QLabel *m_stazionePartenza, *m_partenzaTeorica, *m_binPartenzaProgrammato, *m_partenzaReale, *m_binPartenzaReale;
        QLabel *m_stazioneArrivo, *m_arrivoProgrammato, *m_binArrivoProgrammato, *m_arrivo, *m_binArrivoReale;
        QLabel *m_stato, *m_provvedimenti;
        QTabWidget *m_dettagli;
    TabellaFermate * m_tabella;

private slots:
        void linkAttivato(const QString& testo);
        void itemAttivato(QTableWidgetItem* item);

signals:
    void apriSchedaStazione(const QString&, bool);
    void apriMappaTreno();
    void trenoAggiornato(const TrenoVT::DatiTreno& treno);
};

class TabellaFermate : public QTableWidget
{
Q_OBJECT

public:
        TabellaFermate(QWidget* parent);

        void ridimensionaColonne();

protected:
        void mouseMoveEvent(QMouseEvent *event) override;
};


#endif // SCHEDATRENO_H
