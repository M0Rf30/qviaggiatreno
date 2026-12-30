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
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 ***************************************************************************/

#ifndef DOWNLOAD_VIAGGIATRENO_H
#define DOWNLOAD_VIAGGIATRENO_H

#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPair>
#include <QQueue>
#include <QSet>
#include <QString>
#include <functional>
#include <memory>


#include "parser_json_viaggiatreno.h"

class QViaggiaTreno;
class DownloadViaggiaTreno;
class DownloadViaggiaTrenoItem;
class SchedaQViaggiaTreno;
class QNetworkReply;
class QTimer;

//questa classe è la classe in cui viene centralizzato il download delle schede
//da viaggiatreno
class DownloadViaggiaTreno : public QObject
{
	Q_OBJECT
public:
	DownloadViaggiaTreno(QViaggiaTreno* qvt, QNetworkAccessManager* nam);

signals:
    void statoViaggiaTreno(bool);

public slots:
	//mette in coda la richiesta di scaricare da Viaggiatreno la scheda di una stazione, fornendo il nome della stazione
	void downloadStazione(quint32 idScheda, const QString& nomeStazione);

	//mette in coda la richiesta di scaricare da ViaggiaTreno la scheda di una stazione, fornendone il codice
	void downloadStazioneCodice(quint32 idScheda, const QString& codiceStazione);

	//richiede il tabellone della stazione a Italo in viaggio; la generazione scarta le risposte superate
	void downloadStazioneItalo(quint32 idScheda, const QString& nomeStazione, quint64 generazione);

	//richiede ad Arenaways il tabellone della stazione, se fa parte della linea Cuneo-Savigliano
	void downloadStazioneArenaways(quint32 idScheda, const QString& codiceStazione, const QString& nomeStazione, quint64 generazione);

	//mette in coda la richiesta di scaricare l'andamento di un treno dal servizio JSON di ViaggiaTreno.
	//codiceCorsa è vuoto per la ricerca per numero, oppure "CODICE" (stazione di origine) o "CODICE;MILLIS"
	//(partenza della corsa scelta tra quelle proposte)
	void downloadTreno(quint32 idScheda, const QString& numero, const QString& codiceCorsa);

    //avvia il download
    void avvia();


private:
	void accoda(DownloadViaggiaTrenoItem *item);
	void inviaGetJson(DownloadViaggiaTrenoItem *item, const QString& percorso,
					  std::function<void(QNetworkReply*)> gestore);
	void richiestaHTTPStazioneConNome(DownloadViaggiaTrenoItem *item);
	void richiestaHTTPStazioneConCodice(DownloadViaggiaTrenoItem *item);
	void richiestaHTTPTreno(DownloadViaggiaTrenoItem *item);
	void richiestaAndamentoTreno(DownloadViaggiaTrenoItem *item, const QString& codiceOrigine, const QString& millis);
	void gestisciCorseTreno(DownloadViaggiaTrenoItem *item, QList<CorsaTreno> corse);
	void richiestaHTTPItalo(DownloadViaggiaTrenoItem *item);
	void richiestaHTTPArenaways(DownloadViaggiaTrenoItem *item);
	void richiestaHTTPStazioneItalo(quint32 idScheda, const QString& nomeStazione, quint64 generazione);

	//tabellone di una stazione della linea Cuneo-Savigliano in costruzione: le pagine delle tratte danno
	//i numeri dei treni, quelle dei treni le righe del tabellone
	struct TabellonArenaways
	{
		quint32 idScheda = 0;
		QString nome;
		quint64 generazione = 0;
		int inAttesa = 0;
		QSet<QString> numeri;
		QList<StazioneVT::DatiTreno> arrivi, partenze;
		QString errore;
	};
	void richiestaTreniArenaways(const std::shared_ptr<TabellonArenaways>& tabellone);
	void completaTabellonArenaways(const std::shared_ptr<TabellonArenaways>& tabellone);

	//elenco stazioni di Italo in viaggio, scaricato una volta sola e poi riusato
	QJsonArray m_stazioniItalo;
	bool m_caricamentoStazioniItalo = false;
	bool m_stazioniItaloCaricate = false;
	struct RichiestaStazioneItalo
	{
		quint32 idScheda;
		QString nome;
		quint64 generazione;
	};
	QList<RichiestaStazioneItalo> m_richiesteStazioniItalo;

private slots:
	void download();
    void downloadItaloEffettuato();
    void downloadArenawaysEffettuato();
    void controllaViaggiaTreno();
    void controlloTerminato();

private:
	QViaggiaTreno* m_qvt;
	QNetworkAccessManager* m_nam;
	QQueue<DownloadViaggiaTrenoItem*> m_codaDownload;
    QTimer *m_timerDownload, *m_timerControlloVT;
    //controllo di funzionamento di ViaggiaTreno in corso (nullptr se nessuno)
    QNetworkReply *m_controlloInCorso = nullptr;
};

//l'enum elenca i tipi diversi di dati possibili scaricabili da viaggiatreno
enum TipoSchedaViaggiaTreno {StazioneConNome, StazioneConCodice, Treno};

//questa classe memorizza i dati di ogni singolo download
class DownloadViaggiaTrenoItem : public QObject
{
	Q_OBJECT
public:
	DownloadViaggiaTrenoItem(quint32 idScheda, TipoSchedaViaggiaTreno tipoScheda);

	//restituisce il tipo di scheda
	TipoSchedaViaggiaTreno tipoScheda() const {return m_tipoSchedaVT;}

	//restituisce data e ora della richiesta di download
	QDateTime dataEOra() const {return m_dataEOra;}

	//restituisce puntatore alla scheda che ha effettuato la richiesta di download
	quint32 idScheda() const {return m_scheda;}

	//restituisce uno dei dati impostati
	QString dato(const QString& nome) const {return m_dati[nome];}

	//imposta un dato
	void impostaDato(const QString& nome, const QString& valore)
		{
		m_dati[nome] = valore;
		}

private:
	quint32 m_scheda;
	TipoSchedaViaggiaTreno m_tipoSchedaVT;
	QMap<QString, QString> m_dati;
	QDateTime m_dataEOra;
};

#endif // DOWNLOAD_VIAGGIATRENO_H
