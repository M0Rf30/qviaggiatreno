/***************************************************************************
 *   Copyright (C) 2011 by fra74                                                                                                           *
 *   francesco.b74@gmail.com                                                                                                             *
 *                                                                                                                                                                     *
 *   This program is free software; you can redistribute it and/or modify                             *
 *   it under the terms of the GNU General Public License as published by                         *
 *   the Free Software Foundation; either version 2 of the License, or                                 *
 *   (at your option) any later version.                                                                                                *
 *                                                                                                                                                                     *
 *   This program is distributed in the hope that it will be useful,                                             *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of                        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                    *
 *   GNU General Public License for more details.                                                                        *
 *                                                                                                                                                                    *
 *   You should have received a copy of the GNU General Public License                           *
 *   along with this program; if not, write to the                                                                            *
 *   Free Software Foundation, Inc.,                                                                                                  *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.                                            *
 ***************************************************************************/

#include "parser_viaggiatreno_treno.h"
#include "utils.h"
#include "xml_compat.h"
#include <QApplication>
#include <QPalette>
#include <QRegularExpression>

namespace {

//dati contenuti in un blocco che descrive una fermata, ad esempio:
//<div class="corpocentrale">
//  <h2>PAOLA</h2>
//  <p>Arrivo Programmato:<br/><strong> 11:50 </strong></p>
//  <p>Arrivo effettivo:<br/><strong> 12:06 </strong></p>
//  Binario Previsto:<br> -- <br> Binario Reale:<br> <strong>3</strong>
//</div>
//i dati vengono individuati tramite le etichette e non tramite la posizione dei nodi,
//perché ViaggiaTreno non chiude sempre gli elementi "p"
struct BloccoFermata
{
    QString nome;
    QString orarioProgrammato;
    //orario effettivo o previsto
    QString orario;
    QString binarioProgrammato;
    QString binarioReale;
};

BloccoFermata analizzaBloccoFermata(const QDomElement& div)
{
    BloccoFermata blocco;
    blocco.nome = div.firstChildElement("h2").text().simplified();

    QString testo;
    for (QDomNode n = div.firstChild(); !n.isNull(); n = n.nextSibling())
    {
        if (n.isText())
            testo += n.toText().data();
        else if (n.isElement() && n.toElement().tagName() != "h2")
            testo += QString(" %1 ").arg(n.toElement().text());
    }

    static const QRegularExpression reEtichetta(
        QStringLiteral("\\b(?:(?:Partenza|Arrivo)\\s+(programmat|effettiv|previst)[oa]|Binario\\s+(Previsto|Reale))\\s*:"),
        QRegularExpression::CaseInsensitiveOption);

    QList<QRegularExpressionMatch> etichette;
    QRegularExpressionMatchIterator it = reEtichetta.globalMatch(testo);
    while (it.hasNext())
        etichette.append(it.next());

    for (int i = 0; i < etichette.count(); i++)
    {
        const QRegularExpressionMatch& m = etichette.at(i);
        const int fine = (i + 1 < etichette.count()) ? etichette.at(i + 1).capturedStart() : testo.length();
        const QString valore = testo.mid(m.capturedEnd(), fine - m.capturedEnd()).simplified();

        const QString binario = m.captured(2).toLower();
        if (binario == "previsto")
            blocco.binarioProgrammato = valore;
        else if (binario == "reale")
            blocco.binarioReale = valore;
        else if (m.captured(1).compare("programmat", Qt::CaseInsensitive) == 0)
            blocco.orarioProgrammato = valore;
        else
            blocco.orario = valore;
    }

    return blocco;
}

//restituisce, in ordine, tutti gli elementi div che descrivono una fermata (contengono un titolo h2)
QList<QDomElement> blocchiFermata(const QDomElement& body)
{
    QList<QDomElement> blocchi;
    QDomNodeList elementiDiv = body.elementsByTagName("div");
    for (int i = 0; i < elementiDiv.count(); i++)
    {
        QDomElement div = elementiDiv.at(i).toElement();
        if (!div.firstChildElement("h2").isNull())
            blocchi.append(div);
    }
    return blocchi;
}

//restituisce il blocco dell'ultima fermata effettuata, preceduto da un div con il testo
//"Ultima fermata effettuata"
QDomElement bloccoUltimaFermata(const QList<QDomElement>& blocchi)
{
    for (const QDomElement& div : blocchi)
        if (div.previousSiblingElement("div").text().contains("Ultima fermata effettuata"))
            return div;
    return QDomElement();
}

//restituisce il testo del div con la situazione del treno, ad esempio
//"Il treno viaggia con 13 minuti di ritardo Ultimo rilevamento a CAPO BONIFATI alle ore 12:24"
QString testoSituazione(const QDomElement& body)
{
    QDomNodeList elementiDiv = body.elementsByTagName("div");
    for (int i = 0; i < elementiDiv.count(); i++)
    {
        const QString testo = elementiDiv.at(i).toElement().text().simplified();
        if (testo.startsWith("Il treno"))
            return testo;
    }
    return QString();
}

//estrae dal testo della situazione il ritardo nella forma "N minuti in ritardo/anticipo" o "in orario"
QString ritardoSituazione(const QString& situazione)
{
    static const QRegularExpression reRitardo(QStringLiteral("(\\d+)\\s+minut[oi]\\s+di\\s+(ritardo|anticipo)"),
                                              QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = reRitardo.match(situazione);
    if (m.hasMatch())
    {
        if (m.captured(1) == "1")
            return QString::fromUtf8("1 minuto in %1").arg(m.captured(2));
        return QString::fromUtf8("%1 minuti in %2").arg(m.captured(1), m.captured(2));
    }
    if (situazione.contains("in orario", Qt::CaseInsensitive))
        return QString::fromUtf8("in orario");
    return QString();
}

//estrae dal testo della situazione località e orario dell'ultimo rilevamento
bool ultimoRilevamento(const QString& situazione, QString& localita, QString& orario)
{
    static const QRegularExpression reRilevamento(QStringLiteral("Ultimo rilevamento a\\s+(.*?)\\s+alle ore\\s+(\\d{1,2}:\\d{2})"),
                                                  QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = reRilevamento.match(situazione);
    if (!m.hasMatch())
        return false;
    localita = m.captured(1);
    orario = m.captured(2);
    return true;
}

} // namespace

// memorizza messaggio, riga e colonna dell'ultimo errore di analisi
void ParserTrenoViaggiaTreno::impostaErrore(const QString &messaggio, int riga, int colonna)
{
    m_err = messaggio;
    m_riga = riga;
    m_col = colonna;
}

ParserTrenoViaggiaTreno::ParserTrenoViaggiaTreno(SchedaQViaggiaTreno* scheda)
{
    m_scheda = scheda;
}

void ParserTrenoViaggiaTreno::inizializza()
{
    m_err = "";

    m_riga = m_col = -1;
}

//cerca nel testo la stringa "non valido" perché VT quando trova un numero non valido visualizza il messaggio
//"numero treno non valido"
bool ParserTrenoViaggiaTreno::trenoNonPrevisto() const
{
    return m_rispostaVTRiepilogo.contains("non valido", Qt::CaseInsensitive);
}

//cerca nel testo un elemento "option". Esso è presente quando il numero del treno è ambiguo
//e ViaggiaTreno presenta una lista di alternative
bool ParserTrenoViaggiaTreno::numeroTrenoAmbiguo() const
{
    return m_rispostaVTRiepilogo.contains("<option", Qt::CaseInsensitive);
}

QMap<QString, QString> ParserTrenoViaggiaTreno::listaCodiciTreno(const QString& rispostaVT)
{
    QDomDocument docDom;
    QMap<QString, QString> lista;

    //ogni elemento "option" contiene il numero del treno seguito dall'origine, ad esempio
    //"518 - NAPOLI CENTRALE", e nell'attributo "value" un codice ottenuto combinando
    //il numero del treno con il codice della stazione di origine, ad esempio "518;S09218"
    docDom.setContent(rispostaVT);
    QDomNodeList opzioni = docDom.elementsByTagName("option");
    for (int j = 0; j < opzioni.count(); j++)
    {
        QDomElement opzione = opzioni.at(j).toElement();
        lista[opzione.text().simplified()] = opzione.attribute("value");
    }

    return lista;
}

//cerca nel testo la stringa "cancellato" e anche "<span class="errore">"
//entrambe le stringhe sono presenti nella pagina che viene generata quando si introduce il
//numero di un treno cancellato

bool ParserTrenoViaggiaTreno::trenoSoppressoTotalmente() const
{

    return (m_rispostaVTRiepilogo.contains("cancellato") && m_rispostaVTRiepilogo.
            contains("<span class=\"errore\">"));
}
//analizza il testo della scheda con il riepilogo del treno
bool ParserTrenoViaggiaTreno::analizzaRiepilogo(TrenoVT::DatiTreno& orarioTreno)
{
    QString temp;
    QDomDocument documentoDOM;

    m_rispostaVTAnalizzata = m_rispostaVTRiepilogo;

    QString messaggio;
    int riga = 0, colonna = 0;
    if (!XmlCompat::setContent(documentoDOM, m_rispostaVTAnalizzata, &messaggio, &riga, &colonna))
    {
        impostaErrore(messaggio, riga, colonna);
        return false;
    }

    //inizia l'analisi dell'albero DOM
    //rintraccia il tag body
    QDomElement body = documentoDOM.documentElement().firstChildElement("body");
    //rintraccia il tag H1 che contiene categoria e numero treno
    temp = body.firstChildElement("h1").text().simplified();
    orarioTreno.impostaNumeroTreno(temp);
    orarioTreno.impostaCategoriaTreno(temp.section(" ", 0, 0));

    if (m_rispostaVTAnalizzata.contains("arrivato"))
        orarioTreno.impostaStatoTreno(TrenoVT::TrenoArrivato);

    if (m_rispostaVTAnalizzata.contains("ancora partito"))
        orarioTreno.impostaStatoTreno(TrenoVT::TrenoNonPartito);

    if (m_rispostaVTAnalizzata.contains("viaggia "))
        orarioTreno.impostaStatoTreno(TrenoVT::TrenoInViaggio);

    //rintraccia l'elemento DIV con gli eventuali provvedimenti di limitazione/soppressione
    QDomNodeList elementiDiv = body.elementsByTagName("div");
    for (int i = 0; i < elementiDiv.count(); i++)
        if (elementiDiv.at(i).toElement().attribute("style").contains("B02D2D"))
            orarioTreno.impostaDato(TrenoVT::dtProvvedimenti, elementiDiv.at(i).toElement().text().simplified());

    //il primo blocco contiene i dati della stazione di partenza, l'ultimo quelli della stazione di arrivo
    //se mancano la pagina non è completa, per evitare crash ritorna false segnalando che c'è stato un errore inaspettato
    QList<QDomElement> blocchi = blocchiFermata(body);
    if (blocchi.count() < 2)
        return false;

    BloccoFermata partenza = analizzaBloccoFermata(blocchi.first());
    orarioTreno.impostaDato(TrenoVT::dtPartenza, partenza.nome);
    orarioTreno.impostaDato(TrenoVT::dtOrarioPartenzaProgrammato, partenza.orarioProgrammato);
    orarioTreno.impostaDato(TrenoVT::dtOrarioPartenzaReale, partenza.orario);
    orarioTreno.impostaDato(TrenoVT::dtBinarioPartenzaProgrammato, partenza.binarioProgrammato);
    orarioTreno.impostaDato(TrenoVT::dtBinarioPartenzaReale, partenza.binarioReale);

    BloccoFermata arrivo = analizzaBloccoFermata(blocchi.last());
    orarioTreno.impostaDato(TrenoVT::dtArrivo, arrivo.nome);
    orarioTreno.impostaDato(TrenoVT::dtOrarioArrivoProgrammato, arrivo.orarioProgrammato);
    orarioTreno.impostaDato(TrenoVT::dtOrarioArrivo, arrivo.orario);
    orarioTreno.impostaDato(TrenoVT::dtBinarioArrivoProgrammato, arrivo.binarioProgrammato);
    orarioTreno.impostaDato(TrenoVT::dtBinarioArrivoReale, arrivo.binarioReale);

    //estrae il ritardo attuale e l'ultimo rilevamento per un treno in viaggio
    if (m_rispostaVTAnalizzata.contains("viaggia "))
    {
        const QString situazione = testoSituazione(body);
        QString localita, orario;
        if (ultimoRilevamento(situazione, localita, orario))
        {
            orarioTreno.impostaDato(TrenoVT::dtOrarioTransito, orario);
            orarioTreno.impostaDato(TrenoVT::dtUltimoRilevamento, localita);
        }

        const QString ritardo = ritardoSituazione(situazione);
        if (!ritardo.isEmpty())
            orarioTreno.impostaDato(TrenoVT::dtRitardoTransito, ritardo);
    }

    return true;
}

//analizza il testo della scheda con i dettagli del treno
bool ParserTrenoViaggiaTreno::analizzaDettagli(TrenoVT::DatiTreno& orarioTreno)
{
    QDomDocument documentoDOM;

    m_rispostaVTAnalizzata = m_rispostaVTDettagli;

    QString messaggio;
    int riga = 0, colonna = 0;
    if (!XmlCompat::setContent(documentoDOM, m_rispostaVTAnalizzata, &messaggio, &riga, &colonna))
    {
        impostaErrore(messaggio, riga, colonna);
        return false;
    }

    QDomElement body = documentoDOM.documentElement().firstChildElement("body");

    //ogni fermata è descritta da un blocco: la classe "corpocentrale" indica le fermate non ancora effettuate
    for (const QDomElement& div : blocchiFermata(body))
    {
        BloccoFermata blocco = analizzaBloccoFermata(div);
        TrenoVT::Fermata *fermata = new TrenoVT::Fermata();
        //la fermata passa sotto la responsabilità di orarioTreno (aggiungiFermata)
        fermata->impostaEffetuata(div.attribute("class") != "corpocentrale");
        if (div.text().contains("soppressa"))
            fermata->impostaSoppressa(true);
        fermata->impostaNomeFermata(blocco.nome);
        fermata->impostaOraArrivoProgrammata(blocco.orarioProgrammato);
        if (fermata->effettuata())
            fermata->impostaOraArrivoReale(blocco.orario);
        else
            fermata->impostaOraArrivoStimata(blocco.orario);
        fermata->impostaBinarioProgrammato(blocco.binarioProgrammato);
        fermata->impostaBinarioReale(blocco.binarioReale);

        orarioTreno.aggiungiFermata(fermata);
    }

    return true;
}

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

bool ParserTrenoViaggiaTreno::analizzaRiepilogoPerLista(ListaVT::DatiTreno &treno)
{
    QDomDocument documentoDOM;

    treno.cancella();

    //analizza il testo della risposta di viaggiatreno
    m_rispostaVTAnalizzata = m_rispostaVTRiepilogo;
    QString messaggio;
    int riga = 0, colonna = 0;
    if (!XmlCompat::setContent(documentoDOM, m_rispostaVTAnalizzata, &messaggio, &riga, &colonna))
    {
        impostaErrore(messaggio, riga, colonna);
        return false;
    }

    //inizia l'analisi dell'albero DOM
    //rintraccia il tag body
    QDomElement body = documentoDOM.documentElement().firstChildElement("body");
    //rintraccia il tag H1 che contiene categoria e numero treno
    treno.impostaDato(ListaVT::dtCategoria, body.firstChildElement("h1").text().simplified().section(' ', 0, 0));

    //imposta lo stato del treno
    const bool nonPartito = m_rispostaVTAnalizzata.contains("ancora partito");
    const bool inViaggio = m_rispostaVTAnalizzata.contains("viaggia ");
    const bool arrivato = m_rispostaVTAnalizzata.contains("arrivato");
    if (nonPartito)
        treno.impostaStatoTreno(TrenoVT::TrenoNonPartito);
    if (inViaggio)
        treno.impostaStatoTreno(TrenoVT::TrenoInViaggio);
    if (arrivato)
        treno.impostaStatoTreno(TrenoVT::TrenoArrivato);

    QList<QDomElement> blocchi = blocchiFermata(body);
    if (blocchi.count() < 2)
        return false;

    //dati sulla stazione di partenza
    BloccoFermata partenza = analizzaBloccoFermata(blocchi.first());
    treno.impostaDato(ListaVT::dtOrigine, partenza.nome);
    treno.impostaDato(ListaVT::dtPartenzaProgrammata, partenza.orarioProgrammato);
    //non cercare l'orario di partenza effettivo se il treno risulta non ancora partito
    if (!nonPartito)
        treno.impostaDato(ListaVT::dtPartenzaEffettiva, partenza.orario);

    //dati sulla stazione di arrivo
    BloccoFermata arrivo = analizzaBloccoFermata(blocchi.last());
    treno.impostaDato(ListaVT::dtDestinazione, arrivo.nome);
    treno.impostaDato(ListaVT::dtArrivoProgrammato, arrivo.orarioProgrammato);
    //cerca l'orario di arrivo effettivo solo se il treno risulta già arrivato
    if (arrivato)
        treno.impostaDato(ListaVT::dtArrivoEffettivo, arrivo.orario);

    const QString situazione = testoSituazione(body);

    //cerca solo per i treni ancora in viaggio il dato sull'ultima fermata effettuata
    if (inViaggio)
    {
        QDomElement div = bloccoUltimaFermata(blocchi);
        if (!div.isNull())
        {
            BloccoFermata ultima = analizzaBloccoFermata(div);
            treno.impostaDato(ListaVT::dtUltimaFermata, ultima.nome);
            treno.impostaDato(ListaVT::dtOrarioFermataProgrammato, ultima.orarioProgrammato);
            treno.impostaDato(ListaVT::dtOrarioFermataEffettivo, ultima.orario);
        }

        QString localita, orario;
        if (ultimoRilevamento(situazione, localita, orario))
        {
            treno.impostaDato(ListaVT::dtOrarioTransito, orario);
            treno.impostaDato(ListaVT::dtUltimoRilevamento, localita);
        }
    }

    //ritardo in arrivo per un treno già arrivato, ritardo attuale per un treno in viaggio
    if (arrivato || inViaggio)
    {
        QString ritardo = ritardoSituazione(situazione);
        if (arrivato && ritardo == "in orario")
            ritardo = QString::fromUtf8("In orario");
        if (!ritardo.isEmpty())
            treno.impostaDato(ListaVT::dtRitardoTransito, ritardo);
    }

    return true;
}
