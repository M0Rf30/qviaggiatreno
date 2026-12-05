#ifndef PARSER_STAZIONE_ITALO_H
#define PARSER_STAZIONE_ITALO_H

#include "parser_viaggiatreno_stazione.h"
#include <QJsonArray>

class ParserStazioneItalo
{
public:
    static bool leggiStazioni(const QByteArray& risposta, QJsonArray& stazioni, QString& errore);
    static QString codiceStazione(const QJsonArray& stazioni, const QString& nome);
    bool analizza(const QByteArray& risposta, QString& errore);

    QList<StazioneVT::DatiTreno> arrivi() const {return m_arrivi;}
    QList<StazioneVT::DatiTreno> partenze() const {return m_partenze;}
    QString aggiornamento() const {return m_aggiornamento;}
    static QList<StazioneVT::DatiTreno> unisci(const QList<StazioneVT::DatiTreno>& viaggiatreno,
                                              const QList<StazioneVT::DatiTreno>& italo);

private:
    QList<StazioneVT::DatiTreno> m_arrivi, m_partenze;
    QString m_aggiornamento;
};

#endif
