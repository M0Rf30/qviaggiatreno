/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

#ifndef DEBUG_RETE_H
#define DEBUG_RETE_H

#include <QNetworkAccessManager>

//QNetworkAccessManager che scrive su stderr ogni richiesta (con il corpo dei POST)
//e la relativa risposta grezza, così come ricevuta dal server, prima di qualunque analisi
class NetworkAccessManagerDebug : public QNetworkAccessManager
{
    Q_OBJECT

public:
    explicit NetworkAccessManagerDebug(QObject *parent = nullptr);

    static bool abilitato();
    static void abilita(bool attivo);

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request,
                                 QIODevice *outgoingData = nullptr) override;

private:
    quint64 m_contatore;
};

#endif
