/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

#include "debug_rete.h"

#include <QDateTime>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <cstdio>

namespace
{
bool s_abilitato = false;

QByteArray nomeOperazione(QNetworkAccessManager::Operation op)
{
    switch (op)
    {
    case QNetworkAccessManager::HeadOperation: return "HEAD";
    case QNetworkAccessManager::GetOperation: return "GET";
    case QNetworkAccessManager::PutOperation: return "PUT";
    case QNetworkAccessManager::PostOperation: return "POST";
    case QNetworkAccessManager::DeleteOperation: return "DELETE";
    default: return "CUSTOM";
    }
}

void scrivi(const QByteArray &testo)
{
    fwrite(testo.constData(), 1, testo.size(), stderr);
    fflush(stderr);
}

QByteArray intestazione(quint64 id, const char *direzione)
{
    return QByteArray("\n===== [") + QByteArray::number(id) + "] " + direzione + " "
            + QDateTime::currentDateTime().toString(Qt::ISODateWithMs).toUtf8() + " =====\n";
}
}

NetworkAccessManagerDebug::NetworkAccessManagerDebug(QObject *parent)
    : QNetworkAccessManager(parent), m_contatore(0)
{
}

bool NetworkAccessManagerDebug::abilitato()
{
    return s_abilitato;
}

void NetworkAccessManagerDebug::abilita(bool attivo)
{
    s_abilitato = attivo;
}

QNetworkReply *NetworkAccessManagerDebug::createRequest(Operation op, const QNetworkRequest &request,
                                                        QIODevice *outgoingData)
{
    const quint64 id = ++m_contatore;

    QByteArray testo = intestazione(id, "RICHIESTA");
    testo += nomeOperazione(op) + " " + request.url().toEncoded() + "\n";
    const QList<QByteArray> nomi = request.rawHeaderList();
    for (const QByteArray &nome : nomi)
        testo += nome + ": " + request.rawHeader(nome) + "\n";
    //peek non consuma i dati, che restano disponibili per l'invio; un dispositivo sequenziale
    //non ha una dimensione affidabile e non si può ispezionare senza consumarlo
    if (outgoingData)
    {
        if (outgoingData->isSequential())
            testo += "\n(corpo non registrato: dispositivo sequenziale, dimensione ignota)\n";
        else
            testo += "\n" + outgoingData->peek(outgoingData->size()) + "\n";
    }
    scrivi(testo);

    QNetworkReply *reply = QNetworkAccessManager::createRequest(op, request, outgoingData);

    //questa connessione è fatta prima di quelle del chiamante, quindi la risposta viene
    //letta (con peek, senza consumarla) prima che il chiamante la elabori
    connect(reply, &QNetworkReply::finished, this, [reply, id]()
    {
        QByteArray testo = intestazione(id, "RISPOSTA");
        testo += reply->url().toEncoded() + "\n";
        testo += "HTTP " + reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toByteArray();
        if (reply->error() != QNetworkReply::NoError)
            testo += " errore: " + reply->errorString().toUtf8();
        testo += "\n";
        const QList<QNetworkReply::RawHeaderPair> intestazioni = reply->rawHeaderPairs();
        for (const QNetworkReply::RawHeaderPair &coppia : intestazioni)
            testo += coppia.first + ": " + coppia.second + "\n";
        testo += "\n" + reply->peek(reply->bytesAvailable()) + "\n";
        scrivi(testo);
    });

    return reply;
}
