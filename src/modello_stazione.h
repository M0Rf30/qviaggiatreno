#ifndef MODELLO_STAZIONE_H
#define MODELLO_STAZIONE_H

#include <QAbstractTableModel>
#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

namespace StazioneVT
{
enum {colCategoria = 0, colNumero = 1, colStazione = 2, colBinProgrammato = 3,
      colBinReale = 4, colOrario = 5, colRitardo = 6, colUltima = colRitardo};

//classe che memorizza i dati di ogni singolo treno in arrivo/partenza
class DatiTreno
{
public:
    // restituisce la categoria del treno
    QString categoria() const {return m_categoria;}
    // imposta la categoria del treno
    void impostaCategoria(const QString& cat) { m_categoria = cat;}

    //restiuisce numero del treno
    QString numero() const { return m_numero; }
    //imposta il numero
    void impostaNumero(const QString& num) { m_numero = num; }

    //restituisce l'eventuale codice della stazione di origine del treno
    QString codiceOrigine() const {return m_codice;}
    void impostaCodiceOrigine(const QString& cod) {m_codice = cod;}

    //restituisce il nome della stazione di origine/destinazione
    QString stazione() const { return m_stazione; }
    //imposta il nome della stazione di origine destinazione
    void impostaStazione(const QString& staz) {m_stazione = staz;}

    //restituisce il binario di arrivo/partenza previsto
    QString binarioProgrammato() const {return m_binario_prog;}
    //imposta il binario di arrivo/partenza previsto
    void impostaBinarioProgrammato(const QString& bp) {m_binario_prog = bp; }

    //restituisce il binario di arrivo/partenza reale
    QString binarioReale() const { return m_binario_reale; }
    //imposta il binario di arrivo/partenza reale
    void impostaBinarioReale(const QString& br) { m_binario_reale = br; }

    //restituisce l'orario di arrivo/partenza previsto
    QString orario() const { return m_orario; }
    //imposta l'orario di arrivo/partenza previsto
    void impostaOrario(const QString& ora) { m_orario = ora; }

    //restituisce il ritardo
    QString ritardo() const { return m_ritardo; }
    //imposta il ritardo
    void impostaRitardo(const QString& rit) { m_ritardo = rit; }

    //restituisce l'istante reale (ms dall'epoca) dell'orario, 0 se non noto
    qint64 orarioMillis() const { return m_orarioMillis; }
    void impostaOrarioMillis(qint64 ms) { m_orarioMillis = ms; }

    //restituisce lo stato particolare del treno (ad esempio "Soppresso"), vuoto se regolare
    QString stato() const { return m_stato; }
    void impostaStato(const QString& stato) { m_stato = stato; }

  private:
    qint64 m_orarioMillis = 0;
    QString m_stato;
    QString m_categoria, m_numero, m_stazione, m_binario_prog, m_binario_reale, m_orario, m_ritardo, m_codice;
};
}

//Classe che implementa il modello di dati che viene visualizzato in una tabella
//della scheda Stazione
// se partenze è true allora il modello rappresenta il prospetto delle partenze
//altrimenti rappresenta il prospetto degli arrivi
class ModelloStazione: public QAbstractTableModel
{
    Q_OBJECT
public:
    ModelloStazione(QWidget *parent, bool partenze);

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    int rowCount(const QModelIndex &parent) const override;
    int columnCount(const QModelIndex &parent) const override;

    void aggiornaModello(const QList<StazioneVT::DatiTreno> &treni);

    QStringList categorie() const {return m_categorie;}
    QStringList stazioni() const {return m_stazioni;}

private:
    bool m_partenze;
    QStringList m_stazioni, m_categorie;
    QList<StazioneVT::DatiTreno> m_treni;
};

#endif // MODELLO_STAZIONE_H
