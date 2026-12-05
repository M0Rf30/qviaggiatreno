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

#include "parser_viaggiatreno_stazione.h"
#include "utils.h"
#include "xml_compat.h"
#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>



ParserStazioneViaggiaTreno::ParserStazioneViaggiaTreno(SchedaQViaggiaTreno* scheda)
{
    m_scheda = scheda;
}

//imposta il testo della risposta di viaggiatreno che dovrà essere analizzata dal parser
//reimposta anche tutte le variabili utilizzate
void ParserStazioneViaggiaTreno::impostaRispostaVT(const QString& rispostaVT)
{
    m_rispostaVT = rispostaVT;
    m_err = "";
    m_riga = m_col = -1;
    m_docDOM.clear();
}

//cerca nel testo la stringa "non trovata", visto che quando VT non trova una stazione visualizza
//una casella di testo con di fianco la scritta "località non trovata"
//oppure cerca la stringa "inserire almeno" visualizzata quando si inserisce un nome troppo breve
bool ParserStazioneViaggiaTreno::stazioneNonTrovata() const
{
    return (m_rispostaVT.contains("non trovata", Qt::CaseInsensitive) ||
            (m_rispostaVT.contains("Inserire almeno", Qt::CaseInsensitive)));
}

//cerca nel testo la stringa "option", se è presente vuol dire che viaggiatreno ha preparato un form
//per la selezione del nome della stazione da una lista, in quanto il nome introdotto è ambiguo
bool ParserStazioneViaggiaTreno::nomeStazioneAmbiguo() const
{
    return (m_rispostaVT.contains("<option", Qt::CaseInsensitive));
}

QMap<QString, QString> ParserStazioneViaggiaTreno::listaCodiciStazioni(const QString& rispostaVT)
{
    QDomDocument docDom;
    QMap<QString, QString> lista;

    //ogni elemento "option" contiene il nome della stazione e nell'attributo "value" il codice della stazione
    //la chiave della lista è il nome della stazione, il valore il codice
    docDom.setContent(rispostaVT);
    QDomNodeList opzioni = docDom.elementsByTagName("option");
    for (int j = 0; j < opzioni.count(); j++)
    {
        QDomElement opzione = opzioni.at(j).toElement();
        lista[opzione.text().simplified()] = opzione.attribute("value");
    }

    return lista;
}

namespace
{

//estrae i dati di un treno da un blocco "bloccorisultato" della pagina della stazione:
//<div class="bloccorisultato">
//  <h2>REG 2465</h2>
//  <div class="bloccotreno"> Per <strong>PARMA</strong> Delle ore <strong>12:15</strong>
//       Binario Previsto: 24 Binario Reale: <strong>24</strong> ritardo 6 minuti </div>
//  <a href="scheda?numeroTreno=2465&codLocOrig=S01700&...">Vedi scheda</a>
//</div>
//restituisce false se il blocco non contiene i dati attesi
bool analizzaBloccoTreno(const QDomElement& blocco, StazioneVT::DatiTreno& treno)
{
    //categoria e numero treno sono memorizzati nell'elemento "h2", ad es. " FR 9612"
    QStringList catNumeroTreno = blocco.firstChildElement("h2").text().simplified().split(' ', Qt::SkipEmptyParts);
    if (catNumeroTreno.count() < 2)
        return false;
    //il numero è l'ultimo elemento, la categoria può essere composta ("EC FR 9287")
    treno.impostaNumero(catNumeroTreno.last());
    catNumeroTreno.removeLast();
    treno.impostaCategoria(catNumeroTreno.join(' '));

    //i due elementi "strong" contengono il nome della stazione di origine/destinazione
    //e l'orario teorico di arrivo/partenza
    QDomElement bloccotreno = blocco.firstChildElement("div");
    QDomElement stazione = bloccotreno.firstChildElement("strong");
    treno.impostaStazione(stazione.text().simplified());
    treno.impostaOrario(stazione.nextSiblingElement("strong").text().simplified());

    const QString testo = bloccotreno.text().simplified();

    static const QRegularExpression reBinari(
        QStringLiteral("Binario\\s+Previsto\\s*:(.*?)Binario\\s+Reale\\s*:(.*?)(?:\\bin\\s+orario\\b|\\britardo\\b|\\banticipo\\b|$)"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch binari = reBinari.match(testo);
    auto binario = [](const QString& valore) {
        const QString b = valore.simplified();
        return (b.isEmpty() || b == "--") ? QString::fromUtf8("Sconosciuto") : b;
    };
    treno.impostaBinarioProgrammato(binario(binari.captured(1)));
    treno.impostaBinarioReale(binario(binari.captured(2)));

    //ritardo: "in orario", "ritardo N minuti" oppure "anticipo N minuti"
    static const QRegularExpression reRitardo(QStringLiteral("\\b(ritardo|anticipo)\\s+(\\d+)"),
                                              QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch ritardo = reRitardo.match(testo);
    if (ritardo.hasMatch())
    {
        const bool anticipo = ritardo.captured(1).compare("anticipo", Qt::CaseInsensitive) == 0;
        treno.impostaRitardo(QString("%1%2").arg(anticipo ? "-" : "+", ritardo.captured(2)));
    }
    else if (testo.contains("in orario", Qt::CaseInsensitive))
        treno.impostaRitardo("0");

    //il codice della stazione di origine si trova nel link alla scheda del treno
    QUrl link(blocco.firstChildElement("a").attribute("href"));
    const QString cod = QUrlQuery(link).queryItemValue("codLocOrig");
    //i treni senza codice stazione di origine vengono scartati, questo per evitare
    //duplicati che capitano con le S LeNord
    if (cod.isEmpty())
        return false;
    treno.impostaCodiceOrigine(cod);

    return true;
}

}

bool ParserStazioneViaggiaTreno::analizza()
{
    // overload con errore in uscita: esiste anche su Qt 6.4 (ParseResult è dal 6.5)
    if (!XmlCompat::setContent(m_docDOM, m_rispostaVT, &m_err, &m_riga, &m_col))
        return false;

    QDomElement body = m_docDOM.documentElement().firstChildElement("body");
    if (body.isNull())
        return false;

    //recupera nome della stazione dal titolo "Stazione di NOME"
    static const QRegularExpression rePrefisso(QStringLiteral("^Stazione di\\s*"), QRegularExpression::CaseInsensitiveOption);
    m_stazione = body.firstChildElement("h1").text().simplified().remove(rePrefisso);

    m_arrivi.clear();
    m_partenze.clear();

    //i treni sono elencati in blocchi "bloccorisultato", preceduti da un commento
    //"RISULTATI RICERCA - PARTENZE" o "RISULTATI RICERCA - ARRIVI" e da un'intestazione
    //"Partenze" o "Arrivi": l'ultimo dei due incontrato determina la lista di destinazione
    QList<StazioneVT::DatiTreno>* lista = nullptr;
    for (QDomNode nodo = body.firstChild(); !nodo.isNull(); nodo = nodo.nextSibling())
    {
        const QDomElement elemento = nodo.toElement();
        if (!elemento.isNull() && elemento.attribute("class") == "bloccorisultato")
        {
            StazioneVT::DatiTreno treno;
            if (lista && analizzaBloccoTreno(elemento, treno))
                lista->append(treno);
            continue;
        }

        bool partenze, arrivi;
        if (nodo.isComment())
        {
            const QString commento = nodo.toComment().data();
            partenze = commento.contains("partenze", Qt::CaseInsensitive);
            arrivi = commento.contains("arrivi", Qt::CaseInsensitive);
        }
        else
        {
            const QString intestazione = elemento.text().simplified();
            partenze = intestazione.compare("Partenze", Qt::CaseInsensitive) == 0;
            arrivi = intestazione.compare("Arrivi", Qt::CaseInsensitive) == 0;
        }

        if (partenze)
            lista = &m_partenze;
        else if (arrivi)
            lista = &m_arrivi;
    }

    return true;
}

//costruisce un'istanza della classe che implementa il modello di dati per le
//tabelle della scheda stazione
//partenze == true --> il modello riguarda la scheda delle partenze,
//altrimenti quella degli arrivi
ModelloStazione::ModelloStazione(QWidget *parent, bool partenze) :
    QAbstractTableModel(parent), m_partenze(partenze)
{

}

//restituisce il numero di righe nel modello
//cioè il numero di treni elencati nel prospetto
int ModelloStazione::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_treni.count();
}

//restituisce il numero di colonne nel modello
int ModelloStazione::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    //il numero di colonne è pari all'indice dell'ultima colonna +1
    return (StazioneVT::colUltima+1);
}

//restituisce i titoli delle colonne del modello
QVariant ModelloStazione::headerData(int section, Qt::Orientation orientation, int role) const
{
    // usa l'implementazione di default per restituire i dati dell'header verticale
    if (orientation == Qt::Vertical)
        return QAbstractTableModel::headerData(section, orientation, role);

    if (role == Qt::DisplayRole)
    {
        switch(section)
        {
        case StazioneVT::colCategoria: return QString::fromUtf8("Categoria"); break;
        case StazioneVT::colNumero: return QString::fromUtf8("Numero"); break;
            //è necessario distinguere se il modello riguarda il prospetto degli arrivi
            //o quello delle partenze perché il nome della colonna è differente nei due casi
        case StazioneVT::colStazione: {
            if (m_partenze)
                return QString::fromUtf8("Destinazione");
            else
                return QString::fromUtf8("Origine");
        }; break;
        case StazioneVT::colBinProgrammato: return QString::fromUtf8("Bin. previsto"); break;
        case StazioneVT::colBinReale: return QString::fromUtf8("Bin. effettivo"); break;
        case StazioneVT::colOrario: return QString::fromUtf8("Orario"); break;
        case StazioneVT::colRitardo: return QString::fromUtf8("Ritardo"); break;
        default: return QVariant();
        }
    }

    return QAbstractTableModel::headerData(section, orientation, role);
}

//passa al modello la lista dei treni
void ModelloStazione::aggiornaModello(const QList<StazioneVT::DatiTreno> &treni)
{
beginResetModel();
    m_treni = treni;
    //pulisce le liste di stazioni e categorie
    m_stazioni.clear();
    m_categorie.clear();
    //scorre la tabella e memorizza categoria e stazione di origine e o destinazione
    QListIterator<StazioneVT::DatiTreno> it(treni);
    while (it.hasNext())
    {
        StazioneVT::DatiTreno treno = it.next();
        m_categorie.append(treno.categoria());
        m_stazioni.append(treno.stazione());
    }
    //rimuove duplicati
    m_categorie.removeDuplicates();
    m_stazioni.removeDuplicates();
    //ed ordina le liste
    m_categorie.sort();
    m_stazioni.sort();
endResetModel();

}

QVariant ModelloStazione::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    int riga = index.row();
    int col = index.column();

    //Imposta l'allineamento delle colonne
    if (role == Qt::TextAlignmentRole)
    {
        switch(col)
        {
        case StazioneVT::colCategoria:
        case StazioneVT::colNumero:
        case StazioneVT::colStazione: return int(Qt::AlignLeft|Qt::AlignVCenter); break;
        case StazioneVT::colBinProgrammato:
        case StazioneVT::colBinReale:
        case StazioneVT::colOrario:
        case StazioneVT::colRitardo: return int(Qt::AlignCenter); break;
        }
    }

    //imposta la sottolineatura delle voci (per simulare un link)
    if (role == Qt::FontRole)
    {
        QFont font;
        if ((col == StazioneVT::colNumero) || (col == StazioneVT::colStazione))
            font.setUnderline(true);
        else
            font.setUnderline(false);
        return font;
    }

    //imposta il colore del testo
    // per le colonne con il numero del treno e il nome della stazione viene impostato come
    // colore il colore di default per i link, in modo insieme alla sottolineatura da simulare un link
    // per le altre colonne invece il colore viene calcolato in funzione del ritardo
    if (role == Qt::ForegroundRole)
    {
        //restituisce un colore che codifica l'entità del ritardo per rendere meglio visibili nella tabella i treni in ritardo
        // se il ritardo è > 10 minuti restituisce un colore rosso
        // se è tra 3 e 10 minuti restituisce un colore giallo scuro
        //se è meno di 3 minuti restituisce il colore di default
        bool ok;
        QColor colore;
        int rit = m_treni.at(riga).ritardo().toInt(&ok);

        //selezione un colore opportuno per la riga di testo
        if (rit > 2 && rit<= 10)
            colore = Qt::darkYellow;
        else if (rit > 10)
            colore = Qt::red;
        //nessun colore speciale usa il colore di default
        else
            colore = QApplication::palette().text().color();

        // le colonne sono quelle di numero treno e stazione?
        if ((col == StazioneVT::colNumero) || (col == StazioneVT::colStazione))
            //se si resituisce il colore del link
            return (QApplication::palette().link());
        else
            //altrimenti restituisce il colore che codifica il ritardo
            return colore;
    }

    //restituisce il codice della stazione di origine treno
    if (role == Qt::UserRole)
    {
        if (col == StazioneVT::colNumero)
            return m_treni.at(riga).codiceOrigine();
        else
            return QVariant();
    }

    //restituisce i dati veri e propri
    if (role == Qt::DisplayRole)
        switch(col)
        {
        case StazioneVT::colCategoria: return m_treni.at(riga).categoria(); break;
        case StazioneVT::colNumero: return m_treni.at(riga).numero(); break;
        case StazioneVT::colStazione: return m_treni.at(riga).stazione(); break;
        case StazioneVT::colBinProgrammato: return m_treni.at(riga).binarioProgrammato(); break;
        case StazioneVT::colBinReale: return m_treni.at(riga).binarioReale(); break;
        case StazioneVT::colOrario: return m_treni.at(riga).orario(); break;
        case StazioneVT::colRitardo: {
            QString rit = m_treni.at(riga).ritardo();
            if (rit == "0")
                return QString::fromUtf8("In orario");
            else
            {
                bool ok;
                int ritardo = rit.toInt(&ok);
                if (ritardo==1)
                    return QString::fromUtf8("1 minuto");
                else
                    return QString::fromUtf8("%1 minuti").arg(ritardo);
            }
        } break;
        default: return QVariant();
        }

    //non previsto, ritorna un valore vuoto
    return QVariant();
}


