#ifndef PARSER_ITALO_H
#define PARSER_ITALO_H

#include "parser_viaggiatreno_treno.h"

class ParserItalo
{
public:
    bool analizza(const QByteArray& risposta, const QString& numero, QString& errore);
    void aggiornaTreno(TrenoVT::DatiTreno& treno) const;
    void aggiornaLista(ListaVT::DatiTreno& treno) const;
    QString aggiornamento() const {return m_aggiornamento;}
    //vero se Italo non ha il treno (risposta IsEmpty)
    bool trenoNonPrevisto() const {return m_riepilogo.statoTreno() == TrenoVT::TrenoNonPrevisto;}

private:
    TrenoVT::DatiTreno m_riepilogo;
    QList<TrenoVT::Fermata> m_fermate;
    QString m_aggiornamento;
};

#endif
