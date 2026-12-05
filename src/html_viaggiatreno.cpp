/***************************************************************************
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

#include "html_viaggiatreno.h"

#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamWriter>

#include <libxml/HTMLparser.h>
#include <libxml/tree.h>

namespace
{

QString daXmlChar(const xmlChar* s)
{
    return s ? QString::fromUtf8(reinterpret_cast<const char*>(s)) : QString();
}

bool nomeXmlValido(const QString& nome)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9._-]*$"));
    return re.match(nome).hasMatch();
}

bool elementoScartato(const QString& nome)
{
    return nome == QLatin1String("script") || nome == QLatin1String("style") ||
           nome == QLatin1String("noscript");
}

QString compattaSpazi(const QString& testo)
{
    static const QRegularExpression re(QStringLiteral("\\s+"));
    return QString(testo).replace(re, QStringLiteral(" "));
}

//un commento XML non può contenere "--" né terminare con "-"
QString commentoValido(QString testo)
{
    while (testo.contains(QLatin1String("--")))
        testo.replace(QLatin1String("--"), QLatin1String("- -"));
    if (testo.endsWith(QLatin1Char('-')))
        testo += QLatin1Char(' ');
    return testo;
}

void scriviNodi(QXmlStreamWriter& w, xmlNode* primo)
{
    for (xmlNode* n = primo; n; n = n->next)
    {
        switch (n->type)
        {
        case XML_ELEMENT_NODE:
        {
            const QString nome = daXmlChar(n->name).toLower();
            if (elementoScartato(nome))
                break;

            //un nome di elemento non valido in XML viene omesso, mantenendone il contenuto
            if (!nomeXmlValido(nome))
            {
                scriviNodi(w, n->children);
                break;
            }

            w.writeStartElement(nome);
            QSet<QString> attributiScritti;
            for (xmlAttr* a = n->properties; a; a = a->next)
            {
                const QString nomeAttr = daXmlChar(a->name).toLower();
                if (a->ns || nomeAttr == QLatin1String("xmlns") || !nomeXmlValido(nomeAttr) ||
                    attributiScritti.contains(nomeAttr))
                    continue;
                attributiScritti.insert(nomeAttr);

                xmlChar* valore = xmlNodeListGetString(n->doc, a->children, 1);
                w.writeAttribute(nomeAttr, daXmlChar(valore));
                xmlFree(valore);
            }
            scriviNodi(w, n->children);
            w.writeEndElement();
            break;
        }
        case XML_TEXT_NODE:
        case XML_CDATA_SECTION_NODE:
            w.writeCharacters(compattaSpazi(daXmlChar(n->content)));
            break;
        case XML_COMMENT_NODE:
            w.writeComment(commentoValido(daXmlChar(n->content)));
            break;
        default:
            break;
        }
    }
}

}

QString HtmlViaggiaTreno::normalizza(const QByteArray& html)
{
    QByteArray dati = html;
    if (dati.startsWith("\xEF\xBB\xBF"))
        dati.remove(0, 3);

    htmlDocPtr doc = htmlReadMemory(dati.constData(), int(dati.size()), nullptr, "UTF-8",
                                    HTML_PARSE_RECOVER | HTML_PARSE_NOERROR |
                                    HTML_PARSE_NOWARNING | HTML_PARSE_NONET);
    if (!doc)
        return QString();

    QString risultato;
    QXmlStreamWriter w(&risultato);
    w.writeStartDocument();
    scriviNodi(w, doc->children);
    w.writeEndDocument();

    xmlFreeDoc(doc);
    return risultato;
}
