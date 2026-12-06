#ifndef PARSER_STAZIONE_ITALO_H
#define PARSER_STAZIONE_ITALO_H

#include "modello_stazione.h"
#include <QDateTime>
#include <QJsonArray>

class ParserStazioneItalo
{
public:
    static bool leggiStazioni(const QByteArray& risposta, QJsonArray& stazioni, QString& errore);
    static QString codiceStazione(const QJsonArray& stazioni, const QString& nome);
    //adesso serve a datare gli orari HH:mm del tabellone (che non riportano la data) anche a cavallo della mezzanotte
    bool analizza(const QByteArray& risposta, QString& errore,
                  const QDateTime& adesso = QDateTime::currentDateTime());

    QList<StazioneVT::DatiTreno> arrivi() const {return m_arrivi;}
    QList<StazioneVT::DatiTreno> partenze() const {return m_partenze;}
    QString aggiornamento() const {return m_aggiornamento;}
    //inserisce i treni Italo tra quelli di ViaggiaTreno, che mantengono il proprio ordine, secondo l'istante reale
    static QList<StazioneVT::DatiTreno> unisci(const QList<StazioneVT::DatiTreno>& viaggiatreno,
                                              const QList<StazioneVT::DatiTreno>& italo);

private:
    QList<StazioneVT::DatiTreno> m_arrivi, m_partenze;
    QString m_aggiornamento;
};

#endif
