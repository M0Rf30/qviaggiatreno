#ifndef XML_COMPAT_H
#define XML_COMPAT_H

#include <QDomDocument>
#include <QIODevice>
#include <QString>

// Qt 6.5 deprecates the overloads of QDomDocument::setContent with
// errorMsg/errorLine/errorColumn arguments in favour of ParseOptions.
namespace XmlCompat {

inline bool setContent(QDomDocument &doc, const QString &testo, QString *messaggio, int *riga, int *colonna)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const QDomDocument::ParseResult risultato = doc.setContent(testo, QDomDocument::ParseOption::Default);
    if (messaggio) *messaggio = risultato.errorMessage;
    if (riga) *riga = int(risultato.errorLine);
    if (colonna) *colonna = int(risultato.errorColumn);
    return bool(risultato);
#else
    return doc.setContent(testo, false, messaggio, riga, colonna);
#endif
}

inline bool setContent(QDomDocument &doc, QIODevice *dispositivo, QString *messaggio, int *riga, int *colonna)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const QDomDocument::ParseResult risultato = doc.setContent(dispositivo, QDomDocument::ParseOption::Default);
    if (messaggio) *messaggio = risultato.errorMessage;
    if (riga) *riga = int(risultato.errorLine);
    if (colonna) *colonna = int(risultato.errorColumn);
    return bool(risultato);
#else
    return doc.setContent(dispositivo, false, messaggio, riga, colonna);
#endif
}

}

#endif // XML_COMPAT_H
