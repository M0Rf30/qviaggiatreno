/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

#ifndef HTML_VIAGGIATRENO_H
#define HTML_VIAGGIATRENO_H

#include <QByteArray>
#include <QString>

namespace HtmlViaggiaTreno
{
    //analizza l'HTML (anche malformato) restituito da ViaggiaTreno con il parser HTML
    //di libxml2 e lo riscrive come XHTML ben formato, analizzabile da QDomDocument.
    //Gli elementi script/style vengono scartati e gli spazi consecutivi nel testo
    //vengono compattati in un singolo spazio.
    QString normalizza(const QByteArray& html);
}

#endif // HTML_VIAGGIATRENO_H
