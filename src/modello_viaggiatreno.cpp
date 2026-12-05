#include "modello_viaggiatreno.h"

#include <QPair>

void TrenoVT::DatiTreno::inizializza()
{
    m_statoTreno = DatiSconosciuti;
    m_dati.clear();
    m_fermate.clear();
}

TrenoVT::Fermata::Fermata() = default;

TrenoVT::Transito::Transito() = default;

ListaVT::DatiTreno::DatiTreno(const QString& numero)
{
    m_numero = numero;
}

//cancella tutti i dati del treno tranne numero
void ListaVT::DatiTreno::cancella()
{
    m_dati.clear();
    m_stato = TrenoVT::DatiSconosciuti;
}

//restituisce una stringa con lo stato del treno
QString ListaVT::DatiTreno::stringaStatoTreno() const
{
    QString stringa;
    switch(m_stato)
    {
    case TrenoVT::DatiSconosciuti: stringa = QString::fromUtf8("Stato sconosciuto"); break;
    case TrenoVT::TrenoNonPrevisto: stringa = QString::fromUtf8("Non previsto oggi"); break;
    case TrenoVT::TrenoNonPartito: stringa = QString::fromUtf8("Non ancora partito"); break;
    case TrenoVT::TrenoInViaggio: stringa = QString::fromUtf8("In viaggio"); break;
    case TrenoVT::TrenoArrivato: stringa = QString::fromUtf8("Arrivato"); break;
    case TrenoVT::TrenoCancellato: stringa = QString::fromUtf8("Soppresso"); break;
    }

    return stringa;
}

void ListaVT::DatiTreno::aggiornaDaTreno(const TrenoVT::DatiTreno& dati)
{
    cancella();
    impostaStatoTreno(dati.statoTreno());
    impostaDato(dtCategoria, dati.categoriaTreno());
    const QPair<Dati, TrenoVT::Dati> corrispondenze[] = {
        {dtOrigine, TrenoVT::dtPartenza},
        {dtDestinazione, TrenoVT::dtArrivo},
        {dtPartenzaProgrammata, TrenoVT::dtOrarioPartenzaProgrammato},
        {dtPartenzaEffettiva, TrenoVT::dtOrarioPartenzaReale},
        {dtArrivoProgrammato, TrenoVT::dtOrarioArrivoProgrammato},
        {dtArrivoEffettivo, TrenoVT::dtOrarioArrivo},
        {dtUltimoRilevamento, TrenoVT::dtUltimoRilevamento},
        {dtOrarioTransito, TrenoVT::dtOrarioTransito},
        {dtRitardoTransito, TrenoVT::dtRitardoTransito}
    };
    for (const auto& coppia : corrispondenze)
        impostaDato(coppia.first, dati.dato(coppia.second));
    //i provvedimenti (es. dati non aggiornati di Italo) sostituiscono il ritardo
    if (!dati.dato(TrenoVT::dtProvvedimenti).isEmpty())
        impostaDato(dtRitardoTransito, dati.dato(TrenoVT::dtProvvedimenti));
    for (const TrenoVT::Fermata* fermata : dati.fermate())
        if (fermata->effettuata())
        {
            impostaDato(dtUltimaFermata, fermata->nomeFermata());
            impostaDato(dtOrarioFermataProgrammato, fermata->oraArrivoProgrammata());
            impostaDato(dtOrarioFermataEffettivo, fermata->oraArrivoReale());
        }
}
