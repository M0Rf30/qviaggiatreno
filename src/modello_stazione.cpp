#include "modello_stazione.h"

#include <QApplication>
#include <QFont>
#include <QListIterator>
#include <QPalette>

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
        if (!m_treni.at(riga).stato().isEmpty())
            colore = Qt::red;
        else if (rit > 2 && rit<= 10)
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
            if (!m_treni.at(riga).stato().isEmpty())
                return m_treni.at(riga).stato();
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
