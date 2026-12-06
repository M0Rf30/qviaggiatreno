#ifndef PARSER_JSON_VIAGGIATRENO_H
#define PARSER_JSON_VIAGGIATRENO_H

#include <QByteArray>
#include <QDateTime>
#include <QTimeZone>
#include <QList>
#include <QString>

#include "modello_stazione.h"
#include "modello_viaggiatreno.h"

//parser dell'API JSON "resteasy" di ViaggiaTreno, usata dall'app Android

//una corsa trovata cercando il numero del treno (cercaNumeroTreno)
struct CorsaTreno
{
    QString numero;
    QString codiceOrigine;
    QString descrizioneOrigine;
    qint64 millisPartenza = 0;
};

//una fermata di andamentoTreno, anche soppressa; gli orari sono in millisecondi, 0 se assenti
struct FermataTreno
{
    QString stazione;
    QString codice;
    int progressivo = 0;
    int ritardo = 0;
    bool effettuata = false;
    bool soppressa = false;
    qint64 arrivoProgrammatoMillis = 0;
    qint64 arrivoRealeMillis = 0;
    qint64 partenzaProgrammataMillis = 0;
    qint64 partenzaRealeMillis = 0;
    QString binarioProgrammato;
    QString binarioReale;
};

//lo stato di una corsa (andamentoTreno), con le fermate in ordine di percorso
struct AndamentoTreno
{
    QString numero;
    QString categoria;
    QString origine;
    QString destinazione;
    //codice della stazione di origine (idOrigine) e partenza della corsa in ms (dataPartenzaTreno), 0 se assente
    QString codiceOrigine;
    qint64 dataPartenzaMillis = 0;
    QString stazioneUltimoRilevamento;
    qint64 oraUltimoRilevamentoMillis = 0;
    int ritardo = 0;
    bool arrivato = false;
    bool nonPartito = false;
    bool cancellato = false;
    QList<FermataTreno> fermate;

    //"CODICE;MILLIS" se la corsa è identificata per intero, altrimenti il solo codice (vuoto se ignoto)
    QString codiceCorsa() const
    {
        return dataPartenzaMillis != 0 && !codiceOrigine.isEmpty()
                ? codiceOrigine + QLatin1Char(';') + QString::number(dataPartenzaMillis) : codiceOrigine;
    }
};

//una stazione trovata da autocompletaStazione
struct StazioneTrovata
{
    QString nome;
    QString codice;
};

//una riga del tabellone di una stazione (partenze o arrivi)
struct TrenoTabellone
{
    QString numero;
    QString categoria;
    QString origine;
    QString destinazione;
    QString codiceOrigine;
    QString binarioProgrammato;
    QString binarioReale;
    qint64 dataPartenzaMillis = 0;
    qint64 orarioMillis = 0;
    int ritardo = 0;
    bool cancellato = false;
    bool parzialmenteSoppresso = false;
    bool effettuato = false;
};

//fuso orario di Roma, creato una sola volta; può essere non valido se manca il database dei fusi
const QTimeZone& fusoRoma();

//millisecondi dall'epoca nell'ora italiana (ora locale se il fuso di Roma non è disponibile)
QDateTime dataOraItaliana(qint64 millis);

//data del tabellone nel formato accettato dal servizio JSON, con l'offset reale di Roma (GMT+0100 / GMT+0200)
QString dataTabellone(const QDateTime& istante);

//accetta un oggetto o un array; un corpo vuoto o non valido dà una lista vuota
QList<CorsaTreno> parseCercaNumeroTreno(const QByteArray& json);

//cercaNumeroTrenoTrenoAutocomplete: una riga per corsa nella forma "NUM - ORIGINE - DD/MM/YY|NUM-CODICE-MILLIS"
QList<CorsaTreno> parseCercaNumeroTrenoAutocomplete(const QByteArray& testo);

//il testo ha una stazione per riga nella forma NOME|CODICE
QList<StazioneTrovata> parseAutocompletaStazione(const QByteArray& testo);

//arrivo indica se il tabellone è quello degli arrivi (partenze altrimenti)
QList<TrenoTabellone> parseTabellone(const QByteArray& json, bool arrivo);

//converte le righe del tabellone nel formato della tabella della scheda stazione; arrivo sceglie la stazione mostrata
QList<StazioneVT::DatiTreno> righeTabellone(const QList<TrenoTabellone>& righe, bool arrivo);

//restituisce false se il corpo non è un oggetto JSON (ViaggiaTreno risponde vuoto per le corse non disponibili)
bool parseAndamentoTreno(const QByteArray& json, AndamentoTreno& andamento);

//riempie il riepilogo e le fermate di un treno con i dati di andamentoTreno; orari in HH:mm, ora italiana
void impostaDatiTreno(const AndamentoTreno& andamento, TrenoVT::DatiTreno& treno);

//corregge i nomi delle stazioni che ViaggiaTreno scrive in modo diverso da quello usato nelle schede
QString sostituisciNomeStazione(const QString& nome);

#endif // PARSER_JSON_VIAGGIATRENO_H
