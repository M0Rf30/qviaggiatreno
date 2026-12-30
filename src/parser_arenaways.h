#ifndef PARSER_ARENAWAYS_H
#define PARSER_ARENAWAYS_H

#include "modello_stazione.h"
#include "modello_viaggiatreno.h"
#include <QJsonObject>
#include <QPair>
#include <QStringList>

//Pagine Next.js di arenaways.it: i dati sono nei chunk "self.__next_f.push([1,\"...\"])"
class ParserArenaways
{
public:
    //analizza la pagina di un treno; falso con errore se la pagina non e' leggibile o i dati non sono disponibili
    bool analizzaTreno(const QByteArray& pagina, const QString& numero, QString& errore);
    //numeri dei treni della pagina di una tratta, vuoti se la tratta non ha corse oggi
    static bool analizzaTratta(const QByteArray& pagina, QStringList& numeri, QString& errore);
    void aggiornaTreno(TrenoVT::DatiTreno& treno) const;
    void aggiornaLista(ListaVT::DatiTreno& treno) const;
    //vero se Arenaways non ha il treno (dati del treno nulli)
    bool trenoNonPrevisto() const {return m_nonPrevisto;}

    //tratte (partenza, arrivo) da interrogare per il tabellone di una stazione della linea Cuneo-Savigliano
    static QList<QPair<QString, QString>> tratteStazione(const QString& codiceStazione);
    //riga del tabellone per la fermata indicata del treno analizzato; falsa se il treno non vi si ferma
    bool rigaStazione(const QString& nomeStazione, bool arrivi, StazioneVT::DatiTreno& riga) const;
    //aggiunge al tabellone di ViaggiaTreno e Italo i treni Arenaways, sostituendo le corrispondenze
    static QList<StazioneVT::DatiTreno> unisci(const QList<StazioneVT::DatiTreno>& viaggiatreno,
                                              const QList<StazioneVT::DatiTreno>& arenaways);

private:
    bool analizzaDati(const QJsonObject& dati, const QString& numero, QString& errore);

    TrenoVT::DatiTreno m_riepilogo;
    QList<TrenoVT::Fermata> m_fermate;
    //fermate grezze, con gli orari di arrivo e partenza necessari al tabellone
    QList<QJsonObject> m_tappe;
    bool m_nonPrevisto = false;
};

#endif
